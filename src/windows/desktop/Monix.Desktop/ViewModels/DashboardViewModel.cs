using System.Collections.ObjectModel;
using System.IO;
using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.CompilerServices;
using System.Windows.Media;
using Monix.Desktop.Services;

namespace Monix.Desktop.ViewModels;

public sealed class DashboardViewModel : INotifyPropertyChanged, IDisposable
{
    private const int HistoryLength = 60;
    private readonly SystemTelemetryService _telemetry = new();
    private readonly CancellationTokenSource _eventShutdown = new();
    private readonly MonixLogStore _logStore;
    private readonly List<LogRow> _allLogs = new();
    private readonly List<LogRow> _filteredLogs = new();
    private readonly List<EventRow> _allEvents = new();
    private readonly Dictionary<string, bool> _activeAlerts = new(StringComparer.Ordinal);
    private int _logFilterMode;
    private bool _showEventErrors;
    private bool _isPaused;
    private string _logSearch = string.Empty;
    private string _logResultsText = "SIN REGISTROS";
    private string _selectedSettingsTab = "General";
    private string _selectedPage = "Overview";
    private string _currentClock = DateTime.Now.ToString("HH:mm:ss  dd/MM/yyyy");
    private int _cpuPercent;
    private int _ramPercent;
    private int _gpuPercent;
    private int _diskPercent;
    private string _uptime = "Leyendo...";
    private string _processorName = "Detectando procesador...";
    private string _processorThreadsText = string.Empty;
    private string _graphicsAdapterName = "Detectando GPU...";
    private string _cpuTemperatureText = "N/D";
    private string _gpuTemperatureText = "N/D";
    private string _boardTemperatureText = "N/D";
    private string _vrmTemperatureText = "N/D";
    private string _cpuClockText = "N/D";
    private string _gpuClockText = "N/D";
    private string _gpuMemoryText = "N/D";
    private string _gpuMemoryPercentText = "N/D";
    private string _cpuPowerText = "N/D";
    private string _memoryCapacityText = "Leyendo...";
    private string _memoryUsageText = "Leyendo...";
    private string _diskCText = "Leyendo...";
    private string _diskIoText = "N/D";
    private string _networkAdapter = "Buscando adaptador...";
    private string _networkIpv4 = "N/D";
    private string _networkDns = "N/D";
    private string _networkDownloadText = "N/D";
    private string _networkUploadText = "N/D";
    private double? _networkLatencyMilliseconds;
    private string _networkTotalsText = "RX/TX: N/D";
    private string _hardwareProviderStatusText = "INICIANDO";
    private string _hardwareSensorSummary = "Esperando lecturas del hardware...";
    private string _systemStatusText = "INITIALIZING MONITOR";
    private string _alertCountText = "Alertas: 0";
    private string _errorCountText = "Errores: 0";
    private string _criticalCountText = "Críticos: 0";
    private string _logDetailsTimeText = "Hora: N/D";
    private string _logDetailsSourceText = "Origen: sin selección";
    private string _logDetailsLevelText = "Nivel: N/D";
    private string _logDetailsIdText = "ID: N/D";
    private string _logDetailsMessageText = "Mensaje: selecciona una entrada.";
    private LogRow? _selectedLog;
    private string _selectedProcessName = "Monix";
    private string _selectedProcessPidText = "PID: N/D";
    private string _selectedProcessPriorityText = "Prioridad: N/D";
    private string _selectedProcessMemoryText = "Memoria: N/D";
    private string _selectedProcessCpuText = "CPU: N/D";
    private string _selectedProcessDescription = "Monix System Monitor";
    private string _selectedProcessThreadsText = "Hilos: N/D";
    private string _selectedProcessHandlesText = "Handles: N/D";
    private string _selectedProcessPathText = "Ruta: N/D";
    private string _processSearch = string.Empty;
    private string _processSort = "CPU";
    private string _processSummaryText = "Esperando inventario de procesos...";
    private string _overviewProcessSummaryText = "TASKS: WAITING FOR INVENTORY";
    private string _eventDetailsChannel = "Canal: sin selección";
    private string _eventDetailsLevel = "Nivel: N/D";
    private string _eventDetailsId = "ID: N/D";
    private string _eventDetailsMessage = "Mensaje: selecciona un evento.";
    private EventRow? _selectedEvent;
    private int _cpuWarningThreshold = 90;
    private int _gpuWarningThreshold = 90;
    private int _ramWarningThreshold = 90;
    private int _temperatureWarningThreshold = 80;
    private int _alertCount;
    private int _errorCount;
    private int _criticalCount;
    private bool _hardwareProviderLogged;
    private bool _processSourceActive;
    private bool _hardwareSourceActive;
    private bool _eventLogSourceActive;
    private bool _networkSourceActive;
    private int _sensorCountLogged = -1;
    private int _selectedProcessId = Environment.ProcessId;
    private IReadOnlyList<ProcessMetric> _latestProcessMetrics = Array.Empty<ProcessMetric>();
    private bool _settingsSaveWarningLogged;
    private bool _startWithWindows;
    private bool _minimizeOnStart;
    private bool _keepInBackground;
    private int _refreshInProgress;
    private int _eventRefreshInProgress;
    private bool _disposed;
    private string? _lastTelemetryError;
    private DateTime _lastTelemetryErrorUtc = DateTime.MinValue;
    private DateTime _lastHardwareSensorUiUpdateUtc = DateTime.MinValue;
    private int _selectedProcessDetailsPid = -1;
    private string? _selectedProcessDetailsName;
    private DateTime _selectedProcessDetailsLastReadUtc = DateTime.MinValue;

    public event PropertyChangedEventHandler? PropertyChanged;

    public DashboardViewModel()
    {
        var settings = MonixSettingsStore.Load();
        _cpuWarningThreshold = settings.CpuWarningThreshold;
        _gpuWarningThreshold = settings.GpuWarningThreshold;
        _ramWarningThreshold = settings.RamWarningThreshold;
        _temperatureWarningThreshold = settings.TemperatureWarningThreshold;
        _startWithWindows = settings.StartWithWindows;
        _minimizeOnStart = settings.MinimizeOnStart;
        _keepInBackground = settings.KeepInBackground;

        Processes = new ObservableCollection<ProcessRow>();
        OverviewProcesses = new ObservableCollection<ProcessRow>();
        Logs = new ObservableCollection<LogRow>();
        Events = new ObservableCollection<EventRow>();
        RecentEvents = new ObservableCollection<EventRow>();
        HardwareSensors = new ObservableCollection<HardwareSensorRow>();
        _logStore = new MonixLogStore();
        _allLogs.AddRange(_logStore.LoadRecent(300));
        _telemetry.Start();

        AddLog("Monix.Desktop", "INFO", "BOOT", "Monitor de sistema iniciado.");
        AddLog(
            "Hardware",
            _telemetry.HardwareProviderStarted ? "INFO" : "WARNING",
            "LHM",
            _telemetry.HardwareProviderStarted
                ? "LibreHardwareMonitor iniciado."
                : "No se ha encontrado Monix.Hw.exe; se usarán los sensores disponibles de Windows.");

        if (!WindowsStartupRegistration.TrySetEnabled(_startWithWindows, out var startupError))
        {
            _startWithWindows = WindowsStartupRegistration.IsEnabled();
            AddLog("Settings", "WARNING", "STARTUP", $"No se pudo sincronizar el inicio de Windows: {startupError}");
        }
    }

    public ObservableCollection<ProcessRow> Processes { get; }
    public ObservableCollection<ProcessRow> OverviewProcesses { get; }
    public ObservableCollection<LogRow> Logs { get; }
    public ObservableCollection<EventRow> Events { get; }
    public ObservableCollection<EventRow> RecentEvents { get; }
    public ObservableCollection<HardwareSensorRow> HardwareSensors { get; }
    public IReadOnlyList<LogRow> ExportableLogs => _filteredLogs.ToArray();
    public string LogResultsText { get => _logResultsText; private set => SetField(ref _logResultsText, value); }
    public string LogFilterText => _logFilterMode switch
    {
        1 => "FILTER: IMPORTANT",
        2 => "FILTER: ERRORS",
        3 => "FILTER: CRITICAL",
        _ => "FILTER: ALL"
    };
    public IReadOnlyList<EventRow> ExportableEvents => _allEvents.ToArray();
    public ObservableCollection<double> CpuHistory { get; } = new();
    public ObservableCollection<double> RamHistory { get; } = new();
    public ObservableCollection<double> RamPercentHistory { get; } = new();
    public ObservableCollection<double> GpuHistory { get; } = new();
    public ObservableCollection<double> VramPercentHistory { get; } = new();
    public ObservableCollection<double> DiskIoHistory { get; } = new();
    public ObservableCollection<double> NetworkDownHistory { get; } = new();
    public ObservableCollection<double> NetworkUpHistory { get; } = new();

    public bool IsProcessSourceActive
    {
        get => _processSourceActive;
        private set => SetField(ref _processSourceActive, value);
    }

    public bool IsHardwareSourceActive
    {
        get => _hardwareSourceActive;
        private set => SetField(ref _hardwareSourceActive, value);
    }

