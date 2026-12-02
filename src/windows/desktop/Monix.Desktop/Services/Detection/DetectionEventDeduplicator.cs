namespace Monix.Desktop.Services.Detection;

public enum DetectionDeduplicationDisposition
{
    NotEligible,
    FirstOccurrence,
    Duplicate
}

public sealed record DetectionDeduplicationResult(
    DetectionDeduplicationDisposition Disposition,
    string? AggregateId,
    string? FirstEventUid,
    string? LastEventUid,
    long OccurrenceCount,
    DateTimeOffset? FirstCapturedAtUtc,
    DateTimeOffset? LastCapturedAtUtc,
    DateTimeOffset? LastObservedAtUtc);

public sealed record DetectionDeduplicationStatistics(
    int TrackedIdentities,
    long FirstOccurrences,
    long DuplicateOccurrences,
    long NotEligibleOccurrences,
    long ExpiredIdentities,
    long CapacityEvictions);

/// <summary>
/// Conservative deduplication for repeated delivery of the same native event.
/// Message text, timestamps, PID and event classification alone are never used
/// as identity. The caller must continue preserving the original DetectionRecord.
/// </summary>
public sealed class DetectionEventDeduplicator
{
    private readonly object _sync = new();
    private readonly Dictionary<string, LinkedListNode<Entry>> _entries =
        new(StringComparer.Ordinal);
    private readonly LinkedList<Entry> _recency = new();
    private readonly TimeSpan _retention;
    private readonly int _maximumIdentities;
    private readonly Func<DateTimeOffset> _utcNow;

    private long _firstOccurrences;
    private long _duplicateOccurrences;
    private long _notEligibleOccurrences;
    private long _expiredIdentities;
    private long _capacityEvictions;

    public DetectionEventDeduplicator(
        TimeSpan? retention = null,
        int maximumIdentities = 8192,
        Func<DateTimeOffset>? utcNow = null)
    {
        _retention = retention ?? TimeSpan.FromMinutes(2);
        if (_retention <= TimeSpan.Zero)
            throw new ArgumentOutOfRangeException(nameof(retention), "La retención debe ser positiva.");
        if (maximumIdentities < 1)
            throw new ArgumentOutOfRangeException(nameof(maximumIdentities));

        _maximumIdentities = maximumIdentities;
        _utcNow = utcNow ?? (() => DateTimeOffset.UtcNow);
    }

    /// <summary>
    /// Observes an event. A Duplicate result annotates an exact native-identity
    /// repetition; it does not authorize discarding the original record.
    /// </summary>
    public DetectionDeduplicationResult Observe(DetectionRecord record)
    {
        ArgumentNullException.ThrowIfNull(record);

        if (!TryBuildIdentityKey(record, out var key))
        {
            lock (_sync)
                _notEligibleOccurrences++;

            return new DetectionDeduplicationResult(
                DetectionDeduplicationDisposition.NotEligible,
                null,
                null,
                null,
                0,
                null,
                null,
                null);
        }

        var now = _utcNow().ToUniversalTime();
        lock (_sync)
        {
            ExpireOldEntries(now);

            if (_entries.TryGetValue(key, out var existingNode))
            {
                var existing = existingNode.Value;
                existing.OccurrenceCount = checked(existing.OccurrenceCount + 1);
                existing.LastEventUid = record.EventUid;
                existing.LastCapturedAtUtc = record.CapturedAtUtc.ToUniversalTime();
                existing.LastObservedAtUtc = now;

                _recency.Remove(existingNode);
                _recency.AddLast(existingNode);
                _duplicateOccurrences++;

                return ToResult(existing, DetectionDeduplicationDisposition.Duplicate);
            }

            while (_entries.Count >= _maximumIdentities && _recency.First is not null)
            {
                RemoveEntry(_recency.First);
                _capacityEvictions++;
            }

            var created = new Entry(
                key,
                Guid.NewGuid().ToString("N"),
                record.EventUid,
                record.CapturedAtUtc.ToUniversalTime(),
                now);

            var node = _recency.AddLast(created);
            _entries.Add(key, node);
            _firstOccurrences++;

            return ToResult(created, DetectionDeduplicationDisposition.FirstOccurrence);
        }
    }

    public DetectionDeduplicationStatistics GetStatistics()
    {
        lock (_sync)
        {
            return new DetectionDeduplicationStatistics(
                _entries.Count,
                _firstOccurrences,
                _duplicateOccurrences,
                _notEligibleOccurrences,
                _expiredIdentities,
                _capacityEvictions);
        }
    }

    private static DetectionDeduplicationResult ToResult(
        Entry entry,
        DetectionDeduplicationDisposition disposition) =>
        new(
            disposition,
            entry.AggregateId,
            entry.FirstEventUid,
            entry.LastEventUid,
            entry.OccurrenceCount,
            entry.FirstCapturedAtUtc,
            entry.LastCapturedAtUtc,
            entry.LastObservedAtUtc);

    private void ExpireOldEntries(DateTimeOffset now)
    {
        while (_recency.First is { } first)
        {
            if (now < first.Value.LastObservedAtUtc ||
                now - first.Value.LastObservedAtUtc <= _retention)
            {
                break;
            }

            RemoveEntry(first);
            _expiredIdentities++;
        }
    }

    private void RemoveEntry(LinkedListNode<Entry> node)
    {
        _recency.Remove(node);
        _entries.Remove(node.Value.Key);
    }

    private static bool TryBuildIdentityKey(DetectionRecord record, out string key)
    {
        if (record.TimestampQuality != DetectionTimestampQuality.NativeEventTimestamp)
        {
            key = string.Empty;
            return false;
        }

        var components = new[]
        {
            record.ModuleId,
            record.Source,
            record.Id,
            record.NativeEventIdentity,
            record.NativeEventChannel,
            record.NativeEventProvider,
            record.NativeEventId,
            record.Timestamp.UtcDateTime.Ticks.ToString(System.Globalization.CultureInfo.InvariantCulture)
        };

        if (components.Any(string.IsNullOrWhiteSpace))
        {
            key = string.Empty;
            return false;
        }

        // Length-prefixing avoids delimiter-collision ambiguity in source values.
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
        string aggregateId,
        string firstEventUid,
        DateTimeOffset firstCapturedAtUtc,
        DateTimeOffset observedAtUtc)
    {
        public string Key { get; } = key;
        public string AggregateId { get; } = aggregateId;
        public string FirstEventUid { get; } = firstEventUid;
        public string LastEventUid { get; set; } = firstEventUid;
        public DateTimeOffset FirstCapturedAtUtc { get; } = firstCapturedAtUtc;
        public DateTimeOffset LastCapturedAtUtc { get; set; } = firstCapturedAtUtc;
        public DateTimeOffset LastObservedAtUtc { get; set; } = observedAtUtc;
        public long OccurrenceCount { get; set; } = 1;
    }
}
