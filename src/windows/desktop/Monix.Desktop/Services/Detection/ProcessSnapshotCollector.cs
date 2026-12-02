using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;

namespace Monix.Desktop.Services.Detection;

public readonly record struct ProcessSnapshotIdentity(int ProcessId, long StartTimeUtcTicks)
{
    public bool HasStartTime => ProcessId > 0 && StartTimeUtcTicks > 0;

    public string StableKey => HasStartTime
        ? $"PID:{ProcessId}|START_UTC:{StartTimeUtcTicks:X16}"
        : $"PID:{ProcessId}|START_UTC:UNAVAILABLE";
}

public sealed record ProcessSnapshotEntry(
    int ProcessId,
    int ParentProcessId,
    string ProcessName,
    int SessionId,
    DateTimeOffset? StartTimeUtc)
{
    public ProcessSnapshotIdentity Identity =>
        new(ProcessId, StartTimeUtc?.UtcDateTime.Ticks ?? 0);

    public bool SameInstanceAs(ProcessSnapshotEntry other)
    {
        if (ProcessId != other.ProcessId)
            return false;

        if (StartTimeUtc.HasValue && other.StartTimeUtc.HasValue)
            return StartTimeUtc.Value.UtcDateTime.Ticks == other.StartTimeUtc.Value.UtcDateTime.Ticks;

        // If Windows denies start-time access, use weak descriptive fields and
        // never claim that this fallback identity is unique.
        return string.Equals(ProcessName, other.ProcessName, StringComparison.OrdinalIgnoreCase) &&
               ParentProcessId == other.ParentProcessId &&
               SessionId == other.SessionId;
    }
}

public sealed record ProcessSnapshotBatch(
    DateTimeOffset CapturedAtUtc,
    IReadOnlyList<ProcessSnapshotEntry> Processes,
    bool ParentProcessIdsAvailable,
    string ParentProcessIdsDetail);

/// <summary>
/// Read-only process inventory fallback for environments where ETW and WMI
/// subscriptions are unavailable. Toolhelp supplies parent PID values; process
/// creation time distinguishes PID reuse whenever Windows exposes it.
/// </summary>
public static class ProcessSnapshotCollector
{
    private const uint SnapshotProcesses = 0x00000002;
    private static readonly IntPtr InvalidHandle = new(-1);

    public static ProcessSnapshotBatch Capture()
    {
        var capturedAt = DateTimeOffset.UtcNow;
        var parentIds = ReadParentProcessIds(out var parentIdsAvailable, out var parentIdsDetail);
        var processes = new List<ProcessSnapshotEntry>();

        foreach (var process in Process.GetProcesses())
        {
            using (process)
            {
                try
                {
                    var processId = process.Id;
                    if (processId <= 4)
                        continue;

                    var processName = process.ProcessName;
                    if (string.IsNullOrWhiteSpace(processName))
                        continue;

                    DateTimeOffset? startTimeUtc = null;
                    try
                    {
                        startTimeUtc = new DateTimeOffset(process.StartTime).ToUniversalTime();
                    }
                    catch (Exception ex) when (ex is InvalidOperationException or
                                               System.ComponentModel.Win32Exception or
                                               NotSupportedException or
                                               System.Security.SecurityException)
                    {
                    }

                    var sessionId = -1;
                    try
                    {
                        sessionId = process.SessionId;
                    }
                    catch (Exception ex) when (ex is InvalidOperationException or
                                               System.ComponentModel.Win32Exception or
                                               NotSupportedException or
                                               System.Security.SecurityException)
                    {
                    }

                    var parentProcessId = parentIds.TryGetValue(processId, out var parentId)
                        ? parentId
                        : 0;

                    processes.Add(new ProcessSnapshotEntry(
                        processId,
                        parentProcessId,
                        processName,
                        sessionId,
                        startTimeUtc));
                }
                catch (Exception ex) when (ex is InvalidOperationException or
                                           System.ComponentModel.Win32Exception or
                                           ArgumentException or
                                           NotSupportedException or
                                           System.Security.SecurityException)
                {
                }
            }
        }

        return new ProcessSnapshotBatch(
            capturedAt,
            processes,
            parentIdsAvailable,
            parentIdsDetail);
    }

