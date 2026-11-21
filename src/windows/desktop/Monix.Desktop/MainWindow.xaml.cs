using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;
using Microsoft.Win32;
using Monix.Desktop.ViewModels;

namespace Monix.Desktop;

public partial class MainWindow : Window
{
    private readonly DashboardViewModel _viewModel;
    private readonly DispatcherTimer _telemetryTimer;

    public MainWindow()
    {
        InitializeComponent();

        _viewModel = new DashboardViewModel();
        DataContext = _viewModel;

        _telemetryTimer = new DispatcherTimer(DispatcherPriority.Background)
        {
            Interval = TimeSpan.FromSeconds(1)
        };
        _telemetryTimer.Tick += (_, _) => _viewModel.Refresh();

        Closed += (_, _) =>
        {
            _telemetryTimer.Stop();
            _viewModel.Dispose();
        };
    }

    private void Window_OnLoaded(object sender, RoutedEventArgs e)
    {
        Left = Math.Max(0, (SystemParameters.PrimaryScreenWidth - ActualWidth) / 2);
        Top = Math.Max(0, (SystemParameters.PrimaryScreenHeight - ActualHeight) / 2);

        _viewModel.Refresh();
        _telemetryTimer.Start();
        _ = _viewModel.RefreshEventsAsync();
    }

    private void SettingsTab_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button { Tag: string tab })
            _viewModel.SelectSettingsTab(tab);
    }

    private void WindowMinimize_Click(object sender, RoutedEventArgs e) =>
        WindowState = WindowState.Minimized;

    private void WindowMaximize_Click(object sender, RoutedEventArgs e) =>
        ToggleMaximize();

    private void WindowClose_Click(object sender, RoutedEventArgs e) =>
        Close();

    private void ToggleMaximize() =>
        WindowState = WindowState == WindowState.Maximized
            ? WindowState.Normal
            : WindowState.Maximized;

    private void ProcessRow_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { DataContext: ProcessRow row } &&
            int.TryParse(row.Pid, out var processId))
        {
            _viewModel.SelectProcess(processId);
        }
    }

    private void LogSearchButton_Click(object sender, RoutedEventArgs e)
    {
        LogSearchBox.Visibility = LogSearchBox.Visibility == Visibility.Visible
            ? Visibility.Collapsed
            : Visibility.Visible;

        if (LogSearchBox.Visibility == Visibility.Visible)
            LogSearchBox.Focus();
        else
        {
            LogSearchBox.Clear();
            _viewModel.SearchLogs(string.Empty);
        }
    }

    private void LogSearchBox_TextChanged(object sender, TextChangedEventArgs e) =>
        _viewModel.SearchLogs(LogSearchBox.Text);

    private void LogFilterButton_Click(object sender, RoutedEventArgs e) =>
        _viewModel.ToggleLogFilter();

    private void LogPauseButton_Click(object sender, RoutedEventArgs e) =>
        _viewModel.TogglePause();

    private void LogClearButton_Click(object sender, RoutedEventArgs e)
    {
        if (MessageBox.Show(this,
                "¿Vaciar los registros recopilados durante esta sesión?",
                "Monix · Limpiar registro",
                MessageBoxButton.YesNo,
                MessageBoxImage.Question) == MessageBoxResult.Yes)
        {
            _viewModel.ClearLogs();
        }
    }

    private void LogExportButton_Click(object sender, RoutedEventArgs e) =>
        ExportText("Monix-log.txt", _viewModel.ExportableLogs.Select(row =>
            $"{row.Time}\t{row.Source}\t{row.Level}\t{row.Id}\t{row.Message}"));

    private async void EventsRefreshButton_Click(object sender, RoutedEventArgs e)
    {
        await _viewModel.RefreshEventsAsync();
    }

    private void EventsFilterButton_Click(object sender, RoutedEventArgs e) =>
        _viewModel.ToggleEventFilter();

    private void EventsExportButton_Click(object sender, RoutedEventArgs e) =>
        ExportText("Monix-windows-events.txt", _viewModel.ExportableEvents.Select(row =>
            $"{row.Channel}\t{row.Id}\t{row.Level}\t{row.Timestamp}\t{row.Provider}\t{row.Message}"));

    private void ExportText(string suggestedName, IEnumerable<string> lines)
    {
        var dialog = new SaveFileDialog
        {
            FileName = suggestedName,
            Filter = "Archivo de texto (*.txt)|*.txt|Todos los archivos (*.*)|*.*",
            AddExtension = true,
            DefaultExt = ".txt"
        };

        if (dialog.ShowDialog(this) != true)
            return;

        try
        {
            File.WriteAllLines(dialog.FileName, lines);
            MessageBox.Show(this,
                "Exportación completada.",
                "Monix",
                MessageBoxButton.OK,
                MessageBoxImage.Information);
        }
        catch (IOException ex)
        {
            MessageBox.Show(this,
                "No se pudo guardar el archivo.\n" + ex.Message,
                "Monix · Error de exportación",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
        }
        catch (UnauthorizedAccessException ex)
        {
            MessageBox.Show(this,
                "No hay permisos para guardar en esa ubicación.\n" + ex.Message,
                "Monix · Error de exportación",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
        }
    }
}
