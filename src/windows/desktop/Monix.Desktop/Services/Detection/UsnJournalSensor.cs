using System.Collections.Concurrent;
using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;
using System.Text.Json;
using Microsoft.Win32.SafeHandles;

namespace Monix.Desktop.Services.Detection;

public sealed record UsnJournalSensorEvent(
    string Volume,
    string FileReference,
    string ParentFileReference,
    string FileName,
    long Usn,
    DateTimeOffset? TimestampUtc,
    UsnChangeReason Reason,
    uint FileAttributes,
    string EventKind);

public sealed record UsnJournalVolumeResult(
    string Volume,
    bool Available,
    string Detail,
    long? JournalId,
    long? NextUsn);

public sealed record UsnJournalStartResult(
    IReadOnlyList<UsnJournalVolumeResult> Volumes,
    int ActiveVolumes,
    int UnavailableVolumes);

/// <summary>
/// Read-only NTFS USN Journal consumer. It never creates, deletes, or resizes
/// a journal. Each volume starts at its current NextUsn unless a compatible
/// durable checkpoint exists; historical records are not imported by default.
/// </summary>
public sealed class UsnJournalSensor : IAsyncDisposable
{
    private const uint GenericRead = 0x80000000;
    private const uint ShareRead = 0x00000001;
    private const uint ShareWrite = 0x00000002;
    private const uint ShareDelete = 0x00000004;
    private const uint OpenExisting = 3;
    private const uint FileFlagBackupSemantics = 0x02000000;
    private const uint FsctlQueryUsnJournal = 0x000900F4;
    private const uint FsctlReadUsnJournal = 0x000900BB;
    private const int QueryBufferSize = 64;
    private const int ReadBufferSize = 1024 * 1024;
    private static readonly TimeSpan PollInterval = TimeSpan.FromMilliseconds(750);
    private static readonly TimeSpan JournalQueryInterval = TimeSpan.FromSeconds(15);
    private static readonly JsonSerializerOptions JsonOptions = new() { WriteIndented = true };

    private readonly string _checkpointPath;
    private readonly Action<UsnJournalSensorEvent> _eventReceived;
    private readonly Action<string, string> _healthChanged;
    private readonly ConcurrentDictionary<string, VolumeWorker> _workers =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly CancellationTokenSource _shutdown = new();
    private readonly object _checkpointSync = new();
    private Dictionary<string, UsnCheckpoint> _checkpoints = new(StringComparer.OrdinalIgnoreCase);
    private int _started;
    private int _disposed;

    public UsnJournalSensor(
        string checkpointPath,
        Action<UsnJournalSensorEvent> eventReceived,
        Action<string, string> healthChanged)
    {
        _checkpointPath = Path.GetFullPath(checkpointPath);
        _eventReceived = eventReceived;
        _healthChanged = healthChanged;
        LoadCheckpoints();
    }

    public bool IsRunning => Volatile.Read(ref _started) != 0;
    public int ActiveVolumeCount => _workers.Values.Count(worker => worker.IsActive);
    public int UnavailableVolumeCount { get; private set; }
    public long DroppedEvents => Interlocked.Read(ref _droppedEvents);
    private long _droppedEvents;

    public async Task<UsnJournalStartResult> StartAsync(CancellationToken cancellationToken = default)
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        if (Interlocked.Exchange(ref _started, 1) != 0)
            return new UsnJournalStartResult(Array.Empty<UsnJournalVolumeResult>(), ActiveVolumeCount, 0);

        using var linked = CancellationTokenSource.CreateLinkedTokenSource(
            cancellationToken, _shutdown.Token);
        var results = new List<UsnJournalVolumeResult>();

        foreach (var drive in DriveInfo.GetDrives().Where(item =>
                     item.DriveType == DriveType.Fixed && item.IsReady))
        {
            linked.Token.ThrowIfCancellationRequested();
            var volume = drive.RootDirectory.FullName;
            try
            {
                var worker = await StartVolumeAsync(volume, linked.Token).ConfigureAwait(false);
                if (worker is not null)
                {
                    _workers[volume] = worker;
                    results.Add(new UsnJournalVolumeResult(
                        volume, true, worker.Detail, worker.JournalId, worker.NextUsn));
                }
                else
                {
                    results.Add(new UsnJournalVolumeResult(
                        volume, false, "No se pudo iniciar el lector USN.", null, null));
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                       Win32Exception or InvalidOperationException or
                                       NotSupportedException)
            {
                var detail = $"{ex.GetType().Name}: {ex.Message}";
                results.Add(new UsnJournalVolumeResult(volume, false, detail, null, null));
                _healthChanged(volume, detail);
            }
        }

        UnavailableVolumeCount = results.Count(item => !item.Available);
        return new UsnJournalStartResult(
            results,
            results.Count(item => item.Available),
            UnavailableVolumeCount);
    }

