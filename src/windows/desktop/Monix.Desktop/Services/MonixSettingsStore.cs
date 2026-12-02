using System.IO;
using System.Security;
using System.Text;
using System.Text.Json;
using Monix.Desktop.Controls;

namespace Monix.Desktop.Services;

public sealed record MonixSettings(
    int CpuWarningThreshold = 90,
    int GpuWarningThreshold = 90,
    int RamWarningThreshold = 90,
    int TemperatureWarningThreshold = 80,
    bool StartWithWindows = false,
    bool MinimizeOnStart = false,
    bool KeepInBackground = false,
    string Theme = "Gridline86",
    int ThemePreferenceVersion = 1,
    bool SoundEnabled = true,
    int SoundVolumePercent = 28,
    bool MechanicalAmbienceEnabled = false,
    string RetroShaderPreset = RetroShaderCatalog.DefaultPreset,
    int RetroShaderIntensity = 72);

public static class MonixSettingsStore
{
    private static readonly object Sync = new();
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = true
    };

    public static string SettingsPath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "North Assembly",
        "Monix",
        "settings.json");

    public static MonixSettings Load()
    {
        try
        {
            if (!File.Exists(SettingsPath))
                return new MonixSettings();

            var json = File.ReadAllText(SettingsPath, Encoding.UTF8);
            var loaded = JsonSerializer.Deserialize<MonixSettings>(json) ?? new MonixSettings();

            // Settings written before the flat CRT surface did not carry a theme preference version.
            // Migrate those profiles to the Classic CRT once; subsequent explicit theme choices persist.
            var themePreferenceVersion = 0;
            using (var document = JsonDocument.Parse(json))
            {
                if (document.RootElement.ValueKind == JsonValueKind.Object &&
                    document.RootElement.TryGetProperty(nameof(MonixSettings.ThemePreferenceVersion), out var versionElement) &&
                    versionElement.TryGetInt32(out var parsedVersion))
                {
                    themePreferenceVersion = parsedVersion;
                }
            }

            using (var soundDocument = JsonDocument.Parse(json))
            {
                if (soundDocument.RootElement.ValueKind == JsonValueKind.Object)
                {
                    loaded = loaded with
                    {
                        SoundEnabled = soundDocument.RootElement.TryGetProperty(nameof(MonixSettings.SoundEnabled), out _)
                            ? loaded.SoundEnabled
                            : true,
                        SoundVolumePercent = soundDocument.RootElement.TryGetProperty(nameof(MonixSettings.SoundVolumePercent), out _)
                            ? loaded.SoundVolumePercent
                            : 28,
                        MechanicalAmbienceEnabled = soundDocument.RootElement.TryGetProperty(nameof(MonixSettings.MechanicalAmbienceEnabled), out _)
                            ? loaded.MechanicalAmbienceEnabled
                            : false
                    };
                }
            }
            if (themePreferenceVersion < 1)
            {
                loaded = loaded with { Theme = "CrtClassic", ThemePreferenceVersion = 1 };
                var migrated = Normalize(loaded);
                Save(migrated);
                return migrated;
            }

            return Normalize(loaded);
        }
        catch (IOException)
        {
            return new MonixSettings();
        }
        catch (UnauthorizedAccessException)
        {
            return new MonixSettings();
        }
        catch (SecurityException)
        {
            return new MonixSettings();
        }
        catch (JsonException)
        {
            return new MonixSettings();
        }
    }

    public static bool Save(MonixSettings settings)
    {
        ArgumentNullException.ThrowIfNull(settings);

        var settingsPath = SettingsPath;
        var directory = Path.GetDirectoryName(settingsPath);
        if (string.IsNullOrWhiteSpace(directory))
            return false;

        var temporaryPath = settingsPath + "." + Guid.NewGuid().ToString("N") + ".tmp";
        lock (Sync)
        {
            try
            {
                Directory.CreateDirectory(directory);
                var json = JsonSerializer.Serialize(Normalize(settings), JsonOptions);
                var bytes = new UTF8Encoding(encoderShouldEmitUTF8Identifier: false).GetBytes(json);

                using (var stream = new FileStream(
                           temporaryPath,
                           FileMode.CreateNew,
                           FileAccess.Write,
                           FileShare.None,
                           bufferSize: 4096,
                           FileOptions.WriteThrough))
                {
                    stream.Write(bytes);
                    stream.Flush(flushToDisk: true);
                }

                File.Move(temporaryPath, settingsPath, overwrite: true);
                return true;
            }
            catch (IOException)
            {
                TryDeleteTemporaryFile(temporaryPath);
                return false;
            }
            catch (UnauthorizedAccessException)
            {
                TryDeleteTemporaryFile(temporaryPath);
                return false;
            }
            catch (SecurityException)
            {
                TryDeleteTemporaryFile(temporaryPath);
                return false;
            }
            catch (JsonException)
            {
                TryDeleteTemporaryFile(temporaryPath);
                return false;
            }
            catch (NotSupportedException)
            {
                TryDeleteTemporaryFile(temporaryPath);
                return false;
            }
        }
    }

    private static MonixSettings Normalize(MonixSettings settings) => new(
        Math.Clamp(settings.CpuWarningThreshold, 1, 100),
        Math.Clamp(settings.GpuWarningThreshold, 1, 100),
        Math.Clamp(settings.RamWarningThreshold, 1, 100),
        Math.Clamp(settings.TemperatureWarningThreshold, 1, 120),
        settings.StartWithWindows,
        settings.MinimizeOnStart,
        settings.KeepInBackground,
        string.Equals(settings.Theme, "CrtClassic", StringComparison.OrdinalIgnoreCase)
            ? "CrtClassic"
            : string.Equals(settings.Theme, "Gridline86", StringComparison.OrdinalIgnoreCase)
                ? "Gridline86"
                : "VectorScope",
        1,
        settings.SoundEnabled,
        Math.Clamp(settings.SoundVolumePercent, 0, 100),
        settings.MechanicalAmbienceEnabled,
        RetroShaderCatalog.Normalize(settings.RetroShaderPreset),
        Math.Clamp(settings.RetroShaderIntensity, 0, 100));

    private static void TryDeleteTemporaryFile(string path)
    {
        try
        {
            if (File.Exists(path))
                File.Delete(path);
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
        catch (SecurityException)
        {
        }
    }
}
