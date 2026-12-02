using System.ComponentModel;

namespace Monix.Desktop.Services.Detection;

/// <summary>
/// Reconciles the present Plug and Play device inventory using SetupAPI and
/// Configuration Manager. It is read-only and reports changes, not intent.
/// </summary>
public sealed class PnpDeviceDetectionModule : DetectionModuleBase
{
    private static readonly TimeSpan PollInterval = TimeSpan.FromSeconds(30);
    private readonly Dictionary<string, PnpDeviceEntry> _known =
        new(StringComparer.OrdinalIgnoreCase);
    private CancellationTokenSource? _shutdown;
    private Task? _worker;
    private bool _hasBaseline;

    public PnpDeviceDetectionModule()
        : base(new DetectionModuleDescriptor(
            "PNP-DEVICES",
            "Plug and Play Device Inventory",
            "HARDWARE",
            "Device identity, configuration and node state",
            "configuration",
            "SetupAPI · Configuration Manager (cfgmgr32)",
            "Read-only inventory of present PnP devices including instance ID, hardware IDs, manufacturer, device class, driver key, service, location and Configuration Manager node status. It does not install, disable or reconfigure devices.",
            ["MONITOR", "DETECT", "HARDWARE", "DRIVER", "INTEGRITY"]))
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
                var snapshot = await Task.Run(
                    PnpDeviceSnapshotCollector.Capture,
                    CancellationToken.None).ConfigureAwait(false);
                cancellationToken.ThrowIfCancellationRequested();

                var current = snapshot.Devices.ToDictionary(
                    item => item.InstanceId,
                    item => item,
                    StringComparer.OrdinalIgnoreCase);

                if (!_hasBaseline)
                {
                    _known.Clear();
                    foreach (var pair in current)
                        _known[pair.Key] = pair.Value;

                    _hasBaseline = true;
                    Publish(
                        "INFO",
                        "CONFIRMED",
                        "PNP-DEVICE-BASELINE",
                        $"[DEVICES={current.Count}] [WITH_PROBLEM={snapshot.DevicesWithProblem}] [STATUS_UNAVAILABLE={snapshot.DevicesWithoutStatus}] [SOURCE={snapshot.Source}] Inventario inicial de dispositivos PnP establecido.",
                        subcategory: "Línea base",
                        nature: "diagnostics");
                }
                else
                {
                    PublishChanges(current);
                }

