using System.ComponentModel;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Monix.Desktop;
using Monix.Desktop.ViewModels;

namespace Monix.Desktop.Controls;

public partial class Gridline86Shell : UserControl
{
    private DashboardViewModel? _viewModel;

    public Gridline86Shell()
    {
        InitializeComponent();
    }

    private void Gridline86Shell_Loaded(object sender, RoutedEventArgs e)
    {
        AttachViewModel(DataContext as DashboardViewModel);
    }

    private void Gridline86Shell_DataContextChanged(object sender, DependencyPropertyChangedEventArgs e)
    {
        AttachViewModel(e.NewValue as DashboardViewModel);
    }

    private void AttachViewModel(DashboardViewModel? viewModel)
    {
        if (ReferenceEquals(_viewModel, viewModel))
        {
            UpdatePageHeading();
            UpdateNavigationSelection();
            UpdateThemeSelection();
            return;
        }

        if (_viewModel is not null)
            _viewModel.PropertyChanged -= ViewModel_PropertyChanged;

        _viewModel = viewModel;

        if (_viewModel is not null)
            _viewModel.PropertyChanged += ViewModel_PropertyChanged;

        UpdatePageHeading();
        UpdateNavigationSelection();
        UpdateThemeSelection();
    }

    private void ViewModel_PropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (string.IsNullOrEmpty(e.PropertyName) ||
            e.PropertyName == nameof(DashboardViewModel.SelectedPage))
        {
            Dispatcher.BeginInvoke(UpdatePageHeading);
            Dispatcher.BeginInvoke(UpdateNavigationSelection);
        }

        if (string.IsNullOrEmpty(e.PropertyName) ||
            e.PropertyName == nameof(DashboardViewModel.ThemeName))
        {
            Dispatcher.BeginInvoke(UpdateThemeSelection);
        }
    }
    private void UpdatePageHeading()
    {
        if (_viewModel is null || PageHeading is null)
            return;

        PageHeading.Text = _viewModel.SelectedPage switch
        {
            "Hardware" => "HARDWARE / LIVE SENSOR REGISTRY",
            "Processes" => "PROCESS CONTROL / TASK INVENTORY",
            "Performance" => "PERFORMANCE / SIGNAL HISTORY",
            "Log" => "SYSTEM JOURNAL / EVENT LOG",
            "WindowsEvents" => "WINDOWS EVENT RECEIVER",
            "Network" => "NETWORK / INTERFACE MONITOR",
            "Settings" => "MONIX CONFIGURATION / SYSTEM SETTINGS",
            _ => "SYSTEM OVERVIEW / LIVE TELEMETRY"
        };
    }

    private void UpdateNavigationSelection()
    {
        if (_viewModel is null || NavigationPanel is null)
            return;

        foreach (var button in NavigationPanel.Children.OfType<Button>())
        {
            var selected = string.Equals(
                button.Tag as string,
                _viewModel.SelectedPage,
                StringComparison.Ordinal);

            var label = Convert.ToString(button.Content) ?? string.Empty;
            label = label.TrimStart(' ', '>');
            button.Content = selected ? $"> {label}" : $"  {label}";
            button.Background = Brushes.Transparent;
            button.BorderBrush = Brushes.Transparent;
            button.BorderThickness = new Thickness(0);
            button.Foreground = selected
                ? new SolidColorBrush(Color.FromRgb(0xB8, 0xFF, 0xC0))
                : new SolidColorBrush(Color.FromRgb(0x8E, 0xFF, 0x9D));
            button.FontFamily = new FontFamily("pack://application:,,,/Monix.Desktop;component/Assets/Fonts/TerminusTTF-4.46.0.ttf#Terminus");
            button.FontWeight = selected ? FontWeights.Normal : FontWeights.Normal;
        }
    }

    private void UpdateThemeSelection()
    {
        if (_viewModel is null)
            return;

        SetThemeButton(ClassicThemeButton, "CRT CLASSIC / ORIGINAL",
            string.Equals(_viewModel.ThemeName, "CrtClassic", StringComparison.Ordinal));
        SetThemeButton(VectorThemeButton, "VECTORSCOPE / INSTRUMENT",
            string.Equals(_viewModel.ThemeName, "VectorScope", StringComparison.Ordinal));
        SetThemeButton(GridlineThemeButton, "CRT TERMINAL / ACTIVE THEME",
            string.Equals(_viewModel.ThemeName, "Gridline86", StringComparison.Ordinal));
    }

    private static void SetThemeButton(Button button, string label, bool selected)
    {
        button.Content = $"{(selected ? "[X]" : "[ ]")}  {label}";
        button.FontFamily = new FontFamily("pack://application:,,,/Monix.Desktop;component/Assets/Fonts/TerminusTTF-4.46.0.ttf#Terminus");
        button.FontWeight = selected ? FontWeights.Normal : FontWeights.Normal;
        button.Foreground = selected
            ? new SolidColorBrush(Color.FromRgb(0xB8, 0xFF, 0xC0))
            : new SolidColorBrush(Color.FromRgb(0x8E, 0xFF, 0x9D));
    }
    private void Navigation_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button { Tag: string page } &&
            Window.GetWindow(this) is MainWindow window)
        {
            window.NavigateToPage(page);
            UpdatePageHeading();
            UpdateNavigationSelection();
        }
    }

    private void ThemeClassic_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("CrtClassic");

    private void ThemeVectorScope_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("VectorScope");

    private void ThemeGridline86_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("Gridline86");

    private void SelectTheme(string theme)
    {
        if (Window.GetWindow(this) is MainWindow window)
            window.SelectVisualTheme(theme);
    }

    private void Minimize_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is Window window)
            window.WindowState = WindowState.Minimized;
    }

    private void Maximize_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is Window window)
        {
            window.WindowState = window.WindowState == WindowState.Maximized
                ? WindowState.Normal
                : WindowState.Maximized;
        }
    }

    private void Close_Click(object sender, RoutedEventArgs e)
    {
        Window.GetWindow(this)?.Close();
    }

    private static Brush CreateBrush(Color color)
    {
        var brush = new SolidColorBrush(color);
        brush.Freeze();
        return brush;
    }
}