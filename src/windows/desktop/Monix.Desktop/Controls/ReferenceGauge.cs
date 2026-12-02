using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

public sealed class ReferenceGauge : FrameworkElement
{
    private const int SegmentCount = 24;

    public static readonly DependencyProperty ValueProperty =
        DependencyProperty.Register(nameof(Value), typeof(double), typeof(ReferenceGauge),
            new FrameworkPropertyMetadata(0.0, FrameworkPropertyMetadataOptions.AffectsRender));

    private static readonly Brush InactiveBrush = CreateBrush(Color.FromRgb(0x0A, 0x1D, 0x0C));
    private static readonly Pen InactiveEdgePen = CreatePen(Color.FromArgb(0x90, 0x25, 0x59, 0x2B), 0.55);
    private static readonly Pen GreenEdgePen = CreatePen(Color.FromArgb(0xD0, 0x43, 0xF4, 0x3A), 0.55);
    private static readonly Pen AmberEdgePen = CreatePen(Color.FromArgb(0xD0, 0xFF, 0xB5, 0x42), 0.55);
    private static readonly Pen RedEdgePen = CreatePen(Color.FromArgb(0xD0, 0xFF, 0x55, 0x48), 0.55);
    private static readonly Pen SegmentHighlightPen = CreatePen(Color.FromArgb(0x82, 0xF2, 0xFF, 0xE8), 0.55);
    private static readonly Brush GreenBrush = CreateBrush(Color.FromRgb(0x43, 0xF4, 0x3A));
    private static readonly Brush AmberBrush = CreateBrush(Color.FromRgb(0xFF, 0xB5, 0x42));
    private static readonly Brush RedBrush = CreateBrush(Color.FromRgb(0xFF, 0x55, 0x48));
    private static readonly Pen ThresholdPen = CreatePen(Color.FromArgb(0xA0, 0xB6, 0xC8, 0xA8), 0.65, DashStyles.Dot);

    public double Value
    {
        get => (double)GetValue(ValueProperty);
        set => SetValue(ValueProperty, value);
    }

    public ReferenceGauge()
    {
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        SnapsToDevicePixels = true;
        IsHitTestVisible = false;
        Focusable = false;
    }

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);

        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 4 || height < 4)
            return;

        var value = Math.Clamp(double.IsFinite(Value) ? Value : 0, 0, 100);
        var activeCount = (int)Math.Round(value / 100.0 * SegmentCount,
            MidpointRounding.AwayFromZero);

        var gap = Math.Clamp(width / 150.0, 1.0, 2.0);
        var horizontalInset = 1.0;
        var segmentWidth = (width - horizontalInset * 2 - gap * (SegmentCount - 1)) / SegmentCount;
        var segmentHeight = Math.Max(1.0, height - 2.0);
        var y = Math.Round((height - segmentHeight) * 0.5) + 0.5;

        for (var index = 0; index < SegmentCount; index++)
        {
            var x = Math.Round(horizontalInset + index * (segmentWidth + gap)) + 0.5;
            var rect = new Rect(x, y, Math.Max(0.6, Math.Floor(segmentWidth)), segmentHeight);

            if (index >= activeCount)
            {
                dc.DrawRectangle(InactiveBrush, InactiveEdgePen, rect);
                continue;
            }

            var threshold = (index + 1) * 100.0 / SegmentCount;
            var brush = threshold >= 90 ? RedBrush : threshold >= 70 ? AmberBrush : GreenBrush;
            var edge = threshold >= 90 ? RedEdgePen : threshold >= 70 ? AmberEdgePen : GreenEdgePen;
            dc.DrawRectangle(brush, edge, rect);

            // A narrow upper glint gives each illuminated cell the hard-edged phosphor look.
            dc.DrawLine(SegmentHighlightPen, new Point(rect.Left + 0.5, rect.Top + 0.5),
                new Point(rect.Right - 0.5, rect.Top + 0.5));
        }

        // Calibrated warning notches: they do not obscure the illuminated cells.
        foreach (var boundary in new[] { 0.70, 0.90 })
        {
            var markerX = horizontalInset + Math.Round(SegmentCount * boundary) * (segmentWidth + gap) - gap * 0.5;
            if (markerX > 1 && markerX < width - 1)
            {
                dc.DrawLine(ThresholdPen, new Point(markerX, 0), new Point(markerX, 2));
                dc.DrawLine(ThresholdPen, new Point(markerX, height - 2), new Point(markerX, height));
            }
        }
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
