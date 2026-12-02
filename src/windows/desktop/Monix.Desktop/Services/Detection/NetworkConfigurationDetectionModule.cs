using System.Net.NetworkInformation;
using System.Net.Sockets;

namespace Monix.Desktop.Services.Detection;

/// <summary>
/// Detects adapter/interface state, addresses, default gateways and DNS configuration.
/// Native IP Helper notifications reduce latency; 5-second reconciliation remains
/// enabled because DNS-only changes are not guaranteed to emit an IP address callback.
/// </summary>
public sealed class NetworkConfigurationDetectionModule : DetectionModuleBase
{
    private static readonly TimeSpan ReconciliationInterval = TimeSpan.FromSeconds(5);
    private static readonly TimeSpan NotificationCoalesceWindow = TimeSpan.FromMilliseconds(120);

    private readonly Dictionary<string, NetworkAdapterSnapshot> _baseline =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly NetworkConfigurationChangeSensor _changeSensor = new();
    private CancellationTokenSource? _shutdown;
    private Task? _worker;
    private bool _hasBaseline;
    private NetworkConfigurationWatchStatus? _watchStatus;
    private string _lastHealthDetail = string.Empty;
    private long _lastReportedNotificationDrops;

    public NetworkConfigurationDetectionModule()
        : base(new DetectionModuleDescriptor(
            "DNS-NETWORK-CONFIG",
            "Network Configuration Monitoring",
            "NETWORK",
            "Adapters, interface addresses, default gateways and DNS configuration",
            "configuration",
            "IP Helper API · NotifyIpInterfaceChange / NotifyUnicastIpAddressChange + NetworkChange + 5-second reconciliation",
            "Native read-only notifications trigger early snapshots for interface and address changes. A 5-second reconciliation remains active for DNS changes; this module observes adapter addresses and default gateways, not the complete routing table or DNS query traffic.",
            ["MONITOR", "DETECT", "TELEMETRY", "CONFIGURATION"]))
    {
    }

    protected override Task OnStartAsync(CancellationToken cancellationToken)
    {
        _shutdown = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        _watchStatus = _changeSensor.Start();
        _worker = Task.Run(() => MonitorAsync(_shutdown.Token), CancellationToken.None);
        return Task.CompletedTask;
    }

