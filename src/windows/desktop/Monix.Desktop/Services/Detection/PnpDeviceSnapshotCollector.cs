using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;

namespace Monix.Desktop.Services.Detection;

public sealed record PnpDeviceEntry(
    string InstanceId,
    string Description,
    string FriendlyName,
    string Manufacturer,
    string ClassName,
    string ClassGuid,
    string DriverKey,
    string Service,
    string Location,
    IReadOnlyList<string> HardwareIds,
    uint? DevNodeStatus,
    uint? ProblemCode)
{
    public bool? IsStarted =>
        DevNodeStatus.HasValue ? (DevNodeStatus.Value & DevNodeStarted) != 0 : null;

    public bool? HasProblem =>
        DevNodeStatus.HasValue ? (DevNodeStatus.Value & DevNodeHasProblem) != 0 : null;

    private const uint DevNodeStarted = 0x00000008;
    private const uint DevNodeHasProblem = 0x00000400;
}

public sealed record PnpDeviceSnapshot(
    DateTimeOffset CapturedAtUtc,
    IReadOnlyList<PnpDeviceEntry> Devices,
    string Source,
    int DevicesWithProblem,
    int DevicesWithoutStatus);

/// <summary>
/// Read-only Plug and Play inventory built directly on SetupAPI and
/// Configuration Manager. No device is opened for I/O and no configuration
/// is changed.
/// </summary>
public static class PnpDeviceSnapshotCollector
{
    private const uint DigcfPresent = 0x00000002;
    private const uint DigcfAllClasses = 0x00000004;
    private const int ErrorNoMoreItems = 259;
    private const int ErrorInsufficientBuffer = 122;
    private const int ErrorInvalidData = 13;
    private const int ErrorNotFound = 2;
    private const uint MaxPropertyBytes = 1024 * 1024;
    private static readonly IntPtr InvalidHandle = new(-1);

    // SPDRP_* property identifiers from cfg.h.
    private const uint SpdrpDeviceDescription = 0x00000000;
    private const uint SpdrpHardwareId = 0x00000001;
    private const uint SpdrpService = 0x00000004;
    private const uint SpdrpClass = 0x00000007;
    private const uint SpdrpClassGuid = 0x00000008;
    private const uint SpdrpDriver = 0x00000009;
    private const uint SpdrpMfg = 0x0000000B;
    private const uint SpdrpFriendlyName = 0x0000000C;
    private const uint SpdrpLocationInformation = 0x0000000D;

    public static PnpDeviceSnapshot Capture()
    {
        var capturedAtUtc = DateTimeOffset.UtcNow;
        var devices = new List<PnpDeviceEntry>();

        var deviceInfoSet = SetupDiGetClassDevs(
            IntPtr.Zero,
            null,
            IntPtr.Zero,
            DigcfPresent | DigcfAllClasses);

        if (deviceInfoSet == IntPtr.Zero || deviceInfoSet == InvalidHandle)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "SetupDiGetClassDevs failed.");

