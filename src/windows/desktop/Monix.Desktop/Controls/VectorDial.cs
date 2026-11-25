using System;
using System.Windows;
using System.Windows.Media;

namespace Monix.Desktop.Controls;

/// <summary>
/// A compact vector meter inspired by analogue measurement instruments.
/// It renders its own calibrated scale, swept arc and pointer; no bitmap artwork is used.
/// </summary>
public sealed class VectorDial : FrameworkElement
{
    public static readonly DependencyProperty ValueProperty =
        DependencyProperty.Register(
            nameof(Value),
            typeof(double),
            typeof(VectorDial),
            new FrameworkPropertyMetadata(0d, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty TrackBrushProperty =
        DependencyProperty.Register(
            nameof(TrackBrush),
            typeof(Brush),
            typeof(VectorDial),
            new FrameworkPropertyMetadata(Brushes.DarkSlateGray, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty ValueBrushProperty =
        DependencyProperty.Register(
            nameof(ValueBrush),
            typeof(Brush),
            typeof(VectorDial),
            new FrameworkPropertyMetadata(Brushes.Cyan, FrameworkPropertyMetadataOptions.AffectsRender));

    public static readonly DependencyProperty NeedleBrushProperty =
        DependencyProperty.Register(
            nameof(NeedleBrush),
            typeof(Brush),
            typeof(VectorDial),
            new FrameworkPropertyMetadata(Brushes.White, FrameworkPropertyMetadataOptions.AffectsRender));

    public VectorDial()
    {
        IsHitTestVisible = false;
        Focusable = false;
        SnapsToDevicePixels = true;
        RenderOptions.SetEdgeMode(this, EdgeMode.Aliased);
        MinWidth = 72;
        MinHeight = 72;
    }

    public double Value
    {
        get => (double)GetValue(ValueProperty);
        set => SetValue(ValueProperty, value);
    }

    public Brush TrackBrush
    {
        get => (Brush)GetValue(TrackBrushProperty);
        set => SetValue(TrackBrushProperty, value);
    }

    public Brush ValueBrush
    {
        get => (Brush)GetValue(ValueBrushProperty);
        set => SetValue(ValueBrushProperty, value);
    }

    public Brush NeedleBrush
    {
        get => (Brush)GetValue(NeedleBrushProperty);
        set => SetValue(NeedleBrushProperty, value);
    }

    protected override Size MeasureOverride(Size availableSize)
    {
        var width = double.IsInfinity(availableSize.Width) ? 176 : availableSize.Width;
        var height = double.IsInfinity(availableSize.Height) ? 176 : availableSize.Height;
        var side = Math.Max(72, Math.Min(width, height));
        return new Size(side, side);
    }

    protected override void OnRender(DrawingContext drawingContext)
    {
        base.OnRender(drawingContext);

        var width = ActualWidth;
        var height = ActualHeight;
        if (width < 24 || height < 24)
            return;

        var center = new Point(width * 0.5, height * 0.5);
        var radius = Math.Max(18, Math.Min(width, height) * 0.355);
        var value = Math.Clamp(double.IsFinite(Value) ? Value : 0, 0, 100);

        var bezelPen = new Pen(new SolidColorBrush(Color.FromArgb(0x66, 0x53, 0xD8, 0xE6)), 1.0);
        var innerPen = new Pen(new SolidColorBrush(Color.FromArgb(0x45, 0x53, 0xD8, 0xE6)), 0.8);
        var trackPen = new Pen(TrackBrush, Math.Max(3.2, radius * 0.085))
        {
            StartLineCap = PenLineCap.Round,
            EndLineCap = PenLineCap.Round
        };
        var activePen = new Pen(ValueBrush, Math.Max(3.2, radius * 0.085))
        {
            StartLineCap = PenLineCap.Round,
            EndLineCap = PenLineCap.Round
        };
        var tickPen = new Pen(ValueBrush, 0.9);
        var needlePen = new Pen(NeedleBrush, Math.Max(1.3, radius * 0.018))
        {
            StartLineCap = PenLineCap.Round,
            EndLineCap = PenLineCap.Round
        };

        drawingContext.DrawEllipse(null, bezelPen, center, radius + 16, radius + 16);
        drawingContext.DrawEllipse(null, innerPen, center, radius * 0.54, radius * 0.54);

        var startAngle = 135.0;
        var fullSweep = 270.0;
        drawingContext.DrawGeometry(null, trackPen, CreateArc(center, radius, startAngle, startAngle + fullSweep));
        if (value > 0.15)
            drawingContext.DrawGeometry(null, activePen, CreateArc(center, radius, startAngle, startAngle + fullSweep * value / 100.0));

        for (var tick = 0; tick <= 20; tick++)
        {
            var angle = (startAngle + fullSweep * tick / 20.0) * Math.PI / 180.0;
            var major = tick % 2 == 0;
            var outerRadius = radius + (major ? 11 : 8);
            var innerRadius = radius + 1;
            var outer = PointOnCircle(center, outerRadius, angle);
            var inner = PointOnCircle(center, innerRadius, angle);
            drawingContext.DrawLine(tickPen, inner, outer);
        }

        var pointerAngle = (startAngle + fullSweep * value / 100.0) * Math.PI / 180.0;
        var pointerEnd = PointOnCircle(center, radius * 0.72, pointerAngle);
        drawingContext.DrawLine(needlePen, center, pointerEnd);
        drawingContext.DrawEllipse(NeedleBrush, null, center, Math.Max(3.5, radius * 0.055), Math.Max(3.5, radius * 0.055));
        drawingContext.DrawEllipse(null, bezelPen, center, radius * 0.095, radius * 0.095);
    }

    private static Geometry CreateArc(Point center, double radius, double startAngle, double endAngle)
    {
        var geometry = new StreamGeometry();
        using (var context = geometry.Open())
        {
            var start = PointOnCircle(center, radius, startAngle * Math.PI / 180.0);
            var end = PointOnCircle(center, radius, endAngle * Math.PI / 180.0);
            context.BeginFigure(start, isFilled: false, isClosed: false);
            context.ArcTo(
                end,
                new Size(radius, radius),
                rotationAngle: 0,
                isLargeArc: endAngle - startAngle > 180,
                sweepDirection: SweepDirection.Clockwise,
                isStroked: true,
                isSmoothJoin: false);
        }

        geometry.Freeze();
        return geometry;
    }

    private static Point PointOnCircle(Point center, double radius, double angle) =>
        new(
            center.X + Math.Cos(angle) * radius,
            center.Y + Math.Sin(angle) * radius);
}