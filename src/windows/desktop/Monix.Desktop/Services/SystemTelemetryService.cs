using System.Collections.Generic;
using System.IO;
using Microsoft.Win32;
using System.Diagnostics;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Monix.Desktop.Services;

public sealed class SystemTelemetryService : IDisposable
{
    private static readonly TimeSpan ProcessRefreshInterval = TimeSpan.FromSeconds(2);
    private readonly object _captureSync = new();
    private readonly Dictionary<int, ProcessCpuSample> _processSamples = new();
    private IReadOnlyList<ProcessMetric> _processMetricsCache = Array.Empty<ProcessMetric>();
    private long _lastProcessRefreshTimestamp;
    private readonly PdhCounterSet _diskCounters = new();
    private readonly GpuPerformanceCounterReader _gpuPerformanceCounters = new();
    private readonly CancellationTokenSource _shutdown = new();
    private Process? _hardwareProcess;
    private bool _started;
    private bool _disposed;
    private string _processorNameCache = "Procesador no identificado";
    private string _graphicsAdapterNameCache = "Adaptador gráfico no identificado";
    private DateTime _staticHardwareInfoUpdatedUtc = DateTime.MinValue;
    private double? _cpuClockMHzCache;
    private DateTime _cpuClockUpdatedUtc = DateTime.MinValue;
    private string? _defaultGatewayAddress;
    private HardwareReading? _hardware;
    private long _hardwareLastReadingTimestamp;
    private ulong _previousIdle;
    private ulong _previousKernel;
    private ulong _previousUser;
    private bool _hasCpuBaseline;
    private long _previousRx;
    private long _previousTx;
    private long _previousNetworkTimestamp;
    private bool _hasNetworkBaseline;
    private bool _previousNetworkHasGateway;
    private string? _previousNetworkInterfaceId;
    private double _networkLatencyMilliseconds = -1;
    private long _lastSnapshotTimestamp;

    public bool HardwareProviderStarted
    {
        get
        {
            lock (_captureSync)
                return IsHardwareProviderRunning();
        }
    }

    public void Start()
    {
        lock (_captureSync)
        {
            ObjectDisposedException.ThrowIf(_disposed, this);
            if (_started)
                return;

            _started = true;
            StartHardwareProvider();
            _diskCounters.Start();
            _lastSnapshotTimestamp = Stopwatch.GetTimestamp();
            _ = MonitorNetworkLatencyAsync(_shutdown.Token);
        }
    }

    public SystemTelemetrySnapshot Capture()
    {
        lock (_captureSync)
        {
            ObjectDisposedException.ThrowIf(_disposed, this);
            return CaptureCore();
        }
    }

