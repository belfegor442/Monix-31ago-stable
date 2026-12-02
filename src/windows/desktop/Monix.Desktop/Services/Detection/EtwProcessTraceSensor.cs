using System.IO;
using System.Threading.Channels;
using Microsoft.Diagnostics.Tracing;
using Microsoft.Diagnostics.Tracing.Parsers;
using Microsoft.Diagnostics.Tracing.Parsers.Kernel;
using Microsoft.Diagnostics.Tracing.Session;

namespace Monix.Desktop.Services.Detection;

public readonly record struct ProcessInstanceIdentity(int ProcessId, ulong UniqueProcessKey)
{
    public bool HasKernelIdentity => ProcessId > 0 && UniqueProcessKey != 0;

    public string StableKey => HasKernelIdentity
        ? $"PID:{ProcessId}|KEY:{UniqueProcessKey:X16}"
        : $"PID:{ProcessId}|KEY:UNAVAILABLE";
}

public sealed record EtwProcessTraceEvent(
    bool IsStart,
    int ProcessId,
    int ParentProcessId,
    string ProcessName,
    string ImagePath,
    int SessionId,
    ulong UniqueProcessKey,
    DateTimeOffset TimestampUtc)
{
    public ProcessInstanceIdentity Identity => new(ProcessId, UniqueProcessKey);
}

public sealed record EtwProcessTraceHealth(
    int EventsLost,
    long KernelLostNotifications,
    long QueueDrops);

public sealed record EtwProcessTraceStartResult(bool Started, string Detail);

/// <summary>
/// Captures kernel process start/stop events through a private, real-time ETW session.
/// ETW callbacks only normalize and enqueue records; module consumers run outside the
/// ETW callback thread. No process command lines or payload data are persisted.
/// </summary>
public sealed class EtwProcessTraceSensor : IAsyncDisposable
{
    private const int QueueCapacity = 4096;
    private readonly Channel<EtwProcessTraceEvent> _queue =
        Channel.CreateBounded<EtwProcessTraceEvent>(new BoundedChannelOptions(QueueCapacity)
        {
            FullMode = BoundedChannelFullMode.Wait,
            SingleReader = true,
            SingleWriter = false,
            AllowSynchronousContinuations = false
        });

    private TraceEventSession? _session;
    private ETWTraceEventSource? _source;
    private Task? _pumpTask;
    private Task? _consumerTask;
    private Task? _healthTask;
    private CancellationTokenSource? _healthShutdown;
    private long _kernelLostNotifications;
    private long _queueDrops;
    private long _normalizationErrors;
    private int _started;
    private int _stopping;
    private int _disposed;

    public event Action<EtwProcessTraceEvent>? ProcessObserved;
    public event Action<EtwProcessTraceHealth>? HealthChanged;
    public event Action<string>? CaptureFaulted;

    public bool IsRunning =>
        Volatile.Read(ref _started) != 0 &&
        Volatile.Read(ref _stopping) == 0 &&
        _pumpTask is { IsCompleted: false };

    public async Task<EtwProcessTraceStartResult> StartAsync(CancellationToken cancellationToken = default)
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        cancellationToken.ThrowIfCancellationRequested();

        if (Volatile.Read(ref _started) != 0)
            return new EtwProcessTraceStartResult(IsRunning, IsRunning
                ? "La sesión ETW ya está activa."
                : "La sesión ETW ya no está ejecutándose.");

        if (Volatile.Read(ref _stopping) != 0)
            return new EtwProcessTraceStartResult(false, "La instancia de captura ETW ya se ha cerrado y no se puede reiniciar.");

