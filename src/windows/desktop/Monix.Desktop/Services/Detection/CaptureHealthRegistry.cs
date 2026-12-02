using System.Collections.ObjectModel;

namespace Monix.Desktop.Services.Detection;

/// <summary>
/// Immutable point-in-time view of one registered detection module's capture health.
/// Counters are cumulative for the lifetime of the Monix process.
/// </summary>
public sealed record CaptureHealthSnapshot(
    string ModuleId,
    string ModuleName,
    string Category,
    string Source,
    string Requirements,
    DetectionModuleState State,
    string? StateDetail,
    DateTimeOffset RegisteredAtUtc,
    DateTimeOffset? StartedAtUtc,
    DateTimeOffset LastStateChangeAtUtc,
    DateTimeOffset LastUpdatedAtUtc,
    DateTimeOffset? LastEventAtUtc,
    string? LastEventId,
    string? LastEventSource,
    long ObservedEvents,
    long DroppedEvents,
    long CaptureGapCount,
    DateTimeOffset? LastCaptureGapAtUtc,
    string? LastCaptureGapDetail,
    int? ActiveSubscriptions,
    int? ExpectedSubscriptions);

/// <summary>
/// Thread-safe, module-level registry of capture health. It records only information
/// explicitly reported by a detection module or one of its capture sources.
/// </summary>
public sealed class CaptureHealthRegistry
{
    private readonly object _sync = new();
    private readonly Dictionary<string, Entry> _entries = new(StringComparer.OrdinalIgnoreCase);
    private readonly Func<DateTimeOffset> _utcNow;

    public CaptureHealthRegistry(Func<DateTimeOffset>? utcNow = null)
    {
        _utcNow = utcNow ?? (() => DateTimeOffset.UtcNow);
    }

    public void RegisterModule(DetectionModuleDescriptor descriptor, DetectionModuleState initialState)
    {
        ArgumentNullException.ThrowIfNull(descriptor);

        var now = UtcNow();
        lock (_sync)
        {
            if (_entries.ContainsKey(descriptor.Id))
                throw new InvalidOperationException($"El módulo '{descriptor.Id}' ya tiene un registro de salud.");

            _entries.Add(descriptor.Id, new Entry(
                descriptor,
                initialState,
                now,
                initialState is DetectionModuleState.Starting or DetectionModuleState.Active or
                    DetectionModuleState.Degraded
                    ? now
                    : null));
        }
    }

    /// <summary>
    /// Updates the module's authoritative lifecycle state. Repeated identical state
    /// notifications do not move LastStateChangeAtUtc.
    /// </summary>
    public bool UpdateModuleState(string moduleId, DetectionModuleState state, string? detail = null)
    {
        var now = UtcNow();
        lock (_sync)
        {
            if (!_entries.TryGetValue(moduleId, out var entry))
                return false;

            if (entry.State == state && string.Equals(entry.StateDetail, detail, StringComparison.Ordinal))
                return false;

            if (entry.State != state)
            {
                entry.State = state;
                entry.LastStateChangeAtUtc = now;

                if (state is DetectionModuleState.Starting or DetectionModuleState.Active or
                    DetectionModuleState.Degraded)
                {
                    entry.StartedAtUtc ??= now;
                }
            }

            entry.StateDetail = detail;
            entry.LastUpdatedAtUtc = now;
            return true;
        }
    }

    /// <summary>Records a successfully normalized event without changing its evidence timestamp.</summary>
    public bool RecordDetection(DetectionRecord record)
    {
        ArgumentNullException.ThrowIfNull(record);

        if (record.CumulativeDroppedEvents < 0)
            throw new ArgumentOutOfRangeException(nameof(record), "El contador de descartes no puede ser negativo.");
        if (record.CumulativeCaptureGaps < 0)
            throw new ArgumentOutOfRangeException(nameof(record), "El contador de huecos de captura no puede ser negativo.");
        if (record.ActiveSubscriptions < 0)
            throw new ArgumentOutOfRangeException(nameof(record), "Las suscripciones activas no pueden ser negativas.");
        if (record.ExpectedSubscriptions < 0)
            throw new ArgumentOutOfRangeException(nameof(record), "Las suscripciones esperadas no pueden ser negativas.");
        if (record.ActiveSubscriptions.HasValue && record.ExpectedSubscriptions.HasValue &&
            record.ActiveSubscriptions.Value > record.ExpectedSubscriptions.Value)
        {
            throw new ArgumentException("Las suscripciones activas no pueden superar las esperadas.", nameof(record));
        }

        lock (_sync)
        {
            if (!_entries.TryGetValue(record.ModuleId, out var entry))
                return false;

            entry.ObservedEvents = checked(entry.ObservedEvents + 1);
            if (entry.LastEventAtUtc is null || record.CapturedAtUtc > entry.LastEventAtUtc)
            {
                entry.LastEventAtUtc = record.CapturedAtUtc.ToUniversalTime();
                entry.LastEventId = record.Id;
                entry.LastEventSource = record.Source;
            }

            if (record.CumulativeDroppedEvents is { } dropped)
                entry.DroppedEvents = Math.Max(entry.DroppedEvents, dropped);

            if (record.ActiveSubscriptions.HasValue || record.ExpectedSubscriptions.HasValue)
            {
                entry.ActiveSubscriptions = record.ActiveSubscriptions;
                entry.ExpectedSubscriptions = record.ExpectedSubscriptions;
            }

            if (record.CumulativeCaptureGaps is { } cumulativeGaps)
            {
                if (cumulativeGaps > entry.CaptureGapCount)
                {
                    entry.CaptureGapCount = cumulativeGaps;
                    entry.LastCaptureGapAtUtc = (record.CaptureGapAtUtc ?? record.CapturedAtUtc).ToUniversalTime();
                    entry.LastCaptureGapDetail = record.CaptureGapDetail ??
                        $"La fuente informó {cumulativeGaps} discontinuidades de captura acumuladas.";
                }
            }
            else if (!string.IsNullOrWhiteSpace(record.CaptureGapDetail))
            {
                entry.CaptureGapCount = checked(entry.CaptureGapCount + 1);
                entry.LastCaptureGapAtUtc = (record.CaptureGapAtUtc ?? record.CapturedAtUtc).ToUniversalTime();
                entry.LastCaptureGapDetail = record.CaptureGapDetail;
            }

            entry.LastUpdatedAtUtc = UtcNow();

            return true;
        }
    }

