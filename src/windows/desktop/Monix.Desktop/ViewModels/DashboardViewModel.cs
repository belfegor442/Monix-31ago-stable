using System.Collections.Concurrent;
using System.Collections.ObjectModel;
using System.IO;
using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.CompilerServices;
using System.Windows;
using System.Windows.Threading;
using System.Threading.Channels;
using System.Windows.Media;
using Microsoft.Win32;
using Monix.Desktop.Services;
using Monix.Desktop.Services.Detection;
using Monix.Desktop.Controls;

namespace Monix.Desktop.ViewModels;

public sealed class DashboardViewModel : INotifyPropertyChanged, IDisposable
{
    private const int HistoryLength = 60;
    private readonly SystemTelemetryService _telemetry = new();
    private readonly DetectionModuleRegistry _detectionRegistry = new();
    private readonly CaptureHealthRegistry _captureHealthRegistry = new();
    private readonly DetectionEventDeduplicator _detectionEventDeduplicator = new();
    private readonly DetectionEventCorrelator _detectionEventCorrelator = new();
    private readonly CancellationTokenSource _detectionShutdown = new();
    private readonly ConcurrentQueue<LogRow> _pendingDetectionLogs = new();
    private readonly Channel<IReadOnlyList<LogRow>> _detectionPersistenceChannel =
        Channel.CreateUnbounded<IReadOnlyList<LogRow>>(new UnboundedChannelOptions
        {
            SingleReader = true,
            SingleWriter = true,
            AllowSynchronousContinuations = false
        });
    private readonly Task _detectionPersistenceWorker;
    private int _detectionFlushScheduled;
    private readonly AmdSdkCsvTelemetryReader _amdCpuTelemetryReader;
    private readonly CancellationTokenSource _eventShutdown = new();
    private readonly MonixLogStore _logStore;
    private readonly List<LogRow> _allLogs = new();
    private readonly List<LogRow> _filteredLogs = new();
    private readonly List<EventRow> _allEvents = new();
    private readonly Dictionary<string, bool> _activeAlerts = new(StringComparer.Ordinal);
    private int _logFilterMode;
    private string _logSystemFilter = "ALL";
    private string _logLevelFilter = "ALL";
    private string _logMajorSourceText = "MAJOR SOURCE: N/D";
    private int _logRecentCount;
    private bool _showLogInfo = true;
    private bool _showLogWarning = true;
    private bool _showLogError = true;
    private bool _showProcessTree = true;
    private bool _showEventErrors;
    private bool _isPaused;
    private string _logSearch = string.Empty;
    private string _logResultsText = "SIN REGISTROS";
    private string _selectedSettingsTab = "General";
    private string _selectedPage = "Overview";
    private string _currentClock = DateTime.Now.ToString("HH:mm:ss  dd/MM/yyyy");
    private int _cpuPercent;
    private bool _cpuPercentAvailable;
    private int _ramPercent;
    private int _gpuPercent;
    private int _diskPercent;
    private string _uptime = "Leyendo...";
    private string _processorName = "Detectando procesador...";
    private int _cpuPhysicalCoreCount;
    private int _cpuLogicalProcessorCount;
    private int _cpuThreadsPerCore;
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
    private string _cpuTelemetrySourceText = "TEMP: N/D | CLOCK: N/D | PPT: N/D";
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
    private string _logPersistenceStatusText = "LOG STORE: STARTING";
    private string? _lastLogPersistenceError;
    private DateTime _lastHeartbeatUtc = DateTime.UtcNow;
    private string _logDetailsTimeText = "Hora: N/D";
    private string _logDetailsSourceText = "Origen: sin selección";
    private string _logDetailsLevelText = "Nivel: N/D";
    private string _logDetailsIdText = "Tipo de evento: N/D";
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
    private string _selectedProcessPathText = "Path: N/D";
    private string _selectedProcessUserText = "User: N/D";
    private string _selectedProcessPageFaultsText = "Page faults: N/D";
    private string _selectedProcessIoReadText = "I/O read: N/D";
    private string _selectedProcessIoWriteText = "I/O write: N/D";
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
    private bool _amdCpuSourceLogged;
    private bool _processSourceActive;
    private bool _hardwareSourceActive;
    private bool _eventLogSourceActive;
    private bool _networkSourceActive;
    private int _sensorCountLogged = -1;
    private int _selectedProcessId = Environment.ProcessId;
    private IReadOnlyList<ProcessMetric> _latestProcessMetrics = Array.Empty<ProcessMetric>();
    private bool _settingsSaveWarningLogged;
    private bool _startWithWindows;
    private string _themeName = "VectorScope";
    private bool _minimizeOnStart;
    private bool _keepInBackground;
    private bool _soundEnabled = true;
    private int _soundVolumePercent = 28;
    private bool _mechanicalAmbienceEnabled;
    private string _retroShaderPreset = RetroShaderCatalog.DefaultPreset;
    private int _retroShaderIntensity = 72;
    private int _refreshInProgress;
    private int _eventRefreshInProgress;
    private bool _disposed;
    private string? _lastTelemetryError;
    private DateTime _lastTelemetryErrorUtc = DateTime.MinValue;
    private DateTime _lastHardwareSensorUiUpdateUtc = DateTime.MinValue;
    private DateTime _lastDriveUsageRefreshUtc = DateTime.MinValue;
    private int _selectedProcessDetailsPid = -1;
    private string? _selectedProcessDetailsName;
    private DateTime _selectedProcessDetailsLastReadUtc = DateTime.MinValue;

    public event PropertyChangedEventHandler? PropertyChanged;
    public event Action<LogRow>? LogAdded;

    /// <summary>Immutable point-in-time health view of every registered capture module.</summary>
    public IReadOnlyList<CaptureHealthSnapshot> CaptureHealth => _captureHealthRegistry.GetSnapshot();

    /// <summary>Aggregate capture health counters for diagnostics and future UI surfaces.</summary>
    public string CaptureHealthSummaryText => _captureHealthRegistry.GetSummary();
    public string CaptureHealthDetailsText => _captureHealthRegistry.GetDetails();

    /// <summary>Conservative native-identity deduplication counters; original records remain in the LOG.</summary>
    public DetectionDeduplicationStatistics DetectionDeduplicationStatistics => _detectionEventDeduplicator.GetStatistics();

    /// <summary>Cross-detector links for the exact same native Windows event record.</summary>
    public DetectionCorrelationStatistics DetectionCorrelationStatistics => _detectionEventCorrelator.GetStatistics();

    public DashboardViewModel()
    {
        var settings = MonixSettingsStore.Load();
        _cpuWarningThreshold = settings.CpuWarningThreshold;
        _gpuWarningThreshold = settings.GpuWarningThreshold;
        _ramWarningThreshold = settings.RamWarningThreshold;
        _temperatureWarningThreshold = settings.TemperatureWarningThreshold;
        _startWithWindows = settings.StartWithWindows;
        _themeName = settings.Theme;
        _minimizeOnStart = settings.MinimizeOnStart;
        _keepInBackground = settings.KeepInBackground;
        _soundEnabled = settings.SoundEnabled;
        _soundVolumePercent = settings.SoundVolumePercent;
        _mechanicalAmbienceEnabled = settings.MechanicalAmbienceEnabled;
        _retroShaderPreset = RetroShaderCatalog.Normalize(settings.RetroShaderPreset);
        _retroShaderIntensity = Math.Clamp(settings.RetroShaderIntensity, 0, 100);

        Processes = new ObservableCollection<ProcessRow>();
        OverviewProcesses = new ObservableCollection<ProcessRow>();
        Logs = new ObservableCollection<LogRow>();
        Events = new ObservableCollection<EventRow>();
        RecentEvents = new ObservableCollection<EventRow>();
        HardwareSensors = new ObservableCollection<HardwareSensorRow>();
        CoreLoadSensors = new ObservableCollection<HardwareSensorRow>();
        ThermalSensors = new ObservableCollection<HardwareSensorRow>();
        VoltageSensors = new ObservableCollection<HardwareSensorRow>();
        FanSensors = new ObservableCollection<HardwareSensorRow>();
        DriveUsageRows = new ObservableCollection<DriveUsageRow>();
        MotherboardManufacturerText = ReadBiosValue("BaseBoardManufacturer");
        MotherboardModelText = ReadBiosValue("BaseBoardProduct");
        MotherboardRevisionText = ReadBiosValue("BaseBoardVersion");
        BiosVendorText = ReadBiosValue("BIOSVendor");
        BiosVersionText = ReadBiosValue("BIOSVersion");
        BiosReleaseDateText = ReadBiosValue("BIOSReleaseDate");
        var hardwareIdentity = ReadHardwareIdentity();
        MemoryModuleSummaryText = hardwareIdentity.MemoryModules;
        SystemDiskBusText = hardwareIdentity.DiskBus;
        SystemDiskModelText = hardwareIdentity.DiskModel;
        SystemDiskCapacityText = hardwareIdentity.DiskCapacity;
        SystemDiskHealthText = hardwareIdentity.DiskHealth;
        CpuBaseClockText = hardwareIdentity.CpuBaseClock;
        _cpuPhysicalCoreCount = hardwareIdentity.CpuPhysicalCoreCount;
        _cpuLogicalProcessorCount = hardwareIdentity.CpuLogicalProcessorCount;
        _cpuThreadsPerCore = hardwareIdentity.CpuThreadsPerCore;
        _amdCpuTelemetryReader = new AmdSdkCsvTelemetryReader(
            Path.Combine(AppContext.BaseDirectory, "telemetry", "amd"));
        _logStore = new MonixLogStore();
        _detectionPersistenceWorker = Task.Run(PersistDetectionLogsAsync);
        _allLogs.AddRange(_logStore.LoadRecent(300));
        var startupPendingBatches = _logStore.PendingBatchCount;
        var startupQuarantinedBatches = _logStore.QuarantinedBatchCount;
        var startupSpoolBytes = _logStore.PendingSpoolBytes;
        if (startupPendingBatches > 0 || startupQuarantinedBatches > 0 ||
            startupPendingBatches < 0 || startupQuarantinedBatches < 0 || startupSpoolBytes < 0)
        {
            LogPersistenceStatusText =
                $"LOG STORE: RECOVERY REQUIRED · pending={startupPendingBatches} · quarantined={startupQuarantinedBatches} · spool={startupSpoolBytes:N0} bytes";
        }
        else if (!string.IsNullOrWhiteSpace(_logStore.LastWriteError))
        {
            LogPersistenceStatusText = $"LOG STORE: ERROR · {_logStore.LastWriteError}";
        }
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


        RegisterDetectionModules();
        _ = StartDetectionModulesAsync();
    }

    private void EnqueueDetectionLog(LogRow row)
    {
        _pendingDetectionLogs.Enqueue(row);
        ScheduleDetectionLogFlush();
    }

    private void ScheduleDetectionLogFlush()
    {
        if (_disposed)
            return;

        var dispatcher = Application.Current?.Dispatcher;
        if (dispatcher is null || dispatcher.HasShutdownStarted || dispatcher.HasShutdownFinished)
            return;

        if (Interlocked.CompareExchange(ref _detectionFlushScheduled, 1, 0) != 0)
            return;

        try
        {
            dispatcher.BeginInvoke(DispatcherPriority.DataBind, new Action(() =>
            {
                Interlocked.Exchange(ref _detectionFlushScheduled, 0);
                if (_disposed)
                    return;

                FlushDetectionLogs();
                if (!_pendingDetectionLogs.IsEmpty)
                    ScheduleDetectionLogFlush();
            }));
        }
        catch (InvalidOperationException)
        {
            Interlocked.Exchange(ref _detectionFlushScheduled, 0);
        }
    }

