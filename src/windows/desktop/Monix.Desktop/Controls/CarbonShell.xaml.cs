using System.ComponentModel;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Monix.Desktop.ViewModels;

namespace Monix.Desktop.Controls;

public partial class CarbonShell : UserControl
{
    private DashboardViewModel? _viewModel;

    public CarbonShell()
    {
        InitializeComponent();
    }

    private void CarbonShell_Loaded(object sender, RoutedEventArgs e) =>
        AttachViewModel(DataContext as DashboardViewModel);

    private void CarbonShell_DataContextChanged(object sender, DependencyPropertyChangedEventArgs e) =>
        AttachViewModel(e.NewValue as DashboardViewModel);

    private void AttachViewModel(DashboardViewModel? viewModel)
    {
        if (ReferenceEquals(_viewModel, viewModel))
        {
            UpdateNavigationSelection();
            UpdateSettingsSelection();
            return;
        }

        if (_viewModel is not null)
            _viewModel.PropertyChanged -= ViewModel_PropertyChanged;

        _viewModel = viewModel;

        if (_viewModel is not null)
            _viewModel.PropertyChanged += ViewModel_PropertyChanged;

        UpdateNavigationSelection();
        UpdateSettingsSelection();
    }

    private void ViewModel_PropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(DashboardViewModel.SelectedPage))
            Dispatcher.BeginInvoke(UpdateNavigationSelection);
        else if (e.PropertyName == nameof(DashboardViewModel.SelectedSettingsTab))
            Dispatcher.BeginInvoke(UpdateSettingsSelection);
    }

    private void UpdateNavigationSelection()
    {
        if (_viewModel is null || NavigationPanel is null)
            return;

        foreach (var button in NavigationPanel.Children.OfType<Button>())
        {
            var selected = string.Equals(button.Tag as string, _viewModel.SelectedPage, StringComparison.Ordinal);
            button.Background = selected
                ? new SolidColorBrush(Color.FromRgb(31, 57, 67))
                : Brushes.Transparent;
            button.Foreground = selected
                ? new SolidColorBrush(Color.FromRgb(242, 246, 250))
                : new SolidColorBrush(Color.FromRgb(145, 164, 181));
            button.BorderBrush = selected
                ? new SolidColorBrush(Color.FromRgb(66, 197, 174))
                : Brushes.Transparent;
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
                ? new SolidColorBrush(Color.FromRgb(31, 57, 67))
                : Brushes.Transparent;
            button.Foreground = selected
                ? new SolidColorBrush(Color.FromRgb(242, 246, 250))
                : new SolidColorBrush(Color.FromRgb(145, 164, 181));
            button.BorderBrush = selected
                ? new SolidColorBrush(Color.FromRgb(66, 197, 174))
                : Brushes.Transparent;
        }
    }

    private void Navigation_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string page })
            _viewModel?.SelectMainPage(page);
        UpdateNavigationSelection();
    }

    private void SettingsTab_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string tab })
            _viewModel?.SelectSettingsTab(tab);
        UpdateSettingsSelection();
    }

    private void ThemeClassic_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("CrtClassic");

    private void ThemeCarbon_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("CarbonStudio");

    private void SelectTheme(string theme)
    {
        if (Window.GetWindow(this) is MainWindow mainWindow)
            mainWindow.SelectVisualTheme(theme);
    }

    private void FontManager_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow mainWindow)
            mainWindow.ReferenceOpenFontManager();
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
}