    /// <summary>
    /// Reports the source's cumulative dropped-event counter. Decreases are ignored
    /// so a source restart cannot make the process-lifetime counter move backwards.
    /// </summary>
    public bool ReportDroppedEvents(string moduleId, long cumulativeDroppedEvents)
    {
        if (cumulativeDroppedEvents < 0)
            throw new ArgumentOutOfRangeException(nameof(cumulativeDroppedEvents));

        lock (_sync)
        {
            if (!_entries.TryGetValue(moduleId, out var entry))
                return false;

            if (cumulativeDroppedEvents <= entry.DroppedEvents)
                return true;

            entry.DroppedEvents = cumulativeDroppedEvents;
            entry.LastUpdatedAtUtc = UtcNow();
            return true;
        }
    }

    /// <summary>Records an explicit continuity gap reported by an actual capture source.</summary>
    public bool ReportCaptureGap(string moduleId, string detail, DateTimeOffset? occurredAtUtc = null)
    {
        if (string.IsNullOrWhiteSpace(detail))
            throw new ArgumentException("El detalle del hueco de captura no puede estar vacío.", nameof(detail));

        lock (_sync)
        {
            if (!_entries.TryGetValue(moduleId, out var entry))
                return false;

            var now = UtcNow();
            entry.CaptureGapCount = checked(entry.CaptureGapCount + 1);
            entry.LastCaptureGapAtUtc = (occurredAtUtc ?? now).ToUniversalTime();
            entry.LastCaptureGapDetail = detail;
            entry.LastUpdatedAtUtc = now;
            return true;
        }
    }

    /// <summary>
    /// Reports real native subscription counts. Null means the module has not
    /// supplied this capability metric; zero is an observed zero, not "unknown".
    /// </summary>
    public bool ReportSubscriptionHealth(string moduleId, int? activeSubscriptions, int? expectedSubscriptions)
    {
        if (activeSubscriptions < 0)
            throw new ArgumentOutOfRangeException(nameof(activeSubscriptions));
        if (expectedSubscriptions < 0)
            throw new ArgumentOutOfRangeException(nameof(expectedSubscriptions));
        if (activeSubscriptions.HasValue && expectedSubscriptions.HasValue &&
            activeSubscriptions.Value > expectedSubscriptions.Value)
        {
            throw new ArgumentException("Las suscripciones activas no pueden superar las esperadas.");
        }

        lock (_sync)
        {
            if (!_entries.TryGetValue(moduleId, out var entry))
                return false;

            entry.ActiveSubscriptions = activeSubscriptions;
            entry.ExpectedSubscriptions = expectedSubscriptions;
            entry.LastUpdatedAtUtc = UtcNow();
            return true;
        }
    }

    public bool TryGetSnapshot(string moduleId, out CaptureHealthSnapshot? snapshot)
    {
        lock (_sync)
        {
            if (!_entries.TryGetValue(moduleId, out var entry))
            {
                snapshot = null;
                return false;
            }

            snapshot = entry.ToSnapshot();
            return true;
        }
    }

    public IReadOnlyList<CaptureHealthSnapshot> GetSnapshot()
    {
        lock (_sync)
        {
            var snapshots = _entries.Values
                .Select(entry => entry.ToSnapshot())
                .OrderBy(snapshot => snapshot.ModuleId, StringComparer.OrdinalIgnoreCase)
                .ToArray();

            return new ReadOnlyCollection<CaptureHealthSnapshot>(snapshots);
        }
    }

