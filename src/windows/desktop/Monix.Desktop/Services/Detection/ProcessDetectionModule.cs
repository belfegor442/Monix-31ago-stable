using System.Collections.Concurrent;
using System.Diagnostics;
using System.IO;
using System.Management;

namespace Monix.Desktop.Services.Detection;

public sealed class ProcessDetectionModule : DetectionModuleBase
{
    private static readonly HashSet<string> WindowsImageNames = new(StringComparer.OrdinalIgnoreCase)
    {
        "smss.exe", "csrss.exe", "wininit.exe", "winlogon.exe", "services.exe",
        "lsass.exe", "svchost.exe", "spoolsv.exe", "explorer.exe", "taskhostw.exe",
        "dwm.exe", "RuntimeBroker.exe", "conhost.exe", "rundll32.exe", "dllhost.exe"
    };

    private static readonly string[] ServiceParents = ["services", "services.exe"];
    private static readonly string[] TaskParents = ["taskeng", "taskeng.exe", "taskhostw", "taskhostw.exe"];
    private readonly ConcurrentDictionary<string, ConcurrentQueue<DateTimeOffset>> _recentStops =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly ConcurrentDictionary<string, ConcurrentQueue<DateTimeOffset>> _restartSequences =
        new(StringComparer.OrdinalIgnoreCase);
    private ManagementEventWatcher? _startWatcher;
    private ManagementEventWatcher? _stopWatcher;
    private EtwProcessTraceSensor? _etwSensor;
    private bool _usingEtw;
    private long _lastEtwReportedLosses;
    private long _lastEtwReportedQueueDrops;
    private int _lateWmiFallbackStarted;
    private CancellationTokenSource? _workerShutdown;
    private Task? _pollingWorker;
    private readonly Dictionary<int, ProcessSnapshotEntry> _fallbackProcesses = new();

    public ProcessDetectionModule()
        : base(new DetectionModuleDescriptor(
            "PROCESSES",
            "Process and Application Detection",
            "PROCESS",
            "Execution and process identity",
            "activity",
            "ETW kernel process events · WMI fallback",
            "Primary source: real-time ETW kernel ProcessStart/ProcessStop events with kernel process-object identity and source timestamps. WMI traces are used only when ETW cannot start; a 1-second Toolhelp32/Process API inventory is the final degraded fallback, with explicit start-time identity and polling-gap limitations.",
            ["MONITOR", "DETECT", "INTEGRITY"]))
    {
    }

    protected override async Task OnStartAsync(CancellationToken cancellationToken)
    {
        _workerShutdown = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);

        _etwSensor = new EtwProcessTraceSensor();
        _etwSensor.ProcessObserved += EtwProcessObserved;
        _etwSensor.HealthChanged += EtwProcessHealthChanged;
        _etwSensor.CaptureFaulted += EtwProcessCaptureFaulted;

        var etwResult = await _etwSensor.StartAsync(cancellationToken).ConfigureAwait(false);
        if (etwResult.Started)
        {
            _usingEtw = true;
            Publish(
                "INFO",
                "CONFIRMED",
                "PROC-ETW-READY",
                $"Captura ETW del ciclo de vida de procesos activa. {etwResult.Detail}",
                subcategory: "Disponibilidad de fuente",
                nature: "diagnostics");
            return;
        }

        Publish(
            "WARNING",
            "CONFIRMED",
            "PROC-ETW-UNAVAILABLE",
            $"ETW de procesos no está disponible: {etwResult.Detail}. Se intentará WMI sin cambiar la política de auditoría ni elevar privilegios.",
            subcategory: "Disponibilidad de fuente",
            nature: "diagnostics");