    private SystemTelemetrySnapshot CaptureCore()
    {
        var now = DateTime.UtcNow;
        var timestamp = Stopwatch.GetTimestamp();
        if (now - _staticHardwareInfoUpdatedUtc >= TimeSpan.FromMinutes(1))
        {
            _processorNameCache = ReadProcessorName();
            _graphicsAdapterNameCache = ReadGraphicsAdapterName();
            _staticHardwareInfoUpdatedUtc = now;
        }

        if (now - _cpuClockUpdatedUtc >= TimeSpan.FromSeconds(2))
        {
            _cpuClockMHzCache = ReadWindowsCpuClockMHz();
            _cpuClockUpdatedUtc = now;
        }
        var elapsed = _lastSnapshotTimestamp == 0
            ? TimeSpan.FromSeconds(1)
            : Stopwatch.GetElapsedTime(_lastSnapshotTimestamp, timestamp);
        _lastSnapshotTimestamp = timestamp;

        var hardwareProcessRunning = IsHardwareProviderRunning();
        var lastHardwareUpdate = Volatile.Read(ref _hardwareLastReadingTimestamp);
        var hardwareProviderAvailable = hardwareProcessRunning &&
                                        lastHardwareUpdate > 0 &&
                                        Stopwatch.GetElapsedTime(lastHardwareUpdate, timestamp) <= TimeSpan.FromSeconds(5);
        var hardware = hardwareProviderAvailable ? Volatile.Read(ref _hardware) : null;
        var memory = ReadMemory();
        var disk = ReadSystemDrive();
        var network = ReadNetwork();
        var diskIo = _diskCounters.Read();

        // Process enumeration queries every process for CPU time, memory, start time,
        // threads and handles. Keep the main telemetry cadence at 1 Hz while sampling
        // the heavier process inventory at 0.5 Hz.
        if (_lastProcessRefreshTimestamp == 0 ||
            Stopwatch.GetElapsedTime(_lastProcessRefreshTimestamp, timestamp) >= ProcessRefreshInterval)
        {
            var processElapsed = _lastProcessRefreshTimestamp == 0
                ? elapsed
                : Stopwatch.GetElapsedTime(_lastProcessRefreshTimestamp, timestamp);
            _processMetricsCache = ReadProcesses(processElapsed);
            _lastProcessRefreshTimestamp = timestamp;
        }

        var processes = _processMetricsCache;
                var systemCpuLoad = ReadCpuLoad();
        double? hardwareCpuLoad = hardware is { CpuLoad: >= 0 } && double.IsFinite(hardware.CpuLoad)
            ? hardware.CpuLoad
            : null;
        double? cpu = systemCpuLoad ?? hardwareCpuLoad;
        var cpuLoadAvailable = cpu.HasValue && double.IsFinite(cpu.Value);
        var cpuLoadSource = systemCpuLoad.HasValue
            ? "SYSTEM"
            : hardwareCpuLoad.HasValue ? "LHM" : "N/D";
        var hardwareCpuClockAvailable = hardware is { CpuClockMHz: > 0 } &&
                                        double.IsFinite(hardware.CpuClockMHz);
        var cpuClockMHz = hardwareCpuClockAvailable
            ? hardware!.CpuClockMHz
            : _cpuClockMHzCache;
        var cpuClockSource = hardwareCpuClockAvailable
            ? "LHM"
            : _cpuClockMHzCache is > 0 ? "WINDOWS" : "N/D";
        // Prefer the vendor GPU Core sensor when available. On this host it is
        // backed by NVIDIA's driver telemetry and matches nvidia-smi; the Windows
        // per-process GPU Engine counters are retained as a fallback because they
        // can under-report adapter-wide load when process instances are incomplete.
        double? gpu = GpuPerformanceCounterReader.SelectPreferredUtilization(
            hardware is { GpuLoad: >= 0 } ? hardware.GpuLoad : null,
            _gpuPerformanceCounters.ReadPercent());

        return new SystemTelemetrySnapshot(
            CpuPercent: ClampPercent(cpu.GetValueOrDefault()),
            RamPercent: memory.Percent,
            GpuPercent: gpu is null ? null : ClampPercent(gpu.Value),
            DiskPercent: disk.Percent,
            Uptime: FormatUptime(GetTickCount64()),
            ProcessorName: _processorNameCache,
            ProcessorThreads: Environment.ProcessorCount,
            GraphicsAdapterName: _graphicsAdapterNameCache,
            CpuTemperature: Available(hardware?.CpuTemperature ?? -1),
            GpuTemperature: Available(hardware?.GpuTemperature ?? -1),
            BoardTemperature: Available(hardware?.BoardTemperature ?? -1),
            VrmTemperature: Available(hardware?.VrmTemperature ?? -1),
            CpuClockMHz: Available(cpuClockMHz ?? -1),
            GpuClockMHz: Available(hardware?.GpuClockMHz ?? -1),
            GpuMemoryUsedMb: Available(hardware?.GpuMemoryUsedMb ?? -1),
            GpuMemoryTotalMb: Available(hardware?.GpuMemoryTotalMb ?? -1),
            CpuPowerWatts: Available(hardware?.PowerWatts ?? -1),
            MemoryUsedBytes: memory.Used,
            MemoryTotalBytes: memory.Total,
            DiskReadMbPerSecond: diskIo.ReadBytesPerSecond < 0 ? null : diskIo.ReadBytesPerSecond / 1048576.0,
            DiskWriteMbPerSecond: diskIo.WriteBytesPerSecond < 0 ? null : diskIo.WriteBytesPerSecond / 1048576.0,
            DiskActivityPercent: diskIo.ActivityPercent < 0 ? null : ClampPercent(diskIo.ActivityPercent),
            DriveName: disk.Name,
            DriveUsedBytes: disk.Used,
            DriveTotalBytes: disk.Total,
            NetworkAdapter: network.Adapter,
            NetworkIpv4: network.Ipv4,
            NetworkDns: network.Dns,
            NetworkDownloadMbps: network.DownloadMbps,
            NetworkUploadMbps: network.UploadMbps,
            NetworkLatencyMilliseconds: Available(Volatile.Read(ref _networkLatencyMilliseconds)),
            NetworkReceivedBytes: network.ReceivedBytes,
            NetworkSentBytes: network.SentBytes,
            HardwareSensorCount: hardware?.Sensors ?? 0,
            HardwareProviderAvailable: hardwareProviderAvailable,
            HardwareSensors: hardware?.Readings.Select(reading => new HardwareSensorMetric(
                reading.Identifier,
                reading.Hardware,
                reading.Name,
                reading.Type,
                reading.Value,
                reading.Unit)).ToArray() ?? Array.Empty<HardwareSensorMetric>(),
            Processes: processes,
            CpuLoadAvailable: cpuLoadAvailable,
            CpuLoadSource: cpuLoadSource,
            CpuClockSource: cpuClockSource);
    }

