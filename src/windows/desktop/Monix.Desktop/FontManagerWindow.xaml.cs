using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Windows;
using System.Windows.Input;
using System.Windows.Media;
using Monix.Desktop.Services.Audio;

namespace Monix.Desktop;

public sealed record FontPresetOption(int Index, string DisplayName, string ResourceUri)
{
    private const string PackPrefix = "pack://application:,,,";

    public string IndexText => (Index + 1).ToString("00", System.Globalization.CultureInfo.InvariantCulture);
    public FontFamily Typeface { get; } = LoadTypeface(ResourceUri);
    public string FamilyName => Typeface.FamilyNames.Values.FirstOrDefault() ?? DisplayName;

    public static FontFamily LoadTypeface(string resourceUri)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(resourceUri);
        if (!resourceUri.StartsWith(PackPrefix, StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("The Monix font resource URI is invalid.", nameof(resourceUri));

        var relativeFamilyName = resourceUri[PackPrefix.Length..];
        return new FontFamily(new Uri(PackPrefix + "/", UriKind.Absolute), relativeFamilyName);
    }
}

public partial class FontManagerWindow : Window, INotifyPropertyChanged
{
    private FontPresetOption? _selectedPreset;
    private double _previewFontSize = 20;
    private string _glyphCountText = "—";
    private string _glyphCoverageText = "Seleccione una fuente para inspeccionar su mapa de glifos.";
    private string _statusText = "8 tipografías embebidas · Los cambios aún no se han aplicado.";

    public FontManagerWindow(IEnumerable<FontPresetOption> presets, int selectedIndex)
    {
        ArgumentNullException.ThrowIfNull(presets);
        FontPresets = presets.OrderBy(item => item.Index).ToArray();
        if (FontPresets.Count == 0)
            throw new ArgumentException("El gestor necesita al menos una fuente.", nameof(presets));

        InitializeComponent();
        DataContext = this;
        SelectedPreset = FontPresets.FirstOrDefault(item => item.Index == selectedIndex) ?? FontPresets[0];
    }

    public event PropertyChangedEventHandler? PropertyChanged;

    public IReadOnlyList<FontPresetOption> FontPresets { get; }

    public FontPresetOption? SelectedPreset
    {
        get => _selectedPreset;
        set
        {
            if (ReferenceEquals(_selectedPreset, value))
                return;

            _selectedPreset = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(PreviewFontFamily));
            OnPropertyChanged(nameof(SelectedPresetIndex));
            RefreshFontMetadata();
        }
    }

    public FontFamily PreviewFontFamily =>
        SelectedPreset?.Typeface ?? new FontFamily("Consolas");

    public int SelectedPresetIndex => SelectedPreset?.Index ?? 0;

    public double PreviewFontSize
    {
        get => _previewFontSize;
        set
        {
            var normalized = Math.Clamp(double.IsFinite(value) ? value : 24, 12, 42);
            if (Math.Abs(_previewFontSize - normalized) < 0.01)
                return;

            _previewFontSize = normalized;
            OnPropertyChanged();
        }
    }

    public string GlyphCountText
    {
        get => _glyphCountText;
        private set => SetField(ref _glyphCountText, value);
    }

    public string GlyphCoverageText
    {
        get => _glyphCoverageText;
        private set => SetField(ref _glyphCoverageText, value);
    }

    public string StatusText
    {
        get => _statusText;
        private set => SetField(ref _statusText, value);
    }

    private void RefreshFontMetadata()
    {
        if (SelectedPreset is null)
            return;

        var glyphCount = 0;
        var hasSpanishAccents = false;
        var hasBoxDrawing = false;
        var hasBlockCharacters = false;

        try
        {
            foreach (var typeface in SelectedPreset.Typeface.GetTypefaces())
            {
                if (!typeface.TryGetGlyphTypeface(out var glyphTypeface))
                    continue;

                var map = glyphTypeface.CharacterToGlyphMap;
                glyphCount = map.Count;
                hasSpanishAccents = new[] { 'á', 'é', 'í', 'ó', 'ú', 'ñ', 'Á', 'É', 'Í', 'Ó', 'Ú', 'Ñ' }
                    .All(character => map.ContainsKey(character));
                hasBoxDrawing = map.ContainsKey('┌') && map.ContainsKey('─') && map.ContainsKey('│');
                hasBlockCharacters = map.ContainsKey('█') && map.ContainsKey('▓') && map.ContainsKey('▒');
                break;
            }
        }
        catch (InvalidOperationException)
        {
        }
        catch (ArgumentException)
        {
        }

        GlyphCountText = glyphCount > 0
            ? $"{glyphCount:N0} entradas en el mapa"
            : "Mapa no disponible";

        var coverage = new List<string>
        {
            "ASCII básico",
            hasSpanishAccents ? "Acentos españoles" : "Acentos parciales"
        };
        if (hasBoxDrawing)
            coverage.Add("Trazos de terminal");
        if (hasBlockCharacters)
            coverage.Add("Bloques CRT");

        GlyphCoverageText = string.Join(" · ", coverage);
        StatusText = $"FUENTE {SelectedPreset.Index + 1:00} / {FontPresets.Count:00}  ·  PREVISUALIZACIÓN ACTIVA";
    }

    private void ApplyButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectedPreset is null)
            return;

        if (Owner is MainWindow mainWindow)
            mainWindow.PlaySoundCue(MonixSoundCue.Success);
        DialogResult = true;
        Close();
    }

    private void CloseButton_Click(object sender, RoutedEventArgs e)
    {
        if (Owner is MainWindow mainWindow)
            mainWindow.PlaySoundCue(MonixSoundCue.Close);
        DialogResult = false;
        Close();
    }

    private void Window_OnPreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Escape)
        {
            e.Handled = true;
            CloseButton_Click(sender, new RoutedEventArgs());
            return;
        }

        if (e.Key != Key.F9 || e.IsRepeat || Keyboard.Modifiers != ModifierKeys.None)
            return;

        e.Handled = true;
        var current = SelectedPresetIndex;
        var next = (current + 1) % FontPresets.Count;
        SelectedPreset = FontPresets.First(item => item.Index == next);
        if (Owner is MainWindow mainWindow)
            mainWindow.PlaySoundCue(MonixSoundCue.Button);
    }

    private void OnPropertyChanged([CallerMemberName] string? propertyName = null) =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));

    private bool SetField(ref string field, string value, [CallerMemberName] string? propertyName = null)
    {
        if (string.Equals(field, value, StringComparison.Ordinal))
            return false;

        field = value;
        OnPropertyChanged(propertyName);
        return true;
    }
}