    public bool IsEventLogSourceActive
    {
        get => _eventLogSourceActive;
        private set => SetField(ref _eventLogSourceActive, value);
    }

    public bool IsNetworkSourceActive
    {
        get => _networkSourceActive;
        private set => SetField(ref _networkSourceActive, value);
    }

    public bool IsMonixSourceActive => true;
    public string EventSourceStatusText => _eventLogSourceActive
        ? $"{_allEvents.Count} eventos accesibles en System y Application."
        : "Registro de eventos sin lecturas disponibles.";

    public string SelectedSettingsTab
    {
        get => _selectedSettingsTab;
        private set => SetField(ref _selectedSettingsTab, value);
    }

    public string SelectedPage
    {
        get => _selectedPage;
        private set => SetField(ref _selectedPage, value);
    }

    public void SelectMainPage(string page)
    {
        if (page is "Overview" or "Hardware" or "Processes" or "Performance" or
            "Log" or "WindowsEvents" or "Network" or "Settings")
        {
            SelectedPage = page;
        }
    }

    public void SelectSettingsTab(string tab)
    {
        if (tab is "General" or "Monitoreo" or "Alertas" or "Visualización" or "Sensores")
            SelectedSettingsTab = tab;
    }

    public string CurrentClock
    {
        get => _currentClock;
        private set => SetField(ref _currentClock, value);
    }

    public int CpuPercent
    {
        get => _cpuPercent;
        private set
        {
            if (SetField(ref _cpuPercent, value))
                OnPropertyChanged(nameof(CpuPercentText));
        }
    }

    public int RamPercent
    {
        get => _ramPercent;
        private set
        {
            if (SetField(ref _ramPercent, value))
                OnPropertyChanged(nameof(RamPercentText));
        }
    }

    public int GpuPercent
    {
        get => _gpuPercent;
        private set
        {
            if (SetField(ref _gpuPercent, value))
                OnPropertyChanged(nameof(GpuPercentText));
        }
    }

    public int DiskPercent
    {
        get => _diskPercent;
        private set
        {
            if (SetField(ref _diskPercent, value))
                OnPropertyChanged(nameof(DiskPercentText));
        }
    }

    public string CpuPercentText => $"{CpuPercent}%";
    public string RamPercentText => $"{RamPercent}%";
    public string GpuPercentText => _gpuAvailable ? $"{GpuPercent}%" : "N/D";
    public string DiskPercentText => $"{DiskPercent}%";
    public string Uptime { get => _uptime; private set => SetField(ref _uptime, value); }
    public string ProcessorName { get => _processorName; private set => SetField(ref _processorName, value); }
    public string ProcessorThreadsText { get => _processorThreadsText; private set => SetField(ref _processorThreadsText, value); }
    public string GraphicsAdapterName { get => _graphicsAdapterName; private set => SetField(ref _graphicsAdapterName, value); }
    public string CpuTemperatureText { get => _cpuTemperatureText; private set => SetField(ref _cpuTemperatureText, value); }
    public string GpuTemperatureText { get => _gpuTemperatureText; private set => SetField(ref _gpuTemperatureText, value); }
    public string BoardTemperatureText { get => _boardTemperatureText; private set => SetField(ref _boardTemperatureText, value); }
    public string VrmTemperatureText { get => _vrmTemperatureText; private set => SetField(ref _vrmTemperatureText, value); }
    public string CpuClockText { get => _cpuClockText; private set => SetField(ref _cpuClockText, value); }
    public string GpuClockText { get => _gpuClockText; private set => SetField(ref _gpuClockText, value); }
    public string GpuMemoryText { get => _gpuMemoryText; private set => SetField(ref _gpuMemoryText, value); }
    public string GpuMemoryPercentText { get => _gpuMemoryPercentText; private set => SetField(ref _gpuMemoryPercentText, value); }
    public string CpuPowerText { get => _cpuPowerText; private set => SetField(ref _cpuPowerText, value); }
    public string MemoryCapacityText { get => _memoryCapacityText; private set => SetField(ref _memoryCapacityText, value); }
    public string MemoryUsageText { get => _memoryUsageText; private set => SetField(ref _memoryUsageText, value); }
    public string MemoryUsedText => MemoryUsageText.Split(" / ", StringSplitOptions.None)[0];
    public string DiskCText { get => _diskCText; private set => SetField(ref _diskCText, value); }
    public string DiskIoText { get => _diskIoText; private set => SetField(ref _diskIoText, value); }
    public string NetworkAdapter { get => _networkAdapter; private set => SetField(ref _networkAdapter, value); }
    public string NetworkIpv4 { get => _networkIpv4; private set => SetField(ref _networkIpv4, value); }
    public string NetworkDns { get => _networkDns; private set => SetField(ref _networkDns, value); }
    public string NetworkDownloadText { get => _networkDownloadText; private set => SetField(ref _networkDownloadText, value); }
    public string NetworkUploadText { get => _networkUploadText; private set => SetField(ref _networkUploadText, value); }
    public string NetworkTotalsText { get => _networkTotalsText; private set => SetField(ref _networkTotalsText, value); }
    public string HardwareProviderStatusText { get => _hardwareProviderStatusText; private set => SetField(ref _hardwareProviderStatusText, value); }
    public string HardwareProviderCompactStatusText => HardwareProviderStartedDisplay(_hardwareProviderStatusText);
    public string HardwareSensorSummary { get => _hardwareSensorSummary; private set => SetField(ref _hardwareSensorSummary, value); }

    private static string HardwareProviderStartedDisplay(string status) =>
        status switch
        {
            "LIBREHARDWAREMONITOR ONLINE" => "LHM ONLINE",
            "LIBREHARDWAREMONITOR ONLINE · SIN SENSORES" => "LHM SIN SENSORES",
            _ => "SENSORES NO DISPONIBLES"
        };
    public string SystemStatusText { get => _systemStatusText; private set => SetField(ref _systemStatusText, value); }
    public string AlertCountText { get => _alertCountText; private set => SetField(ref _alertCountText, value); }
    public string ErrorCountText { get => _errorCountText; private set => SetField(ref _errorCountText, value); }
    public string CriticalCountText { get => _criticalCountText; private set => SetField(ref _criticalCountText, value); }
    public string LogDetailsTimeText { get => _logDetailsTimeText; private set => SetField(ref _logDetailsTimeText, value); }
    public string LogDetailsSourceText { get => _logDetailsSourceText; private set => SetField(ref _logDetailsSourceText, value); }
    public string LogDetailsLevelText { get => _logDetailsLevelText; private set => SetField(ref _logDetailsLevelText, value); }
    public string LogDetailsIdText { get => _logDetailsIdText; private set => SetField(ref _logDetailsIdText, value); }
    public string LogDetailsMessageText { get => _logDetailsMessageText; private set => SetField(ref _logDetailsMessageText, value); }
    public string SelectedProcessName { get => _selectedProcessName; private set => SetField(ref _selectedProcessName, value); }
    public string SelectedProcessPidText { get => _selectedProcessPidText; private set => SetField(ref _selectedProcessPidText, value); }
    public string SelectedProcessPriorityText { get => _selectedProcessPriorityText; private set => SetField(ref _selectedProcessPriorityText, value); }
    public string SelectedProcessMemoryText { get => _selectedProcessMemoryText; private set => SetField(ref _selectedProcessMemoryText, value); }
    public string SelectedProcessCpuText { get => _selectedProcessCpuText; private set => SetField(ref _selectedProcessCpuText, value); }
    public string SelectedProcessDescription { get => _selectedProcessDescription; private set => SetField(ref _selectedProcessDescription, value); }
    public string SelectedProcessThreadsText { get => _selectedProcessThreadsText; private set => SetField(ref _selectedProcessThreadsText, value); }
    public string SelectedProcessHandlesText { get => _selectedProcessHandlesText; private set => SetField(ref _selectedProcessHandlesText, value); }
    public string SelectedProcessPathText { get => _selectedProcessPathText; private set => SetField(ref _selectedProcessPathText, value); }
    public string ProcessSummaryText { get => _processSummaryText; private set => SetField(ref _processSummaryText, value); }
    public string OverviewProcessSummaryText { get => _overviewProcessSummaryText; private set => SetField(ref _overviewProcessSummaryText, value); }
    public string ProcessInventoryCompactText => $"PROCESSES....... {_latestProcessMetrics.Count}";
    public string HardwareSensorCompactCountText => $"SENSORS......... {HardwareSensors.Count}";
    public string CpuStatusLine => $"CPU............... {CpuPercentText,-4} [ {(CpuPercent >= CpuWarningThreshold ? "WARN" : "OK")} ]";
    public string MemoryStatusLine => $"MEMORY............ {RamPercentText,-4} [ {(RamPercent >= RamWarningThreshold ? "WARN" : "OK")} ]";
    public string GpuStatusLine => !_gpuAvailable
        ? "GPU............... N/D  [ N/D ]"
        : $"GPU............... {GpuPercentText,-4} [ {(GpuPercent >= GpuWarningThreshold ? "WARN" : "OK")} ]";
    public string StorageStatusLine => $"STORAGE........... {DiskPercentText,-4} [ {(DiskPercent >= 95 ? "WARN" : "OK")} ]";
    public string NetworkStatusLine => !IsNetworkSourceActive || !_networkLatencyMilliseconds.HasValue
        ? "NETWORK........... N/D  [ N/D ]"
        : $"NETWORK........... {_networkLatencyMilliseconds.Value:0.0} ms [ {(_networkLatencyMilliseconds.Value > 100 ? "WARN" : "OK")} ]";
    public string ThermalStatusLine => !_maximumTemperatureCelsius.HasValue
        ? "THERMAL........... N/D  [ N/D ]"
        : $"THERMAL........... {_maximumTemperatureCelsius.Value:0.0} C  [ {(_maximumTemperatureCelsius.Value >= TemperatureWarningThreshold ? "WARN" : "OK")} ]";
    public string SensorStatusLine => IsHardwareSourceActive
        ? $"SENSORS........... {HardwareSensors.Count} ONLINE"
        : "SENSORS........... OFFLINE";

