using System.Collections.ObjectModel;

namespace Monix.Desktop.Services.Detection;

public enum DetectionModuleState
{
    Stopped,
    Starting,
    Active,
    Degraded,
    Unavailable
}

public enum DetectionTimestampQuality
{
    CaptureTimeFallback,
    NativeEventTimestamp,
    VerifiedProcessStartTime,
    SnapshotObservation,
    PollingObservation
}

public sealed record DetectionModuleDescriptor(
    string Id,
    string Name,
    string Category,
    string Subcategory,
    string Nature,
    string Source,
    string Requirements,
    IReadOnlyList<string> Functions);

public sealed record DetectionRecord(
    DateTimeOffset Timestamp,
    string ModuleId,
    string Category,
    string Subcategory,
    string Nature,
    string Severity,
    string Confidence,
    string Source,
    string Requirements,
    string Id,
    string Message)
{
    /// <summary>Unique identity assigned when this normalized event enters Monix.</summary>
    public string EventUid { get; init; } = Guid.NewGuid().ToString("N");

    /// <summary>UTC time at which Monix received and normalized this event.</summary>
    public DateTimeOffset CapturedAtUtc { get; init; } = DateTimeOffset.UtcNow;

    /// <summary>Describes whether Timestamp came from a source or is only an observation fallback.</summary>
    public DetectionTimestampQuality TimestampQuality { get; init; } =
        DetectionTimestampQuality.CaptureTimeFallback;

    /// <summary>Optional identity shared by events correlated into one activity.</summary>
    public string? CorrelationId { get; init; }

    /// <summary>Optional stable process-instance identity; never inferred from PID alone.</summary>
    public string? ProcessIdentity { get; init; }

    /// <summary>Stable identity supplied by the native source; never inferred from event text.</summary>
    public string? NativeEventIdentity { get; init; }

    /// <summary>Native event channel or log name when the source exposes one.</summary>
    public string? NativeEventChannel { get; init; }

    /// <summary>Native provider name when the source exposes one.</summary>
    public string? NativeEventProvider { get; init; }

    /// <summary>Native event identifier when the source exposes one.</summary>
    public string? NativeEventId { get; init; }

    /// <summary>Cumulative source-reported dropped-event count, when available.</summary>
    public long? CumulativeDroppedEvents { get; init; }

    /// <summary>Cumulative source-reported capture gaps, when available.</summary>
    public long? CumulativeCaptureGaps { get; init; }

    /// <summary>Observed count of active native subscriptions; null means not reported.</summary>
    public int? ActiveSubscriptions { get; init; }

    /// <summary>Expected native subscription count; zero is distinct from unknown.</summary>
    public int? ExpectedSubscriptions { get; init; }

    /// <summary>Explicit source-reported continuity gap; never inferred from event text.</summary>
    public string? CaptureGapDetail { get; init; }

    /// <summary>UTC time at which the source identified the continuity gap.</summary>
    public DateTimeOffset? CaptureGapAtUtc { get; init; }

    /// <summary>Optional actor identity only when the capture source can verify it.</summary>
    public string? ActorIdentity { get; init; }
}

public interface IDetectionModule : IAsyncDisposable
{
    DetectionModuleDescriptor Descriptor { get; }
    DetectionModuleState State { get; }
    event Action<DetectionRecord>? DetectionRaised;
    event Action<DetectionModuleState, string?>? StateChanged;
    Task StartAsync(CancellationToken cancellationToken = default);
    Task StopAsync(CancellationToken cancellationToken = default);
}

public abstract class DetectionModuleBase : IDetectionModule
{
    private int _state = (int)DetectionModuleState.Stopped;
    private int _disposed;

    protected DetectionModuleBase(DetectionModuleDescriptor descriptor)
    {
        Descriptor = descriptor;
    }

    public DetectionModuleDescriptor Descriptor { get; }
    public DetectionModuleState State => (DetectionModuleState)Volatile.Read(ref _state);

    public event Action<DetectionRecord>? DetectionRaised;
    public event Action<DetectionModuleState, string?>? StateChanged;

    public async Task StartAsync(CancellationToken cancellationToken = default)
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        if (State is DetectionModuleState.Active or DetectionModuleState.Starting)
            return;