    private async Task PersistDetectionLogsAsync()
    {
        await foreach (var batch in _detectionPersistenceChannel.Reader.ReadAllAsync().ConfigureAwait(false))
        {
            _logStore.RecoverPendingBatches();
            var olderBatchesPending = _logStore.PendingBatchCount;
            var staged = _logStore.TryStageBatch(batch, out var stagedPath);
            var succeeded = staged &&
                            olderBatchesPending == 0 &&
                            !string.IsNullOrWhiteSpace(stagedPath) &&
                            _logStore.TryCommitStagedBatch(stagedPath);
            var pendingBatches = _logStore.PendingBatchCount;
            var quarantinedBatches = _logStore.QuarantinedBatchCount;
            var spoolBytes = _logStore.PendingSpoolBytes;
            var error = quarantinedBatches > 0
                ? $"{quarantinedBatches} lote(s) corrupto(s) de LOG permanecen en cuarentena para inspección."
                : quarantinedBatches < 0
                    ? "No se pudo consultar el número de lotes en cuarentena."
                    : pendingBatches > 0
                        ? $"{pendingBatches} lote(s) de LOG siguen pendientes de escritura durable."
                        : pendingBatches < 0
                            ? "No se pudo consultar el número de lotes pendientes."
                            : spoolBytes < 0
                                ? "No se pudo consultar el espacio ocupado por el spool."
                                : _logStore.LastWriteError;
            succeeded &= pendingBatches == 0 && quarantinedBatches == 0 && spoolBytes >= 0;
            DispatchDetection(() => ApplyDetectionPersistenceResult(succeeded, error));
        }
    }

    private void ApplyDetectionPersistenceResult(bool succeeded, string? error)
    {
        if (succeeded)
        {
            _lastLogPersistenceError = null;
            LogPersistenceStatusText = "LOG STORE: OK";
            return;
        }

        error ??= "Fallo de escritura sin detalle.";
        LogPersistenceStatusText = $"LOG STORE: ERROR · {error}";
        if (string.Equals(error, _lastLogPersistenceError, StringComparison.Ordinal))
            return;

        _lastLogPersistenceError = error;
        _allLogs.Insert(0, new LogRow(
            DateTime.Now.ToString("HH:mm:ss"),
            "MonixLogStore",
            "ERROR",
            "LOG-WRITE",
            $"No se pudo persistir el lote de detección: {error}"));
        if (_allLogs.Count > 300)
            _allLogs.RemoveAt(_allLogs.Count - 1);

        RefreshErrorCounts();
        RefreshSummary();
        if (!IsPaused)
            RefreshLogs();
    }
    private void RegisterDetectionModules()
    {
        var eventHub = new WindowsEventChannelHub(WindowsDetectionCatalog.AllChannels);
        var modules = new List<IDetectionModule>
        {
            new WindowsKernelDetectionModule(eventHub),
            new ProcessDetectionModule(),
            new FileSystemDetectionModule(),
            new NetworkDetectionModule()
        };

        // Event-channel consumers subscribe before the shared native watcher set starts.
        // Each channel receives its own EventLogWatcher and persistent bookmark.
        modules.AddRange(WindowsDetectionCatalog.CreateModules(eventHub));

        modules.Add(new RegistryPersistenceDetectionModule());
        modules.Add(new ServiceConfigurationDetectionModule());
        modules.Add(new NetworkConfigurationDetectionModule());
        modules.Add(new GpuAdapterDetectionModule());
        modules.Add(new PnpDeviceDetectionModule());

        modules.Add(new ProcessActivityDetectionModule(
            new DetectionModuleDescriptor(
                "VIRTUALIZATION",
                "Virtualization Runtime Monitoring",
                "VIRTUALIZATION",
                "Running virtual machine host processes",
                "activity",
                "Process API · known VM execution processes",
                "Detects known host-side VM execution processes. Installed virtualization software, a CPU hypervisor flag or WSL alone do not prove that a guest VM is running.",
                ["MONITOR", "DETECT", "ACTIVITY"]),
            [
                "vmware-vmx",
                "VirtualBoxVM",
                "VBoxHeadless",
                "qemu-system-x86_64",
                "qemu-system-aarch64",
                "vmwp",
                "prl_vm_app"
            ],
            "VM",
            "Se observó un proceso de ejecución de máquina virtual; la presencia del proceso no confirma el estado interno del invitado."));

        modules.Add(new ProcessActivityDetectionModule(
            new DetectionModuleDescriptor(
                "SYNC-CLIENTS",
                "Synchronization Client Monitoring",
                "SYNC",
                "Cloud and local synchronization client activity",
                "activity",
                "Process API · known synchronization clients",
                "Detects the start and stop of known sync clients only. It cannot infer whether a file synchronized, completed, failed or was uploaded.",
                ["MONITOR", "DETECT", "ACTIVITY"]),
            [
                "OneDrive",
                "Dropbox",
                "GoogleDriveFS",
                "MEGAsync",
                "pCloud",
                "SyncBack",
                "FreeFileSync"
            ],
            "SYNC",
            "Se observó actividad de un cliente de sincronización; Monix no deduce el resultado de la sincronización."));

        modules.Add(new ProcessActivityDetectionModule(
            new DetectionModuleDescriptor(
                "RECOVERY-TOOLS",
                "Recovery and Restore Utility Monitoring",
                "RECOVERY",
                "Backup, restore and system recovery tools",
                "activity",
                "Process API · known Windows recovery utilities",
                "Detects known recovery utility processes. It does not infer that a restore point was deleted or that a backup was erased unless a separate event source confirms it.",
                ["MONITOR", "DETECT", "INTEGRITY"]),
            [
                "wbadmin",
                "diskshadow",
                "vssadmin",
                "rstrui",
                "reagentc",
                "bcdboot",
                "bcdedit",
                "dism",
                "wbengine",
                "sdclt",
                "RecoveryDrive"
            ],
            "RECOVERY",
            "Se inició una herramienta de copia, restauración o recuperación del sistema.",
            "WARNING"));

        // The hub is deliberately last: all independent consumers are subscribed
        // before the first incremental read is taken.
        modules.Add(new WindowsEventChannelHubModule(eventHub));

        foreach (var module in modules)
        {
            _detectionRegistry.Register(module);
            _captureHealthRegistry.RegisterModule(module.Descriptor, module.State);
            module.DetectionRaised += record =>
            {
                _captureHealthRegistry.RecordDetection(record);
                DispatchDetection(NotifyCaptureHealthBindings);
                var deduplication = _detectionEventDeduplicator.Observe(record);
                var correlation = _detectionEventCorrelator.Observe(record);
                if (correlation.CorrelationId is not null)
                    record = record with { CorrelationId = correlation.CorrelationId };

                var metadata =
                    $"[EVENT_UID={record.EventUid}] [SOURCE_TIMESTAMP_UTC={record.Timestamp.UtcDateTime:O}] " +
                    $"[CAPTURED_AT_UTC={record.CapturedAtUtc:O}] " +
                    $"[TIMESTAMP_QUALITY={record.TimestampQuality.ToString().ToUpperInvariant()}] " +
                    $"[CORRELATION_ID={record.CorrelationId ?? "N/D"}] " +
                    $"[CORRELATION_TYPE={correlation.CorrelationType}] " +
                    $"[CORRELATION_DISPOSITION={correlation.Disposition.ToString().ToUpperInvariant()}] " +
                    $"[CORRELATION_DETECTORS={correlation.DistinctDetectorCount}] " +
                    $"[RELATED_EVENT_UIDS={string.Join(",", correlation.RelatedEventUids)}] " +
                    $"[PROCESS_IDENTITY={record.ProcessIdentity ?? "N/D"}] " +
                    $"[ACTOR_IDENTITY={record.ActorIdentity ?? "N/D"}] " +
                    $"[NATIVE_EVENT_IDENTITY={record.NativeEventIdentity ?? "N/D"}] " +
                    $"[NATIVE_CHANNEL={record.NativeEventChannel ?? "N/D"}] " +
                    $"[NATIVE_PROVIDER={record.NativeEventProvider ?? "N/D"}] " +
                    $"[NATIVE_EVENT_ID={record.NativeEventId ?? "N/D"}] " +
                    $"[ACTIVE_SUBSCRIPTIONS={(record.ActiveSubscriptions?.ToString() ?? "N/D")}] " +
                    $"[EXPECTED_SUBSCRIPTIONS={(record.ExpectedSubscriptions?.ToString() ?? "N/D")}] " +
                    $"[DROPPED_EVENTS={(record.CumulativeDroppedEvents?.ToString() ?? "N/D")}] " +
                    $"[CAPTURE_GAPS_ACCUMULATED={(record.CumulativeCaptureGaps?.ToString() ?? "N/D")}] " +
                    $"[DEDUPLICATION={deduplication.Disposition.ToString().ToUpperInvariant()}] " +
                    $"[DEDUP_GROUP={deduplication.AggregateId ?? "N/D"}] " +
                    $"[DEDUP_OCCURRENCES={(deduplication.OccurrenceCount > 0 ? deduplication.OccurrenceCount.ToString() : "N/D")}] " +
                    $"[MODULE={record.ModuleId}] [CATEGORY={record.Category}] " +
                    $"[SUBCATEGORY={record.Subcategory}] [NATURE={record.Nature}] " +
                    $"[CONFIDENCE={record.Confidence}] [SOURCE={record.Source}] " +
                    $"[REQUIREMENTS={record.Requirements}]";
                EnqueueDetectionLog(new LogRow(
                    record.Timestamp.LocalDateTime.ToString("HH:mm:ss"),
                    record.Category,
                    record.Severity,
                    record.Id,
                    $"{metadata} {record.Message}"));
            };

            module.StateChanged += (state, detail) =>
            {
                _captureHealthRegistry.UpdateModuleState(module.Descriptor.Id, state, detail);
                DispatchDetection(NotifyCaptureHealthBindings);

                if (state is DetectionModuleState.Starting or DetectionModuleState.Stopped ||
                    (state == DetectionModuleState.Degraded &&
                     detail?.StartsWith("Pendiente de la primera", StringComparison.OrdinalIgnoreCase) == true))
                {
                    return;
                }

                var severity = state switch
                {
                    DetectionModuleState.Unavailable => "ERROR",
                    DetectionModuleState.Degraded => "WARNING",
                    _ => "INFO"
                };
                var extra = string.IsNullOrWhiteSpace(detail) ? string.Empty : $" · {detail}";
                EnqueueDetectionLog(new LogRow(
                    DateTime.Now.ToString("HH:mm:ss"),
                    module.Descriptor.Category,
                    severity,
                    $"MODULE-{module.Descriptor.Id}-{state.ToString().ToUpperInvariant()}",
                    $"[MODULE={module.Descriptor.Id}] [CATEGORY={module.Descriptor.Category}] " +
                    $"[SUBCATEGORY={module.Descriptor.Subcategory}] [NATURE=diagnostics] " +
                    $"[CONFIDENCE=CONFIRMED] [SOURCE={module.Descriptor.Source}] " +
                    $"[REQUIREMENTS={module.Descriptor.Requirements}] [STATE={state.ToString().ToUpperInvariant()}] [DETAIL={detail ?? string.Empty}]"));
            };
        }

        AddLog(
            "Monix Detection",
            "INFO",
            "DETECTOR-REGISTRY",
            $"Se han registrado {modules.Count} módulos de detección e infraestructura: " +
            string.Join(", ", modules.Select(module => module.Descriptor.Id)) + ".");
    }

    private async Task StartDetectionModulesAsync()
    {
        try
        {
            await _detectionRegistry.StartAllAsync(_detectionShutdown.Token).ConfigureAwait(false);
        }
        catch (OperationCanceledException) when (_detectionShutdown.IsCancellationRequested)
        {
        }
        catch (Exception ex)
        {
            DispatchDetection(() => AddLog(
                "Monix Detection",
                "ERROR",
                "DETECTOR-START",
                $"No se pudo completar el inicio del registro de detectores: {ex.GetType().Name}: {ex.Message}"));
        }
    }

