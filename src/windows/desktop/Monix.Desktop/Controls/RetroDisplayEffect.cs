using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Effects;

namespace Monix.Desktop.Controls;

/// <summary>
/// Single-pass WPF CRT display shader. Time is animated by WPF so temporal
/// beam/flicker components remain active even when the UI data is static.
/// True frame-history phosphor persistence requires a multi-target renderer;
/// this pass models the phosphor's spatial decay without claiming frame feedback.
/// </summary>
public sealed class RetroDisplayEffect : ShaderEffect
{
    private static readonly PixelShader RetroShader = new()
    {
        UriSource = new Uri("/Monix;component/Assets/Shaders/RetroDisplay.ps", UriKind.Relative)
    };

    public static readonly DependencyProperty InputProperty =
        RegisterPixelShaderSamplerProperty(nameof(Input), typeof(RetroDisplayEffect), 0);

    public static readonly DependencyProperty PresetIdProperty =
        DependencyProperty.Register(nameof(PresetId), typeof(double), typeof(RetroDisplayEffect),
            new UIPropertyMetadata(1d, PixelShaderConstantCallback(0)));

    public static readonly DependencyProperty IntensityProperty =
        DependencyProperty.Register(nameof(Intensity), typeof(double), typeof(RetroDisplayEffect),
            new UIPropertyMetadata(0.72d, PixelShaderConstantCallback(1)));

    public static readonly DependencyProperty ScanlineCountProperty =
        DependencyProperty.Register(nameof(ScanlineCount), typeof(double), typeof(RetroDisplayEffect),
            new UIPropertyMetadata(480d, PixelShaderConstantCallback(2)));

    public static readonly DependencyProperty SurfaceWidthProperty =
        DependencyProperty.Register(nameof(SurfaceWidth), typeof(double), typeof(RetroDisplayEffect),
            new UIPropertyMetadata(1672d, PixelShaderConstantCallback(3)));

    public static readonly DependencyProperty SurfaceHeightProperty =
        DependencyProperty.Register(nameof(SurfaceHeight), typeof(double), typeof(RetroDisplayEffect),
            new UIPropertyMetadata(941d, PixelShaderConstantCallback(4)));

    public static readonly DependencyProperty PhosphorColorProperty =
        DependencyProperty.Register(nameof(PhosphorColor), typeof(Color), typeof(RetroDisplayEffect),
            new UIPropertyMetadata(Color.FromRgb(0x91, 0xFF, 0x78), PixelShaderConstantCallback(5)));

    public static readonly DependencyProperty TimeSecondsProperty =
        DependencyProperty.Register(nameof(TimeSeconds), typeof(double), typeof(RetroDisplayEffect),
            new UIPropertyMetadata(0d, PixelShaderConstantCallback(6)));

    public Brush Input
    {
        get => (Brush)GetValue(InputProperty);
        set => SetValue(InputProperty, value);
    }

    public double PresetId
    {
        get => (double)GetValue(PresetIdProperty);
        set => SetValue(PresetIdProperty, value);
    }

    public double Intensity
    {
        get => (double)GetValue(IntensityProperty);
        set => SetValue(IntensityProperty, value);
    }

    public double ScanlineCount
    {
        get => (double)GetValue(ScanlineCountProperty);
        set => SetValue(ScanlineCountProperty, value);
    }

    public double SurfaceWidth
    {
        get => (double)GetValue(SurfaceWidthProperty);
        set => SetValue(SurfaceWidthProperty, value);
    }

    public double SurfaceHeight
    {
        get => (double)GetValue(SurfaceHeightProperty);
        set => SetValue(SurfaceHeightProperty, value);
    }

    public Color PhosphorColor
    {
        get => (Color)GetValue(PhosphorColorProperty);
        set => SetValue(PhosphorColorProperty, value);
    }

    public double TimeSeconds
    {
        get => (double)GetValue(TimeSecondsProperty);
        set => SetValue(TimeSecondsProperty, value);
    }

    public RetroDisplayEffect()
    {
        PixelShader = RetroShader;
        UpdateShaderValue(InputProperty);
        UpdateShaderValue(PresetIdProperty);
        UpdateShaderValue(IntensityProperty);
        UpdateShaderValue(ScanlineCountProperty);
        UpdateShaderValue(SurfaceWidthProperty);
        UpdateShaderValue(SurfaceHeightProperty);
        UpdateShaderValue(PhosphorColorProperty);
        UpdateShaderValue(TimeSecondsProperty);

        // A 24-hour linear clock avoids discontinuities during normal sessions.
        // WPF's animation clock invalidates the effect as the value changes.
        BeginAnimation(TimeSecondsProperty, new DoubleAnimation
        {
            From = 0d,
            To = 86400d,
            Duration = TimeSpan.FromDays(1),
            RepeatBehavior = RepeatBehavior.Forever
        });
    }

    public void Configure(
        string? presetKey,
        double intensityPercent,
        Color phosphorColor,
        double surfaceWidth,
        double surfaceHeight)
    {
        var preset = RetroShaderCatalog.Get(presetKey);
        PresetId = preset.ShaderId;
        Intensity = Math.Clamp(intensityPercent, 0d, 100d) / 100d;
        PhosphorColor = phosphorColor;
        SurfaceWidth = Math.Max(1d, surfaceWidth);
        SurfaceHeight = Math.Max(1d, surfaceHeight);
        ScanlineCount = Math.Clamp(Math.Round(SurfaceHeight * 0.51d), 240d, 1200d);
    }
}
