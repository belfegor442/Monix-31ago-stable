using System.Globalization;

namespace Monix.Desktop.Services.Detection;

public sealed class WindowsKernelDetectionModule : DetectionModuleBase
{
    private static readonly string[] CoreChannels = ["System", "Application"];
    private readonly WindowsEventChannelHub _hub;
    private bool _readyPublished;
    private string _lastStateDetail = string.Empty;

    public WindowsKernelDetectionModule(WindowsEventChannelHub hub)
        : base(new DetectionModuleDescriptor(
            "OS-KERNEL",
            "Windows OS and Kernel",
            "KERNEL",
            "Windows Event Log",
            "diagnostics",
            "Windows Event Log API · native EventLogWatcher subscriptions",
            "Subscribes to System and Application using persistent Event Log bookmarks. It does not enable channels, modify audit policy or grant privileges.",
            ["MONITOR", "DETECT", "DIAGNOSTIC", "INTEGRITY"]))
    {
        _hub = hub ?? throw new ArgumentNullException(nameof(hub));
    }

    protected override Task OnStartAsync(CancellationToken cancellationToken)
    {
        _hub.BatchRead += Hub_BatchRead;
        SetState(DetectionModuleState.Degraded,
            "Pendiente de la suscripción nativa a los canales System y Application.");
        return Task.CompletedTask;
    }

    private void Hub_BatchRead(WindowsEventChannelBatch batch)
    {
        var statuses = batch.Statuses
            .Where(status => CoreChannels.Contains(status.Channel, StringComparer.OrdinalIgnoreCase))
            .ToArray();

        if (statuses.Length < CoreChannels.Length)
            return;

        // System and Application watchers are opened sequentially. Wait for the
        // final state of both before publishing the one-time readiness record.
        // Event batches and capture-gap reports below still flow during startup.
        var initializing = statuses.Any(status =>
            status.State.Equals("Starting", StringComparison.OrdinalIgnoreCase));
        if (!initializing)
        {
            var enabled = statuses.Count(status =>
                status.State.Equals("Enabled", StringComparison.OrdinalIgnoreCase));
            var degraded = statuses.Count(status =>
                status.State.Equals("Degraded", StringComparison.OrdinalIgnoreCase));
            var usable = enabled + degraded;

            var state = usable == 0
                ? DetectionModuleState.Unavailable
                : enabled == CoreChannels.Length && degraded == 0
                    ? DetectionModuleState.Active
                    : DetectionModuleState.Degraded;

            var detail = string.Join("; ", statuses.Select(status =>
                $"{status.Channel}={status.State}" +
                (string.IsNullOrWhiteSpace(status.Detail) ? string.Empty : $" ({status.Detail})")));

            if (state != State || !string.Equals(detail, _lastStateDetail, StringComparison.Ordinal))
            {
                _lastStateDetail = detail;
                SetState(state, detail);
            }

            if (!_readyPublished)
            {
                _readyPublished = true;
                Publish(
                    state == DetectionModuleState.Active ? "INFO" : "WARNING",
                    "CONFIRMED",
                    "OS-KERNEL-READY",
                    $"Suscripciones incrementales nativas inicializadas para System/Application. Se omite el histórico anterior al inicio del detector. {detail}",
                    subcategory: "Inicialización",
                    nature: "diagnostics");
            }
        }

        foreach (var channel in batch.CaptureGaps.Where(channel =>
                     CoreChannels.Contains(channel, StringComparer.OrdinalIgnoreCase)))
        {
            Publish(
                "WARNING",
                "CONFIRMED",
                "OS-EVENTLOG-GAP",
                $"Posible discontinuidad de captura en {channel}. EventLogWatcher comunicó un salto de RecordId o un problema de marcador; el tramo ausente no se reconstruye automáticamente.",
                subcategory: "Continuidad de captura",
                nature: "diagnostics",
                captureGapDetail: statuses.FirstOrDefault(status =>
                    status.Channel.Equals(channel, StringComparison.OrdinalIgnoreCase))?.Detail
                    ?? $"Windows Event Log señaló una discontinuidad en {channel}.",
                captureGapAtUtc: DateTimeOffset.UtcNow);
        }

        foreach (var entry in batch.Events
                     .Where(entry => CoreChannels.Contains(entry.Channel, StringComparer.OrdinalIgnoreCase))
                     .OrderBy(entry => entry.Channel, StringComparer.OrdinalIgnoreCase)
                     .ThenBy(entry => ParseRecordId(entry.RecordId)))
        {
            if (IsRelevant(entry))
                PublishWindowsEvent(entry);
        }
    }