    private void FlushDetectionLogs()
    {
        var pending = new List<LogRow>(256);
        while (pending.Count < 5000 && _pendingDetectionLogs.TryDequeue(out var row))
            pending.Add(row);

        if (pending.Count == 0)
            return;

        _allLogs.InsertRange(0, pending.AsEnumerable().Reverse());
        if (_allLogs.Count > 300)
            _allLogs.RemoveRange(300, _allLogs.Count - 300);

        foreach (var row in pending)
        {
            if (row.Level is "WARNING" or "ERROR" or "CRITICAL" or "FATAL")
                LogAdded?.Invoke(row);
        }

        // The visible log is updated immediately. Durable disk writes run on the
        // single-reader background worker and cannot stall WPF rendering.
        _detectionPersistenceChannel.Writer.TryWrite(pending.ToArray());

        RefreshErrorCounts();
        RefreshSummary();
        if (!IsPaused)
            RefreshLogs();
    }
    private void NotifyCaptureHealthBindings()
    {
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(CaptureHealth)));
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(CaptureHealthSummaryText)));
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(CaptureHealthDetailsText)));
    }

    private void DispatchDetection(Action action)
    {
        var dispatcher = Application.Current?.Dispatcher;
        if (dispatcher is null || dispatcher.CheckAccess())
        {
            if (!_disposed)
                action();
            return;
        }

        _ = dispatcher.BeginInvoke(new Action(() =>
        {
            if (!_disposed)
                action();
        }));
    }

    public IReadOnlyCollection<IDetectionModule> DetectionModules => _detectionRegistry.Modules;
    public ObservableCollection<ProcessRow> Processes { get; }
    public ObservableCollection<ProcessRow> OverviewProcesses { get; }
    public ObservableCollection<LogRow> Logs { get; }
    public ObservableCollection<EventRow> Events { get; }
    public ObservableCollection<EventRow> RecentEvents { get; }
    public ObservableCollection<HardwareSensorRow> HardwareSensors { get; }
    public ObservableCollection<HardwareSensorRow> CoreLoadSensors { get; }
    public ObservableCollection<HardwareSensorRow> ThermalSensors { get; }
    public ObservableCollection<HardwareSensorRow> VoltageSensors { get; }
    public ObservableCollection<HardwareSensorRow> FanSensors { get; }
    public ObservableCollection<DriveUsageRow> DriveUsageRows { get; }
    public ObservableCollection<LogFrequencyRow> LogFrequencyRows { get; } = new();
    public ObservableCollection<string> SelectedProcessTreeRows { get; } = new();
    public IReadOnlyList<LogRow> ExportableLogs => _filteredLogs.ToArray();
    public IReadOnlyList<LogRow> VisibleLogRows => Logs.ToArray();
    public IReadOnlyList<LogRow> SessionLogRows => _allLogs.ToArray();
    public LogRow? SelectedLogRow => _selectedLog;
    public IReadOnlyList<LogRow> LoadLogArchive() => _logStore.LoadArchive();
    public string LogResultsText { get => _logResultsText; private set => SetField(ref _logResultsText, value); }
    public string LogFilterText => _logFilterMode switch
    {
        1 => "FILTER: IMPORTANT",
        2 => "FILTER: ERRORS",
        3 => "FILTER: CRITICAL",
        _ => "FILTER: ALL"
    };
    public string LogMajorSourceText { get => _logMajorSourceText; private set => SetField(ref _logMajorSourceText, value); }
    public string LogPersistenceStatusText
    {
        get => _logPersistenceStatusText;
        private set => SetField(ref _logPersistenceStatusText, value);
    }
    public string LogVolumeText => _logRecentCount.ToString("N0", System.Globalization.CultureInfo.InvariantCulture);
    public string LogVolumeLabelText => "Log Volume (6H):";
    public string LogMajorSourceLabelText => "Major Source:";
    public bool ShowLogInfo
    {
        get => _showLogInfo;
        set { if (SetField(ref _showLogInfo, value)) RefreshLogs(); }
    }
    public bool ShowLogWarning
    {
        get => _showLogWarning;
        set { if (SetField(ref _showLogWarning, value)) RefreshLogs(); }
    }
    public bool ShowLogError
    {
        get => _showLogError;
        set { if (SetField(ref _showLogError, value)) RefreshLogs(); }
    }
    public bool ShowProcessTree
    {
        get => _showProcessTree;
        private set => SetField(ref _showProcessTree, value);
    }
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
        private set
        {
            if (SetField(ref _eventLogSourceActive, value))
                OnPropertyChanged(nameof(SecurityStatusBadgeText));
        }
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

    public string RetroShaderPreset
    {
        get => _retroShaderPreset;
        set
        {
            var normalized = RetroShaderCatalog.Normalize(value);
            if (SetField(ref _retroShaderPreset, normalized))
                PersistSettings();
        }
    }

    public int RetroShaderIntensity
    {
        get => _retroShaderIntensity;
        set
        {
            if (SetField(ref _retroShaderIntensity, Math.Clamp(value, 0, 100)))
                PersistSettings();
        }
    }

    public string ThemeName
    {
        get => _themeName;
        set
        {
            var normalized = value switch
            {
                var theme when string.Equals(theme, "CrtClassic", StringComparison.OrdinalIgnoreCase) => "CrtClassic",
                var theme when string.Equals(theme, "Gridline86", StringComparison.OrdinalIgnoreCase) => "Gridline86",
                _ => "VectorScope"
            };
            if (SetField(ref _themeName, normalized))
                PersistSettings();
        }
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
        if (tab is "General" or "Monitoreo" or "Alertas" or "Visualización" or "Sensores" or "Sounds" or "RetroShaders")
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

    public string CpuPercentText => _cpuPercentAvailable ? $"{CpuPercent}%" : "N/D";
    public string RamPercentText => $"{RamPercent}%";
    public string GpuPercentText => _gpuAvailable ? $"{GpuPercent}%" : "N/D";
    public string DiskPercentText => $"{DiskPercent}%";
    public string Uptime { get => _uptime; private set => SetField(ref _uptime, value); }
    public string ProcessorName
    {
        get => _processorName;
        private set
        {
            if (SetField(ref _processorName, value))
                OnPropertyChanged(nameof(CpuTitleText));
        }
    }
    public string ProcessorThreadsText { get => _processorThreadsText; private set => SetField(ref _processorThreadsText, value); }
    public string GraphicsAdapterName
    {
        get => _graphicsAdapterName;
        private set
        {
            if (SetField(ref _graphicsAdapterName, value))
                OnPropertyChanged(nameof(GpuTitleText));
        }
    }
    public string CpuTemperatureText { get => _cpuTemperatureText; private set => SetField(ref _cpuTemperatureText, value); }
    public string GpuTemperatureText { get => _gpuTemperatureText; private set => SetField(ref _gpuTemperatureText, value); }
    public string BoardTemperatureText { get => _boardTemperatureText; private set => SetField(ref _boardTemperatureText, value); }
    public string VrmTemperatureText { get => _vrmTemperatureText; private set => SetField(ref _vrmTemperatureText, value); }
    public string CpuClockText { get => _cpuClockText; private set => SetField(ref _cpuClockText, value); }
    public string GpuClockText { get => _gpuClockText; private set => SetField(ref _gpuClockText, value); }
    public string GpuMemoryText { get => _gpuMemoryText; private set => SetField(ref _gpuMemoryText, value); }
    public string GpuMemoryPercentText { get => _gpuMemoryPercentText; private set => SetField(ref _gpuMemoryPercentText, value); }
    public string CpuPowerText { get => _cpuPowerText; private set => SetField(ref _cpuPowerText, value); }
    public string MemoryCapacityText
    {
        get => _memoryCapacityText;
        private set
        {
            if (SetField(ref _memoryCapacityText, value))
                OnPropertyChanged(nameof(MemoryHardwareLineText));
        }
    }
    public string MemoryUsageText { get => _memoryUsageText; private set => SetField(ref _memoryUsageText, value); }
    public string MemoryUsedText => MemoryUsageText.Split(" / ", StringSplitOptions.None)[0];
    public string DiskCText
    {
        get => _diskCText;
        private set
        {
            if (SetField(ref _diskCText, value))
                OnPropertyChanged(nameof(DiskHardwareLineText));
        }
    }
    public string DiskIoText
    {
        get => _diskIoText;
        private set
        {
            if (SetField(ref _diskIoText, value))
            {
                OnPropertyChanged(nameof(DiskReadSpeedText));
                OnPropertyChanged(nameof(DiskWriteSpeedText));
            }
        }
    }
    public string NetworkAdapter { get => _networkAdapter; private set => SetField(ref _networkAdapter, value); }
    public string NetworkIpv4 { get => _networkIpv4; private set => SetField(ref _networkIpv4, value); }
    public string NetworkDns { get => _networkDns; private set => SetField(ref _networkDns, value); }
    public string NetworkDownloadText { get => _networkDownloadText; private set => SetField(ref _networkDownloadText, value); }
    public string NetworkUploadText { get => _networkUploadText; private set => SetField(ref _networkUploadText, value); }
    public string NetworkTotalsText { get => _networkTotalsText; private set => SetField(ref _networkTotalsText, value); }
    public string HardwareProviderStatusText { get => _hardwareProviderStatusText; private set => SetField(ref _hardwareProviderStatusText, value); }
    public string HardwareProviderCompactStatusText => HardwareProviderStartedDisplay(_hardwareProviderStatusText);
    public string HardwareSensorSummary { get => _hardwareSensorSummary; private set => SetField(ref _hardwareSensorSummary, value); }
    public string AmdCpuSourceStatusText { get; private set; } = "AMD RYZEN MASTER: WAITING";
    public string ApplicationVersionText =>
        typeof(DashboardViewModel).Assembly.GetName().Version?.ToString(3) ?? "N/D";
    public string RendererText => "WPF / D3D";
    public string BuildConfigurationText
    {
        get
        {
#if DEBUG
            return "DEBUG";
#else
            return "RELEASE";
#endif
        }
    }
    public string ArchitectureText => Environment.Is64BitProcess ? "x64" : "x86";
    public string ProcessorThreadCountValueText
    {
        get
        {
            var digits = new string(ProcessorThreadsText.TakeWhile(char.IsDigit).ToArray());
            return int.TryParse(digits, out var count)
                ? count.ToString("00", System.Globalization.CultureInfo.InvariantCulture)
                : Environment.ProcessorCount.ToString("00", System.Globalization.CultureInfo.InvariantCulture);
        }
    }
    public string OperatingSystemDisplayText => Environment.OSVersion.Version.Build >= 22000 ? "WINDOWS 11" : "WINDOWS 10";
    public string ScreenResolutionText => $"{(int)System.Windows.SystemParameters.PrimaryScreenWidth}x{(int)System.Windows.SystemParameters.PrimaryScreenHeight}";
    public string GraphicsDriverText => "N/D";
    public string AlertCountValueText => _alertCount.ToString("00", System.Globalization.CultureInfo.InvariantCulture);
    public string ErrorCountValueText => _errorCount.ToString("00", System.Globalization.CultureInfo.InvariantCulture);
    public string MotherboardManufacturerText { get; }
    public string MotherboardModelText { get; }
    public string MotherboardRevisionText { get; }
    public string BiosVendorText { get; }
    public string BiosVersionText { get; }
    public string BiosVersionDisplayText => $"{BiosVendorText} {BiosVersionText}";
    public string BiosReleaseDateText { get; }
    public string MemoryModuleSummaryText { get; }
    public string SystemDiskBusText { get; }
    public string SystemDiskModelText { get; }
    public string SystemDiskCapacityText { get; }
    public string SystemDiskHealthText { get; }
    public string CpuBaseClockText { get; }
    public int CpuPhysicalCoreCount => _cpuPhysicalCoreCount;
    public string CpuSmtStatusText => _cpuThreadsPerCore switch
    {
        > 1 => $"SMT: ON ({_cpuThreadsPerCore}T/CORE)",
        1 => "SMT: OFF (1T/CORE)",
        _ => "SMT: N/D"
    };
    public string CpuTelemetrySourceText { get => _cpuTelemetrySourceText; private set => SetField(ref _cpuTelemetrySourceText, value); }
    public string CpuTitleText => $"[CPU: {ProcessorName.ToUpperInvariant()}]";
    public string GpuTitleText => $"[GPU: {GraphicsAdapterName.ToUpperInvariant()}]";
    public string MemoryHardwareLineText => $"{MemoryModuleSummaryText} / {MemoryCapacityText} usable";
    public string DiskHardwareLineText => $"{SystemDiskBusText}: {DiskCText} partition / {SystemDiskCapacityText} drive";
    public string SystemDiskHealthLineText => $"SMART Health: {SystemDiskHealthText}";
    public string DiskReadSpeedText => $"Read Speed: {ExtractDiskRate(DiskIoText, "R:")}";
    public string DiskWriteSpeedText => $"Write Speed: {ExtractDiskRate(DiskIoText, "W:")}";
    public string LogVolumeDisplayText => $"Log Volume (6H): {LogVolumeText}";
    public string CpuPercentValueText => _cpuPercentAvailable ? CpuPercent.ToString("0", System.Globalization.CultureInfo.InvariantCulture) : "N/D";
    public string GpuPercentValueText => _gpuAvailable
        ? GpuPercent.ToString("0", System.Globalization.CultureInfo.InvariantCulture)
        : "N/D";
    public string RamPercentValueText => RamPercent.ToString("0", System.Globalization.CultureInfo.InvariantCulture);
    public string GpuMemoryPercentValueText => RemoveDisplayUnit(GpuMemoryPercentText, "%");
    public string CpuClockValueText => RemoveDisplayUnit(CpuClockText, "GHz");
    public string CpuTemperatureValueText => RemoveDisplayUnit(CpuTemperatureText, "°C");
    public string GpuTemperatureValueText => RemoveDisplayUnit(GpuTemperatureText, "°C");
    public string GpuMemoryValueText => RemoveDisplayUnit(GpuMemoryText, "GB VRAM", "GB");
    public string GpuMemoryUsedValueText => GpuMemoryText.Contains('/', StringComparison.Ordinal)
        ? GpuMemoryText[..GpuMemoryText.IndexOf('/')].Trim()
        : GpuMemoryText == "N/D" ? "N/D" : GpuMemoryValueText;
    public string MemoryUsedValueText => RemoveDisplayUnit(MemoryUsedText, "GB");
    public string MemoryCapacityValueText => RemoveDisplayUnit(MemoryCapacityText, "GB");
    public string NetworkDownloadValueText => RemoveDisplayUnit(NetworkDownloadText, "Mbps");
    public string NetworkUploadValueText => RemoveDisplayUnit(NetworkUploadText, "Mbps");
    public string GpuFrameTimeText => "--";

    private static string RemoveDisplayUnit(string value, params string[] units)
    {
        foreach (var unit in units)
            value = value.Replace(unit, string.Empty, StringComparison.OrdinalIgnoreCase);
        return value.Trim();
    }

    private static string ExtractDiskRate(string value, string marker)
    {
        var parts = value.Split(' ', StringSplitOptions.RemoveEmptyEntries);
        var index = Array.IndexOf(parts, marker);
        return index >= 0 && index + 2 < parts.Length
            ? $"{parts[index + 1]} {parts[index + 2]}"
            : "N/D";
    }
    public string CpuCoreSummaryText => _cpuPhysicalCoreCount > 0 ? $"{_cpuPhysicalCoreCount}C / {ProcessorThreadCountValueText.TrimStart('0')}T" : $"N/D / {ProcessorThreadCountValueText.TrimStart('0')}T";
    public string CpuCoreVoltageText => VoltageSensors.FirstOrDefault(sensor =>
        !sensor.Hardware.Contains("GPU", StringComparison.OrdinalIgnoreCase) &&
        (sensor.Hardware.Contains("CPU", StringComparison.OrdinalIgnoreCase) ||
         sensor.Hardware.Contains("Ryzen", StringComparison.OrdinalIgnoreCase) ||
         sensor.Hardware.Contains("Processor", StringComparison.OrdinalIgnoreCase) ||
         sensor.Name.Contains("CPU", StringComparison.OrdinalIgnoreCase) ||
         sensor.Name.Contains("Core Voltage", StringComparison.OrdinalIgnoreCase)))?.ValueText ?? "N/D";
    public string FanSummaryText => FanSensors.Count > 0
        ? string.Join("  |  ", FanSensors.Take(2).Select(sensor => $"{sensor.Name}: {sensor.ValueText}"))
        : "FAN RPM: N/D";
    public string ThermalSummaryText => ThermalSensors.Count > 0
        ? $"{ThermalSensors.Count} TEMPERATURE SENSORS ONLINE"
        : "NO TEMPERATURE SENSORS EXPOSED BY PROVIDER";
    public string ProcessFooterTotalText => $"[ Total Processes: {_latestProcessMetrics.Count:N0} ]";
    public string ProcessFooterThreadsText => $"[ Running Threads: {_latestProcessMetrics.Where(item => item.ThreadCount > 0).Sum(item => item.ThreadCount):N0} ]";
    public string ProcessFooterHandlesText => $"[ Handles: {_latestProcessMetrics.Where(item => item.HandleCount > 0).Sum(item => item.HandleCount):N0} ]";

    private struct ProcessMemoryCounters
    {
        public uint Size;
        public uint PageFaultCount;
        public UIntPtr PeakWorkingSetSize;
        public UIntPtr WorkingSetSize;
        public UIntPtr QuotaPeakPagedPoolUsage;
        public UIntPtr QuotaPagedPoolUsage;
        public UIntPtr QuotaPeakNonPagedPoolUsage;
        public UIntPtr QuotaNonPagedPoolUsage;
        public UIntPtr PagefileUsage;
        public UIntPtr PeakPagefileUsage;
        public UIntPtr PrivateUsage;
    }

    private struct ProcessIoCounters
    {
        public ulong ReadOperationCount;
        public ulong WriteOperationCount;
        public ulong OtherOperationCount;
        public ulong ReadTransferCount;
        public ulong WriteTransferCount;
        public ulong OtherTransferCount;
    }

    [System.Runtime.InteropServices.DllImport("psapi.dll", SetLastError = true)]
    private static extern bool GetProcessMemoryInfo(
        IntPtr process,
        ref ProcessMemoryCounters counters,
        uint size);

    [System.Runtime.InteropServices.DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GetProcessIoCounters(IntPtr process, out ProcessIoCounters counters);

    private static (uint? PageFaults, ulong? ReadBytes, ulong? WriteBytes) ReadProcessCounters(Process process)
    {
        uint? pageFaults = null;
        ulong? readBytes = null;
        ulong? writeBytes = null;

        try
        {
            var memory = new ProcessMemoryCounters
            {
                Size = (uint)System.Runtime.InteropServices.Marshal.SizeOf<ProcessMemoryCounters>()
            };
            if (GetProcessMemoryInfo(process.Handle, ref memory, memory.Size))
                pageFaults = memory.PageFaultCount;
        }
        catch (System.ComponentModel.Win32Exception)
        {
        }
        catch (InvalidOperationException)
        {
        }

        try
        {
            if (GetProcessIoCounters(process.Handle, out var io))
            {
                readBytes = io.ReadTransferCount;
                writeBytes = io.WriteTransferCount;
            }
        }
        catch (System.ComponentModel.Win32Exception)
        {
        }
        catch (InvalidOperationException)
        {
        }

        return (pageFaults, readBytes, writeBytes);
    }

    private sealed record HardwareIdentity(
        string MemoryModules,
        string DiskBus,
        string DiskModel,
        string DiskCapacity,
        string DiskHealth,
        string CpuBaseClock,
        int CpuPhysicalCoreCount,
        int CpuLogicalProcessorCount,
        int CpuThreadsPerCore);

    private static HardwareIdentity ReadHardwareIdentity()
    {
        var memoryDescription = "MEMORY: N/D";
        var diskBus = "DISK";
        var diskModel = "N/D";
        var diskCapacity = "N/D";
        var diskHealth = "N/D";
        var baseClock = "N/D";
        var physicalCoreCount = 0;
        var logicalProcessorCount = 0;

        try
        {
            var modules = new List<(ulong Capacity, int MemoryType, int FormFactor)>();
            using var memorySearcher = new System.Management.ManagementObjectSearcher(
                "SELECT Capacity, SMBIOSMemoryType, FormFactor FROM Win32_PhysicalMemory");
            using var memoryResults = memorySearcher.Get();
            foreach (System.Management.ManagementObject item in memoryResults)
            {
                using (item)
                {
                    var capacity = item["Capacity"] is null ? 0UL : Convert.ToUInt64(item["Capacity"]);
                    var memoryType = item["SMBIOSMemoryType"] is null ? 0 : Convert.ToInt32(item["SMBIOSMemoryType"]);
                    var formFactor = item["FormFactor"] is null ? 0 : Convert.ToInt32(item["FormFactor"]);
                    if (capacity > 0)
                        modules.Add((capacity, memoryType, formFactor));
                }
            }

            if (modules.Count > 0)
            {
                var bytes = modules.Aggregate(0UL, (total, module) => total + module.Capacity);
                var type = modules.Select(module => module.MemoryType).Distinct().ToArray() switch
                {
                    [26] => "DDR4",
                    [34] => "DDR5",
                    [30] => "LPDDR4",
                    [35] => "LPDDR5",
                    [24] => "DDR3",
                    _ => "RAM"
                };
                var form = modules.All(module => module.FormFactor == 12) ? " SODIMM" : string.Empty;
                var moduleSize = modules.Count == 0 ? 0UL : modules[0].Capacity;
                memoryDescription = $"{type}{form}: {FormatBytes(bytes)} ({modules.Count}x{FormatBytes(moduleSize)})";
            }
        }
        catch (System.Management.ManagementException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
        catch (System.Security.SecurityException)
        {
        }
        catch (InvalidOperationException)
        {
        }

        try
        {
            using var diskSearcher = new System.Management.ManagementObjectSearcher(
                @"root\Microsoft\Windows\Storage",
                "SELECT FriendlyName, BusType, MediaType, HealthStatus, Size FROM MSFT_PhysicalDisk");
            using var diskResults = diskSearcher.Get();
            foreach (System.Management.ManagementObject item in diskResults)
            {
                using (item)
                {
                    var friendlyName = item["FriendlyName"]?.ToString();
                    var busType = item["BusType"] is null ? -1 : Convert.ToInt32(item["BusType"]);
                    var mediaType = item["MediaType"] is null ? -1 : Convert.ToInt32(item["MediaType"]);
                    var health = item["HealthStatus"] is null ? -1 : Convert.ToInt32(item["HealthStatus"]);
                    var size = item["Size"] is null ? 0UL : Convert.ToUInt64(item["Size"]);
                    diskBus = busType switch { 17 => "NVMe SSD", 11 => "SATA", 8 => "RAID", _ => "DISK" };
                    if (mediaType == 4 && diskBus == "DISK")
                        diskBus = "SSD";
                    diskModel = string.IsNullOrWhiteSpace(friendlyName) ? "N/D" : friendlyName;
                    diskCapacity = size > 0 ? FormatBytes(size) : "N/D";
                    diskHealth = health switch { 0 => "OK", 1 => "WARNING", 2 => "UNHEALTHY", _ => "N/D" };
                    break;
                }
            }
        }
        catch (System.Management.ManagementException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
        catch (System.Security.SecurityException)
        {
        }
        catch (InvalidOperationException)
        {
        }

        try
        {
            using var cpuSearcher = new System.Management.ManagementObjectSearcher(
                "SELECT MaxClockSpeed, NumberOfCores, NumberOfLogicalProcessors FROM Win32_Processor");
            using var cpuResults = cpuSearcher.Get();
            foreach (System.Management.ManagementObject item in cpuResults)
            {
                using (item)
                {
                    if (item["MaxClockSpeed"] is not null)
                    {
                        var mhz = Convert.ToDouble(item["MaxClockSpeed"], System.Globalization.CultureInfo.InvariantCulture);
                        baseClock = $"{mhz / 1000d:0.00} GHz";
                    }

                    physicalCoreCount = item["NumberOfCores"] is null
                        ? 0
                        : Math.Max(0, Convert.ToInt32(item["NumberOfCores"]));
                    logicalProcessorCount = item["NumberOfLogicalProcessors"] is null
                        ? 0
                        : Math.Max(0, Convert.ToInt32(item["NumberOfLogicalProcessors"]));
                    break;
                }
            }
        }
        catch (System.Management.ManagementException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
        catch (System.Security.SecurityException)
        {
        }
        catch (InvalidOperationException)
        {
        }

        return new HardwareIdentity(memoryDescription, diskBus, diskModel, diskCapacity, diskHealth, baseClock, physicalCoreCount, logicalProcessorCount, ReadCpuThreadsPerCore());
    }

    private static int ReadCpuThreadsPerCore()
    {
        try
        {
            if (!System.Runtime.Intrinsics.X86.X86Base.IsSupported)
                return 0;

            var maximumBasicLeaf = System.Runtime.Intrinsics.X86.X86Base.CpuId(0, 0).Eax;
            if (maximumBasicLeaf >= 0x1F)
            {
                var topology = System.Runtime.Intrinsics.X86.X86Base.CpuId(0x1F, 0);
                var levelType = (topology.Ecx >> 8) & 0xFF;
                var logicalProcessorsAtSmtLevel = topology.Ebx & 0xFFFF;
                if (levelType == 1 && logicalProcessorsAtSmtLevel > 0)
                    return logicalProcessorsAtSmtLevel;
            }

            if (maximumBasicLeaf >= 0x0B)
            {
                var topology = System.Runtime.Intrinsics.X86.X86Base.CpuId(0x0B, 0);
                var levelType = (topology.Ecx >> 8) & 0xFF;
                var logicalProcessorsAtSmtLevel = topology.Ebx & 0xFFFF;
                if (levelType == 1 && logicalProcessorsAtSmtLevel > 0)
                    return logicalProcessorsAtSmtLevel;
            }
        }
        catch (PlatformNotSupportedException)
        {
        }
        catch (InvalidOperationException)
        {
        }

        return 0;
    }
    private static string ReadBiosValue(string valueName)
    {
        try
        {
            return Registry.GetValue(
                @"HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\BIOS",
                valueName,
                null)?.ToString() ?? "N/D";
        }
        catch (UnauthorizedAccessException)
        {
            return "N/D";
        }
        catch (System.Security.SecurityException)
        {
            return "N/D";
        }
    }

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
    public string SelectedProcessUserText { get => _selectedProcessUserText; private set => SetField(ref _selectedProcessUserText, value); }
    public string SelectedProcessPageFaultsText { get => _selectedProcessPageFaultsText; private set => SetField(ref _selectedProcessPageFaultsText, value); }
    public string SelectedProcessIoReadText { get => _selectedProcessIoReadText; private set => SetField(ref _selectedProcessIoReadText, value); }
    public string SelectedProcessIoWriteText { get => _selectedProcessIoWriteText; private set => SetField(ref _selectedProcessIoWriteText, value); }
    public string ProcessSummaryText { get => _processSummaryText; private set => SetField(ref _processSummaryText, value); }
    public string OverviewProcessSummaryText { get => _overviewProcessSummaryText; private set => SetField(ref _overviewProcessSummaryText, value); }
    public string ProcessInventoryCompactText => $"PROCESSES....... {_latestProcessMetrics.Count}";
    public string HardwareSensorCompactCountText => $"SENSORS......... {HardwareSensors.Count}";
    public string CpuStatusLine => !_cpuPercentAvailable ? "CPU............... N/D  [ N/D ]" : $"CPU............... {CpuPercentText,-4} [ {(CpuPercent >= CpuWarningThreshold ? "WARN" : "OK")} ]";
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
    public string CpuStatusBadgeText => ExtractStatusBadge(CpuStatusLine);
    public string MemoryStatusBadgeText => ExtractStatusBadge(MemoryStatusLine);
    public string GpuStatusBadgeText => ExtractStatusBadge(GpuStatusLine);
    public string StorageStatusBadgeText => ExtractStatusBadge(StorageStatusLine);
    public string NetworkStatusBadgeText => ExtractStatusBadge(NetworkStatusLine);
    public string SecurityStatusBadgeText => IsEventLogSourceActive ? "[ OK ]" : "[ N/D ]";

    private static string ExtractStatusBadge(string statusLine)
    {
        var start = statusLine.LastIndexOf('[');
        var end = statusLine.LastIndexOf(']');
        return start >= 0 && end > start
            ? statusLine[start..(end + 1)]
            : "[ N/D ]";
    }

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

    public string PauseButtonText => IsPaused ? "RESUME" : "PAUSE";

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

    public bool SoundEnabled
    {
        get => _soundEnabled;
        set
        {
            if (SetField(ref _soundEnabled, value))
            {
                OnPropertyChanged(nameof(SoundEnabledStatusText));
                PersistSettings();
            }
        }
    }

    public int SoundVolumePercent
    {
        get => _soundVolumePercent;
        set
        {
            if (SetField(ref _soundVolumePercent, Math.Clamp(value, 0, 100)))
            {
                OnPropertyChanged(nameof(SoundVolumeText));
                PersistSettings();
            }
        }
    }

    public bool MechanicalAmbienceEnabled
    {
        get => _mechanicalAmbienceEnabled;
        set
        {
            if (SetField(ref _mechanicalAmbienceEnabled, value))
            {
                OnPropertyChanged(nameof(MechanicalAmbienceStatusText));
                PersistSettings();
            }
        }
    }

    public string SoundEnabledStatusText => SoundEnabled ? "UI AUDIO: ENABLED" : "UI AUDIO: MUTED";
    public string SoundVolumeText => $"{SoundVolumePercent}%";
    public string MechanicalAmbienceStatusText => MechanicalAmbienceEnabled ? "AMBIENCE: RUNNING" : "AMBIENCE: OFF";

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
            KeepInBackground,
            ThemeName,
            SoundEnabled: SoundEnabled,
            SoundVolumePercent: SoundVolumePercent,
            MechanicalAmbienceEnabled: MechanicalAmbienceEnabled,
            RetroShaderPreset: RetroShaderPreset,
            RetroShaderIntensity: RetroShaderIntensity));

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

    private void RefreshDriveUsageRows()
    {
        var now = DateTime.UtcNow;
        if (now - _lastDriveUsageRefreshUtc < TimeSpan.FromSeconds(15))
            return;

        _lastDriveUsageRefreshUtc = now;
        var rows = new List<DriveUsageRow>();

        try
        {
            foreach (var drive in DriveInfo.GetDrives()
                         .Where(item => item.DriveType == DriveType.Fixed)
                         .OrderBy(item => item.Name, StringComparer.OrdinalIgnoreCase))
            {
                try
                {
                    if (!drive.IsReady || drive.TotalSize <= 0)
                        continue;

                    var total = (ulong)drive.TotalSize;
                    var free = (ulong)Math.Max(0, drive.TotalFreeSpace);
                    var used = total > free ? total - free : 0;
                    var percent = (int)Math.Clamp(Math.Round(used / (double)total * 100), 0, 100);
                    rows.Add(new DriveUsageRow(
                        $"{drive.Name.TrimEnd(Path.DirectorySeparatorChar)}  {FormatBytes(used)} / {FormatBytes(total)} ({percent}%)",
                        percent));
                }
                catch (IOException)
                {
                }
                catch (UnauthorizedAccessException)
                {
                }
            }
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }

        DriveUsageRows.Clear();
        foreach (var row in rows.Take(3))
            DriveUsageRows.Add(row);
    }

    private void ApplySnapshot(SystemTelemetrySnapshot snapshot)
    {
        var amdCpu = _amdCpuTelemetryReader.ReadLatest(out var amdCpuStatus);
        AmdCpuSourceStatusText = amdCpuStatus;
        OnPropertyChanged(nameof(AmdCpuSourceStatusText));

        CurrentClock = DateTime.Now.ToString("HH:mm:ss  dd/MM/yyyy");
        CpuPercent = (int)Math.Round(snapshot.CpuPercent);
        _cpuPercentAvailable = snapshot.CpuLoadAvailable;
        RamPercent = (int)Math.Round(snapshot.RamPercent);
        _gpuAvailable = snapshot.GpuPercent.HasValue;
        GpuPercent = (int)Math.Round(snapshot.GpuPercent ?? 0);
        OnPropertyChanged(nameof(GpuPercentText));
        DiskPercent = (int)Math.Round(snapshot.DiskPercent);
        Uptime = snapshot.Uptime;

        ProcessorName = snapshot.ProcessorName;
        ProcessorThreadsText = $"{(_cpuLogicalProcessorCount > 0 ? _cpuLogicalProcessorCount : snapshot.ProcessorThreads)} procesadores lógicos";
        GraphicsAdapterName = snapshot.GraphicsAdapterName;

        // Prefer a fresh AMD SDK sample, then use measured Windows/LHM snapshot fields.
        // Do not replace unavailable temperatures or power readings with estimates.
        var amdTemperatureAvailable = amdCpu?.PackageTemperatureC is > 0;
        var amdClockAvailable = amdCpu?.PeakCurrentCoreFrequencyMHz is > 0;
        var cpuTemperature = amdTemperatureAvailable ? amdCpu!.PackageTemperatureC : snapshot.CpuTemperature;
        var cpuClock = amdClockAvailable ? amdCpu!.PeakCurrentCoreFrequencyMHz : snapshot.CpuClockMHz;
        CpuTemperatureText = FormatTemperature(cpuTemperature);
        GpuTemperatureText = FormatTemperature(snapshot.GpuTemperature);
        BoardTemperatureText = FormatTemperature(snapshot.BoardTemperature);
        VrmTemperatureText = FormatTemperature(snapshot.VrmTemperature);
        CpuClockText = FormatFrequency(cpuClock);
        CpuTelemetrySourceText =
            $"TEMP: {(amdTemperatureAvailable ? "AMD SDK" : snapshot.CpuTemperature.HasValue ? "LHM" : "N/D")} | " +
            $"CLOCK: {(amdClockAvailable ? "AMD SDK" : snapshot.CpuClockSource)} | " +
            $"PPT: {(amdCpu?.PptCurrentWatts.HasValue == true ? "AMD SDK" : "N/D")} | " +
            $"LOAD: {snapshot.CpuLoadSource}";
        GpuClockText = FormatFrequency(snapshot.GpuClockMHz);
        GpuMemoryText = FormatVram(snapshot.GpuMemoryUsedMb, snapshot.GpuMemoryTotalMb);
        GpuMemoryPercentText = snapshot.GpuMemoryUsedMb is >= 0 && snapshot.GpuMemoryTotalMb is > 0
            ? $"{snapshot.GpuMemoryUsedMb.Value / snapshot.GpuMemoryTotalMb.Value * 100:0}%"
            : "N/D";
        CpuPowerText = amdCpu?.PptCurrentWatts is { } amdPpt
            ? $"{amdPpt:0.0} W PPT"
            : "N/D";

        MemoryCapacityText = FormatBytes(snapshot.MemoryTotalBytes);
        MemoryUsageText = $"{FormatBytes(snapshot.MemoryUsedBytes)} / {FormatBytes(snapshot.MemoryTotalBytes)} ({RamPercent}%)";
        OnPropertyChanged(nameof(MemoryUsedText));
        DiskCText = $"{snapshot.DriveName}  {FormatBytes((ulong)Math.Max(0, snapshot.DriveUsedBytes))} / {FormatBytes((ulong)Math.Max(0, snapshot.DriveTotalBytes))}  ({DiskPercent}%)";
        DiskIoText = snapshot.DiskReadMbPerSecond.HasValue || snapshot.DiskWriteMbPerSecond.HasValue
            ? $"R: {FormatRate(snapshot.DiskReadMbPerSecond)}  W: {FormatRate(snapshot.DiskWriteMbPerSecond)}"
            : "R/W: N/D";
        RefreshDriveUsageRows();
        NetworkAdapter = snapshot.NetworkAdapter;
        NetworkIpv4 = snapshot.NetworkIpv4;
        NetworkDns = snapshot.NetworkDns;
        IsHardwareSourceActive = (snapshot.HardwareProviderAvailable && snapshot.HardwareSensorCount > 0) || amdCpu is not null;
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
        HardwareProviderStatusText = amdCpu is not null
            ? $"AMD RYZEN MASTER SDK ONLINE · CPU VERIFIED · {amdCpu.CoreCount} CORES · LHM AUX {snapshot.HardwareSensorCount}"
            : $"AMD RYZEN MASTER {amdCpuStatus} · LHM AUX {snapshot.HardwareSensorCount}";
        OnPropertyChanged(nameof(HardwareProviderCompactStatusText));
        HardwareSensorSummary = amdCpu is not null
            ? $"CPU: AMD Ryzen Master SDK · {amdCpu.CoreCount} núcleos · muestra {amdCpu.AgeSeconds:0.0}s · auxiliar LHM: {snapshot.HardwareSensorCount}."
            : $"AMD Ryzen Master: {amdCpuStatus} · auxiliar LHM: {snapshot.HardwareSensorCount}.";

        if (!ReferenceEquals(_latestProcessMetrics, snapshot.Processes))
            UpdateProcesses(snapshot.Processes);

        var combinedSensors = snapshot.HardwareSensors
            .Concat(BuildAmdSensorMetrics(amdCpu, snapshot.ProcessorName))
            .ToArray();
        var nowUtc = DateTime.UtcNow;
        if (combinedSensors.Length != HardwareSensors.Count ||
            nowUtc - _lastHardwareSensorUiUpdateUtc >= TimeSpan.FromSeconds(1))
        {
            UpdateHardwareSensors(combinedSensors);
            _lastHardwareSensorUiUpdateUtc = nowUtc;
        }
        var totalHardwareSensorCount = combinedSensors.Length;

        if (snapshot.CpuLoadAvailable)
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

        if (snapshot.CpuLoadAvailable)
        {
            CheckAlert("CPU", snapshot.CpuPercent >= CpuWarningThreshold, "CPU", $"{CpuPercent}% de uso.",
                clearCondition: snapshot.CpuPercent < CpuWarningThreshold - 5);
        }
        CheckAlert("RAM", snapshot.RamPercent >= RamWarningThreshold, "RAM", $"{RamPercent}% de uso.",
            clearCondition: snapshot.RamPercent < RamWarningThreshold - 3);
        CheckAlert("GPU", snapshot.GpuPercent.HasValue && snapshot.GpuPercent.Value >= GpuWarningThreshold,
            "GPU", snapshot.GpuPercent.HasValue ? $"{snapshot.GpuPercent.Value:0}% de uso." : "Sensor de carga no disponible.",
            clearCondition: snapshot.GpuPercent.HasValue && snapshot.GpuPercent.Value < GpuWarningThreshold - 5);
        var maxTemperature = new double?[]
            {
                amdCpu is null ? null : amdCpu.PackageTemperatureC,
                snapshot.CpuTemperature,
                snapshot.GpuTemperature,
                snapshot.BoardTemperature,
                snapshot.VrmTemperature
            }
            .Where(value => value.HasValue)
            .Select(value => value!.Value)
            .DefaultIfEmpty(double.NaN)
            .Max();
        _maximumTemperatureCelsius = double.IsNaN(maxTemperature) ? null : maxTemperature;
        CheckAlert("TEMP", !double.IsNaN(maxTemperature) && maxTemperature >= TemperatureWarningThreshold,
            "Thermal", double.IsNaN(maxTemperature) ? "Sin sensores de temperatura válidos." : $"{maxTemperature:0.0} °C.",
            clearCondition: !double.IsNaN(maxTemperature) && maxTemperature < TemperatureWarningThreshold - 3);

        if (!_hardwareProviderLogged && snapshot.HardwareProviderAvailable)
        {
            AddLog("Hardware", "INFO", "LHM", "El proveedor de sensores está transmitiendo lecturas.");
            _hardwareProviderLogged = true;
        }

        if (amdCpu is not null && !_amdCpuSourceLogged)
        {
            AddLog(
                "Hardware",
                "INFO",
                "AMD-RYZEN",
                $"AMD Ryzen Master SDK online · {amdCpu.CoreCount} cores · CPU {amdCpu.PackageTemperatureC:0.0} °C · PPT {amdCpu.PptCurrentWatts:0.0} W.");
            _amdCpuSourceLogged = true;
        }
        else if (amdCpu is null && _amdCpuSourceLogged)
        {
            AddLog("Hardware", "WARNING", "AMD-RYZEN-STALE",
                $"El flujo AMD dejó de actualizarse. Las lecturas de CPU se retiran del panel. Estado: {amdCpuStatus}");
            _amdCpuSourceLogged = false;
        }

        if (totalHardwareSensorCount != _sensorCountLogged && totalHardwareSensorCount > 0)
        {
            AddLog("Hardware", "INFO", "SENSORS",
                $"{totalHardwareSensorCount} lecturas válidas combinadas (AMD SDK + sensores auxiliares).");
            _sensorCountLogged = totalHardwareSensorCount;
        }

        if (nowUtc - _lastHeartbeatUtc >= TimeSpan.FromMinutes(1))
        {
            _lastHeartbeatUtc = nowUtc;
            var gpuLoad = snapshot.GpuPercent.HasValue
                ? $"{snapshot.GpuPercent.Value:0}%"
                : "N/D";
            var hardwareState = $"{amdCpuStatus}; {snapshot.HardwareSensorCount} sensores auxiliares LHM";
            AddLog(
                "Telemetry",
                "INFO",
                "HEARTBEAT",
                $"Monitor activo | CPU {CpuPercentText} | RAM {snapshot.RamPercent:0}% | GPU {gpuLoad} | DISK {snapshot.DiskPercent:0}% | {hardwareState} | Procesos {snapshot.Processes.Count} | Uptime {snapshot.Uptime}");
        }

        RefreshSummary();

        OnPropertyChanged(nameof(CpuStatusLine));
        OnPropertyChanged(nameof(CpuStatusBadgeText));
        OnPropertyChanged(nameof(CpuCurrentText));

        // The CRT overview binds to value-only projections rather than the source
        // properties. Refresh every projection after the complete snapshot is applied
        // so the visible numbers cannot remain frozen at their constructor defaults.
        OnPropertyChanged(nameof(CpuPercentText));
        OnPropertyChanged(nameof(CpuPercentValueText));
        OnPropertyChanged(nameof(RamPercentText));
        OnPropertyChanged(nameof(RamPercentValueText));
        OnPropertyChanged(nameof(GpuPercentText));
        OnPropertyChanged(nameof(GpuPercentValueText));
        OnPropertyChanged(nameof(GpuMemoryPercentValueText));
        OnPropertyChanged(nameof(CpuClockValueText));
        OnPropertyChanged(nameof(CpuTemperatureValueText));
        OnPropertyChanged(nameof(GpuTemperatureValueText));
        OnPropertyChanged(nameof(GpuMemoryValueText));
        OnPropertyChanged(nameof(GpuMemoryUsedValueText));
        OnPropertyChanged(nameof(MemoryUsedValueText));
        OnPropertyChanged(nameof(MemoryCapacityValueText));
        OnPropertyChanged(nameof(NetworkDownloadValueText));
        OnPropertyChanged(nameof(NetworkUploadValueText));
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
        OnPropertyChanged(nameof(CpuStatusBadgeText));
        OnPropertyChanged(nameof(MemoryStatusBadgeText));
        OnPropertyChanged(nameof(GpuStatusBadgeText));
        OnPropertyChanged(nameof(StorageStatusBadgeText));
        OnPropertyChanged(nameof(NetworkStatusBadgeText));
        OnPropertyChanged(nameof(SecurityStatusBadgeText));
        OnPropertyChanged(nameof(SensorStatusLine));
    }

    private static IReadOnlyList<HardwareSensorMetric> BuildAmdSensorMetrics(
        AmdSdkCpuSample? telemetry,
        string processorName)
    {
        if (telemetry is null)
            return Array.Empty<HardwareSensorMetric>();

        var hardware = string.IsNullOrWhiteSpace(processorName)
            ? "AMD Ryzen CPU"
            : processorName;
        var metrics = new List<HardwareSensorMetric>();

        void Add(string identifier, string name, string type, double? value, string unit)
        {
            if (value is not { } numeric || !double.IsFinite(numeric) || numeric < 0)
                return;

            metrics.Add(new HardwareSensorMetric(
                identifier, hardware, name, type, numeric, unit));
        }

        Add("amd-sdk:package-temperature", "CPU Package Temperature",
            "Temperature", telemetry.PackageTemperatureC, "°C");
        Add("amd-sdk:ppt-current", "CPU PPT Current", "Power",
            telemetry.PptCurrentWatts, "W");
        Add("amd-sdk:vdd-power", "VDDCR VDD Power", "Power",
            telemetry.VddPowerWatts, "W");
        Add("amd-sdk:soc-power", "VDDCR SOC Power", "Power",
            telemetry.SocPowerWatts, "W");
        Add("amd-sdk:average-core-voltage", "Average Core Voltage", "Voltage",
            telemetry.AverageCoreVoltageV, "V");
        Add("amd-sdk:peak-core-voltage", "Peak Core Voltage", "Voltage",
            telemetry.PeakCoreVoltageV, "V");
        Add("amd-sdk:soc-voltage", "SOC Voltage", "Voltage",
            telemetry.SocVoltageV, "V");
        Add("amd-sdk:fabric-clock", "Fabric Clock", "Clock",
            telemetry.FabricClockMHz, "MHz");
        Add("amd-sdk:fmax", "CPU Fmax", "Clock",
            telemetry.FmaxMHz, "MHz");
        Add("amd-sdk:chtc-limit", "CPU cHTC Limit", "Temperature",
            telemetry.ChtcLimitC, "°C");
        Add("amd-sdk:memory-clock", "Memory Clock", "Clock",
            telemetry.MemoryClockMHz, "MHz");
        Add("amd-sdk:memory-vddio", "Memory VDDIO", "Voltage",
            telemetry.MemoryVddioMillivolts, "mV");

        foreach (var core in telemetry.Cores)
        {
            Add($"amd-sdk:core:{core.Index}:temperature",
                $"Core {core.Index} Temperature", "Temperature",
                core.TemperatureC, "°C");
            Add($"amd-sdk:core:{core.Index}:current-clock",
                $"Core {core.Index} Current Clock", "Clock",
                core.CurrentFrequencyMHz, "MHz");
            Add($"amd-sdk:core:{core.Index}:effective-clock",
                $"Core {core.Index} Effective Clock", "Clock",
                core.EffectiveFrequencyMHz, "MHz");
            Add($"amd-sdk:core:{core.Index}:c0-residency",
                $"Core {core.Index} C0 Residency", "Load",
                core.C0ResidencyPercent, "%");
        }

        return metrics;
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

        RefreshSensorGroup(CoreLoadSensors, HardwareSensors.Where(sensor =>
                !sensor.Hardware.Contains("GPU", StringComparison.OrdinalIgnoreCase) &&
                (sensor.Hardware.Contains("CPU", StringComparison.OrdinalIgnoreCase) ||
                 sensor.Hardware.Contains("Ryzen", StringComparison.OrdinalIgnoreCase) ||
                 sensor.Hardware.Contains("Processor", StringComparison.OrdinalIgnoreCase) ||
                 sensor.Name.Contains("CPU", StringComparison.OrdinalIgnoreCase)) &&
                sensor.Type.Contains("Load", StringComparison.OrdinalIgnoreCase) &&
                sensor.Name.Contains("Core", StringComparison.OrdinalIgnoreCase) &&
                !sensor.Name.Contains("Total", StringComparison.OrdinalIgnoreCase))
            .OrderBy(sensor => ExtractSensorIndex(sensor.Name))
            .Take(6));
        RefreshSensorGroup(ThermalSensors, HardwareSensors.Where(sensor =>
            sensor.Type.Contains("Temperature", StringComparison.OrdinalIgnoreCase) ||
            sensor.Unit.Contains("°C", StringComparison.OrdinalIgnoreCase) ||
            sensor.Name.Contains("Temperature", StringComparison.OrdinalIgnoreCase) ||
            sensor.Name.Contains("Temp", StringComparison.OrdinalIgnoreCase)).Take(12));
        RefreshSensorGroup(VoltageSensors, HardwareSensors.Where(sensor =>
            sensor.Type.Contains("Voltage", StringComparison.OrdinalIgnoreCase)).Take(12));
        RefreshSensorGroup(FanSensors, HardwareSensors.Where(sensor =>
            sensor.Type.Contains("Fan", StringComparison.OrdinalIgnoreCase)).Take(8));

        OnPropertyChanged(nameof(HardwareSensorRowsText));
        OnPropertyChanged(nameof(HardwareSensorCompactCountText));
        OnPropertyChanged(nameof(CpuCoreSummaryText));
        OnPropertyChanged(nameof(CpuCoreVoltageText));
        OnPropertyChanged(nameof(FanSummaryText));
        OnPropertyChanged(nameof(ThermalSummaryText));
    }

    private static int ExtractSensorIndex(string name)
    {
        var end = name.Length - 1;
        while (end >= 0 && char.IsDigit(name[end]))
            end--;

        return int.TryParse(name[(end + 1)..], out var value) ? value : int.MaxValue;
    }

    private static void RefreshSensorGroup(
        ObservableCollection<HardwareSensorRow> target,
        IEnumerable<HardwareSensorRow> source)
    {
        var rows = source.ToArray();
        if (target.Count == rows.Length && target.SequenceEqual(rows))
            return;

        target.Clear();
        foreach (var row in rows)
            target.Add(row);
    }

    public string HardwareSensorRowsText => $"SENSORS: {HardwareSensors.Count}";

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
                    metric.HandleCount,
                    metric.PriorityClass));
                continue;
            }

            var row = Processes[existingIndex];
            row.Name = metric.Name;
            row.Cpu = $"{metric.CpuPercent:0.0}%";
            row.Memory = FormatBytes((ulong)Math.Max(0, metric.MemoryBytes));
            row.State = metric.State;
            row.Threads = metric.ThreadCount < 0 ? "N/D" : metric.ThreadCount.ToString(System.Globalization.CultureInfo.InvariantCulture);
            row.Handles = metric.HandleCount < 0 ? "N/D" : metric.HandleCount.ToString(System.Globalization.CultureInfo.InvariantCulture);
            row.Priority = metric.PriorityClass;
            row.Highlighted = highlighted;

            if (existingIndex != targetIndex)
                Processes.Move(existingIndex, targetIndex);
        }

        var workingSet = _latestProcessMetrics.Sum(metric => (double)Math.Max(0, metric.MemoryBytes));
        ProcessSummaryText = $"INVENTORY: {_latestProcessMetrics.Count}  ·  DISPLAYED: {visible.Length}  ·  WORKING SET: {FormatBytes((ulong)Math.Max(0, workingSet))}";
        OnPropertyChanged(nameof(ProcessInventoryCompactText));
        OnPropertyChanged(nameof(ProcessFooterTotalText));
        OnPropertyChanged(nameof(ProcessFooterThreadsText));
        OnPropertyChanged(nameof(ProcessFooterHandlesText));
        OnPropertyChanged(nameof(SelectedProcessId));
    }

    public void ToggleProcessTree() => ShowProcessTree = !ShowProcessTree;

    public bool AdjustSelectedProcessPriority(int direction, out string message)
    {
        message = "No process is selected.";
        if (direction == 0 || _selectedProcessId <= 4 || _selectedProcessId == Environment.ProcessId)
        {
            message = "Monix and essential Windows processes are protected.";
            return false;
        }

        var metric = _latestProcessMetrics.FirstOrDefault(item => item.Pid == _selectedProcessId);
        if (metric is null || !metric.StartTimeUtc.HasValue)
        {
            message = "Process identity is not available. Refresh the list.";
            return false;
        }

        try
        {
            using var process = Process.GetProcessById(_selectedProcessId);
            if (!string.Equals(process.ProcessName + ".exe", metric.Name, StringComparison.OrdinalIgnoreCase) ||
                process.StartTime.ToUniversalTime() != metric.StartTimeUtc.Value)
            {
                message = "The PID changed owner. No priority change was made.";
                return false;
            }

            var levels = new[]
            {
                ProcessPriorityClass.Idle,
                ProcessPriorityClass.BelowNormal,
                ProcessPriorityClass.Normal,
                ProcessPriorityClass.AboveNormal,
                ProcessPriorityClass.High
            };
            var current = process.PriorityClass;
            var index = Array.IndexOf(levels, current);
            if (index < 0)
                index = Array.IndexOf(levels, ProcessPriorityClass.Normal);

            var next = Math.Clamp(index + Math.Sign(direction), 0, levels.Length - 1);
            if (next == index)
            {
                message = $"Priority is already {levels[index]}.";
                return false;
            }

            process.PriorityClass = levels[next];
            var updated = levels[next].ToString().ToUpperInvariant();
            foreach (var row in Processes.Where(row => row.Pid == _selectedProcessId.ToString()))
                row.Priority = updated;

            SelectedProcessPriorityText = $"Priority: {updated}";
            message = $"{metric.Name} priority changed to {updated}.";
            AddLog("Process Explorer", "NOTICE", "PROCESS-PRIORITY", message);
            return true;
        }
        catch (ArgumentException)
        {
            message = "The selected process has ended.";
        }
        catch (InvalidOperationException ex)
        {
            message = $"Priority change failed: {ex.Message}";
        }
        catch (System.ComponentModel.Win32Exception ex)
        {
            message = $"Windows denied the priority change: {ex.Message}";
        }
        catch (NotSupportedException)
        {
            message = "This process does not expose a changeable priority class.";
        }

        AddLog("Process Explorer", "WARNING", "PROCESS-PRIORITY", message);
        return false;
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
            SelectedProcessName = "Process unavailable";
            SelectedProcessPidText = "PID: N/D";
            SelectedProcessPriorityText = "Priority: N/D";
            SelectedProcessMemoryText = "Memory: N/D";
            SelectedProcessCpuText = "CPU: N/D";
            SelectedProcessDescription = "Process exited or could not be queried.";
            SelectedProcessThreadsText = "Threads: N/D";
            SelectedProcessHandlesText = "Handles: N/D";
            SelectedProcessPathText = "Path: N/D";
            SelectedProcessUserText = "User: N/D";
            SelectedProcessPageFaultsText = "Page faults: N/D";
            SelectedProcessIoReadText = "I/O read: N/D";
            SelectedProcessIoWriteText = "I/O write: N/D";
            SelectedProcessTreeRows.Clear();
            return;
        }

        SelectedProcessName = metric.Name;
        SelectedProcessPidText = $"PID: {metric.Pid}";
        SelectedProcessMemoryText = $"Memory: {FormatBytes((ulong)Math.Max(0, metric.MemoryBytes))}";
        SelectedProcessCpuText = $"CPU: {metric.CpuPercent:0.0}%";
        SelectedProcessThreadsText = metric.ThreadCount < 0 ? "Threads: N/D" : $"Threads: {metric.ThreadCount}";
        SelectedProcessHandlesText = metric.HandleCount < 0 ? "Handles: N/D" : $"Handles: {metric.HandleCount}";

        var now = DateTime.UtcNow;
        if (_selectedProcessDetailsPid == metric.Pid &&
            string.Equals(_selectedProcessDetailsName, metric.Name, StringComparison.Ordinal) &&
            now - _selectedProcessDetailsLastReadUtc < TimeSpan.FromSeconds(30))
            return;

        _selectedProcessDetailsPid = metric.Pid;
        _selectedProcessDetailsName = metric.Name;
        _selectedProcessDetailsLastReadUtc = now;
        SelectedProcessTreeRows.Clear();
        SelectedProcessTreeRows.Add($"[-] {metric.Name} ({metric.Pid})");

        try
        {
            using var process = Process.GetProcessById(metric.Pid);
            SelectedProcessPriorityText = $"Priority: {process.PriorityClass}";
            SelectedProcessUserText = metric.Pid == Environment.ProcessId
                ? $"User: {Environment.UserName}"
                : "User: N/D";
            var counters = ReadProcessCounters(process);
            SelectedProcessPageFaultsText = counters.PageFaults is null
                ? "Page faults: N/D"
                : $"Page faults: {counters.PageFaults.Value:N0}";
            SelectedProcessIoReadText = counters.ReadBytes is null
                ? "I/O read: N/D"
                : $"I/O read: {FormatBytes(counters.ReadBytes.Value)}";
            SelectedProcessIoWriteText = counters.WriteBytes is null
                ? "I/O write: N/D"
                : $"I/O write: {FormatBytes(counters.WriteBytes.Value)}";
            var fileName = process.MainModule?.FileName;
            SelectedProcessPathText = string.IsNullOrWhiteSpace(fileName)
                ? "Path: access restricted"
                : $"Path: {fileName}";
            if (!string.IsNullOrWhiteSpace(fileName))
                SelectedProcessTreeRows.Add($"  └─ {Path.GetFileName(fileName)}");

            var moduleSnapshot = ProcessModuleSnapshotCollector.Capture(metric.Pid, metric.Name);
            SelectedProcessTreeRows.Add(
                $"  Modules: {moduleSnapshot.ModuleCount:N0} [{moduleSnapshot.Status}]");

            foreach (var module in moduleSnapshot.Modules)
            {
                if (SelectedProcessTreeRows.Count >= 14)
                    break;
                if (!string.Equals(module.Path, fileName, StringComparison.OrdinalIgnoreCase))
                {
                    var sizeText = module.ImageSizeBytes.HasValue
                        ? FormatBytes(module.ImageSizeBytes.Value)
                        : "size N/D";
                    SelectedProcessTreeRows.Add(
                        $"      ├─ {module.Name}  {module.BaseAddressText}  {sizeText}");
                }
            }

            if (!moduleSnapshot.IsComplete)
                SelectedProcessTreeRows.Add($"  Module capture: {moduleSnapshot.Detail}");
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

    private void CheckAlert(
        string key,
        bool active,
        string source,
        string message,
        bool? clearCondition = null)
    {
        var wasActive = _activeAlerts.TryGetValue(key, out var previous) && previous;

        // Hysteresis prevents threshold chatter when a live metric oscillates around its limit.
        // An unavailable sensor must not silently clear an alert that was already active.
        if (wasActive && clearCondition.HasValue && !clearCondition.Value)
            return;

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
        OnPropertyChanged(nameof(AlertCountValueText));
        OnPropertyChanged(nameof(ErrorCountValueText));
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

    public void SetLogSystemFilter(string? system)
    {
        _logSystemFilter = string.IsNullOrWhiteSpace(system) ? "ALL" : system.Trim().ToUpperInvariant();
        RefreshLogs();
    }

    public void SetLogLevelFilter(string? level)
    {
        _logLevelFilter = string.IsNullOrWhiteSpace(level) ? "ALL" : level.Trim().ToUpperInvariant();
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
            LogDetailsIdText = "Tipo de evento: N/D";
            LogDetailsMessageText = "Mensaje: no hay entradas visibles.";
            return;
        }

        LogDetailsTimeText = $"Hora: {row.Time}";
        LogDetailsSourceText = $"Origen: {row.SourceName} · Área: {row.AreaName}";
        LogDetailsLevelText = $"Severidad: {row.SeverityName}";
        LogDetailsIdText = $"Tipo de evento: {row.EventName}";
        LogDetailsMessageText = row.DetailsDisplayText;
    }

    private void AddLog(string source, string level, string id, string message)
    {
        var row = new LogRow(DateTime.Now.ToString("HH:mm:ss"), source, level, id, message);
        _allLogs.Insert(0, row);
        if (row.Level is "WARNING" or "ERROR" or "CRITICAL" or "FATAL")
            LogAdded?.Invoke(row);
        if (_allLogs.Count > 300)
            _allLogs.RemoveAt(_allLogs.Count - 1);

        if (_logStore.TryAppend(row))
        {
            _lastLogPersistenceError = null;
            LogPersistenceStatusText = "LOG STORE: OK";
        }
        else
        {
            var error = _logStore.LastWriteError ?? "Fallo de escritura sin detalle.";
            LogPersistenceStatusText = $"LOG STORE: ERROR · {error}";
            if (!string.Equals(error, _lastLogPersistenceError, StringComparison.Ordinal))
            {
                _lastLogPersistenceError = error;
                _allLogs.Insert(0, new LogRow(
                    DateTime.Now.ToString("HH:mm:ss"),
                    "MonixLogStore",
                    "ERROR",
                    "LOG-WRITE",
                    $"No se pudo persistir el registro: {error}"));
                if (_allLogs.Count > 300)
                    _allLogs.RemoveAt(_allLogs.Count - 1);
            }
        }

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

        if (_logSystemFilter != "ALL")
            query = query.Where(row => row.SystemTag == _logSystemFilter);

        query = query.Where(row =>
            row.Level is "INFO" or "NOTICE" or "DEBUG" or "VERBOSE" ? ShowLogInfo :
            row.Level is "WARNING" ? ShowLogWarning :
            row.Level is "ERROR" or "CRITICAL" or "FATAL" ? ShowLogError :
            ShowLogInfo);

        if (_logLevelFilter != "ALL")
            query = query.Where(row => row.Level == _logLevelFilter);

        if (!string.IsNullOrWhiteSpace(_logSearch))
            query = query.Where(row => MatchesLogSearch(row, _logSearch));

        var filteredRows = query.ToArray();
        _filteredLogs.Clear();
        _filteredLogs.AddRange(filteredRows);
        var visibleRows = filteredRows.Take(80).ToArray();
        foreach (var row in visibleRows)
            Logs.Add(row);

        LogResultsText = $"MATCHES: {filteredRows.Length} / {_allLogs.Count}  ·  DISPLAYED: {visibleRows.Length} / 80";
        RefreshLogFrequency();
        OnPropertyChanged(nameof(LogVolumeText));

        if (_selectedLog is null || !visibleRows.Any(row => ReferenceEquals(row, _selectedLog)))
            _selectedLog = visibleRows.FirstOrDefault();

        UpdateLogDetails(_selectedLog);
    }

    private void RefreshLogFrequency()
    {
        string[] categories = ["KERNEL", "FILESYS", "NET", "SEC", "MNT", "HW"];
        var now = DateTime.Now;
        var recent = _allLogs
            .Where(row => IsWithinSixHours(row.Time, now))
            .ToArray();

        _logRecentCount = recent.Length;
        OnPropertyChanged(nameof(LogVolumeText));
        OnPropertyChanged(nameof(LogVolumeDisplayText));

        var counts = categories.ToDictionary(category => category, _ => 0, StringComparer.Ordinal);
        foreach (var row in recent)
        {
            var category = ClassifyLogCategory(row);
            counts[category]++;
        }

        var maximum = Math.Max(1, counts.Values.DefaultIfEmpty(0).Max());
        LogFrequencyRows.Clear();
        foreach (var category in categories)
        {
            var count = counts[category];
            var barHeight = count == 0 ? 1 : Math.Max(4, Math.Round(count / (double)maximum * 86));
            LogFrequencyRows.Add(new LogFrequencyRow(category, count, barHeight));
        }

        var major = counts.OrderByDescending(pair => pair.Value).FirstOrDefault();
        LogMajorSourceText = major.Value > 0
            ? $"{char.ToUpperInvariant(major.Key[0])}{major.Key[1..].ToLowerInvariant()}"
            : "N/D";
    }

    private static bool IsWithinSixHours(string timeText, DateTime now)
    {
        if (!TimeSpan.TryParse(timeText, System.Globalization.CultureInfo.InvariantCulture, out var time))
            return true;

        var timestamp = now.Date + time;
        if (timestamp > now.AddMinutes(5))
            timestamp = timestamp.AddDays(-1);

        return timestamp >= now.AddHours(-6);
    }

    private static string ClassifyLogCategory(LogRow row) => row.FrequencyCategory;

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
        _detectionShutdown.Cancel();
        try
        {
            _detectionRegistry.DisposeAsync().AsTask().GetAwaiter().GetResult();
        }
        catch (Exception)
        {
        }
        FlushDetectionLogs();
        _detectionPersistenceChannel.Writer.TryComplete();
        try
        {
            _detectionPersistenceWorker.GetAwaiter().GetResult();
        }
        catch (Exception)
        {
        }
        _telemetry.Dispose();
        _eventShutdown.Dispose();
        _detectionShutdown.Dispose();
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
    private string _priority;
    private bool _highlighted;

    public ProcessRow(
        string pid,
        string name,
        string cpu,
        string memory,
        string state,
        bool highlighted = false,
        int threads = 0,
        int handles = 0,
        string priority = "N/D")
    {
        Pid = pid;
        _name = name;
        _cpu = cpu;
        _memory = memory;
        _state = state;
        _threads = threads < 0 ? "N/D" : threads.ToString(System.Globalization.CultureInfo.InvariantCulture);
        _handles = handles < 0 ? "N/D" : handles.ToString(System.Globalization.CultureInfo.InvariantCulture);
        _priority = priority;
        _highlighted = highlighted;
    }

    public event PropertyChangedEventHandler? PropertyChanged;

    public string Pid { get; }
    public string PidDisplayText => $"[ {Pid} ]";
    public string CpuDisplayText => $"[ {Cpu} ]";
    public string MemoryDisplayText => $"[ {Memory} ]";
    public string PriorityDisplayText => $"[ {Priority} ]";
    public string StateDisplayText => $"[ {State} ]";

    public string Name
    {
        get => _name;
        set => SetField(ref _name, value);
    }

    public string Cpu
    {
        get => _cpu;
        set
        {
            if (SetField(ref _cpu, value))
                PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(CpuDisplayText)));
        }
    }

    public string Memory
    {
        get => _memory;
        set
        {
            if (SetField(ref _memory, value))
                PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(MemoryDisplayText)));
        }
    }

    public string State
    {
        get => _state;
        set
        {
            if (SetField(ref _state, value))
                PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(StateDisplayText)));
        }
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

    public string Priority
    {
        get => _priority;
        set
        {
            if (SetField(ref _priority, value))
                PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(PriorityDisplayText)));
        }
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
        var brush = new SolidColorBrush(Color.FromRgb(0x70, 0xE8, 0x5E));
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
    public string DisplayName
    {
        get
        {
            var marker = Name.LastIndexOf('#');
            if (marker >= 0 && int.TryParse(Name[(marker + 1)..], out var coreNumber) &&
                Name.Contains("CORE", StringComparison.OrdinalIgnoreCase))
                return $"C{Math.Max(0, coreNumber - 1)}";

            return Name;
        }
    }
    public string Type { get; }
    public string Unit { get; }
    public double Value => _value;
    public string ValueText => string.IsNullOrWhiteSpace(Unit)
        ? _value.ToString("0.##", System.Globalization.CultureInfo.InvariantCulture)
        : $"{_value:0.##} {Unit}";
    public string StatusText => "OK";

    public void Update(double value)
    {
        if (Math.Abs(_value - value) < 0.01)
            return;

        _value = value;
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(Value)));
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(ValueText)));
    }

    public static string CreateKey(string identifier, string hardware, string name, string type) =>
        string.IsNullOrWhiteSpace(identifier)
            ? string.Join("\u001F", hardware, name, type)
            : identifier;
}