    private bool IsHardwareProviderRunning()
    {
        if (_disposed || _hardwareProcess is null)
            return false;

        try
        {
            return !_hardwareProcess.HasExited;
        }
        catch (ObjectDisposedException)
        {
            return false;
        }
        catch (InvalidOperationException)
        {
            return false;
        }
    }

    private void StartHardwareProvider()
    {
        var helperDirectory = Path.Combine(AppContext.BaseDirectory, "hardware");
        var helperPath = Path.Combine(helperDirectory, "Monix.Hw.exe");
        if (!File.Exists(helperPath))
            return;

        try
        {
            var start = new ProcessStartInfo(helperPath)
            {
                WorkingDirectory = helperDirectory,
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };
            start.ArgumentList.Add("--parent");
            start.ArgumentList.Add(Environment.ProcessId.ToString());

            _hardwareProcess = Process.Start(start);
            if (_hardwareProcess is null)
                return;

            _ = ReadHardwareOutputAsync(_hardwareProcess, _shutdown.Token);
            _ = DrainStandardErrorAsync(_hardwareProcess, _shutdown.Token);
        }
        catch
        {
            _hardwareProcess?.Dispose();
            _hardwareProcess = null;
        }
    }

    private async Task ReadHardwareOutputAsync(Process process, CancellationToken cancellationToken)
    {
        try
        {
            while (!cancellationToken.IsCancellationRequested)
            {
                var line = await process.StandardOutput.ReadLineAsync(cancellationToken);
                if (line is null)
                    break;

                try
                {
                    var reading = JsonSerializer.Deserialize<HardwareReading>(line);
                    if (reading is not null)
                    {
                        reading.Readings ??= new List<HardwareSensorReading>();
                        reading.Sensors = Math.Max(0, reading.Sensors);
                        reading.Readings.RemoveAll(sensor => sensor is null);
                        Volatile.Write(ref _hardware, reading);
                        Volatile.Write(ref _hardwareLastReadingTimestamp, Stopwatch.GetTimestamp());
                    }
                }
                catch (JsonException)
                {
                }
            }
        }
        catch (OperationCanceledException)
        {
        }
        catch (ObjectDisposedException)
        {
        }
        catch (IOException)
        {
        }
    }

    private static async Task DrainStandardErrorAsync(Process process, CancellationToken cancellationToken)
    {
        try
        {
            while (await process.StandardError.ReadLineAsync(cancellationToken) is not null)
            {
            }
        }
        catch (OperationCanceledException)
        {
        }
        catch (ObjectDisposedException)
        {
        }
        catch (IOException)
        {
        }
    }

    private double? ReadCpuLoad()
    {
        if (!GetSystemTimes(out var idle, out var kernel, out var user))
            return null;

        var idleNow = ToUInt64(idle);
        var kernelNow = ToUInt64(kernel);
        var userNow = ToUInt64(user);
        if (!_hasCpuBaseline)
        {
            _previousIdle = idleNow;
            _previousKernel = kernelNow;
            _previousUser = userNow;
            _hasCpuBaseline = true;
            return null;
        }

        var idleDelta = idleNow - _previousIdle;
        var totalDelta = (kernelNow - _previousKernel) + (userNow - _previousUser);
        _previousIdle = idleNow;
        _previousKernel = kernelNow;
        _previousUser = userNow;

        if (totalDelta == 0 || idleDelta > totalDelta)
            return null;

        return Math.Clamp((totalDelta - idleDelta) * 100.0 / totalDelta, 0, 100);
    }

