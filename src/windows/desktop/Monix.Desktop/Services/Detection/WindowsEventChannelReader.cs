using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.Json;

using Monix.Desktop.Services;

namespace Monix.Desktop.Services.Detection;

public sealed record WindowsEventChannelRequest(
    string Channel,
    long AfterRecordId,
    bool EstablishBaseline);

public sealed record WindowsEventChannelStatus(
    string Channel,
    string State,
    long LatestRecordId,
    string Detail)
{
    /// <summary>Cumulative number of EventRecord instances explicitly discarded by this sensor.</summary>
    public long DroppedEvents { get; init; }

    /// <summary>Cumulative source-reported capture continuity gaps for this channel.</summary>
    public long CaptureGapCount { get; init; }
}

public sealed record WindowsEventChannelBatch(
    IReadOnlyList<WindowsEventEntry> Events,
    IReadOnlyList<WindowsEventChannelStatus> Statuses,
    IReadOnlyList<string> CaptureGaps);

/// <summary>
/// Reads a group of Windows Event Log channels in a single PowerShell process.
/// Per-channel record IDs allow incremental capture and independent health states.
/// </summary>
public static class WindowsEventChannelReader
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = true
    };

    public static async Task<WindowsEventChannelBatch> ReadAsync(
        IReadOnlyCollection<WindowsEventChannelRequest> requests,
        int maximumEventsPerChannel = 250,
        CancellationToken cancellationToken = default)
    {
        ArgumentNullException.ThrowIfNull(requests);
        if (requests.Count == 0)
            return new WindowsEventChannelBatch([], [], []);

        maximumEventsPerChannel = Math.Clamp(maximumEventsPerChannel, 1, 2_000);

        var powershell = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.Windows),
            "System32",
            "WindowsPowerShell",
            "v1.0",
            "powershell.exe");

        if (!File.Exists(powershell))
            return CreateUnavailableBatch(requests, "PowerShell de Windows no está disponible.");

        var requestJson = JsonSerializer.Serialize(requests);
        var requestBase64 = Convert.ToBase64String(Encoding.UTF8.GetBytes(requestJson));
        var script = BuildScript(requestBase64, maximumEventsPerChannel);
        var encodedScript = Convert.ToBase64String(Encoding.Unicode.GetBytes(script));

        var start = new ProcessStartInfo(powershell)
        {
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            StandardOutputEncoding = new UTF8Encoding(false),
            StandardErrorEncoding = new UTF8Encoding(false),
            WorkingDirectory = AppContext.BaseDirectory
        };

        start.ArgumentList.Add("-NoLogo");
        start.ArgumentList.Add("-NoProfile");
        start.ArgumentList.Add("-NonInteractive");
        start.ArgumentList.Add("-ExecutionPolicy");
        start.ArgumentList.Add("Bypass");
        start.ArgumentList.Add("-EncodedCommand");
        start.ArgumentList.Add(encodedScript);

        using var process = new Process { StartInfo = start };
        try
        {
            if (!process.Start())
                return CreateUnavailableBatch(requests, "No se pudo iniciar el lector de eventos.");

            var outputTask = process.StandardOutput.ReadToEndAsync(cancellationToken);
            var errorTask = process.StandardError.ReadToEndAsync(cancellationToken);

            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            timeout.CancelAfter(TimeSpan.FromSeconds(25));

            try
            {
                await process.WaitForExitAsync(timeout.Token).ConfigureAwait(false);
            }
            catch (OperationCanceledException)
            {
                try
                {
                    process.Kill(entireProcessTree: true);
                }
                catch (InvalidOperationException)
                {
                }
                catch (System.ComponentModel.Win32Exception)
                {
                }

                try
                {
                    await Task.WhenAll(outputTask, errorTask).WaitAsync(TimeSpan.FromSeconds(2)).ConfigureAwait(false);
                }
                catch (Exception)
                {
                }

                if (cancellationToken.IsCancellationRequested)
                    throw;

                return CreateUnavailableBatch(requests, "La consulta de canales de eventos superó el límite de 25 segundos.");
            }

            var output = await outputTask.ConfigureAwait(false);
            _ = await errorTask.ConfigureAwait(false);
            if (process.ExitCode != 0 || string.IsNullOrWhiteSpace(output))
                return CreateUnavailableBatch(requests, $"El lector de eventos terminó con código {process.ExitCode}.");

            return Parse(output);
        }
        catch (OperationCanceledException)
        {
            throw;
        }
        catch (InvalidOperationException ex)
        {
            return CreateUnavailableBatch(requests, ex.Message);
        }
        catch (System.ComponentModel.Win32Exception ex)
        {
            return CreateUnavailableBatch(requests, ex.Message);
        }
        catch (JsonException ex)
        {
            return CreateUnavailableBatch(requests, $"Respuesta JSON inválida: {ex.Message}");
        }
    }

    private static string BuildScript(string requestBase64, int maximumEventsPerChannel)
    {
        var template = """
        $ErrorActionPreference = 'Stop'
        $requestJson = [System.Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('__REQUESTS__'))
        $requests = ConvertFrom-Json -InputObject $requestJson
        $statuses = New-Object System.Collections.Generic.List[object]
        $events = New-Object System.Collections.Generic.List[object]
        $limit = __LIMIT__

        foreach ($request in $requests) {
            $channel = [string]$request.Channel
            try {
                $log = Get-WinEvent -ListLog $channel -ErrorAction Stop
                if (-not $log.IsEnabled) {
                    $statuses.Add([PSCustomObject]@{
                        Channel = $channel
                        State = 'Disabled'
                        LatestRecordId = 0
                        Detail = 'El canal existe, pero estÃ¡ deshabilitado.'
                    }) | Out-Null
                    continue
                }

                if ([bool]$request.EstablishBaseline) {
                    $latest = @(Get-WinEvent -LogName $channel -MaxEvents 1 -ErrorAction SilentlyContinue)
                    $recordId = if ($latest.Count -gt 0 -and $null -ne $latest[0].RecordId) { [long]$latest[0].RecordId } else { 0L }
                    $statuses.Add([PSCustomObject]@{
                        Channel = $channel
                        State = 'Enabled'
                        LatestRecordId = $recordId
                        Detail = 'LÃ­nea base establecida; no se importa el histÃ³rico anterior.'
                    }) | Out-Null
                    continue
                }

                $cursor = [long]$request.AfterRecordId
                $xpath = '*[System[EventRecordID > ' + $cursor.ToString([Globalization.CultureInfo]::InvariantCulture) + ']]'
                $items = @()
                try {
                    $items = @(Get-WinEvent -LogName $channel -FilterXPath $xpath -MaxEvents $limit -ErrorAction Stop)
                }
                catch {
                    if ($_.FullyQualifiedErrorId -notmatch 'NoMatchingEventsFound' -and
                        $_.Exception.Message -notmatch 'No events were found') {
                        throw
                    }
                }

                $latestRecordId = $cursor
                foreach ($item in $items) {
                    $recordId = if ($null -ne $item.RecordId) { [long]$item.RecordId } else { 0L }
                    if ($recordId -gt $latestRecordId) { $latestRecordId = $recordId }
                    $message = ''
                    try { $message = (($item.Message -replace '[\r\n]+', ' ').Trim()) } catch { $message = '' }
                    $events.Add([PSCustomObject]@{
                        Channel = $item.LogName
                        Id = [string]$item.Id
                        RecordId = [string]$recordId
                        Level = [string]$item.LevelDisplayName
                        Timestamp = if ($item.TimeCreated) { $item.TimeCreated.ToString('o') } else { '' }
                        Provider = [string]$item.ProviderName
                        Message = $message
                    }) | Out-Null
                }

                $statuses.Add([PSCustomObject]@{
                    Channel = $channel
                    State = 'Enabled'
                    LatestRecordId = $latestRecordId
                    Detail = if ($items.Count -ge $limit) { 'Se alcanzÃ³ el lÃ­mite de eventos por consulta.' } else { '' }
                }) | Out-Null
            }
            catch {
                $detail = $_.Exception.Message
                $state = if ($detail -match 'Access is denied|access denied|acceso denegado') { 'Denied' }
                         elseif ($detail -match 'No log matching|cannot find|no se encuentra') { 'Missing' }
                         else { 'Error' }
                $statuses.Add([PSCustomObject]@{
                    Channel = $channel
                    State = $state
                    LatestRecordId = 0
                    Detail = $detail
                }) | Out-Null
            }
        }

        [PSCustomObject]@{
            Statuses = @($statuses.ToArray())
            Events = @($events.ToArray())
        } | ConvertTo-Json -Compress -Depth 5
        """;

        return template
            .Replace("__REQUESTS__", requestBase64, StringComparison.Ordinal)
            .Replace("__LIMIT__", maximumEventsPerChannel.ToString(System.Globalization.CultureInfo.InvariantCulture), StringComparison.Ordinal);
    }
    private static WindowsEventChannelBatch Parse(string json)
    {
        using var document = JsonDocument.Parse(json);
        var root = document.RootElement;
        var statuses = new List<WindowsEventChannelStatus>();
        var events = new List<WindowsEventEntry>();

        if (root.TryGetProperty("Statuses", out var statusArray) && statusArray.ValueKind == JsonValueKind.Array)
        {
            foreach (var item in statusArray.EnumerateArray())
            {
                statuses.Add(new WindowsEventChannelStatus(
                    Read(item, "Channel"),
                    Read(item, "State"),
                    ReadLong(item, "LatestRecordId"),
                    Read(item, "Detail")));
            }
        }

        if (root.TryGetProperty("Events", out var eventArray) && eventArray.ValueKind == JsonValueKind.Array)
        {
            foreach (var item in eventArray.EnumerateArray())
            {
                events.Add(new WindowsEventEntry(
                    Read(item, "Channel"),
                    Read(item, "Id"),
                    string.IsNullOrWhiteSpace(Read(item, "Level")) ? "Information" : Read(item, "Level"),
                    Read(item, "Timestamp"),
                    Read(item, "Provider"),
                    Read(item, "Message"),
                    Read(item, "RecordId")));
            }
        }

        var gaps = statuses
            .Where(status => status.Detail.Contains("límite de eventos", StringComparison.OrdinalIgnoreCase))
            .Select(status => status.Channel)
            .ToArray();

        return new WindowsEventChannelBatch(
            events.OrderBy(entry => entry.Channel, StringComparer.OrdinalIgnoreCase)
                .ThenBy(entry => ParseRecordId(entry.RecordId))
                .ToArray(),
            statuses,
            gaps);
    }

    private static string Read(JsonElement element, string property) =>
        element.TryGetProperty(property, out var value) && value.ValueKind != JsonValueKind.Null
            ? value.ToString()
            : string.Empty;

    private static long ReadLong(JsonElement element, string property) =>
        long.TryParse(Read(element, property), out var value) ? value : 0;

    private static long ParseRecordId(string value) =>
        long.TryParse(value, out var parsed) ? parsed : 0;

    private static WindowsEventChannelBatch CreateUnavailableBatch(
        IEnumerable<WindowsEventChannelRequest> requests,
        string detail) =>
        new(
            [],
            requests.Select(request => new WindowsEventChannelStatus(
                request.Channel,
                "Error",
                request.AfterRecordId,
                detail)).ToArray(),
            []);
}
