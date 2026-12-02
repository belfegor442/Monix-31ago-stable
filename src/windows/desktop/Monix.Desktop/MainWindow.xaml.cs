using System.ComponentModel;
using Monix.Desktop.Services;
using Monix.Desktop.Services.Audio;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Xml;
using System.Xml.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using Microsoft.Win32;
using Monix.Desktop.ViewModels;
using Drawing = System.Drawing;
using Forms = System.Windows.Forms;

namespace Monix.Desktop;

public partial class MainWindow : Window
{
    private static readonly (string DisplayName, string ResourceUri)[] FontPresets =
    [
        ("Acer 710 Mono", "pack://application:,,,/Assets/Fonts/#Ac437 Acer710 Mono"),
        ("Apricot XenC", "pack://application:,,,/Assets/Fonts/#Ac437 ApricotXenC"),
        ("HP 150 RE", "pack://application:,,,/Assets/Fonts/#Ac437 HP 150 re."),
        ("NEC APC3 8x16", "pack://application:,,,/Assets/Fonts/#Ac437 NEC APC3 8x16"),
        ("NEC APC3 8x16 · 2x", "pack://application:,,,/Assets/Fonts/NEC_APC3_2x/#Ac437 NEC APC3 8x16-2x"),
        ("Rainbow 100 RE 132", "pack://application:,,,/Assets/Fonts/#Ac437 Rainbow100 re.132"),
        ("Sperry PC 8x16", "pack://application:,,,/Assets/Fonts/#Ac437 SperryPC 8x16"),
        ("HP 150 RE · AC Plus", "pack://application:,,,/Assets/Fonts/#AcPlus HP 150 re."),
        ("Blue Screen", "pack://application:,,,/Assets/Fonts/#Blue Screen Personal Use"),
        ("Dot Matrix", "pack://application:,,,/Assets/Fonts/#Dot Matrix"),
        ("Fake Receipt", "pack://application:,,,/Assets/Fonts/#Fake Receipt"),
        ("Pro Display", "pack://application:,,,/Assets/Fonts/#Pro Display tfb")
    ];

    private int _fontPresetIndex = 6;
    private readonly DashboardViewModel _viewModel;
    private readonly MonixSoundService _soundService;
    private readonly Brush? _classicSurfaceBackground;
    private readonly double _classicWindowWidth;
    private readonly double _classicWindowHeight;
    private readonly double _classicMinimumWidth;
    private readonly double _classicMinimumHeight;
    private readonly DispatcherTimer _telemetryTimer;
    private readonly DispatcherTimer _eventLogTimer;
    private Forms.NotifyIcon? _trayIcon;
    private Forms.ContextMenuStrip? _trayMenu;
    private Drawing.Icon? _trayAppIcon;
    private bool _allowExit;