    private static double? ReadWindowsCpuClockMHz()
    {
        var processorCount = Math.Max(Environment.ProcessorCount, 1);
        var structureSize = Marshal.SizeOf<ProcessorPowerInformation>();
        var bufferSize = checked(structureSize * processorCount);
        var buffer = Marshal.AllocHGlobal(bufferSize);

        try
        {
            const int processorInformation = 11;
            var status = CallNtPowerInformation(
                processorInformation,
                IntPtr.Zero,
                0,
                buffer,
                (uint)bufferSize);
            if (status != 0)
                return null;

            var frequencies = new List<double>(processorCount);
            for (var index = 0; index < processorCount; index++)
            {
                var item = Marshal.PtrToStructure<ProcessorPowerInformation>(
                    IntPtr.Add(buffer, index * structureSize));
                if (item.CurrentMhz > 0)
                    frequencies.Add(item.CurrentMhz);
            }

            return frequencies.Count == 0 ? null : frequencies.Average();
        }
        catch (DllNotFoundException)
        {
            return null;
        }
        catch (EntryPointNotFoundException)
        {
            return null;
        }
        finally
        {
            Marshal.FreeHGlobal(buffer);
        }
    }

    private static MemorySnapshot ReadMemory()
    {
        var status = new MemoryStatusEx { Length = (uint)Marshal.SizeOf<MemoryStatusEx>() };
        if (!GlobalMemoryStatusEx(ref status) || status.TotalPhysical == 0)
            return new MemorySnapshot(0, 0, 0);

        var used = status.TotalPhysical - status.AvailablePhysical;
        return new MemorySnapshot(
            used,
            status.TotalPhysical,
            Math.Clamp(used * 100.0 / status.TotalPhysical, 0, 100));
    }

    private static DriveSnapshot ReadSystemDrive()
    {
        var root = Path.GetPathRoot(Environment.SystemDirectory) ?? "C:\\";
        try
        {
            var drive = new DriveInfo(root);
            if (!drive.IsReady || drive.TotalSize <= 0)
                return new DriveSnapshot(root, 0, 0, 0);

            var used = drive.TotalSize - drive.AvailableFreeSpace;
            return new DriveSnapshot(
                root.TrimEnd('\\'),
                used,
                drive.TotalSize,
                Math.Clamp(used * 100.0 / drive.TotalSize, 0, 100));
        }
        catch
        {
            return new DriveSnapshot(root, 0, 0, 0);
        }
    }

    private NetworkSnapshot ReadNetwork()
    {
        var nowTimestamp = Stopwatch.GetTimestamp();
        NetworkInterface? preferred = null;
        long preferredTraffic = -1;
        long received = 0;
        long sent = 0;
        var preferredHasGateway = false;

        foreach (var adapter in NetworkInterface.GetAllNetworkInterfaces())
        {
            if (adapter.OperationalStatus != OperationalStatus.Up ||
                adapter.NetworkInterfaceType is NetworkInterfaceType.Loopback or NetworkInterfaceType.Tunnel)
                continue;

            try
            {
                var properties = adapter.GetIPProperties();
                var statistics = adapter.GetIPStatistics();
                var gatewayAddress = properties.GatewayAddresses
                    .Select(item => item.Address)
                    .FirstOrDefault(address =>
                        address.AddressFamily == AddressFamily.InterNetwork &&
                        !IPAddress.Any.Equals(address));
                var hasDefaultGateway = gatewayAddress is not null;
                var traffic = statistics.BytesReceived > long.MaxValue - statistics.BytesSent
                    ? long.MaxValue
                    : statistics.BytesReceived + statistics.BytesSent;

                if (hasDefaultGateway && !preferredHasGateway ||
                    hasDefaultGateway == preferredHasGateway && traffic > preferredTraffic)
                {
                    preferred = adapter;
                    preferredTraffic = traffic;
                    preferredHasGateway = hasDefaultGateway;
                    received = statistics.BytesReceived;
                    sent = statistics.BytesSent;
                }
            }
            catch (NetworkInformationException)
            {
            }
        }

        double downloadMbps = -1;
        double uploadMbps = -1;
        if (preferred is not null &&
            _hasNetworkBaseline &&
            preferredHasGateway == _previousNetworkHasGateway &&
            string.Equals(preferred.Id, _previousNetworkInterfaceId, StringComparison.Ordinal))
        {
            var seconds = Math.Max(
                Stopwatch.GetElapsedTime(_previousNetworkTimestamp, nowTimestamp).TotalSeconds,
                0.001);
            var receivedDelta = received >= _previousRx ? received - _previousRx : 0;
            var sentDelta = sent >= _previousTx ? sent - _previousTx : 0;
            downloadMbps = receivedDelta * 8.0 / seconds / 1000000.0;
            uploadMbps = sentDelta * 8.0 / seconds / 1000000.0;
        }

        _previousRx = received;
        _previousTx = sent;
        _previousNetworkTimestamp = nowTimestamp;
        _previousNetworkHasGateway = preferredHasGateway;
        _previousNetworkInterfaceId = preferred?.Id;
        _hasNetworkBaseline = preferred is not null;

        var ipv4 = "N/D";
        var dns = "N/D";
        var adapterName = "Sin adaptador activo";
        string? gatewayAddressText = null;
        if (preferred is not null)
        {
            adapterName = string.IsNullOrWhiteSpace(preferred.Description)
                ? preferred.Name
                : preferred.Description;

            try
            {
                var properties = preferred.GetIPProperties();
                gatewayAddressText = properties.GatewayAddresses
                    .Select(item => item.Address)
                    .FirstOrDefault(address =>
                        address.AddressFamily == AddressFamily.InterNetwork &&
                        !IPAddress.Any.Equals(address))
                    ?.ToString();
                ipv4 = properties.UnicastAddresses
                    .FirstOrDefault(address => address.Address.AddressFamily == AddressFamily.InterNetwork)
                    ?.Address.ToString() ?? "N/D";
                var dnsAddresses = properties.DnsAddresses
                    .Where(address => address.AddressFamily == AddressFamily.InterNetwork)
                    .Select(address => address.ToString())
                    .Take(2);
                var dnsList = string.Join(" / ", dnsAddresses);
                dns = string.IsNullOrWhiteSpace(dnsList) ? "N/D" : dnsList;
            }
            catch (NetworkInformationException)
            {
                gatewayAddressText = null;
            }
        }

        Volatile.Write(ref _defaultGatewayAddress, gatewayAddressText);

        return new NetworkSnapshot(
            adapterName,
            ipv4,
            dns,
            downloadMbps,
            uploadMbps,
            received,
            sent);
    }

