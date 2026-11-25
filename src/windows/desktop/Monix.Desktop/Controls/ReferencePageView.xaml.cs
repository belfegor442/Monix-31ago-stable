using System.ComponentModel;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Media3D;
using Monix.Desktop.ViewModels;

namespace Monix.Desktop.Controls;

public partial class ReferencePageView : UserControl
{
    private DashboardViewModel? _viewModel;

    public ReferencePageView()
    {
        InitializeComponent();
        CrtOverlaySurface.Geometry = CreateCrtSurfaceGeometry(1536, 1024, 0.0125);
    }

    private static MeshGeometry3D CreateCrtSurfaceGeometry(double width, double height, double curvature)
    {
        const int columns = 64;
        const int rows = 44;
        var mesh = new MeshGeometry3D();

        for (var row = 0; row <= rows; row++)
        {
            var v = row / (double)rows;
            var ny = (v - 0.5) * 2.0;
            for (var column = 0; column <= columns; column++)
            {
                var u = column / (double)columns;
                var nx = (u - 0.5) * 2.0;
                var radiusSquared = nx * nx + ny * ny;
                var lensScale = 1.0 + curvature * radiusSquared;

                var x = nx * width * 0.5 * lensScale;
                var y = -ny * height * 0.5 * lensScale;

                mesh.Positions.Add(new Point3D(x, y, 0));
                mesh.TextureCoordinates.Add(new Point(u, v));
            }
        }

        for (var row = 0; row < rows; row++)
        {
            for (var column = 0; column < columns; column++)
            {
                var topLeft = row * (columns + 1) + column;
                var topRight = topLeft + 1;
                var bottomLeft = topLeft + columns + 1;
                var bottomRight = bottomLeft + 1;

                mesh.TriangleIndices.Add(topLeft);
                mesh.TriangleIndices.Add(bottomLeft);
                mesh.TriangleIndices.Add(topRight);

                mesh.TriangleIndices.Add(topRight);
                mesh.TriangleIndices.Add(bottomLeft);
                mesh.TriangleIndices.Add(bottomRight);
            }
        }

        mesh.Freeze();
        return mesh;
    }

    private void PageView_Loaded(object sender, RoutedEventArgs e) =>
        AttachViewModel(DataContext as DashboardViewModel);

    private void PageView_DataContextChanged(object sender, DependencyPropertyChangedEventArgs e) =>
        AttachViewModel(e.NewValue as DashboardViewModel);

    private void AttachViewModel(DashboardViewModel? viewModel)
    {
        if (ReferenceEquals(_viewModel, viewModel))
        {
            UpdatePageSelection();
            UpdateSettingsSelection();
            return;
        }

        if (_viewModel is not null)
            _viewModel.PropertyChanged -= ViewModel_PropertyChanged;

        _viewModel = viewModel;

        if (_viewModel is not null)
            _viewModel.PropertyChanged += ViewModel_PropertyChanged;

        UpdatePageSelection();
        UpdateSettingsSelection();
    }