    public string GetSummary()
    {
        lock (_sync)
        {
            var total = _entries.Count;
            var active = _entries.Values.Count(entry => entry.State == DetectionModuleState.Active);
            var degraded = _entries.Values.Count(entry => entry.State == DetectionModuleState.Degraded);
            var unavailable = _entries.Values.Count(entry => entry.State == DetectionModuleState.Unavailable);
            var starting = _entries.Values.Count(entry => entry.State == DetectionModuleState.Starting);
            var stopped = _entries.Values.Count(entry => entry.State == DetectionModuleState.Stopped);
            var drops = _entries.Values.Sum(entry => entry.DroppedEvents);
            var gaps = _entries.Values.Sum(entry => entry.CaptureGapCount);

            return $"CAPTURE SOURCES: {total} · ACTIVE {active} · DEGRADED {degraded} · " +
                   $"UNAVAILABLE {unavailable} · STARTING {starting} · STOPPED {stopped} · " +
                   $"DROPPED {drops} · GAPS {gaps}";
        }
    }

    /// <summary>Human-readable per-module state and evidence details for diagnostics.</summary>
    public string GetDetails()
    {
        lock (_sync)
        {
            if (_entries.Count == 0)
                return "No hay fuentes de captura registradas.";

            return string.Join(Environment.NewLine, _entries.Values
                .OrderBy(entry => entry.State switch
                {
                    DetectionModuleState.Unavailable => 0,
                    DetectionModuleState.Degraded => 1,
                    DetectionModuleState.Starting => 2,
                    DetectionModuleState.Active => 3,
                    _ => 4
                })
                .ThenBy(entry => entry.Descriptor.Id, StringComparer.OrdinalIgnoreCase)
                .Select(entry =>
                {
                    var subscriptions = entry.ActiveSubscriptions.HasValue || entry.ExpectedSubscriptions.HasValue
                        ? $" · suscripciones={entry.ActiveSubscriptions?.ToString() ?? "N/D"}/{entry.ExpectedSubscriptions?.ToString() ?? "N/D"}"
                        : string.Empty;
                    var lastEvent = entry.LastEventAtUtc.HasValue
                        ? $" · último evento={entry.LastEventAtUtc.Value:O} · origen={entry.LastEventSource ?? "N/D"}"
                        : " · sin eventos observados";
                    var stateDetail = string.IsNullOrWhiteSpace(entry.StateDetail)
                        ? string.Empty
                        : $" · detalle={entry.StateDetail}";
                    var gapDetail = string.IsNullOrWhiteSpace(entry.LastCaptureGapDetail)
                        ? string.Empty
                        : $" · último hueco={entry.LastCaptureGapDetail}";

                    return $"{entry.Descriptor.Id} [{entry.State}] · eventos={entry.ObservedEvents} · descartados={entry.DroppedEvents} · huecos={entry.CaptureGapCount}{subscriptions}{lastEvent}{stateDetail}{gapDetail}";
                }));
        }
    }

    private DateTimeOffset UtcNow() => _utcNow().ToUniversalTime();

    private sealed class Entry
    {
        public Entry(
            DetectionModuleDescriptor descriptor,
            DetectionModuleState state,
            DateTimeOffset registeredAtUtc,
            DateTimeOffset? startedAtUtc)
        {
            Descriptor = descriptor;
            State = state;
            RegisteredAtUtc = registeredAtUtc;
            StartedAtUtc = startedAtUtc;
            LastStateChangeAtUtc = registeredAtUtc;
            LastUpdatedAtUtc = registeredAtUtc;
        }

        public DetectionModuleDescriptor Descriptor { get; }
        public DetectionModuleState State { get; set; }
        public string? StateDetail { get; set; }
        public DateTimeOffset RegisteredAtUtc { get; }
        public DateTimeOffset? StartedAtUtc { get; set; }
        public DateTimeOffset LastStateChangeAtUtc { get; set; }
        public DateTimeOffset LastUpdatedAtUtc { get; set; }
        public DateTimeOffset? LastEventAtUtc { get; set; }
        public string? LastEventId { get; set; }
        public string? LastEventSource { get; set; }
        public long ObservedEvents { get; set; }
        public long DroppedEvents { get; set; }
        public long CaptureGapCount { get; set; }
        public DateTimeOffset? LastCaptureGapAtUtc { get; set; }
        public string? LastCaptureGapDetail { get; set; }
        public int? ActiveSubscriptions { get; set; }
        public int? ExpectedSubscriptions { get; set; }

        public CaptureHealthSnapshot ToSnapshot() => new(
            Descriptor.Id,
            Descriptor.Name,
            Descriptor.Category,
            Descriptor.Source,
            Descriptor.Requirements,
            State,
            StateDetail,
            RegisteredAtUtc,
            StartedAtUtc,
            LastStateChangeAtUtc,
            LastUpdatedAtUtc,
            LastEventAtUtc,
            LastEventId,
            LastEventSource,
            ObservedEvents,
            DroppedEvents,
            CaptureGapCount,
            LastCaptureGapAtUtc,
            LastCaptureGapDetail,
            ActiveSubscriptions,
            ExpectedSubscriptions);
    }
}