    private async Task MonitorNetworkLatencyAsync(CancellationToken cancellationToken)
    {
        while (!cancellationToken.IsCancellationRequested)
        {
            try
            {
                var gatewayText = Volatile.Read(ref _defaultGatewayAddress);
                if (!IPAddress.TryParse(gatewayText, out var gateway))
                {
                    Volatile.Write(ref _networkLatencyMilliseconds, -1);
                }
                else
                {
                    using var ping = new Ping();
                    var reply = await ping.SendPingAsync(gateway, 1200).WaitAsync(cancellationToken);
                    Volatile.Write(
                        ref _networkLatencyMilliseconds,
                        reply.Status == IPStatus.Success ? reply.RoundtripTime : -1);
                }
            }
            catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
            {
                return;
            }
            catch (PingException)
            {
                Volatile.Write(ref _networkLatencyMilliseconds, -1);
            }
            catch (NetworkInformationException)
            {
                Volatile.Write(ref _networkLatencyMilliseconds, -1);
            }

            try
            {
                await Task.Delay(TimeSpan.FromSeconds(2), cancellationToken);
            }
            catch (OperationCanceledException)
            {
                return;
            }
        }
    }

    private IReadOnlyList<ProcessMetric> ReadProcesses(TimeSpan elapsed)
    {
        var current = new Dictionary<int, ProcessCpuSample>();
        var rows = new List<ProcessMetric>();
        var wallSeconds = Math.Max(elapsed.TotalSeconds, 0.001);
        var processCount = Math.Max(Environment.ProcessorCount, 1);

        foreach (var process in Process.GetProcesses())
        {
            try
            {
                var pid = process.Id;
                var cpuTime = process.TotalProcessorTime;
                var memory = process.WorkingSet64;
                DateTime? startTimeUtc = null;
                try
                {
                    startTimeUtc = process.StartTime.ToUniversalTime();
                }
                catch (InvalidOperationException)
                {
                }
                catch (System.ComponentModel.Win32Exception)
                {
                }
                catch (NotSupportedException)
                {
                }

                var cpuPercent = 0.0;
                if (startTimeUtc.HasValue &&
                    _processSamples.TryGetValue(pid, out var previous) &&
                    previous.StartTimeUtc == startTimeUtc.Value)
                {
                    var cpuDelta = (cpuTime - previous.CpuTime).TotalSeconds;
                    cpuPercent = Math.Clamp(cpuDelta / wallSeconds / processCount * 100.0, 0, 100);
                }

                current[pid] = new ProcessCpuSample(cpuTime, startTimeUtc);
                var threadCount = -1;
                var handleCount = -1;
                var priorityClass = "N/D";
                try
                {
                    threadCount = process.Threads.Count;
                    handleCount = process.HandleCount;
                }
                catch (InvalidOperationException)
                {
                }
                catch (System.ComponentModel.Win32Exception)
                {
                }

                try
                {
                    priorityClass = process.PriorityClass.ToString().ToUpperInvariant();
                }
                catch (InvalidOperationException)
                {
                }
                catch (System.ComponentModel.Win32Exception)
                {
                }
                catch (NotSupportedException)
                {
                }

                rows.Add(new ProcessMetric(
                    pid,
                    process.ProcessName + ".exe",
                    cpuPercent,
                    memory,
                    "RUNNING",
                    threadCount,
                    handleCount,
                    startTimeUtc,
                    priorityClass));
            }
            catch (InvalidOperationException)
            {
            }
            catch (System.ComponentModel.Win32Exception)
            {
            }
            catch (NotSupportedException)
            {
            }
            finally
            {
                process.Dispose();
            }
        }

        _processSamples.Clear();
        foreach (var item in current)
            _processSamples[item.Key] = item.Value;
        return rows
            .OrderByDescending(row => row.CpuPercent)
            .ThenByDescending(row => row.MemoryBytes)
            .Take(512)
            .ToArray();
    }

