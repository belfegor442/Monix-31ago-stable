using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Threading;

namespace Monix.Desktop.Controls;

/// <summary>
/// Lightweight CRT glass and phosphor treatment shared by the reference-based screens.
/// Static brushes are frozen once and the moving refresh beam is redrawn at a low cadence.
/// </summary>
public sealed class CrtScreenEffects : FrameworkElement
{
    private static readonly Brush Scanlines = CreatePatternBrush(
        1, 3, new Rect(0, 2.0, 1, 1.0), Color.FromArgb(0x32, 0x00, 0x00, 0x00));
    private static readonly Brush ApertureGrille = CreatePatternBrush(
        3, 3, new Rect(1.24, 0, 0.52, 3), Color.FromArgb(0x18, 0x00, 0x00, 0x00));
    private static readonly Brush Vignette = CreateVignetteBrush();
    private static readonly Brush GlassReflection = CreateGlassReflectionBrush();
    private Brush? _beamTrail;
    private Pen? _beamPen;
    private Color _beamColor;
    private static readonly Brush[] ScreenFlickerFrames =
    [
        CreateBrush(Color.FromArgb(0x02, 0, 0, 0)),
        CreateBrush(Color.FromArgb(0x03, 0, 0, 0)),
        CreateBrush(Color.FromArgb(0x04, 0, 0, 0)),
        CreateBrush(Color.FromArgb(0x05, 0, 0, 0)),
        CreateBrush(Color.FromArgb(0x07, 0, 0, 0)),
        CreateBrush(Color.FromArgb(0x09, 0, 0, 0))
    ];

    public static readonly DependencyProperty PhosphorColorProperty =
        DependencyProperty.Register(
            nameof(PhosphorColor),
            typeof(Color),
            typeof(CrtScreenEffects),
            new FrameworkPropertyMetadata(
                Color.FromRgb(0x91, 0xFF, 0x78),
                FrameworkPropertyMetadataOptions.AffectsRender));

    public Color PhosphorColor
    {
        get => (Color)GetValue(PhosphorColorProperty);
        set => SetValue(PhosphorColorProperty, value);
    }

    private readonly DispatcherTimer _timer;
    private DateTime _animationStartedUtc;
    private bool _hasStarted;

    public CrtScreenEffects()
    {
        IsHitTestVisible = false;
        Focusable = false;
        SnapsToDevicePixels = true;
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);