    private async Task<VolumeWorker?> StartVolumeAsync(
        string volume,
        CancellationToken cancellationToken)
    {
        var devicePath = "\\\\.\\" + volume.TrimEnd('\\');
        var handle = CreateFile(
            devicePath,
            GenericRead,
            ShareRead | ShareWrite | ShareDelete,
            IntPtr.Zero,
            OpenExisting,
            FileFlagBackupSemantics,
            IntPtr.Zero);

        if (handle.IsInvalid)
        {
            var error = Marshal.GetLastWin32Error();
            handle.Dispose();
            throw new Win32Exception(error, $"No se pudo abrir {devicePath} para lectura del USN Journal.");
        }

        try
        {
            var journal = QueryJournal(handle);
            var checkpoint = GetCompatibleCheckpoint(volume, journal);
            var cursor = checkpoint?.NextUsn ?? journal.NextUsn;
            var worker = new VolumeWorker(
                volume,
                handle,
                journal.JournalId,
                cursor,
                journal.FirstUsn,
                journal.NextUsn,
                checkpoint is null
                    ? "Línea base establecida en NextUsn actual; no se importa histórico."
                    : "Checkpoint compatible restaurado.");

            worker.Task = Task.Run(() => RunVolumeAsync(worker, _shutdown.Token), CancellationToken.None);
            await Task.Yield();
            return worker;
        }
        catch
        {
            handle.Dispose();
            throw;
        }
    }