    private void PublishWindowsEvent(WindowsEventEntry entry)
    {
        var severity = NormalizeSeverity(entry.Level);
        var provider = entry.Provider ?? string.Empty;
        var id = int.TryParse(entry.Id, out var eventId) ? eventId : 0;
        var recordId = ParseRecordId(entry.RecordId);
        var category = "KERNEL";
        var subcategory = "Sistema operativo";
        var nature = "diagnostics";

        if (provider.Contains("Service Control", StringComparison.OrdinalIgnoreCase))
        {
            category = "SERVICES";
            subcategory = id is 7040 or 7045 ? "Configuración de servicios" : "Estado de servicios";
            nature = id is 7040 or 7045 ? "configuration" : "diagnostics";
        }
        else if (provider.Contains("Kernel", StringComparison.OrdinalIgnoreCase) ||
                 provider.Contains("BugCheck", StringComparison.OrdinalIgnoreCase))
        {
            category = "KERNEL";
            subcategory = "Kernel y arranque";
        }
        else if (provider.Contains("Driver", StringComparison.OrdinalIgnoreCase))
        {
            category = "DRIVERS";
            subcategory = "Controladores";
        }
        else if (IsGpuDriverProvider(provider))
        {
            category = "GPU";
            subcategory = id == 4101
                ? "Recuperación del controlador gráfico"
                : "Controlador gráfico";
            nature = "diagnostics";
        }
        else if (provider.Contains("WindowsUpdate", StringComparison.OrdinalIgnoreCase))
        {
            category = "UPDATES";
            subcategory = "Windows Update";
        }

        var channel = string.IsNullOrWhiteSpace(entry.Channel) ? "Windows" : entry.Channel;
        var sourceTimestamp = ParseTimestamp(entry.Timestamp);
        var message = $"[RECORD={recordId}] [CHANNEL={channel}] [PROVIDER={provider}] " +
                      $"[CATEGORY={category}] [SUBCATEGORY={subcategory}] [NATURE={nature}] " +
                      $"[CONFIDENCE=CONFIRMED] [SOURCE=Windows Event Log] " +
                      $"[REQUIREMENTS=Lectura del canal {channel}] {entry.Message}";

        Publish(
            severity,
            "CONFIRMED",
            $"OS-{channel}-{recordId}",
            message,
            category,
            subcategory,
            $"Windows Event Log API · {channel} · {provider}",
            "Permiso de lectura del canal de eventos",
            nature,
            sourceTimestamp,
            nativeEventIdentity: entry.RecordId,
            nativeEventChannel: entry.Channel,
            nativeEventProvider: entry.Provider,
            nativeEventId: entry.Id,
            timestampQuality: sourceTimestamp.HasValue
                ? DetectionTimestampQuality.NativeEventTimestamp
                : DetectionTimestampQuality.CaptureTimeFallback);
    }

    private static bool IsRelevant(WindowsEventEntry entry)
    {
        var level = NormalizeSeverity(entry.Level);
        if (level is "ERROR" or "WARNING" or "CRITICAL")
            return true;

        var provider = entry.Provider ?? string.Empty;
        var id = int.TryParse(entry.Id, out var parsed) ? parsed : 0;

        if (IsGpuDriverProvider(provider))
        {
            if (provider.Contains("Display", StringComparison.OrdinalIgnoreCase) && id == 4101)
                return true;

            return level is "ERROR" or "WARNING" or "CRITICAL";
        }

        if (provider.Contains("Service Control", StringComparison.OrdinalIgnoreCase))
            return id is 7031 or 7034 or 7040 or 7045;

        if (provider.Contains("Kernel-Power", StringComparison.OrdinalIgnoreCase))
            return id is 41 or 42 or 107 or 109;

        return provider.Contains("BugCheck", StringComparison.OrdinalIgnoreCase) ||
               provider.Contains("WHEA", StringComparison.OrdinalIgnoreCase) ||
               provider.Contains("Kernel-Boot", StringComparison.OrdinalIgnoreCase);
    }

    public static bool IsGpuDriverProvider(string provider)
    {
        if (string.IsNullOrWhiteSpace(provider))
            return false;

        return provider.Contains("nvlddmkm", StringComparison.OrdinalIgnoreCase) ||
               provider.Contains("amdkmdag", StringComparison.OrdinalIgnoreCase) ||
               provider.Contains("amdwddmg", StringComparison.OrdinalIgnoreCase) ||
               provider.Contains("igfx", StringComparison.OrdinalIgnoreCase) ||
               provider.Contains("Display", StringComparison.OrdinalIgnoreCase) ||
               provider.Contains("dxgkrnl", StringComparison.OrdinalIgnoreCase);
    }

    private static string NormalizeSeverity(string level) => level.ToUpperInvariant() switch
    {
        "CRITICAL" or "FATAL" => "CRITICAL",
        "ERROR" => "ERROR",
        "WARNING" or "WARN" => "WARNING",
        _ => "INFO"
    };

    private static long ParseRecordId(string value) =>
        long.TryParse(value, NumberStyles.None, CultureInfo.InvariantCulture, out var parsed)
            ? parsed
            : 0;

    private static DateTimeOffset? ParseTimestamp(string value) =>
        DateTimeOffset.TryParse(
            value,
            CultureInfo.InvariantCulture,
            DateTimeStyles.AssumeLocal,
            out var timestamp)
            ? timestamp
            : null;

    protected override Task OnStopAsync(CancellationToken cancellationToken)
    {
        _hub.BatchRead -= Hub_BatchRead;
        return Task.CompletedTask;
    }
}