        await _etwSensor.DisposeAsync().ConfigureAwait(false);
        _etwSensor = null;
        StartWmiCapture();
    }

    private void StartWmiCapture()
    {
        var scope = new ManagementScope(@"\\.\root\CIMV2");

        try
        {
            scope.Connect();
            _startWatcher = new ManagementEventWatcher(scope, new WqlEventQuery(
                "SELECT * FROM Win32_ProcessStartTrace"));
            _startWatcher.EventArrived += ProcessStarted;
            _startWatcher.Start();

            try
            {
                _stopWatcher = new ManagementEventWatcher(scope, new WqlEventQuery(
                    "SELECT * FROM Win32_ProcessStopTrace"));
                _stopWatcher.EventArrived += ProcessStopped;
                _stopWatcher.Start();
            }
            catch (Exception ex) when (ex is ManagementException or UnauthorizedAccessException or System.Runtime.InteropServices.COMException)
            {
                Publish(
                    "WARNING",
                    "CONFIRMED",
                    "PROC-STOP-TRACE",
                    $"La suscripción WMI a finalización de procesos no está disponible: {ex.Message}. La captura de inicios continúa.",
                    subcategory: "Disponibilidad de fuente",
                    nature: "diagnostics");
                SetState(DetectionModuleState.Degraded, ex.Message);
                _stopWatcher?.Dispose();
                _stopWatcher = null;
            }

            Publish(
                "INFO",
                "CONFIRMED",
                "PROC-WMI-READY",
                "Captura WMI de inicio de procesos activa como respaldo de ETW.",
                subcategory: "Disponibilidad de fuente",
                nature: "diagnostics");
            if (State == DetectionModuleState.Starting)
                SetState(DetectionModuleState.Degraded, "ETW no disponible; WMI está activo como fuente secundaria con menor precisión.");
        }
        catch (Exception ex) when (ex is ManagementException or UnauthorizedAccessException or System.Runtime.InteropServices.COMException)
        {
            _startWatcher?.Dispose();
            _startWatcher = null;
            _stopWatcher?.Dispose();
            _stopWatcher = null;
            SetState(DetectionModuleState.Degraded,
                $"ETW y WMI no están disponibles ({ex.Message}); se activa inventario de procesos cada 1 segundo con identidad basada en hora de creación cuando Windows la permite.");
            Publish(
                "WARNING",
                "CONFIRMED",
                "PROC-WMI-UNAVAILABLE",
                $"No se pudo suscribir a Win32_ProcessStartTrace: {ex.GetType().Name}: {ex.Message}. Se activa captura alternativa por inventario; puede perder procesos que aparezcan y terminen entre sondeos.",
                subcategory: "Disponibilidad de fuente",
                nature: "diagnostics");
            Publish(
                "INFO",
                "CONFIRMED",
                "PROC-SNAPSHOT-READY",
                "Inventario de procesos cada 1 segundo. Toolhelp32 aporta PID padre; Process.StartTime permite distinguir reutilización de PID cuando Windows expone ese dato. Los procesos de vida inferior al intervalo pueden no aparecer.",
                subcategory: "Disponibilidad de fuente",
                nature: "diagnostics");
            var snapshotCaptureStartedAt = DateTimeOffset.UtcNow;
            _pollingWorker = Task.Run(
                () => MonitorProcessSnapshotsAsync(snapshotCaptureStartedAt, _workerShutdown!.Token),
                CancellationToken.None);
        }
    }

    private void EtwProcessObserved(EtwProcessTraceEvent item)
    {
        if (item.ProcessId <= 4)
            return;

        if (!item.IsStart)
        {
            if (!string.IsNullOrWhiteSpace(item.ProcessName))
                RecordProcessStop(item.ProcessName, item.ParentProcessId);
            return;
        }

        var processName = string.IsNullOrWhiteSpace(item.ProcessName)
            ? $"PID-{item.ProcessId}"
            : item.ProcessName;
        var token = _workerShutdown?.Token ?? CancellationToken.None;
        _ = Task.Run(
            () => InspectProcessStart(
                processName,
                item.ProcessId,
                item.ParentProcessId,
                token,
                item.ImagePath,
                item.Identity,
                item.SessionId,
                item.TimestampUtc,
                "ETW · Microsoft-Windows-Kernel-Process",
                ReadVerifiedParentProcessName(item.ParentProcessId, item.TimestampUtc),
                timestampQuality: DetectionTimestampQuality.NativeEventTimestamp),
            token);
    }

    private void EtwProcessHealthChanged(EtwProcessTraceHealth health)
    {
        var newLosses = Math.Max(0, health.EventsLost) + Math.Max(0, health.KernelLostNotifications);
        var newDrops = health.QueueDrops;
        if (newLosses <= _lastEtwReportedLosses && newDrops <= _lastEtwReportedQueueDrops)
            return;

        _lastEtwReportedLosses = Math.Max(_lastEtwReportedLosses, newLosses);
        _lastEtwReportedQueueDrops = Math.Max(_lastEtwReportedQueueDrops, newDrops);
        SetState(DetectionModuleState.Degraded,
            $"ETW sigue capturando, pero comunicó pérdidas: eventos/buffers={health.EventsLost}, avisos kernel={health.KernelLostNotifications}, cola/normalización={health.QueueDrops}.");

        Publish(
            "WARNING",
            "CONFIRMED",
            $"PROC-ETW-LOSS-{_lastEtwReportedLosses}-{_lastEtwReportedQueueDrops}",
            $"La captura ETW ha comunicado pérdidas o descartes. Eventos/buffers perdidos={health.EventsLost}; notificaciones kernel de pérdida={health.KernelLostNotifications}; registros descartados por cola o normalización={health.QueueDrops}.",
            subcategory: "Integridad de captura",
            nature: "diagnostics",
            cumulativeDroppedEvents: checked(_lastEtwReportedLosses + _lastEtwReportedQueueDrops),
            captureGapDetail: $"ETW notificó pérdidas acumuladas: eventos/buffers={health.EventsLost}; notificaciones kernel={health.KernelLostNotifications}; cola/normalización={health.QueueDrops}.",
            captureGapAtUtc: DateTimeOffset.UtcNow);
    }

    private void EtwProcessCaptureFaulted(string detail)
    {
        SetState(DetectionModuleState.Degraded, $"La sesión ETW dejó de consumir eventos: {detail}");
        Publish(
            "ERROR",
            "CONFIRMED",
            "PROC-ETW-STOPPED",
            $"La captura ETW de procesos se detuvo inesperadamente: {detail}. No se marcará como activa.",
            subcategory: "Disponibilidad de fuente",
            nature: "diagnostics");

        if (_workerShutdown?.IsCancellationRequested == true ||
            Interlocked.CompareExchange(ref _lateWmiFallbackStarted, 1, 0) != 0)
            return;

        _ = Task.Run(async () =>
        {
            var sensor = _etwSensor;
            if (sensor is not null)
            {
                sensor.ProcessObserved -= EtwProcessObserved;
                sensor.HealthChanged -= EtwProcessHealthChanged;
                sensor.CaptureFaulted -= EtwProcessCaptureFaulted;
                await sensor.StopAsync().ConfigureAwait(false);
            }

            if (_workerShutdown?.IsCancellationRequested != true &&
                _startWatcher is null &&
                _pollingWorker is null)
            {
                Publish(
                    "WARNING",
                    "CONFIRMED",
                    "PROC-ETW-FALLBACK",
                    "Se cambia a WMI porque la sesión ETW dejó de consumir eventos.",
                    subcategory: "Disponibilidad de fuente",
                    nature: "diagnostics");
                StartWmiCapture();
            }
        });
    }

    private async Task MonitorProcessSnapshotsAsync(
        DateTimeOffset captureStartedAtUtc,
        CancellationToken cancellationToken)
    {
        var baselineEstablished = false;
        var parentAttributionWarningReported = false;

        try
        {
            while (!cancellationToken.IsCancellationRequested)
            {
                var batch = ProcessSnapshotCollector.Capture();
                if (!batch.ParentProcessIdsAvailable && !parentAttributionWarningReported)
                {
                    parentAttributionWarningReported = true;
                    Publish(
                        "WARNING",
                        "CONFIRMED",
                        "PROC-SNAPSHOT-PARENT-UNAVAILABLE",
                        $"Toolhelp32 no pudo recuperar los PID padre: {batch.ParentProcessIdsDetail}. Los procesos seguirán inventariándose, pero no se atribuirá su árbol de origen.",
                        subcategory: "Calidad de atribución",
                        nature: "diagnostics");
                }

                var current = new Dictionary<int, ProcessSnapshotEntry>(batch.Processes.Count);
                foreach (var item in batch.Processes)
                {
                    current[item.ProcessId] = item;
                    if (!baselineEstablished &&
                        (!item.StartTimeUtc.HasValue || item.StartTimeUtc.Value < captureStartedAtUtc))
                        continue;

                    var hadPreviousInstance = _fallbackProcesses.TryGetValue(item.ProcessId, out var previous);
                    if (hadPreviousInstance && previous!.SameInstanceAs(item))
                        continue;

                    // A PID that remains present but has a different creation time
                    // represents a new process instance, not the old process.
                    var pidReused = hadPreviousInstance;
                    var sourceTimestamp = item.StartTimeUtc ?? batch.CapturedAtUtc;
                    var executablePath = ProcessSnapshotCollector.TryReadImagePath(item);
                    var parentName = item.StartTimeUtc.HasValue
                        ? ReadVerifiedParentProcessName(item.ParentProcessId, item.StartTimeUtc.Value)
                        : string.Empty;
                    var token = cancellationToken;

                    _ = Task.Run(
                        () => InspectProcessStart(
                            item.ProcessName + ".exe",
                            item.ProcessId,
                            item.ParentProcessId,
                            token,
                            executablePath,
                            sessionId: item.SessionId,
                            sourceTimestampUtc: sourceTimestamp,
                            observationSource: "Process snapshot polling · Toolhelp32 + Process API",
                            observedParentName: parentName,
                            observedSnapshotIdentity: item.Identity.StableKey,
                            pidReused: pidReused,
                            timestampQuality: item.StartTimeUtc.HasValue
                                ? DetectionTimestampQuality.VerifiedProcessStartTime
                                : DetectionTimestampQuality.SnapshotObservation),
                        token);
                }

                _fallbackProcesses.Clear();
                foreach (var item in current)
                    _fallbackProcesses[item.Key] = item.Value;

                baselineEstablished = true;
                await Task.Delay(TimeSpan.FromSeconds(1), cancellationToken).ConfigureAwait(false);
            }
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
        }
        catch (Exception ex)
        {
            SetState(DetectionModuleState.Degraded, ex.Message);
            Publish(
                "ERROR",
                "CONFIRMED",
                "PROC-FALLBACK-FAILED",
                $"El inventario alternativo de procesos ha fallado: {ex.GetType().Name}: {ex.Message}",
                subcategory: "Disponibilidad de fuente",
                nature: "diagnostics");
        }
    }

    private void ProcessStarted(object sender, EventArrivedEventArgs args)
    {
        var instance = args.NewEvent;
        var processName = ReadString(instance, "ProcessName");
        var pid = ReadInt(instance, "ProcessID");
        var parentPid = ReadInt(instance, "ParentProcessID");
        if (pid <= 4 || string.IsNullOrWhiteSpace(processName))
            return;

        var token = _workerShutdown?.Token ?? CancellationToken.None;
        _ = Task.Run(() => InspectProcessStart(processName, pid, parentPid, token), token);
    }

    private void ProcessStopped(object sender, EventArrivedEventArgs args)
    {
        var processName = ReadString(args.NewEvent, "ProcessName");
        if (string.IsNullOrWhiteSpace(processName))
            return;

        RecordProcessStop(processName, ReadInt(args.NewEvent, "ParentProcessID"));
    }

    private void RecordProcessStop(string processName, int parentProcessId)
    {
        if (parentProcessId <= 0)
            return;

        var key = BuildProcessLineageKey(processName, parentProcessId);
        var now = DateTimeOffset.UtcNow;
        var stops = _recentStops.GetOrAdd(key, _ => new ConcurrentQueue<DateTimeOffset>());
        stops.Enqueue(now);
        TrimQueue(stops, now);
    }

    private void InspectProcessStart(
        string processName,
        int pid,
        int parentPid,
        CancellationToken cancellationToken,
        string observedExecutablePath = "",
        ProcessInstanceIdentity processIdentity = default,
        int sessionId = -1,
        DateTimeOffset? sourceTimestampUtc = null,
        string observationSource = "WMI · Win32_ProcessStartTrace",
        string observedParentName = "",
        string observedSnapshotIdentity = "",
        bool pidReused = false,
        DetectionTimestampQuality timestampQuality = DetectionTimestampQuality.CaptureTimeFallback)
    {
        if (cancellationToken.IsCancellationRequested)
            return;

        try
        {
            var isEtwObservation = observationSource.StartsWith("ETW", StringComparison.Ordinal);
            var isSnapshotObservation = !string.IsNullOrWhiteSpace(observedSnapshotIdentity);
            var executablePath = !string.IsNullOrWhiteSpace(observedExecutablePath) &&
                                 Path.IsPathFullyQualified(observedExecutablePath) &&
                                 (observedExecutablePath.Length >= 3 && observedExecutablePath[1] == ':' ||
                                  observedExecutablePath.StartsWith(@"\\", StringComparison.Ordinal))
                ? observedExecutablePath
                : isEtwObservation || isSnapshotObservation ? string.Empty : ReadExecutablePath(pid);
            var parentName = isEtwObservation || isSnapshotObservation
                ? observedParentName
                : ReadProcessName(parentPid);
            var parentLower = parentName.ToLowerInvariant();
            var launchedByService = ServiceParents.Contains(parentLower, StringComparer.OrdinalIgnoreCase);
            var launchedByTask = TaskParents.Contains(parentLower, StringComparer.OrdinalIgnoreCase);
            var unusualPath = IsUnusualExecutionPath(executablePath);
            var systemNameSpoof = WindowsImageNames.Contains(processName) &&
                                  !string.IsNullOrWhiteSpace(executablePath) &&
                                  !IsTrustedWindowsLocation(executablePath);

            var restartCount = (_usingEtw || (_startWatcher is not null && _stopWatcher is not null)) &&
                               (launchedByService || launchedByTask)
                ? RegisterStart(processName, parentPid)
                : 0;
            var restartLoop = restartCount >= 5;
            if (!launchedByService && !launchedByTask && !unusualPath && !systemNameSpoof && !restartLoop)
                return;

            var severity = systemNameSpoof || unusualPath || restartLoop ? "WARNING" : "INFO";
            var confidence = systemNameSpoof ? "SUSPICIOUS" :
                unusualPath || restartLoop ? "PROBABLE" : "CONFIRMED";
            var details = new List<string>
            {
                $"process={processName}",
                $"pid={pid}",
                $"parentPid={parentPid}",
                $"parent={(string.IsNullOrWhiteSpace(parentName) ? "N/D" : parentName)}",
                $"path={(string.IsNullOrWhiteSpace(executablePath) ? "N/D" : executablePath)}"
            };

            if (processIdentity.ProcessId > 0)
                details.Add($"processIdentity={processIdentity.StableKey}");
            if (sessionId >= 0)
                details.Add($"sessionId={sessionId}");
            if (isEtwObservation || isSnapshotObservation)
                details.Add(string.IsNullOrWhiteSpace(observedParentName)
                    ? "parentAttribution=not resolved; no current PID guess"
                    : isEtwObservation
                        ? "parentAttribution=process start time checked against ETW event timestamp"
                        : "parentAttribution=process start time checked against snapshot-derived start time");
            if (isSnapshotObservation)
                details.Add($"processSnapshotIdentity={observedSnapshotIdentity}");
            if (pidReused)
                details.Add("pidReused=true");

            if (systemNameSpoof)
                details.Add("reason=nombre de componente Windows ejecutado fuera de una ubicación de Windows");
            if (unusualPath)
                details.Add("reason=ejecutable iniciado desde una ubicación temporal o de descarga");
            if (launchedByService)
                details.Add("origin=servicio de Windows");
            if (launchedByTask)
                details.Add("origin=host de tareas programadas");
            if (restartLoop)
                details.Add($"restartWindow= {restartCount} in 120 seconds");

            if (!string.IsNullOrWhiteSpace(executablePath) && File.Exists(executablePath))
            {
                try
                {
                    var hash = WindowsFileIntegrity.ComputeSha256(executablePath);
                    var signature = WindowsFileIntegrity.VerifyAuthenticode(executablePath);
                    details.Add($"sha256={hash}");
                    details.Add($"authenticode={signature.Status}");
                    details.Add($"publisher={signature.Publisher}");
                }
                catch (IOException ex)
                {
                    details.Add($"integrity=unavailable ({ex.GetType().Name})");
                }
                catch (UnauthorizedAccessException)
                {
                    details.Add("integrity=unavailable (access denied)");
                }
            }

            Publish(
                severity,
                confidence,
                $"PROC-START-{pid}-{DateTime.UtcNow.Ticks}",
                string.Join(" · ", details),
                "PROCESS",
                systemNameSpoof ? "Possible Windows image impersonation" :
                    unusualPath ? "Unusual executable location" :
                    restartLoop ? "Repeated process restarts" :
                    launchedByTask ? "Scheduled-task process launch" : "Service process launch",
                observationSource,
                observationSource.StartsWith("ETW", StringComparison.Ordinal)
                    ? "La hora procede del evento ETW del kernel. El identificador de proceso combina PID y clave única del objeto de proceso cuando Windows la proporciona; el hash y Authenticode requieren que el archivo siga disponible."
                    : _startWatcher is null
                        ? "Inventario cada 2 segundos; se pueden perder procesos de vida corta, no se recupera el PID padre y no se infieren reinicios repetidos sin trazas de parada fiables."
                        : "La ruta, el hash y Authenticode requieren acceso al archivo; el recuento de reinicios se limita al mismo nombre y PID padre.",
                "activity",
                sourceTimestampUtc,
                processIdentity: processIdentity.HasKernelIdentity
                    ? processIdentity.StableKey
                    : isSnapshotObservation &&
                      !observedSnapshotIdentity.EndsWith("|START_UTC:UNAVAILABLE", StringComparison.Ordinal)
                        ? observedSnapshotIdentity
                        : null,
                timestampQuality: timestampQuality);
        }
        catch (ManagementException ex)
        {
            Publish(
                "WARNING",
                "CONFIRMED",
                $"PROC-INSPECT-{pid}",
                $"No se pudo inspeccionar el proceso {processName} ({pid}): {ex.Message}",
                subcategory: "Inspección de proceso",
                nature: "diagnostics");
        }
        catch (InvalidOperationException)
        {
            // El proceso puede terminar entre el evento WMI y la inspección.
        }
        catch (System.ComponentModel.Win32Exception)
        {
            // Windows puede denegar acceso a la imagen de procesos protegidos.
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
        {
            Publish(
                "WARNING",
                "CONFIRMED",
                $"PROC-INSPECT-{pid}",
                $"No se pudo completar la inspección de {processName} ({pid}): {ex.GetType().Name}: {ex.Message}",
                subcategory: "Inspección de proceso",
                nature: "diagnostics");
        }
    }

    private static string ReadExecutablePath(int processId)
    {
        try
        {
            var scope = new ManagementScope(@"\\.\root\CIMV2");
            using var searcher = new ManagementObjectSearcher(
                scope,
                new ObjectQuery($"SELECT ExecutablePath FROM Win32_Process WHERE ProcessId = {processId}"));
            using var results = searcher.Get();
            foreach (ManagementObject item in results)
            {
                using (item)
                {
                    var path = Convert.ToString(item["ExecutablePath"]);
                    if (!string.IsNullOrWhiteSpace(path))
                        return path;
                }
            }
        }
        catch (Exception ex) when (ex is ManagementException or UnauthorizedAccessException or System.Runtime.InteropServices.COMException)
        {
            // Access to WMI can be restricted; try the process handle API instead.
        }

        try
        {
            using var process = Process.GetProcessById(processId);
            return process.MainModule?.FileName ?? string.Empty;
        }
        catch (Exception ex) when (ex is ArgumentException or InvalidOperationException or System.ComponentModel.Win32Exception or NotSupportedException)
        {
            return string.Empty;
        }
    }

    private static string ReadProcessName(int processId)
    {
        if (processId <= 0)
            return string.Empty;

        try
        {
            using var process = Process.GetProcessById(processId);
            return process.ProcessName;
        }
        catch (ArgumentException)
        {
            return string.Empty;
        }
        catch (InvalidOperationException)
        {
            return string.Empty;
        }
        catch (System.ComponentModel.Win32Exception)
        {
            return string.Empty;
        }
    }

    private static string ReadVerifiedParentProcessName(
        int parentProcessId,
        DateTimeOffset childStartTimestampUtc)
    {
        if (parentProcessId <= 0)
            return string.Empty;

        try
        {
            using var parent = Process.GetProcessById(parentProcessId);
            var parentStartUtc = parent.StartTime.ToUniversalTime();
            // A PID may have been reused between the ETW event and this lookup.
            // Reject a process whose own start time is later than the child event.
            if (parentStartUtc > childStartTimestampUtc.UtcDateTime.AddSeconds(1))
                return string.Empty;

            return parent.ProcessName;
        }
        catch (Exception ex) when (ex is ArgumentException or InvalidOperationException or
                                   System.ComponentModel.Win32Exception or NotSupportedException or
                                   System.Security.SecurityException or IOException)
        {
            return string.Empty;
        }
    }

    private static bool IsUnusualExecutionPath(string path)
    {
        if (string.IsNullOrWhiteSpace(path))
            return false;

        var candidate = Path.GetFullPath(path);
        var temp = Path.GetFullPath(Path.GetTempPath());
        var userProfile = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        var downloads = Path.Combine(userProfile, "Downloads");
        var desktop = Path.Combine(userProfile, "Desktop");
        var publicDownloads = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.CommonDocuments),
            "Downloads");

        return IsWithin(candidate, temp) ||
               IsWithin(candidate, downloads) ||
               IsWithin(candidate, desktop) ||
               (!string.IsNullOrWhiteSpace(publicDownloads) && IsWithin(candidate, publicDownloads));
    }

    private static bool IsTrustedWindowsLocation(string path)
    {
        if (string.IsNullOrWhiteSpace(path))
            return false;

        var windows = Environment.GetFolderPath(Environment.SpecialFolder.Windows);
        return IsWithin(path, Path.Combine(windows, "System32")) ||
               IsWithin(path, Path.Combine(windows, "SysWOW64")) ||
               IsWithin(path, Path.Combine(windows, "WinSxS"));
    }

    private static bool IsWithin(string candidate, string parent)
    {
        if (string.IsNullOrWhiteSpace(candidate) || string.IsNullOrWhiteSpace(parent))
            return false;

        var normalizedParent = Path.GetFullPath(parent)
            .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar) +
            Path.DirectorySeparatorChar;
        var normalizedCandidate = Path.GetFullPath(candidate);
        return normalizedCandidate.StartsWith(normalizedParent, StringComparison.OrdinalIgnoreCase);
    }

    private int RegisterStart(string processName, int parentProcessId)
    {
        if (parentProcessId <= 0)
            return 0;

        var key = BuildProcessLineageKey(processName, parentProcessId);
        var now = DateTimeOffset.UtcNow;
        if (!_recentStops.TryGetValue(key, out var stops))
            return 0;

        TrimQueue(stops, now);
        if (!stops.TryDequeue(out _))
            return 0;

        var restarts = _restartSequences.GetOrAdd(key, _ => new ConcurrentQueue<DateTimeOffset>());
        restarts.Enqueue(now);
        TrimQueue(restarts, now);
        return restarts.Count;
    }

    private static string BuildProcessLineageKey(string processName, int parentProcessId) =>
        $"{Path.GetFileNameWithoutExtension(processName)}|PARENT:{parentProcessId}";

    private static void TrimQueue(ConcurrentQueue<DateTimeOffset> queue, DateTimeOffset now)
    {
        while (queue.TryPeek(out var oldest) && now - oldest > TimeSpan.FromMinutes(2))
            queue.TryDequeue(out _);
    }

    private static string ReadString(ManagementBaseObject instance, string property)
    {
        try
        {
            return Convert.ToString(instance[property]) ?? string.Empty;
        }
        catch (ManagementException)
        {
            return string.Empty;
        }
    }

    private static int ReadInt(ManagementBaseObject instance, string property)
    {
        try
        {
            return Convert.ToInt32(instance[property], System.Globalization.CultureInfo.InvariantCulture);
        }
        catch (Exception ex) when (ex is ManagementException or FormatException or InvalidCastException)
        {
            return 0;
        }
    }

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        _workerShutdown?.Cancel();

        if (_etwSensor is not null)
        {
            _etwSensor.ProcessObserved -= EtwProcessObserved;
            _etwSensor.HealthChanged -= EtwProcessHealthChanged;
            _etwSensor.CaptureFaulted -= EtwProcessCaptureFaulted;
            await _etwSensor.DisposeAsync().ConfigureAwait(false);
            _etwSensor = null;
        }
        _usingEtw = false;

        if (_pollingWorker is not null)
        {
            try
            {
                await _pollingWorker.WaitAsync(TimeSpan.FromSeconds(4), cancellationToken).ConfigureAwait(false);
            }
            catch (OperationCanceledException)
            {
            }
            catch (TimeoutException)
            {
                SetState(DetectionModuleState.Degraded, "El inventario alternativo de procesos no se detuvo dentro del límite.");
            }
            _pollingWorker = null;
        }
        if (_startWatcher is not null)
        {
            _startWatcher.EventArrived -= ProcessStarted;
            _startWatcher.Stop();
            _startWatcher.Dispose();
            _startWatcher = null;
        }

        if (_stopWatcher is not null)
        {
            _stopWatcher.EventArrived -= ProcessStopped;
            _stopWatcher.Stop();
            _stopWatcher.Dispose();
            _stopWatcher = null;
        }

        _workerShutdown?.Dispose();
        _workerShutdown = null;
    }
}