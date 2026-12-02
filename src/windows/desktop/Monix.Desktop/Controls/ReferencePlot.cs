using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class ReferencePlot : FrameworkElement
{
    public static readonly DependencyProperty CpuValuesProperty = RegisterValues(nameof(CpuValues));
    public static readonly DependencyProperty GpuValuesProperty = RegisterValues(nameof(GpuValues));
    public static readonly DependencyProperty RamValuesProperty = RegisterValues(nameof(RamValues));
    public static readonly DependencyProperty VramValuesProperty = RegisterValues(nameof(VramValues));

    private INotifyCollectionChanged? _cpu;
    private INotifyCollectionChanged? _gpu;
    private INotifyCollectionChanged? _ram;
    private INotifyCollectionChanged? _vram;

    public ReferencePlot()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
        IsHitTestVisible = false;
        Focusable = false;
    }

    public IEnumerable<double>? CpuValues
    {
        get => (IEnumerable<double>?)GetValue(CpuValuesProperty);
        set => SetValue(CpuValuesProperty, value);
    }

    public IEnumerable<double>? GpuValues
    {
        get => (IEnumerable<double>?)GetValue(GpuValuesProperty);
        set => SetValue(GpuValuesProperty, value);
    }

    public IEnumerable<double>? RamValues
    {
        get => (IEnumerable<double>?)GetValue(RamValuesProperty);
        set => SetValue(RamValuesProperty, value);
    }

    public IEnumerable<double>? VramValues
    {
        get => (IEnumerable<double>?)GetValue(VramValuesProperty);
        set => SetValue(VramValuesProperty, value);
    }

    private static DependencyProperty RegisterValues(string name) =>
        DependencyProperty.Register(name, typeof(IEnumerable<double>), typeof(ReferencePlot),
            new FrameworkPropertyMetadata(null, OnValuesChanged));

    private static void OnValuesChanged(DependencyObject d, DependencyPropertyChangedEventArgs e)
    {
        var plot = (ReferencePlot)d;
        var oldNotifier = e.OldValue as INotifyCollectionChanged;
        if (oldNotifier is not null)
            oldNotifier.CollectionChanged -= plot.OnCollectionChanged;

        var newNotifier = e.NewValue as INotifyCollectionChanged;
        if (newNotifier is not null)
            newNotifier.CollectionChanged += plot.OnCollectionChanged;

        if (e.Property == CpuValuesProperty) plot._cpu = newNotifier;
        if (e.Property == GpuValuesProperty) plot._gpu = newNotifier;
        if (e.Property == RamValuesProperty) plot._ram = newNotifier;
        if (e.Property == VramValuesProperty) plot._vram = newNotifier;
        plot.InvalidateVisual();
    }

    private void OnCollectionChanged(object? sender, NotifyCollectionChangedEventArgs e) =>
        InvalidateVisual();

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);
        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 4 || height < 4)
            return;

        var minorGridPen = MakePen(Color.FromArgb(0x32, 0x25, 0x83, 0x2B), 0.45);
        var majorGridPen = MakePen(Color.FromArgb(0x68, 0x25, 0x83, 0x2B), 0.65);
        var centerGridPen = MakePen(Color.FromArgb(0x9A, 0x36, 0xA6, 0x40), 0.8);

        // A 10 x 8 instrument graticule. Major divisions match the external percentage scale.
        for (var row = 1; row < 8; row++)
        {
            var y = Math.Round(row * (height - 1) / 8.0) + 0.5;
            var pen = row == 4 ? centerGridPen : row % 2 == 0 ? majorGridPen : minorGridPen;
            dc.DrawLine(pen, new Point(0, y), new Point(width, y));
        }

        for (var column = 1; column < 10; column++)
        {
            var x = Math.Round(column * (width - 1) / 10.0) + 0.5;
            var pen = column == 5 ? centerGridPen : column % 2 == 0 ? majorGridPen : minorGridPen;
            dc.DrawLine(pen, new Point(x, 0), new Point(x, height));
        }

        dc.PushClip(new RectangleGeometry(new Rect(1, 1, width - 2, height - 2)));
        DrawSeries(dc, CpuValues, Color.FromRgb(0x43, 0xF4, 0x3A), width, height, 1.15);
        DrawSeries(dc, GpuValues, Color.FromRgb(0xA0, 0xFF, 0x78), width, height, 1.0);
        DrawSeries(dc, RamValues, Color.FromRgb(0x53, 0xB8, 0x4A), width, height, 1.0);
        DrawSeries(dc, VramValues, Color.FromRgb(0x2B, 0x8F, 0x27), width, height, 1.0);
        dc.Pop();
    }

    private static void DrawSeries(DrawingContext dc, IEnumerable<double>? source,
        Color color, double width, double height, double thickness)
    {
        if (source is null)
            return;

        var values = source.Where(double.IsFinite).TakeLast(60).ToArray();
        if (values.Length < 2)
            return;

        var geometry = new StreamGeometry();
        using (var context = geometry.Open())
        {
            var first = ToPoint(0, values[0], values.Length, width, height);
            context.BeginFigure(first, false, false);
            var points = new Point[values.Length - 1];
            for (var i = 1; i < values.Length; i++)
                points[i - 1] = ToPoint(i, values[i], values.Length, width, height);
            context.PolyLineTo(points, true, false);
        }

        geometry.Freeze();
        dc.DrawGeometry(null, MakePen(color, thickness), geometry);
    }

    private static Point ToPoint(int index, double value, int count, double width, double height)
    {
        var x = 1 + index * Math.Max(1, width - 2) / Math.Max(1, count - 1);
        var normalized = Math.Clamp(value / 100.0, 0, 1);
        var y = 1 + (1 - normalized) * Math.Max(1, height - 2);
        return new Point(Math.Round(x) + 0.5, Math.Round(y) + 0.5);
    }

    private static Pen MakePen(Color color, double thickness)
    {
        var pen = new Pen(new SolidColorBrush(color), thickness);
        pen.Freeze();
        return pen;
    }
}