public sealed record LogRow(string Time, string Source, string Level, string Id, string Message) : INotifyPropertyChanged
{
    /// <summary>Stable identity used to make pending-batch recovery idempotent.</summary>
    public string PersistenceId { get; init; } = Guid.NewGuid().ToString("N");

    private static readonly Brush SelectedRowBrush = CreateSelectedRowBrush();
    private readonly string _areaTag = LogPresentation.AreaTag(Source, Message);
    private readonly string _areaName = LogPresentation.AreaName(Source, Message);
    private readonly string _eventName = LogPresentation.EventName(Id, Message);
    private readonly string _severityTag = LogPresentation.SeverityTag(Level);
    private readonly string _severityName = LogPresentation.SeverityName(Level);
    private readonly string _sourceName = LogPresentation.SourceName(Source, Message);
    private readonly string _summary = LogPresentation.Summary(Source, Level, Id, Message);
    private readonly string _details = LogPresentation.Details(Source, Level, Id, Message);
    private readonly Brush _levelBrush = LogPresentation.SeverityBrush(Level);
    private readonly Brush _areaBrush = LogPresentation.AreaBrush(Source, Message);
    private bool _isSelected;

    public event PropertyChangedEventHandler? PropertyChanged;

    public string AutomationName => $"{Time} · {_areaName} · {_eventName} · {_severityName}";
    public string TimeDisplayText => Time;
    public string SystemTagDisplayText => _areaTag;
    public string EventIdDisplayText => _eventName;
    public string LevelTagDisplayText => _severityTag;
    public string SourceDisplayText => _sourceName;
    public string MessageDisplayText => _summary;
    public string DetailsDisplayText => _details;
    public string AreaName => _areaName;
    public string EventName => _eventName;
    public string SeverityName => _severityName;
    public string SourceName => _sourceName;
    public string LevelTag => _severityTag;
    public Brush LevelBrush => _levelBrush;
    public Brush AreaBrush => _areaBrush;

