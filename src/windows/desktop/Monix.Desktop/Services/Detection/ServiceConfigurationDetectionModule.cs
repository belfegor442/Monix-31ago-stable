using Microsoft.Win32;
using System.Globalization;
using System.IO;
using System.Security;

namespace Monix.Desktop.Services.Detection;

public sealed record ServiceConfigurationSnapshot(
    string Name,
    string DisplayName,
    string ImagePath,
    string StartMode,
    string ServiceType,
    string Account,
    string ServiceDll)
{
    public string ConfigurationFingerprint => string.Join("|",
        Normalize(ImagePath), Normalize(StartMode), Normalize(ServiceType),
        Normalize(Account), Normalize(ServiceDll));

    private static string Normalize(string value) => value.Trim().ToUpperInvariant();
}

/// <summary>
/// Read-only inventory of SCM service configuration stored under the active
/// ControlSet. Detects additions, removals and material configuration changes.
/// It does not start/stop services, write registry values or inspect binaries.
/// </summary>
public sealed class ServiceConfigurationDetectionModule : DetectionModuleBase
{
    private static readonly TimeSpan PollInterval = TimeSpan.FromSeconds(10);
    private const string ServicesPath = @"SYSTEM\CurrentControlSet\Services";
    private readonly Dictionary<string, ServiceConfigurationSnapshot> _known =
        new(StringComparer.OrdinalIgnoreCase);
    private CancellationTokenSource? _shutdown;
    private Task? _worker;
    private bool _hasBaseline;

    public ServiceConfigurationDetectionModule()
        : base(new DetectionModuleDescriptor(
            "SERVICE-CONFIGURATION",
            "Service Configuration Inventory",
            "SERVICES",
            "Service installation and configuration",
            "configuration",
            "Windows Registry · read-only service configuration inventory",
            "Reads service configuration from HKLM SYSTEM CurrentControlSet. Changes are detected by 10-second snapshots; short-lived changes may be missed. No service or registry settings are modified.",
            ["MONITOR", "DETECT", "INTEGRITY", "CONFIGURATION"]))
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
                var current = CaptureSnapshot(out var inaccessible);
                if (!_hasBaseline)
                {
                    foreach (var item in current)
                        _known[item.Key] = item.Value;
                    _hasBaseline = true;
                    Publish("INFO", "CONFIRMED", "SERVICE-CONFIGURATION-BASELINE",
                        $"Inventario inicial establecido: {current.Count:N0} servicios; claves no accesibles: {inaccessible:N0}.",
                        subcategory: "Línea base", nature: "diagnostics",
                        timestampQuality: DetectionTimestampQuality.PollingObservation);
                }
                else
                {
                    PublishChanges(current);
                }

