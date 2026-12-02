using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;

namespace Monix.Desktop.Services.Detection;

internal static class WindowsFileIntegrity
{
    private static readonly Guid GenericVerifyV2 = new("00AAC56B-CD44-11D0-8CC2-00C04FC295EE");

    public static string ComputeSha256(string path)
    {
        using var stream = new FileStream(
            path,
            FileMode.Open,
            FileAccess.Read,
            FileShare.ReadWrite | FileShare.Delete,
            128 * 1024,
            FileOptions.SequentialScan);
        return Convert.ToHexString(SHA256.HashData(stream));
    }

    public static (string Status, string Publisher) VerifyAuthenticode(string path)
    {
        string publisher;
        try
        {
            using var certificate = X509CertificateLoader.LoadCertificateFromFile(path);
            publisher = certificate.Subject;
        }
        catch (CryptographicException)
        {
            publisher = "N/D";
        }
        catch (IOException)
        {
            publisher = "N/D";
        }
        catch (UnauthorizedAccessException)
        {
            publisher = "N/D";
        }

        IntPtr pathPointer = IntPtr.Zero;
        IntPtr fileInfoPointer = IntPtr.Zero;
        try
        {
            pathPointer = Marshal.StringToHGlobalUni(path);
            var fileInfo = new WinTrustFileInfo
            {
                Size = (uint)Marshal.SizeOf<WinTrustFileInfo>(),
                FilePath = pathPointer,
                FileHandle = IntPtr.Zero,
                KnownSubject = IntPtr.Zero
            };

            fileInfoPointer = Marshal.AllocHGlobal(Marshal.SizeOf<WinTrustFileInfo>());
            Marshal.StructureToPtr(fileInfo, fileInfoPointer, false);

            var data = new WinTrustData
            {
                Size = (uint)Marshal.SizeOf<WinTrustData>(),
                UiChoice = 2,
                RevocationChecks = 0,
                UnionChoice = 1,
                FileInfo = fileInfoPointer,
                StateAction = 1,
                ProviderFlags = 0x00001000,
                UiContext = 0
            };

            var action = GenericVerifyV2;
            var status = WinVerifyTrust(IntPtr.Zero, ref action, ref data);
            data.StateAction = 2;
            _ = WinVerifyTrust(IntPtr.Zero, ref action, ref data);

            if (status == 0)
                return ("VALID", publisher);

            return status == unchecked((int)0x800B0100)
                ? ("UNVERIFIED_NO_EMBEDDED_SIGNATURE_CATALOG_NOT_CHECKED", publisher)
                : ($"INVALID 0x{unchecked((uint)status):X8}", publisher);
        }
        catch (DllNotFoundException)
        {
            return ("UNAVAILABLE", publisher);
        }
        catch (EntryPointNotFoundException)
        {
            return ("UNAVAILABLE", publisher);
        }
        catch (MarshalDirectiveException)
        {
            return ("UNAVAILABLE", publisher);
        }
        finally
        {
            if (fileInfoPointer != IntPtr.Zero)
                Marshal.FreeHGlobal(fileInfoPointer);
            if (pathPointer != IntPtr.Zero)
                Marshal.FreeHGlobal(pathPointer);
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct WinTrustFileInfo
    {
        public uint Size;
        public IntPtr FilePath;
        public IntPtr FileHandle;
        public IntPtr KnownSubject;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct WinTrustData
    {
        public uint Size;
        public IntPtr PolicyCallbackData;
        public IntPtr SipClientData;
        public uint UiChoice;
        public uint RevocationChecks;
        public uint UnionChoice;
        public IntPtr FileInfo;
        public uint StateAction;
        public IntPtr StateData;
        public IntPtr UrlReference;
        public uint ProviderFlags;
        public uint UiContext;
        public IntPtr SignatureSettings;
    }

    [DllImport("wintrust.dll", ExactSpelling = true, PreserveSig = true)]
    private static extern int WinVerifyTrust(
        IntPtr windowHandle,
        ref Guid action,
        ref WinTrustData trustData);
}