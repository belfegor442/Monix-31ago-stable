using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class ReferenceBarGraph : FrameworkElement
{
    private static readonly Brush BarBrush = CreateBrush(Color.FromRgb(0x43, 0xF4, 0x3A));
    private static readonly Brush DimBarBrush = CreateBrush(Color.FromArgb(0xB8, 0x43, 0xF4, 0x3A));
    private static readonly Pen MinorGridPen = CreatePen(Color.FromArgb(0x28, 0x32, 0x9A, 0x3B), 0.45, DashStyles.Dot);
    private static readonly Pen MajorGridPen = CreatePen(Color.FromArgb(0x65, 0x32, 0x9A, 0x3B), 0.65);
    private static readonly Pen PeakPen = CreatePen(Color.FromArgb(0xE0, 0xB8, 0xFF, 0xB0), 0.7);
    private static readonly Pen BaselinePen = CreatePen(Color.FromRgb(0x2C, 0x8B, 0x38), 0.75);

    public static readonly DependencyProperty ValuesProperty =
        DependencyProperty.Register(nameof(Values), typeof(IEnumerable<double>), typeof(ReferenceBarGraph),
            new FrameworkPropertyMetadata(null, OnValuesChanged));

    public IEnumerable<double>? Values
    {
        get => (IEnumerable<double>?)GetValue(ValuesProperty);
        set => SetValue(ValuesProperty, value);
    }

    public ReferenceBarGraph()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
        IsHitTestVisible = false;
        Focusable = false;
    }

    private static void OnValuesChanged(DependencyObject d, DependencyPropertyChangedEventArgs e)
    {
        if (e.OldValue is INotifyCollectionChanged oldValues)
            oldValues.CollectionChanged -= ((ReferenceBarGraph)d).OnCollectionChanged;
        if (e.NewValue is INotifyCollectionChanged newValues)
            newValues.CollectionChanged += ((ReferenceBarGraph)d).OnCollectionChanged;
        ((ReferenceBarGraph)d).InvalidateVisual();
    }

    private void OnCollectionChanged(object? sender, NotifyCollectionChangedEventArgs e) =>
        InvalidateVisual();

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);
        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 3 || height < 3)
            return;

        var bounds = new Rect(0, 0, width, height);
        dc.PushClip(new RectangleGeometry(bounds));

        // A subdued percentage graticule remains visible without competing with the signal.
        dc.DrawLine(MinorGridPen, new Point(0, height * 0.25), new Point(width, height * 0.25));
        dc.DrawLine(MajorGridPen, new Point(0, height * 0.5), new Point(width, height * 0.5));
        dc.DrawLine(MinorGridPen, new Point(0, height * 0.75), new Point(width, height * 0.75));

        var values = Values?.Where(double.IsFinite).Select(value => Math.Clamp(value, 0, 100))
            .TakeLast(72).ToArray() ?? [];
        if (values.Length == 0)
        {
            dc.DrawLine(BaselinePen, new Point(0, height - 0.5), new Point(width, height - 0.5));
            dc.Pop();
            return;
        }

        const int maximumBars = 36;
        var barCount = Math.Min(maximumBars, values.Length);
        var slotWidth = width / barCount;
        var gap = slotWidth >= 5 ? 1.0 : 0.0;
        var barWidth = Math.Max(0.8, Math.Floor(slotWidth - gap));
        var plotHeight = Math.Max(1, height - 2.0);

        for (var bar = 0; bar < barCount; bar++)
        {
            var start = (int)Math.Floor(bar * values.Length / (double)barCount);
            var end = Math.Max(start + 1,
                (int)Math.Floor((bar + 1) * values.Length / (double)barCount));
            end = Math.Min(end, values.Length);

            var total = 0.0;
            var peak = 0.0;
            var count = 0;
            for (var index = start; index < end; index++)
            {
                total += values[index];
                peak = Math.Max(peak, values[index]);
                count++;
            }

            if (count == 0)
                continue;

            var averageHeight = Math.Round(total / count / 100.0 * plotHeight);
            var peakHeight = Math.Round(peak / 100.0 * plotHeight);
            var x = Math.Floor(bar * slotWidth);

            // Segmented phosphor columns show the bucket average.
            const double segmentHeight = 2.0;
            const double segmentPitch = 3.0;
            var segments = (int)Math.Floor((averageHeight + 0.5) / segmentPitch);
            for (var segment = 0; segment < segments; segment++)
            {
                var y = height - 1.5 - (segment + 1) * segmentPitch + 1.0;
                dc.DrawRectangle(DimBarBrush, null,
                    new Rect(x, y, barWidth, segmentHeight));
            }

            // The brighter cap preserves the maximum seen inside a compressed bucket.
            if (peakHeight > 0)
            {
                var peakY = Math.Max(0.5, height - 1.5 - peakHeight);
                dc.DrawLine(PeakPen, new Point(x, peakY), new Point(Math.Min(width, x + barWidth), peakY));
            }
        }

        dc.DrawLine(BaselinePen, new Point(0, height - 0.5), new Point(width, height - 0.5));
        dc.Pop();
    }

    private static Brush CreateBrush(Color color)
    {
        var brush = new SolidColorBrush(color);
        brush.Freeze();
        return brush;
    }

    private static Pen CreatePen(Color color, double thickness, DashStyle? dashStyle = null)
    {
        var pen = new Pen(CreateBrush(color), thickness);
        if (dashStyle is not null)
            pen.DashStyle = dashStyle;
        pen.Freeze();
        return pen;
    }
}
