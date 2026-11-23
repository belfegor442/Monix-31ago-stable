using System.Collections.Specialized;
using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class ReferenceBarGraph : FrameworkElement
{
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

        var values = Values?.Where(double.IsFinite).TakeLast(36).ToArray() ?? [];
        var baseline = new Pen(new SolidColorBrush(Color.FromRgb(0x1A, 0x63, 0x22)), 0.75);
        baseline.Freeze();
        dc.DrawLine(baseline, new Point(0, height - 0.5), new Point(width, height - 0.5));

        if (values.Length == 0)
            return;

        const double gap = 2.0;
        var barWidth = Math.Max(1.0, (width - gap * (values.Length - 1)) / values.Length);
        var brush = new SolidColorBrush(Color.FromRgb(0x43, 0xF4, 0x3A));
        brush.Freeze();

        for (var i = 0; i < values.Length; i++)
        {
            var normalized = Math.Clamp(values[i] / 100.0, 0, 1);
            var barHeight = Math.Max(1, Math.Round(normalized * (height - 2)));
            var x = Math.Round(i * (barWidth + gap));
            var y = Math.Round(height - barHeight);
            dc.DrawRectangle(brush, null, new Rect(x, y, Math.Max(1, Math.Floor(barWidth)), barHeight));
        }
    }
}
