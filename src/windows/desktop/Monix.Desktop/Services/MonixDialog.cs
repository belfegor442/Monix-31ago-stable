using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;

namespace Monix.Desktop.Services;

/// <summary>
/// Monix-owned modal dialog styled for the Gridline 86 phosphor interface.
/// </summary>
public static class MonixDialog
{
    private static readonly Brush Surface = MakeBrush(0, 0, 0);
    private static readonly Brush Panel = MakeBrush(3, 7, 4);
    private static readonly Brush Line = MakeBrush(36, 74, 48);
    private static readonly Brush Text = MakeBrush(152, 221, 162);
    private static readonly Brush Muted = MakeBrush(93, 154, 107);
    private static readonly Brush Green = MakeBrush(128, 186, 115);
    private static readonly Brush Bright = MakeBrush(200, 246, 206);
    private static readonly Brush Amber = MakeBrush(230, 201, 109);
    private static readonly Brush Red = MakeBrush(242, 107, 114);

    private static readonly FontFamily TerminalFont = new(
        "pack://application:,,,/Monix.Desktop;component/Assets/Fonts/TerminusTTF-4.46.0.ttf#Terminus");

    private static SolidColorBrush MakeBrush(byte r, byte g, byte b)
    {
        var brush = new SolidColorBrush(Color.FromRgb(r, g, b));
        brush.Freeze();
        return brush;
    }

    public static MessageBoxResult Show(
        string message,
        string caption = "MONIX",
        MessageBoxButton buttons = MessageBoxButton.OK,
        MessageBoxImage image = MessageBoxImage.None) =>
        Show(Application.Current?.Windows.OfType<Window>().FirstOrDefault(window => window.IsActive),
            message, caption, buttons, image);

