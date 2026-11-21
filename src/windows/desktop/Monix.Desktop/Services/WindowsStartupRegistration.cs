using System.IO;
using Microsoft.Win32;

namespace Monix.Desktop.Services;

public static class WindowsStartupRegistration
{
    private const string RunKeyPath = @"Software\Microsoft\Windows\CurrentVersion\Run";
    private const string ValueName = "Monix";

    public static bool IsEnabled()
    {
        var executablePath = Environment.ProcessPath;
        if (string.IsNullOrWhiteSpace(executablePath))
            return false;

        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(RunKeyPath, writable: false);
            var registeredCommand = key?.GetValue(ValueName) as string;
            return string.Equals(
                registeredCommand,
                BuildCommand(executablePath),
                StringComparison.OrdinalIgnoreCase);
        }
        catch (UnauthorizedAccessException)
        {
            return false;
        }
        catch (System.Security.SecurityException)
        {
            return false;
        }
    }

    public static bool TrySetEnabled(bool enabled, out string error)
    {
        try
        {
            if (!enabled)
            {
                using var existingKey = Registry.CurrentUser.OpenSubKey(RunKeyPath, writable: true);
                existingKey?.DeleteValue(ValueName, throwOnMissingValue: false);
                error = string.Empty;
                return true;
            }

            var executablePath = Environment.ProcessPath;
            if (executablePath is null || executablePath.Length == 0 || !File.Exists(executablePath))
            {
                error = "No se pudo localizar el ejecutable actual de Monix.";
                return false;
            }

            using var key = Registry.CurrentUser.CreateSubKey(RunKeyPath, writable: true);
            if (key is null)
            {
                error = "Windows no permitió abrir la clave de inicio del usuario.";
                return false;
            }

            key.SetValue(ValueName, BuildCommand(executablePath), RegistryValueKind.String);
            key.Flush();
            error = string.Empty;
            return true;
        }
        catch (UnauthorizedAccessException ex)
        {
            error = ex.Message;
            return false;
        }
        catch (System.Security.SecurityException ex)
        {
            error = ex.Message;
            return false;
        }
        catch (IOException ex)
        {
            error = ex.Message;
            return false;
        }
    }

    private static string BuildCommand(string executablePath) =>
        "\"" + executablePath + "\"";
}