        SetState(DetectionModuleState.Starting);
        try
        {
            await OnStartAsync(cancellationToken).ConfigureAwait(false);
            if (State == DetectionModuleState.Starting)
                SetState(DetectionModuleState.Active);
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
            SetState(DetectionModuleState.Stopped);
            throw;
        }
        catch (Exception ex)
        {
            SetState(DetectionModuleState.Unavailable, ex.Message);
            Publish(
                "ERROR",
                "CONFIRMED",
                "MODULE-START",
                $"{Descriptor.Name} no pudo iniciarse: {ex.GetType().Name}: {ex.Message}",
                Descriptor.Category,
                "Inicialización");
        }
    }

    public async Task StopAsync(CancellationToken cancellationToken = default)
    {
        if (State == DetectionModuleState.Stopped)
            return;

        try
        {
            await OnStopAsync(cancellationToken).ConfigureAwait(false);
            SetState(DetectionModuleState.Stopped);
        }
        catch (Exception ex)
        {
            SetState(DetectionModuleState.Degraded, ex.Message);
            Publish(
                "WARNING",
                "CONFIRMED",
                "MODULE-STOP",
                $"{Descriptor.Name} no se detuvo limpiamente: {ex.GetType().Name}: {ex.Message}",
                Descriptor.Category,
                "Cierre");
        }
    }

    protected abstract Task OnStartAsync(CancellationToken cancellationToken);
    protected abstract Task OnStopAsync(CancellationToken cancellationToken);

    protected void SetState(DetectionModuleState state, string? detail = null)
    {
        Interlocked.Exchange(ref _state, (int)state);
        StateChanged?.Invoke(state, detail);
    }

    protected void Publish(
        string severity,
        string confidence,
        string id,
        string message,
        string? category = null,
        string? subcategory = null,
        string? source = null,
        string? requirements = null,
        string? nature = null,
        DateTimeOffset? timestamp = null,
        string? processIdentity = null,
        string? nativeEventIdentity = null,
        string? nativeEventChannel = null,
        string? nativeEventProvider = null,
        string? nativeEventId = null,
        long? cumulativeDroppedEvents = null,
        long? cumulativeCaptureGaps = null,
        int? activeSubscriptions = null,
        int? expectedSubscriptions = null,
        string? captureGapDetail = null,
        DateTimeOffset? captureGapAtUtc = null,
        DetectionTimestampQuality timestampQuality = DetectionTimestampQuality.CaptureTimeFallback)
    {
        DetectionRaised?.Invoke(new DetectionRecord(
            timestamp ?? DateTimeOffset.Now,
            Descriptor.Id,
            category ?? Descriptor.Category,
            subcategory ?? Descriptor.Subcategory,
            nature ?? Descriptor.Nature,
            severity,
            confidence,
            source ?? Descriptor.Source,
            requirements ?? Descriptor.Requirements,
            id,
            message)
        {
            ProcessIdentity = processIdentity,
            NativeEventIdentity = nativeEventIdentity,
            NativeEventChannel = nativeEventChannel,
            NativeEventProvider = nativeEventProvider,
            NativeEventId = nativeEventId,
            CumulativeDroppedEvents = cumulativeDroppedEvents,
            CumulativeCaptureGaps = cumulativeCaptureGaps,
            ActiveSubscriptions = activeSubscriptions,
            ExpectedSubscriptions = expectedSubscriptions,
            CaptureGapDetail = captureGapDetail,
            CaptureGapAtUtc = captureGapAtUtc,
            TimestampQuality = timestampQuality
        });
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0)
            return;

        await StopAsync().ConfigureAwait(false);
        await OnDisposeAsync().ConfigureAwait(false);
        GC.SuppressFinalize(this);
    }

    protected virtual ValueTask OnDisposeAsync() => ValueTask.CompletedTask;
}

public sealed class DetectionModuleRegistry : IAsyncDisposable
{
    private readonly Dictionary<string, IDetectionModule> _modules = new(StringComparer.OrdinalIgnoreCase);
    private readonly object _sync = new();

    public IReadOnlyCollection<IDetectionModule> Modules
    {
        get
        {
            lock (_sync)
                return new ReadOnlyCollection<IDetectionModule>(_modules.Values.ToArray());
        }
    }

    public void Register(IDetectionModule module)
    {
        ArgumentNullException.ThrowIfNull(module);
        lock (_sync)
        {
            if (!_modules.TryAdd(module.Descriptor.Id, module))
                throw new InvalidOperationException($"El módulo '{module.Descriptor.Id}' ya está registrado.");
        }
    }

    public async Task StartAllAsync(CancellationToken cancellationToken = default)
    {
        foreach (var module in Modules)
        {
            cancellationToken.ThrowIfCancellationRequested();
            await module.StartAsync(cancellationToken).ConfigureAwait(false);
        }
    }

    public async Task StopAllAsync(CancellationToken cancellationToken = default)
    {
        foreach (var module in Modules.Reverse())
        {
            cancellationToken.ThrowIfCancellationRequested();
            await module.StopAsync(cancellationToken).ConfigureAwait(false);
        }
    }

    public async ValueTask DisposeAsync()
    {
        foreach (var module in Modules.Reverse())
            await module.DisposeAsync().ConfigureAwait(false);
        lock (_sync)
            _modules.Clear();
    }
}