    public string ProcessSearch
    {
        get => _processSearch;
        set
        {
            if (SetField(ref _processSearch, value ?? string.Empty))
                RefreshProcessRows();
        }
    }

    public string ProcessSort
    {
        get => _processSort;
        set
        {
            var normalized = value is "Memory" or "Name" or "PID" ? value : "CPU";
            if (SetField(ref _processSort, normalized))
                RefreshProcessRows();
        }
    }

    public int SelectedProcessId => _selectedProcessId;
    public string EventDetailsChannel { get => _eventDetailsChannel; private set => SetField(ref _eventDetailsChannel, value); }
    public string EventDetailsLevel
    {
        get => _eventDetailsLevel;
        private set
        {
            if (SetField(ref _eventDetailsLevel, value))
                OnPropertyChanged(nameof(EventDetailsIdLevel));
        }
    }
    public string EventDetailsId
    {
        get => _eventDetailsId;
        private set
        {
            if (SetField(ref _eventDetailsId, value))
                OnPropertyChanged(nameof(EventDetailsIdLevel));
        }
    }
    public string EventDetailsIdLevel => $"{EventDetailsId}   {EventDetailsLevel}";
    public string EventDetailsMessage { get => _eventDetailsMessage; private set => SetField(ref _eventDetailsMessage, value); }

    private double _maximumNetworkDownload = -1;
    private double _maximumNetworkUpload = -1;
    public string GpuSensorSummary => $"Temp: {GpuTemperatureText}   Uso: {GpuPercentText}";
    public string ThermalSummaryPrimary => $"CPU: {CpuTemperatureText}   GPU: {GpuTemperatureText}";
    public string ThermalSummarySecondary => $"Placa: {BoardTemperatureText}   VRM: {VrmTemperatureText}";
    public string DiskIoHardwareText => $"I/O: {DiskIoText}";
    public string CpuCurrentText => $"Actual: {CpuPercentText}";
    public string MemoryCurrentText => $"Actual: {MemoryUsageText}";
    public string NetworkTrafficText => $"↓ {NetworkDownloadText}   ↑ {NetworkUploadText}";
    public string NetworkAdapterDisplay => $"Adaptador: {NetworkAdapter}";
    public string NetworkDownloadDisplay => $"Descarga: {NetworkDownloadText}";
    public string NetworkLatencyText => !_networkLatencyMilliseconds.HasValue
        ? "Latencia LAN: N/D"
        : _networkLatencyMilliseconds.Value < 1
            ? "Latencia LAN: <1 ms"
            : $"Latencia LAN: {_networkLatencyMilliseconds.Value:0} ms";
    public string NetworkUploadDisplay => $"Subida: {NetworkUploadText}";
    public string NetworkDownloadMaxText => _maximumNetworkDownload >= 0
        ? $"Máx: {_maximumNetworkDownload:0.00} Mbps"
        : "Máx: N/D";
    public string NetworkUploadMaxText => _maximumNetworkUpload >= 0
        ? $"Máx: {_maximumNetworkUpload:0.00} Mbps"
        : "Máx: N/D";
    public string NetworkIpv4Display => $"IP: {NetworkIpv4}";
    public string NetworkDnsDisplay => $"DNS: {NetworkDns}";

    private bool _gpuAvailable;
    private double? _maximumTemperatureCelsius;

    public bool IsPaused
    {
        get => _isPaused;
        private set
        {
            if (!SetField(ref _isPaused, value))
                return;

            OnPropertyChanged(nameof(PauseButtonText));
            if (!value)
                RefreshLogs();
        }
    }

    public string PauseButtonText => IsPaused ? "[Reanudar]" : "[Pausar]";

    public bool StartWithWindows
    {
        get => _startWithWindows;
        set
        {
            if (_startWithWindows == value)
                return;

            if (!WindowsStartupRegistration.TrySetEnabled(value, out var error))
            {
                OnPropertyChanged();
                AddLog("Settings", "ERROR", "STARTUP", $"No se pudo cambiar el inicio de Windows: {error}");
                return;
            }

            if (SetField(ref _startWithWindows, value))
                PersistSettings();
        }
    }

    public bool MinimizeOnStart
    {
        get => _minimizeOnStart;
        set
        {
            if (SetField(ref _minimizeOnStart, value))
                PersistSettings();
        }
    }

    public bool KeepInBackground
    {
        get => _keepInBackground;
        set
        {
            if (SetField(ref _keepInBackground, value))
                PersistSettings();
        }
    }

    public int CpuWarningThreshold { get => _cpuWarningThreshold; set => SetThreshold(ref _cpuWarningThreshold, value, 1, 100); }
    public int GpuWarningThreshold { get => _gpuWarningThreshold; set => SetThreshold(ref _gpuWarningThreshold, value, 1, 100); }
    public int RamWarningThreshold { get => _ramWarningThreshold; set => SetThreshold(ref _ramWarningThreshold, value, 1, 100); }
    public int TemperatureWarningThreshold { get => _temperatureWarningThreshold; set => SetThreshold(ref _temperatureWarningThreshold, value, 1, 120); }

    private void SetThreshold(ref int field, int value, int minimum, int maximum)
    {
        if (SetField(ref field, Math.Clamp(value, minimum, maximum)))
            PersistSettings();
    }

    private void PersistSettings()
    {
        var saved = MonixSettingsStore.Save(new MonixSettings(
            CpuWarningThreshold,
            GpuWarningThreshold,
            RamWarningThreshold,
            TemperatureWarningThreshold,
            StartWithWindows,
            MinimizeOnStart,
            KeepInBackground));

        if (saved)
        {
            _settingsSaveWarningLogged = false;
            return;
        }

        if (_settingsSaveWarningLogged)
            return;

        _settingsSaveWarningLogged = true;
        AddLog("Settings", "ERROR", "SAVE", "No se pudieron guardar los umbrales en el perfil local.");
    }

    public async Task RefreshAsync()
    {
        if (_disposed || Interlocked.Exchange(ref _refreshInProgress, 1) != 0)
            return;

        try
        {
            SystemTelemetrySnapshot snapshot;
            try
            {
                snapshot = await Task.Run(_telemetry.Capture);
            }
            catch (Exception ex)
            {
                if (!_disposed)
                    LogTelemetryCaptureFailure(ex);
                return;
            }

            if (!_disposed)
            {
                try
                {
                    ApplySnapshot(snapshot);
                }
                catch (Exception ex)
                {
                    LogTelemetryCaptureFailure(ex);
                }
            }
        }
        finally
        {
            Volatile.Write(ref _refreshInProgress, 0);
        }
    }

    private void LogTelemetryCaptureFailure(Exception exception)
    {
        var now = DateTime.UtcNow;
        var message = $"{exception.GetType().Name}: {exception.Message}";
        if (string.Equals(message, _lastTelemetryError, StringComparison.Ordinal) &&
            now - _lastTelemetryErrorUtc < TimeSpan.FromSeconds(30))
            return;

        _lastTelemetryError = message;
        _lastTelemetryErrorUtc = now;
        AddLog("Telemetry", "ERROR", "CAPTURE", $"No se pudo actualizar la telemetría: {message}");
    }

