using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Threading;

namespace Monix.Desktop.Controls;

/// <summary>
/// Lightweight CRT glass and phosphor treatment shared by the reference-based screens.
/// The overlay intentionally preserves the bitmap font's sharp edges.
/// </summary>
public sealed class CrtScreenEffects : FrameworkElement
{
    // Three-logical-pixel phosphor pitch matches the embedded terminal glyph raster.
    // The dark line stays below one display pixel at the normal 1280px window width.
    private static readonly Brush Scanlines = CreatePatternBrush(
        1, 3, new Rect(0, 2.0, 1, 1.0), Color.FromArgb(0x22, 0x00, 0x00, 0x00));
    private static readonly Brush ApertureGrille = CreatePatternBrush(
        3, 3, new Rect(1.24, 0, 0.52, 3), Color.FromArgb(0x10, 0x00, 0x00, 0x00));
    private static readonly Brush Vignette = CreateVignetteBrush();
    private static readonly Brush GlassReflection = CreateGlassReflectionBrush();
    private static readonly Brush BeamTrail = CreateBeamTrailBrush();
    private static readonly Pen BeamPen = CreatePen(Color.FromArgb(0x14, 0x91, 0xFF, 0x78), 0.85);

    private readonly DispatcherTimer _timer;
    private DateTime _animationStartedUtc;
    private bool _hasStarted;

    public CrtScreenEffects()
    {
        IsHitTestVisible = false;
        Focusable = false;
        SnapsToDevicePixels = true;
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);

        _timer = new DispatcherTimer(DispatcherPriority.Render)
        {
            Interval = TimeSpan.FromMilliseconds(80)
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

    private void OnAnimationTick(object? sender, EventArgs e) => InvalidateVisual();

    protected override void OnRender(DrawingContext drawingContext)
    {
        base.OnRender(drawingContext);

        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 2 || height < 2)
            return;

        var elapsed = _hasStarted ? (DateTime.UtcNow - _animationStartedUtc).TotalSeconds : 0;

        drawingContext.DrawRectangle(Scanlines, null, new Rect(0, 0, width, height));
        drawingContext.DrawRectangle(ApertureGrille, null, new Rect(0, 0, width, height));
        drawingContext.DrawRectangle(GlassReflection, null, new Rect(0, 0, width, height));
        drawingContext.DrawRectangle(Vignette, null, new Rect(0, 0, width, height));

        DrawRefreshPass(drawingContext, width, height, elapsed);
        DrawPhosphorDrift(drawingContext, width, height, elapsed);

    }

    private static void DrawRefreshPass(DrawingContext context, double width, double height, double elapsed)
    {
        const double refreshPeriod = 10.2;
        var y = (elapsed % refreshPeriod) / refreshPeriod * height;
        var trailHeight = Math.Min(22, height * 0.03);
        var trailTop = Math.Max(0, y - trailHeight);
        var trailBottom = Math.Min(height, y + 1.5);

        if (trailBottom > trailTop)
            context.DrawRectangle(BeamTrail, null, new Rect(0, trailTop, width, trailBottom - trailTop));

        context.DrawLine(BeamPen, new Point(0, y), new Point(width, y));
    }

    private static void DrawPhosphorDrift(DrawingContext context, double width, double height, double elapsed)
    {
        var breathing = 0.5 + 0.5 * Math.Sin(elapsed * 0.46);
        var alpha = (byte)(1 + Math.Round(breathing * 1.5));
        var brush = new SolidColorBrush(Color.FromArgb(alpha, 0xB8, 0xFF, 0xB2));
        brush.Freeze();
        context.DrawRectangle(brush, null, new Rect(0, 0, width, height));
    }

    private static Brush CreatePatternBrush(double tileWidth, double tileHeight, Rect mark, Color color)
    {
        var fill = new SolidColorBrush(color);
        fill.Freeze();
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
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x35, 0, 0, 0), 1));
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
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x0A, 0xE8, 0xFF, 0xEB), 0));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x04, 0xB8, 0xFF, 0xD0), 0.15));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0xFF, 0xFF, 0xFF), 0.42));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0xFF, 0xFF, 0xFF), 0.82));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x06, 0, 0, 0), 1));
        brush.Freeze();
        return brush;
    }

    private static Brush CreateBeamTrailBrush()
    {
        var brush = new LinearGradientBrush
        {
            StartPoint = new Point(0, 0),
            EndPoint = new Point(0, 1),
            MappingMode = BrushMappingMode.RelativeToBoundingBox
        };
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0x91, 0xFF, 0x78), 0));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x05, 0x91, 0xFF, 0x78), 0.58));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x0D, 0x91, 0xFF, 0x78), 1));
        brush.Freeze();
        return brush;
    }

    private static Pen CreatePen(Color color, double thickness)
    {
        var fill = new SolidColorBrush(color);
        fill.Freeze();
        var pen = new Pen(fill, thickness);
        pen.Freeze();
        return pen;
    }
}
