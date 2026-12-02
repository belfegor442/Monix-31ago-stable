namespace Monix.Desktop.Services.Detection;

public enum DetectionCorrelationDisposition
{
    NotEligible,
    FirstObservation,
    SameDetectorRepeat,
    SameDetectorObservation,
    CrossDetectorMatch
}

public sealed record DetectionCorrelationResult(
    DetectionCorrelationDisposition Disposition,
    string? CorrelationId,
    string CorrelationType,
    int DistinctDetectorCount,
    int EventCount,
    string? FirstEventUid,
    IReadOnlyList<string> RelatedEventUids)
{
    public bool IsCrossDetectorMatch =>
        Disposition == DetectionCorrelationDisposition.CrossDetectorMatch;
}

public sealed record DetectionCorrelationStatistics(
    int TrackedNativeEvents,
    long FirstObservations,
    long CrossDetectorMatches,
    long SameDetectorRepeats,
    long NotEligibleObservations,
    long ExpiredGroups,
    long CapacityEvictions);

/// <summary>
/// Links observations of exactly the same Windows native Event Log record
/// across independent Monix detectors. It does not infer causality, sequence,
/// or relationships from matching message text, PID, names or nearby times.
/// </summary>
public sealed class DetectionEventCorrelator
{
    private const int MaximumRelatedEventUidsPerGroup = 32;

    private readonly object _sync = new();
    private readonly Dictionary<string, LinkedListNode<Entry>> _entries =
        new(StringComparer.Ordinal);
    private readonly LinkedList<Entry> _recency = new();
    private readonly TimeSpan _retention;
    private readonly int _maximumGroups;
    private readonly Func<DateTimeOffset> _utcNow;

    private long _firstObservations;
    private long _crossDetectorMatches;
    private long _sameDetectorRepeats;
    private long _notEligibleObservations;
    private long _expiredGroups;
    private long _capacityEvictions;

    public DetectionEventCorrelator(
        TimeSpan? retention = null,
        int maximumGroups = 4096,
        Func<DateTimeOffset>? utcNow = null)
    {
        _retention = retention ?? TimeSpan.FromMinutes(5);
        if (_retention <= TimeSpan.Zero)
            throw new ArgumentOutOfRangeException(nameof(retention), "La ventana de correlación debe ser positiva.");
        if (maximumGroups < 1)
            throw new ArgumentOutOfRangeException(nameof(maximumGroups));

        _maximumGroups = maximumGroups;
        _utcNow = utcNow ?? (() => DateTimeOffset.UtcNow);
    }

    /// <summary>
    /// Creates or joins a group from an exact native Event Log identity or an
    /// explicitly verified process-instance identity. No text/time-only guesses.
    /// </summary>
    public DetectionCorrelationResult Observe(DetectionRecord record)
    {
        ArgumentNullException.ThrowIfNull(record);

        if (!TryBuildIdentity(record, out var key, out var correlationType))
        {
            lock (_sync)
                _notEligibleObservations++;

            return NotEligible();
        }

        var now = _utcNow().ToUniversalTime();
        lock (_sync)
        {
            ExpireOldGroups(now);

            if (_entries.TryGetValue(key, out var existingNode))
            {
                var entry = existingNode.Value;
                entry.LastObservedAtUtc = now;
                _recency.Remove(existingNode);
                _recency.AddLast(existingNode);

                if (!entry.DetectorIds.Add(record.ModuleId))
                {
                    if (entry.CorrelationType == "SAME_PROCESS_INSTANCE")
                    {
                        entry.EventCount++;
                        AddRelatedEventUid(entry, record.EventUid);
                        _sameDetectorRepeats++;
                        return ToResult(entry, DetectionCorrelationDisposition.SameDetectorObservation);
                    }

                    _sameDetectorRepeats++;
                    return ToResult(entry, DetectionCorrelationDisposition.SameDetectorRepeat);
                }

                entry.EventCount++;
                AddRelatedEventUid(entry, record.EventUid);
                _crossDetectorMatches++;
                return ToResult(entry, DetectionCorrelationDisposition.CrossDetectorMatch);
            }

            while (_entries.Count >= _maximumGroups && _recency.First is not null)
            {
                RemoveEntry(_recency.First);
                _capacityEvictions++;
            }

            var created = new Entry(
                key,
                Guid.NewGuid().ToString("N"),
                record.EventUid,
                record.ModuleId,
                correlationType,
                now);

            var node = _recency.AddLast(created);
            _entries.Add(key, node);
            _firstObservations++;

            return ToResult(created, DetectionCorrelationDisposition.FirstObservation);
        }
    }