    private void ApplySnapshot(SystemTelemetrySnapshot snapshot)
    {
        CurrentClock = DateTime.Now.ToString("HH:mm:ss  dd/MM/yyyy");
        CpuPercent = (int)Math.Round(snapshot.CpuPercent);
        RamPercent = (int)Math.Round(snapshot.RamPercent);
        _gpuAvailable = snapshot.GpuPercent.HasValue;
        GpuPercent = (int)Math.Round(snapshot.GpuPercent ?? 0);
        OnPropertyChanged(nameof(GpuPercentText));
        DiskPercent = (int)Math.Round(snapshot.DiskPercent);
        Uptime = snapshot.Uptime;

        ProcessorName = snapshot.ProcessorName;
        ProcessorThreadsText = $"{snapshot.ProcessorThreads} procesadores lógicos";
        GraphicsAdapterName = snapshot.GraphicsAdapterName;

        CpuTemperatureText = FormatTemperature(snapshot.CpuTemperature);
        GpuTemperatureText = FormatTemperature(snapshot.GpuTemperature);
        BoardTemperatureText = FormatTemperature(snapshot.BoardTemperature);
        VrmTemperatureText = FormatTemperature(snapshot.VrmTemperature);
        CpuClockText = FormatFrequency(snapshot.CpuClockMHz);
        GpuClockText = FormatFrequency(snapshot.GpuClockMHz);
        GpuMemoryText = FormatVram(snapshot.GpuMemoryUsedMb, snapshot.GpuMemoryTotalMb);
        GpuMemoryPercentText = snapshot.GpuMemoryUsedMb is >= 0 && snapshot.GpuMemoryTotalMb is > 0
            ? $"{snapshot.GpuMemoryUsedMb.Value / snapshot.GpuMemoryTotalMb.Value * 100:0}%"
            : "N/D";
        CpuPowerText = snapshot.CpuPowerWatts.HasValue
            ? $"{snapshot.CpuPowerWatts.Value:0.0} W"
            : "N/D";

        MemoryCapacityText = FormatBytes(snapshot.MemoryTotalBytes);
        MemoryUsageText = $"{FormatBytes(snapshot.MemoryUsedBytes)} / {FormatBytes(snapshot.MemoryTotalBytes)} ({RamPercent}%)";
        OnPropertyChanged(nameof(MemoryUsedText));
        DiskCText = $"{snapshot.DriveName}  {FormatBytes((ulong)Math.Max(0, snapshot.DriveUsedBytes))} / {FormatBytes((ulong)Math.Max(0, snapshot.DriveTotalBytes))}  ({DiskPercent}%)";
        DiskIoText = snapshot.DiskReadMbPerSecond.HasValue || snapshot.DiskWriteMbPerSecond.HasValue
            ? $"R: {FormatRate(snapshot.DiskReadMbPerSecond)}  W: {FormatRate(snapshot.DiskWriteMbPerSecond)}"
            : "R/W: N/D";
        NetworkAdapter = snapshot.NetworkAdapter;
        NetworkIpv4 = snapshot.NetworkIpv4;
        NetworkDns = snapshot.NetworkDns;
        IsHardwareSourceActive = snapshot.HardwareProviderAvailable && snapshot.HardwareSensorCount > 0;
        IsNetworkSourceActive = !string.IsNullOrWhiteSpace(snapshot.NetworkIpv4) &&
                                snapshot.NetworkIpv4 != "N/D" &&
                                snapshot.NetworkAdapter != "Sin adaptador activo";
        NetworkDownloadText = FormatNetworkRate(snapshot.NetworkDownloadMbps);
        NetworkUploadText = FormatNetworkRate(snapshot.NetworkUploadMbps);
        _networkLatencyMilliseconds = snapshot.NetworkLatencyMilliseconds;
        OnPropertyChanged(nameof(NetworkLatencyText));
        if (snapshot.NetworkDownloadMbps >= 0)
            _maximumNetworkDownload = Math.Max(_maximumNetworkDownload, snapshot.NetworkDownloadMbps);
        if (snapshot.NetworkUploadMbps >= 0)
            _maximumNetworkUpload = Math.Max(_maximumNetworkUpload, snapshot.NetworkUploadMbps);
        NetworkTotalsText = $"RX/TX: {FormatBytes((ulong)Math.Max(0, snapshot.NetworkReceivedBytes))} / {FormatBytes((ulong)Math.Max(0, snapshot.NetworkSentBytes))}";
        HardwareProviderStatusText = !snapshot.HardwareProviderAvailable
            ? "SENSORES EXTERNOS NO DISPONIBLES"
            : snapshot.HardwareSensorCount > 0
                ? "LIBREHARDWAREMONITOR ONLINE"
                : "LIBREHARDWAREMONITOR ONLINE · SIN SENSORES";
        OnPropertyChanged(nameof(HardwareProviderCompactStatusText));
        HardwareSensorSummary = !snapshot.HardwareProviderAvailable
            ? "Proveedor de hardware no disponible."
            : snapshot.HardwareSensorCount > 0
                ? $"Sensores detectados: {snapshot.HardwareSensorCount}."
                : "El proveedor está conectado, pero no devuelve sensores.";

        if (!ReferenceEquals(_latestProcessMetrics, snapshot.Processes))
            UpdateProcesses(snapshot.Processes);

        var nowUtc = DateTime.UtcNow;
        if (snapshot.HardwareSensors.Count != HardwareSensors.Count ||
            nowUtc - _lastHardwareSensorUiUpdateUtc >= TimeSpan.FromSeconds(2))
        {
            UpdateHardwareSensors(snapshot.HardwareSensors);
            _lastHardwareSensorUiUpdateUtc = nowUtc;
        }

        AddHistory(CpuHistory, snapshot.CpuPercent);
        AddHistory(RamHistory, snapshot.MemoryTotalBytes == 0 ? 0 : snapshot.MemoryUsedBytes / 1073741824.0);
        AddHistory(RamPercentHistory, snapshot.RamPercent);
        if (snapshot.GpuPercent.HasValue)
            AddHistory(GpuHistory, snapshot.GpuPercent.Value);
        if (snapshot.GpuMemoryUsedMb is >= 0 && snapshot.GpuMemoryTotalMb is > 0)
            AddHistory(VramPercentHistory, snapshot.GpuMemoryUsedMb.Value / snapshot.GpuMemoryTotalMb.Value * 100);
        if (snapshot.DiskReadMbPerSecond.HasValue || snapshot.DiskWriteMbPerSecond.HasValue)
            AddHistory(DiskIoHistory, (snapshot.DiskReadMbPerSecond ?? 0) + (snapshot.DiskWriteMbPerSecond ?? 0));
        if (snapshot.NetworkDownloadMbps >= 0)
            AddHistory(NetworkDownHistory, snapshot.NetworkDownloadMbps);
        if (snapshot.NetworkUploadMbps >= 0)
            AddHistory(NetworkUpHistory, snapshot.NetworkUploadMbps);

        CheckAlert("CPU", snapshot.CpuPercent >= CpuWarningThreshold, "CPU", $"{CpuPercent}% de uso.");
        CheckAlert("RAM", snapshot.RamPercent >= RamWarningThreshold, "RAM", $"{RamPercent}% de uso.");
        CheckAlert("GPU", snapshot.GpuPercent.HasValue && snapshot.GpuPercent.Value >= GpuWarningThreshold,
            "GPU", snapshot.GpuPercent.HasValue ? $"{snapshot.GpuPercent.Value:0}% de uso." : "Sensor de carga no disponible.");
        var maxTemperature = new[] { snapshot.CpuTemperature, snapshot.GpuTemperature, snapshot.BoardTemperature, snapshot.VrmTemperature }
            .Where(value => value.HasValue)
            .Select(value => value!.Value)
            .DefaultIfEmpty(double.NaN)
            .Max();
        _maximumTemperatureCelsius = double.IsNaN(maxTemperature) ? null : maxTemperature;
        CheckAlert("TEMP", !double.IsNaN(maxTemperature) && maxTemperature >= TemperatureWarningThreshold,
            "Thermal", double.IsNaN(maxTemperature) ? "Sin sensores de temperatura válidos." : $"{maxTemperature:0.0} °C.");

        if (!_hardwareProviderLogged && snapshot.HardwareProviderAvailable)
        {
            AddLog("Hardware", "INFO", "LHM", "El proveedor de sensores está transmitiendo lecturas.");
            _hardwareProviderLogged = true;
        }

        if (snapshot.HardwareSensorCount != _sensorCountLogged && snapshot.HardwareSensorCount > 0)
        {
            AddLog("Hardware", "INFO", "SENSORS", $"{snapshot.HardwareSensorCount} sensores devueltos por el proveedor.");
            _sensorCountLogged = snapshot.HardwareSensorCount;
        }

        RefreshSummary();
        OnPropertyChanged(nameof(CpuPercentText));
        OnPropertyChanged(nameof(RamPercentText));
        OnPropertyChanged(nameof(GpuPercentText));
        OnPropertyChanged(nameof(DiskPercentText));
        OnPropertyChanged(nameof(GpuSensorSummary));
        OnPropertyChanged(nameof(ThermalSummaryPrimary));
        OnPropertyChanged(nameof(ThermalSummarySecondary));
        OnPropertyChanged(nameof(DiskIoHardwareText));
        OnPropertyChanged(nameof(CpuCurrentText));
        OnPropertyChanged(nameof(MemoryCurrentText));
        OnPropertyChanged(nameof(NetworkTrafficText));
        OnPropertyChanged(nameof(NetworkAdapterDisplay));
        OnPropertyChanged(nameof(NetworkDownloadDisplay));
        OnPropertyChanged(nameof(NetworkUploadDisplay));
        OnPropertyChanged(nameof(NetworkDownloadMaxText));
        OnPropertyChanged(nameof(NetworkUploadMaxText));
        OnPropertyChanged(nameof(NetworkIpv4Display));
        OnPropertyChanged(nameof(NetworkDnsDisplay));
        OnPropertyChanged(nameof(CpuStatusLine));
        OnPropertyChanged(nameof(MemoryStatusLine));
        OnPropertyChanged(nameof(GpuStatusLine));
        OnPropertyChanged(nameof(StorageStatusLine));
        OnPropertyChanged(nameof(NetworkStatusLine));
        OnPropertyChanged(nameof(ThermalStatusLine));
        OnPropertyChanged(nameof(SensorStatusLine));
    }

