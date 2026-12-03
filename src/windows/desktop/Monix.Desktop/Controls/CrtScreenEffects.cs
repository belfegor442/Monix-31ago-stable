using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Effects;

namespace Monix.Desktop.Controls;

/// <summary>
/// Adds restrained glass reflections and attaches a configurable retro shader
/// to the complete parent surface. It never captures input or changes layout.
/// </summary>
public sealed class CrtScreenEffects : FrameworkElement
{
    private static readonly Brush GlassReflection = CreateGlassReflectionBrush();
    private UIElement? _effectTarget;
    private Effect? _previousEffect;
    private RetroDisplayEffect? _retroEffect;

    public static readonly DependencyProperty PhosphorColorProperty =
        DependencyProperty.Register(
            nameof(PhosphorColor),
            typeof(Color),
            typeof(CrtScreenEffects),
            new FrameworkPropertyMetadata(
                Color.FromRgb(0x91, 0xFF, 0x78),
                FrameworkPropertyMetadataOptions.AffectsRender,
                OnShaderConfigurationChanged));

    public static readonly DependencyProperty ShaderPresetProperty =
        DependencyProperty.Register(
            nameof(ShaderPreset),
            typeof(string),
            typeof(CrtScreenEffects),
            new FrameworkPropertyMetadata(
                RetroShaderCatalog.DefaultPreset,
                OnShaderConfigurationChanged));

    public static readonly DependencyProperty ShaderIntensityProperty =
        DependencyProperty.Register(
            nameof(ShaderIntensity),
            typeof(double),
            typeof(CrtScreenEffects),
            new FrameworkPropertyMetadata(
                72d,
                OnShaderConfigurationChanged,
                CoerceShaderIntensity));

    public Color PhosphorColor
    {
        get => (Color)GetValue(PhosphorColorProperty);
        set => SetValue(PhosphorColorProperty, value);
    }

    public string ShaderPreset
    {
        get => (string)GetValue(ShaderPresetProperty);
        set => SetValue(ShaderPresetProperty, value);
    }

    public double ShaderIntensity
    {
        get => (double)GetValue(ShaderIntensityProperty);
        set => SetValue(ShaderIntensityProperty, value);
    }

    public CrtScreenEffects()
    {
        IsHitTestVisible = false;
        Focusable = false;
        SnapsToDevicePixels = true;
        Loaded += OnLoaded;
        Unloaded += OnUnloaded;
        SizeChanged += OnSizeChanged;
    }

    private static void OnShaderConfigurationChanged(
        DependencyObject dependencyObject,
        DependencyPropertyChangedEventArgs eventArgs)
    {
        if (dependencyObject is CrtScreenEffects effects)
            effects.UpdateShader();
    }

    private static object CoerceShaderIntensity(DependencyObject dependencyObject, object baseValue) =>
        Math.Clamp((double)baseValue, 0d, 100d);

    private void OnLoaded(object sender, RoutedEventArgs e)
    {
        if (_effectTarget is null && VisualTreeHelper.GetParent(this) is UIElement target)
        {
            _previousEffect = target.Effect;
            if (_previousEffect is null)
            {
                _retroEffect = new RetroDisplayEffect();
                _effectTarget = target;
                target.Effect = _retroEffect;
                UpdateShader();
                target.InvalidateVisual();
            }
        }

        InvalidateVisual();
    }

    private void OnSizeChanged(object sender, SizeChangedEventArgs e) => UpdateShader();

    private void UpdateShader()
    {
        var effectTarget = _effectTarget;
        if (_retroEffect is null || effectTarget is null)
            return;

        // WPF layout dimensions are device-independent pixels (DIP), while the
        // shader samples the rasterized effect input in physical pixels. Passing
        // DIP dimensions here makes texel offsets and bloom radii too large on
        // high-DPI displays (e.g. 1.5x at 144 DPI).
        var widthDip = ActualWidth > 1 ? ActualWidth : effectTarget.RenderSize.Width;
        var heightDip = ActualHeight > 1 ? ActualHeight : effectTarget.RenderSize.Height;
        var dpi = VisualTreeHelper.GetDpi(effectTarget);
        var pixelWidth = Math.Max(1d, Math.Ceiling(widthDip * dpi.DpiScaleX));
        var pixelHeight = Math.Max(1d, Math.Ceiling(heightDip * dpi.DpiScaleY));

        _retroEffect.Configure(
            ShaderPreset,
            ShaderIntensity,
            PhosphorColor,
            pixelWidth,
            pixelHeight);

        effectTarget.InvalidateVisual();
    }

    private void OnUnloaded(object sender, RoutedEventArgs e)
    {
        if (_effectTarget is not null && ReferenceEquals(_effectTarget.Effect, _retroEffect))
        {
            _effectTarget.Effect = _previousEffect;
            _effectTarget.InvalidateVisual();
        }

        _effectTarget = null;
        _previousEffect = null;
        _retroEffect = null;
    }

    protected override void OnRender(DrawingContext drawingContext)
    {
        base.OnRender(drawingContext);

        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 2 || height < 2)
            return;

        // A broad, soft reflection near the top-left edge imitates room light
        // on convex glass without washing out the phosphor image.
        var reflection = new StreamGeometry();
        using (var context = reflection.Open())
        {
            context.BeginFigure(new Point(0.015 * width, 0.012 * height), true, true);
            context.BezierTo(
                new Point(0.17 * width, 0.015 * height),
                new Point(0.35 * width, 0.075 * height),
                new Point(0.47 * width, 0.225 * height),
                true,
                true);
            context.BezierTo(
                new Point(0.34 * width, 0.145 * height),
                new Point(0.17 * width, 0.085 * height),
                new Point(0.015 * width, 0.075 * height),
                true,
                true);
        }
        reflection.Freeze();
        drawingContext.DrawGeometry(GlassReflection, null, reflection);

        // Narrow edge glint: barely visible unless the surrounding surface is dark.
        var glintColor = Color.FromArgb(0x0B, 0xE8, 0xF5, 0xE9);
        var glint = new Pen(new SolidColorBrush(glintColor), 0.75);
        glint.Freeze();
        drawingContext.DrawLine(glint, new Point(9, 1.5), new Point(Math.Max(9, width - 18), 1.5));
    }

    private static Brush CreateGlassReflectionBrush()
    {
        var brush = new LinearGradientBrush
        {
            StartPoint = new Point(0, 0),
            EndPoint = new Point(0.82, 0.68),
            MappingMode = BrushMappingMode.RelativeToBoundingBox
        };
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x09, 0xE8, 0xFF, 0xEF), 0));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x05, 0xD5, 0xF4, 0xE1), 0.34));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x01, 0xE8, 0xFF, 0xF0), 0.72));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0xFF, 0xFF, 0xFF), 1));
        brush.Freeze();
        return brush;
    }
}
