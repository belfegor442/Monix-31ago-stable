using System.ComponentModel;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Monix.Desktop.ViewModels;

namespace Monix.Desktop.Controls;

public partial class VectorScopeShell : UserControl
{
    private DashboardViewModel? _viewModel;

    public VectorScopeShell()
    {
        InitializeComponent();
    }

    private void VectorScopeShell_Loaded(object sender, RoutedEventArgs e) =>
        AttachViewModel(DataContext as DashboardViewModel);

    private void VectorScopeShell_DataContextChanged(object sender, DependencyPropertyChangedEventArgs e) =>
        AttachViewModel(e.NewValue as DashboardViewModel);

    private void AttachViewModel(DashboardViewModel? viewModel)
    {
        if (ReferenceEquals(_viewModel, viewModel))
        {
            UpdateNavigationSelection();
            UpdateSettingsSelection();
            UpdatePageHeading();
            return;
        }

        if (_viewModel is not null)
            _viewModel.PropertyChanged -= ViewModel_PropertyChanged;

        _viewModel = viewModel;

        if (_viewModel is not null)
            _viewModel.PropertyChanged += ViewModel_PropertyChanged;

        UpdateNavigationSelection();
        UpdateSettingsSelection();
        UpdatePageHeading();
    }

    private void ViewModel_PropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(DashboardViewModel.SelectedPage))
        {
            Dispatcher.BeginInvoke(() =>
            {
                UpdateNavigationSelection();
                UpdatePageHeading();
            });
        }
        else if (e.PropertyName == nameof(DashboardViewModel.SelectedSettingsTab))
        {
            Dispatcher.BeginInvoke(UpdateSettingsSelection);
        }
    }

    private void UpdatePageHeading()
    {
        if (_viewModel is null || PageHeading is null)
            return;

        PageHeading.Text = _viewModel.SelectedPage switch
        {
            "Hardware" => "HARDWARE / SENSOR BUS",
            "Processes" => "PROCESS CONTROL / TASK TABLE",
            "Performance" => "PERFORMANCE / HISTORY",
            "Log" => "SYSTEM LOG / PERSISTENT JOURNAL",
            "WindowsEvents" => "WINDOWS EVENTS / EVENT LEDGER",
            "Network" => "NETWORK / INTERFACE CONTROL",
            "Settings" => "SYSTEM CONFIGURATION",
            _ => "ANALYZER / MULTICHANNEL ACQUISITION"
        };
    }

    private void UpdateNavigationSelection()
    {
        if (_viewModel is null || NavigationPanel is null)
            return;

        foreach (var button in NavigationPanel.Children.OfType<Button>())
        {
            var selected = string.Equals(button.Tag as string, _viewModel.SelectedPage, StringComparison.Ordinal);
            button.Background = selected
                ? new SolidColorBrush(Color.FromRgb(14, 53, 64))
                : new SolidColorBrush(Color.FromRgb(4, 16, 25));
            button.Foreground = selected
                ? new SolidColorBrush(Color.FromRgb(210, 250, 252))
                : new SolidColorBrush(Color.FromRgb(78, 153, 167));
            button.BorderBrush = selected
                ? new SolidColorBrush(Color.FromRgb(83, 216, 230))
                : new SolidColorBrush(Color.FromRgb(23, 65, 75));
        }
    }

    private void UpdateSettingsSelection()
    {
        if (_viewModel is null || SettingsTabsPanel is null)
            return;

        foreach (var button in SettingsTabsPanel.Children.OfType<Button>())
        {
            var selected = string.Equals(button.Tag as string, _viewModel.SelectedSettingsTab, StringComparison.Ordinal);
            button.Background = selected
                ? new SolidColorBrush(Color.FromRgb(14, 53, 64))
                : new SolidColorBrush(Color.FromRgb(4, 16, 25));
            button.Foreground = selected
                ? new SolidColorBrush(Color.FromRgb(210, 250, 252))
                : new SolidColorBrush(Color.FromRgb(78, 153, 167));
            button.BorderBrush = selected
                ? new SolidColorBrush(Color.FromRgb(83, 216, 230))
                : new SolidColorBrush(Color.FromRgb(23, 65, 75));
        }
    }

    private void Navigation_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string page })
            _viewModel?.SelectMainPage(page);

        UpdateNavigationSelection();
        UpdatePageHeading();
    }

    private void SettingsTab_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string tab })
            _viewModel?.SelectSettingsTab(tab);

        UpdateSettingsSelection();
    }

    private void ThemeClassic_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("CrtClassic");

    private void ThemeVectorScope_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("VectorScope");

    private void ThemeGridline86_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("Gridline86");

    private void SelectTheme(string theme)
    {
        if (Window.GetWindow(this) is MainWindow mainWindow)
            mainWindow.SelectVisualTheme(theme);
    }

    private void Minimize_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow mainWindow)
            mainWindow.ReferenceMinimize();
    }

    private void Maximize_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow mainWindow)
            mainWindow.ReferenceMaximize();
    }

    private void Close_Click(object sender, RoutedEventArgs e) =>
        Window.GetWindow(this)?.Close();

    private async void RefreshProcesses_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null)
            await _viewModel.RefreshAsync();
    }

    private async void RefreshEvents_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null)
            await _viewModel.RefreshEventsAsync();
    }

    private void EventRow_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null && sender is FrameworkElement { DataContext: EventRow row })
            _viewModel.SelectEvent(row);
    }

    private void OpenEvents_Click(object sender, RoutedEventArgs e) =>
        _viewModel?.SelectMainPage("WindowsEvents");

    private void LogPause_Click(object sender, RoutedEventArgs e) =>
        _viewModel?.TogglePause();

    private void FontManager_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow mainWindow)
            mainWindow.ReferenceOpenFontManager();
    }
}