    private static string ReadProcessorName()
    {
        try
        {
            using var key = Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\CentralProcessor\0");
            var name = key?.GetValue("ProcessorNameString") as string;
            return string.IsNullOrWhiteSpace(name) ? "Procesador no identificado" : name.Trim();
        }
        catch
        {
            return "Procesador no identificado";
        }
    }

    private static string ReadGraphicsAdapterName()
    {
        var devices = new List<string>();
        for (uint index = 0; index < 16; index++)
        {
            var device = new DisplayDevice { Size = Marshal.SizeOf<DisplayDevice>() };
            if (!EnumDisplayDevices(null, index, ref device, 0))
                break;

            if ((device.StateFlags & 0x1) != 0 && !string.IsNullOrWhiteSpace(device.DeviceString))
                devices.Add(device.DeviceString.Trim());
        }

        return devices.FirstOrDefault(name =>
                   name.Contains("NVIDIA", StringComparison.OrdinalIgnoreCase) ||
                   name.Contains("AMD", StringComparison.OrdinalIgnoreCase) ||
                   name.Contains("Intel", StringComparison.OrdinalIgnoreCase))
               ?? devices.FirstOrDefault()
               ?? "Adaptador gráfico no identificado";
    }

    private static string FormatUptime(ulong milliseconds)
    {
        var time = TimeSpan.FromMilliseconds(milliseconds);
        var clock = time.ToString(@"hh\:mm\:ss", System.Globalization.CultureInfo.InvariantCulture);
        return time.TotalDays >= 1
            ? $"{(int)time.TotalDays}d {clock}"
            : clock;
    }

    private static double? Available(double value) =>
        value < 0 || double.IsNaN(value) || double.IsInfinity(value) ? null : value;

    private static double ClampPercent(double value) =>
        Math.Clamp(double.IsFinite(value) ? value : 0, 0, 100);

    private static ulong ToUInt64(FileTime value) =>
        ((ulong)value.High << 32) | value.Low;

    public void Dispose()
    {
        lock (_captureSync)
        {
            if (_disposed)
                return;

            _disposed = true;
            _shutdown.Cancel();
            try
            {
                if (_hardwareProcess is { HasExited: false })
                    _hardwareProcess.Kill(entireProcessTree: true);
            }
            catch (ObjectDisposedException)
            {
            }
            catch (InvalidOperationException)
            {
            }
            catch (System.ComponentModel.Win32Exception)
            {
            }

            _hardwareProcess?.Dispose();
            _hardwareProcess = null;
            _diskCounters.Dispose();
            _shutdown.Dispose();
        }
    }

    [DllImport("powrprof.dll")]
    private static extern uint CallNtPowerInformation(
        int informationLevel,
        IntPtr inputBuffer,
        uint inputBufferLength,
        IntPtr outputBuffer,
        uint outputBufferLength);

