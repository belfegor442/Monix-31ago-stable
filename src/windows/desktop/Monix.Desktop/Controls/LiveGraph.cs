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
        var gridPen = GridBrush is null ? GridPen : CreatePen(GridBrush, 0.8, DashStyles.Dot);
        var borderPen = PlotBorderBrush is null ? BorderPen : CreatePen(PlotBorderBrush, 1);
        var scanlinePen = ScanlineBrush is null ? ScanlinePen : CreatePen(ScanlineBrush, 0.5);
        var bounds = new Rect(0.5, 0.5, width - 1, height - 1);
        drawingContext.DrawRectangle(plotBackground, borderPen, bounds);

        for (var row = 1; row <= 3; row++)
        {
            var y = height * row / 4.0;
            drawingContext.DrawLine(gridPen, new Point(1, y), new Point(width - 1, y));
        }

        for (var column = 1; column <= 4; column++)
        {
            var x = Math.Round(width * column / 5.0) + 0.5;
            drawingContext.DrawLine(gridPen, new Point(x, 1), new Point(x, height - 1));
        }

        for (var y = 2.5; y < height - 1; y += 3)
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
        var plotHeight = Math.Max(1, height - 8);
        var plotWidth = Math.Max(1, width - 8);
        var points = new Point[samples.Count];

        for (var index = 0; index < samples.Count; index++)
        {
            var x = samples.Count == 1
                ? width / 2.0
                : 4 + plotWidth * index / (samples.Count - 1.0);
            var normalized = Math.Clamp((samples[index] - min) / (max - min), 0, 1);
            var y = height - 4 - normalized * plotHeight;
            points[index] = new Point(Math.Round(x) + 0.5, Math.Round(y) + 0.5);
        }

        if (points.Length == 1)
        {
            drawingContext.DrawRectangle(lineBrush, null,
                new Rect(points[0].X, points[0].Y, 1, 1));
            return;
        }

        var geometry = new StreamGeometry();
        using (var context = geometry.Open())
        {
            context.BeginFigure(points[0], false, false);
            for (var index = 1; index < points.Length; index++)
            {
                // Oscilloscope-style horizontal sweep followed by a vertical sample transition.
                context.LineTo(new Point(points[index].X, points[index - 1].Y), true, false);
                context.LineTo(points[index], true, false);
            }
        }
        geometry.Freeze();

        var linePen = new Pen(lineBrush, 0.9)
        {
            StartLineCap = PenLineCap.Square,
            EndLineCap = PenLineCap.Square
        };
        if (linePen.CanFreeze)
            linePen.Freeze();
        drawingContext.DrawGeometry(null, linePen, geometry);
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