    private async Task MonitorAsync(CancellationToken cancellationToken)
    {
        try
        {
            var firstIteration = true;
            IReadOnlyList<NetworkConfigurationNotification> notifications = [];

            while (!cancellationToken.IsCancellationRequested)
            {
                // Capture an immediate baseline at startup; only subsequent iterations
                // wait for native notifications or the periodic DNS reconciliation timer.
                if (!firstIteration)
                {
                    notifications = await _changeSensor.ReadBatchAsync(
                        ReconciliationInterval,
                        cancellationToken).ConfigureAwait(false);
                }
                firstIteration = false;

                if (notifications.Count > 0)
                {
                    await Task.Delay(NotificationCoalesceWindow, cancellationToken).ConfigureAwait(false);
                    notifications = notifications
                        .Concat(_changeSensor.DrainAvailable())
                        .OrderBy(item => item.ReceivedAtUtc)
                        .ToArray();
                }

                var capturedAtUtc = DateTimeOffset.UtcNow;
                var source = BuildObservationSource(notifications, capturedAtUtc);

                try
                {
                    var current = CaptureSnapshot();
                    if (!_hasBaseline)
                    {
                        _baseline.Clear();
                        foreach (var pair in current)
                            _baseline[pair.Key] = pair.Value;

                        _hasBaseline = true;
                        Publish(
                            "INFO",
                            "CONFIRMED",
                            "NETWORK-CONFIG-BASELINE",
                            $"[ADAPTERS={current.Count}] [SOURCE={source}] Línea base de interfaces, direcciones, puertas de enlace y DNS establecida.",
                            subcategory: "Línea base de red",
                            source: source,
                            requirements: "Acceso de lectura a las interfaces de red locales",
                            nature: "diagnostics",
                            timestamp: capturedAtUtc,
                            activeSubscriptions: _watchStatus?.ActiveNativeSubscriptions,
                            expectedSubscriptions: _watchStatus is null ? null : 2,
                            timestampQuality: DetectionTimestampQuality.SnapshotObservation);
                    }
                    else if (current.Count > 0 || _baseline.Count == 0)
                    {
                        PublishChanges(current, source, capturedAtUtc);
                    }
                    else
                    {
                        SetState(DetectionModuleState.Degraded,
                            "La consulta no devolvió adaptadores aunque existía una línea base; se conserva el último snapshot válido.");
                        Publish(
                            "WARNING",
                            "CONFIRMED",
                            "NETWORK-CONFIG-SNAPSHOT-EMPTY",
                            "La enumeración de interfaces devolvió cero adaptadores. Monix conserva la línea base anterior y no interpreta esta consulta aislada como eliminación masiva.",
                            subcategory: "Integridad de captura",
                            source: source,
                            requirements: "Enumeración de interfaces mediante NetworkInterface API",
                            nature: "diagnostics",
                            timestamp: capturedAtUtc,
                            timestampQuality: DetectionTimestampQuality.SnapshotObservation);
                    }
                }
                catch (Exception ex) when (ex is NetworkInformationException or SocketException or InvalidOperationException)
                {
                    SetState(DetectionModuleState.Degraded, ex.Message);
                    Publish(
                        "WARNING",
                        "CONFIRMED",
                        "NETWORK-CONFIG-CAPTURE-ERROR",
                        $"No se pudo consultar la configuración de red: {ex.GetType().Name}: {ex.Message}",
                        subcategory: "Disponibilidad de fuente",
                        source: source,
                        requirements: "Acceso de lectura a las interfaces de red locales",
                        nature: "diagnostics",
                        timestamp: capturedAtUtc);
                }

                UpdateHealth();
            }
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
        }
        catch (Exception ex)
        {
            SetState(DetectionModuleState.Degraded,
                $"El monitor de configuración de red terminó inesperadamente: {ex.GetType().Name}: {ex.Message}");
            Publish(
                "ERROR",
                "CONFIRMED",
                "NETWORK-CONFIG-WORKER-FAILED",
                $"El monitor de configuración de red terminó inesperadamente: {ex.GetType().Name}: {ex.Message}",
                subcategory: "Disponibilidad de fuente",
                source: "IP Helper API · network configuration notifications",
                requirements: "La captura nativa y la reconciliación deben permanecer activas",
                nature: "diagnostics");
        }
    }

    private string BuildObservationSource(
        IReadOnlyList<NetworkConfigurationNotification> notifications,
        DateTimeOffset capturedAtUtc)
    {
        if (notifications.Count == 0)
            return "NetworkInterface API · reconciliación periódica";

        var first = notifications[0];
        var sources = string.Join(", ", notifications
            .Select(item => $"{item.Source}(type={item.NotificationType})")
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .OrderBy(item => item, StringComparer.OrdinalIgnoreCase));
        var lastReceived = notifications.Max(item => item.ReceivedAtUtc);
        return $"IP Helper / NetworkChange · {sources} · {notifications.Count} notificación(es), " +
               $"primera={first.ReceivedAtUtc:O}, última={lastReceived:O}, snapshot={capturedAtUtc:O}";
    }