    [StructLayout(LayoutKind.Sequential)]
    private struct ProcessorPowerInformation
    {
        public uint Number;
        public uint MaxMhz;
        public uint CurrentMhz;
        public uint MhzLimit;
        public uint MaxIdleState;
        public uint CurrentIdleState;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GetSystemTimes(out FileTime idleTime, out FileTime kernelTime, out FileTime userTime);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GlobalMemoryStatusEx(ref MemoryStatusEx buffer);

    [DllImport("kernel32.dll")]
    private static extern ulong GetTickCount64();

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool EnumDisplayDevices(string? deviceName, uint deviceNumber, ref DisplayDevice displayDevice, uint flags);

    [StructLayout(LayoutKind.Sequential)]
    private struct FileTime
    {
        public uint Low;
        public uint High;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Auto)]
    private struct MemoryStatusEx
    {
        public uint Length;
        public uint MemoryLoad;
        public ulong TotalPhysical;
        public ulong AvailablePhysical;
        public ulong TotalPageFile;
        public ulong AvailablePageFile;
        public ulong TotalVirtual;
        public ulong AvailableVirtual;
        public ulong AvailableExtendedVirtual;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct DisplayDevice
    {
        public int Size;

        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)]
        public string DeviceName;

        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)]
        public string DeviceString;

        public uint StateFlags;

        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)]
        public string DeviceId;

        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)]
        public string DeviceKey;
    }

    private sealed class HardwareReading
    {
        [JsonPropertyName("cpu")] public double CpuTemperature { get; set; } = -1;
        [JsonPropertyName("gpu")] public double GpuTemperature { get; set; } = -1;
        [JsonPropertyName("board")] public double BoardTemperature { get; set; } = -1;
        [JsonPropertyName("vrm")] public double VrmTemperature { get; set; } = -1;
        [JsonPropertyName("cpuLoad")] public double CpuLoad { get; set; } = -1;
        [JsonPropertyName("gpuLoad")] public double GpuLoad { get; set; } = -1;
        [JsonPropertyName("cpuClockMHz")] public double CpuClockMHz { get; set; } = -1;
        [JsonPropertyName("gpuClockMHz")] public double GpuClockMHz { get; set; } = -1;
        [JsonPropertyName("vramUsedMB")] public double GpuMemoryUsedMb { get; set; } = -1;
        [JsonPropertyName("vramTotalMB")] public double GpuMemoryTotalMb { get; set; } = -1;
        [JsonPropertyName("powerW")] public double PowerWatts { get; set; } = -1;
        [JsonPropertyName("sensors")] public int Sensors { get; set; }
        [JsonPropertyName("readings")] public List<HardwareSensorReading> Readings { get; set; } = new();
    }

    private sealed class HardwareSensorReading
    {
        [JsonPropertyName("identifier")] public string Identifier { get; set; } = string.Empty;
        [JsonPropertyName("hardware")] public string Hardware { get; set; } = string.Empty;
        [JsonPropertyName("name")] public string Name { get; set; } = string.Empty;
        [JsonPropertyName("type")] public string Type { get; set; } = string.Empty;
        [JsonPropertyName("value")] public double Value { get; set; } = -1;
        [JsonPropertyName("unit")] public string Unit { get; set; } = string.Empty;
    }

    private sealed record ProcessCpuSample(TimeSpan CpuTime, DateTime? StartTimeUtc);
    private sealed record MemorySnapshot(ulong Used, ulong Total, double Percent);
    private sealed record DriveSnapshot(string Name, long Used, long Total, double Percent);
    private sealed record NetworkSnapshot(
        string Adapter,
        string Ipv4,
        string Dns,
        double DownloadMbps,
        double UploadMbps,
        long ReceivedBytes,
        long SentBytes);
}

public sealed record ProcessMetric(
    int Pid,
    string Name,
    double CpuPercent,
    long MemoryBytes,
    string State,
    int ThreadCount = 0,
    int HandleCount = 0,
    DateTime? StartTimeUtc = null,
    string PriorityClass = "N/D");

public sealed record HardwareSensorMetric(string Identifier, string Hardware, string Name, string Type, double Value, string Unit);

