using System.ComponentModel;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;
using Microsoft.Win32;
using Monix.Desktop.ViewModels;
using Drawing = System.Drawing;
using Forms = System.Windows.Forms;

namespace Monix.Desktop;

public partial class MainWindow : Window
{
    private readonly DashboardViewModel _viewModel;
    private readonly DispatcherTimer _telemetryTimer;
    private Forms.NotifyIcon? _trayIcon;
    private Forms.ContextMenuStrip? _trayMenu;
    private Drawing.Icon? _trayAppIcon;
    private bool _allowExit;

    public MainWindow()
    {
        InitializeComponent();

        _viewModel = new DashboardViewModel();
        DataContext = _viewModel;
        _viewModel.PropertyChanged += ViewModel_PropertyChanged;
        InitializeTrayIcon();
        Closing += Window_OnClosing;

        _telemetryTimer = new DispatcherTimer(DispatcherPriority.Background)
        {
            Interval = TimeSpan.FromSeconds(1)
        };
        _telemetryTimer.Tick += (_, _) => _viewModel.Refresh();

        Closed += (_, _) =>
        {
            _telemetryTimer.Stop();
            _viewModel.PropertyChanged -= ViewModel_PropertyChanged;
            if (_trayIcon is not null)
            {
                _trayIcon.Visible = false;
                _trayIcon.Dispose();
            }
            _trayMenu?.Dispose();
            _trayAppIcon?.Dispose();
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

        if (_viewModel.MinimizeOnStart)
        {
            Dispatcher.BeginInvoke(() =>
            {
                if (_viewModel.KeepInBackground)
                    HideToTray();
                else
                    WindowState = WindowState.Minimized;
            }, DispatcherPriority.ApplicationIdle);
        }
    }

    private void SettingsTab_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button { Tag: string tab })
            _viewModel.SelectSettingsTab(tab);
    }

    private void WindowMinimize_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel.KeepInBackground)
            HideToTray();
        else
            WindowState = WindowState.Minimized;
    }

    private void WindowMaximize_Click(object sender, RoutedEventArgs e) =>
        ToggleMaximize();

    private void WindowClose_Click(object sender, RoutedEventArgs e) =>
        Close();

    private void Window_OnClosing(object? sender, CancelEventArgs e)
    {
        if (_allowExit || !_viewModel.KeepInBackground)
            return;

        e.Cancel = true;
        HideToTray();
    }

    private void InitializeTrayIcon()
    {
        _trayMenu = new Forms.ContextMenuStrip
        {
            ShowImageMargin = false,
            BackColor = Drawing.Color.FromArgb(3, 12, 5),
            ForeColor = Drawing.Color.FromArgb(131, 255, 140)
        };

        var openItem = new Forms.ToolStripMenuItem("Abrir Monix");
        openItem.Click += (_, _) => Dispatcher.BeginInvoke(new Action(ShowFromTray));
        var exitItem = new Forms.ToolStripMenuItem("Salir");
        exitItem.Click += (_, _) => Dispatcher.BeginInvoke(new Action(ExitFromTray));
        _trayMenu.Items.Add(openItem);
        _trayMenu.Items.Add(new Forms.ToolStripSeparator());
        _trayMenu.Items.Add(exitItem);

        var iconPath = Path.Combine(AppContext.BaseDirectory, "Assets", "Monix.ico");
        if (File.Exists(iconPath))
            _trayAppIcon = new Drawing.Icon(iconPath);

        _trayIcon = new Forms.NotifyIcon
        {
            Text = "Monix · Monitor de sistema",
            Icon = _trayAppIcon ?? Drawing.SystemIcons.Application,
            ContextMenuStrip = _trayMenu,
            Visible = _viewModel.KeepInBackground
        };
        _trayIcon.DoubleClick += (_, _) => Dispatcher.BeginInvoke(new Action(ShowFromTray));
    }

    private void ViewModel_PropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName != nameof(DashboardViewModel.KeepInBackground) || _trayIcon is null)
            return;

        _trayIcon.Visible = _viewModel.KeepInBackground;
        if (!_viewModel.KeepInBackground && !IsVisible)
            ShowFromTray();
    }

    private void HideToTray()
    {
        if (!_viewModel.KeepInBackground)
        {
            WindowState = WindowState.Minimized;
            return;
        }

        if (_trayIcon is not null)
            _trayIcon.Visible = true;
        Hide();
    }

    private void ShowFromTray()
    {
        Show();
        WindowState = WindowState.Normal;
        Activate();
        Topmost = true;
        Topmost = false;
        Focus();
    }

    private void ExitFromTray()
    {
        _allowExit = true;
        if (_trayIcon is not null)
            _trayIcon.Visible = false;
        Close();
    }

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

    private void LogRow_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { DataContext: LogRow row })
            _viewModel.SelectLog(row);
    }

    private void EventRow_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { DataContext: EventRow row })
            _viewModel.SelectEvent(row);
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