    public static MessageBoxResult Show(
        Window? owner,
        string message,
        string caption = "MONIX",
        MessageBoxButton buttons = MessageBoxButton.OK,
        MessageBoxImage image = MessageBoxImage.None)
    {
        var (accent, symbol, category, detail) = image switch
        {
            MessageBoxImage.Error or MessageBoxImage.Hand or MessageBoxImage.Stop =>
                (Red, "!", "ERROR", "THE REQUESTED OPERATION COULD NOT BE COMPLETED"),
            MessageBoxImage.Warning or MessageBoxImage.Exclamation =>
                (Amber, "!", "WARNING", "REVIEW THIS MESSAGE BEFORE CONTINUING"),
            MessageBoxImage.Question =>
                (Green, "?", "CONFIRMATION", "SELECT AN ACTION TO CONTINUE"),
            MessageBoxImage.Information or MessageBoxImage.Asterisk =>
                (Green, "i", "INFORMATION", "MONIX SYSTEM MESSAGE"),
            _ => (Green, ">", "SYSTEM MESSAGE", "MONIX APPLICATION")
        };

        var displayCaption = string.IsNullOrWhiteSpace(caption) ? "SYSTEM MESSAGE" : caption.Trim();
        const string appCaptionPrefix = "MONIX |";
        if (displayCaption.StartsWith(appCaptionPrefix, StringComparison.OrdinalIgnoreCase))
            displayCaption = displayCaption[appCaptionPrefix.Length..].Trim();
        var dialog = new Window
        {
            Title = string.IsNullOrWhiteSpace(caption) ? "MONIX" : caption,
            Width = 660,
            MinWidth = 520,
            MaxWidth = 760,
            MinHeight = 170,
            SizeToContent = SizeToContent.Height,
            MaxHeight = Math.Max(300, SystemParameters.WorkArea.Height * 0.72),
            WindowStyle = WindowStyle.None,
            ResizeMode = ResizeMode.NoResize,
            ShowInTaskbar = false,
            ShowActivated = true,
            Background = Surface,
            BorderBrush = Line,
            BorderThickness = new Thickness(1),
            Owner = owner,
            WindowStartupLocation = owner is null
                ? WindowStartupLocation.CenterScreen
                : WindowStartupLocation.CenterOwner,
            FontFamily = TerminalFont,
            FontSize = 14,
            Foreground = Text,
            SnapsToDevicePixels = true,
            UseLayoutRounding = true
        };

        TextOptions.SetTextFormattingMode(dialog, TextFormattingMode.Display);
        TextOptions.SetTextRenderingMode(dialog, TextRenderingMode.Aliased);

        var root = new Grid { Background = Surface };
        root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(3) });
        root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(42) });
        root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
        root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(56) });

        root.Children.Add(new Border { Background = accent });

        var header = new Grid
        {
            Background = Panel,
            Height = 42,
            Margin = new Thickness(0),
            SnapsToDevicePixels = true
        };
        header.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        header.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        header.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

        var brand = new TextBlock
        {
            Text = "MONIX",
            Foreground = Bright,
            FontFamily = TerminalFont,
            FontSize = 17,
            Margin = new Thickness(20, 0, 14, 0),
            VerticalAlignment = VerticalAlignment.Center
        };
        header.Children.Add(brand);

        var headerCaption = new TextBlock
        {
            Text = "// " + displayCaption.ToUpperInvariant(),
            Foreground = Text,
            FontFamily = TerminalFont,
            FontSize = 13,
            VerticalAlignment = VerticalAlignment.Center,
            TextTrimming = TextTrimming.CharacterEllipsis,
            Margin = new Thickness(0, 0, 16, 0)
        };
        Grid.SetColumn(headerCaption, 1);
        header.Children.Add(headerCaption);

        var headerState = new TextBlock
        {
            Text = category,
            Foreground = accent,
            FontFamily = TerminalFont,
            FontSize = 12,
            VerticalAlignment = VerticalAlignment.Center,
            Margin = new Thickness(8, 0, 20, 0)
        };
        Grid.SetColumn(headerState, 2);
        header.Children.Add(headerState);

        header.MouseLeftButtonDown += (_, e) =>
        {
            if (e.ButtonState == MouseButtonState.Pressed)
                dialog.DragMove();
        };
        Grid.SetRow(header, 1);
        root.Children.Add(header);

        var content = new Grid
        {
            Background = Surface,
            MinHeight = 52,
            Margin = new Thickness(16, 8, 18, 8)
        };
        content.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(42) });
        content.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

        var icon = new TextBlock
        {
            Text = symbol,
            Foreground = accent,
            FontFamily = TerminalFont,
            FontSize = 24,
            VerticalAlignment = VerticalAlignment.Top,
            HorizontalAlignment = HorizontalAlignment.Left,
            Margin = new Thickness(0, 0, 8, 0)
        };
        content.Children.Add(icon);

        var messagePanel = new StackPanel
        {
            Margin = new Thickness(4, 0, 0, 0),
            VerticalAlignment = VerticalAlignment.Top
        };

        messagePanel.Children.Add(new TextBlock
        {
            Text = detail,
            Foreground = Muted,
            FontFamily = TerminalFont,
            FontSize = 12,
            TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 0, 0, 8)
        });

        var messageText = new TextBlock
        {
            Text = message ?? string.Empty,
            Foreground = Text,
            FontFamily = TerminalFont,
            FontSize = 15,
            TextWrapping = TextWrapping.Wrap,
            LineHeight = 21
        };

        var messageScroll = new ScrollViewer
        {
            Content = messageText,
            MaxHeight = 260,
            VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
            HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled,
            CanContentScroll = false
        };
        messagePanel.Children.Add(messageScroll);

        Grid.SetColumn(messagePanel, 1);
        content.Children.Add(messagePanel);
        Grid.SetRow(content, 2);
        root.Children.Add(content);

        var footer = new Grid
        {
            Background = Panel,
            MinHeight = 46,
            Margin = new Thickness(0)
        };
        footer.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        footer.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        footer.Children.Add(new Border
        {
            Height = 1,
            Background = Line,
            VerticalAlignment = VerticalAlignment.Top
        });

        footer.Children.Add(new TextBlock
        {
            Text = "MONIX  //  LOCAL SYSTEM DIALOG",
            Foreground = Muted,
            FontFamily = TerminalFont,
            FontSize = 11,
            VerticalAlignment = VerticalAlignment.Center,
            Margin = new Thickness(20, 0, 0, 0)
        });

        var result = MessageBoxResult.None;
        Button? defaultButton = null;
        var actions = new StackPanel
        {
            Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right,
            VerticalAlignment = VerticalAlignment.Center,
            Margin = new Thickness(8, 0, 18, 0)
        };

        void AddAction(string label, MessageBoxResult value, bool highlighted, bool isDefault)
        {
            var button = new Button
            {
                Content = new TextBlock
                {
                    Text = label,
                    Foreground = highlighted ? Surface : Text,
                    FontFamily = TerminalFont,
                    FontSize = 14,
                    TextAlignment = TextAlignment.Center,
                    HorizontalAlignment = HorizontalAlignment.Center,
                    VerticalAlignment = VerticalAlignment.Center
                },
                MinWidth = 104,
                Height = 34,
                Margin = new Thickness(8, 0, 0, 0),
                Padding = new Thickness(14, 3, 14, 3),
                Background = highlighted ? Green : Surface,
                Foreground = highlighted ? Surface : Text,
                BorderBrush = highlighted ? Bright : Line,
                BorderThickness = new Thickness(1),
                FontFamily = TerminalFont,
                FontSize = 14,
                FontWeight = FontWeights.Normal,
                Cursor = Cursors.Hand,
                FocusVisualStyle = null,
                IsDefault = false,
                IsCancel = value == MessageBoxResult.Cancel,
                HorizontalContentAlignment = HorizontalAlignment.Center,
                VerticalContentAlignment = VerticalAlignment.Center
            };

            var actionStyle = new Style(typeof(Button));
            actionStyle.Triggers.Add(new Trigger
            {
                Property = UIElement.IsMouseOverProperty,
                Value = true,
                Setters =
                {
                    new Setter(Control.BorderBrushProperty, Bright)
                }
            });
            actionStyle.Triggers.Add(new Trigger
            {
                Property = System.Windows.Controls.Primitives.ButtonBase.IsPressedProperty,
                Value = true,
                Setters =
                {
                    new Setter(Control.BorderBrushProperty, Bright),
                    new Setter(Control.OpacityProperty, 0.82)
                }
            });
            button.Style = actionStyle;

            button.Click += (_, _) =>
            {
                result = value;
                dialog.Close();
            };
            actions.Children.Add(button);

            if (isDefault)
                defaultButton = button;
        }

        switch (buttons)
        {
            case MessageBoxButton.YesNo:
                // Destructive confirmations must never default to the affirmative action.
                AddAction("NO", MessageBoxResult.No, true, true);
                AddAction("YES", MessageBoxResult.Yes, false, false);
                break;

            case MessageBoxButton.YesNoCancel:
                AddAction("CANCEL", MessageBoxResult.Cancel, true, true);
                AddAction("NO", MessageBoxResult.No, false, false);
                AddAction("YES", MessageBoxResult.Yes, false, false);
                break;

            case MessageBoxButton.OKCancel:
                AddAction("CANCEL", MessageBoxResult.Cancel, true, true);
                AddAction("OK", MessageBoxResult.OK, false, false);
                break;

            default:
                AddAction("OK", MessageBoxResult.OK, true, true);
                break;
        }

        Grid.SetColumn(actions, 1);
        footer.Children.Add(actions);
        Grid.SetRow(footer, 3);
        root.Children.Add(footer);

        dialog.Content = new Border
        {
            Background = Surface,
            BorderBrush = Line,
            BorderThickness = new Thickness(1),
            Child = root
        };

        dialog.Closed += (_, _) =>
        {
            if (result == MessageBoxResult.None)
                result = dialog.Tag is MessageBoxResult tagged ? tagged : buttons switch
                {
                    MessageBoxButton.YesNo => MessageBoxResult.No,
                    MessageBoxButton.YesNoCancel or MessageBoxButton.OKCancel => MessageBoxResult.Cancel,
                    _ => MessageBoxResult.None
                };
        };

        dialog.ContentRendered += (_, _) => defaultButton?.Focus();

        dialog.PreviewKeyDown += (_, e) =>
        {
            if (e.Key == Key.Escape)
            {
                dialog.Tag = buttons switch
                {
                    MessageBoxButton.YesNo => MessageBoxResult.No,
                    MessageBoxButton.YesNoCancel or MessageBoxButton.OKCancel => MessageBoxResult.Cancel,
                    _ => MessageBoxResult.None
                };

                if (dialog.Tag is MessageBoxResult escapeResult && escapeResult != MessageBoxResult.None)
                    dialog.Close();

                e.Handled = true;
            }
        };

        dialog.ShowDialog();
        return result;
    }
}
