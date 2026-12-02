using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;

namespace Monix.Desktop.Services.Detection;

public sealed record ProcessModuleEntry(
    string Name,
    string Path,
    nuint BaseAddress,
    uint? ImageSizeBytes)
{
    public string BaseAddressText => $"0x{BaseAddress:X}";
}

public sealed record ProcessModuleSnapshot(
    int ProcessId,
    string ProcessImagePath,
    IReadOnlyList<ProcessModuleEntry> Modules,
    bool IsComplete,
    bool IdentityVerified,
    string Status,
    string Detail,
    DateTimeOffset CapturedAtUtc)
{
    public int ModuleCount => Modules.Count;
}

/// <summary>
/// Enumerates loaded process images using PSAPI. Each query is bound to an
/// opened process handle, so PID reuse after OpenProcess cannot redirect the
/// remaining reads to a different process instance.
/// </summary>
public static class ProcessModuleSnapshotCollector
{
    private const uint ProcessVmRead = 0x0010;
    private const uint ProcessQueryInformation = 0x0400;
    private const uint ListModulesAll = 0x03;
    private const int ErrorAccessDenied = 5;
    private const int ErrorInvalidParameter = 87;
    private const int ErrorPartialCopy = 299;
    private const int MaximumModuleCount = 8192;
    private const int InitialModuleCapacity = 256;
    private const int MaximumPathCharacters = 32768;