    private async Task RunVolumeAsync(VolumeWorker worker, CancellationToken cancellationToken)
    {
        var lastJournalQuery = DateTimeOffset.MinValue;
        var lastCheckpoint = DateTimeOffset.UtcNow;
        var buffer = new byte[ReadBufferSize];

        try
        {
            while (!cancellationToken.IsCancellationRequested)
            {
                if (DateTimeOffset.UtcNow - lastJournalQuery >= JournalQueryInterval)
                {
                    var current = QueryJournal(worker.Handle);
                    if (current.JournalId != worker.JournalId)
                    {
                        ReportGap(worker, "El JournalID cambió; el diario fue recreado o sustituido.");
                        worker.JournalId = current.JournalId;
                        worker.Cursor = current.NextUsn;
                        worker.FirstUsn = current.FirstUsn;
                    }
                    else if (worker.Cursor < current.FirstUsn || worker.Cursor < current.LowestValidUsn)
                    {
                        ReportGap(worker,
                            $"El cursor USN {worker.Cursor} quedó por debajo del primer USN válido {current.FirstUsn}/{current.LowestValidUsn}.");
                        worker.Cursor = current.NextUsn;
                    }
                    else if (worker.Cursor > current.NextUsn)
                    {
                        ReportGap(worker,
                            $"El cursor USN {worker.Cursor} supera NextUsn {current.NextUsn}; se reinicia la continuidad.");
                        worker.Cursor = current.NextUsn;
                    }

                    worker.FirstUsn = current.FirstUsn;
                    worker.NextUsn = current.NextUsn;
                    lastJournalQuery = DateTimeOffset.UtcNow;
                }

                var request = new ReadUsnJournalData
                {
                    StartUsn = worker.Cursor,
                    ReasonMask = uint.MaxValue,
                    ReturnOnlyOnClose = 0,
                    Timeout = 0,
                    BytesToWaitFor = 0,
                    UsnJournalId = worker.JournalId
                };

                var input = Marshal.AllocHGlobal(Marshal.SizeOf<ReadUsnJournalData>());
                var output = Marshal.AllocHGlobal(buffer.Length);
                try
                {
                    Marshal.StructureToPtr(request, input, false);
                    if (!DeviceIoControl(
                            worker.Handle,
                            FsctlReadUsnJournal,
                            input,
                            (uint)Marshal.SizeOf<ReadUsnJournalData>(),
                            output,
                            (uint)buffer.Length,
                            out var bytesReturned,
                            IntPtr.Zero))
                    {
                        var error = Marshal.GetLastWin32Error();
                        if (error is 38 or 1167 or 87)
                        {
                            ReportGap(worker, $"FSCTL_READ_USN_JOURNAL devolvió Win32 {error}; se comprobará el diario.");
                            lastJournalQuery = DateTimeOffset.MinValue;
                        }
                        else
                        {
                            throw new Win32Exception(error, "FSCTL_READ_USN_JOURNAL falló.");
                        }
                    }
                    else if (bytesReturned >= sizeof(long))
                    {
                        Marshal.Copy(output, buffer, 0, checked((int)bytesReturned));
                        var nextUsn = BitConverter.ToInt64(buffer, 0);
                        var parse = UsnJournalRecordParser.Parse(
                            buffer.AsSpan(sizeof(long), checked((int)bytesReturned) - sizeof(long)));

                        if (parse.MalformedRecordCount > 0)
                        {
                            ReportGap(worker,
                                $"El lector encontró {parse.MalformedRecordCount} registros USN malformados; se conserva el cursor devuelto por Windows.");
                        }

                        if (parse.UnsupportedVersionCount > 0)
                        {
                            _healthChanged(worker.Volume,
                                $"{parse.UnsupportedVersionCount} registros USN de versión no compatible; no se interpretan ni se atribuyen.");
                        }

                        foreach (var record in parse.Records)
                        {
                            if (record.Usn < worker.Cursor)
                                continue;

                            try
                            {
                                _eventReceived(new UsnJournalSensorEvent(
                                    worker.Volume,
                                    record.FileReference,
                                    record.ParentFileReference,
                                    record.FileName,
                                    record.Usn,
                                    record.TimestampUtc,
                                    record.Reason,
                                    record.FileAttributes,
                                    ClassifyReason(record.Reason)));
                            }
                            catch
                            {
                                Interlocked.Increment(ref _droppedEvents);
                            }
                        }

                        worker.Cursor = Math.Max(worker.Cursor, nextUsn);
                        worker.NextUsn = nextUsn;
                        if (DateTimeOffset.UtcNow - lastCheckpoint >= TimeSpan.FromSeconds(3))
                        {
                            SaveCheckpoint(worker);
                            lastCheckpoint = DateTimeOffset.UtcNow;
                        }
                    }
                }
                finally
                {
                    Marshal.FreeHGlobal(input);
                    Marshal.FreeHGlobal(output);
                }

                await Task.Delay(PollInterval, cancellationToken).ConfigureAwait(false);
            }
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                                   Win32Exception or InvalidOperationException)
        {
            worker.IsActive = false;
            _healthChanged(worker.Volume, $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            SaveCheckpoint(worker);
            worker.Handle.Dispose();
            worker.IsActive = false;
        }
    }

    private static string ClassifyReason(UsnChangeReason reason)
    {
        if ((reason & UsnChangeReason.FileCreate) != 0) return "FILE_CREATED";
        if ((reason & UsnChangeReason.FileDelete) != 0) return "FILE_DELETED";
        if ((reason & UsnChangeReason.RenameOldName) != 0) return "RENAME_OLD_NAME";
        if ((reason & UsnChangeReason.RenameNewName) != 0) return "RENAME_NEW_NAME";
        if ((reason & (UsnChangeReason.DataOverwrite | UsnChangeReason.DataExtend |
                       UsnChangeReason.DataTruncation | UsnChangeReason.NamedDataOverwrite |
                       UsnChangeReason.NamedDataExtend | UsnChangeReason.NamedDataTruncation)) != 0)
            return "FILE_DATA_CHANGED";
        if ((reason & UsnChangeReason.SecurityChange) != 0) return "SECURITY_CHANGED";
        if ((reason & UsnChangeReason.BasicInfoChange) != 0) return "BASIC_INFO_CHANGED";
        if ((reason & UsnChangeReason.ReparsePointChange) != 0) return "REPARSE_POINT_CHANGED";
        if ((reason & UsnChangeReason.HardLinkChange) != 0) return "HARD_LINK_CHANGED";
        return "FILE_METADATA_CHANGED";
    }

    private void ReportGap(VolumeWorker worker, string reason)
    {
        worker.GapCount++;
        worker.LastGap = DateTimeOffset.UtcNow;
        _healthChanged(worker.Volume, "[CAPTURE_GAP] " + reason);
    }

    private JournalData QueryJournal(SafeFileHandle handle)
    {
        var output = Marshal.AllocHGlobal(QueryBufferSize);
        try
        {
            if (!DeviceIoControl(
                    handle, FsctlQueryUsnJournal,
                    IntPtr.Zero, 0, output, QueryBufferSize,
                    out var bytesReturned, IntPtr.Zero))
                throw new Win32Exception(Marshal.GetLastWin32Error(), "FSCTL_QUERY_USN_JOURNAL falló.");

            if (bytesReturned < 56)
                throw new InvalidDataException($"FSCTL_QUERY_USN_JOURNAL devolvió {bytesReturned} bytes; se requieren al menos 56.");

            return new JournalData(
                Marshal.ReadInt64(output, 0),
                Marshal.ReadInt64(output, 8),
                Marshal.ReadInt64(output, 16),
                Marshal.ReadInt64(output, 24),
                Marshal.ReadInt64(output, 32));
        }
        finally
        {
            Marshal.FreeHGlobal(output);
        }
    }

    private UsnCheckpoint? GetCompatibleCheckpoint(string volume, JournalData journal)
    {
        lock (_checkpointSync)
        {
            if (!_checkpoints.TryGetValue(volume, out var checkpoint) ||
                checkpoint.JournalId != journal.JournalId ||
                checkpoint.NextUsn < journal.FirstUsn ||
                checkpoint.NextUsn < journal.LowestValidUsn ||
                checkpoint.NextUsn > journal.NextUsn)
                return null;

            return checkpoint;
        }
    }

    private void SaveCheckpoint(VolumeWorker worker)
    {
        lock (_checkpointSync)
        {
            _checkpoints[worker.Volume] = new UsnCheckpoint(
                worker.Volume,
                worker.JournalId,
                worker.Cursor,
                DateTimeOffset.UtcNow);
            try
            {
                var directory = Path.GetDirectoryName(_checkpointPath)!;
                Directory.CreateDirectory(directory);
                var temporary = _checkpointPath + ".tmp";
                File.WriteAllText(temporary, JsonSerializer.Serialize(_checkpoints, JsonOptions));
                File.Move(temporary, _checkpointPath, true);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
            {
                _healthChanged(worker.Volume, $"No se pudo persistir el checkpoint USN: {ex.GetType().Name}: {ex.Message}");
            }
        }
    }

    private void LoadCheckpoints()
    {
        try
        {
            if (!File.Exists(_checkpointPath))
                return;
            var loaded = JsonSerializer.Deserialize<Dictionary<string, UsnCheckpoint>>(
                File.ReadAllText(_checkpointPath));
            if (loaded is not null)
                _checkpoints = new Dictionary<string, UsnCheckpoint>(
                    loaded, StringComparer.OrdinalIgnoreCase);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
        {
            _healthChanged("USN", $"No se pudieron cargar checkpoints USN; se establecerán nuevas líneas base: {ex.GetType().Name}.");
            _checkpoints.Clear();
        }
    }

    public async Task StopAsync()
    {
        if (!IsRunning)
            return;

        _shutdown.Cancel();
        var tasks = _workers.Values.Select(worker => worker.Task).Where(task => task is not null).Cast<Task>().ToArray();
        if (tasks.Length > 0)
        {
            try { await Task.WhenAll(tasks).WaitAsync(TimeSpan.FromSeconds(5)).ConfigureAwait(false); }
            catch (TimeoutException) { }
            catch (OperationCanceledException) { }
        }
        _workers.Clear();
        Interlocked.Exchange(ref _started, 0);
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0)
            return;
        await StopAsync().ConfigureAwait(false);
        _shutdown.Dispose();
    }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern SafeFileHandle CreateFile(
        string fileName, uint desiredAccess, uint shareMode, IntPtr securityAttributes,
        uint creationDisposition, uint flagsAndAttributes, IntPtr templateFile);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool DeviceIoControl(
        SafeFileHandle device, uint controlCode, IntPtr inputBuffer, uint inputBufferSize,
        IntPtr outputBuffer, uint outputBufferSize, out uint bytesReturned, IntPtr overlapped);

    [StructLayout(LayoutKind.Sequential)]
    private struct ReadUsnJournalData
    {
        public long StartUsn;
        public uint ReasonMask;
        public uint ReturnOnlyOnClose;
        public long Timeout;
        public long BytesToWaitFor;
        public long UsnJournalId;
    }

    private sealed record JournalData(
        long JournalId,
        long FirstUsn,
        long NextUsn,
        long LowestValidUsn,
        long MaximumUsn);

    private sealed record UsnCheckpoint(
        string Volume,
        long JournalId,
        long NextUsn,
        DateTimeOffset SavedAtUtc);

    private sealed class VolumeWorker(
        string volume,
        SafeFileHandle handle,
        long journalId,
        long cursor,
        long firstUsn,
        long nextUsn,
        string detail)
    {
        public string Volume { get; } = volume;
        public SafeFileHandle Handle { get; } = handle;
        public long JournalId { get; set; } = journalId;
        public long Cursor { get; set; } = cursor;
        public long FirstUsn { get; set; } = firstUsn;
        public long NextUsn { get; set; } = nextUsn;
        public string Detail { get; } = detail;
        public bool IsActive { get; set; } = true;
        public long GapCount { get; set; }
        public DateTimeOffset? LastGap { get; set; }
        public Task? Task { get; set; }
    }
}
