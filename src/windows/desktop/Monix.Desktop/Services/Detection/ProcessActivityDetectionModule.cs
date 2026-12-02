using System.Diagnostics;
using System.IO;

namespace Monix.Desktop.Services.Detection;

/// <summary>
/// Polls for the presence and lifecycle of a small, explicit set of system
/// utility processes. It does not infer a VM guest or successful sync operation.
/// </summary>
public sealed class ProcessActivityDetectionModule : DetectionModuleBase
{
    private static readonly TimeSpan PollInterval = TimeSpan.FromSeconds(3);
    private readonly HashSet<string> _processNames;
    private readonly string _eventPrefix;
    private readonly string _activityDescription;
    private readonly string _launchSeverity;
    private readonly Dictionary<string, ProcessObservation> _known = new(StringComparer.OrdinalIgnoreCase);
    private CancellationTokenSource? _shutdown;
    private Task? _worker;
    private bool _hasBaseline;

    public ProcessActivityDetectionModule(
        DetectionModuleDescriptor descriptor,
        IEnumerable<string> processNames,
        string eventPrefix,
        string activityDescription,
        string launchSeverity = "INFO")
        : base(descriptor)
    {
        _processNames = new HashSet<string>(
            processNames.Select(NormalizeProcessName).Where(name => name.Length > 0),
            StringComparer.OrdinalIgnoreCase);
        _eventPrefix = eventPrefix;
        _activityDescription = activityDescription;
        _launchSeverity = launchSeverity;

        if (_processNames.Count == 0)
            throw new ArgumentException("El detector requiere al menos un nombre de proceso.", nameof(processNames));
    }

    protected override Task OnStartAsync(CancellationToken cancellationToken)
    {
        _shutdown = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        _worker = Task.Run(() => MonitorAsync(_shutdown.Token), CancellationToken.None);
        return Task.CompletedTask;
    }