public sealed record SystemTelemetrySnapshot(
    double CpuPercent,
    double RamPercent,
    double? GpuPercent,
    double DiskPercent,
    string Uptime,
    string ProcessorName,
    int ProcessorThreads,
    string GraphicsAdapterName,
    double? CpuTemperature,
    double? GpuTemperature,
    double? BoardTemperature,
    double? VrmTemperature,
    double? CpuClockMHz,
    double? GpuClockMHz,
    double? GpuMemoryUsedMb,
    double? GpuMemoryTotalMb,
    double? CpuPowerWatts,
    ulong MemoryUsedBytes,
    ulong MemoryTotalBytes,
    double? DiskReadMbPerSecond,
    double? DiskWriteMbPerSecond,
    double? DiskActivityPercent,
    string DriveName,
    long DriveUsedBytes,
    long DriveTotalBytes,
    string NetworkAdapter,
    string NetworkIpv4,
    string NetworkDns,
    double NetworkDownloadMbps,
    double NetworkUploadMbps,
    double? NetworkLatencyMilliseconds,
    long NetworkReceivedBytes,
    long NetworkSentBytes,
    int HardwareSensorCount,
    bool HardwareProviderAvailable,
    IReadOnlyList<HardwareSensorMetric> HardwareSensors,
    IReadOnlyList<ProcessMetric> Processes,
    bool CpuLoadAvailable = true,
    string CpuLoadSource = "N/D",
    string CpuClockSource = "N/D");

internal sealed class PdhCounterSet : IDisposable
{
    private const uint PdhFmtDouble = 0x00000200;
    private IntPtr _query;
    private IntPtr _readCounter;
    private IntPtr _writeCounter;
    private IntPtr _activityCounter;
    private bool _started;

    public void Start()
    {
        if (_started || _query != IntPtr.Zero)
            return;

        if (PdhOpenQueryW(IntPtr.Zero, IntPtr.Zero, out _query) != 0 || _query == IntPtr.Zero)
        {
            _query = IntPtr.Zero;
            return;
        }

        if (PdhAddEnglishCounterW(_query, @"\PhysicalDisk(_Total)\Disk Read Bytes/sec", IntPtr.Zero, out _readCounter) != 0)
            _readCounter = IntPtr.Zero;
        if (PdhAddEnglishCounterW(_query, @"\PhysicalDisk(_Total)\Disk Write Bytes/sec", IntPtr.Zero, out _writeCounter) != 0)
            _writeCounter = IntPtr.Zero;
        if (PdhAddEnglishCounterW(_query, @"\PhysicalDisk(_Total)\% Disk Time", IntPtr.Zero, out _activityCounter) != 0)
            _activityCounter = IntPtr.Zero;

        var hasCounter = _readCounter != IntPtr.Zero ||
                         _writeCounter != IntPtr.Zero ||
                         _activityCounter != IntPtr.Zero;
        _started = hasCounter && PdhCollectQueryData(_query) == 0;
    }

    public (double ReadBytesPerSecond, double WriteBytesPerSecond, double ActivityPercent) Read()
    {
        if (!_started || PdhCollectQueryData(_query) != 0)
            return (-1, -1, -1);

        return (
            ReadValue(_readCounter),
            ReadValue(_writeCounter),
            ReadValue(_activityCounter));
    }

    private static double ReadValue(IntPtr counter)
    {
        if (counter == IntPtr.Zero ||
            PdhGetFormattedCounterValue(counter, PdhFmtDouble, out _, out var value) != 0 ||
            value.Status > 1)
            return -1;

        return double.IsFinite(value.DoubleValue) ? Math.Max(0, value.DoubleValue) : -1;
    }

    public void Dispose()
    {
        if (_query != IntPtr.Zero)
            _ = PdhCloseQuery(_query);
        _query = IntPtr.Zero;
    }

    [DllImport("pdh.dll", CharSet = CharSet.Unicode)]
    private static extern uint PdhOpenQueryW(IntPtr dataSource, IntPtr userData, out IntPtr query);

    [DllImport("pdh.dll", CharSet = CharSet.Unicode)]
    private static extern uint PdhAddEnglishCounterW(IntPtr query, string counterPath, IntPtr userData, out IntPtr counter);

    [DllImport("pdh.dll")]
    private static extern uint PdhCollectQueryData(IntPtr query);

    [DllImport("pdh.dll")]
    private static extern uint PdhGetFormattedCounterValue(
        IntPtr counter,
        uint format,
        out uint counterType,
        out PdhFormattedCounterValue value);

    [DllImport("pdh.dll")]
    private static extern uint PdhCloseQuery(IntPtr query);

    [StructLayout(LayoutKind.Explicit)]
    private struct PdhFormattedCounterValue
    {
        [FieldOffset(0)] public uint Status;
        [FieldOffset(8)] public double DoubleValue;
    }
}
