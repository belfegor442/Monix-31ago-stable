using Monix.Desktop.Services;

namespace Monix.Desktop.Services.Detection;

public sealed record WindowsEventClassification(
    string Id,
    string DisplayName,
    string Severity,
    string Confidence,
    string Nature,
    string Subcategory);

/// <summary>
/// A single logical detector subscribed to a shared Windows Event Log hub.
/// Each instance has its own channel requirements, filtering and severity rules.
/// </summary>
public sealed class WindowsChannelDetectionModule : DetectionModuleBase
{
    private readonly WindowsEventChannelHub _hub;
    private readonly HashSet<string> _channels;
    private readonly Func<WindowsEventEntry, WindowsEventClassification?> _classifier;
    private readonly HashSet<string> _activeGaps = new(StringComparer.OrdinalIgnoreCase);
    private string _lastStateDetail = string.Empty;

    public WindowsChannelDetectionModule(
        DetectionModuleDescriptor descriptor,
        WindowsEventChannelHub hub,
        IEnumerable<string> channels,
        Func<WindowsEventEntry, WindowsEventClassification?> classifier)
        : base(descriptor)
    {
        _hub = hub ?? throw new ArgumentNullException(nameof(hub));
        _channels = new HashSet<string>(
            channels ?? throw new ArgumentNullException(nameof(channels)),
            StringComparer.OrdinalIgnoreCase);
        _classifier = classifier ?? throw new ArgumentNullException(nameof(classifier));

        if (_channels.Count == 0)
            throw new ArgumentException("El detector debe declarar al menos un canal.", nameof(channels));
    }

    protected override Task OnStartAsync(CancellationToken cancellationToken)
    {
        _hub.BatchRead += Hub_BatchRead;
        SetState(DetectionModuleState.Degraded, "Pendiente de la primera comprobación de los canales requeridos.");
        return Task.CompletedTask;
    }

    private void Hub_BatchRead(WindowsEventChannelBatch batch)
    {
        var relevantStatuses = batch.Statuses
            .Where(status => _channels.Contains(status.Channel))
            .ToArray();

        if (relevantStatuses.Length > 0)
            UpdateModuleState(relevantStatuses);

        foreach (var channel in batch.CaptureGaps.Where(_channels.Contains))
        {
            if (_activeGaps.Add(channel))
            {
                Publish(
                    "WARNING",
                    "CONFIRMED",
                    "EVENT-CHANNEL-CAPTURE-GAP",
                    $"[CHANNEL={channel}] [SOURCE=Windows Event Log] La consulta alcanzó el límite de eventos por ciclo; puede faltar actividad entre sondeos.",
                    subcategory: "Continuidad de captura",
                    nature: "diagnostics",
                    captureGapDetail: relevantStatuses.FirstOrDefault(status =>
                        status.Channel.Equals(channel, StringComparison.OrdinalIgnoreCase))?.Detail
                        ?? $"Windows Event Log señaló una discontinuidad en {channel}.",
                    captureGapAtUtc: DateTimeOffset.UtcNow);
            }
        }

        foreach (var channel in _activeGaps.ToArray())
        {
            if (!batch.CaptureGaps.Contains(channel, StringComparer.OrdinalIgnoreCase))
                _activeGaps.Remove(channel);
        }

        foreach (var entry in batch.Events)
        {
            if (!_channels.Contains(entry.Channel))
                continue;

            WindowsEventClassification? classification;
            try
            {
                classification = _classifier(entry);
            }
            catch (Exception ex)
            {
                Publish(
                    "WARNING",
                    "CONFIRMED",
                    "EVENT-CLASSIFICATION-ERROR",
                    $"[CHANNEL={entry.Channel}] [EVENT_ID={entry.Id}] No se pudo clasificar un evento: {ex.GetType().Name}: {ex.Message}",
                    subcategory: "Clasificación de eventos",
                    nature: "diagnostics");
                continue;
            }

            if (classification is null)
                continue;

            var body = entry.Channel.Equals(WindowsDetectionCatalog.PowerShell, StringComparison.OrdinalIgnoreCase)
                ? "El contenido del evento PowerShell no se duplica en Monix para evitar registrar comandos o datos potencialmente sensibles. Consulta el evento original para el detalle completo."
                : NormalizeMessage(entry.Message);
            var description = string.IsNullOrWhiteSpace(body)
                ? classification.DisplayName
                : $"{classification.DisplayName}: {body}";
            var sourceTimestamp = ParseTimestamp(entry.Timestamp);

            Publish(
                classification.Severity,
                classification.Confidence,
                classification.Id,
                $"[EVENT_ID={entry.Id}] [RECORD_ID={entry.RecordId}] [CHANNEL={entry.Channel}] " +
                $"[PROVIDER={entry.Provider}] [SOURCE=Windows Event Log] {description}",
                Descriptor.Category,
                classification.Subcategory,
                $"Windows Event Log · {entry.Channel} · {entry.Provider}",
                Descriptor.Requirements,
                classification.Nature,
                sourceTimestamp,
                nativeEventIdentity: entry.RecordId,
                nativeEventChannel: entry.Channel,
                nativeEventProvider: entry.Provider,
                nativeEventId: entry.Id,
                timestampQuality: sourceTimestamp.HasValue
                    ? DetectionTimestampQuality.NativeEventTimestamp
                    : DetectionTimestampQuality.CaptureTimeFallback);
        }
    }

    private void UpdateModuleState(IReadOnlyList<WindowsEventChannelStatus> statuses)
    {
        var enabled = statuses.Count(item => item.State.Equals("Enabled", StringComparison.OrdinalIgnoreCase));
        var unavailable = statuses
            .Where(item => !item.State.Equals("Enabled", StringComparison.OrdinalIgnoreCase))
            .Select(item => $"{item.Channel}: {item.State}")
            .ToArray();

        var hasDisabledChannel = statuses.Any(item =>
            item.State.Equals("Disabled", StringComparison.OrdinalIgnoreCase));
        var state = enabled == statuses.Count
            ? DetectionModuleState.Active
            : enabled > 0 || hasDisabledChannel
                ? DetectionModuleState.Degraded
                : DetectionModuleState.Unavailable;

        var detail = $"{enabled}/{statuses.Count} canales activos";
        if (unavailable.Length > 0)
            detail += "; no disponibles: " + string.Join(", ", unavailable);

        if (state != State || !string.Equals(detail, _lastStateDetail, StringComparison.Ordinal))
        {
            _lastStateDetail = detail;
            SetState(state, detail);
        }
    }

    private static DateTimeOffset? ParseTimestamp(string value) =>
        DateTimeOffset.TryParse(
            value,
            System.Globalization.CultureInfo.InvariantCulture,
            System.Globalization.DateTimeStyles.AssumeLocal,
            out var timestamp)
            ? timestamp
            : null;

    private static string NormalizeMessage(string message)
    {
        if (string.IsNullOrWhiteSpace(message))
            return string.Empty;

        var normalized = string.Join(
            ' ',
            message.Split(['\r', '\n', '\t'], StringSplitOptions.RemoveEmptyEntries)
                .Select(part => part.Trim())
                .Where(part => part.Length > 0));

        return normalized.Length > 1_800
            ? normalized[..1_800] + "…"
            : normalized;
    }

    protected override Task OnStopAsync(CancellationToken cancellationToken)
    {
        _hub.BatchRead -= Hub_BatchRead;
        _activeGaps.Clear();
        return Task.CompletedTask;
    }
}
