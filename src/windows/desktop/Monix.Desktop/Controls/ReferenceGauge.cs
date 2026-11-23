using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class ReferenceGauge : FrameworkElement
{
    public static readonly DependencyProperty ValueProperty =
        DependencyProperty.Register(nameof(Value), typeof(double), typeof(ReferenceGauge),
            new FrameworkPropertyMetadata(0.0, FrameworkPropertyMetadataOptions.AffectsRender));

    public double Value
    {
        get => (double)GetValue(ValueProperty);
        set => SetValue(ValueProperty, value);
    }

    public ReferenceGauge()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
    }

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);
        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 4 || height < 3)
            return;

        const int segments = 24;
        const double gap = 2;
        var segmentWidth = (width - (segments - 1) * gap) / segments;
        var active = (int)Math.Round(Math.Clamp(Value, 0, 100) / 100.0 * segments);
        var inactive = new SolidColorBrush(Color.FromRgb(0x0B, 0x25, 0x0D));
        var lit = new SolidColorBrush(Color.FromRgb(0x43, 0xF4, 0x3A));
        var edge = new Pen(new SolidColorBrush(Color.FromRgb(0x2B, 0x8F, 0x27)), 0.55);
        inactive.Freeze();
        lit.Freeze();
        edge.Freeze();

        for (var i = 0; i < segments; i++)
        {
            var rect = new Rect(Math.Round(i * (segmentWidth + gap)), 1,
                Math.Max(1, Math.Floor(segmentWidth)), Math.Max(1, height - 2));
            dc.DrawRectangle(i < active ? lit : inactive, edge, rect);
        }
    }
}
