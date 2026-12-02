using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Effects;

namespace Monix.Desktop.Controls;

/// <summary>
/// Applies a restrained CRT optical model to the complete screen surface.
/// The shader performs barrel mapping, monochrome raster shading, phosphor bloom and edge falloff.
/// </summary>
public sealed class CrtGlassEffect : ShaderEffect
{
    private static readonly PixelShader GlassShader = new()
    {
        UriSource = new Uri("/Monix;component/Assets/Shaders/CrtGlass.ps", UriKind.Relative)
    };

    public static readonly DependencyProperty InputProperty =
        RegisterPixelShaderSamplerProperty(nameof(Input), typeof(CrtGlassEffect), 0);

    public static readonly DependencyProperty CurvatureProperty =
        DependencyProperty.Register(
            nameof(Curvature), typeof(double), typeof(CrtGlassEffect),
            // Keep the screen geometry flat. Text-only curvature is handled
            // by CrtTextWarpEffect on TextBlock instances.
            new UIPropertyMetadata(0.0d, PixelShaderConstantCallback(0)));

    public static readonly DependencyProperty VignetteStrengthProperty =
        DependencyProperty.Register(
            nameof(VignetteStrength), typeof(double), typeof(CrtGlassEffect),
            new UIPropertyMetadata(0.12d, PixelShaderConstantCallback(1)));

    public static readonly DependencyProperty ScanlineStrengthProperty =
        DependencyProperty.Register(
            nameof(ScanlineStrength), typeof(double), typeof(CrtGlassEffect),
            new UIPropertyMetadata(0.10d, PixelShaderConstantCallback(2)));

    public static readonly DependencyProperty ScanlineCountProperty =
        DependencyProperty.Register(
            nameof(ScanlineCount), typeof(double), typeof(CrtGlassEffect),
            new UIPropertyMetadata(480d, PixelShaderConstantCallback(3)));

    public static readonly DependencyProperty PhosphorBloomProperty =
        DependencyProperty.Register(
            nameof(PhosphorBloom), typeof(double), typeof(CrtGlassEffect),
            new UIPropertyMetadata(0.10d, PixelShaderConstantCallback(4)));

    public Brush Input
    {
        get => (Brush)GetValue(InputProperty);
        set => SetValue(InputProperty, value);
    }

    public double Curvature
    {
        get => (double)GetValue(CurvatureProperty);
        set => SetValue(CurvatureProperty, value);
    }

    public double VignetteStrength
    {
        get => (double)GetValue(VignetteStrengthProperty);
        set => SetValue(VignetteStrengthProperty, value);
    }

    public double ScanlineStrength
    {
        get => (double)GetValue(ScanlineStrengthProperty);
        set => SetValue(ScanlineStrengthProperty, value);
    }

    public double ScanlineCount
    {
        get => (double)GetValue(ScanlineCountProperty);
        set => SetValue(ScanlineCountProperty, value);
    }

    public double PhosphorBloom
    {
        get => (double)GetValue(PhosphorBloomProperty);
        set => SetValue(PhosphorBloomProperty, value);
    }

    public CrtGlassEffect()
    {
        PixelShader = GlassShader;
        UpdateShaderValue(InputProperty);
        UpdateShaderValue(CurvatureProperty);
        UpdateShaderValue(VignetteStrengthProperty);
        UpdateShaderValue(ScanlineStrengthProperty);
        UpdateShaderValue(ScanlineCountProperty);
        UpdateShaderValue(PhosphorBloomProperty);
    }
}