using System.Collections;
using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class LiveGraph : FrameworkElement
{
    private static readonly Brush PlotBackground = CreateBrush(0x02, 0x06, 0x02);
    private static readonly Pen GridPen = CreatePen(Color.FromRgb(0x17, 0x43, 0x21), 0.7);
    private static readonly Pen BorderPen = CreatePen(Color.FromRgb(0x15, 0x53, 0x22), 1);
    private INotifyCollectionChanged? _observedCollection;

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

        var bounds = new Rect(0.5, 0.5, width - 1, height - 1);
        drawingContext.DrawRectangle(PlotBackground, BorderPen, bounds);

        for (var row = 1; row <= 3; row++)
        {
            var y = height * row / 4.0;
            drawingContext.DrawLine(GridPen, new Point(1, y), new Point(width - 1, y));
        }

        for (var column = 1; column <= 4; column++)
        {
            var x = width * column / 5.0;
            drawingContext.DrawLine(GridPen, new Point(x, 1), new Point(x, height - 1));
        }

        if (Values is null)
            return;

        var values = Values.Cast<object>()
            .Select(value => value is IConvertible convertible
                ? convertible.ToDouble(System.Globalization.CultureInfo.InvariantCulture)
                : double.NaN)
            .Where(double.IsFinite)
            .ToArray();

        if (values.Length == 0)
            return;

        var min = Minimum;
        var max = Maximum;
        if (AutoScale)
        {
            min = Math.Min(0, values.Min());
            max = values.Max();
            if (max - min < 0.01)
                max = min + 1;
            else
                max *= 1.12;
        }

        if (max <= min)
            max = min + 1;

        var plotHeight = Math.Max(1, height - 8);
        var plotWidth = Math.Max(1, width - 8);
        var points = new Point[values.Length];

        for (var index = 0; index < values.Length; index++)
        {
            var x = values.Length == 1
                ? width / 2.0
                : 4 + plotWidth * index / (values.Length - 1.0);
            var normalized = Math.Clamp((values[index] - min) / (max - min), 0, 1);
            var y = height - 4 - normalized * plotHeight;
            points[index] = new Point(x, y);
        }

        if (points.Length == 1)
        {
            drawingContext.DrawEllipse(LineBrush, null, points[0], 2, 2);
            return;
        }

        var geometry = new StreamGeometry();
        using (var context = geometry.Open())
        {
            context.BeginFigure(points[0], false, false);
            context.PolyLineTo(points.Skip(1).ToArray(), true, false);
        }
        geometry.Freeze();

        var linePen = new Pen(LineBrush, 1.7);
        if (linePen.CanFreeze)
            linePen.Freeze();
        drawingContext.DrawGeometry(null, linePen, geometry);
    }

    private static Brush CreateBrush(byte red, byte green, byte blue)
    {
        var brush = new SolidColorBrush(Color.FromRgb(red, green, blue));
        brush.Freeze();
        return brush;
    }

    private static Pen CreatePen(Color color, double thickness)
    {
        var pen = new Pen(new SolidColorBrush(color), thickness);
        pen.Freeze();
        return pen;
    }
}
