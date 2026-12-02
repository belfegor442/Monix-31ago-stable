using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Effects;

namespace Monix.Desktop.Controls;

/// <summary>
/// Applies a screen-coordinate-aware optical bend to a TextBlock's glyph
/// surface only. The effect never receives panel, graph or background pixels.
/// </summary>
public sealed class CrtTextWarpEffect : ShaderEffect
{
    private static readonly PixelShader TextShader = new()
    {
        UriSource = new Uri("/Monix;component/Assets/Shaders/CrtTextWarp.ps", UriKind.Relative)
    };

    public static readonly DependencyProperty InputProperty =
        RegisterPixelShaderSamplerProperty(nameof(Input), typeof(CrtTextWarpEffect), 0);

    public static readonly DependencyProperty WarpPixelsProperty =
        DependencyProperty.Register(nameof(WarpPixels), typeof(double), typeof(CrtTextWarpEffect),
            new UIPropertyMetadata(2.5d, PixelShaderConstantCallback(0)));

    public static readonly DependencyProperty ShearPixelsProperty =
        DependencyProperty.Register(nameof(ShearPixels), typeof(double), typeof(CrtTextWarpEffect),
            new UIPropertyMetadata(0.75d, PixelShaderConstantCallback(1)));

    public static readonly DependencyProperty ScreenOriginXProperty =
        DependencyProperty.Register(nameof(ScreenOriginX), typeof(double), typeof(CrtTextWarpEffect),
            new UIPropertyMetadata(0d, PixelShaderConstantCallback(2)));

    public static readonly DependencyProperty ElementWidthProperty =
        DependencyProperty.Register(nameof(ElementWidth), typeof(double), typeof(CrtTextWarpEffect),
            new UIPropertyMetadata(1d, PixelShaderConstantCallback(3)));

    public static readonly DependencyProperty SurfaceWidthProperty =
        DependencyProperty.Register(nameof(SurfaceWidth), typeof(double), typeof(CrtTextWarpEffect),
            new UIPropertyMetadata(1d, PixelShaderConstantCallback(4)));

    public static readonly DependencyProperty ElementHeightProperty =
        DependencyProperty.Register(nameof(ElementHeight), typeof(double), typeof(CrtTextWarpEffect),
            new UIPropertyMetadata(1d, PixelShaderConstantCallback(5)));

    public Brush Input
    {
        get => (Brush)GetValue(InputProperty);
        set => SetValue(InputProperty, value);
    }

    public double WarpPixels
    {
        get => (double)GetValue(WarpPixelsProperty);
        set => SetValue(WarpPixelsProperty, value);
    }

    public double ShearPixels
    {
        get => (double)GetValue(ShearPixelsProperty);
        set => SetValue(ShearPixelsProperty, value);
    }

    public double ScreenOriginX
    {
        get => (double)GetValue(ScreenOriginXProperty);
        set => SetValue(ScreenOriginXProperty, value);
    }

    public double ElementWidth
    {
        get => (double)GetValue(ElementWidthProperty);
        set => SetValue(ElementWidthProperty, value);
    }

    public double SurfaceWidth
    {
        get => (double)GetValue(SurfaceWidthProperty);
        set => SetValue(SurfaceWidthProperty, value);
    }

    public double ElementHeight
    {
        get => (double)GetValue(ElementHeightProperty);
        set => SetValue(ElementHeightProperty, value);
    }

    public CrtTextWarpEffect()
    {
        PixelShader = TextShader;
        UpdateShaderValue(InputProperty);
        UpdateShaderValue(WarpPixelsProperty);
        UpdateShaderValue(ShearPixelsProperty);
        UpdateShaderValue(ScreenOriginXProperty);
        UpdateShaderValue(ElementWidthProperty);
        UpdateShaderValue(SurfaceWidthProperty);
        UpdateShaderValue(ElementHeightProperty);
    }
}