        try
        {
            for (uint index = 0; index < 100_000; index++)
            {
                var info = new SpDeviceInfoData
                {
                    Size = (uint)Marshal.SizeOf<SpDeviceInfoData>()
                };

                if (!SetupDiEnumDeviceInfo(deviceInfoSet, index, ref info))
                {
                    var error = Marshal.GetLastWin32Error();
                    if (error == ErrorNoMoreItems)
                        break;

                    throw new Win32Exception(error, $"SetupDiEnumDeviceInfo failed at index {index}.");
                }

                var instanceId = ReadInstanceId(deviceInfoSet, ref info);
                if (string.IsNullOrWhiteSpace(instanceId))
                    continue;

                var nodeStatusAvailable = CM_Get_DevNode_Status(
                    out var nodeStatus,
                    out var problemCode,
                    info.DevInst,
                    0) == 0;

                devices.Add(new PnpDeviceEntry(
                    instanceId,
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpDeviceDescription),
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpFriendlyName),
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpMfg),
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpClass),
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpClassGuid),
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpDriver),
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpService),
                    ReadStringProperty(deviceInfoSet, ref info, SpdrpLocationInformation),
                    ReadMultiStringProperty(deviceInfoSet, ref info, SpdrpHardwareId),
                    nodeStatusAvailable ? nodeStatus : null,
                    nodeStatusAvailable && problemCode > 0 ? problemCode : null));
            }
        }
        finally
        {
            _ = SetupDiDestroyDeviceInfoList(deviceInfoSet);
        }

        var ordered = devices
            .OrderBy(item => DisplayName(item), StringComparer.OrdinalIgnoreCase)
            .ThenBy(item => item.InstanceId, StringComparer.OrdinalIgnoreCase)
            .ToArray();

        return new PnpDeviceSnapshot(
            capturedAtUtc,
            ordered,
            "SetupAPI · Configuration Manager (cfgmgr32)",
            ordered.Count(item => item.HasProblem == true || item.ProblemCode.GetValueOrDefault() > 0),
            ordered.Count(item => !item.DevNodeStatus.HasValue));
    }

    public static string DisplayName(PnpDeviceEntry device)
    {
        if (!string.IsNullOrWhiteSpace(device.FriendlyName))
            return device.FriendlyName;
        if (!string.IsNullOrWhiteSpace(device.Description))
            return device.Description;
        return device.InstanceId;
    }

    private static string ReadInstanceId(IntPtr deviceInfoSet, ref SpDeviceInfoData info)
    {
        var buffer = new StringBuilder(512);
        if (SetupDiGetDeviceInstanceId(deviceInfoSet, ref info, buffer, (uint)buffer.Capacity, out var required))
            return buffer.ToString();

        var error = Marshal.GetLastWin32Error();
        if (error != ErrorInsufficientBuffer || required == 0 || required > 32_768)
            return string.Empty;

        buffer = new StringBuilder(checked((int)required));
        return SetupDiGetDeviceInstanceId(deviceInfoSet, ref info, buffer, (uint)buffer.Capacity, out _)
            ? buffer.ToString()
            : string.Empty;
    }

    private static string ReadStringProperty(IntPtr deviceInfoSet, ref SpDeviceInfoData info, uint property)
    {
        var values = ReadPropertyStrings(deviceInfoSet, ref info, property);
        return values.Count == 0 ? string.Empty : values[0];
    }

    private static IReadOnlyList<string> ReadMultiStringProperty(IntPtr deviceInfoSet, ref SpDeviceInfoData info, uint property) =>
        ReadPropertyStrings(deviceInfoSet, ref info, property);

    private static IReadOnlyList<string> ReadPropertyStrings(
        IntPtr deviceInfoSet,
        ref SpDeviceInfoData info,
        uint property)
    {
        _ = SetupDiGetDeviceRegistryProperty(
            deviceInfoSet,
            ref info,
            property,
            out var registryType,
            IntPtr.Zero,
            0,
            out var requiredBytes);

        var firstError = Marshal.GetLastWin32Error();
        if (firstError is not ErrorInsufficientBuffer || requiredBytes == 0 || requiredBytes > MaxPropertyBytes)
            return Array.Empty<string>();

        var buffer = Marshal.AllocHGlobal(checked((int)requiredBytes));
        try
        {
            if (!SetupDiGetDeviceRegistryProperty(
                    deviceInfoSet,
                    ref info,
                    property,
                    out registryType,
                    buffer,
                    requiredBytes,
                    out var actualBytes))
            {
                var error = Marshal.GetLastWin32Error();
                if (error is ErrorInvalidData or ErrorNotFound or ErrorInsufficientBuffer)
                    return Array.Empty<string>();

                return Array.Empty<string>();
            }

            if (actualBytes == 0 || registryType is not (1u or 2u or 7u))
                return Array.Empty<string>();

            var characterCount = checked((int)(actualBytes / sizeof(char)));
            var raw = Marshal.PtrToStringUni(buffer, characterCount) ?? string.Empty;
            return raw
                .Split('\0', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries)
                .Where(value => !string.IsNullOrWhiteSpace(value))
                .ToArray();
        }
        finally
        {
            Marshal.FreeHGlobal(buffer);
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct SpDeviceInfoData
    {
        public uint Size;
        public Guid ClassGuid;
        public uint DevInst;
        public IntPtr Reserved;
    }

    [DllImport("setupapi.dll", EntryPoint = "SetupDiGetClassDevsW", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr SetupDiGetClassDevs(
        IntPtr classGuid,
        string? enumerator,
        IntPtr parentWindow,
        uint flags);

    [DllImport("setupapi.dll", EntryPoint = "SetupDiEnumDeviceInfo", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetupDiEnumDeviceInfo(
        IntPtr deviceInfoSet,
        uint memberIndex,
        ref SpDeviceInfoData deviceInfoData);

    [DllImport("setupapi.dll", EntryPoint = "SetupDiGetDeviceInstanceIdW", CharSet = CharSet.Unicode, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetupDiGetDeviceInstanceId(
        IntPtr deviceInfoSet,
        ref SpDeviceInfoData deviceInfoData,
        StringBuilder deviceInstanceId,
        uint deviceInstanceIdSize,
        out uint requiredSize);

    [DllImport("setupapi.dll", EntryPoint = "SetupDiGetDeviceRegistryPropertyW", CharSet = CharSet.Unicode, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetupDiGetDeviceRegistryProperty(
        IntPtr deviceInfoSet,
        ref SpDeviceInfoData deviceInfoData,
        uint property,
        out uint propertyRegDataType,
        IntPtr propertyBuffer,
        uint propertyBufferSize,
        out uint requiredSize);

    [DllImport("setupapi.dll", EntryPoint = "SetupDiDestroyDeviceInfoList", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetupDiDestroyDeviceInfoList(IntPtr deviceInfoSet);

    [DllImport("cfgmgr32.dll", EntryPoint = "CM_Get_DevNode_Status", SetLastError = false)]
    private static extern uint CM_Get_DevNode_Status(
        out uint status,
        out uint problemNumber,
        uint devInst,
        uint flags);
}
