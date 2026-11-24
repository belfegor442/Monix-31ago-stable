using System.Globalization;
using System.IO;
using System.Text;
using Monix.Desktop.ViewModels;

namespace Monix.Desktop.Services;

public sealed class MonixLogStore
{
    private const long MaximumLogFileBytes = 10L * 1024 * 1024;
    private const int RetentionDays = 7;
    private const string FilePrefix = "monix-";
    private readonly object _sync = new();
    private readonly string _logsDirectory;
    private readonly string _sessionId = Guid.NewGuid().ToString("N");
    private string? _activeFilePath;
    private bool _forceNewSegment;
    private long _nextEventId = 1;
    private DateTime _lastRetentionSweepUtc = DateTime.MinValue;

    public string? LastWriteError { get; private set; }

    public MonixLogStore()
    {
        var userDataDirectory = Path.GetDirectoryName(MonixSettingsStore.SettingsPath);
        _logsDirectory = Path.Combine(
            string.IsNullOrWhiteSpace(userDataDirectory)
                ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "North Assembly", "Monix")
                : userDataDirectory,
            "logs");
        CleanupExpiredFiles();
    }

    public IReadOnlyList<LogRow> LoadRecent(int maximumEntries)
    {
        maximumEntries = Math.Clamp(maximumEntries, 1, 3000);

        try
        {
            if (!Directory.Exists(_logsDirectory))
                return Array.Empty<LogRow>();

            var latestFile = new DirectoryInfo(_logsDirectory)
                .EnumerateFiles($"{FilePrefix}*.log", SearchOption.TopDirectoryOnly)
                .OrderByDescending(file => file.LastWriteTimeUtc)
                .FirstOrDefault();

            if (latestFile is null)
                return Array.Empty<LogRow>();

            var lines = new Queue<string>(maximumEntries);
            using (var stream = new FileStream(
                       latestFile.FullName,
                       FileMode.Open,
                       FileAccess.Read,
                       FileShare.ReadWrite | FileShare.Delete))
            using (var reader = new StreamReader(stream, Encoding.UTF8, detectEncodingFromByteOrderMarks: true))
            {
                while (reader.ReadLine() is { } line)
                {
                    if (string.IsNullOrWhiteSpace(line))
                        continue;

                    if (lines.Count == maximumEntries)
                        lines.Dequeue();

                    lines.Enqueue(line);
                }
            }

            var restored = new List<LogRow>(lines.Count);
            long highestEventId = 0;
            foreach (var line in lines)
            {
                if (!TryParseLine(line, out var row, out var eventId))
                    continue;

                restored.Add(row);
                highestEventId = Math.Max(highestEventId, eventId);
            }

            lock (_sync)
                _nextEventId = Math.Max(_nextEventId, highestEventId + 1);

            restored.Reverse();
            return restored;
        }
        catch (IOException)
        {
            return Array.Empty<LogRow>();
        }
        catch (UnauthorizedAccessException)
        {
            return Array.Empty<LogRow>();
        }
    }

    public void BeginNewSegment()
    {
        lock (_sync)
        {
            _activeFilePath = null;
            _forceNewSegment = true;
        }
    }

    public bool TryAppend(LogRow row)
    {
        ArgumentNullException.ThrowIfNull(row);

        try
        {
            lock (_sync)
            {
                Directory.CreateDirectory(_logsDirectory);
                var eventId = _nextEventId;
                var line = FormatLine(row, eventId);
                var filePath = ResolveLogFilePath();

                using (var stream = new FileStream(
                           filePath,
                           FileMode.Append,
                           FileAccess.Write,
                           FileShare.Read))
                using (var writer = new StreamWriter(stream, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false)))
                {
                    writer.WriteLine(line);
                    writer.Flush();
                    stream.Flush(flushToDisk: true);
                }

                _activeFilePath = filePath;
                _forceNewSegment = false;
                _nextEventId = eventId + 1;
                LastWriteError = null;
                SweepRetentionIfDue();
                return true;
            }
        }
        catch (IOException ex)
        {
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
        catch (UnauthorizedAccessException ex)
        {
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
        catch (ArgumentException ex)
        {
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
    }

    private string ResolveLogFilePath()
    {
        var now = DateTime.Now;
        var datePart = now.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture);
        var baseName = $"{FilePrefix}{datePart}";
        var basePath = Path.Combine(_logsDirectory, baseName + ".log");

        if (!_forceNewSegment)
        {
            var activeFileMatchesDate = _activeFilePath is not null &&
                                        (string.Equals(Path.GetFileName(_activeFilePath), baseName + ".log", StringComparison.OrdinalIgnoreCase) ||
                                         Path.GetFileName(_activeFilePath).StartsWith(baseName + "-", StringComparison.OrdinalIgnoreCase));

            if (activeFileMatchesDate &&
                File.Exists(_activeFilePath!) &&
                new FileInfo(_activeFilePath!).Length < MaximumLogFileBytes)
            {
                return _activeFilePath!;
            }

            var latestToday = new DirectoryInfo(_logsDirectory)
                .EnumerateFiles($"{baseName}*.log", SearchOption.TopDirectoryOnly)
                .OrderByDescending(file => file.LastWriteTimeUtc)
                .FirstOrDefault();

            if (latestToday is not null && latestToday.Length < MaximumLogFileBytes)
                return latestToday.FullName;

            if (latestToday is null && !File.Exists(basePath))
                return basePath;

            if (latestToday is null && new FileInfo(basePath).Length < MaximumLogFileBytes)
                return basePath;
        }

        var timePart = now.ToString("HHmmssfff", CultureInfo.InvariantCulture);
        for (var suffix = 0; suffix < 1000; suffix++)
        {
            var name = suffix == 0
                ? $"{baseName}-{timePart}.log"
                : $"{baseName}-{timePart}-{suffix:000}.log";
            var candidate = Path.Combine(_logsDirectory, name);
            if (!File.Exists(candidate))
                return candidate;
        }

        throw new IOException("No se pudo crear un segmento de registro dentro del límite de rotación.");
    }

    private void SweepRetentionIfDue()
    {
        var now = DateTime.UtcNow;
        if (now - _lastRetentionSweepUtc < TimeSpan.FromHours(1))
            return;

        _lastRetentionSweepUtc = now;
        var cutoff = now.AddDays(-RetentionDays);

        foreach (var file in Directory.EnumerateFiles(_logsDirectory, $"{FilePrefix}*.log", SearchOption.TopDirectoryOnly))
        {
            try
            {
                if (File.GetLastWriteTimeUtc(file) < cutoff)
                    File.Delete(file);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
        }
    }

    private void CleanupExpiredFiles()
    {
        try
        {
            if (!Directory.Exists(_logsDirectory))
                return;

            var cutoff = DateTime.UtcNow.AddDays(-RetentionDays);
            foreach (var file in Directory.EnumerateFiles(_logsDirectory, $"{FilePrefix}*.log", SearchOption.TopDirectoryOnly))
            {
                try
                {
                    if (File.GetLastWriteTimeUtc(file) < cutoff)
                        File.Delete(file);
                }
                catch (IOException)
                {
                }
                catch (UnauthorizedAccessException)
                {
                }
            }
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
    }

    private string FormatLine(LogRow row, long eventId)
    {
        var timestamp = DateTimeOffset.Now.ToString("yyyy-MM-dd'T'HH:mm:ss.fffzzz", CultureInfo.InvariantCulture);
        var severity = SanitizeBracketToken(row.Level.ToUpperInvariant());
        var source = SanitizeBracketToken(row.Source);
        var idToken = EncodeToken(row.Id);
        var message = SanitizeMessage(row.Message);

        return string.Concat(
            timestamp,
            " [", severity, "]",
            " [", source, "]",
            " [module=Monix.Desktop]",
            " [service=Dashboard]",
            " [session=", _sessionId, "]",
            " [event=", eventId.ToString(CultureInfo.InvariantCulture), "]",
            " [pid=", Environment.ProcessId.ToString(CultureInfo.InvariantCulture), "]",
            " [tid=", Environment.CurrentManagedThreadId.ToString(CultureInfo.InvariantCulture), "] ",
            message,
            " { wpf-id64=", idToken, " }");
    }

    private static bool TryParseLine(string line, out LogRow row, out long eventId)
    {
        row = new LogRow("N/D", "History", "INFO", "HISTORY", string.Empty);
        eventId = 0;

        var firstSpace = line.IndexOf(' ');
        if (firstSpace <= 0)
            return false;

        var timestamp = line[..firstSpace];
        var cursor = firstSpace + 1;
        if (!TryReadBracketToken(line, ref cursor, out var severity) ||
            !TryReadBracketToken(line, ref cursor, out var source))
        {
            return false;
        }

        string? eventToken = null;
        for (var index = 0; index < 6; index++)
        {
            if (!TryReadBracketToken(line, ref cursor, out var token))
                return false;

            if (index == 3)
                eventToken = token;
        }

        if (eventToken is not null && eventToken.StartsWith("event=", StringComparison.Ordinal))
            long.TryParse(eventToken.AsSpan(6), NumberStyles.None, CultureInfo.InvariantCulture, out eventId);

        var payload = cursor < line.Length ? line[cursor..].TrimStart() : string.Empty;
        var metadataStart = payload.LastIndexOf(" { ", StringComparison.Ordinal);
        var metadata = string.Empty;
        if (metadataStart >= 0 && payload.EndsWith('}'))
        {
            metadata = payload[(metadataStart + 3)..^1];
            payload = payload[..metadataStart];
        }

        var id = TryDecodeWpfId(metadata, out var decodedId)
            ? decodedId
            : eventId > 0 ? eventId.ToString(CultureInfo.InvariantCulture) : "HISTORY";

        var time = DateTimeOffset.TryParse(
            timestamp,
            CultureInfo.InvariantCulture,
            DateTimeStyles.AssumeLocal,
            out var parsedTime)
            ? parsedTime.ToLocalTime().ToString("HH:mm:ss", CultureInfo.InvariantCulture)
            : ExtractClockText(timestamp);

        row = new LogRow(time, source, severity, id, payload);
        return true;
    }

    private static bool TryReadBracketToken(string line, ref int cursor, out string token)
    {
        token = string.Empty;
        while (cursor < line.Length && char.IsWhiteSpace(line[cursor]))
            cursor++;

        if (cursor >= line.Length || line[cursor] != '[')
            return false;

        var end = line.IndexOf(']', cursor + 1);
        if (end < 0)
            return false;

        token = line[(cursor + 1)..end];
        cursor = end + 1;
        return true;
    }

    private static bool TryDecodeWpfId(string metadata, out string id)
    {
        id = string.Empty;
        const string marker = "wpf-id64=";
        var markerStart = metadata.IndexOf(marker, StringComparison.Ordinal);
        if (markerStart < 0)
            return false;

        var encoded = metadata[(markerStart + marker.Length)..].Trim();
        if (encoded.Length == 0)
            return true;

        encoded = encoded.Replace('-', '+').Replace('_', '/');
        encoded = encoded.PadRight((encoded.Length + 3) / 4 * 4, '=');

        try
        {
            id = Encoding.UTF8.GetString(Convert.FromBase64String(encoded));
            return true;
        }
        catch (FormatException)
        {
            return false;
        }
    }

    private static string EncodeToken(string value)
    {
        var encoded = Convert.ToBase64String(Encoding.UTF8.GetBytes(value ?? string.Empty));
        return encoded.TrimEnd('=').Replace('+', '-').Replace('/', '_');
    }

    private static string SanitizeBracketToken(string value) =>
        value.Replace("[", "(").Replace("]", ")").Replace('\r', ' ').Replace('\n', ' ');

    private static string SanitizeMessage(string value) =>
        value.Replace('\0', ' ').Replace('\r', ' ').Replace('\n', ' ');

    private static string ExtractClockText(string timestamp)
    {
        if (timestamp.Length >= 19 && timestamp[10] == 'T')
            return timestamp.Substring(11, 8);

        return timestamp;
    }
}