                var nextState = inaccessible == 0
                    ? DetectionModuleState.Active
                    : current.Count > 0 ? DetectionModuleState.Degraded : DetectionModuleState.Unavailable;
                var detail = $"{current.Count:N0} servicios inventariados; {inaccessible:N0} claves no accesibles; intervalo 10 s";
                if (State != nextState)
                    SetState(nextState, detail);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                       SecurityException or InvalidOperationException)
            {
                SetState(DetectionModuleState.Degraded, ex.Message);
                Publish("WARNING", "CONFIRMED", "SERVICE-CONFIGURATION-CAPTURE-ERROR",
                    $"No se pudo completar el inventario de servicios: {ex.GetType().Name}: {ex.Message}",
                    subcategory: "Disponibilidad de fuente", nature: "diagnostics");
            }
        }
        while (await timer.WaitForNextTickAsync(cancellationToken).ConfigureAwait(false));
    }

    private static Dictionary<string, ServiceConfigurationSnapshot> CaptureSnapshot(out int inaccessible)
    {
        var result = new Dictionary<string, ServiceConfigurationSnapshot>(StringComparer.OrdinalIgnoreCase);
        inaccessible = 0;
        using var root = Registry.LocalMachine.OpenSubKey(ServicesPath, writable: false)
            ?? throw new UnauthorizedAccessException("No se pudo leer el inventario de servicios de Windows.");

        foreach (var serviceName in root.GetSubKeyNames())
        {
            try
            {
                using var service = root.OpenSubKey(serviceName, writable: false);
                if (service is null)
                {
                    inaccessible++;
                    continue;
                }

                var displayName = ReadString(service, "DisplayName");
                var imagePath = ReadString(service, "ImagePath");
                var start = ReadDword(service, "Start");
                var type = ReadDword(service, "Type");
                var account = ReadString(service, "ObjectName");
                var serviceDll = string.Empty;
                using (var parameters = service.OpenSubKey("Parameters", writable: false))
                {
                    if (parameters is not null)
                        serviceDll = ReadString(parameters, "ServiceDll");
                }

                result[serviceName] = new ServiceConfigurationSnapshot(
                    serviceName,
                    string.IsNullOrWhiteSpace(displayName) ? serviceName : displayName,
                    imagePath,
                    start switch { 0 => "BOOT", 1 => "SYSTEM", 2 => "AUTOMATIC", 3 => "MANUAL", 4 => "DISABLED", _ => "UNKNOWN" },
                    type switch
                    {
                        1 => "KERNEL_DRIVER",
                        2 => "FILE_SYSTEM_DRIVER",
                        16 => "OWN_PROCESS",
                        32 => "SHARED_PROCESS",
                        _ => type.ToString(CultureInfo.InvariantCulture)
                    },
                    account,
                    serviceDll);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                       SecurityException)
            {
                inaccessible++;
            }
        }

        return result;
    }

    private static string ReadString(RegistryKey key, string name)
    {
        try
        {
            return key.GetValue(name, string.Empty, RegistryValueOptions.DoNotExpandEnvironmentNames)?.ToString() ?? string.Empty;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or SecurityException)
        {
            return string.Empty;
        }
    }

    private static int ReadDword(RegistryKey key, string name)
    {
        try
        {
            return Convert.ToInt32(key.GetValue(name, 0), CultureInfo.InvariantCulture);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                   InvalidCastException or FormatException or OverflowException)
        {
            return -1;
        }
    }

    private void PublishChanges(IReadOnlyDictionary<string, ServiceConfigurationSnapshot> current)
    {
        foreach (var pair in current)
        {
            if (!_known.TryGetValue(pair.Key, out var previous))
            {
                var item = pair.Value;
                Publish(
                    item.StartMode is "BOOT" or "SYSTEM" or "AUTOMATIC" ? "WARNING" : "INFO",
                    "CONFIRMED",
                    "SERVICE-CONFIGURATION-ADDED",
                    $"Se ha registrado un servicio nuevo: {item.DisplayName}. Inicio: {item.StartMode}; tipo: {item.ServiceType}; ejecutable configurado: {DisplayPath(item.ImagePath, item.ServiceDll)}.",
                    subcategory: "Servicio añadido", nature: "configuration",
                    source: "Windows service registry inventory",
                    requirements: "Lectura de la configuración de servicios; detección por sondeo de 10 segundos.",
                    timestampQuality: DetectionTimestampQuality.PollingObservation);
                continue;
            }

            if (string.Equals(previous.ConfigurationFingerprint, pair.Value.ConfigurationFingerprint, StringComparison.Ordinal))
                continue;

            var changed = new List<string>();
            AddChange(changed, "ruta de ejecución", previous.ImagePath, pair.Value.ImagePath);
            AddChange(changed, "modo de inicio", previous.StartMode, pair.Value.StartMode);
            AddChange(changed, "tipo", previous.ServiceType, pair.Value.ServiceType);
            AddChange(changed, "cuenta", previous.Account, pair.Value.Account);
            AddChange(changed, "biblioteca del servicio", previous.ServiceDll, pair.Value.ServiceDll);

            Publish("WARNING", "CONFIRMED", "SERVICE-CONFIGURATION-CHANGED",
                $"Ha cambiado la configuración del servicio {pair.Value.DisplayName}: {string.Join("; ", changed)}.",
                subcategory: "Configuración modificada", nature: "configuration",
                source: "Windows service registry inventory",
                requirements: "Lectura de la configuración de servicios; detección por sondeo de 10 segundos.",
                timestampQuality: DetectionTimestampQuality.PollingObservation);
        }

        foreach (var pair in _known)
        {
            if (current.ContainsKey(pair.Key))
                continue;

            Publish("WARNING", "CONFIRMED", "SERVICE-CONFIGURATION-REMOVED",
                $"El servicio {pair.Value.DisplayName} ya no aparece en el inventario de configuración.",
                subcategory: "Servicio eliminado", nature: "configuration",
                source: "Windows service registry inventory",
                requirements: "Lectura de la configuración de servicios; detección por sondeo de 10 segundos.",
                timestampQuality: DetectionTimestampQuality.PollingObservation);
        }

        _known.Clear();
        foreach (var pair in current)
            _known[pair.Key] = pair.Value;
    }

    private static void AddChange(List<string> changes, string label, string before, string after)
    {
        if (!string.Equals(before, after, StringComparison.OrdinalIgnoreCase))
            changes.Add($"{label}: «{Limit(before)}» → «{Limit(after)}»");
    }

    private static string DisplayPath(string imagePath, string serviceDll)
    {
        var value = string.IsNullOrWhiteSpace(imagePath) ? serviceDll : imagePath;
        return string.IsNullOrWhiteSpace(value) ? "no disponible" : Limit(value);
    }

    private static string Limit(string value) =>
        string.IsNullOrWhiteSpace(value) ? "no disponible" :
        value.Length > 240 ? value[..240] + "…" : value;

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
                SetState(DetectionModuleState.Degraded, "El inventario de servicios tardó demasiado en detenerse.");
            }
        }

        _shutdown.Dispose();
        _shutdown = null;
        _worker = null;
    }
}
