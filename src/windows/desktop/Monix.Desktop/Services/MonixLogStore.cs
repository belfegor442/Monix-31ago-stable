using System.Globalization;
using System.IO;
using System.Text;
using System.Text.Json;
using Monix.Desktop.ViewModels;

namespace Monix.Desktop.Services;

public sealed class MonixLogStore
{
    private const long MaximumLogFileBytes = 10L * 1024 * 1024;
    private const long DefaultMaximumPendingBatchBytes = 32L * 1024 * 1024;
    private const long DefaultMaximumPendingTotalBytes = 256L * 1024 * 1024;
    private const int RetentionDays = 7;
    private const string FilePrefix = "monix-";
    private readonly object _sync = new();
    private readonly string _logsDirectory;
    private readonly string _pendingDirectory;
    private readonly long _maximumPendingBatchBytes;
    private readonly long _maximumPendingTotalBytes;
    private readonly HashSet<string> _persistedIds = new(StringComparer.OrdinalIgnoreCase);
    private bool _persistedIndexDirty;
    private long _lastSpoolTicks;
    private readonly string _sessionId = Guid.NewGuid().ToString("N");
    private string? _activeFilePath;
    private bool _forceNewSegment;
    private long _nextEventId = 1;
    private DateTime _lastRetentionSweepUtc = DateTime.MinValue;

    public string? LastWriteError { get; private set; }

    public MonixLogStore(
        string? logsDirectoryOverride = null,
        long maximumPendingBatchBytes = DefaultMaximumPendingBatchBytes,
        long maximumPendingTotalBytes = DefaultMaximumPendingTotalBytes)
    {
        if (maximumPendingBatchBytes <= 0)
            throw new ArgumentOutOfRangeException(nameof(maximumPendingBatchBytes));
        if (maximumPendingTotalBytes < maximumPendingBatchBytes)
            throw new ArgumentOutOfRangeException(nameof(maximumPendingTotalBytes));

        _maximumPendingBatchBytes = maximumPendingBatchBytes;
        _maximumPendingTotalBytes = maximumPendingTotalBytes;
        var userDataDirectory = Path.GetDirectoryName(MonixSettingsStore.SettingsPath);
        _logsDirectory = string.IsNullOrWhiteSpace(logsDirectoryOverride)
            ? Path.Combine(
                string.IsNullOrWhiteSpace(userDataDirectory)
                    ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "North Assembly", "Monix")
                    : userDataDirectory,
                "logs")
            : Path.GetFullPath(logsDirectoryOverride);
        _pendingDirectory = Path.Combine(_logsDirectory, "pending");
        CleanupExpiredFiles();
        RebuildPersistedIdIndex();
        RecoverPendingBatches();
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

    public IReadOnlyList<LogRow> LoadArchive(int maximumEntries = 250_000)
    {
        maximumEntries = Math.Clamp(maximumEntries, 1, 1_000_000);
        if (!Directory.Exists(_logsDirectory))
            return Array.Empty<LogRow>();

        var restored = new Queue<LogRow>(Math.Min(maximumEntries, 8192));
        var files = new DirectoryInfo(_logsDirectory)
            .EnumerateFiles($"{FilePrefix}*.log", SearchOption.TopDirectoryOnly)
            .OrderBy(file => file.LastWriteTimeUtc)
            .ThenBy(file => file.Name, StringComparer.OrdinalIgnoreCase);

        foreach (var file in files)
        {
            using var stream = new FileStream(
                file.FullName,
                FileMode.Open,
                FileAccess.Read,
                FileShare.ReadWrite | FileShare.Delete,
                64 * 1024,
                FileOptions.SequentialScan);
            using var reader = new StreamReader(stream, Encoding.UTF8, detectEncodingFromByteOrderMarks: true);

            while (reader.ReadLine() is { } line)
            {
                if (string.IsNullOrWhiteSpace(line) || !TryParseLine(line, out var row, out _))
                    continue;

                if (restored.Count == maximumEntries)
                    restored.Dequeue();

                restored.Enqueue(row);
            }
        }

        return restored.ToArray();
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
                if (!EnsurePersistedIdIndex())
                    return false;

                if (_persistedIds.Contains(row.PersistenceId))
                {
                    LastWriteError = null;
                    return true;
                }

                Directory.CreateDirectory(_logsDirectory);
                var eventId = _nextEventId;
                var filePath = ResolveLogFilePath();
                EnsureTrailingLineBoundary(filePath);

                using (var stream = new FileStream(
                           filePath,
                           FileMode.Append,
                           FileAccess.Write,
                           FileShare.Read))
                using (var writer = new StreamWriter(stream, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false)))
                {
                    writer.WriteLine(FormatLine(row, eventId));
                    writer.Flush();
                    stream.Flush(flushToDisk: true);
                }