    private void ViewModel_PropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(DashboardViewModel.SelectedPage))
            Dispatcher.BeginInvoke(UpdatePageSelection);
        else if (e.PropertyName == nameof(DashboardViewModel.SelectedSettingsTab))
            Dispatcher.BeginInvoke(UpdateSettingsSelection);
    }

    private void UpdatePageSelection()
    {
        if (_viewModel is null)
            return;

        var page = _viewModel.SelectedPage;
        var (top, selected, title) = page switch
        {
            "Overview" => (134d, NavOverviewText, "OVERVIEW"),
            "Hardware" => (165d, NavHardwareText, "HARDWARE"),
            "Processes" => (196d, NavProcessesText, "TASKS"),
            "Performance" => (227d, NavPerformanceText, "USAGE"),
            "Log" => (258d, NavLogText, "LOGS"),
            "WindowsEvents" => (289d, NavEventsText, "WINDOWS EVENTS"),
            "Network" => (320d, NavNetworkText, "NETWORK"),
            "Settings" => (351d, NavSettingsText, "SETTINGS"),
            _ => (134d, NavOverviewText, "OVERVIEW")
        };

        PageTitleText.Text = page switch
        {
            "Hardware" => "*** MONIX HARDWARE MONITOR ***",
            "Processes" => "*** MONIX TASK MANAGER ***",
            "Log" => "*** MONIX TASK MANAGER ***",
            "Performance" => "*** MONIX SYSTEM PERFORMANCE ***",
            "WindowsEvents" => "*** MONIX EVENT VIEWER ***",
            "Network" => "*** MONIX NETWORK MONITOR ***",
            "Settings" => "*** MONIX SYSTEM SETTINGS ***",
            _ => "*** MONIX CORE SYSTEM MONITOR ***"
        };
        Canvas.SetTop(SelectedNavigationRow, top);

        var normal = new SolidColorBrush(Color.FromRgb(0x87, 0xAF, 0x80));
        var active = new SolidColorBrush(Color.FromRgb(0x00, 0x02, 0x00));
        foreach (var label in new[]
                 {
                     NavOverviewText, NavHardwareText, NavProcessesText, NavPerformanceText,
                     NavLogText, NavEventsText, NavNetworkText, NavSettingsText
                 })
        {
            label.Foreground = ReferenceEquals(label, selected) ? active : normal;
        }
    }

    private void UpdateSettingsSelection()
    {
        if (_viewModel is null || SettingsTabsGrid is null)
            return;

        foreach (var button in SettingsTabsGrid.Children.OfType<Button>())
        {
            var selected = string.Equals(button.Tag as string, _viewModel.SelectedSettingsTab, StringComparison.Ordinal);
            button.Background = selected ? new SolidColorBrush(Color.FromRgb(0x12, 0x3A, 0x18)) : new SolidColorBrush(Color.FromRgb(0x02, 0x07, 0x02));
            button.Foreground = new SolidColorBrush(Color.FromRgb(0x91, 0xFF, 0x78));
            button.BorderBrush = selected ? new SolidColorBrush(Color.FromRgb(0x91, 0xFF, 0x78)) : new SolidColorBrush(Color.FromRgb(0x43, 0xF4, 0x3A));
        }
    }

    private MainWindow? OwnerWindow => Window.GetWindow(this) as MainWindow;

    private void Navigate_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string page })
            OwnerWindow?.NavigateToPage(page);
    }

    private void ViewAllEvents_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.NavigateToPage("WindowsEvents");

    private async void ProcessRefresh_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null)
            await _viewModel.RefreshAsync();
    }

    private void ProcessSortCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_viewModel is not null &&
            sender is ComboBox { SelectedItem: ComboBoxItem { Tag: string sort } })
        {
            _viewModel.ProcessSort = sort;
        }
    }

    private void ProcessRow_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null &&
            sender is FrameworkElement { DataContext: ProcessRow row } &&
            int.TryParse(row.Pid, out var processId))
        {
            _viewModel.SelectProcess(processId);
        }
    }

    private void ProcessOpenLocation_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceProcessOpenLocation();

    private void ProcessEndTask_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceProcessEndTask();

    private void ProcessForceExit_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceProcessForceExit();

    private void ProcessCopyPid_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceProcessCopyPid();

    private void LogSearchBox_TextChanged(object sender, TextChangedEventArgs e)
    {
        if (_viewModel is not null && sender is TextBox searchBox)
            _viewModel.SearchLogs(searchBox.Text);
    }

    private void LogSearchButton_Click(object sender, RoutedEventArgs e)
    {
        if (LogSearchBox is not null)
            _viewModel?.SearchLogs(LogSearchBox.Text);
    }

    private void LogSeverityFilter_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_viewModel is null ||
            sender is not ComboBox { Tag: string severity, SelectedItem: ComboBoxItem { Tag: string mode } })
            return;

        var show = string.Equals(mode, "SHOW", StringComparison.Ordinal);
        switch (severity)
        {
            case "INFO":
                _viewModel.ShowLogInfo = show;
                break;
            case "WARNING":
                _viewModel.ShowLogWarning = show;
                break;
            case "ERROR":
                _viewModel.ShowLogError = show;
                break;
        }
    }

    private void LogFilterButton_Click(object sender, RoutedEventArgs e) =>
        _viewModel?.ToggleLogFilter();

    private void LogSystemFilter_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_viewModel is not null &&
            sender is ComboBox { SelectedItem: ComboBoxItem { Tag: string system } })
        {
            _viewModel.SetLogSystemFilter(system);
        }
    }

    private void LogLevelFilter_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_viewModel is not null &&
            sender is ComboBox { SelectedItem: ComboBoxItem { Tag: string level } })
        {
            _viewModel.SetLogLevelFilter(level);
        }
    }

    private void LogPauseButton_Click(object sender, RoutedEventArgs e) =>
        _viewModel?.TogglePause();

    private void LogClearButton_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceClearLogs();

    private void LogExportButton_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceExportLogs();

    private void LogRow_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null && sender is FrameworkElement { DataContext: LogRow row })
            _viewModel.SelectLog(row);
    }

    private async void EventsRefreshButton_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null)
            await _viewModel.RefreshEventsAsync();
    }

    private void EventsFilterButton_Click(object sender, RoutedEventArgs e) =>
        _viewModel?.ToggleEventFilter();

    private void EventsExportButton_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceExportEvents();

    private void EventRow_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel is not null && sender is FrameworkElement { DataContext: EventRow row })
            _viewModel.SelectEvent(row);
    }

    private void SettingsTab_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string tab })
        {
            _viewModel?.SelectSettingsTab(tab);
            UpdateSettingsSelection();
        }
    }

    private void ThemeClassic_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("CrtClassic");

    private void ThemeVectorScope_Click(object sender, RoutedEventArgs e) =>
        SelectTheme("VectorScope");

    private void SelectTheme(string theme)
    {
        if (Window.GetWindow(this) is Monix.Desktop.MainWindow mainWindow)
            mainWindow.SelectVisualTheme(theme);
    }

    private void FontManager_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceOpenFontManager();

    private void Minimize_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceMinimize();

    private void Maximize_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.ReferenceMaximize();

    private void Close_Click(object sender, RoutedEventArgs e) =>
        OwnerWindow?.Close();
}