    public static string TryReadImagePath(ProcessSnapshotEntry expected)
    {
        if (expected.ProcessId <= 0)
            return string.Empty;

        try
        {
            using var process = Process.GetProcessById(expected.ProcessId);
            if (!MatchesExpectedStartTime(process, expected.StartTimeUtc))
                return string.Empty;

            var imagePath = process.MainModule?.FileName ?? string.Empty;
            return MatchesExpectedStartTime(process, expected.StartTimeUtc)
                ? imagePath
                : string.Empty;
        }
        catch (Exception ex) when (ex is ArgumentException or InvalidOperationException or
                                   System.ComponentModel.Win32Exception or NotSupportedException or
                                   System.Security.SecurityException or IOException)
        {
            return string.Empty;
        }
    }

    private static bool MatchesExpectedStartTime(Process process, DateTimeOffset? expectedStartTimeUtc)
    {
        if (!expectedStartTimeUtc.HasValue)
            return false;

        try
        {
            var actualStartTime = new DateTimeOffset(process.StartTime).ToUniversalTime();
            return actualStartTime.UtcDateTime.Ticks == expectedStartTimeUtc.Value.UtcDateTime.Ticks;
        }
        catch (Exception ex) when (ex is InvalidOperationException or
                                   System.ComponentModel.Win32Exception or
                                   NotSupportedException or
                                   System.Security.SecurityException)
        {
            return false;
        }
    }

    private static Dictionary<int, int> ReadParentProcessIds(
        out bool available,
        out string detail)
    {
        var result = new Dictionary<int, int>();
        var snapshot = CreateToolhelp32Snapshot(SnapshotProcesses, 0);
        if (snapshot == IntPtr.Zero || snapshot == InvalidHandle)
        {
            available = false;
            detail = $"Toolhelp32 no disponible (Win32={Marshal.GetLastWin32Error()}).";
            return result;
        }

        try
        {
            var entry = new ProcessEntry32
            {
                Size = (uint)Marshal.SizeOf<ProcessEntry32>(),
                ExecutableFile = string.Empty
            };

            var success = Process32First(snapshot, ref entry);
            while (success)
            {
                if (entry.ProcessId > 0 && entry.ProcessId <= int.MaxValue)
                {
                    result[(int)entry.ProcessId] = entry.ParentProcessId <= int.MaxValue
                        ? (int)entry.ParentProcessId
                        : 0;
                }

                entry.Size = (uint)Marshal.SizeOf<ProcessEntry32>();
                success = Process32Next(snapshot, ref entry);
            }

            var error = Marshal.GetLastWin32Error();
            available = result.Count > 0;
            detail = available
                ? $"Toolhelp32 devolvió {result.Count:N0} procesos con PID padre."
                : $"Toolhelp32 no devolvió procesos (Win32={error}).";
            return result;
        }
        finally
        {
            _ = CloseHandle(snapshot);
        }
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct ProcessEntry32
    {
        public uint Size;
        public uint UsageCount;
        public uint ProcessId;
        public UIntPtr DefaultHeapId;
        public uint ModuleId;
        public uint ThreadCount;
        public uint ParentProcessId;
        public int BasePriority;
        public uint Flags;

        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)]
        public string ExecutableFile;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr CreateToolhelp32Snapshot(uint flags, uint processId);

    [DllImport("kernel32.dll", EntryPoint = "Process32FirstW", CharSet = CharSet.Unicode, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool Process32First(IntPtr snapshot, ref ProcessEntry32 entry);

    [DllImport("kernel32.dll", EntryPoint = "Process32NextW", CharSet = CharSet.Unicode, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool Process32Next(IntPtr snapshot, ref ProcessEntry32 entry);

    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool CloseHandle(IntPtr handle);
}
