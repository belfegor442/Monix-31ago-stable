using System.Collections;
using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;
using System.Windows.Threading;

namespace Monix.Desktop.Controls;

public sealed class TerminalScopeGraph : FrameworkElement
{
    private static readonly Brush PlotBackground = CreateBrush(0x01, 0x04, 0x01);
    private static readonly Pen BorderPen = CreatePen(Color.FromRgb(0x26, 0x8C, 0x3D), 0.67);
    private static readonly Pen GridPen = CreateGridPen();
    private static readonly Pen MinorGridPen = CreatePen(
        CreateBrush(Color.FromArgb(0x35, 0x36, 0x82, 0x42)), 0.45, DashStyles.Dot);
    private static readonly Pen CenterGridPen = CreatePen(
        CreateBrush(Color.FromArgb(0x88, 0x49, 0xA9, 0x56)), 0.75, DashStyles.Solid);
    private static readonly DateTime AnimationEpochUtc = DateTime.UtcNow;
    private readonly List<INotifyCollectionChanged> _observedCollections = new();
    private readonly DispatcherTimer _animationTimer;

    public TerminalScopeGraph()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
        _animationTimer = new DispatcherTimer(DispatcherPriority.Render)
        {
            Interval = TimeSpan.FromMilliseconds(80)
        };
        _animationTimer.Tick += (_, _) => InvalidateVisual();
        Loaded += (_, _) => UpdateAnimationState();
        Unloaded += (_, _) => _animationTimer.Stop();
        IsVisibleChanged += (_, _) => UpdateAnimationState();
    }

    private void UpdateAnimationState()
    {
        if (IsLoaded && IsVisible)
            _animationTimer.Start();
        else
            _animationTimer.Stop();
    }

    public static readonly DependencyProperty CpuValuesProperty =
        RegisterSeries(nameof(CpuValues));

    public static readonly DependencyProperty GpuValuesProperty =
        RegisterSeries(nameof(GpuValues));

    public static readonly DependencyProperty RamValuesProperty =
        RegisterSeries(nameof(RamValues));

    public static readonly DependencyProperty VramValuesProperty =
        RegisterSeries(nameof(VramValues));

    public static readonly DependencyProperty CpuBrushProperty =
        RegisterBrush(nameof(CpuBrush), Color.FromRgb(0x83, 0xFF, 0x8C));

    public static readonly DependencyProperty GpuBrushProperty =
        RegisterBrush(nameof(GpuBrush), Color.FromRgb(0x43, 0xF6, 0x5B));

    public static readonly DependencyProperty RamBrushProperty =
        RegisterBrush(nameof(RamBrush), Color.FromRgb(0x72, 0xD9, 0x79));

    public static readonly DependencyProperty VramBrushProperty =
        RegisterBrush(nameof(VramBrush), Color.FromRgb(0x26, 0x8C, 0x3D));

    public IEnumerable? CpuValues
    {
        get => (IEnumerable?)GetValue(CpuValuesProperty);
        set => SetValue(CpuValuesProperty, value);
    }

    public IEnumerable? GpuValues
    {
        get => (IEnumerable?)GetValue(GpuValuesProperty);
        set => SetValue(GpuValuesProperty, value);
    }

    public IEnumerable? RamValues
    {
        get => (IEnumerable?)GetValue(RamValuesProperty);
        set => SetValue(RamValuesProperty, value);
    }

    public IEnumerable? VramValues
    {
        get => (IEnumerable?)GetValue(VramValuesProperty);
        set => SetValue(VramValuesProperty, value);
    }

    public Brush CpuBrush
    {
        get => (Brush)GetValue(CpuBrushProperty);
        set => SetValue(CpuBrushProperty, value);
    }

    public Brush GpuBrush
    {
        get => (Brush)GetValue(GpuBrushProperty);
        set => SetValue(GpuBrushProperty, value);
    }

    public Brush RamBrush
    {
        get => (Brush)GetValue(RamBrushProperty);
        set => SetValue(RamBrushProperty, value);
    }

    public Brush VramBrush
    {
        get => (Brush)GetValue(VramBrushProperty);
        set => SetValue(VramBrushProperty, value);
    }

    private static DependencyProperty RegisterSeries(string name) =>
        DependencyProperty.Register(
            name,
            typeof(IEnumerable),
            typeof(TerminalScopeGraph),
            new FrameworkPropertyMetadata(null, OnSeriesChanged));

    private static DependencyProperty RegisterBrush(string name, Color color) =>
        DependencyProperty.Register(
            name,
            typeof(Brush),
            typeof(TerminalScopeGraph),
            new FrameworkPropertyMetadata(CreateBrush(color), FrameworkPropertyMetadataOptions.AffectsRender));

    private static void OnSeriesChanged(DependencyObject owner, DependencyPropertyChangedEventArgs args)
    {
        var graph = (TerminalScopeGraph)owner;
        graph.RefreshSubscriptions();
        graph.InvalidateVisual();
    }

    private void RefreshSubscriptions()
    {
        foreach (var collection in _observedCollections)
            collection.CollectionChanged -= OnCollectionChanged;

        _observedCollections.Clear();

        foreach (var values in new[] { CpuValues, GpuValues, RamValues, VramValues })
        {
            if (values is not INotifyCollectionChanged collection ||
                _observedCollections.Contains(collection))
            {
                continue;
            }

            collection.CollectionChanged += OnCollectionChanged;
            _observedCollections.Add(collection);
        }
    }

    private void OnCollectionChanged(object? sender, NotifyCollectionChangedEventArgs e) =>
        InvalidateVisual();

    protected override void OnRender(DrawingContext drawingContext)
    {
        base.OnRender(drawingContext);

        var width = ActualWidth;
        var height = ActualHeight;
        if (width <= 1 || height <= 1)
            return;

        drawingContext.DrawRectangle(
            PlotBackground,
            BorderPen,
            new Rect(0.5, 0.5, width - 1, height - 1));

        // Eight-by-ten graticule with fine subdivisions and a stronger centre reference.
        for (var row = 1; row < 8; row++)
        {
            var y = Math.Round(height * row / 8.0) + 0.5;
            var pen = row == 4 ? CenterGridPen : row % 2 == 0 ? GridPen : MinorGridPen;
            drawingContext.DrawLine(pen, new Point(1, y), new Point(width - 1, y));
        }

        for (var column = 1; column < 10; column++)
        {
            var x = Math.Round(width * column / 10.0) + 0.5;
            var pen = column == 5 ? CenterGridPen : column % 2 == 0 ? GridPen : MinorGridPen;
            drawingContext.DrawLine(pen, new Point(x, 1), new Point(x, height - 1));
        }

        // A restrained phosphor sweep sits behind the data; it is not a synthetic data trace.
        var elapsed = (DateTime.UtcNow - AnimationEpochUtc).TotalSeconds;
        var phase = (elapsed % 2.8) / 2.8;
        var sweepX = 3 + phase * Math.Max(1, width - 6);
        var phosphor = Color.FromArgb(0x16, 0x83, 0xFF, 0x8C);
        var sweepGlow = CreatePen(CreateBrush(phosphor), 2.8, DashStyles.Solid);
        var sweepCore = CreatePen(CreateBrush(Color.FromArgb(0x32, 0xA8, 0xFF, 0xB2)), 0.55, DashStyles.Solid);
        drawingContext.DrawLine(sweepGlow, new Point(sweepX - 2, 1), new Point(sweepX - 2, height - 1));
        drawingContext.DrawLine(sweepCore, new Point(sweepX, 1), new Point(sweepX, height - 1));

        drawingContext.PushClip(new RectangleGeometry(new Rect(1, 1, width - 2, height - 2)));
        DrawSeries(drawingContext, CpuValues, CpuBrush, DashStyles.Solid, width, height);
        DrawSeries(drawingContext, GpuValues, GpuBrush, DashStyles.Dash, width, height);
        DrawSeries(drawingContext, RamValues, RamBrush, DashStyles.Dot, width, height);
        DrawSeries(drawingContext, VramValues, VramBrush, DashStyles.DashDot, width, height);
        drawingContext.Pop();
    }

    private static void DrawSeries(
        DrawingContext drawingContext,
        IEnumerable? source,
        Brush brush,
        DashStyle dashStyle,
        double width,
        double height)
    {
        if (source is null)
            return;

        var samples = new List<double>(64);
        try
        {
            foreach (var item in source)
            {
                if (item is not IConvertible convertible)
                    continue;

                try
                {
                    var value = convertible.ToDouble(System.Globalization.CultureInfo.InvariantCulture);
                    if (double.IsFinite(value))
                        samples.Add(Math.Clamp(value, 0, 100));
                }
                catch (FormatException)
                {
                }
                catch (InvalidCastException)
                {
                }
                catch (OverflowException)
                {
                }
            }
        }
        catch (InvalidOperationException)
        {
            return;
        }
        catch (ArgumentException)
        {
            return;
        }
        catch (NotSupportedException)
        {
            return;
        }

        if (samples.Count == 0)
            return;

        const int maximumRenderedSamples = 256;
        if (samples.Count > maximumRenderedSamples)
            samples.RemoveRange(0, samples.Count - maximumRenderedSamples);

        var plotHeight = Math.Max(1, height - 6);
        var plotWidth = Math.Max(1, width - 6);
        var points = new Point[samples.Count];

        for (var index = 0; index < samples.Count; index++)
        {
            var x = samples.Count == 1
                ? width / 2.0
                : 3 + plotWidth * index / (samples.Count - 1.0);
            var y = height - 3 - (samples[index] / 100.0) * plotHeight;
            points[index] = new Point(x, y);
        }

        if (points.Length == 1)
        {
            drawingContext.DrawLine(CreatePen(brush, 0.8, dashStyle), points[0], points[0] + new Vector(0.1, 0));
            return;
        }

        var geometry = new StreamGeometry();
        using (var context = geometry.Open())
        {
            context.BeginFigure(points[0], false, false);
            for (var index = 1; index < points.Length; index++)
            {
                context.LineTo(new Point(points[index].X, points[index - 1].Y), true, false);
                context.LineTo(points[index], true, false);
            }
        }
        geometry.Freeze();

        var lineColor = brush is SolidColorBrush solid ? solid.Color : Color.FromRgb(0x43, 0xF6, 0x5B);
        var glowPen = CreatePen(
            CreateBrush(Color.FromArgb(0x1A, lineColor.R, lineColor.G, lineColor.B)),
            2.5,
            dashStyle);
        drawingContext.DrawGeometry(null, glowPen, geometry);
        drawingContext.DrawGeometry(null, CreatePen(brush, 0.9, dashStyle), geometry);

        var liveIndex = points.Length - 1;
        var livePoint = points[liveIndex];
        drawingContext.DrawEllipse(
            CreateBrush(Color.FromArgb(0x22, lineColor.R, lineColor.G, lineColor.B)),
            null,
            livePoint,
            2.8,
            2.8);
        drawingContext.DrawEllipse(
            CreateBrush(Color.FromArgb(0xC0, lineColor.R, lineColor.G, lineColor.B)),
            null,
            livePoint,
            0.75,
            0.75);
    }

    private static Brush CreateBrush(byte red, byte green, byte blue) =>
        CreateBrush(Color.FromRgb(red, green, blue));

    private static Brush CreateBrush(Color color)
    {
        var brush = new SolidColorBrush(color);
        brush.Freeze();
        return brush;
    }

    private static Pen CreateGridPen()
    {
        var pen = new Pen(CreateBrush(Color.FromRgb(0x12, 0x37, 0x1B)), 0.5)
        {
            DashStyle = DashStyles.Dot
        };
        pen.Freeze();
        return pen;
    }

    private static Pen CreatePen(Color color, double thickness) =>
        CreatePen(CreateBrush(color), thickness, DashStyles.Solid);

    private static Pen CreatePen(Brush brush, double thickness, DashStyle dashStyle)
    {
        var pen = new Pen(brush, thickness)
        {
            DashStyle = dashStyle,
            StartLineCap = PenLineCap.Square,
            EndLineCap = PenLineCap.Square
        };
        if (pen.CanFreeze)
            pen.Freeze();
        return pen;
    }
}