    private void UpdateHardwareSensors(IReadOnlyList<HardwareSensorMetric> metrics)
    {
        var valid = metrics
            .Where(metric => double.IsFinite(metric.Value) && metric.Value >= 0)
            .GroupBy(metric => HardwareSensorRow.CreateKey(
                metric.Identifier, metric.Hardware, metric.Name, metric.Type), StringComparer.Ordinal)
            .Select(group => group.First())
            .OrderBy(metric => metric.Hardware, StringComparer.OrdinalIgnoreCase)
            .ThenBy(metric => metric.Type, StringComparer.OrdinalIgnoreCase)
            .ThenBy(metric => metric.Name, StringComparer.OrdinalIgnoreCase)
            .ToArray();

        var activeKeys = valid
            .Select(metric => HardwareSensorRow.CreateKey(
                metric.Identifier, metric.Hardware, metric.Name, metric.Type))
            .ToHashSet(StringComparer.Ordinal);

        for (var index = HardwareSensors.Count - 1; index >= 0; index--)
        {
            if (!activeKeys.Contains(HardwareSensors[index].Key))
                HardwareSensors.RemoveAt(index);
        }

        for (var targetIndex = 0; targetIndex < valid.Length; targetIndex++)
        {
            var metric = valid[targetIndex];
            var key = HardwareSensorRow.CreateKey(
                metric.Identifier, metric.Hardware, metric.Name, metric.Type);
            var existingIndex = -1;
            for (var index = 0; index < HardwareSensors.Count; index++)
            {
                if (HardwareSensors[index].Key == key)
                {
                    existingIndex = index;
                    break;
                }
            }

            if (existingIndex < 0)
            {
                var newRow = new HardwareSensorRow(
                    metric.Identifier,
                    metric.Hardware,
                    metric.Name,
                    metric.Type,
                    metric.Value,
                    metric.Unit);
                if (targetIndex >= HardwareSensors.Count)
                    HardwareSensors.Add(newRow);
                else
                    HardwareSensors.Insert(targetIndex, newRow);
                continue;
            }

            var row = HardwareSensors[existingIndex];
            row.Update(metric.Value);
            if (existingIndex != targetIndex)
            {
                HardwareSensors.RemoveAt(existingIndex);
                if (targetIndex >= HardwareSensors.Count)
                    HardwareSensors.Add(row);
                else
                    HardwareSensors.Insert(targetIndex, row);
            }
        }

        OnPropertyChanged(nameof(HardwareSensorRowsText));
        OnPropertyChanged(nameof(HardwareSensorCompactCountText));
    }

    public string HardwareSensorRowsText => $"Sensores: {HardwareSensors.Count}";

    private void UpdateProcesses(IReadOnlyList<ProcessMetric> metrics)
    {
        _latestProcessMetrics = metrics;
        IsProcessSourceActive = metrics.Count > 0;
        if (!metrics.Any(metric => metric.Pid == _selectedProcessId))
            _selectedProcessId = metrics.Count > 0 ? metrics[0].Pid : 0;

        RefreshProcessRows();
        RefreshOverviewProcesses();
        UpdateSelectedProcessDetails();
    }

    private void RefreshOverviewProcesses()
    {
        var visible = _latestProcessMetrics
            .OrderByDescending(metric => metric.CpuPercent)
            .ThenByDescending(metric => metric.MemoryBytes)
            .Take(5)
            .ToArray();
        var visibleIds = visible
            .Select(metric => metric.Pid.ToString(System.Globalization.CultureInfo.InvariantCulture))
            .ToHashSet(StringComparer.Ordinal);

        for (var index = OverviewProcesses.Count - 1; index >= 0; index--)
        {
            if (!visibleIds.Contains(OverviewProcesses[index].Pid))
                OverviewProcesses.RemoveAt(index);
        }

        for (var targetIndex = 0; targetIndex < visible.Length; targetIndex++)
        {
            var metric = visible[targetIndex];
            var pid = metric.Pid.ToString(System.Globalization.CultureInfo.InvariantCulture);
            var existingIndex = -1;
            for (var index = 0; index < OverviewProcesses.Count; index++)
            {
                if (OverviewProcesses[index].Pid == pid)
                {
                    existingIndex = index;
                    break;
                }
            }

            var highlighted = metric.Pid == _selectedProcessId;
            if (existingIndex < 0)
            {
                OverviewProcesses.Insert(targetIndex, new ProcessRow(
                    pid,
                    metric.Name,
                    $"{metric.CpuPercent:0.0}%",
                    FormatBytes((ulong)Math.Max(0, metric.MemoryBytes)),
                    metric.State,
                    highlighted,
                    metric.ThreadCount,
                    metric.HandleCount));
                continue;
            }

            var row = OverviewProcesses[existingIndex];
            row.Name = metric.Name;
            row.Cpu = $"{metric.CpuPercent:0.0}%";
            row.Memory = FormatBytes((ulong)Math.Max(0, metric.MemoryBytes));
            row.State = metric.State;
            row.Highlighted = highlighted;

            if (existingIndex != targetIndex)
                OverviewProcesses.Move(existingIndex, targetIndex);
        }

        var workingSet = _latestProcessMetrics.Sum(metric => (double)Math.Max(0, metric.MemoryBytes));
        OverviewProcessSummaryText =
            $"TASKS: {_latestProcessMetrics.Count}  /  TOP 5 CPU  /  WS: {FormatBytes((ulong)Math.Max(0, workingSet))}";
    }

    private void RefreshProcessRows()
    {
        IEnumerable<ProcessMetric> query = _latestProcessMetrics;
        if (!string.IsNullOrWhiteSpace(ProcessSearch))
        {
            var search = ProcessSearch.Trim();
            query = query.Where(metric =>
                metric.Name.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                metric.Pid.ToString(System.Globalization.CultureInfo.InvariantCulture).Contains(search, StringComparison.Ordinal));
        }

        query = ProcessSort switch
        {
            "Memory" => query.OrderByDescending(metric => metric.MemoryBytes).ThenByDescending(metric => metric.CpuPercent),
            "Name" => query.OrderBy(metric => metric.Name, StringComparer.OrdinalIgnoreCase).ThenBy(metric => metric.Pid),
            "PID" => query.OrderBy(metric => metric.Pid),
            _ => query.OrderByDescending(metric => metric.CpuPercent).ThenByDescending(metric => metric.MemoryBytes)
        };

        var visible = query.Take(512).ToArray();
        var visibleIds = visible.Select(metric => metric.Pid.ToString(System.Globalization.CultureInfo.InvariantCulture))
            .ToHashSet(StringComparer.Ordinal);

        for (var index = Processes.Count - 1; index >= 0; index--)
        {
            if (!visibleIds.Contains(Processes[index].Pid))
                Processes.RemoveAt(index);
        }

        for (var targetIndex = 0; targetIndex < visible.Length; targetIndex++)
        {
            var metric = visible[targetIndex];
            var pid = metric.Pid.ToString(System.Globalization.CultureInfo.InvariantCulture);
            var existingIndex = -1;
            for (var index = 0; index < Processes.Count; index++)
            {
                if (Processes[index].Pid == pid)
                {
                    existingIndex = index;
                    break;
                }
            }

            var highlighted = metric.Pid == _selectedProcessId;
            if (existingIndex < 0)
            {
                Processes.Insert(targetIndex, new ProcessRow(
                    pid,
                    metric.Name,
                    $"{metric.CpuPercent:0.0}%",
                    FormatBytes((ulong)Math.Max(0, metric.MemoryBytes)),
                    metric.State,
                    highlighted,
                    metric.ThreadCount,
                    metric.HandleCount));
                continue;
            }

            var row = Processes[existingIndex];
            row.Name = metric.Name;
            row.Cpu = $"{metric.CpuPercent:0.0}%";
            row.Memory = FormatBytes((ulong)Math.Max(0, metric.MemoryBytes));
            row.State = metric.State;
            row.Threads = metric.ThreadCount < 0 ? "N/D" : metric.ThreadCount.ToString(System.Globalization.CultureInfo.InvariantCulture);
            row.Handles = metric.HandleCount < 0 ? "N/D" : metric.HandleCount.ToString(System.Globalization.CultureInfo.InvariantCulture);
            row.Highlighted = highlighted;

            if (existingIndex != targetIndex)
                Processes.Move(existingIndex, targetIndex);
        }

        var workingSet = _latestProcessMetrics.Sum(metric => (double)Math.Max(0, metric.MemoryBytes));
        ProcessSummaryText = $"INVENTORY: {_latestProcessMetrics.Count}  ·  DISPLAYED: {visible.Length}  ·  WORKING SET: {FormatBytes((ulong)Math.Max(0, workingSet))}";
        OnPropertyChanged(nameof(ProcessInventoryCompactText));
        OnPropertyChanged(nameof(SelectedProcessId));
    }