    private void UpdateHealth()
    {
        var status = _watchStatus ?? _changeSensor.Start();
        var drops = _changeSensor.DroppedNotifications;
        var state = status.HasFullNativeCoverage && drops == 0 && _changeSensor.IsRunning
            ? DetectionModuleState.Active
            : DetectionModuleState.Degraded;

        var detail = $"{status.Detail}; descartes de cola={drops}; reconciliación DNS cada 5 s";
        if (drops > _lastReportedNotificationDrops)
        {
            _lastReportedNotificationDrops = drops;
            Publish(
                "WARNING",
                "CONFIRMED",
                $"NETWORK-CONFIG-NOTIFICATION-LOSS-{drops}",
                $"La cola de notificaciones IP Helper ha descartado {drops} aviso(s). La reconciliación de interfaces sigue activa, pero el instante exacto de los cambios perdidos no se puede recuperar.",
                subcategory: "Continuidad de captura",
                source: "IP Helper API · bounded notification channel",
                requirements: "Suscripciones nativas activas y cola de ingestión sin desbordamiento",
                nature: "diagnostics",
                cumulativeDroppedEvents: drops,
                captureGapDetail: $"IP Helper descartó {drops} notificación(es); el snapshot periódico no reconstruye los instantes perdidos.",
                captureGapAtUtc: DateTimeOffset.UtcNow);
        }

        if (state != State || !string.Equals(detail, _lastHealthDetail, StringComparison.Ordinal))
        {
            _lastHealthDetail = detail;
            SetState(state, detail);
        }
    }

    private static Dictionary<string, NetworkAdapterSnapshot> CaptureSnapshot()
    {
        var result = new Dictionary<string, NetworkAdapterSnapshot>(StringComparer.OrdinalIgnoreCase);

        foreach (var adapter in NetworkInterface.GetAllNetworkInterfaces())
        {
            try
            {
                var properties = adapter.GetIPProperties();
                var addresses = properties.UnicastAddresses
                    .Select(item => $"{item.Address}/{item.PrefixLength}")
                    .OrderBy(item => item, StringComparer.OrdinalIgnoreCase)
                    .ToArray();

                var gateways = properties.GatewayAddresses
                    .Select(item => item.Address.ToString())
                    .Where(address => !string.IsNullOrWhiteSpace(address))
                    .Distinct(StringComparer.OrdinalIgnoreCase)
                    .OrderBy(address => address, StringComparer.OrdinalIgnoreCase)
                    .ToArray();

                var dns = properties.DnsAddresses
                    .Select(address => address.ToString())
                    .Where(address => !string.IsNullOrWhiteSpace(address))
                    .Distinct(StringComparer.OrdinalIgnoreCase)
                    .OrderBy(address => address, StringComparer.OrdinalIgnoreCase)
                    .ToArray();

                var dhcp = "N/D";
                try
                {
                    dhcp = properties.GetIPv4Properties()?.IsDhcpEnabled == true ? "Enabled" : "Disabled";
                }
                catch (NetworkInformationException)
                {
                }
                catch (InvalidOperationException)
                {
                }

                var snapshot = new NetworkAdapterSnapshot(
                    adapter.Name,
                    adapter.Description,
                    adapter.NetworkInterfaceType.ToString(),
                    adapter.OperationalStatus.ToString(),
                    string.Join("; ", addresses),
                    string.Join("; ", gateways),
                    string.Join("; ", dns),
                    properties.DnsSuffix ?? string.Empty,
                    dhcp);

                result[adapter.Id] = snapshot;
            }
            catch (Exception ex) when (ex is NetworkInformationException or InvalidOperationException or SocketException)
            {
                // A single adapter becoming unavailable must not hide other adapters.
            }
        }

        return result;
    }

    private void PublishChanges(
        IReadOnlyDictionary<string, NetworkAdapterSnapshot> current,
        string source,
        DateTimeOffset timestamp)
    {
        foreach (var pair in current)
        {
            if (!_baseline.TryGetValue(pair.Key, out var previous))
            {
                PublishSnapshotEvent("ADDED", pair.Key, pair.Value, null, source, timestamp);
                continue;
            }

            if (previous != pair.Value)
                PublishSnapshotEvent("CHANGED", pair.Key, pair.Value, previous, source, timestamp);
        }

        foreach (var pair in _baseline)
        {
            if (!current.ContainsKey(pair.Key))
                PublishSnapshotEvent("REMOVED", pair.Key, pair.Value, null, source, timestamp);
        }

        _baseline.Clear();
        foreach (var pair in current)
            _baseline[pair.Key] = pair.Value;
    }

