using System.Collections;
using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class TerminalBarGraph : FrameworkElement
{
    private static readonly Brush BackgroundBrush = CreateBrush(Color.FromRgb(0x01, 0x04, 0x01));
    private static readonly Pen MinorGridPen = CreatePen(Color.FromArgb(0x35, 0x30, 0x7B, 0x38), 0.5, DashStyles.Dot);
    private static readonly Pen MajorGridPen = CreatePen(Color.FromArgb(0x58, 0x26, 0x8C, 0x3D), 0.65);
    private static readonly Pen BaselinePen = CreatePen(Color.FromRgb(0x36, 0xA4, 0x48), 0.8);
    private INotifyCollectionChanged? _observedCollection;

    public TerminalBarGraph()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
        IsHitTestVisible = false;
        Focusable = false;
    }

    public static readonly DependencyProperty ValuesProperty =
        DependencyProperty.Register(
            nameof(Values),
            typeof(IEnumerable),
            typeof(TerminalBarGraph),
            new FrameworkPropertyMetadata(null, OnValuesChanged));

    public static readonly DependencyProperty BarBrushProperty =
        DependencyProperty.Register(
            nameof(BarBrush),
            typeof(Brush),
            typeof(TerminalBarGraph),
            new FrameworkPropertyMetadata(CreateBrush(Color.FromRgb(0x43, 0xF6, 0x5B)),
                FrameworkPropertyMetadataOptions.AffectsRender));

    public IEnumerable? Values
    {
        get => (IEnumerable?)GetValue(ValuesProperty);
        set => SetValue(ValuesProperty, value);
    }

    public Brush BarBrush
    {
        get => (Brush)GetValue(BarBrushProperty);
        set => SetValue(BarBrushProperty, value);
    }

    private static void OnValuesChanged(DependencyObject owner, DependencyPropertyChangedEventArgs args)
    {
        var graph = (TerminalBarGraph)owner;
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
        if (width <= 2 || height <= 2)
            return;

        var bounds = new Rect(0, 0, width, height);
        drawingContext.DrawRectangle(BackgroundBrush, null, bounds);
        drawingContext.PushClip(new RectangleGeometry(bounds));

        // Three calibrated bands keep the miniature graph readable at 28 px high.
        for (var band = 1; band <= 3; band++)
        {
            var y = Math.Round(height * band / 4.0) + 0.5;
            drawingContext.DrawLine(band == 2 ? MajorGridPen : MinorGridPen,
                new Point(0, y), new Point(width, y));
        }

        var samples = ReadValues(Values);
        if (samples.Count == 0)
        {
            drawingContext.DrawLine(BaselinePen,
                new Point(0, height - 0.5), new Point(width, height - 0.5));
            drawingContext.Pop();
            return;
        }

        const int maximumBars = 32;
        var barCount = Math.Min(maximumBars, samples.Count);
        var slotWidth = width / barCount;
        var gap = slotWidth >= 5 ? 1.0 : 0.0;
        var barWidth = Math.Max(1.0, Math.Floor(slotWidth - gap));
        var plotHeight = Math.Max(1.0, height - 3.0);
        var activeBrush = BarBrush ?? Brushes.LimeGreen;
        var activeColor = activeBrush is SolidColorBrush solid
            ? solid.Color
            : Color.FromRgb(0x43, 0xF6, 0x5B);
        var dimBrush = activeBrush is SolidColorBrush
            ? CreateBrush(Color.FromArgb(0xC8, activeColor.R, activeColor.G, activeColor.B))
            : activeBrush;
        var peakColor = Color.FromRgb(
            (byte)Math.Min(255, activeColor.R + (255 - activeColor.R) * 0.38),
            (byte)Math.Min(255, activeColor.G + (255 - activeColor.G) * 0.38),
            (byte)Math.Min(255, activeColor.B + (255 - activeColor.B) * 0.38));
        var peakPen = CreatePen(Color.FromArgb(0xE8, peakColor.R, peakColor.G, peakColor.B), 0.8);

        for (var bar = 0; bar < barCount; bar++)
        {
            var start = (int)Math.Floor(bar * samples.Count / (double)barCount);
            var end = Math.Max(start + 1,
                (int)Math.Floor((bar + 1) * samples.Count / (double)barCount));
            end = Math.Min(end, samples.Count);

            var total = 0.0;
            var peak = 0.0;
            var bucketCount = 0;
            for (var index = start; index < end; index++)
            {
                var sample = samples[index];
                total += sample;
                peak = Math.Max(peak, sample);
                bucketCount++;
            }

            if (bucketCount == 0)
                continue;

            // The column body is the bucket average; the cap preserves its observed peak.
            var average = total / bucketCount;
            var averageHeight = Math.Round(average / 100.0 * plotHeight);
            var peakHeight = Math.Round(peak / 100.0 * plotHeight);
            var x = Math.Floor(bar * slotWidth);
            var y = height - 2.0 - averageHeight;

            // Two-pixel phosphor cells with one-pixel gaps reproduce segmented VFD bars.
            const double cellHeight = 2.0;
            const double cellPitch = 3.0;
            var cells = (int)Math.Floor(Math.Max(0, averageHeight + 1) / cellPitch);
            for (var cell = 0; cell < cells; cell++)
            {
                var cellY = height - 2.0 - (cell + 1) * cellPitch + 1.0;
                drawingContext.DrawRectangle(dimBrush, null,
                    new Rect(x, cellY, barWidth, cellHeight));
            }

            if (averageHeight > 0 && cells == 0)
                drawingContext.DrawRectangle(dimBrush, null,
                    new Rect(x, Math.Max(1, y), barWidth, Math.Min(averageHeight, cellHeight)));

            if (peakHeight > 0)
            {
                var peakY = Math.Max(1, height - 2.0 - peakHeight);
                drawingContext.DrawLine(peakPen,
                    new Point(x, peakY + 0.5),
                    new Point(Math.Min(width, x + barWidth), peakY + 0.5));
            }
        }

        drawingContext.DrawLine(BaselinePen,
            new Point(0, height - 0.5), new Point(width, height - 0.5));
        drawingContext.Pop();
    }

    private static List<double> ReadValues(IEnumerable? source)
    {
        var values = new List<double>(128);
        if (source is null)
            return values;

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
                        values.Add(Math.Clamp(value, 0, 100));
                }
                catch (FormatException) { }
                catch (InvalidCastException) { }
                catch (OverflowException) { }
            }
        }
        catch (InvalidOperationException) { }
        catch (ArgumentException) { }
        catch (NotSupportedException) { }

        return values;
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