    public string FrequencyCategory
    {
        get
        {
            var source = $"{Source} {Id} {Message}".ToUpperInvariant();
            if (source.Contains("KERNEL") || source.Contains("BOOT") || source.Contains("INIT"))
                return "KERNEL";
            if (source.Contains("FILE") || source.Contains("DISK") || source.Contains("STORAGE") ||
                source.Contains("SMART") || source.Contains("SATA") || source.Contains("DRIVE") ||
                source.Contains("I/O"))
                return "FILESYS";
            if (source.Contains("NETWORK") || source.Contains("TCP") || source.Contains("UDP") ||
                source.Contains("ADAPTER") || source.Contains("DNS"))
                return "NET";
            if (source.Contains("SECURITY") || source.Contains("AUTH") || source.Contains("LOGIN") ||
                source.Contains("PERMISSION"))
                return "SEC";
            if (source.Contains("HARDWARE") || source.Contains("SENSOR") || source.Contains("LHM") ||
                source.Contains("CPU") || source.Contains("GPU") || source.Contains("VOLTAGE") ||
                source.Contains("THERMAL") || source.Contains("FAN"))
                return "HW";
            return "MNT";
        }
    }

    public string SystemTag
    {
        get
        {
            var source = (Source + " " + Id).ToUpperInvariant();
            if (source.Contains("HARDWARE") || source.Contains("LHM") || source.Contains("SENSOR"))
                return "HARDWARE";
            if (source.Contains("PROCESS"))
                return "PROCESS";
            if (source.Contains("NETWORK"))
                return "NETWORK";
            if (source.Contains("TELEMETRY"))
                return "TELEMETRY";
            if (source.Contains("SETTING") || source.Contains("STARTUP"))
                return "SETTINGS";
            if (source.Contains("EVENTLOG") || source.Contains("WINDOWS EVENT"))
                return "WINDOWS";
            return "MONIX";
        }
    }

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

    private static Brush CreateSelectedRowBrush()
    {
        var brush = new SolidColorBrush(Color.FromRgb(0x00, 0x36, 0x0C));
        brush.Freeze();
        return brush;
    }
}

public sealed class LogFrequencyRow
{
    public LogFrequencyRow(string category, int count, double barHeight)
    {
        Category = category;
        Count = count;
        BarHeight = barHeight;
    }

    public string Category { get; }
    public int Count { get; }
    public string CountText => Count.ToString(System.Globalization.CultureInfo.InvariantCulture);
    public double BarHeight { get; }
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

public sealed record DriveUsageRow(string DisplayText, int Percent);
