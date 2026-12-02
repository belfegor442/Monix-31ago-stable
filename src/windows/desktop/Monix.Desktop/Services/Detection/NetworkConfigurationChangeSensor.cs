using System.Net.NetworkInformation;
using System.Runtime.InteropServices;
using System.Threading.Channels;

namespace Monix.Desktop.Services.Detection;

public sealed record NetworkConfigurationNotification(
    string Source,
    uint NotificationType,
    DateTimeOffset ReceivedAtUtc);

public sealed record NetworkConfigurationWatchStatus(
    int ActiveNativeSubscriptions,
    int FailedNativeSubscriptions,
    bool ManagedFallbackActive,
    string Detail)
{
    public bool HasFullNativeCoverage => ActiveNativeSubscriptions == 2;
}

/// <summary>
/// Low-latency, read-only network configuration notifications from IP Helper.
/// Notifications are hints only: consumers reconcile against a fresh interface
/// snapshot and never treat callback memory as persistent evidence.
/// </summary>
public sealed class NetworkConfigurationChangeSensor : IAsyncDisposable
{
    private const ushort AfUnspec = 0;
    private const int NativeSubscriptionCount = 2;
    private const int QueueCapacity = 128;

    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    private delegate void IpHelperChangeCallback(
        IntPtr callerContext,
        IntPtr row,
        uint notificationType);

    private delegate uint NativeSubscribe(
        IpHelperChangeCallback callback,
        out IntPtr notificationHandle);

    private readonly Channel<NetworkConfigurationNotification> _notifications =
        Channel.CreateBounded<NetworkConfigurationNotification>(new BoundedChannelOptions(QueueCapacity)
        {
            FullMode = BoundedChannelFullMode.Wait,
            SingleReader = true,
            SingleWriter = false,
            AllowSynchronousContinuations = false
        });

    // Delegates must remain rooted for the entire lifetime of each native subscription.
    private readonly IpHelperChangeCallback _interfaceCallback;
    private readonly IpHelperChangeCallback _addressCallback;
    private readonly List<IntPtr> _handles = new(3);
    private readonly List<string> _registrationErrors = new(3);
    private int _activeNativeSubscriptions;
    private long _droppedNotifications;
    private int _started;
    private int _stopped;
    private int _disposed;
    private bool _managedFallbackActive;

    public NetworkConfigurationChangeSensor()
    {
        _interfaceCallback = OnInterfaceChanged;
        _addressCallback = OnAddressChanged;
    }

    public bool IsRunning =>
        Volatile.Read(ref _started) != 0 &&
        Volatile.Read(ref _stopped) == 0;

    public int ActiveNativeSubscriptions =>
        Volatile.Read(ref _activeNativeSubscriptions);

    public long DroppedNotifications =>
        Interlocked.Read(ref _droppedNotifications);

    public NetworkConfigurationWatchStatus Start()
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        if (Volatile.Read(ref _stopped) != 0)
            throw new InvalidOperationException("La instancia del sensor de configuración de red ya se ha detenido.");
        if (Interlocked.CompareExchange(ref _started, 1, 0) != 0)
            return GetStatus();

        Register(
            "NotifyIpInterfaceChange",
            (IpHelperChangeCallback callback, out IntPtr handle) =>
                NotifyIpInterfaceChange(AfUnspec, callback, IntPtr.Zero, false, out handle),
            _interfaceCallback);
        Register(
            "NotifyUnicastIpAddressChange",
            (IpHelperChangeCallback callback, out IntPtr handle) =>
                NotifyUnicastIpAddressChange(AfUnspec, callback, IntPtr.Zero, false, out handle),
            _addressCallback);
        try
        {
            NetworkChange.NetworkAddressChanged += OnManagedAddressChanged;
            NetworkChange.NetworkAvailabilityChanged += OnManagedAvailabilityChanged;
            _managedFallbackActive = true;
        }
        catch (Exception ex) when (ex is PlatformNotSupportedException or InvalidOperationException or
                                   System.Security.SecurityException)
        {
            _registrationErrors.Add($"NetworkChange: {ex.GetType().Name}: {ex.Message}");
            _managedFallbackActive = false;
        }

