using System.ComponentModel;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;
using System.Runtime.InteropServices;

namespace Monix.Desktop.Services.Detection;

/// <summary>
/// One-shot asynchronous notification for registry name/value changes.
/// The supplied RegistryKey is owned by this watcher and remains open while
/// RegNotifyChangeKeyValue has an outstanding subscription.
/// </summary>
public sealed class RegistryKeyChangeWatcher : IDisposable
{
    private const uint NotifyName = 0x00000001;
    private const uint NotifyLastSet = 0x00000004;
    private const uint NotifyFilter = NotifyName | NotifyLastSet;

    private readonly RegistryKey _key;
    private readonly EventWaitHandle _signal;
    private int _armed;
    private int _disposed;

    public RegistryKeyChangeWatcher(RegistryKey key, bool watchSubtree = true)
    {
        _key = key ?? throw new ArgumentNullException(nameof(key));
        WatchSubtree = watchSubtree;
        _signal = new EventWaitHandle(false, EventResetMode.ManualReset);
        try
        {
            Arm();
        }
        catch
        {
            _signal.Dispose();
            _key.Dispose();
            throw;
        }
    }

    public bool WatchSubtree { get; }

    public WaitHandle Signal => _signal;

    public string KeyName => _key.Name;

    public bool IsArmed => Volatile.Read(ref _armed) != 0;

    public void Arm()
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        if (Interlocked.CompareExchange(ref _armed, 1, 0) != 0)
            return;

        _signal.Reset();
        var error = RegNotifyChangeKeyValue(
            _key.Handle,
            WatchSubtree,
            NotifyFilter,
            _signal.SafeWaitHandle,
            asynchronous: true);

        if (error == 0)
            return;

        Interlocked.Exchange(ref _armed, 0);
        throw new Win32Exception(error, $"RegNotifyChangeKeyValue failed for '{_key.Name}'.");
    }

    /// <summary>
    /// Rearms after Signal was observed. Call before reading the registry snapshot
    /// so writes that happen during reconciliation are queued for the next wake-up.
    /// </summary>
    public void Rearm()
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        Interlocked.Exchange(ref _armed, 0);
        Arm();
    }

    public void Dispose()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0)
            return;

        Interlocked.Exchange(ref _armed, 0);
        _signal.Dispose();
        _key.Dispose();
        GC.KeepAlive(_key);
        GC.SuppressFinalize(this);
    }

    [DllImport("advapi32.dll", EntryPoint = "RegNotifyChangeKeyValue", ExactSpelling = true)]
    private static extern int RegNotifyChangeKeyValue(
        SafeRegistryHandle hKey,
        [MarshalAs(UnmanagedType.Bool)] bool watchSubtree,
        uint notifyFilter,
        SafeWaitHandle eventHandle,
        [MarshalAs(UnmanagedType.Bool)] bool asynchronous);
}
