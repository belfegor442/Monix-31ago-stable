using System.Diagnostics.Eventing.Reader;
using System.Globalization;
using System.IO;
using System.Text.Json;
using System.Threading.Channels;

namespace Monix.Desktop.Services.Detection;

public sealed class WindowsNativeEventChannelSensor : IAsyncDisposable
{
    private const int QueueCapacity = 8192;
    private static readonly TimeSpan CheckpointInterval = TimeSpan.FromSeconds(1);

    private readonly Dictionary<string, ChannelState> _channels;
    private readonly string _checkpointPath;
    private readonly object _checkpointSync = new();
    private readonly Channel<EventEnvelope> _events =
        Channel.CreateBounded<EventEnvelope>(new BoundedChannelOptions(QueueCapacity)
        {
            FullMode = BoundedChannelFullMode.Wait,
            SingleReader = true,
            SingleWriter = false,
            AllowSynchronousContinuations = false
        });

    private readonly Dictionary<string, ChannelCheckpoint> _savedCheckpoints =
        new(StringComparer.OrdinalIgnoreCase);
    private Task? _dispatchTask;
    private int _started;
    private int _stopped;
    private int _disposed;

    public WindowsNativeEventChannelSensor(IEnumerable<string> channels)
    {
        ArgumentNullException.ThrowIfNull(channels);
        _channels = channels
            .Where(channel => !string.IsNullOrWhiteSpace(channel))
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .ToDictionary(channel => channel, channel => new ChannelState(channel),
                StringComparer.OrdinalIgnoreCase);

        if (_channels.Count == 0)
            throw new ArgumentException("Se necesita al menos un canal de eventos.", nameof(channels));

        _checkpointPath = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "North Assembly",
            "Monix",
            "Detection",
            "extended-event-bookmarks.json");