    private void PublishSnapshotEvent(
        string operation,
        string adapterId,
        NetworkAdapterSnapshot current,
        NetworkAdapterSnapshot? previous,
        string source,
        DateTimeOffset timestamp)
    {
        var configurationChanged =
            previous is not null &&
            (!string.Equals(previous.DnsServers, current.DnsServers, StringComparison.Ordinal) ||
             !string.Equals(previous.DnsSuffix, current.DnsSuffix, StringComparison.Ordinal) ||
             !string.Equals(previous.Gateways, current.Gateways, StringComparison.Ordinal) ||
             !string.Equals(previous.Addresses, current.Addresses, StringComparison.Ordinal) ||
             !string.Equals(previous.Dhcp, current.Dhcp, StringComparison.Ordinal));

        var severity = configurationChanged ? "WARNING" : "INFO";
        var safeId = adapterId.Length > 12 ? adapterId[..12] : adapterId;
        Publish(
            severity,
            "CONFIRMED",
            operation switch
            {
                "ADDED" => "NETWORK-ADAPTER-ADDED",
                "REMOVED" => "NETWORK-ADAPTER-REMOVED",
                _ => configurationChanged ? "NETWORK-CONFIG-CHANGED" : "NETWORK-ADAPTER-STATE"
            },
            $"[OPERATION={operation}] [ADAPTER_ID={safeId}] [NAME={Sanitize(current.Name)}] " +
            $"[DESCRIPTION={Sanitize(current.Description)}] [TYPE={current.Type}] [STATUS={current.Status}] " +
            $"[IP_ADDRESSES={Sanitize(current.Addresses)}] [GATEWAYS={Sanitize(current.Gateways)}] " +
            $"[DNS_SERVERS={Sanitize(current.DnsServers)}] [DNS_SUFFIX={Sanitize(current.DnsSuffix)}] [DHCP={current.Dhcp}] " +
            (previous is null ? string.Empty :
                $"[PREVIOUS_STATUS={previous.Status}] [PREVIOUS_IP_ADDRESSES={Sanitize(previous.Addresses)}] " +
                $"[PREVIOUS_GATEWAYS={Sanitize(previous.Gateways)}] [PREVIOUS_DNS_SERVERS={Sanitize(previous.DnsServers)}] " +
                $"[PREVIOUS_DNS_SUFFIX={Sanitize(previous.DnsSuffix)}] [PREVIOUS_DHCP={previous.Dhcp}]"),
            "NETWORK",
            configurationChanged ? "Cambios en direcciones o resolución DNS" : "Estado de adaptador de red",
            source,
            "La consulta es local y no demuestra conectividad externa ni actividad de red por proceso.",
            "configuration",
            timestamp,
            activeSubscriptions: _watchStatus?.ActiveNativeSubscriptions,
            expectedSubscriptions: _watchStatus is null ? null : 2,
            timestampQuality: DetectionTimestampQuality.SnapshotObservation);
    }

    private static string Sanitize(string value)
    {
        if (string.IsNullOrWhiteSpace(value))
            return "N/D";

        return value.Replace("[", "(", StringComparison.Ordinal)
            .Replace("]", ")", StringComparison.Ordinal)
            .Replace("\r", " ", StringComparison.Ordinal)
            .Replace("\n", " ", StringComparison.Ordinal);
    }

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        if (_shutdown is null)
            return;

        _shutdown.Cancel();
        await _changeSensor.DisposeAsync().ConfigureAwait(false);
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
                SetState(DetectionModuleState.Degraded,
                    "La captura de configuración de red tardó demasiado en detenerse.");
            }
        }

        _shutdown.Dispose();
        _shutdown = null;
        _worker = null;
    }

    private sealed record NetworkAdapterSnapshot(
        string Name,
        string Description,
        string Type,
        string Status,
        string Addresses,
        string Gateways,
        string DnsServers,
        string DnsSuffix,
        string Dhcp);
}
