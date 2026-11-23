using System.Collections;
using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;
using System.Windows.Threading;

namespace Monix.Desktop.Controls;

public sealed class TerminalBarGraph : FrameworkElement
{
    private static readonly Brush BackgroundBrush = CreateBrush(Color.FromRgb(0x01, 0x04, 0x01));
    private static readonly Pen GridPen = CreatePen(Color.FromRgb(0x12, 0x37, 0x1B), 0.5);
    private static readonly Pen BaselinePen = CreatePen(Color.FromRgb(0x26, 0x8C, 0x3D), 0.67);
    private static readonly DateTime AnimationEpochUtc = DateTime.UtcNow;
    private readonly DispatcherTimer _animationTimer;
    private INotifyCollectionChanged? _observedCollection;

    public TerminalBarGraph()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
        _animationTimer = new DispatcherTimer(DispatcherPriority.Render)
        {
            Interval = TimeSpan.FromMilliseconds(90)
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

        drawingContext.DrawRectangle(BackgroundBrush, null, new Rect(0, 0, width, height));
        for (var band = 1; band <= 2; band++)
        {
            var y = Math.Round(height * band / 3.0) + 0.5;
            drawingContext.DrawLine(GridPen, new Point(0, y), new Point(width, y));
        }

        var samples = ReadValues(Values);
        if (samples.Count == 0)
        {
            drawingContext.DrawLine(BaselinePen, new Point(0, height - 1), new Point(width, height - 1));
            return;
        }

        const int maximumBars = 30;
        var barCount = Math.Min(maximumBars, samples.Count);
        var slotWidth = Math.Max(1, width / barCount);
        var gap = slotWidth >= 5 ? 1.0 : 0.0;
        var barWidth = Math.Max(1, Math.Floor(slotWidth - gap));
        var plotHeight = Math.Max(1, height - 3);
        var brush = BarBrush ?? Brushes.LimeGreen;

        for (var bar = 0; bar < barCount; bar++)
        {
            var start = (int)Math.Floor(bar * samples.Count / (double)barCount);
            var end = Math.Max(start + 1, (int)Math.Floor((bar + 1) * samples.Count / (double)barCount));
            end = Math.Min(end, samples.Count);
            var sample = samples.Skip(start).Take(end - start).Max();
            var normalized = Math.Clamp(sample / 100.0, 0, 1);
            var barHeight = Math.Max(normalized > 0 ? 1 : 0, Math.Round(normalized * plotHeight));
            if (barHeight <= 0)
                continue;

            var x = Math.Floor(bar * slotWidth);
            var y = Math.Floor(height - 2 - barHeight);
            drawingContext.DrawRectangle(brush, null, new Rect(x, y, barWidth, barHeight));
        }

        var elapsed = (DateTime.UtcNow - AnimationEpochUtc).TotalSeconds;
        var phase = (elapsed % 2.1) / 2.1;
        var sweepX = Math.Clamp(phase * width, 0, width - 1);
        var phosphor = BarBrush is SolidColorBrush solid
            ? solid.Color
            : Color.FromRgb(0x43, 0xF6, 0x5B);
        var sweepGlow = new Pen(CreateBrush(Color.FromArgb(0x1A, phosphor.R, phosphor.G, phosphor.B)), 2.4);
        sweepGlow.Freeze();
        var sweepCore = new Pen(CreateBrush(Color.FromArgb(0x50, phosphor.R, phosphor.G, phosphor.B)), 0.65);
        sweepCore.Freeze();
        drawingContext.DrawLine(sweepGlow, new Point(sweepX, 1), new Point(sweepX, height - 1));
        drawingContext.DrawLine(sweepCore, new Point(sweepX, 1), new Point(sweepX, height - 1));

        drawingContext.DrawLine(BaselinePen,
            new Point(0, height - 0.5),
            new Point(width, height - 0.5));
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
        }
        catch (ArgumentException)
        {
        }
        catch (NotSupportedException)
        {
        }

        return values;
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