        LoadCheckpoints();
    }

    public event Action<WindowsEventChannelBatch>? BatchRead;

    public IReadOnlyCollection<string> Channels => _channels.Keys.ToArray();

    public bool IsRunning =>
        Volatile.Read(ref _started) != 0 &&
        Volatile.Read(ref _stopped) == 0;

    public int ActiveSubscriptionCount =>
        _channels.Values.Count(state => state.IsWatching);

    public async Task StartAsync(CancellationToken cancellationToken = default)
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        cancellationToken.ThrowIfCancellationRequested();

        if (Volatile.Read(ref _stopped) != 0)
            throw new InvalidOperationException("La instancia del sensor de eventos ya se ha detenido.");
        if (Interlocked.CompareExchange(ref _started, 1, 0) != 0)
            return;

        _dispatchTask = Task.Run(DispatchAsync, CancellationToken.None);

        try
        {
            foreach (var state in _channels.Values.OrderBy(item => item.Channel, StringComparer.OrdinalIgnoreCase))
            {
                cancellationToken.ThrowIfCancellationRequested();
                StartChannel(state);
            }

            SaveCheckpoints();
            var initialStatuses = _channels.Values.Select(state => state.ToStatus()).ToArray();
            var initialGaps = initialStatuses
                .Where(status => status.State.Equals("Degraded", StringComparison.OrdinalIgnoreCase))
                .Select(status => status.Channel)
                .ToArray();
            EmitBatch([], initialStatuses, initialGaps);
            await Task.CompletedTask.ConfigureAwait(false);
        }
        catch
        {
            await StopAsync().ConfigureAwait(false);
            throw;
        }
    }

    private void StartChannel(ChannelState state)
    {
        try
        {
            _savedCheckpoints.TryGetValue(state.Channel, out var saved);
            if (saved is not null && !string.IsNullOrWhiteSpace(saved.BookmarkXml))
                state.SetCursor(saved.RecordId, saved.BookmarkXml);

            using (var configuration = new EventLogConfiguration(state.Channel))
            {
                if (!configuration.IsEnabled)
                {
                    state.SetStatus("Disabled", "El canal existe, pero está deshabilitado. Monix no modifica su configuración.");
                    return;
                }
            }

            EventBookmark? bookmark = null;

            if (saved is not null && !string.IsNullOrWhiteSpace(saved.BookmarkXml))
            {
                bookmark = new EventBookmark(saved.BookmarkXml);
                state.SetCursor(saved.RecordId, saved.BookmarkXml);
            }
            else
            {
                var baseline = ReadLatestBookmark(state.Channel);
                if (baseline is not null)
                {
                    bookmark = new EventBookmark(baseline.BookmarkXml);
                    state.SetCursor(baseline.RecordId, baseline.BookmarkXml);
                }
                else
                {
                    state.SetCursor(0, string.Empty);
                }
            }

            try
            {
                EnableWatcher(state, bookmark);
                state.SetStatus(
                    state.HasCaptureGap ? "Degraded" : "Enabled",
                    state.HasCaptureGap
                        ? state.Detail
                        : saved is null
                            ? "Suscripción nativa activa; línea base establecida sin importar el histórico anterior."
                            : "Suscripción nativa activa desde el marcador persistido.");
                return;
            }
            catch (Exception ex) when (saved is not null && IsBookmarkFailure(ex))
            {
                // A cleared or recreated log can invalidate the saved bookmark.
                // Re-establish at the newest record, but preserve an explicit gap.
                var baseline = ReadLatestBookmark(state.Channel);
                state.SetCursor(
                    baseline?.RecordId ?? 0,
                    baseline?.BookmarkXml ?? string.Empty);
                state.MarkCaptureGap(
                    $"El marcador anterior ya no era válido; se reestableció la línea base en el registro {state.LastRecordId}. Los eventos entre el último marcador válido y esta línea base pueden haberse perdido.");
                EnableWatcher(state, baseline is null ? null : new EventBookmark(baseline.BookmarkXml));
                return;
            }
        }
        catch (Exception ex)
        {
            state.SetStatus(ClassifyFailure(ex), $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private void EnableWatcher(ChannelState state, EventBookmark? bookmark)
    {
        var query = new EventLogQuery(state.Channel, PathType.LogName)
        {
            TolerateQueryErrors = false
        };

        var watcher = new EventLogWatcher(query, bookmark, readExistingEvents: bookmark is not null);
        EventHandler<EventRecordWrittenEventArgs> handler = (_, args) => HandleRecordWritten(state, args);
        watcher.EventRecordWritten += handler;

        try
        {
            watcher.Enabled = true;
            state.AttachWatcher(watcher, handler);
        }
        catch
        {
            watcher.EventRecordWritten -= handler;
            watcher.Dispose();
            throw;
        }
    }

    private static ChannelCheckpoint? ReadLatestBookmark(string channel)
    {
        var query = new EventLogQuery(channel, PathType.LogName)
        {
            ReverseDirection = true,
            TolerateQueryErrors = false
        };

        using var reader = new EventLogReader(query);
        using var latest = reader.ReadEvent();
        if (latest is null)
            return null;

        var bookmarkXml = latest.Bookmark?.BookmarkXml ?? string.Empty;
        if (string.IsNullOrWhiteSpace(bookmarkXml))
            return null;

        return new ChannelCheckpoint(bookmarkXml, latest.RecordId ?? 0);
    }

    private void HandleRecordWritten(ChannelState state, EventRecordWrittenEventArgs args)
    {
        if (Volatile.Read(ref _stopped) != 0)
        {
            args.EventRecord?.Dispose();
            return;
        }

        if (args.EventException is { } eventException)
        {
            state.SetStatus(
                ClassifyFailure(eventException),
                $"La suscripción nativa notificó un error: {eventException.GetType().Name}: {eventException.Message}");
            EmitBatch([], _channels.Values.Select(item => item.ToStatus()).ToArray(), [state.Channel]);
            return;
        }

        var record = args.EventRecord;
        if (record is null)
            return;

        try
        {
            var recordId = record.RecordId ?? 0;
            var bookmarkXml = record.Bookmark?.BookmarkXml ?? string.Empty;
            if (recordId <= 0 || string.IsNullOrWhiteSpace(bookmarkXml))
            {
                record.Dispose();
                state.MarkEventDropped("Windows devolvió un evento sin RecordId o sin marcador persistible; la continuidad no puede garantizarse.");
                EmitBatch([], _channels.Values.Select(item => item.ToStatus()).ToArray(), [state.Channel]);
                return;
            }

            var envelope = new EventEnvelope(state, record, recordId, bookmarkXml);
            if (!_events.Writer.TryWrite(envelope))
            {
                record.Dispose();
                state.MarkEventDropped($"La cola de ingestión alcanzó su capacidad de {QueueCapacity} eventos y descartó este registro.");
                EmitBatch([], _channels.Values.Select(item => item.ToStatus()).ToArray(), [state.Channel]);
                return;
            }

            // Successful enqueue transfers EventRecord ownership to the dispatch worker.
            record = null;
        }
        catch (Exception ex)
        {
            record?.Dispose();
            state.MarkEventDropped($"No se pudo encolar un evento de Windows: {ex.GetType().Name}: {ex.Message}");
            EmitBatch([], _channels.Values.Select(item => item.ToStatus()).ToArray(), [state.Channel]);
        }
    }

    private static WindowsEventEntry NormalizeRecord(string channel, EventRecord record)
    {
        var message = string.Empty;
        try
        {
            message = record.FormatDescription() ?? string.Empty;
        }
        catch (EventLogException)
        {
        }
        catch (InvalidOperationException)
        {
        }

        if (string.IsNullOrWhiteSpace(message))
            message = "Windows registró el evento, pero no pudo resolver la descripción del proveedor en este equipo.";

        message = string.Join(
            " ",
            message.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries));

        var timestamp = record.TimeCreated.HasValue
            ? new DateTimeOffset(DateTime.SpecifyKind(record.TimeCreated.Value, DateTimeKind.Local))
                .ToString("O", CultureInfo.InvariantCulture)
            : DateTimeOffset.UtcNow.ToString("O", CultureInfo.InvariantCulture);

        var level = record.LevelDisplayName;
        if (string.IsNullOrWhiteSpace(level))
        {
            level = record.Level switch
            {
                1 => "Critical",
                2 => "Error",
                3 => "Warning",
                4 => "Information",
                5 => "Verbose",
                _ => "Information"
            };
        }

        return new WindowsEventEntry(
            string.IsNullOrWhiteSpace(record.LogName) ? channel : record.LogName,
            record.Id.ToString(CultureInfo.InvariantCulture),
            level,
            timestamp,
            record.ProviderName ?? string.Empty,
            message,
            (record.RecordId ?? 0).ToString(CultureInfo.InvariantCulture));
    }

    private async Task DispatchAsync()
    {
        var lastCheckpointWriteUtc = DateTimeOffset.UtcNow;
        try
        {
            await foreach (var envelope in _events.Reader.ReadAllAsync().ConfigureAwait(false))
            {
                using var record = envelope.Record;
                var state = envelope.State;
                var gaps = new List<string>(1);
                WindowsEventEntry entry;

                try
                {
                    // Do not advance the durable bookmark until normalization has
                    // succeeded. Otherwise one malformed EventRecord could be
                    // checkpointed and permanently skipped after a restart.
                    entry = NormalizeRecord(state.Channel, record);
                }
                catch (Exception ex)
                {
                    state.MarkEventDropped(
                        $"No se pudo normalizar el evento {envelope.RecordId}: {ex.GetType().Name}: {ex.Message}. El marcador no avanza más allá del último registro procesado correctamente.");
                    EmitBatch([], _channels.Values.Select(item => item.ToStatus()).ToArray(), [state.Channel]);
                    continue;
                }

                var publish = false;
                lock (state.Sync)
                {
                    if (envelope.RecordId > state.LastRecordId)
                    {
                        if (state.LastRecordId > 0 && envelope.RecordId > state.LastRecordId + 1)
                        {
                            state.MarkCaptureGapUnsafe(
                                $"Posible hueco de registros: el último RecordId confirmado era {state.LastRecordId} y el siguiente disponible es {envelope.RecordId}.");
                            gaps.Add(state.Channel);
                        }

                        state.LastRecordId = envelope.RecordId;
                        state.BookmarkXml = envelope.BookmarkXml;
                        publish = true;
                    }
                    else if (envelope.RecordId < state.LastRecordId)
                    {
                        state.MarkCaptureGapUnsafe(
                            $"El RecordId retrocedió de {state.LastRecordId} a {envelope.RecordId}; el canal pudo haberse limpiado o recreado.");
                        gaps.Add(state.Channel);
                    }
                }

                if (publish)
                {
                    EmitBatch([entry], _channels.Values
                        .Select(item => item.ToStatus())
                        .ToArray(), gaps);
                }
                else if (gaps.Count > 0)
                {
                    EmitBatch([], _channels.Values
                        .Select(item => item.ToStatus())
                        .ToArray(), gaps);
                }

                if (DateTimeOffset.UtcNow - lastCheckpointWriteUtc >= CheckpointInterval)
                {
                    SaveCheckpoints();
                    lastCheckpointWriteUtc = DateTimeOffset.UtcNow;
                }
            }
        }
        catch (Exception ex)
        {
            foreach (var state in _channels.Values)
                state.MarkCaptureGap($"El consumidor de eventos nativos terminó inesperadamente: {ex.GetType().Name}: {ex.Message}");
            EmitBatch([], _channels.Values.Select(item => item.ToStatus()).ToArray(),
                _channels.Keys.ToArray());
        }
        finally
        {
            while (_events.Reader.TryRead(out var pending))
                pending.Record.Dispose();
            SaveCheckpoints();
        }
    }

    private void EmitBatch(
        IReadOnlyList<WindowsEventEntry> entries,
        IReadOnlyList<WindowsEventChannelStatus> statuses,
        IReadOnlyList<string> gaps)
    {
        try
        {
            BatchRead?.Invoke(new WindowsEventChannelBatch(entries, statuses, gaps));
        }
        catch
        {
            // Consumer callbacks cannot terminate the native event ingestion path.
        }
    }

    private void LoadCheckpoints()
    {
        try
        {
            if (!File.Exists(_checkpointPath))
                return;

            var saved = JsonSerializer.Deserialize<Dictionary<string, ChannelCheckpoint>>(
                File.ReadAllText(_checkpointPath));
            if (saved is null)
                return;

            foreach (var item in saved)
            {
                if (_channels.ContainsKey(item.Key) &&
                    !string.IsNullOrWhiteSpace(item.Value.BookmarkXml) &&
                    item.Value.RecordId >= 0)
                {
                    _savedCheckpoints[item.Key] = item.Value;
                }
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
        {
            _savedCheckpoints.Clear();
            foreach (var state in _channels.Values)
            {
                state.MarkCaptureGap(
                    $"No se pudo recuperar el checkpoint persistido ({ex.GetType().Name}: {ex.Message}). Se establecerá una línea base nueva y los eventos anteriores a ella no se pueden reconstruir desde este marcador.");
            }
        }
    }

    private void SaveCheckpoints()
    {
        try
        {
            Dictionary<string, ChannelCheckpoint> snapshot;
            lock (_checkpointSync)
            {
                snapshot = _channels.Values
                    .Select(state =>
                    {
                        lock (state.Sync)
                            return (state.Channel, new ChannelCheckpoint(state.BookmarkXml, state.LastRecordId));
                    })
                    .Where(item => !string.IsNullOrWhiteSpace(item.Item2.BookmarkXml))
                    .ToDictionary(item => item.Channel, item => item.Item2,
                        StringComparer.OrdinalIgnoreCase);
            }

            var directory = Path.GetDirectoryName(_checkpointPath);
            if (!string.IsNullOrWhiteSpace(directory))
                Directory.CreateDirectory(directory);

            var temporary = _checkpointPath + ".tmp";
            File.WriteAllText(temporary, JsonSerializer.Serialize(snapshot));
            File.Move(temporary, _checkpointPath, overwrite: true);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException or
                                   System.Security.SecurityException)
        {
            // Live capture continues, but restart continuity is no longer guaranteed.
            // Keep the affected channels visibly degraded instead of silently claiming
            // that a durable bookmark was saved.
            foreach (var state in _channels.Values.Where(item => item.IsWatching))
            {
                state.MarkCaptureGap(
                    $"La captura en vivo continúa, pero no se pudo guardar el checkpoint de eventos ({ex.GetType().Name}: {ex.Message}). Tras reiniciar Monix podría existir un hueco de continuidad.");
            }

            EmitBatch([], _channels.Values.Select(item => item.ToStatus()).ToArray(),
                _channels.Keys.ToArray());
        }
    }

    private static bool IsBookmarkFailure(Exception exception)
    {
        var message = exception.Message;
        return message.Contains("bookmark", StringComparison.OrdinalIgnoreCase) ||
               message.Contains("marcador", StringComparison.OrdinalIgnoreCase) ||
               message.Contains("record identifier", StringComparison.OrdinalIgnoreCase);
    }

    private static string ClassifyFailure(Exception exception)
    {
        if (exception is UnauthorizedAccessException ||
            exception.Message.Contains("access is denied", StringComparison.OrdinalIgnoreCase) ||
            exception.Message.Contains("access denied", StringComparison.OrdinalIgnoreCase) ||
            exception.Message.Contains("acceso denegado", StringComparison.OrdinalIgnoreCase))
            return "Denied";

        if (exception.Message.Contains("not found", StringComparison.OrdinalIgnoreCase) ||
            exception.Message.Contains("could not be found", StringComparison.OrdinalIgnoreCase) ||
            exception.Message.Contains("no se encuentra", StringComparison.OrdinalIgnoreCase))
            return "Missing";

        return "Error";
    }

    public async Task StopAsync(CancellationToken cancellationToken = default)
    {
        _ = cancellationToken;
        if (Interlocked.Exchange(ref _stopped, 1) != 0)
            return;

        foreach (var state in _channels.Values)
            state.DisposeWatcher();

        _events.Writer.TryComplete();

        if (_dispatchTask is not null)
        {
            try
            {
                await _dispatchTask.WaitAsync(TimeSpan.FromSeconds(8)).ConfigureAwait(false);
            }
            catch (TimeoutException)
            {
                // The queue is bounded and all watchers have been disposed.
            }
            catch (Exception)
            {
            }
        }

        SaveCheckpoints();
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0)
            return;

        await StopAsync().ConfigureAwait(false);
        BatchRead = null;
        GC.SuppressFinalize(this);
    }

    public sealed record ChannelCheckpoint(string BookmarkXml, long RecordId);

    private sealed record EventEnvelope(
        ChannelState State,
        EventRecord Record,
        long RecordId,
        string BookmarkXml);

    private sealed class ChannelState(string channel)
    {
        public readonly object Sync = new();
        public string Channel { get; } = channel;
        public EventLogWatcher? Watcher { get; private set; }
        private EventHandler<EventRecordWrittenEventArgs>? _handler;
        public long LastRecordId { get; set; }
        public string BookmarkXml { get; set; } = string.Empty;
        public string State { get; private set; } = "Starting";
        public string Detail { get; private set; } = string.Empty;
        public long DroppedEvents { get; private set; }
        public long CaptureGapCount { get; private set; }
        public bool HasCaptureGap { get; private set; }
        public bool IsWatching
        {
            get
            {
                lock (Sync)
                    return Watcher is not null && State is "Enabled" or "Degraded";
            }
        }

        public void SetCursor(long recordId, string bookmarkXml)
        {
            lock (Sync)
            {
                LastRecordId = Math.Max(0, recordId);
                BookmarkXml = bookmarkXml ?? string.Empty;
            }
        }

        public void AttachWatcher(EventLogWatcher watcher, EventHandler<EventRecordWrittenEventArgs> handler)
        {
            lock (Sync)
            {
                Watcher = watcher;
                _handler = handler;
            }
        }

        public void SetStatus(string state, string detail)
        {
            lock (Sync)
            {
                State = state;
                Detail = detail;
            }
        }

        public void MarkCaptureGap(string detail)
        {
            lock (Sync)
                MarkCaptureGapUnsafe(detail);
        }

        public void MarkEventDropped(string detail)
        {
            lock (Sync)
            {
                DroppedEvents = checked(DroppedEvents + 1);
                MarkCaptureGapUnsafe(detail);
            }
        }

        public void MarkCaptureGapUnsafe(string detail)
        {
            CaptureGapCount = checked(CaptureGapCount + 1);
            HasCaptureGap = true;
            State = "Degraded";
            Detail = detail;
        }

        public WindowsEventChannelStatus ToStatus()
        {
            lock (Sync)
                return new WindowsEventChannelStatus(Channel, State, LastRecordId, Detail)
                {
                    DroppedEvents = DroppedEvents,
                    CaptureGapCount = CaptureGapCount
                };
        }

        public void DisposeWatcher()
        {
            EventLogWatcher? watcher;
            EventHandler<EventRecordWrittenEventArgs>? handler;
            lock (Sync)
            {
                watcher = Watcher;
                handler = _handler;
                Watcher = null;
                _handler = null;
            }

            if (watcher is null)
                return;

            try
            {
                watcher.Enabled = false;
                if (handler is not null)
                    watcher.EventRecordWritten -= handler;
                watcher.Dispose();
            }
            catch (EventLogException)
            {
                watcher.Dispose();
            }
        }
    }
}