        // A 96 ms cadence drives the subtle tube flicker and the slow refresh sweep.
        _timer = new DispatcherTimer(DispatcherPriority.Background)
        {
            Interval = TimeSpan.FromMilliseconds(96)
        };
        _timer.Tick += OnAnimationTick;
        Loaded += OnLoaded;
        Unloaded += OnUnloaded;
        IsVisibleChanged += OnVisibilityChanged;
    }

    private void OnLoaded(object sender, RoutedEventArgs e)
    {
        if (!_hasStarted)
        {
            _animationStartedUtc = DateTime.UtcNow;
            _hasStarted = true;
        }

        if (IsVisible)
            _timer.Start();

        InvalidateVisual();
    }

    private void OnUnloaded(object sender, RoutedEventArgs e) => _timer.Stop();

    private void OnVisibilityChanged(object sender, DependencyPropertyChangedEventArgs e)
    {
        if (!IsLoaded)
            return;

        if (IsVisible)
        {
            if (!_hasStarted)
            {
                _animationStartedUtc = DateTime.UtcNow;
                _hasStarted = true;
            }

            _timer.Start();
            InvalidateVisual();
        }
        else
        {
            _timer.Stop();
        }
    }

    protected override void OnRenderSizeChanged(SizeChangedInfo sizeInfo)
    {
        base.OnRenderSizeChanged(sizeInfo);
        InvalidateVisual();
    }

    private void OnAnimationTick(object? sender, EventArgs e)
    {
        if (IsVisible)
            InvalidateVisual();
    }

    protected override void OnRender(DrawingContext drawingContext)
    {
        base.OnRender(drawingContext);

        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 2 || height < 2)
            return;

        var bounds = new Rect(0, 0, width, height);
        drawingContext.DrawRectangle(Scanlines, null, bounds);
        drawingContext.DrawRectangle(ApertureGrille, null, bounds);
        drawingContext.DrawRectangle(GlassReflection, null, bounds);
        drawingContext.DrawRectangle(Vignette, null, bounds);

        var elapsed = _hasStarted ? (DateTime.UtcNow - _animationStartedUtc).TotalSeconds : 0;
        DrawScreenFlicker(drawingContext, bounds, elapsed);
        if (_beamTrail is null || _beamPen is null || _beamColor != PhosphorColor)
        {
            _beamColor = PhosphorColor;
            _beamTrail = CreateBeamTrailBrush(_beamColor);
            _beamPen = CreatePen(Color.FromArgb(0x40, _beamColor.R, _beamColor.G, _beamColor.B), 0.85);
        }
        DrawRefreshPass(drawingContext, width, height, elapsed, _beamTrail, _beamPen);
    }

    private static void DrawScreenFlicker(DrawingContext context, Rect bounds, double elapsed)
    {
        var signal =
            Math.Sin(elapsed * 8.15) * 0.56 +
            Math.Sin(elapsed * 19.7) * 0.29 +
            Math.Sin(elapsed * 3.1) * 0.15;
        var normalized = Math.Clamp((signal + 1.0) * 0.5, 0.0, 1.0);
        var frame = (int)Math.Round(normalized * (ScreenFlickerFrames.Length - 1));

        // A brief, irregular phosphor dip is deliberately rare and very low amplitude.
        var pulse = elapsed % 7.35;
        if (pulse is > 6.92 and < 7.02)
            frame = Math.Min(ScreenFlickerFrames.Length - 1, frame + 1);

        context.DrawRectangle(ScreenFlickerFrames[frame], null, bounds);
    }

    private static void DrawRefreshPass(DrawingContext context, double width, double height, double elapsed, Brush beamTrail, Pen beamPen)
    {
        const double refreshPeriod = 10.2;
        var y = (elapsed % refreshPeriod) / refreshPeriod * height;
        var trailHeight = Math.Min(22, height * 0.03);
        var trailTop = Math.Max(0, y - trailHeight);
        var trailBottom = Math.Min(height, y + 1.5);

        if (trailBottom > trailTop)
            context.DrawRectangle(beamTrail, null, new Rect(0, trailTop, width, trailBottom - trailTop));

        context.DrawLine(beamPen, new Point(0, y), new Point(width, y));
    }

    private static Brush CreatePatternBrush(double tileWidth, double tileHeight, Rect mark, Color color)
    {
        var fill = CreateBrush(color);
        var geometry = new RectangleGeometry(mark);
        geometry.Freeze();
        var drawing = new GeometryDrawing(fill, null, geometry);
        drawing.Freeze();
        var brush = new DrawingBrush(drawing)
        {
            Viewbox = new Rect(0, 0, tileWidth, tileHeight),
            ViewboxUnits = BrushMappingMode.Absolute,
            Viewport = new Rect(0, 0, tileWidth, tileHeight),
            ViewportUnits = BrushMappingMode.Absolute,
            Stretch = Stretch.Fill,
            TileMode = TileMode.Tile
        };
        brush.Freeze();
        return brush;
    }

    private static Brush CreateVignetteBrush()
    {
        var brush = new RadialGradientBrush
        {
            Center = new Point(0.5, 0.49),
            GradientOrigin = new Point(0.5, 0.49),
            RadiusX = 0.76,
            RadiusY = 0.82,
            MappingMode = BrushMappingMode.RelativeToBoundingBox
        };
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0, 0, 0), 0.48));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x04, 0, 0, 0), 0.70));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x12, 0, 0, 0), 0.88));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x49, 0, 0, 0), 1));
        brush.Freeze();
        return brush;
    }

    private static Brush CreateGlassReflectionBrush()
    {
        var brush = new LinearGradientBrush
        {
            StartPoint = new Point(0.04, 0),
            EndPoint = new Point(0.92, 1),
            MappingMode = BrushMappingMode.RelativeToBoundingBox
        };
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x12, 0xE8, 0xFF, 0xEB), 0));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x04, 0xB8, 0xFF, 0xD0), 0.15));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0xFF, 0xFF, 0xFF), 0.42));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0xFF, 0xFF, 0xFF), 0.82));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x06, 0, 0, 0), 1));
        brush.Freeze();
        return brush;
    }

    private static Brush CreateBeamTrailBrush(Color color)
    {
        var brush = new LinearGradientBrush
        {
            StartPoint = new Point(0, 0),
            EndPoint = new Point(0, 1),
            MappingMode = BrushMappingMode.RelativeToBoundingBox
        };
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, color.R, color.G, color.B), 0));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x05, color.R, color.G, color.B), 0.58));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x18, color.R, color.G, color.B), 1));
        brush.Freeze();
        return brush;
    }

    private static Brush CreateBrush(Color color)
    {
        var brush = new SolidColorBrush(color);
        brush.Freeze();
        return brush;
    }

    private static Pen CreatePen(Color color, double thickness)
    {
        var pen = new Pen(CreateBrush(color), thickness);
        pen.Freeze();
        return pen;
    }
}
