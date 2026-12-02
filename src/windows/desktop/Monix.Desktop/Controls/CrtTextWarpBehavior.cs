using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Media3D;

namespace Monix.Desktop.Controls;

/// <summary>
/// Attaches an independent shader to each TextBlock and supplies its true
/// horizontal coordinates inside the complete application surface. Text
/// follows one continuous CRT curve; panels, graphs and backgrounds stay flat.
/// </summary>
public static class CrtTextWarpBehavior
{
    public static readonly DependencyProperty IsEnabledProperty =
        DependencyProperty.RegisterAttached(
            "IsEnabled",
            typeof(bool),
            typeof(CrtTextWarpBehavior),
            new FrameworkPropertyMetadata(false, OnIsEnabledChanged));

    public static void SetIsEnabled(DependencyObject element, bool value) =>
        element.SetValue(IsEnabledProperty, value);

    public static bool GetIsEnabled(DependencyObject element) =>
        (bool)element.GetValue(IsEnabledProperty);

    private static void OnIsEnabledChanged(DependencyObject dependencyObject, DependencyPropertyChangedEventArgs e)
    {
        if (dependencyObject is not FrameworkElement root)
            return;

        if ((bool)e.NewValue)
        {
            root.Loaded += Root_Loaded;
            root.Unloaded += Root_Unloaded;

            if (root.IsLoaded)
                AttachLayoutTracking(root);
        }
        else
        {
            root.Loaded -= Root_Loaded;
            root.Unloaded -= Root_Unloaded;
            root.LayoutUpdated -= Root_LayoutUpdated;
        }
    }

    private static void Root_Loaded(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement root)
            AttachLayoutTracking(root);
    }

    private static void Root_Unloaded(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement root)
            root.LayoutUpdated -= Root_LayoutUpdated;
    }

    private static void AttachLayoutTracking(FrameworkElement root)
    {
        root.LayoutUpdated -= Root_LayoutUpdated;
        root.LayoutUpdated += Root_LayoutUpdated;
        UpdateTextTree(root);
    }

    private static void Root_LayoutUpdated(object? sender, EventArgs e)
    {
        if (sender is FrameworkElement root)
            UpdateTextTree(root);
    }

    private static void UpdateTextTree(FrameworkElement root)
    {
        var surfaceWidth = root.ActualWidth;
        if (surfaceWidth < 2)
            return;

        Visit(root, root, surfaceWidth);
    }

    private static void Visit(DependencyObject node, FrameworkElement root, double surfaceWidth)
    {
        var childCount = VisualTreeHelper.GetChildrenCount(node);

        for (var index = 0; index < childCount; index++)
        {
            var child = VisualTreeHelper.GetChild(node, index);

            if (child is TextBlock textBlock)
                UpdateTextBlock(textBlock, root, surfaceWidth);

            if (child is Visual or Visual3D)
                Visit(child, root, surfaceWidth);
        }
    }

    private static void UpdateTextBlock(TextBlock textBlock, FrameworkElement root, double surfaceWidth)
    {
        var width = textBlock.ActualWidth;
        var height = textBlock.ActualHeight;
        if (width < 2 || height < 2 || textBlock.Visibility != Visibility.Visible)
            return;

        Point origin;
        double renderedWidth;
        double renderedHeight;

        try
        {
            var transform = textBlock.TransformToAncestor(root);
            origin = transform.Transform(new Point(0, 0));
            var right = transform.Transform(new Point(width, 0));
            var bottom = transform.Transform(new Point(0, height));
            renderedWidth = Math.Abs(right.X - origin.X);
            renderedHeight = Math.Abs(bottom.Y - origin.Y);
        }
        catch (InvalidOperationException)
        {
            return;
        }

        if (renderedWidth < 2 || renderedHeight < 2)
            return;

        if (textBlock.Effect is not null and not CrtTextWarpEffect)
            return;

        var effect = textBlock.Effect as CrtTextWarpEffect;
        if (effect is null)
        {
            effect = new CrtTextWarpEffect();
            textBlock.Effect = effect;
        }

        // Screen-relative strength keeps the curve proportional at different
        // window sizes while remaining independent of each label's own width.
        var warpPixels = Math.Clamp(surfaceWidth * 0.0065d, 4.5d, 11.0d);
        var shearPixels = Math.Clamp(surfaceWidth * 0.0022d, 1.5d, 3.8d);

        SetIfChanged(effect, CrtTextWarpEffect.WarpPixelsProperty, warpPixels);
        SetIfChanged(effect, CrtTextWarpEffect.ShearPixelsProperty, shearPixels);
        SetIfChanged(effect, CrtTextWarpEffect.ScreenOriginXProperty, origin.X);
        SetIfChanged(effect, CrtTextWarpEffect.ElementWidthProperty, renderedWidth);
        SetIfChanged(effect, CrtTextWarpEffect.SurfaceWidthProperty, surfaceWidth);
        SetIfChanged(effect, CrtTextWarpEffect.ElementHeightProperty, renderedHeight);
    }

    private static void SetIfChanged(DependencyObject target, DependencyProperty property, double value)
    {
        var current = (double)target.GetValue(property);
        if (Math.Abs(current - value) > 0.05d)
            target.SetValue(property, value);
    }
}
