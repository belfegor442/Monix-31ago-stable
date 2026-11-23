using System.Windows;
using System.Windows.Media;
using System.Windows.Threading;

namespace Monix.Desktop.Controls;

public sealed class CrtScreenEffects : FrameworkElement
{
    private static readonly Brush BeamTrailBrush = CreateBeamTrailBrush();
    private static readonly Pen BeamGlowPen = CreatePen(Color.FromArgb(0x16, 0xA0, 0xFF, 0xAE), 2.2);
    private static readonly Pen BeamCorePen = CreatePen(Color.FromArgb(0x38, 0x83, 0xFF, 0x8C), 0.55);
    private static readonly Brush PhosphorFlickerBrush = CreateBrush(Color.FromArgb(0x03, 0xD0, 0xFF, 0xD8));
    private static readonly Pen StartupGlowPen = CreatePen(Color.FromArgb(0xA0, 0xA8, 0xFF, 0xB2), 5);
    private static readonly Pen StartupCorePen = CreatePen(Color.FromArgb(0xE0, 0xD8, 0xFF, 0xDC), 1.1);

    private readonly DispatcherTimer _timer;
    private DateTime _animationStartedUtc;
    private bool _hasStarted;

    public CrtScreenEffects()
    {
        IsHitTestVisible = false;
        Focusable = false;
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;

        _timer = new DispatcherTimer(DispatcherPriority.Render)
        {
            Interval = TimeSpan.FromMilliseconds(33)
        };
        _timer.Tick += OnAnimationTick;
        Loaded += OnLoaded;
        Unloaded += OnUnloaded;
        IsVisibleChanged += (_, _) =>
        {
            if (IsLoaded && IsVisible)
                _timer.Start();
            else
                _timer.Stop();
        };
    }

    private void OnLoaded(object sender, RoutedEventArgs e)
    {
        if (!_hasStarted)
        {
            _animationStartedUtc = DateTime.UtcNow;
            _hasStarted = true;
        }

        _timer.Start();
        InvalidateVisual();
    }

    private void OnUnloaded(object sender, RoutedEventArgs e) => _timer.Stop();

    private void OnAnimationTick(object? sender, EventArgs e) => InvalidateVisual();

    protected override void OnRender(DrawingContext drawingContext)
    {
        base.OnRender(drawingContext);

        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 2 || height < 2 || !_hasStarted)
            return;

        var elapsed = (DateTime.UtcNow - _animationStartedUtc).TotalSeconds;
        DrawStartupSequence(drawingContext, width, height, elapsed);
        DrawRollingRefreshBeam(drawingContext, width, height, elapsed);
        DrawSyncInterference(drawingContext, width, height, elapsed);
        DrawPhosphorFlutter(drawingContext, width, height, elapsed);
    }

    private static void DrawStartupSequence(DrawingContext context, double width, double height, double elapsed)
    {
        const double startupDuration = 0.95;
        if (elapsed >= startupDuration)
            return;

        var progress = Math.Clamp(elapsed / startupDuration, 0, 1);
        var eased = 1 - Math.Pow(1 - progress, 3);
        var apertureHeight = Math.Max(1, height * eased);
        var top = (height - apertureHeight) / 2;
        var black = CreateBrush(Color.FromArgb((byte)Math.Round(255 * (1 - eased)), 0, 0, 0));

        context.DrawRectangle(black, null, new Rect(0, 0, width, top));
        context.DrawRectangle(black, null, new Rect(0, top + apertureHeight, width, height - top - apertureHeight));

        var centre = height / 2;
        context.DrawLine(StartupGlowPen, new Point(0, centre), new Point(width, centre));
        context.DrawLine(StartupCorePen, new Point(0, centre), new Point(width, centre));
    }

    private static void DrawRollingRefreshBeam(DrawingContext context, double width, double height, double elapsed)
    {
        const double refreshPeriod = 2.85;
        var phase = (elapsed % refreshPeriod) / refreshPeriod;
        var y = phase * height;
        var trailHeight = 24.0;

        if (y > trailHeight)
        {
            context.DrawRectangle(BeamTrailBrush, null,
                new Rect(0, y - trailHeight, width, trailHeight));
        }

        context.DrawLine(BeamGlowPen, new Point(0, y), new Point(width, y));
        context.DrawLine(BeamCorePen, new Point(0, y), new Point(width, y));
    }

    private static void DrawSyncInterference(DrawingContext context, double width, double height, double elapsed)
    {
        const double cycleDuration = 11.7;
        const double burstDuration = 0.16;
        var phase = elapsed % cycleDuration;
        if (phase > burstDuration)
            return;

        var progress = phase / burstDuration;
        var y = height * (0.19 + 0.62 * progress);
        var pen = CreatePen(Color.FromArgb(0x28, 0xA0, 0xFF, 0xAE), 0.7);
        context.DrawLine(pen, new Point(0, y), new Point(width, y));
        context.DrawLine(pen, new Point(width * 0.18, y + 1.2), new Point(width * 0.38, y + 1.2));
        context.DrawLine(pen, new Point(width * 0.63, y - 0.8), new Point(width * 0.86, y - 0.8));
    }

    private static void DrawPhosphorFlutter(DrawingContext context, double width, double height, double elapsed)
    {
        var flutter = 0.5 + 0.5 * Math.Sin(elapsed * 9.1);
        var alpha = (byte)(1 + Math.Round(flutter * 2));
        var brush = alpha == 2 ? PhosphorFlickerBrush : CreateBrush(Color.FromArgb(alpha, 0xD0, 0xFF, 0xD8));
        context.DrawRectangle(brush, null, new Rect(0, 0, width, height));
    }

    private static Brush CreateBeamTrailBrush()
    {
        var brush = new LinearGradientBrush
        {
            StartPoint = new Point(0, 0),
            EndPoint = new Point(0, 1)
        };
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x00, 0x80, 0xFF, 0x90), 0));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x05, 0x80, 0xFF, 0x90), 0.65));
        brush.GradientStops.Add(new GradientStop(Color.FromArgb(0x0D, 0x80, 0xFF, 0x90), 1));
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