        return GetStatus();
    }

    private void Register(
        string name,
        NativeSubscribe subscribe,
        IpHelperChangeCallback callback)
    {
        try
        {
            var result = subscribe(callback, out var handle);
            if (result != 0 || handle == IntPtr.Zero)
            {
                if (handle != IntPtr.Zero)
                    _ = CancelMibChangeNotify2(handle);
                _registrationErrors.Add($"{name}: Win32={result}, handle={handle}");
                return;
            }

            _handles.Add(handle);
            Interlocked.Increment(ref _activeNativeSubscriptions);
        }
        catch (Exception ex) when (ex is DllNotFoundException or EntryPointNotFoundException or
                                   BadImageFormatException or MarshalDirectiveException or
                                   System.ComponentModel.Win32Exception)
        {
            _registrationErrors.Add($"{name}: {ex.GetType().Name}: {ex.Message}");
        }
    }

    private NetworkConfigurationWatchStatus GetStatus()
    {
        var active = ActiveNativeSubscriptions;
        var failed = Math.Max(0, NativeSubscriptionCount - active);
        var details = new List<string>
        {
            $"IP Helper notifications={active}/{NativeSubscriptionCount}",
            $"NetworkChange fallback={(_managedFallbackActive ? "active" : "unavailable")}"
        };
        details.AddRange(_registrationErrors);
        return new NetworkConfigurationWatchStatus(active, failed, _managedFallbackActive,
            string.Join("; ", details));
    }

    private void OnInterfaceChanged(IntPtr context, IntPtr row, uint notificationType) =>
        Queue("IP_INTERFACE", notificationType);

    private void OnAddressChanged(IntPtr context, IntPtr row, uint notificationType) =>
        Queue("UNICAST_ADDRESS", notificationType);

    private void OnManagedAddressChanged(object? sender, EventArgs args) =>
        Queue("NETWORK_CHANGE_ADDRESS", 0);

    private void OnManagedAvailabilityChanged(object? sender, NetworkAvailabilityEventArgs args) =>
        Queue(args.IsAvailable ? "NETWORK_AVAILABLE" : "NETWORK_UNAVAILABLE", 0);

    private void Queue(string source, uint notificationType)
    {
        if (Volatile.Read(ref _stopped) != 0 || Volatile.Read(ref _disposed) != 0)
            return;

        var notification = new NetworkConfigurationNotification(
            source,
            notificationType,
            DateTimeOffset.UtcNow);

        if (!_notifications.Writer.TryWrite(notification))
            Interlocked.Increment(ref _droppedNotifications);
    }

    public async Task<IReadOnlyList<NetworkConfigurationNotification>> ReadBatchAsync(
        TimeSpan timeout,
        CancellationToken cancellationToken = default)
    {
        if (!IsRunning)
            return [];

        if (timeout < TimeSpan.Zero && timeout != Timeout.InfiniteTimeSpan)
            throw new ArgumentOutOfRangeException(nameof(timeout));

        using var waitCancellation = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        if (timeout != Timeout.InfiniteTimeSpan)
            waitCancellation.CancelAfter(timeout);

        var result = new List<NetworkConfigurationNotification>();
        try
        {
            // A linked cancellation timer avoids the Task.WhenAny race where a
            // notification could be consumed by ReadAsync just as the timeout wins,
            // silently dropping that notification from the returned batch.
            result.Add(await _notifications.Reader.ReadAsync(waitCancellation.Token)
                .ConfigureAwait(false));
        }
        catch (OperationCanceledException) when (!cancellationToken.IsCancellationRequested)
        {
            return result;
        }
        catch (ChannelClosedException)
        {
            return result;
        }

        while (_notifications.Reader.TryRead(out var notification))
            result.Add(notification);

        return result;
    }

    public IReadOnlyList<NetworkConfigurationNotification> DrainAvailable()
    {
        var result = new List<NetworkConfigurationNotification>();
        while (_notifications.Reader.TryRead(out var notification))
            result.Add(notification);
        return result;
    }

    public void Stop()
    {
        if (Interlocked.Exchange(ref _stopped, 1) != 0)
            return;

        if (_managedFallbackActive)
        {
            NetworkChange.NetworkAddressChanged -= OnManagedAddressChanged;
            NetworkChange.NetworkAvailabilityChanged -= OnManagedAvailabilityChanged;
            _managedFallbackActive = false;
        }

        foreach (var handle in _handles)
        {
            if (handle == IntPtr.Zero)
                continue;

            try
            {
                _ = CancelMibChangeNotify2(handle);
            }
            catch (Exception ex) when (ex is DllNotFoundException or EntryPointNotFoundException or
                                       BadImageFormatException)
            {
            }
        }

        _handles.Clear();
        Interlocked.Exchange(ref _activeNativeSubscriptions, 0);
        _notifications.Writer.TryComplete();
    }

    public ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0)
            return ValueTask.CompletedTask;

        Stop();
        GC.SuppressFinalize(this);
        return ValueTask.CompletedTask;
    }

    [DllImport("iphlpapi.dll", SetLastError = true)]
    private static extern uint NotifyIpInterfaceChange(
        ushort family,
        IpHelperChangeCallback callback,
        IntPtr callerContext,
        [MarshalAs(UnmanagedType.Bool)] bool initialNotification,
        out IntPtr notificationHandle);

    [DllImport("iphlpapi.dll", SetLastError = true)]
    private static extern uint NotifyUnicastIpAddressChange(
        ushort family,
        IpHelperChangeCallback callback,
        IntPtr callerContext,
        [MarshalAs(UnmanagedType.Bool)] bool initialNotification,
        out IntPtr notificationHandle);

    [DllImport("iphlpapi.dll", SetLastError = true)]
    private static extern uint CancelMibChangeNotify2(IntPtr notificationHandle);
}
