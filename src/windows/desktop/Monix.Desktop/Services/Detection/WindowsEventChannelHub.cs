namespace Monix.Desktop.Services.Detection;

/// <summary>
/// Shared native Windows Event Log subscriptions for all detector consumers.
/// Each channel has an independent EventLogWatcher and persisted bookmark.
/// </summary>
public sealed class WindowsEventChannelHub : IAsyncDisposable
{
    private readonly WindowsNativeEventChannelSensor _sensor;
    private int _started;
    private int _stopped;

    public WindowsEventChannelHub(IEnumerable<string> channels)
    {
        _sensor = new WindowsNativeEventChannelSensor(channels);
    }

    public event Action<WindowsEventChannelBatch>? BatchRead;

    public IReadOnlyCollection<string> Channels => _sensor.Channels;

    public int ActiveSubscriptionCount => _sensor.ActiveSubscriptionCount;

    public int ExpectedSubscriptionCount => _sensor.Channels.Count;

    public async Task StartAsync(CancellationToken cancellationToken = default)
    {
        if (Volatile.Read(ref _stopped) != 0)
            throw new InvalidOperationException("El hub de eventos ya se ha detenido.");

        if (Interlocked.CompareExchange(ref _started, 1, 0) != 0)
            return;

        _sensor.BatchRead += Sensor_BatchRead;
        try
        {
            await _sensor.StartAsync(cancellationToken).ConfigureAwait(false);
        }
        catch
        {
            _sensor.BatchRead -= Sensor_BatchRead;
            Interlocked.Exchange(ref _started, 0);
            throw;
        }
    }

    private void Sensor_BatchRead(WindowsEventChannelBatch batch)
    {
        try
        {
            BatchRead?.Invoke(batch);
        }
        catch
        {
            // One detector consumer must never interrupt delivery to the others.
        }
    }

    public async Task StopAsync(CancellationToken cancellationToken = default)
    {
        _ = cancellationToken;
        if (Interlocked.Exchange(ref _stopped, 1) != 0)
            return;

        _sensor.BatchRead -= Sensor_BatchRead;
        await _sensor.StopAsync().ConfigureAwait(false);
    }

    public async ValueTask DisposeAsync()
    {
        await StopAsync().ConfigureAwait(false);
        await _sensor.DisposeAsync().ConfigureAwait(false);
        BatchRead = null;
        GC.SuppressFinalize(this);
    }
}

public sealed class WindowsEventChannelHubModule : DetectionModuleBase
{
    private readonly WindowsEventChannelHub _hub;
    private string _lastDetail = string.Empty;

    public WindowsEventChannelHubModule(WindowsEventChannelHub hub)
        : base(new DetectionModuleDescriptor(
            "EVENT-CHANNEL-HUB",
            "Windows Event Channel Hub",
            "DIAGNOSTICS",
            "Shared Windows Event Log capture",
            "diagnostics",
            "Windows Event Log API · native EventLogWatcher subscriptions and persistent bookmarks",
            "Subscribes only to channels available to the current user; it does not enable channels, alter retention, modify audit policy or grant privileges.",
            ["MONITOR", "CAPTURE", "DIAGNOSTIC", "INTEGRITY"]))
    {
        _hub = hub ?? throw new ArgumentNullException(nameof(hub));
    }

    protected override Task OnStartAsync(CancellationToken cancellationToken)
    {
        _hub.BatchRead += Hub_BatchRead;
        SetState(DetectionModuleState.Degraded, "Pendiente del resultado de las suscripciones nativas de Windows.");
        return _hub.StartAsync(cancellationToken);
    }

    private void Hub_BatchRead(WindowsEventChannelBatch batch)
    {
        // The sensor publishes per-channel transitions while opening watchers.
        // Do not turn temporary "Starting" states into user-visible degraded warnings;
        // the first aggregate health result is emitted once every channel has resolved.
        if (batch.Statuses.Any(status =>
                status.State.Equals("Starting", StringComparison.OrdinalIgnoreCase)))
            return;

        var enabled = batch.Statuses.Count(status =>
            status.State.Equals("Enabled", StringComparison.OrdinalIgnoreCase));
        var degraded = batch.Statuses.Count(status =>
            status.State.Equals("Degraded", StringComparison.OrdinalIgnoreCase));
        var usable = enabled + degraded;

        var state = usable == 0
            ? DetectionModuleState.Unavailable
            : enabled == batch.Statuses.Count &&
              batch.Statuses.Count > 0 &&
              degraded == 0 &&
              batch.CaptureGaps.Count == 0
                ? DetectionModuleState.Active
                : DetectionModuleState.Degraded;

        var unavailable = batch.Statuses
            .Where(status => status.State is not ("Enabled" or "Degraded"))
            .ToArray();

        var droppedEvents = batch.Statuses.Sum(status => status.DroppedEvents);
        var captureGaps = batch.Statuses.Sum(status => status.CaptureGapCount);
        var detail = $"{enabled} activas; {degraded} degradadas; {unavailable.Length} no disponibles de {batch.Statuses.Count} canales; descartes acumulados={droppedEvents}; huecos acumulados={captureGaps}";
        if (unavailable.Length > 0)
        {
            detail += "; limitaciones: " + string.Join(", ",
                unavailable.Take(6).Select(status => $"{status.Channel}: {status.State}"));
            if (unavailable.Length > 6)
                detail += $"; y {unavailable.Length - 6} más";
        }

        if (batch.CaptureGaps.Count > 0)
            detail += $"; continuidad no garantizada en {batch.CaptureGaps.Count} canal(es)";

        if (state != State || !string.Equals(detail, _lastDetail, StringComparison.Ordinal))
        {
            _lastDetail = detail;
            SetState(state, detail);

            var activeSubscriptions = _hub.ActiveSubscriptionCount;
            var expectedSubscriptions = _hub.ExpectedSubscriptionCount;
            Publish(
                state == DetectionModuleState.Unavailable ? "ERROR" :
                    state == DetectionModuleState.Degraded ? "WARNING" : "INFO",
                "CONFIRMED",
                "EVENT-CHANNEL-HUB-HEALTH",
                $"[ACTIVE_SUBSCRIPTIONS={activeSubscriptions}] [EXPECTED_SUBSCRIPTIONS={expectedSubscriptions}] " +
                $"[CAPTURE_GAPS={batch.CaptureGaps.Count}] {detail}",
                subcategory: "Salud de captura Event Log",
                source: "Windows Event Log API · native EventLogWatcher",
                requirements: "Suscripciones de lectura a canales disponibles para el usuario actual.",
                nature: "diagnostics",
                cumulativeDroppedEvents: droppedEvents,
                cumulativeCaptureGaps: captureGaps,
                activeSubscriptions: activeSubscriptions,
                expectedSubscriptions: expectedSubscriptions);
        }
    }

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        _hub.BatchRead -= Hub_BatchRead;
        await _hub.StopAsync(cancellationToken).ConfigureAwait(false);
    }

    protected override async ValueTask OnDisposeAsync() =>
        await _hub.DisposeAsync().ConfigureAwait(false);
}