    public static ProcessModuleSnapshot Capture(int processId, string? expectedProcessName = null)
    {
        var capturedAtUtc = DateTimeOffset.UtcNow;
        if (processId <= 0)
            return Empty(processId, "INVALID_PID", "El PID debe ser mayor que cero.", capturedAtUtc);

        using var processHandle = OpenProcess(
            ProcessQueryInformation | ProcessVmRead,
            false,
            (uint)processId);

        if (processHandle.IsInvalid)
        {
            var error = Marshal.GetLastWin32Error();
            var status = error == ErrorAccessDenied ? "ACCESS_DENIED" :
                error == ErrorInvalidParameter ? "PROCESS_EXITED" : "OPEN_PROCESS_FAILED";
            return Empty(processId, status, new Win32Exception(error).Message, capturedAtUtc);
        }

        var imagePath = ReadProcessImagePath(processHandle);
        var identityVerified = !string.IsNullOrWhiteSpace(imagePath);
        if (!string.IsNullOrWhiteSpace(expectedProcessName) && identityVerified)
        {
            var actualName = Path.GetFileNameWithoutExtension(imagePath);
            var expectedName = expectedProcessName.Trim();
            if (expectedName.IndexOfAny([Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar]) >= 0 ||
                expectedName.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
            {
                expectedName = Path.GetFileNameWithoutExtension(expectedName);
            }
            if (!string.Equals(actualName, expectedName, StringComparison.OrdinalIgnoreCase))
            {
                return Empty(
                    processId,
                    "PROCESS_IDENTITY_MISMATCH",
                    $"El PID ahora pertenece a '{actualName}', no a '{expectedProcessName}'. Se canceló la enumeración.",
                    capturedAtUtc,
                    imagePath);
            }
        }

        if (!TryEnumerateModules(processHandle, out var moduleHandles, out var enumerationError))
        {
            var status = enumerationError == ErrorAccessDenied ? "ACCESS_DENIED" :
                enumerationError == ErrorPartialCopy ? "PARTIAL_COPY" : "ENUMERATION_FAILED";
            return Empty(
                processId,
                status,
                new Win32Exception(enumerationError).Message,
                capturedAtUtc,
                imagePath,
                identityVerified);
        }

        var modules = new List<ProcessModuleEntry>(moduleHandles.Length);
        var incompleteModules = 0;

        foreach (var moduleHandle in moduleHandles)
        {
            var modulePath = ReadModulePath(processHandle, moduleHandle);
            if (string.IsNullOrWhiteSpace(modulePath))
            {
                incompleteModules++;
                continue;
            }

            uint? imageSize = null;
            if (GetModuleInformation(processHandle, moduleHandle, out var moduleInfo,
                    (uint)Marshal.SizeOf<ModuleInformation>()))
            {
                imageSize = moduleInfo.SizeOfImage;
            }
            else
            {
                incompleteModules++;
            }

            modules.Add(new ProcessModuleEntry(
                Path.GetFileName(modulePath),
                modulePath,
                unchecked((nuint)moduleHandle.ToInt64()),
                imageSize));
        }

        var complete = incompleteModules == 0 && modules.Count == moduleHandles.Length;
        var detail = complete
            ? $"PSAPI devolvió {modules.Count:N0} módulos cargados."
            : $"PSAPI devolvió {modules.Count:N0}/{moduleHandles.Length:N0} módulos con información parcial; {incompleteModules:N0} lectura(s) incompleta(s).";

        return new ProcessModuleSnapshot(
            processId,
            imagePath,
            modules,
            complete,
            identityVerified,
            complete ? "OK" : "PARTIAL",
            detail,
            capturedAtUtc);
    }

    private static bool TryEnumerateModules(
        SafeProcessHandle processHandle,
        out IntPtr[] modules,
        out int error)
    {
        modules = Array.Empty<IntPtr>();
        error = 0;
        var capacity = InitialModuleCapacity;

        for (var attempt = 0; attempt < 4; attempt++)
        {
            var buffer = new IntPtr[capacity];
            var bufferBytes = checked((uint)(buffer.Length * IntPtr.Size));

            if (!EnumProcessModulesEx(
                    processHandle,
                    buffer,
                    bufferBytes,
                    out var bytesNeeded,
                    ListModulesAll))
            {
                error = Marshal.GetLastWin32Error();
                return false;
            }

            var requiredCount = checked((int)(bytesNeeded / (uint)IntPtr.Size));
            if (requiredCount > MaximumModuleCount)
            {
                error = ErrorPartialCopy;
                return false;
            }

            if (requiredCount <= buffer.Length)
            {
                modules = buffer.Take(requiredCount).ToArray();
                return true;
            }

            capacity = Math.Min(MaximumModuleCount, Math.Max(requiredCount + 32, capacity * 2));
        }

        error = ErrorPartialCopy;
        return false;
    }

    private static string ReadProcessImagePath(SafeProcessHandle processHandle)
    {
        var buffer = new StringBuilder(MaximumPathCharacters);
        uint size = (uint)buffer.Capacity;
        return QueryFullProcessImageName(processHandle, 0, buffer, ref size)
            ? buffer.ToString()
            : string.Empty;
    }

    private static string ReadModulePath(SafeProcessHandle processHandle, IntPtr moduleHandle)
    {
        var buffer = new StringBuilder(1024);
        var length = GetModuleFileNameEx(processHandle, moduleHandle, buffer, (uint)buffer.Capacity);
        if (length == 0)
            return string.Empty;

        if (length < buffer.Capacity - 1)
            return buffer.ToString();

        buffer = new StringBuilder(MaximumPathCharacters);
        length = GetModuleFileNameEx(processHandle, moduleHandle, buffer, (uint)buffer.Capacity);
        return length == 0 ? string.Empty : buffer.ToString();
    }

    private static ProcessModuleSnapshot Empty(
        int processId,
        string status,
        string detail,
        DateTimeOffset capturedAtUtc,
        string imagePath = "",
        bool identityVerified = false) =>
        new(
            processId,
            imagePath,
            Array.Empty<ProcessModuleEntry>(),
            false,
            identityVerified,
            status,
            detail,
            capturedAtUtc);

    [StructLayout(LayoutKind.Sequential)]
    private struct ModuleInformation
    {
        public IntPtr BaseOfDll;
        public uint SizeOfImage;
        public IntPtr EntryPoint;
    }

    [DllImport("kernel32.dll", EntryPoint = "OpenProcess", SetLastError = true)]
    private static extern SafeProcessHandle OpenProcess(
        uint desiredAccess,
        [MarshalAs(UnmanagedType.Bool)] bool inheritHandle,
        uint processId);

    [DllImport("kernel32.dll", EntryPoint = "QueryFullProcessImageNameW", CharSet = CharSet.Unicode, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool QueryFullProcessImageName(
        SafeProcessHandle processHandle,
        uint flags,
        StringBuilder executableName,
        ref uint size);

    [DllImport("psapi.dll", EntryPoint = "EnumProcessModulesEx", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool EnumProcessModulesEx(
        SafeProcessHandle processHandle,
        [Out] IntPtr[] moduleHandles,
        uint bytes,
        out uint bytesNeeded,
        uint filterFlag);

    [DllImport("psapi.dll", EntryPoint = "GetModuleFileNameExW", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern uint GetModuleFileNameEx(
        SafeProcessHandle processHandle,
        IntPtr moduleHandle,
        StringBuilder fileName,
        uint size);

    [DllImport("psapi.dll", EntryPoint = "GetModuleInformation", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool GetModuleInformation(
        SafeProcessHandle processHandle,
        IntPtr moduleHandle,
        out ModuleInformation moduleInformation,
        uint size);
}