    public MainWindow()
    {
        InitializeComponent();
        _classicSurfaceBackground = AppSurface.Background;
        _classicWindowWidth = Width;
        _classicWindowHeight = Height;
        _classicMinimumWidth = MinWidth;
        _classicMinimumHeight = MinHeight;
        SelectFontPreset(_fontPresetIndex);
        AddHandler(Keyboard.PreviewKeyDownEvent, new KeyEventHandler(Window_OnPreviewKeyDown), handledEventsToo: true);

        _viewModel = new DashboardViewModel();
        _soundService = new MonixSoundService(Dispatcher);
        _soundService.Configure(_viewModel.SoundEnabled, _viewModel.SoundVolumePercent, _viewModel.MechanicalAmbienceEnabled);
        AddHandler(ButtonBase.ClickEvent, new RoutedEventHandler(Window_OnButtonClick), handledEventsToo: true);
        DataContext = _viewModel;
        _viewModel.PropertyChanged += ViewModel_PropertyChanged;
        _viewModel.LogAdded += ViewModel_LogAdded;
        ApplyVisualTheme();
        UpdateNavigationSelection();
        InitializeTrayIcon();
        Closing += Window_OnClosing;

        _telemetryTimer = new DispatcherTimer(DispatcherPriority.Background)
        {
            Interval = TimeSpan.FromSeconds(1)
        };
        _telemetryTimer.Tick += async (_, _) => await _viewModel.RefreshAsync();

        _eventLogTimer = new DispatcherTimer(DispatcherPriority.Background)
        {
            Interval = TimeSpan.FromSeconds(60)
        };
        _eventLogTimer.Tick += async (_, _) => await _viewModel.RefreshEventsAsync();

        Closed += (_, _) =>
        {
            _telemetryTimer.Stop();
            _eventLogTimer.Stop();
            _viewModel.PropertyChanged -= ViewModel_PropertyChanged;
            _viewModel.LogAdded -= ViewModel_LogAdded;
            _soundService.Dispose();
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



        _soundService.Play(MonixSoundCue.Startup);
        _telemetryTimer.Start();
        _eventLogTimer.Start();
        _ = _viewModel.RefreshAsync();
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

    private void Window_OnPreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (LogTransferOverlay.Visibility == Visibility.Visible && e.Key == Key.Escape)
        {
            e.Handled = true;
            CloseLogTransferDialog();
            return;
        }

        if (e.IsRepeat || Keyboard.Modifiers != ModifierKeys.None)
            return;

        var processPage = string.Equals(_viewModel.SelectedPage, "Processes", StringComparison.Ordinal);
        var editingText = Keyboard.FocusedElement is TextBoxBase or ComboBox or PasswordBox;
        if (processPage && !editingText)
        {
            switch (e.Key)
            {
                case Key.F9:
                    e.Handled = true;
                    ReferenceProcessForceExit();
                    return;

                case Key.F7:
                    e.Handled = true;
                    _viewModel.AdjustSelectedProcessPriority(+1, out _);
                    return;

                case Key.F8:
                    e.Handled = true;
                    _viewModel.AdjustSelectedProcessPriority(-1, out _);
                    return;

                case Key.F5:
                    e.Handled = true;
                    _ = _viewModel.RefreshAsync();
                    return;

                case Key.F10:
                    e.Handled = true;
                    _viewModel.ToggleProcessTree();
                    return;

                case Key.Escape:
                    e.Handled = true;
                    Close();
                    return;
            }
        }

        switch (e.Key)
        {
            case Key.F1:
                e.Handled = true;
                new HelpWindow { Owner = this }.ShowDialog();
                break;

            case Key.F5:
                e.Handled = true;
                LogClearButton_Click(this, new RoutedEventArgs());
                break;

            case Key.F9:
                e.Handled = true;
                SelectFontPreset(_fontPresetIndex + 1);
                break;

            case Key.Enter:
                if (editingText)
                    return;

                if (Keyboard.FocusedElement is ButtonBase focusedButton &&
                    !string.Equals(
                        System.Windows.Automation.AutomationProperties.GetName(focusedButton),
                        "View all events",
                        StringComparison.Ordinal))
                {
                    return;
                }

                e.Handled = true;
                NavigateToPage("WindowsEvents");
                break;
        }
    }

    private void FontPreset_Click(object sender, RoutedEventArgs e)
    {
        if (sender is RadioButton { Tag: string indexText } &&
            int.TryParse(indexText, out var index))
        {
            SelectFontPreset(index);
        }
    }

    private void FontPrevious_Click(object sender, RoutedEventArgs e) =>
        SelectFontPreset(_fontPresetIndex - 1);

    private void FontNext_Click(object sender, RoutedEventArgs e) =>
        SelectFontPreset(_fontPresetIndex + 1);

    private void FontReset_Click(object sender, RoutedEventArgs e) =>
        SelectFontPreset(6);

    private void FontManager_Click(object sender, RoutedEventArgs e)
    {
        _soundService.Play(MonixSoundCue.Open);
        var presets = FontPresets
            .Select((preset, index) => new FontPresetOption(index, preset.DisplayName, preset.ResourceUri))
            .ToArray();

        var manager = new FontManagerWindow(presets, _fontPresetIndex)
        {
            Owner = this
        };

        if (manager.ShowDialog() == true)
            SelectFontPreset(manager.SelectedPresetIndex);
    }

    private void SelectFontPreset(int index)
    {
        _fontPresetIndex = (index % FontPresets.Length + FontPresets.Length) % FontPresets.Length;
        var preset = FontPresets[_fontPresetIndex];

        try
        {
            var fontFamily = FontPresetOption.LoadTypeface(preset.ResourceUri);
            Resources["MonixFont"] = fontFamily;
            Application.Current.Resources["MonixFont"] = fontFamily;
            FontDisplayLabel.Text = preset.DisplayName;
            FontPreviewSample.Text = "Monix  0123456789  ABCDEFGHIJKLMNOPQRSTUVWXYZ";
            FontStatusLabel.Text = $"FUENTE {_fontPresetIndex + 1:00} / {FontPresets.Length:00}  ·  F9 PARA RECORRER";
        }
        catch (ArgumentException)
        {
            FontStatusLabel.Text = $"No se pudo cargar: {preset.DisplayName}";
        }
        catch (InvalidOperationException)
        {
            FontStatusLabel.Text = $"No se pudo cargar: {preset.DisplayName}";
        }
    }

    public void PlaySoundCue(MonixSoundCue cue) => _soundService.Play(cue);

    public void NavigateToPage(string page)
    {
        _viewModel.SelectMainPage(page);
        UpdateNavigationSelection();
    }

    private void OverviewViewAllProcesses_Click(object sender, RoutedEventArgs e) =>
        NavigateToPage("Processes");

    private void EventStreamViewAll_Click(object sender, RoutedEventArgs e) =>
        NavigateToPage("WindowsEvents");

    private void Window_OnButtonClick(object sender, RoutedEventArgs e)
    {
        if (e.Source is not ButtonBase button)
            return;

        if (button.Name.StartsWith("SoundTest", StringComparison.Ordinal) ||
            System.Windows.Automation.AutomationProperties.GetName(button) is "Minimizar" or "Maximizar" or "Cerrar")
            return;

        if (button.Tag is string page &&
            page is "Overview" or "Hardware" or "Processes" or "Performance" or "Log" or "WindowsEvents" or "Network" or "Settings")
            return;

        var content = button.Content as string ?? string.Empty;
        if (content.Contains("OPEN", StringComparison.OrdinalIgnoreCase) ||
            content.Contains("END TASK", StringComparison.OrdinalIgnoreCase) ||
            content.Contains("FORCE EXIT", StringComparison.OrdinalIgnoreCase) ||
            content.Contains("CLEAR", StringComparison.OrdinalIgnoreCase))
            return;

        if (content.Contains("EXPORT", StringComparison.OrdinalIgnoreCase) ||
            content.Contains("PRINT", StringComparison.OrdinalIgnoreCase))
            _soundService.Play(MonixSoundCue.Print);
        else
            _soundService.Play(MonixSoundCue.Button);
    }

    private void MainMenu_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button { Tag: string page })
            _viewModel.SelectMainPage(page);

