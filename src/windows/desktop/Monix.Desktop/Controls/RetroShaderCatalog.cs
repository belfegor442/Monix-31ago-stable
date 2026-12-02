namespace Monix.Desktop.Controls;

public sealed record RetroShaderPresetDefinition(
    string Key,
    string DisplayName,
    int ShaderId,
    string Description);

/// <summary>
/// Presets supported by the native WPF pixel shader. These are deliberately
/// independent of RetroArch .slangp/.glslp presets, which use another renderer.
/// </summary>
public static class RetroShaderCatalog
{
    public const string DefaultPreset = "Green";

    public static IReadOnlyList<RetroShaderPresetDefinition> Presets { get; } =
    [
        new("Off", "OFF / CLEAN", 0, "No display shader; original WPF colours and raster."),
        new("Green", "GREEN PHOSPHOR", 1, "Monochrome green phosphor, scanlines and restrained bloom."),
        new("Amber", "AMBER PHOSPHOR", 2, "Monochrome amber phosphor terminal with soft raster lines."),
        new("Aperture", "RGB APERTURE GRILLE", 3, "Colour CRT with vertical RGB phosphor triads."),
        new("Composite", "NTSC COMPOSITE", 4, "Subtle chroma bleed and analogue composite softness."),
        new("VGA", "VGA / DOS 80S", 5, "Sharper computer display with restrained DAC colour quantization."),
        new("Arcade", "ARCADE CRT", 6, "Curved arcade tube, stronger scanlines, mask and phosphor glow."),
        new("PVM", "PVM / BROADCAST", 7, "Clean professional monitor with fine scanlines and light mask.")
    ];

    public static string Normalize(string? key) =>
        Presets.FirstOrDefault(preset =>
            string.Equals(preset.Key, key, StringComparison.OrdinalIgnoreCase))?.Key
        ?? DefaultPreset;

    public static RetroShaderPresetDefinition Get(string? key)
    {
        var normalized = Normalize(key);
        return Presets.First(preset =>
            string.Equals(preset.Key, normalized, StringComparison.Ordinal));
    }

    public static bool IsValid(string? key) =>
        Presets.Any(preset =>
            string.Equals(preset.Key, key, StringComparison.OrdinalIgnoreCase));
}