    private async Task MonitorAsync(CancellationToken cancellationToken)
    {
        using var timer = new PeriodicTimer(PollInterval);
        do
        {
            cancellationToken.ThrowIfCancellationRequested();

            try
            {
                var current = CaptureProcesses(out var accessFailures);
                if (!_hasBaseline)
                {
                    foreach (var pair in current)
                        _known[pair.Key] = pair.Value;

                    _hasBaseline = true;
                    Publish(
                        "INFO",
                        "CONFIRMED",
                        $"{_eventPrefix}-BASELINE",
                        $"[COUNT={current.Count}] [SOURCE=Process API] Línea base de {Descriptor.Name.ToLowerInvariant()} establecida.",
                        subcategory: "Línea base",
                        nature: "diagnostics");
                }
                else
                {
                    PublishChanges(current);
                }

                var nextState = accessFailures == 0
                    ? DetectionModuleState.Active
                    : DetectionModuleState.Degraded;
                var detail = $"{current.Count} procesos observados; accesos no disponibles: {accessFailures}; sondeo: 3 segundos";
                if (State != nextState)
                    SetState(nextState, detail);
            }
            catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or UnauthorizedAccessException)
            {
                SetState(DetectionModuleState.Degraded, ex.Message);
                Publish(
                    "WARNING",
                    "CONFIRMED",
                    $"{_eventPrefix}-CAPTURE-ERROR",
                    $"No se pudo completar el inventario de procesos: {ex.GetType().Name}: {ex.Message}",
                    subcategory: "Disponibilidad de fuente",
                    nature: "diagnostics");
            }
        }
        while (await timer.WaitForNextTickAsync(cancellationToken).ConfigureAwait(false));
    }

    private Dictionary<string, ProcessObservation> CaptureProcesses(out int accessFailures)
    {
        var current = new Dictionary<string, ProcessObservation>(StringComparer.OrdinalIgnoreCase);
        accessFailures = 0;

        foreach (var process in Process.GetProcesses())
        {
            using (process)
            {
                try
                {
                    var processName = NormalizeProcessName(process.ProcessName);
                    if (!_processNames.Contains(processName))
                        continue;

                    var pid = process.Id;
                    var startTicks = 0L;
                    try
                    {
                        startTicks = process.StartTime.ToUniversalTime().Ticks;
                    }
                    catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or UnauthorizedAccessException)
                    {
                        accessFailures++;
                    }

                    var path = string.Empty;
                    try
                    {
                        path = process.MainModule?.FileName ?? string.Empty;
                    }
                    catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or UnauthorizedAccessException)
                    {
                        accessFailures++;
                    }

                    var identity = $"{pid}|{processName}|{startTicks}";
                    current[identity] = new ProcessObservation(
                        pid,
                        processName,
                        startTicks,
                        path);
                }
                catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or ArgumentException)
                {
                    accessFailures++;
                }
            }
        }

        return current;
    }

    private void PublishChanges(IReadOnlyDictionary<string, ProcessObservation> current)
    {
        foreach (var pair in current)
        {
            if (_known.ContainsKey(pair.Key))
                continue;

            Publish(
                _launchSeverity,
                "CONFIRMED",
                $"{_eventPrefix}-STARTED",
                $"[ACTION=STARTED] [PROCESS={pair.Value.Name}] [PID={pair.Value.ProcessId}] " +
                $"[PATH={Sanitize(pair.Value.Path)}] [SOURCE=Process API] {_activityDescription}",
                Descriptor.Category,
                "Inicio de herramienta o cliente supervisado",
                "Process API · comparación de inventarios cada 3 segundos",
                "Puede perder procesos que duren menos de un intervalo de sondeo. La presencia del proceso no demuestra una acción completada.",
                "activity",
                processIdentity: pair.Value.StableProcessIdentity,
                timestampQuality: DetectionTimestampQuality.PollingObservation);
        }

        foreach (var pair in _known)
        {
            if (current.ContainsKey(pair.Key))
                continue;

            Publish(
                "INFO",
                "CONFIRMED",
                $"{_eventPrefix}-STOPPED",
                $"[ACTION=STOPPED] [PROCESS={pair.Value.Name}] [PID={pair.Value.ProcessId}] " +
                $"[PATH={Sanitize(pair.Value.Path)}] [SOURCE=Process API] El proceso dejó de aparecer en el inventario.",
                Descriptor.Category,
                "Fin de herramienta o cliente supervisado",
                "Process API · comparación de inventarios cada 3 segundos",
                "La hora de salida es aproximada y se encuentra entre dos sondeos.",
                "activity",
                processIdentity: pair.Value.StableProcessIdentity,
                timestampQuality: DetectionTimestampQuality.PollingObservation);
        }

        _known.Clear();
        foreach (var pair in current)
            _known[pair.Key] = pair.Value;
    }

    private static string NormalizeProcessName(string value) =>
        Path.GetFileNameWithoutExtension(value.Trim());

    private static string Sanitize(string value)
    {
        if (string.IsNullOrWhiteSpace(value))
            return "N/D";

        var normalized = value.Replace("[", "(", StringComparison.Ordinal)
            .Replace("]", ")", StringComparison.Ordinal)
            .Replace("\r", " ", StringComparison.Ordinal)
            .Replace("\n", " ", StringComparison.Ordinal);
        return normalized.Length > 700 ? normalized[..700] + "…" : normalized;
    }

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        if (_shutdown is null)
            return;

        _shutdown.Cancel();
        if (_worker is not null)
        {
            try
            {
                await _worker.WaitAsync(TimeSpan.FromSeconds(5), cancellationToken).ConfigureAwait(false);
            }
            catch (OperationCanceledException) when (_shutdown.IsCancellationRequested)
            {
            }
            catch (TimeoutException)
            {
                SetState(DetectionModuleState.Degraded, "El sondeo de procesos auxiliares tardó demasiado en detenerse.");
            }
        }

        _shutdown.Dispose();
        _shutdown = null;
        _worker = null;
    }

    private sealed record ProcessObservation(
        int ProcessId,
        string Name,
        long StartTimeTicks,
        string Path)
    {
        public string? StableProcessIdentity => StartTimeTicks > 0
            ? new ProcessSnapshotIdentity(ProcessId, StartTimeTicks).StableKey
            : null;
    }
}