    public DetectionCorrelationStatistics GetStatistics()
    {
        lock (_sync)
        {
            return new DetectionCorrelationStatistics(
                _entries.Count,
                _firstObservations,
                _crossDetectorMatches,
                _sameDetectorRepeats,
                _notEligibleObservations,
                _expiredGroups,
                _capacityEvictions);
        }
    }

    private static void AddRelatedEventUid(Entry entry, string eventUid)
    {
        if (entry.RelatedEventUids.Count < MaximumRelatedEventUidsPerGroup)
            entry.RelatedEventUids.Add(eventUid);
    }

    private static DetectionCorrelationResult ToResult(
        Entry entry,
        DetectionCorrelationDisposition disposition) =>
        new(
            disposition,
            entry.CorrelationId,
            entry.CorrelationType,
            entry.DetectorIds.Count,
            entry.EventCount,
            entry.FirstEventUid,
            Array.AsReadOnly(entry.RelatedEventUids.ToArray()));

    private static DetectionCorrelationResult NotEligible() =>
        new(
            DetectionCorrelationDisposition.NotEligible,
            null,
            "NONE",
            0,
            0,
            null,
            Array.Empty<string>());

    private void ExpireOldGroups(DateTimeOffset now)
    {
        while (_recency.First is { } first)
        {
            if (now < first.Value.LastObservedAtUtc ||
                now - first.Value.LastObservedAtUtc <= _retention)
            {
                break;
            }

            RemoveEntry(first);
            _expiredGroups++;
        }
    }

    private void RemoveEntry(LinkedListNode<Entry> node)
    {
        _recency.Remove(node);
        _entries.Remove(node.Value.Key);
    }

    private static bool TryBuildIdentity(
        DetectionRecord record,
        out string key,
        out string correlationType)
    {
        string[] components;
        if (record.TimestampQuality == DetectionTimestampQuality.NativeEventTimestamp &&
            new[]
            {
                record.NativeEventIdentity,
                record.NativeEventChannel,
                record.NativeEventProvider,
                record.NativeEventId
            }.All(component => !string.IsNullOrWhiteSpace(component)))
        {
            correlationType = "SAME_NATIVE_EVENT_LOG_RECORD";
            components =
            [
                "NATIVE_EVENT",
                record.NativeEventIdentity!,
                record.NativeEventChannel!,
                record.NativeEventProvider!,
                record.NativeEventId!,
                record.Timestamp.UtcDateTime.Ticks.ToString(System.Globalization.CultureInfo.InvariantCulture)
            ];
        }
        else if (!string.IsNullOrWhiteSpace(record.ProcessIdentity))
        {
            correlationType = "SAME_PROCESS_INSTANCE";
            components = ["PROCESS_INSTANCE", record.ProcessIdentity!];
        }
        else
        {
            key = string.Empty;
            correlationType = "NONE";
            return false;
        }

        var builder = new System.Text.StringBuilder();
        foreach (var component in components)
        {
            builder.Append(component!.Length);
            builder.Append(':');
            builder.Append(component);
        }

        key = builder.ToString();
        return true;
    }

    private sealed class Entry(
        string key,
        string correlationId,
        string firstEventUid,
        string firstDetectorId,
        string correlationType,
        DateTimeOffset observedAtUtc)
    {
        public string Key { get; } = key;
        public string CorrelationId { get; } = correlationId;
        public string FirstEventUid { get; } = firstEventUid;
        public string CorrelationType { get; } = correlationType;
        public HashSet<string> DetectorIds { get; } =
            new(StringComparer.OrdinalIgnoreCase) { firstDetectorId };
        public List<string> RelatedEventUids { get; } = [firstEventUid];
        public DateTimeOffset LastObservedAtUtc { get; set; } = observedAtUtc;
        public int EventCount { get; set; } = 1;
    }
}