                SetState(
                    DetectionModuleState.Active,
                    $"{current.Count} dispositivos presentes; {snapshot.DevicesWithProblem} con problemas PnP reportados; {snapshot.DevicesWithoutStatus} sin estado consultable; reconciliación cada {PollInterval.TotalSeconds:0} s.");
            }
            catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
            {
                break;
            }
            catch (Exception ex) when (ex is Win32Exception or UnauthorizedAccessException or InvalidOperationException or DllNotFoundException or EntryPointNotFoundException)
            {
                SetState(
                    DetectionModuleState.Degraded,
                    $"Inventario PnP no disponible: {ex.GetType().Name}: {ex.Message}");
                Publish(
                    "WARNING",
                    "CONFIRMED",
                    "PNP-CAPTURE-ERROR",
                    $"No se pudo consultar el inventario Plug and Play mediante SetupAPI/cfgmgr32: {ex.GetType().Name}: {ex.Message}",
                    subcategory: "Disponibilidad de fuente",
                    nature: "diagnostics");
            }
        }
        while (await timer.WaitForNextTickAsync(cancellationToken).ConfigureAwait(false));
    }

    private void PublishChanges(IReadOnlyDictionary<string, PnpDeviceEntry> current)
    {
        foreach (var pair in current)
        {
            if (!_known.TryGetValue(pair.Key, out var previous))
            {
                var added = pair.Value;
                var severity = IsProblematic(added) ? "WARNING" : "INFO";
                Publish(
                    severity,
                    "CONFIRMED",
                    "PNP-DEVICE-ADDED",
                    $"[NAME={Safe(PnpDeviceSnapshotCollector.DisplayName(added))}] [INSTANCE_ID={Safe(added.InstanceId)}] [CLASS={Safe(added.ClassName)}] [MANUFACTURER={Safe(added.Manufacturer)}] [DRIVER_KEY={Safe(added.DriverKey)}] [PROBLEM={FormatProblem(added)}] El dispositivo apareció en el inventario PnP.",
                    subcategory: "Hardware conectado",
                    nature: "configuration");
                continue;
            }

            var now = pair.Value;
            if (HasConfigurationChanged(previous, now))
            {
                Publish(
                    "INFO",
                    "CONFIRMED",
                    "PNP-DEVICE-CONFIGURATION-CHANGED",
                    $"[NAME={Safe(PnpDeviceSnapshotCollector.DisplayName(now))}] [INSTANCE_ID={Safe(now.InstanceId)}] [OLD_DRIVER={Safe(previous.DriverKey)}] [NEW_DRIVER={Safe(now.DriverKey)}] [OLD_SERVICE={Safe(previous.Service)}] [NEW_SERVICE={Safe(now.Service)}] Se observó un cambio en las propiedades de configuración PnP.",
                    subcategory: "Configuración de dispositivo",
                    nature: "configuration");
            }

            if (previous.DevNodeStatus != now.DevNodeStatus ||
                previous.ProblemCode != now.ProblemCode)
            {
                Publish(
                    IsProblematic(now) ? "WARNING" : "INFO",
                    "CONFIRMED",
                    "PNP-DEVICE-STATE-CHANGED",
                    $"[NAME={Safe(PnpDeviceSnapshotCollector.DisplayName(now))}] [INSTANCE_ID={Safe(now.InstanceId)}] [OLD_STATUS={FormatStatus(previous)}] [NEW_STATUS={FormatStatus(now)}] [PROBLEM={FormatProblem(now)}] Se observó un cambio en el estado del nodo de dispositivo.",
                    subcategory: "Estado del dispositivo",
                    nature: "diagnostics");
            }
        }

        foreach (var pair in _known)
        {
            if (current.ContainsKey(pair.Key))
                continue;

            Publish(
                "INFO",
                "CONFIRMED",
                "PNP-DEVICE-REMOVED",
                $"[NAME={Safe(PnpDeviceSnapshotCollector.DisplayName(pair.Value))}] [INSTANCE_ID={Safe(pair.Value.InstanceId)}] [CLASS={Safe(pair.Value.ClassName)}] El dispositivo dejó de aparecer entre los dispositivos PnP presentes. Puede tratarse de una desconexión o retirada normal.",
                subcategory: "Hardware desconectado",
                nature: "configuration");
        }

        _known.Clear();
        foreach (var pair in current)
            _known[pair.Key] = pair.Value;
    }

    private static bool HasConfigurationChanged(PnpDeviceEntry previous, PnpDeviceEntry current) =>
        !string.Equals(previous.Description, current.Description, StringComparison.OrdinalIgnoreCase) ||
        !string.Equals(previous.FriendlyName, current.FriendlyName, StringComparison.OrdinalIgnoreCase) ||
        !string.Equals(previous.Manufacturer, current.Manufacturer, StringComparison.OrdinalIgnoreCase) ||
        !string.Equals(previous.ClassName, current.ClassName, StringComparison.OrdinalIgnoreCase) ||
        !string.Equals(previous.ClassGuid, current.ClassGuid, StringComparison.OrdinalIgnoreCase) ||
        !string.Equals(previous.DriverKey, current.DriverKey, StringComparison.OrdinalIgnoreCase) ||
        !string.Equals(previous.Service, current.Service, StringComparison.OrdinalIgnoreCase) ||
        !string.Equals(previous.Location, current.Location, StringComparison.OrdinalIgnoreCase) ||
        !previous.HardwareIds.SequenceEqual(current.HardwareIds, StringComparer.OrdinalIgnoreCase);

    private static bool IsProblematic(PnpDeviceEntry device) =>
        device.HasProblem == true || device.ProblemCode.GetValueOrDefault() > 0;

    private static string FormatStatus(PnpDeviceEntry device)
    {
        if (!device.DevNodeStatus.HasValue)
            return "UNAVAILABLE";
        return $"0x{device.DevNodeStatus.Value:X8}";
    }

    private static string FormatProblem(PnpDeviceEntry device) =>
        device.ProblemCode.HasValue
            ? device.ProblemCode.Value.ToString(System.Globalization.CultureInfo.InvariantCulture)
            : "N/D";

    private static string Safe(string? value) =>
        string.IsNullOrWhiteSpace(value)
            ? "N/D"
            : value.Replace("[", "(").Replace("]", ")").Replace("\r", " ").Replace("\n", " ");

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        if (_shutdown is null)
            return;

        _shutdown.Cancel();
        if (_worker is not null)
        {
            try
            {
                await _worker.WaitAsync(TimeSpan.FromSeconds(8), cancellationToken).ConfigureAwait(false);
            }
            catch (OperationCanceledException) when (_shutdown.IsCancellationRequested)
            {
            }
            catch (TimeoutException)
            {
                SetState(DetectionModuleState.Degraded, "La enumeración SetupAPI tardó demasiado en detenerse.");
            }
        }

        _shutdown.Dispose();
        _shutdown = null;
        _worker = null;
    }
}