    public void SelectProcess(int processId)
    {
        if (!_latestProcessMetrics.Any(metric => metric.Pid == processId))
            return;

        _selectedProcessId = processId;
        for (var index = 0; index < Processes.Count; index++)
        {
            var row = Processes[index];
            row.Highlighted = row.Pid == processId.ToString();
        }

        foreach (var row in OverviewProcesses)
            row.Highlighted = row.Pid == processId.ToString();

        UpdateSelectedProcessDetails();
    }

    private void UpdateSelectedProcessDetails()
    {
        var metric = _latestProcessMetrics.FirstOrDefault(item => item.Pid == _selectedProcessId);
        if (metric is null)
        {
            _selectedProcessDetailsPid = -1;
            _selectedProcessDetailsName = null;
            SelectedProcessName = "Proceso no disponible";
            SelectedProcessPidText = "PID: N/D";
            SelectedProcessPriorityText = "Prioridad: N/D";
            SelectedProcessMemoryText = "Memoria: N/D";
            SelectedProcessCpuText = "CPU: N/D";
            SelectedProcessDescription = "Descripción: el proceso terminó o no se pudo consultar.";
            SelectedProcessThreadsText = "Hilos: N/D";
            SelectedProcessHandlesText = "Handles: N/D";
            SelectedProcessPathText = "Ruta: N/D";
            return;
        }

        SelectedProcessName = metric.Name;
        SelectedProcessPidText = $"PID: {metric.Pid}";
        SelectedProcessMemoryText = $"Memoria: {FormatBytes((ulong)Math.Max(0, metric.MemoryBytes))}";
        SelectedProcessCpuText = $"CPU: {metric.CpuPercent:0.0}%";
        SelectedProcessThreadsText = metric.ThreadCount < 0 ? "Hilos: N/D" : $"Hilos: {metric.ThreadCount}";
        SelectedProcessHandlesText = metric.HandleCount < 0 ? "Handles: N/D" : $"Handles: {metric.HandleCount}";

        var now = DateTime.UtcNow;
        if (_selectedProcessDetailsPid == metric.Pid &&
            string.Equals(_selectedProcessDetailsName, metric.Name, StringComparison.Ordinal) &&
            now - _selectedProcessDetailsLastReadUtc < TimeSpan.FromSeconds(30))
            return;

        _selectedProcessDetailsPid = metric.Pid;
        _selectedProcessDetailsName = metric.Name;
        _selectedProcessDetailsLastReadUtc = now;

        try
        {
            using var process = Process.GetProcessById(metric.Pid);
            SelectedProcessPriorityText = $"Prioridad: {process.PriorityClass}";
            var fileName = process.MainModule?.FileName;
            SelectedProcessPathText = string.IsNullOrWhiteSpace(fileName)
                ? "Ruta: acceso restringido"
                : $"Ruta: {fileName}";
            var description = string.IsNullOrWhiteSpace(fileName)
                ? null
                : FileVersionInfo.GetVersionInfo(fileName).FileDescription;
            SelectedProcessDescription = string.IsNullOrWhiteSpace(description)
                ? "Descripción: no publicada por el ejecutable."
                : $"Descripción: {description}";
        }
        catch (InvalidOperationException)
        {
            SelectedProcessPriorityText = "Prioridad: N/D";
            SelectedProcessDescription = "Descripción: proceso no disponible.";
            SelectedProcessPathText = "Ruta: proceso no disponible";
        }
        catch (ArgumentException)
        {
            SelectedProcessPriorityText = "Prioridad: proceso finalizado";
            SelectedProcessDescription = "Descripción: proceso finalizado.";
            SelectedProcessPathText = "Ruta: proceso finalizado";
        }
        catch (System.ComponentModel.Win32Exception)
        {
            SelectedProcessPriorityText = "Prioridad: acceso restringido";
            SelectedProcessDescription = "Descripción: acceso restringido.";
            SelectedProcessPathText = "Ruta: acceso restringido";
        }
        catch (NotSupportedException)
        {
            SelectedProcessPriorityText = "Prioridad: N/D";
            SelectedProcessDescription = "Descripción: N/D";
            SelectedProcessPathText = "Ruta: N/D";
        }
    }

    public bool TryGetSelectedProcessPath(out string path, out string message)
    {
        path = string.Empty;
        message = "Selecciona un proceso.";
        if (_selectedProcessId <= 0 || _selectedProcessId == Environment.ProcessId)
        {
            message = "No se puede abrir la ubicación de Monix desde este control.";
            return false;
        }

        try
        {
            var selectedMetric = _latestProcessMetrics.FirstOrDefault(item => item.Pid == _selectedProcessId);
            if (selectedMetric is null || !selectedMetric.StartTimeUtc.HasValue)
            {
                message = "No se puede verificar la identidad actual del proceso.";
                return false;
            }

            using var process = Process.GetProcessById(_selectedProcessId);
            if (!string.Equals(process.ProcessName + ".exe", selectedMetric.Name, StringComparison.OrdinalIgnoreCase) ||
                process.StartTime.ToUniversalTime() != selectedMetric.StartTimeUtc.Value)
            {
                message = "El PID ha cambiado de propietario desde la última lectura. Actualiza la lista.";
                return false;
            }

            path = process.MainModule?.FileName ?? string.Empty;
            if (!Path.IsPathFullyQualified(path) || !File.Exists(path))
            {
                message = "La ruta del ejecutable no está disponible.";
                return false;
            }

            return true;
        }
        catch (ArgumentException)
        {
            message = "El proceso ya no existe.";
            return false;
        }
        catch (InvalidOperationException)
        {
            message = "El proceso ya no está disponible.";
            return false;
        }
        catch (System.ComponentModel.Win32Exception ex)
        {
            message = $"Windows ha denegado el acceso: {ex.Message}";
            return false;
        }
        catch (NotSupportedException)
        {
            message = "El ejecutable no publica una ruta consultable.";
            return false;
        }
    }

    public bool TryTerminateSelectedProcess(bool force, out string message)
    {
        message = "No hay ningún proceso seleccionado.";
        if (_selectedProcessId <= 4 || _selectedProcessId == Environment.ProcessId)
        {
            message = "Monix y los procesos esenciales de Windows están protegidos.";
            return false;
        }

        try
        {
            var selectedMetric = _latestProcessMetrics.FirstOrDefault(item => item.Pid == _selectedProcessId);
            if (selectedMetric is null || !selectedMetric.StartTimeUtc.HasValue)
            {
                message = "No se puede verificar la identidad actual del proceso. Actualiza la lista.";
                return false;
            }

            using var process = Process.GetProcessById(_selectedProcessId);
            var processName = process.ProcessName;
            if (!string.Equals(processName + ".exe", selectedMetric.Name, StringComparison.OrdinalIgnoreCase) ||
                process.StartTime.ToUniversalTime() != selectedMetric.StartTimeUtc.Value)
            {
                message = "El PID ha cambiado de propietario desde la última lectura. No se ha ejecutado ninguna acción.";
                return false;
            }

            string[] protectedNames =
            [
                "Monix", "Monix.Hw", "System", "Registry", "smss", "csrss", "wininit",
                "services", "lsass", "winlogon", "svchost"
            ];

            if (protectedNames.Contains(processName, StringComparer.OrdinalIgnoreCase))
            {
                message = $"El proceso {processName} está protegido.";
                return false;
            }

            if (force)
            {
                process.Kill(entireProcessTree: true);
                message = $"Se ha solicitado finalizar {processName} y sus procesos secundarios.";
                AddLog("Process Explorer", "WARNING", "PROCESS-KILL", message);
                return true;
            }

            if (!process.CloseMainWindow())
            {
                message = "El proceso no tiene una ventana principal que pueda cerrarse. Usa FORZAR SALIDA.";
                return false;
            }

            message = $"Se ha enviado una solicitud de cierre a {processName}.";
            AddLog("Process Explorer", "NOTICE", "PROCESS-CLOSE", message);
            return true;
        }
        catch (ArgumentException)
        {
            message = "El proceso ya ha terminado.";
            return false;
        }
        catch (InvalidOperationException)
        {
            message = "El proceso ya no está disponible.";
            return false;
        }
        catch (System.ComponentModel.Win32Exception ex)
        {
            message = $"Windows ha denegado la operación: {ex.Message}";
            return false;
        }
    }

    private void CheckAlert(string key, bool active, string source, string message)
    {
        var wasActive = _activeAlerts.TryGetValue(key, out var previous) && previous;
        if (wasActive == active)
            return;

        _activeAlerts[key] = active;
        if (active)
        {
            _alertCount++;
            AddLog(source, "WARNING", key, $"Umbral superado: {message}");
        }
        else if (wasActive)
        {
            AddLog(source, "INFO", key, "El valor ha vuelto al rango configurado.");
        }
    }

    private void RefreshSummary()
    {
        _alertCount = _activeAlerts.Count(pair => pair.Value);
        AlertCountText = $"Alertas: {_alertCount}";
        ErrorCountText = $"Errores: {_errorCount}";
        CriticalCountText = $"Críticos: {_criticalCount}";
        SystemStatusText = _alertCount > 0
            ? "ALERT: MONITORING THRESHOLD EXCEEDED"
            : "MONITORING ACTIVE · NO THRESHOLDS EXCEEDED";
    }