        UpdateNavigationSelection();
    }

    private void UpdateNavigationSelection()
    {
        var fontColor = (Brush)FindResource("MonixFontColor");
        var bright = (Brush)FindResource("CrtBright");

        var transparent = Brushes.Transparent;

        foreach (var button in MainNavigationPanel.Children.OfType<Button>())
        {
            var selected = string.Equals(
                button.Tag as string,
                _viewModel.SelectedPage,
                StringComparison.Ordinal);

            button.BorderBrush = selected ? bright : transparent;
            button.Foreground = fontColor;
            button.Background = selected ? bright : transparent;
        }
    }

    private void SettingsTab_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button { Tag: string tab })
            _viewModel.SelectSettingsTab(tab);
    }

    private void ThemeClassic_Click(object sender, RoutedEventArgs e) =>
        SelectVisualTheme("CrtClassic");

    private void ThemeVectorScope_Click(object sender, RoutedEventArgs e) =>
        SelectVisualTheme("VectorScope");

    public void SelectVisualTheme(string theme) =>
        _viewModel.ThemeName = theme;

    private void ApplyVisualTheme()
    {
        var gridline86 = string.Equals(_viewModel.ThemeName, "Gridline86", StringComparison.Ordinal);
        var vectorScope = string.Equals(_viewModel.ThemeName, "VectorScope", StringComparison.Ordinal);

        if (gridline86)
        {
            Gridline86Shell.Visibility = Visibility.Visible;
            VectorScopeShell.Visibility = Visibility.Collapsed;
            LegacyShell.Visibility = Visibility.Collapsed;
            ReferenceOverviewSkin.Visibility = Visibility.Collapsed;
            ReferencePageSkin.Visibility = Visibility.Collapsed;

            MinWidth = 960;
            MinHeight = 540;
            var workArea = SystemParameters.WorkArea;
            var designRatio = 1672d / 941d;
            var targetWidth = Math.Min(1280d, workArea.Width * 0.92);
            var targetHeight = targetWidth / designRatio;
            var maximumHeight = workArea.Height * 0.92;
            if (targetHeight > maximumHeight)
            {
                targetHeight = maximumHeight;
                targetWidth = targetHeight * designRatio;
            }

            if (WindowState != WindowState.Maximized)
            {
                WindowState = WindowState.Normal;
                Width = targetWidth;
                Height = targetHeight;
            }

            AppSurface.Background = Brushes.Black;
        }
        else if (vectorScope)
        {
            Gridline86Shell.Visibility = Visibility.Collapsed;
            VectorScopeShell.Visibility = Visibility.Visible;
            LegacyShell.Visibility = Visibility.Collapsed;
            ReferenceOverviewSkin.Visibility = Visibility.Collapsed;
            ReferencePageSkin.Visibility = Visibility.Collapsed;

            MinWidth = 800;
            MinHeight = 560;
            AppSurface.Background = new SolidColorBrush(Color.FromRgb(3, 11, 17));
        }
        else
        {
            Gridline86Shell.Visibility = Visibility.Collapsed;
            VectorScopeShell.Visibility = Visibility.Collapsed;
            LegacyShell.ClearValue(UIElement.VisibilityProperty);
            ReferenceOverviewSkin.ClearValue(UIElement.VisibilityProperty);
            ReferencePageSkin.ClearValue(UIElement.VisibilityProperty);
            MainWorkspace.ClearValue(Grid.ColumnSpanProperty);
            LiveRail.ClearValue(UIElement.VisibilityProperty);
            WindowState = WindowState.Normal;
            MinWidth = _classicMinimumWidth;
            MinHeight = _classicMinimumHeight;
            Width = _classicWindowWidth;
            Height = _classicWindowHeight;
            AppSurface.Background = _classicSurfaceBackground;
        }

        Title = gridline86
            ? "Monix"
            : vectorScope ? "Monix | VectorScope" : "Monix";
        UpdateNavigationSelection();
    }
    private void WindowMinimize_Click(object sender, RoutedEventArgs e)
    {
        _soundService.Play(MonixSoundCue.Close);
        if (_viewModel.KeepInBackground)
            HideToTray();
        else
            WindowState = WindowState.Minimized;
    }

    private void WindowMaximize_Click(object sender, RoutedEventArgs e) =>
        ToggleMaximize();

    private void WindowClose_Click(object sender, RoutedEventArgs e)
    {
        _soundService.Play(_viewModel.KeepInBackground
            ? MonixSoundCue.Close
            : MonixSoundCue.Shutdown);

        Close();
    }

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
        {
            try
            {
                _trayAppIcon = new Drawing.Icon(iconPath);
            }
            catch (ArgumentException)
            {
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
            catch (System.Runtime.InteropServices.ExternalException)
            {
            }
        }

        _trayIcon = new Forms.NotifyIcon
        {
            Text = "Monix · Monitor de sistema",
            Icon = _trayAppIcon ?? Drawing.SystemIcons.Application,
            ContextMenuStrip = _trayMenu,
            Visible = _viewModel.KeepInBackground
        };
        _trayIcon.DoubleClick += (_, _) => Dispatcher.BeginInvoke(new Action(ShowFromTray));
    }

    private void ViewModel_LogAdded(LogRow row)
    {
        if (row.Level is "CRITICAL" or "FATAL" or "ERROR")
            _soundService.Play(MonixSoundCue.Error);
        else if (row.Level == "WARNING")
            _soundService.Play(MonixSoundCue.Warning);
    }
    private void ViewModel_PropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(DashboardViewModel.ThemeName))
        {
            ApplyVisualTheme();
            return;
        }

        if (e.PropertyName is nameof(DashboardViewModel.SoundEnabled) or nameof(DashboardViewModel.SoundVolumePercent) or nameof(DashboardViewModel.MechanicalAmbienceEnabled))
        {
            _soundService.Configure(_viewModel.SoundEnabled, _viewModel.SoundVolumePercent, _viewModel.MechanicalAmbienceEnabled);
            return;
        }

        if (e.PropertyName == nameof(DashboardViewModel.SelectedPage))
        {
            UpdateNavigationSelection();
            _soundService.Play(MonixSoundCue.Navigation);
            return;
        }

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
        _soundService.Play(MonixSoundCue.Open);
        Show();
        WindowState = WindowState.Normal;
        Activate();
        Topmost = true;
        Topmost = false;
        Focus();
    }

    private void ExitFromTray()
    {
        _soundService.Play(MonixSoundCue.Shutdown);
        _allowExit = true;
        if (_trayIcon is not null)
            _trayIcon.Visible = false;
        Close();
    }

    private void ToggleMaximize() =>
        WindowState = WindowState == WindowState.Maximized
            ? WindowState.Normal
            : WindowState.Maximized;

    private async void ProcessRefresh_Click(object sender, RoutedEventArgs e)
    {
        _soundService.Play(MonixSoundCue.Processing);
        await _viewModel.RefreshAsync();
    }

    private void ProcessSortCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (DataContext is DashboardViewModel viewModel &&
            sender is ComboBox { SelectedItem: ComboBoxItem { Tag: string sort } })
        {
            viewModel.ProcessSort = sort;
        }
    }

    private void ProcessOpenLocation_Click(object sender, RoutedEventArgs e)
    {
        if (!_viewModel.TryGetSelectedProcessPath(out var executablePath, out var message))
        {
            MonixDialog.Show(this, message, "Monix · Process Explorer",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        try
        {
            System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo
            {
                FileName = "explorer.exe",
                Arguments = $"/select,\"{executablePath}\"",
                UseShellExecute = true
            });
        }
        catch (System.ComponentModel.Win32Exception ex)
        {
            MonixDialog.Show(this, $"No se pudo abrir la ubicación.\n{ex.Message}",
                "Monix · Process Explorer", MessageBoxButton.OK, MessageBoxImage.Error);
        }
        catch (InvalidOperationException ex)
        {
            MonixDialog.Show(this, $"No se pudo abrir la ubicación.\n{ex.Message}",
                "Monix · Process Explorer", MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private void ProcessEndTask_Click(object sender, RoutedEventArgs e)
    {
        _soundService.Play(MonixSoundCue.Question);
        var answer = MonixDialog.Show(
            this,
            $"¿Enviar una solicitud de cierre a {_viewModel.SelectedProcessName} ({_viewModel.SelectedProcessId})?\n\nLa aplicación podrá guardar sus datos antes de cerrarse.",
            "Monix · End task",
            MessageBoxButton.YesNo,
            MessageBoxImage.Warning);

        if (answer != MessageBoxResult.Yes)
            return;

        var succeeded = _viewModel.TryTerminateSelectedProcess(force: false, out var message);
        _soundService.Play(succeeded ? MonixSoundCue.Success : MonixSoundCue.Error);
        MonixDialog.Show(this, message, "Monix · Process Explorer",
            MessageBoxButton.OK,
            succeeded ? MessageBoxImage.Information : MessageBoxImage.Warning);
    }

    private void ProcessForceExit_Click(object sender, RoutedEventArgs e)
    {
        _soundService.Play(MonixSoundCue.Question);
        var answer = MonixDialog.Show(
            this,
            $"FORCE EXIT\n\nSe terminará inmediatamente {_viewModel.SelectedProcessName} ({_viewModel.SelectedProcessId}) y se solicitará el cierre de sus procesos secundarios. Los datos no guardados pueden perderse.\n\n¿Continuar?",
            "Monix · Confirmación de finalización forzada",
            MessageBoxButton.YesNo,
            MessageBoxImage.Stop);

        if (answer != MessageBoxResult.Yes)
            return;

        var succeeded = _viewModel.TryTerminateSelectedProcess(force: true, out var message);
        _soundService.Play(succeeded ? MonixSoundCue.Success : MonixSoundCue.Error);
        MonixDialog.Show(this, message, "Monix · Process Explorer",
            MessageBoxButton.OK,
            succeeded ? MessageBoxImage.Information : MessageBoxImage.Warning);
    }

    private void ProcessCopyPid_Click(object sender, RoutedEventArgs e)
    {
        if (_viewModel.SelectedProcessId <= 0)
            return;

        try
        {
            Clipboard.SetText(_viewModel.SelectedProcessId.ToString(System.Globalization.CultureInfo.InvariantCulture));
        }
        catch (System.Runtime.InteropServices.ExternalException)
        {
            MonixDialog.Show(this, "El portapapeles de Windows está ocupado.",
                "Monix · Process Explorer", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        catch (InvalidOperationException)
        {
            MonixDialog.Show(this, "No se pudo acceder al portapapeles.",
                "Monix · Process Explorer", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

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
        _soundService.Play(MonixSoundCue.Question);
        if (MonixDialog.Show(this,
                "Clear the logs collected during this session? A new log segment will be started.",
                "Monix | Clear session log",
                MessageBoxButton.YesNo,
                MessageBoxImage.Question) == MessageBoxResult.Yes)
        {
            _viewModel.ClearLogs();
            _soundService.Play(MonixSoundCue.Log);
        }
    }

    private void LogExportButton_Click(object sender, RoutedEventArgs e) =>
        OpenLogTransferDialog();

    private void LogTransferButton_Click(object sender, RoutedEventArgs e) =>
        OpenLogTransferDialog();

    private void OpenLogTransferDialog()
    {
        _soundService.Play(MonixSoundCue.Open);
        LogTransferScopeCombo.SelectedIndex = 2;
        LogTransferFormatCombo.SelectedIndex = 0;
        LogTransferStatusText.Text = "READY / SELECT A DATA RANGE AND FORMAT.";
        LogTransferOverlay.Visibility = Visibility.Visible;
        UpdateLogTransferScopeDescription();
        LogTransferScopeCombo.Focus();
    }

    private void LogTransferCloseButton_Click(object sender, RoutedEventArgs e) =>
        CloseLogTransferDialog();

    private void CloseLogTransferDialog()
    {
        LogTransferOverlay.Visibility = Visibility.Collapsed;
        _soundService.Play(MonixSoundCue.Close);
    }

    private void LogTransferOverlay_MouseDown(object sender, MouseButtonEventArgs e)
    {
        if (ReferenceEquals(e.OriginalSource, LogTransferOverlay))
            CloseLogTransferDialog();
    }

    private void LogTransferDialogPanel_MouseDown(object sender, MouseButtonEventArgs e) =>
        e.Handled = true;

    private void LogTransferOptions_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        // WPF can raise SelectionChanged while InitializeComponent is still loading the XAML.
        // DashboardViewModel is assigned only after that load has completed.
        if (DataContext is not DashboardViewModel ||
            LogTransferScopeCombo is null ||
            LogTransferFormatCombo is null ||
            LogTransferScopeDescription is null)
        {
            return;
        }

        UpdateLogTransferScopeDescription();
    }

    private void UpdateLogTransferScopeDescription()
    {
        var scope = GetSelectedTag(LogTransferScopeCombo);
        LogTransferScopeDescription.Text = scope switch
        {
            "VISIBLE" => $"Includes the {_viewModel.VisibleLogRows.Count:N0} entries currently shown in the activity list.",
            "FILTERED" => $"Includes all {_viewModel.ExportableLogs.Count:N0} entries matching the active filters and search.",
            "SESSION" => $"Includes the current session history ({_viewModel.SessionLogRows.Count:N0} of 300 entries).",
            "SELECTED" => _viewModel.SelectedLogRow is { } selected
                ? $"One event: {selected.Time} · {selected.EventName} · {selected.SeverityName}."
                : "Select an event in the activity list first.",
            "ARCHIVE" => "Includes the stored 7-day history. Entries are converted into readable descriptions and structured fields.",
            _ => "Choose which activity entries to copy or save."
        };
    }

    private static string GetSelectedTag(ComboBox comboBox) =>
        comboBox.SelectedItem is ComboBoxItem { Tag: string tag } ? tag : string.Empty;

    private IReadOnlyList<LogRow> GetLogTransferRows(string scope) => scope switch
    {
        "VISIBLE" => _viewModel.VisibleLogRows,
        "FILTERED" => _viewModel.ExportableLogs,
        "SESSION" => _viewModel.SessionLogRows,
        "SELECTED" => _viewModel.SelectedLogRow is { } selected ? [selected] : Array.Empty<LogRow>(),
        "ARCHIVE" => _viewModel.LoadLogArchive(),
        _ => Array.Empty<LogRow>()
    };

    private bool TryBuildLogTransferPayload(
        out string content,
        out string extension,
        out int recordCount,
        out string error)
    {
        content = string.Empty;
        extension = string.Empty;
        recordCount = 0;
        error = string.Empty;

        var scope = GetSelectedTag(LogTransferScopeCombo);
        var format = GetSelectedTag(LogTransferFormatCombo);
        if (string.IsNullOrWhiteSpace(scope) || string.IsNullOrWhiteSpace(format))
        {
            error = "Choose an activity range and an output format.";
            return false;
        }

        var rows = GetLogTransferRows(scope);
        if (rows.Count == 0)
        {
            error = scope == "SELECTED"
                ? "Select an event in the activity list before copying or saving it."
                : "There are no entries in the selected range.";
            return false;
        }

        recordCount = rows.Count;
        extension = format.ToLowerInvariant();
        var exportRows = rows.Select(row => new
        {
            time = row.Time,
            area = row.AreaName,
            eventName = row.EventName,
            severity = row.SeverityName,
            source = row.SourceName,
            description = row.MessageDisplayText,
            details = row.DetailsDisplayText
        }).ToArray();

        content = format switch
        {
            "CSV" => string.Join(",", new[]
                     {
                         "Hora", "Área", "Evento", "Severidad", "Origen", "Descripción", "Detalles"
                     }.Select(EscapeCsv)) + Environment.NewLine +
                     string.Join(Environment.NewLine, rows.Select(row =>
                         string.Join(",", new[]
                         {
                             row.Time, row.AreaName, row.EventName, row.SeverityName,
                             row.SourceName, row.MessageDisplayText, row.DetailsDisplayText
                         }.Select(EscapeCsv)))),
            "JSON" => JsonSerializer.Serialize(exportRows, new JsonSerializerOptions { WriteIndented = true }),
            "XML" => new XDocument(
                new XElement("monixActivityLog",
                    rows.Select(row => new XElement("event",
                        new XElement("time", row.Time),
                        new XElement("area", row.AreaName),
                        new XElement("name", row.EventName),
                        new XElement("severity", row.SeverityName),
                        new XElement("source", row.SourceName),
                        new XElement("description", row.MessageDisplayText),
                        new XElement("details", row.DetailsDisplayText)))))
                .ToString(),
            _ => LogPresentation.BuildReadableExport(rows, DateTime.Now)
        };

        return true;
    }

    private void LogTransferCopyButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            if (!TryBuildLogTransferPayload(out var content, out var extension, out var recordCount, out var error))
            {
                LogTransferStatusText.Text = "COPY NOT COMPLETED / " + error;
                _soundService.Play(MonixSoundCue.Warning);
                return;
            }

            Clipboard.SetText(content, TextDataFormat.UnicodeText);
            LogTransferStatusText.Text = $"COPIED {recordCount:N0} ENTRIES / {extension.ToUpperInvariant()} FORMAT.";
            _soundService.Play(MonixSoundCue.Success);
        }
        catch (System.Runtime.InteropServices.ExternalException ex)
        {
            LogTransferStatusText.Text = "CLIPBOARD ERROR / " + ex.Message;
            _soundService.Play(MonixSoundCue.Error);
        }
        catch (InvalidOperationException ex)
        {
            LogTransferStatusText.Text = "CLIPBOARD UNAVAILABLE / " + ex.Message;
            _soundService.Play(MonixSoundCue.Error);
        }
        catch (IOException ex)
        {
            LogTransferStatusText.Text = "ARCHIVE READ ERROR / " + ex.Message;
            _soundService.Play(MonixSoundCue.Error);
        }
        catch (UnauthorizedAccessException ex)
        {
            LogTransferStatusText.Text = "ARCHIVE ACCESS ERROR / " + ex.Message;
            _soundService.Play(MonixSoundCue.Error);
        }
    }

    private void LogTransferExportButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            if (!TryBuildLogTransferPayload(out var content, out var extension, out var recordCount, out var error))
            {
                LogTransferStatusText.Text = "EXPORT NOT COMPLETED / " + error;
                _soundService.Play(MonixSoundCue.Warning);
                return;
            }

            var filter = extension switch
            {
                "csv" => "CSV file (*.csv)|*.csv",
                "json" => "JSON file (*.json)|*.json",
                "xml" => "XML document (*.xml)|*.xml",
                _ => "Readable activity report (*.txt)|*.txt"
            };
            var dialog = new SaveFileDialog
            {
                FileName = $"Monix-log-{DateTime.Now:yyyyMMdd-HHmmss}.{extension}",
                Filter = filter,
                FilterIndex = 1,
                AddExtension = true,
                DefaultExt = "." + extension,
                OverwritePrompt = true
            };

            if (dialog.ShowDialog(this) != true)
            {
                LogTransferStatusText.Text = "EXPORT CANCELLED.";
                return;
            }

            File.WriteAllText(dialog.FileName, content, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
            LogTransferStatusText.Text = $"SAVED {recordCount:N0} ENTRIES / {extension.ToUpperInvariant()} / {Path.GetFileName(dialog.FileName)}.";
            _soundService.Play(MonixSoundCue.Print);
        }
        catch (IOException ex)
        {
            LogTransferStatusText.Text = "FILE WRITE ERROR / " + ex.Message;
            _soundService.Play(MonixSoundCue.Error);
        }
        catch (UnauthorizedAccessException ex)
        {
            LogTransferStatusText.Text = "FILE ACCESS ERROR / " + ex.Message;
            _soundService.Play(MonixSoundCue.Error);
        }
        catch (ArgumentException ex)
        {
            LogTransferStatusText.Text = "INVALID EXPORT PATH / " + ex.Message;
            _soundService.Play(MonixSoundCue.Error);
        }
    }

    private async void EventsRefreshButton_Click(object sender, RoutedEventArgs e)
    {
        await _viewModel.RefreshEventsAsync();
    }

    private void EventsFilterButton_Click(object sender, RoutedEventArgs e) =>
        _viewModel.ToggleEventFilter();

    private void EventsExportButton_Click(object sender, RoutedEventArgs e) =>
        ExportRows(
            "Monix-windows-events.csv",
            "windows-events",
            _viewModel.ExportableEvents,
            ["Channel", "Event ID", "Level", "Timestamp", "Provider", "Message"],
            row => [row.Channel, row.Id, row.Level, row.Timestamp, row.Provider, row.Message]);

    private void ExportRows<T>(
        string suggestedName,
        string rootElement,
        IReadOnlyList<T> rows,
        string[] headers,
        Func<T, string[]> getFields)
    {
        if (rows.Count == 0)
        {
            MonixDialog.Show(this, "No hay registros que exportar.",
                "Monix · Exportación", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        var dialog = new SaveFileDialog
        {
            FileName = suggestedName,
            Filter = "CSV (*.csv)|*.csv|JSON (*.json)|*.json|XML (*.xml)|*.xml|Texto (*.txt)|*.txt",
            FilterIndex = 1,
            AddExtension = true,
            DefaultExt = ".csv",
            OverwritePrompt = true
        };

        if (dialog.ShowDialog(this) != true)
            return;

        try
        {
            var records = rows.Select(row =>
            {
                var values = getFields(row);
                return headers.Select((header, index) =>
                        new KeyValuePair<string, string>(header, index < values.Length ? values[index] : string.Empty))
                    .ToDictionary(pair => pair.Key, pair => pair.Value, StringComparer.Ordinal);
            }).ToArray();

            string content;
            switch (dialog.FilterIndex)
            {
                case 1:
                    content = string.Join(",", headers.Select(EscapeCsv)) + Environment.NewLine +
                              string.Join(Environment.NewLine, rows.Select(row =>
                                  string.Join(",", getFields(row).Select(EscapeCsv))));
                    break;

                case 2:
                    content = JsonSerializer.Serialize(records, new JsonSerializerOptions
                    {
                        WriteIndented = true
                    });
                    break;

                case 3:
                    content = new XDocument(
                        new XElement(rootElement,
                            rows.Select(row =>
                            {
                                var values = getFields(row);
                                return new XElement("entry",
                                    headers.Select((header, index) =>
                                        new XElement(XmlConvert.EncodeLocalName(header),
                                            index < values.Length ? values[index] : string.Empty)));
                            }))).ToString();
                    break;

                default:
                    content = string.Join(Environment.NewLine,
                        rows.Select(row => string.Join("\t", getFields(row))));
                    break;
            }

            File.WriteAllText(dialog.FileName, content, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
            MonixDialog.Show(this,
                $"Exportación completada: {rows.Count} registros.",
                "Monix",
                MessageBoxButton.OK,
                MessageBoxImage.Information);
        }
        catch (IOException ex)
        {
            MonixDialog.Show(this,
                "No se pudo guardar el archivo.\n" + ex.Message,
                "Monix · Error de exportación",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
        }
        catch (UnauthorizedAccessException ex)
        {
            MonixDialog.Show(this,
                "No hay permisos para guardar en esa ubicación.\n" + ex.Message,
                "Monix · Error de exportación",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
        }
        catch (ArgumentException ex)
        {
            MonixDialog.Show(this,
                "El formato o la ruta de exportación no es válida.\n" + ex.Message,
                "Monix · Error de exportación",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
        }
    }

    public void ReferenceProcessOpenLocation() =>
        ProcessOpenLocation_Click(this, new RoutedEventArgs());

    public void ReferenceProcessEndTask() =>
        ProcessEndTask_Click(this, new RoutedEventArgs());

    public void ReferenceProcessForceExit() =>
        ProcessForceExit_Click(this, new RoutedEventArgs());

    public void ReferenceProcessCopyPid() =>
        ProcessCopyPid_Click(this, new RoutedEventArgs());

    public void ReferenceClearLogs() =>
        LogClearButton_Click(this, new RoutedEventArgs());

    public void ReferenceExportLogs() =>
        LogExportButton_Click(this, new RoutedEventArgs());

    public void ReferenceExportEvents() =>
        EventsExportButton_Click(this, new RoutedEventArgs());

    public void ReferenceOpenFontManager() =>
        FontManager_Click(this, new RoutedEventArgs());

    public void ReferenceMinimize() =>
        WindowMinimize_Click(this, new RoutedEventArgs());

    public void ReferenceMaximize() =>
        ToggleMaximize();

    private static string EscapeCsv(string value)
    {
        var escaped = (value ?? string.Empty).Replace("\"", "\"\"");
        return "\"" + escaped + "\"";
    }
}