                _activeFilePath = filePath;
                _forceNewSegment = false;
                _nextEventId = eventId + 1;
                _persistedIds.Add(row.PersistenceId);
                LastWriteError = null;
                SweepRetentionIfDue();
                return true;
            }
        }
        catch (IOException ex)
        {
            _persistedIndexDirty = true;
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
        catch (UnauthorizedAccessException ex)
        {
            _persistedIndexDirty = true;
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
        catch (ArgumentException ex)
        {
            _persistedIndexDirty = true;
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
    }

    public bool TryAppendBatch(IReadOnlyList<LogRow> rows)
    {
        ArgumentNullException.ThrowIfNull(rows);
        if (rows.Count == 0)
            return true;

        try
        {
            lock (_sync)
            {
                if (!EnsurePersistedIdIndex())
                    return false;

                var pendingRows = rows
                    .Where(row => row is not null && !_persistedIds.Contains(row.PersistenceId))
                    .DistinctBy(row => row.PersistenceId, StringComparer.OrdinalIgnoreCase)
                    .ToArray();
                if (pendingRows.Length == 0)
                {
                    LastWriteError = null;
                    return true;
                }

                Directory.CreateDirectory(_logsDirectory);
                var appendedIds = new List<string>(pendingRows.Length);

                FileStream? stream = null;
                StreamWriter? writer = null;
                string? currentPath = null;

                try
                {
                    foreach (var row in pendingRows)
                    {
                        var filePath = ResolveLogFilePath();
                        if (!string.Equals(filePath, currentPath, StringComparison.OrdinalIgnoreCase))
                        {
                            if (writer is not null && stream is not null)
                            {
                                writer.Flush();
                                stream.Flush(flushToDisk: true);
                                writer.Dispose();
                                stream.Dispose();
                            }

                            EnsureTrailingLineBoundary(filePath);
                            stream = new FileStream(
                                filePath,
                                FileMode.Append,
                                FileAccess.Write,
                                FileShare.Read);
                            writer = new StreamWriter(
                                stream,
                                new UTF8Encoding(encoderShouldEmitUTF8Identifier: false),
                                64 * 1024,
                                leaveOpen: true);
                            currentPath = filePath;
                        }

                        writer!.WriteLine(FormatLine(row, _nextEventId));
                        _nextEventId++;
                        appendedIds.Add(row.PersistenceId);
                    }

                    if (writer is not null && stream is not null)
                    {
                        writer.Flush();
                        stream.Flush(flushToDisk: true);
                        _activeFilePath = currentPath;
                        _forceNewSegment = false;
                    }
                }
                finally
                {
                    writer?.Dispose();
                    stream?.Dispose();
                }

                _persistedIds.UnionWith(appendedIds);
                LastWriteError = null;
                SweepRetentionIfDue();
                return true;
            }
        }
        catch (IOException ex)
        {
            _persistedIndexDirty = true;
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
        catch (UnauthorizedAccessException ex)
        {
            _persistedIndexDirty = true;
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
        catch (ArgumentException ex)
        {
            _persistedIndexDirty = true;
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
    }

    public bool TryStageBatch(IReadOnlyList<LogRow> rows, out string? stagedPath)
    {
        ArgumentNullException.ThrowIfNull(rows);
        stagedPath = null;
        if (rows.Count == 0)
            return true;

        string? temporaryPath = null;
        try
        {
            var persistedRows = rows
                .Where(row => row is not null)
                .DistinctBy(row => row.PersistenceId, StringComparer.OrdinalIgnoreCase)
                .Select(row =>
                {
                    if (!Guid.TryParseExact(row.PersistenceId, "N", out _))
                        throw new JsonException("Un identificador de persistencia del LOG no es válido.");

                    return new PersistedLogRow(
                        row.PersistenceId,
                        row.Time,
                        row.Source,
                        row.Level,
                        row.Id,
                        row.Message);
                })
                .ToArray();

            if (persistedRows.Length == 0)
                return true;

            var payload = JsonSerializer.SerializeToUtf8Bytes(persistedRows);
            if (payload.LongLength > _maximumPendingBatchBytes)
            {
                LastWriteError = $"El lote de LOG ({payload.LongLength:N0} bytes) supera el límite de {_maximumPendingBatchBytes:N0} bytes.";
                return false;
            }

            lock (_sync)
            {
                Directory.CreateDirectory(_pendingDirectory);
                var existingSpoolBytes = GetSpoolBytesUnsafe();
                if (existingSpoolBytes < 0)
                {
                    LastWriteError = "No se pudo determinar el espacio ocupado por los lotes pendientes.";
                    return false;
                }

                if (existingSpoolBytes > _maximumPendingTotalBytes - payload.LongLength)
                {
                    LastWriteError =
                        $"El spool de LOG alcanzaría el límite de {_maximumPendingTotalBytes:N0} bytes; " +
                        $"ocupados={existingSpoolBytes:N0}, lote={payload.LongLength:N0}.";
                    return false;
                }

                _lastSpoolTicks = Math.Max(DateTime.UtcNow.Ticks, checked(_lastSpoolTicks + 1));
                var fileName = $"{_lastSpoolTicks:D19}-{Guid.NewGuid():N}.pending";
                stagedPath = Path.Combine(_pendingDirectory, fileName);
                temporaryPath = stagedPath + ".tmp";

                using (var stream = new FileStream(
                           temporaryPath,
                           FileMode.CreateNew,
                           FileAccess.Write,
                           FileShare.None,
                           64 * 1024,
                           FileOptions.WriteThrough))
                {
                    stream.Write(payload);
                    stream.Flush(flushToDisk: true);
                }

                File.Move(temporaryPath, stagedPath);
                temporaryPath = null;
                LastWriteError = null;
                return true;
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                   ArgumentException or JsonException or NotSupportedException)
        {
            if (temporaryPath is not null)
            {
                try { File.Delete(temporaryPath); } catch (IOException) { }
                catch (UnauthorizedAccessException) { }
            }

            stagedPath = null;
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
    }

    /// <summary>
    /// Commits a previously staged batch. The spool is removed only after the
    /// text log is flushed to disk. Persistence IDs make replay idempotent.
    /// </summary>
    public bool TryCommitStagedBatch(string stagedPath)
    {
        if (string.IsNullOrWhiteSpace(stagedPath))
        {
            LastWriteError = "La ruta del lote pendiente está vacía.";
            return false;
        }

        string fullPath;
        try
        {
            fullPath = Path.GetFullPath(stagedPath);
            var expectedDirectory = Path.GetFullPath(_pendingDirectory)
                .TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
            if (!fullPath.StartsWith(expectedDirectory, StringComparison.OrdinalIgnoreCase) ||
                !fullPath.EndsWith(".pending", StringComparison.OrdinalIgnoreCase))
            {
                LastWriteError = "La ruta del lote no pertenece al directorio de recuperación de Monix.";
                return false;
            }

            var stagedLength = new FileInfo(fullPath).Length;
            if (stagedLength > _maximumPendingBatchBytes)
                throw new JsonException(
                    $"El lote pendiente ({stagedLength:N0} bytes) supera el límite de {_maximumPendingBatchBytes:N0} bytes.");

            var bytes = File.ReadAllBytes(fullPath);
            var payloadOffset = bytes.Length >= 3 &&
                                bytes[0] == 0xEF &&
                                bytes[1] == 0xBB &&
                                bytes[2] == 0xBF
                ? 3
                : 0;
            var persistedRows = JsonSerializer.Deserialize<PersistedLogRow[]>(
                bytes.AsSpan(payloadOffset));
            if (persistedRows is null)
                throw new JsonException("El lote pendiente no contiene una colección válida.");

            if (persistedRows.Length == 0 ||
                persistedRows.Any(item =>
                    item is null ||
                    !Guid.TryParseExact(item.PersistenceId, "N", out _) ||
                    item.Time is null ||
                    item.Source is null ||
                    item.Level is null ||
                    item.Id is null ||
                    item.Message is null))
            {
                throw new JsonException("El lote pendiente contiene filas incompletas o identificadores no válidos.");
            }

            var rows = persistedRows
                .DistinctBy(item => item.PersistenceId, StringComparer.OrdinalIgnoreCase)
                .Select(item => new LogRow(item.Time, item.Source, item.Level, item.Id, item.Message)
                {
                    PersistenceId = item.PersistenceId
                })
                .ToArray();

            if (!TryAppendBatch(rows))
                return false;

            File.Delete(fullPath);
            LastWriteError = null;
            return true;
        }
        catch (JsonException ex)
        {
            LastWriteError = $"JSON de recuperación no válido: {ex.Message}";
            QuarantinePendingBatch(stagedPath);
            return false;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException)
        {
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return false;
        }
    }

    public int RecoverPendingBatches()
    {
        try
        {
            if (!Directory.Exists(_pendingDirectory))
                return 0;

            // A crash between the durable temp-file flush and atomic rename leaves
            // a complete or partial .pending.tmp. Promote it into the normal recovery
            // path; valid batches commit, malformed ones are quarantined.
            foreach (var temporary in Directory.EnumerateFiles(
                         _pendingDirectory,
                         "*",
                         SearchOption.TopDirectoryOnly)
                     .Where(file => file.EndsWith(".pending.tmp", StringComparison.OrdinalIgnoreCase))
                     .ToArray())
            {
                var destination = temporary[..^4];
                if (File.Exists(destination))
                {
                    QuarantinePendingBatch(temporary);
                    continue;
                }

                try
                {
                    File.Move(temporary, destination);
                }
                catch (IOException)
                {
                    // Leave the temp file untouched for a future recovery attempt.
                }
                catch (UnauthorizedAccessException)
                {
                    // Leave the temp file untouched for a future recovery attempt.
                }
            }

            var existingSpoolTicks = Directory.EnumerateFiles(
                    _pendingDirectory,
                    "*.pending",
                    SearchOption.TopDirectoryOnly)
                .Select(file => Path.GetFileName(file).Split('-', 2)[0])
                .Select(value => long.TryParse(
                    value,
                    NumberStyles.None,
                    CultureInfo.InvariantCulture,
                    out var ticks) ? ticks : 0)
                .DefaultIfEmpty(0)
                .Max();
            _lastSpoolTicks = Math.Max(_lastSpoolTicks, existingSpoolTicks);

            var recovered = 0;
            var files = new DirectoryInfo(_pendingDirectory)
                .EnumerateFiles("*.pending", SearchOption.TopDirectoryOnly)
                .OrderBy(file => file.Name, StringComparer.OrdinalIgnoreCase)
                .Select(file => file.FullName)
                .ToArray();

            foreach (var file in files)
            {
                if (TryCommitStagedBatch(file))
                {
                    recovered++;
                    continue;
                }

                // Preserve temporal ordering: never commit a newer batch while
                // an older durable batch remains uncommitted.
                break;
            }

            return recovered;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            LastWriteError = $"{ex.GetType().Name}: {ex.Message}";
            return 0;
        }
    }

    public int PendingBatchCount
    {
        get
        {
            try
            {
                if (!Directory.Exists(_pendingDirectory))
                    return 0;

                return Directory.EnumerateFiles(_pendingDirectory, "*", SearchOption.TopDirectoryOnly)
                    .Count(file =>
                        file.EndsWith(".pending", StringComparison.OrdinalIgnoreCase) ||
                        file.EndsWith(".pending.tmp", StringComparison.OrdinalIgnoreCase));
            }
            catch (IOException)
            {
                return -1;
            }
            catch (UnauthorizedAccessException)
            {
                return -1;
            }
        }
    }

    /// <summary>
    /// Number of invalid/incomplete spool files preserved for manual inspection.
    /// A non-zero value means the store must not be reported as fully healthy.
    /// </summary>
    public int QuarantinedBatchCount
    {
        get
        {
            try
            {
                return Directory.Exists(_pendingDirectory)
                    ? Directory.EnumerateFiles(_pendingDirectory, "*.corrupt", SearchOption.TopDirectoryOnly).Count()
                    : 0;
            }
            catch (IOException)
            {
                return -1;
            }
            catch (UnauthorizedAccessException)
            {
                return -1;
            }
        }
    }

    /// <summary>Bytes occupied by pending, temporary and quarantined spool files.</summary>
    public long PendingSpoolBytes
    {
        get
        {
            lock (_sync)
                return GetSpoolBytesUnsafe();
        }
    }

    private long GetSpoolBytesUnsafe()
    {
        try
        {
            if (!Directory.Exists(_pendingDirectory))
                return 0;

            long total = 0;
            foreach (var file in Directory.EnumerateFiles(_pendingDirectory, "*", SearchOption.TopDirectoryOnly))
            {
                if (!file.EndsWith(".pending", StringComparison.OrdinalIgnoreCase) &&
                    !file.EndsWith(".pending.tmp", StringComparison.OrdinalIgnoreCase) &&
                    !file.EndsWith(".corrupt", StringComparison.OrdinalIgnoreCase))
                    continue;

                total = checked(total + new FileInfo(file).Length);
            }

            return total;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or OverflowException)
        {
            return -1;
        }
    }

    private void QuarantinePendingBatch(string stagedPath)
    {
        try
        {
            var fullPath = Path.GetFullPath(stagedPath);
            var expectedDirectory = Path.GetFullPath(_pendingDirectory)
                .TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
            if (!fullPath.StartsWith(expectedDirectory, StringComparison.OrdinalIgnoreCase) ||
                !File.Exists(fullPath))
                return;

            var quarantinePath = Path.ChangeExtension(fullPath, ".corrupt");
            if (File.Exists(quarantinePath))
                quarantinePath = Path.Combine(
                    _pendingDirectory,
                    $"{Path.GetFileNameWithoutExtension(fullPath)}-{Guid.NewGuid():N}.corrupt");
            File.Move(fullPath, quarantinePath);
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
    }

    private bool EnsurePersistedIdIndex() =>
        !_persistedIndexDirty || RebuildPersistedIdIndex();

    private bool RebuildPersistedIdIndex()
    {
        _persistedIds.Clear();
        try
        {
            if (Directory.Exists(_logsDirectory))
            {
                foreach (var file in Directory.EnumerateFiles(
                             _logsDirectory,
                             $"{FilePrefix}*.log",
                             SearchOption.TopDirectoryOnly))
                {
                    foreach (var line in File.ReadLines(file, Encoding.UTF8))
                    {
                        if (TryReadPersistenceIdFromLine(line, out var persistenceId))
                            _persistedIds.Add(persistenceId);
                    }
                }
            }

            _persistedIndexDirty = false;
            return true;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            _persistedIndexDirty = true;
            LastWriteError = $"No se pudo reconstruir el índice de persistencia: {ex.GetType().Name}: {ex.Message}";
            return false;
        }
    }

    private static void EnsureTrailingLineBoundary(string filePath)
    {
        if (!File.Exists(filePath))
            return;

        using var stream = new FileStream(
            filePath,
            FileMode.Open,
            FileAccess.ReadWrite,
            FileShare.Read);
        if (stream.Length == 0)
            return;

        stream.Position = stream.Length - 1;
        if (stream.ReadByte() == (byte)'\n')
            return;

        stream.Position = stream.Length;
        stream.WriteByte((byte)'\n');
        stream.Flush(flushToDisk: true);
    }

    private static bool TryReadPersistenceIdFromLine(string line, out string persistenceId)
    {
        persistenceId = string.Empty;
        var metadataStart = line.LastIndexOf(" { ", StringComparison.Ordinal);
        if (metadataStart < 0 || !line.EndsWith('}'))
            return false;

        var metadata = line[(metadataStart + 3)..^1];
        return TryReadPersistenceId(metadata, out persistenceId);
    }

    private static bool TryReadPersistenceId(string metadata, out string persistenceId)
    {
        persistenceId = string.Empty;
        const string marker = "persist-id=";
        var markerStart = metadata.IndexOf(marker, StringComparison.Ordinal);
        if (markerStart < 0)
            return false;

        var valueStart = markerStart + marker.Length;
        var valueEnd = valueStart;
        while (valueEnd < metadata.Length &&
               !char.IsWhiteSpace(metadata[valueEnd]) &&
               metadata[valueEnd] != '}')
        {
            valueEnd++;
        }

        var candidate = metadata[valueStart..valueEnd];
        if (!Guid.TryParseExact(candidate, "N", out _))
            return false;

        persistenceId = candidate;
        return true;
    }

    private sealed record PersistedLogRow(
        string PersistenceId,
        string Time,
        string Source,
        string Level,
        string Id,
        string Message);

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
                {
                    File.Delete(file);
                    _persistedIndexDirty = true;
                }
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
            " { persist-id=", row.PersistenceId,
            " wpf-id64=", idToken, " }");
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
        if (payload.Contains(" { persist-id=", StringComparison.Ordinal) && !payload.EndsWith('}'))
            return false;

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

        var persistenceId = TryReadPersistenceId(metadata, out var savedPersistenceId)
            ? savedPersistenceId
            : Guid.NewGuid().ToString("N");
        row = new LogRow(time, source, severity, id, payload)
        {
            PersistenceId = persistenceId
        };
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