    public void TogglePause() => IsPaused = !IsPaused;

    public void ToggleLogFilter()
    {
        _logFilterMode = (_logFilterMode + 1) % 4;
        OnPropertyChanged(nameof(LogFilterText));
        RefreshLogs();
    }

    public void SearchLogs(string query)
    {
        _logSearch = query.Trim();
        RefreshLogs();
    }

    public void ClearLogs()
    {
        _allLogs.Clear();
        Logs.Clear();
        _selectedLog = null;
        _logStore.BeginNewSegment();
        AddLog("Monix.Desktop", "NOTICE", "LOG", "Registro de sesión vaciado manualmente.");
    }

    public void ToggleEventFilter()
    {
        _showEventErrors = !_showEventErrors;
        RefreshEventsView();
    }

    public async Task RefreshEventsAsync()
    {
        if (_disposed || Interlocked.Exchange(ref _eventRefreshInProgress, 1) != 0)
            return;

        try
        {
            var entries = await WindowsEventLogReader.ReadLatestAsync(50, _eventShutdown.Token);
            if (_disposed)
                return;

            _allEvents.Clear();
            _allEvents.AddRange(entries.Select(entry => new EventRow(
                entry.Channel,
                entry.Id,
                NormalizeEventLevel(entry.Level),
                entry.Timestamp,
                entry.Provider,
                entry.Message)));
            IsEventLogSourceActive = _allEvents.Count > 0;
            OnPropertyChanged(nameof(EventSourceStatusText));

            RefreshErrorCounts();
            RefreshSummary();
            _selectedEvent = _allEvents.FirstOrDefault();
            RefreshEventsView();
        }
        catch (OperationCanceledException) when (_disposed)
        {
        }
        catch (Exception ex)
        {
            if (_disposed)
                return;

            IsEventLogSourceActive = false;
            OnPropertyChanged(nameof(EventSourceStatusText));
            AddLog("Windows Event Log", "ERROR", "EVENTLOG", ex.Message);
        }
        finally
        {
            Volatile.Write(ref _eventRefreshInProgress, 0);
        }
    }

    public void SelectEvent(EventRow row)
    {
        if (!_allEvents.Contains(row))
            return;

        _selectedEvent = row;
        UpdateEventDetails(row);
    }

    private void UpdateEventDetails(EventRow? row)
    {
        foreach (var visibleRow in Events)
            visibleRow.IsSelected = ReferenceEquals(visibleRow, row);

        if (row is null)
        {
            EventDetailsChannel = "Canal: sin eventos accesibles";
            EventDetailsLevel = "Nivel: N/D";
            EventDetailsId = "ID: N/D";
            EventDetailsMessage = "Mensaje: Windows no ha devuelto eventos para esta consulta.";
            return;
        }

        EventDetailsChannel = $"Canal: {row.Channel} · {row.Provider}";
        EventDetailsLevel = $"Nivel: {row.Level}";
        EventDetailsId = $"ID: {row.Id}";
        EventDetailsMessage = $"Mensaje: {row.Message}";
    }

    private void RefreshEventsView()
    {
        Events.Clear();
        IEnumerable<EventRow> query = _allEvents;
        if (_showEventErrors)
            query = query.Where(row => row.Level is "Error" or "Critical" or "Warning");

        var visibleRows = query.Take(50).ToArray();
        foreach (var row in visibleRows)
            Events.Add(row);

        RecentEvents.Clear();
        foreach (var row in _allEvents.Take(12))
            RecentEvents.Add(row);

        if (_selectedEvent is null || !visibleRows.Contains(_selectedEvent))
            _selectedEvent = visibleRows.FirstOrDefault();

        UpdateEventDetails(_selectedEvent);
    }

    public void SelectLog(LogRow row)
    {
        var currentRow = _allLogs.FirstOrDefault(item => ReferenceEquals(item, row))
                         ?? _allLogs.FirstOrDefault(item => item == row);
        if (currentRow is null)
            return;

        _selectedLog = currentRow;
        UpdateLogDetails(currentRow);
    }

    private void UpdateLogDetails(LogRow? row)
    {
        foreach (var entry in _allLogs)
            entry.IsSelected = ReferenceEquals(entry, row);

        if (row is null)
        {
            LogDetailsTimeText = "Hora: N/D";
            LogDetailsSourceText = "Origen: sin selección";
            LogDetailsLevelText = "Nivel: N/D";
            LogDetailsIdText = "ID: N/D";
            LogDetailsMessageText = "Mensaje: no hay entradas visibles.";
            return;
        }

        LogDetailsTimeText = $"Hora: {row.Time}";
        LogDetailsSourceText = $"Origen: {row.Source}";
        LogDetailsLevelText = $"Nivel: {row.Level}";
        LogDetailsIdText = $"ID: {row.Id}";
        LogDetailsMessageText = $"Mensaje: {row.Message}";
    }

    private void AddLog(string source, string level, string id, string message)
    {
        var row = new LogRow(DateTime.Now.ToString("HH:mm:ss"), source, level, id, message);
        _allLogs.Insert(0, row);
        if (_allLogs.Count > 300)
            _allLogs.RemoveAt(_allLogs.Count - 1);

        _logStore.TryAppend(row);
        RefreshErrorCounts();
        RefreshSummary();
        if (!IsPaused)
            RefreshLogs();
    }

    private void RefreshErrorCounts()
    {
        _errorCount = _allLogs.Count(item => item.Level == "ERROR") +
                      _allEvents.Count(item => item.Level == "Error");
        _criticalCount = _allLogs.Count(item => item.Level is "CRITICAL" or "FATAL") +
                         _allEvents.Count(item => item.Level == "Critical");
    }

    private void RefreshLogs()
    {
        Logs.Clear();
        IEnumerable<LogRow> query = _allLogs;
        query = _logFilterMode switch
        {
            1 => query.Where(row => row.Level is "WARNING" or "ERROR" or "CRITICAL" or "FATAL"),
            2 => query.Where(row => row.Level is "ERROR" or "CRITICAL" or "FATAL"),
            3 => query.Where(row => row.Level is "CRITICAL" or "FATAL"),
            _ => query
        };

        if (!string.IsNullOrWhiteSpace(_logSearch))
            query = query.Where(row => MatchesLogSearch(row, _logSearch));

        var filteredRows = query.ToArray();
        _filteredLogs.Clear();
        _filteredLogs.AddRange(filteredRows);
        var visibleRows = filteredRows.Take(80).ToArray();
        foreach (var row in visibleRows)
            Logs.Add(row);

        LogResultsText = $"MATCHES: {filteredRows.Length} / {_allLogs.Count}  ·  DISPLAYED: {visibleRows.Length} / 80";

        if (_selectedLog is null || !visibleRows.Any(row => ReferenceEquals(row, _selectedLog)))
            _selectedLog = visibleRows.FirstOrDefault();

        UpdateLogDetails(_selectedLog);
    }

    private static bool MatchesLogSearch(LogRow row, string query)
    {
        var terms = TokenizeLogSearch(query);
        if (terms.Count == 0)
            return true;

        return terms.All(term =>
        {
            var separator = term.IndexOf(':');
            var field = separator > 0 ? term[..separator] : string.Empty;
            var value = separator > 0 ? term[(separator + 1)..] : term;
            if (string.IsNullOrWhiteSpace(value))
                return false;

            bool Contains(string candidate) =>
                candidate.Contains(value, StringComparison.OrdinalIgnoreCase);

            return field.ToLowerInvariant() switch
            {
                "source" or "origin" => Contains(row.Source),
                "level" or "severity" => Contains(row.Level),
                "id" or "event" => Contains(row.Id),
                "text" or "message" => Contains(row.Message),
                _ => Contains(row.Source) || Contains(row.Level) || Contains(row.Id) || Contains(row.Message)
            };
        });
    }

    private static IReadOnlyList<string> TokenizeLogSearch(string query)
    {
        var terms = new List<string>();
        var token = new System.Text.StringBuilder();
        var quoted = false;

        foreach (var character in query)
        {
            if (character == '"')
            {
                quoted = !quoted;
                continue;
            }

            if (char.IsWhiteSpace(character) && !quoted)
            {
                if (token.Length > 0)
                {
                    terms.Add(token.ToString());
                    token.Clear();
                }
                continue;
            }

            token.Append(character);
        }

        if (token.Length > 0)
            terms.Add(token.ToString());

        return terms;
    }

    private static string NormalizeEventLevel(string level) =>
        level.ToLowerInvariant() switch
        {
            "critical" => "Critical",
            "error" => "Error",
            "warning" => "Warning",
            "verbose" => "Verbose",
            _ => "Information"
        };

    private static void AddHistory(ObservableCollection<double> history, double value)
    {
        history.Add(double.IsFinite(value) ? Math.Max(0, value) : 0);
        while (history.Count > HistoryLength)
            history.RemoveAt(0);
    }

    private static string FormatTemperature(double? value) =>
        value.HasValue ? $"{value.Value:0.0} °C" : "N/D";

