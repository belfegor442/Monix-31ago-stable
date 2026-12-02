using System.Management;

namespace Monix.Desktop.Services.Detection;

/// <summary>
/// Tracks installed display adapters and driver health through the Windows PnP/WMI inventory.
/// This is configuration evidence, not a GPU load or temperature source.
/// </summary>
public sealed class GpuAdapterDetectionModule : DetectionModuleBase
{
    private static readonly TimeSpan PollInterval = TimeSpan.FromSeconds(15);
    private readonly Dictionary<string, AdapterSnapshot> _known = new(StringComparer.OrdinalIgnoreCase);
    private CancellationTokenSource? _shutdown;
    private Task? _worker;
    private bool _hasBaseline;

    public GpuAdapterDetectionModule()
        : base(new DetectionModuleDescriptor(
            "GPU-ADAPTERS",
            "GPU Adapter and Driver Monitor",
            "GPU",
            "Display adapter inventory and driver state",
            "configuration",
            "Windows Management Instrumentation · Win32_VideoController",
            "Read-only inventory of display adapters, PnP identity, driver version and device status. It does not infer GPU utilization or driver integrity from presence alone.",
            ["MONITOR", "DETECT", "DRIVER", "HARDWARE"]))
    {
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
                var current = CaptureAdapters();
                if (!_hasBaseline)
                {
                    _known.Clear();
                    foreach (var pair in current)
                        _known[pair.Key] = pair.Value;
                    _hasBaseline = true;

                    Publish(
                        "INFO", "CONFIRMED", "GPU-ADAPTER-BASELINE",
                        $"[ADAPTERS={current.Count}] [SOURCE=Win32_VideoController] Inventario inicial de adaptadores gráficos establecido.",
                        subcategory: "Línea base", nature: "diagnostics");
                }
                else
                {
                    PublishChanges(current);
                }

                SetState(DetectionModuleState.Active,
                    $"{current.Count} adaptador(es) detectados; inventario WMI de solo lectura; reconciliación cada 15 s.");
            }
            catch (Exception ex) when (ex is ManagementException or System.Runtime.InteropServices.COMException or UnauthorizedAccessException or InvalidOperationException)
            {
                SetState(DetectionModuleState.Degraded,
                    $"Inventario de GPU no disponible: {ex.GetType().Name}: {ex.Message}");
                Publish(
                    "WARNING", "CONFIRMED", "GPU-ADAPTER-CAPTURE-ERROR",
                    $"No se pudo consultar el inventario de adaptadores gráficos: {ex.GetType().Name}: {ex.Message}",
                    subcategory: "Disponibilidad de fuente", nature: "diagnostics");
            }
        }
        while (await timer.WaitForNextTickAsync(cancellationToken).ConfigureAwait(false));
    }

    private static Dictionary<string, AdapterSnapshot> CaptureAdapters()
    {
        var current = new Dictionary<string, AdapterSnapshot>(StringComparer.OrdinalIgnoreCase);
        var options = new EnumerationOptions
        {
            Timeout = TimeSpan.FromSeconds(5),
            ReturnImmediately = false,
            Rewindable = false
        };

        using var searcher = new ManagementObjectSearcher(
            new ManagementScope(@"\\.\root\CIMV2"),
            new ObjectQuery("SELECT Name, PNPDeviceID, DriverVersion, DriverDate, Status, ConfigManagerErrorCode, VideoModeDescription, CurrentRefreshRate FROM Win32_VideoController"),
            options);
        using var results = searcher.Get();

        foreach (ManagementObject item in results)
        {
            using (item)
            {
                var name = ReadString(item, "Name");
                var pnpId = ReadString(item, "PNPDeviceID");
                if (string.IsNullOrWhiteSpace(name) && string.IsNullOrWhiteSpace(pnpId))
                    continue;

                var identity = string.IsNullOrWhiteSpace(pnpId) ? name : pnpId;
                current[identity] = new AdapterSnapshot(
                    name,
                    pnpId,
                    ReadString(item, "DriverVersion"),
                    ReadString(item, "DriverDate"),
                    ReadString(item, "Status"),
                    ReadInt(item, "ConfigManagerErrorCode"),
                    ReadString(item, "VideoModeDescription"),
                    ReadInt(item, "CurrentRefreshRate"));
            }
        }

        return current;
    }

    private void PublishChanges(IReadOnlyDictionary<string, AdapterSnapshot> current)
    {
        foreach (var pair in current)
        {
            if (!_known.TryGetValue(pair.Key, out var previous))
            {
                var adapter = pair.Value;
                Publish(
                    "INFO", "CONFIRMED", "GPU-ADAPTER-ADDED",
                    $"[ADAPTER={Safe(adapter.Name)}] [PNP_ID={Safe(adapter.PnpId)}] [DRIVER={Safe(adapter.DriverVersion)}] Se detectó un nuevo adaptador gráfico.",
                    subcategory: "Hardware conectado", nature: "configuration");
                continue;
            }

            var now = pair.Value;
            if (!string.Equals(previous.DriverVersion, now.DriverVersion, StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(previous.DriverDate, now.DriverDate, StringComparison.OrdinalIgnoreCase))
            {
                Publish(
                    "INFO", "CONFIRMED", "GPU-DRIVER-CHANGED",
                    $"[ADAPTER={Safe(now.Name)}] [OLD_DRIVER={Safe(previous.DriverVersion)}] [NEW_DRIVER={Safe(now.DriverVersion)}] [DRIVER_DATE={Safe(now.DriverDate)}] Se observó un cambio en la versión o fecha del controlador.",
                    subcategory: "Controlador gráfico", nature: "configuration");
            }

            if (!string.Equals(previous.Status, now.Status, StringComparison.OrdinalIgnoreCase) ||
                previous.ConfigManagerErrorCode != now.ConfigManagerErrorCode)
            {
                var severity = now.ConfigManagerErrorCode == 0 &&
                               string.Equals(now.Status, "OK", StringComparison.OrdinalIgnoreCase)
                    ? "INFO" : "WARNING";
                Publish(
                    severity, "CONFIRMED", "GPU-DEVICE-STATE",
                    $"[ADAPTER={Safe(now.Name)}] [OLD_STATUS={Safe(previous.Status)}] [NEW_STATUS={Safe(now.Status)}] [CONFIG_ERROR={now.ConfigManagerErrorCode}] Se observó un cambio en el estado PnP del adaptador.",
                    subcategory: "Estado del dispositivo", nature: "diagnostics");
            }

            if (!string.Equals(previous.VideoMode, now.VideoMode, StringComparison.OrdinalIgnoreCase) ||
                previous.RefreshRate != now.RefreshRate)
            {
                Publish(
                    "INFO", "CONFIRMED", "GPU-DISPLAY-MODE-CHANGED",
                    $"[ADAPTER={Safe(now.Name)}] [MODE={Safe(now.VideoMode)}] [REFRESH_HZ={now.RefreshRate}] Se observó un cambio en el modo de pantalla informado por Windows.",
                    subcategory: "Configuración de pantalla", nature: "configuration");
            }
        }

        foreach (var pair in _known)
        {
            if (current.ContainsKey(pair.Key))
                continue;

            Publish(
                "WARNING", "CONFIRMED", "GPU-ADAPTER-REMOVED",
                $"[ADAPTER={Safe(pair.Value.Name)}] [PNP_ID={Safe(pair.Value.PnpId)}] El adaptador dejó de aparecer en el inventario de Windows.",
                subcategory: "Hardware desconectado", nature: "configuration");
        }

        _known.Clear();
        foreach (var pair in current)
            _known[pair.Key] = pair.Value;
    }

    private static string ReadString(ManagementBaseObject item, string property)
    {
        try { return Convert.ToString(item[property], System.Globalization.CultureInfo.InvariantCulture) ?? string.Empty; }
        catch (ManagementException) { return string.Empty; }
    }

    private static int ReadInt(ManagementBaseObject item, string property)
    {
        try { return Convert.ToInt32(item[property], System.Globalization.CultureInfo.InvariantCulture); }
        catch (Exception ex) when (ex is ManagementException or FormatException or InvalidCastException or OverflowException)
        { return -1; }
    }

    private static string Safe(string? value) =>
        string.IsNullOrWhiteSpace(value) ? "N/D" :
        value.Replace("[", "(").Replace("]", ")").Replace("\r", " ").Replace("\n", " ");

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        if (_shutdown is null)
            return;

        _shutdown.Cancel();
        if (_worker is not null)
        {
            try { await _worker.WaitAsync(TimeSpan.FromSeconds(6), cancellationToken).ConfigureAwait(false); }
            catch (OperationCanceledException) when (_shutdown.IsCancellationRequested) { }
            catch (TimeoutException) { SetState(DetectionModuleState.Degraded, "El inventario WMI de GPU tardó demasiado en detenerse."); }
        }

        _shutdown.Dispose();
        _shutdown = null;
        _worker = null;
    }

    private sealed record AdapterSnapshot(
        string Name,
        string PnpId,
        string DriverVersion,
        string DriverDate,
        string Status,
        int ConfigManagerErrorCode,
        string VideoMode,
        int RefreshRate);
}