        try
        {
            var sessionName = $"Monix-Process-{Environment.ProcessId}";
            _session = new TraceEventSession(sessionName, TraceEventSessionOptions.Create)
            {
                StopOnDispose = true,
                BufferSizeMB = 32
            };

            // Only process lifecycle events are enabled. CPU sampling, disk I/O,
            // registry, network and stack-walk keywords are intentionally excluded.
            _session.EnableKernelProvider(KernelTraceEventParser.Keywords.Process);

            _source = _session.Source;
            _source.Kernel.ProcessStart += HandleProcessStart;
            _source.Kernel.ProcessStop += HandleProcessStop;
            _source.Kernel.LostEvent += HandleKernelLostEvent;

            _healthShutdown = new CancellationTokenSource();
            _consumerTask = Task.Run(DispatchEventsAsync, CancellationToken.None);
            _healthTask = Task.Run(() => MonitorHealthAsync(_healthShutdown.Token), CancellationToken.None);
            _pumpTask = Task.Factory.StartNew(
                () => _source.Process(),
                CancellationToken.None,
                TaskCreationOptions.LongRunning,
                TaskScheduler.Default);

            if (_pumpTask.Wait(TimeSpan.FromMilliseconds(100)))
            {
                _pumpTask.GetAwaiter().GetResult();
                throw new InvalidOperationException("El consumidor ETW terminó inmediatamente después de iniciar.");
            }

            Interlocked.Exchange(ref _started, 1);
            return new EtwProcessTraceStartResult(
                true,
                $"Sesión ETW '{sessionName}' activa; proveedor de procesos del kernel habilitado.");
        }
        catch (Exception ex) when (ex is not OperationCanceledException and not OutOfMemoryException)
        {
            await CleanupAfterFailedStartAsync().ConfigureAwait(false);
            return new EtwProcessTraceStartResult(
                false,
                $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private void HandleProcessStart(ProcessTraceData data) => Enqueue(data, isStart: true);

    private void HandleProcessStop(ProcessTraceData data) => Enqueue(data, isStart: false);

    private void Enqueue(ProcessTraceData data, bool isStart)
    {
        try
        {
            var imagePath = data.ImageFileName;
            if (string.IsNullOrWhiteSpace(imagePath))
                imagePath = data.KernelImageFileName ?? string.Empty;

            var processName = Path.GetFileName(imagePath);
            if (string.IsNullOrWhiteSpace(processName))
                processName = data.ProcessName ?? string.Empty;

            var timestamp = data.TimeStamp;
            var timestampUtc = timestamp == DateTime.MinValue
                ? DateTimeOffset.UtcNow
                : new DateTimeOffset(timestamp).ToUniversalTime();

            var item = new EtwProcessTraceEvent(
                isStart,
                data.ProcessID,
                data.ParentID,
                processName,
                imagePath,
                data.SessionID,
                data.UniqueProcessKey,
                timestampUtc);

            if (!_queue.Writer.TryWrite(item))
                Interlocked.Increment(ref _queueDrops);
        }
        catch
        {
            Interlocked.Increment(ref _normalizationErrors);
        }
    }

    private void HandleKernelLostEvent(EmptyTraceData data)
    {
        _ = data;
        Interlocked.Increment(ref _kernelLostNotifications);
    }

    private async Task DispatchEventsAsync()
    {
        await foreach (var item in _queue.Reader.ReadAllAsync().ConfigureAwait(false))
        {
            try
            {
                ProcessObserved?.Invoke(item);
            }
            catch
            {
                Interlocked.Increment(ref _normalizationErrors);
            }
        }
    }

    private async Task MonitorHealthAsync(CancellationToken cancellationToken)
    {
        using var timer = new PeriodicTimer(TimeSpan.FromSeconds(2));
        var lastLost = 0;
        var lastKernelNotifications = 0L;
        var lastQueueDrops = 0L;
        var lastNormalizationErrors = 0L;

        try
        {
            while (await timer.WaitForNextTickAsync(cancellationToken).ConfigureAwait(false))
            {
                var session = _session;
                var lost = session?.EventsLost ?? 0;
                var kernelNotifications = Interlocked.Read(ref _kernelLostNotifications);
                var queueDrops = Interlocked.Read(ref _queueDrops);
                var normalizationErrors = Interlocked.Read(ref _normalizationErrors);

                if (lost != lastLost ||
                    kernelNotifications != lastKernelNotifications ||
                    queueDrops != lastQueueDrops ||
                    normalizationErrors != lastNormalizationErrors)
                {
                    lastLost = lost;
                    lastKernelNotifications = kernelNotifications;
                    lastQueueDrops = queueDrops;
                    lastNormalizationErrors = normalizationErrors;

                    try
                    {
                        HealthChanged?.Invoke(new EtwProcessTraceHealth(
                            lost,
                            kernelNotifications,
                            queueDrops + normalizationErrors));
                    }
                    catch
                    {
                        // Health reporting must not terminate ETW consumption.
                    }
                }

                if (Volatile.Read(ref _stopping) == 0 && _pumpTask is { IsCompleted: true })
                {
                    var detail = _pumpTask.IsFaulted
                        ? _pumpTask.Exception?.GetBaseException().Message ?? "Error ETW sin detalle."
                        : "El consumidor ETW terminó sin que Monix solicitara su cierre.";
                    NotifyCaptureFault(detail);
                    return;
                }
            }
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
        }
        catch (ObjectDisposedException)
        {
            // Expected during orderly shutdown.
        }
        catch (Exception ex)
        {
            if (Volatile.Read(ref _stopping) == 0)
                NotifyCaptureFault($"No se pudo consultar la salud de la sesión ETW: {ex.GetType().Name}: {ex.Message}");
        }
    }

    private async Task CleanupAfterFailedStartAsync()
    {
        _healthShutdown?.Cancel();

        try
        {
            _session?.Stop();
        }
        catch
        {
            // Startup is already failing; cleanup continues through Dispose.
        }

        if (_pumpTask is not null)
        {
            try
            {
                await _pumpTask.WaitAsync(TimeSpan.FromSeconds(5)).ConfigureAwait(false);
            }
            catch (Exception)
            {
                // A failed or stopped ETW source is expected on this path.
            }
        }

        _queue.Writer.TryComplete();
        if (_consumerTask is not null)
        {
            try
            {
                await _consumerTask.WaitAsync(TimeSpan.FromSeconds(3)).ConfigureAwait(false);
            }
            catch (Exception)
            {
            }
        }

        if (_healthTask is not null)
        {
            try
            {
                await _healthTask.WaitAsync(TimeSpan.FromSeconds(3)).ConfigureAwait(false);
            }
            catch (Exception)
            {
            }
        }

        try
        {
            _session?.Dispose();
        }
        catch
        {
        }

        _session = null;
        _source = null;
        _healthShutdown?.Dispose();
        _healthShutdown = null;
        Interlocked.Exchange(ref _started, 0);
        Interlocked.Exchange(ref _stopping, 1);
    }

    public async Task StopAsync(CancellationToken cancellationToken = default)
    {
        _ = cancellationToken;
        if (Interlocked.Exchange(ref _stopping, 1) != 0)
            return;

        _healthShutdown?.Cancel();

        try
        {
            _session?.Stop();
        }
        catch (Exception ex)
        {
            NotifyCaptureFault($"Error al detener la sesión ETW: {ex.GetType().Name}: {ex.Message}");
        }

        if (_pumpTask is not null)
        {
            try
            {
                await _pumpTask.WaitAsync(TimeSpan.FromSeconds(5)).ConfigureAwait(false);
            }
            catch (TimeoutException)
            {
                NotifyCaptureFault("El consumidor ETW no terminó dentro de 5 segundos.");
            }
            catch (Exception)
            {
                // Capture faults are reported by the health monitor.
            }
        }

        _queue.Writer.TryComplete();
        if (_consumerTask is not null)
        {
            try
            {
                await _consumerTask.WaitAsync(TimeSpan.FromSeconds(5)).ConfigureAwait(false);
            }
            catch (TimeoutException)
            {
                NotifyCaptureFault("La cola de eventos ETW no se vació dentro de 5 segundos.");
            }
            catch (Exception)
            {
                NotifyCaptureFault("El consumidor de la cola ETW finalizó con un error.");
            }
        }

        if (_healthTask is not null)
        {
            try
            {
                await _healthTask.WaitAsync(TimeSpan.FromSeconds(2)).ConfigureAwait(false);
            }
            catch (TimeoutException)
            {
                NotifyCaptureFault("El monitor de salud ETW no terminó dentro de 2 segundos.");
            }
            catch (Exception)
            {
                // Shutdown continues even when the health task has already faulted.
            }
        }

        try
        {
            _session?.Dispose();
        }
        catch (Exception ex)
        {
            NotifyCaptureFault($"Error al liberar la sesión ETW: {ex.GetType().Name}: {ex.Message}");
        }

        _session = null;
        _source = null;
        _healthShutdown?.Dispose();
        _healthShutdown = null;
        Interlocked.Exchange(ref _started, 0);
    }

    private void NotifyCaptureFault(string detail)
    {
        try
        {
            CaptureFaulted?.Invoke(detail);
        }
        catch
        {
            // Observers cannot interrupt sensor cleanup.
        }
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0)
            return;

        await StopAsync().ConfigureAwait(false);
        ProcessObserved = null;
        HealthChanged = null;
        CaptureFaulted = null;
        GC.SuppressFinalize(this);
    }
}