    private static string FormatFrequency(double? value) =>
        value.HasValue ? $"{value.Value / 1000.0:0.00} GHz" : "N/D";

    private static string FormatVram(double? used, double? total) =>
        used.HasValue && total.HasValue
            ? $"{used.Value / 1024.0:0.0} / {total.Value / 1024.0:0.0} GB VRAM"
            : "N/D";

    private static string FormatRate(double? value) =>
        value.HasValue ? $"{value.Value:0.00} MB/s" : "N/D";

    private static string FormatNetworkRate(double value) =>
        value >= 0 ? $"{value:0.00} Mbps" : "N/D";

    private static string FormatBytes(ulong bytes)
    {
        string[] units = ["B", "KB", "MB", "GB", "TB"];
        var size = (double)bytes;
        var unit = 0;
        while (size >= 1024 && unit < units.Length - 1)
        {
            size /= 1024;
            unit++;
        }

        return $"{size:0.0} {units[unit]}";
    }

    private bool SetField<T>(ref T field, T value, [CallerMemberName] string? name = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value))
            return false;
        field = value;
        OnPropertyChanged(name);
        return true;
    }

    private void OnPropertyChanged([CallerMemberName] string? name = null) =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));

    public void Dispose()
    {
        if (_disposed)
            return;

        _disposed = true;
        _eventShutdown.Cancel();
        _telemetry.Dispose();
        _eventShutdown.Dispose();
    }
}

public sealed class ProcessRow : INotifyPropertyChanged
{
    private static readonly Brush SelectedRowBrush = CreateSelectedRowBrush();
    private string _name;
    private string _cpu;
    private string _memory;
    private string _state;
    private string _threads;
    private string _handles;
    private bool _highlighted;

    public ProcessRow(
        string pid,
        string name,
        string cpu,
        string memory,
        string state,
        bool highlighted = false,
        int threads = 0,
        int handles = 0)
    {
        Pid = pid;
        _name = name;
        _cpu = cpu;
        _memory = memory;
        _state = state;
        _threads = threads < 0 ? "N/D" : threads.ToString(System.Globalization.CultureInfo.InvariantCulture);
        _handles = handles < 0 ? "N/D" : handles.ToString(System.Globalization.CultureInfo.InvariantCulture);
        _highlighted = highlighted;
    }

    public event PropertyChangedEventHandler? PropertyChanged;

    public string Pid { get; }

    public string Name
    {
        get => _name;
        set => SetField(ref _name, value);
    }

    public string Cpu
    {
        get => _cpu;
        set => SetField(ref _cpu, value);
    }

    public string Memory
    {
        get => _memory;
        set => SetField(ref _memory, value);
    }

    public string State
    {
        get => _state;
        set => SetField(ref _state, value);
    }

    public string Threads
    {
        get => _threads;
        set => SetField(ref _threads, value);
    }

    public string Handles
    {
        get => _handles;
        set => SetField(ref _handles, value);
    }

    public bool Highlighted
    {
        get => _highlighted;
        set
        {
            if (SetField(ref _highlighted, value))
                PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(RowBackground)));
        }
    }

    public Brush RowBackground => Highlighted ? SelectedRowBrush : Brushes.Transparent;

    private static Brush CreateSelectedRowBrush()
    {
        var brush = new SolidColorBrush(Color.FromRgb(0, 54, 12));
        brush.Freeze();
        return brush;
    }

    private bool SetField<T>(ref T field, T value, [CallerMemberName] string? propertyName = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value))
            return false;

        field = value;
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        return true;
    }
}

public sealed class HardwareSensorRow : INotifyPropertyChanged
{
    private double _value;

    public HardwareSensorRow(string identifier, string hardware, string name, string type, double value, string unit)
    {
        Identifier = identifier;
        Hardware = hardware;
        Name = name;
        Type = type;
        Unit = unit;
        _value = value;
        Key = CreateKey(identifier, hardware, name, type);
    }

    public event PropertyChangedEventHandler? PropertyChanged;

    public string Key { get; }
    public string Identifier { get; }
    public string Hardware { get; }
    public string Name { get; }
    public string Type { get; }
    public string Unit { get; }
    public string ValueText => string.IsNullOrWhiteSpace(Unit)
        ? _value.ToString("0.##", System.Globalization.CultureInfo.InvariantCulture)
        : $"{_value:0.##} {Unit}";

    public void Update(double value)
    {
        if (Math.Abs(_value - value) < 0.01)
            return;

        _value = value;
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(ValueText)));
    }

    public static string CreateKey(string identifier, string hardware, string name, string type) =>
        string.IsNullOrWhiteSpace(identifier)
            ? string.Join("\u001F", hardware, name, type)
            : identifier;
}

public sealed record LogRow(string Time, string Source, string Level, string Id, string Message) : INotifyPropertyChanged
{
    private static readonly Brush SelectedRowBrush = CreateSelectedRowBrush();
    private bool _isSelected;

    public event PropertyChangedEventHandler? PropertyChanged;

    public string AutomationName => $"{Time} {Source} {Level} {Id}";

    public bool IsSelected
    {
        get => _isSelected;
        set
        {
            if (_isSelected == value)
                return;

            _isSelected = value;
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(IsSelected)));
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(RowBackground)));
        }
    }

    public Brush RowBackground => IsSelected ? SelectedRowBrush : Brushes.Transparent;

    public Brush LevelBrush => Level switch
    {
        "DEBUG" => Brushes.ForestGreen,
        "INFO" => Brushes.LimeGreen,
        "NOTICE" => Brushes.LightGreen,
        "WARNING" => Brushes.GreenYellow,
        "ERROR" or "CRITICAL" or "FATAL" => Brushes.PaleGreen,
        _ => Brushes.LightGreen
    };

    private static Brush CreateSelectedRowBrush()
    {
        var brush = new SolidColorBrush(Color.FromRgb(0x00, 0x36, 0x0C));
        brush.Freeze();
        return brush;
    }
}

public sealed record EventRow(
    string Channel,
    string Id,
    string Level,
    string Timestamp,
    string Provider,
    string Message) : INotifyPropertyChanged
{
    private static readonly Brush SelectedRowBrush = CreateSelectedRowBrush();
    private bool _isSelected;

    public event PropertyChangedEventHandler? PropertyChanged;

    public string AutomationName => $"{Channel} · {Id} · {Timestamp}";
    public string CategoryTag
    {
        get
        {
            var source = (Provider + " " + Message).ToUpperInvariant();
            if (source.Contains("TCPIP") || source.Contains("DHCP") || source.Contains("DNS") ||
                source.Contains("NETWORK") || source.Contains("WLAN"))
                return "NETWORK";
            if (source.Contains("DISK") || source.Contains("NTFS") || source.Contains("STORPORT") ||
                source.Contains("STORAGE") || source.Contains("VOLMGR"))
                return "STORAGE";
            if (source.Contains("DXGKRNL") || source.Contains("DISPLAY") || source.Contains("NVLDDMKM") ||
                source.Contains("GRAPHICS"))
                return "DISPLAY";
            if (source.Contains("SERVICE CONTROL") || source.Contains("SERVICE"))
                return "SERVICE";
            if (source.Contains("KERNEL-POWER") || source.Contains("POWER"))
                return "POWER";
            if (source.Contains("WHEA") || source.Contains("HARDWARE"))
                return "HARDWARE";
            if (source.Contains("MEMORY") || source.Contains("RESOURCE-EXHAUSTION"))
                return "MEMORY";
            if (source.Contains("APPCRASH") || source.Contains("APPLICATION ERROR") ||
                Channel.Equals("Application", StringComparison.OrdinalIgnoreCase))
                return "APP";
            return Channel.Equals("System", StringComparison.OrdinalIgnoreCase) ? "SYSTEM" : "WINDOWS";
        }
    }
    public string TimeText =>
        DateTime.TryParseExact(
            Timestamp,
            "dd/MM/yyyy HH:mm:ss",
            System.Globalization.CultureInfo.InvariantCulture,
            System.Globalization.DateTimeStyles.None,
            out var parsedTime)
            ? parsedTime.ToString("HH:mm:ss", System.Globalization.CultureInfo.InvariantCulture)
            : Timestamp;

    public string LevelTag => Level switch
    {
        "Information" => "INFO",
        "Warning" => "WARN",
        "Error" => "ERROR",
        "Critical" => "CRIT",
        "Verbose" => "VERB",
        _ => Level.ToUpperInvariant()
    };

    public bool IsSelected
    {
        get => _isSelected;
        set
        {
            if (_isSelected == value)
                return;

            _isSelected = value;
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(IsSelected)));
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(RowBackground)));
        }
    }

    public Brush RowBackground => IsSelected ? SelectedRowBrush : Brushes.Transparent;

    public Brush LevelBrush => Level switch
    {
        "Critical" or "Error" => Brushes.PaleGreen,
        "Warning" => Brushes.GreenYellow,
        _ => Brushes.LimeGreen
    };

    private static Brush CreateSelectedRowBrush()
    {
        var brush = new SolidColorBrush(Color.FromRgb(0x00, 0x36, 0x0C));
        brush.Freeze();
        return brush;
    }
}
