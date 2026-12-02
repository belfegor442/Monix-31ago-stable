using System.Collections;
using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class LiveGraph : FrameworkElement
{
    private static readonly Brush PlotBackground = CreateBrush(0x02, 0x06, 0x02);
    private static readonly Pen GridPen = CreateGridPen();
    private static readonly Pen BorderPen = CreatePen(Color.FromRgb(0x15, 0x53, 0x22), 1);
    private static readonly Pen ScanlinePen = CreatePen(Color.FromArgb(0x42, 0x08, 0x1C, 0x0A), 0.5);
    private INotifyCollectionChanged? _observedCollection;

    public LiveGraph()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
    }

    public static readonly DependencyProperty ValuesProperty =
        DependencyProperty.Register(
            nameof(Values),
            typeof(IEnumerable),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(null, OnValuesChanged));

    public static readonly DependencyProperty LineBrushProperty =
        DependencyProperty.Register(
            nameof(LineBrush),
            typeof(Brush),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(Brushes.LimeGreen, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty PlotBrushProperty =
        DependencyProperty.Register(
            nameof(PlotBrush),
            typeof(Brush),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(null, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty GridBrushProperty =
        DependencyProperty.Register(
            nameof(GridBrush),
            typeof(Brush),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(null, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty PlotBorderBrushProperty =
        DependencyProperty.Register(
            nameof(PlotBorderBrush),
            typeof(Brush),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(null, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty ScanlineBrushProperty =
        DependencyProperty.Register(
            nameof(ScanlineBrush),
            typeof(Brush),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(null, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty MinimumProperty =
        DependencyProperty.Register(
            nameof(Minimum),
            typeof(double),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(0.0, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty MaximumProperty =
        DependencyProperty.Register(
            nameof(Maximum),
            typeof(double),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(100.0, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty AutoScaleProperty =
        DependencyProperty.Register(
            nameof(AutoScale),
            typeof(bool),
            typeof(LiveGraph),
            new FrameworkPropertyMetadata(false, FrameworkPropertyMetadataOptions.AffectsRender));

    public IEnumerable? Values
    {
        get => (IEnumerable?)GetValue(ValuesProperty);
        set => SetValue(ValuesProperty, value);
    }

    public Brush LineBrush
    {
        get => (Brush)GetValue(LineBrushProperty);
        set => SetValue(LineBrushProperty, value);
    }

    public Brush? PlotBrush
    {
        get => (Brush?)GetValue(PlotBrushProperty);
        set => SetValue(PlotBrushProperty, value);
    }

    public Brush? GridBrush
    {
        get => (Brush?)GetValue(GridBrushProperty);
        set => SetValue(GridBrushProperty, value);
    }

    public Brush? PlotBorderBrush
    {
        get => (Brush?)GetValue(PlotBorderBrushProperty);
        set => SetValue(PlotBorderBrushProperty, value);
    }

    public Brush? ScanlineBrush
    {
        get => (Brush?)GetValue(ScanlineBrushProperty);
        set => SetValue(ScanlineBrushProperty, value);
    }

    public double Minimum
    {
        get => (double)GetValue(MinimumProperty);
        set => SetValue(MinimumProperty, value);
    }

    public double Maximum
    {
        get => (double)GetValue(MaximumProperty);
        set => SetValue(MaximumProperty, value);
    }

    public bool AutoScale
    {
        get => (bool)GetValue(AutoScaleProperty);
        set => SetValue(AutoScaleProperty, value);
    }

    private static void OnValuesChanged(DependencyObject owner, DependencyPropertyChangedEventArgs args)
    {
        var graph = (LiveGraph)owner;
        if (graph._observedCollection is not null)
            graph._observedCollection.CollectionChanged -= graph.OnCollectionChanged;

        graph._observedCollection = args.NewValue as INotifyCollectionChanged;
        if (graph._observedCollection is not null)
            graph._observedCollection.CollectionChanged += graph.OnCollectionChanged;

        graph.InvalidateVisual();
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

        var plotBackground = PlotBrush ?? PlotBackground;
        var gridBrush = GridBrush;
        var gridPen = gridBrush is null ? GridPen : CreatePen(gridBrush, 0.8, DashStyles.Dot);
        var gridColor = gridBrush is SolidColorBrush solidGrid
            ? solidGrid.Color
            : Color.FromRgb(0x17, 0x43, 0x21);
        var minorGridPen = CreatePen(
            CreateBrush(Color.FromArgb(0x48, gridColor.R, gridColor.G, gridColor.B)),
            0.5, DashStyles.Dot);
        var borderPen = PlotBorderBrush is null ? BorderPen : CreatePen(PlotBorderBrush, 1);
        var scanlinePen = ScanlineBrush is null ? ScanlinePen : CreatePen(ScanlineBrush, 0.5);
        var bounds = new Rect(0.5, 0.5, width - 1, height - 1);
        drawingContext.DrawRectangle(plotBackground, borderPen, bounds);

        // A restrained instrument graticule; subdivision tint follows the selected theme.
        var majorGridPen = gridPen;
        for (var row = 1; row < 8; row++)
        {
            var y = Math.Round(height * row / 8.0) + 0.5;
            drawingContext.DrawLine(row % 2 == 0 ? majorGridPen : minorGridPen,
                new Point(1, y), new Point(width - 1, y));
            if (row % 2 == 0)
            {
                drawingContext.DrawLine(majorGridPen, new Point(1, y - 1.5), new Point(4, y - 1.5));
                drawingContext.DrawLine(majorGridPen, new Point(width - 4, y - 1.5), new Point(width - 1, y - 1.5));
            }
        }

        for (var column = 1; column < 10; column++)
        {
            var x = Math.Round(width * column / 10.0) + 0.5;
            drawingContext.DrawLine(column % 2 == 0 ? majorGridPen : minorGridPen,
                new Point(x, 1), new Point(x, height - 1));
        }

        // Scanlines remain subtle; they should texture the phosphor, not obscure telemetry.
        for (var y = 2.5; y < height - 1; y += 4)
            drawingContext.DrawLine(scanlinePen, new Point(1, y), new Point(width - 1, y));

        if (Values is null)
            return;

        var samples = new List<double>(128);
        try
        {
            foreach (var item in Values)
            {
                if (item is not IConvertible convertible)
                    continue;

                try
                {
                    var sample = convertible.ToDouble(System.Globalization.CultureInfo.InvariantCulture);
                    if (double.IsFinite(sample))
                        samples.Add(sample);
                }
                catch (FormatException) { }
                catch (InvalidCastException) { }
                catch (OverflowException) { }
            }
        }
        catch (InvalidOperationException) { return; }
        catch (ArgumentException) { return; }
        catch (NotSupportedException) { return; }

        if (samples.Count == 0)
            return;

        const int maximumRenderedSamples = 512;
        if (samples.Count > maximumRenderedSamples)
            samples.RemoveRange(0, samples.Count - maximumRenderedSamples);

        var min = Minimum;
        var max = Maximum;
        if (AutoScale)
        {
            var dataMinimum = samples.Min();
            var dataMaximum = samples.Max();
            var range = dataMaximum - dataMinimum;
            var padding = double.IsFinite(range) && range > 0.01
                ? range * 0.12
                : Math.Max(Math.Abs(dataMaximum) * 0.05, 0.5);
            min = dataMinimum - padding;
            max = dataMaximum + padding;
            if (dataMinimum >= 0)
                min = 0;
        }

        if (!double.IsFinite(min) || !double.IsFinite(max) || max <= min)
        {
            min = 0;
            max = 100;
        }

        var lineBrush = LineBrush ?? Brushes.LimeGreen;
        var lineColor = lineBrush is SolidColorBrush solid
            ? solid.Color
            : Color.FromRgb(0x43, 0xF4, 0x3A);
        var plotInset = 4.0;
        var plotHeight = Math.Max(1, height - plotInset * 2);
        var plotWidth = Math.Max(1, width - plotInset * 2);
        var points = new Point[samples.Count];

        for (var index = 0; index < samples.Count; index++)
        {
            var x = samples.Count == 1
                ? width / 2.0
                : plotInset + plotWidth * index / (samples.Count - 1.0);
            var normalized = Math.Clamp((samples[index] - min) / (max - min), 0, 1);
            var y = height - plotInset - normalized * plotHeight;
            points[index] = new Point(Math.Round(x) + 0.5, Math.Round(y) + 0.5);
        }

        var trace = new StreamGeometry();
        using (var context = trace.Open())
        {
            context.BeginFigure(points[0], false, false);
            for (var index = 1; index < points.Length; index++)
            {
                // Stair-step sampling mirrors period digital oscilloscopes.
                context.LineTo(new Point(points[index].X, points[index - 1].Y), true, false);
                context.LineTo(points[index], true, false);
            }
        }
        trace.Freeze();

        // Low-opacity area phosphor adds depth without turning the graph into a modern chart.
        var fill = new StreamGeometry();
        using (var context = fill.Open())
        {
            context.BeginFigure(new Point(points[0].X, height - 1.5), true, true);
            context.LineTo(points[0], true, false);
            for (var index = 1; index < points.Length; index++)
            {
                context.LineTo(new Point(points[index].X, points[index - 1].Y), true, false);
                context.LineTo(points[index], true, false);
            }
            context.LineTo(new Point(points[^1].X, height - 1.5), true, false);
        }
        fill.Freeze();

        var fillBrush = CreateBrush(Color.FromArgb(0x16, lineColor.R, lineColor.G, lineColor.B));
        drawingContext.DrawGeometry(fillBrush, null, fill);

        var glowPen = CreatePen(
            CreateBrush(Color.FromArgb(0x35, lineColor.R, lineColor.G, lineColor.B)),
            2.6);
        var tracePen = CreatePen(lineBrush, 1.0);
        drawingContext.DrawGeometry(null, glowPen, trace);
        drawingContext.DrawGeometry(null, tracePen, trace);

        // Live sample marker and a short phosphor persistence tail identify the newest reading.
        var current = points[^1];
        drawingContext.DrawEllipse(
            CreateBrush(Color.FromArgb(0x30, lineColor.R, lineColor.G, lineColor.B)),
            null, current, 4.0, 4.0);
        drawingContext.DrawEllipse(
            CreateBrush(Color.FromArgb(0xE0, lineColor.R, lineColor.G, lineColor.B)),
            null, current, 1.0, 1.0);

        drawingContext.DrawLine(
            CreatePen(CreateBrush(Color.FromArgb(0x65, lineColor.R, lineColor.G, lineColor.B)), 0.6, DashStyles.Dash),
            new Point(current.X, 1), new Point(current.X, height - 1));
    }

    private static Brush CreateBrush(Color color)
    {
        var brush = new SolidColorBrush(color);
        brush.Freeze();
        return brush;
    }

    private static Brush CreateBrush(byte red, byte green, byte blue)
    {
        var brush = new SolidColorBrush(Color.FromRgb(red, green, blue));
        brush.Freeze();
        return brush;
    }

    private static Pen CreateGridPen()
    {
        var pen = new Pen(new SolidColorBrush(Color.FromRgb(0x17, 0x43, 0x21)), 0.8)
        {
            DashStyle = DashStyles.Dot
        };
        pen.Freeze();
        return pen;
    }

    private static Pen CreatePen(Brush brush, double thickness, DashStyle? dashStyle = null)
    {
        var pen = new Pen(brush, thickness);
        if (dashStyle is not null)
            pen.DashStyle = dashStyle;
        if (pen.CanFreeze)
            pen.Freeze();
        return pen;
    }

    private static Pen CreatePen(Color color, double thickness)
    {
        var pen = new Pen(new SolidColorBrush(color), thickness);
        pen.Freeze();
        return pen;
    }
}
