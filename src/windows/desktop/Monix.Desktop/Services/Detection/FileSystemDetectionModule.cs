using System.Collections.Concurrent;
using System.IO;

namespace Monix.Desktop.Services.Detection;

public sealed class FileSystemDetectionModule : DetectionModuleBase
{
    private static readonly HashSet<string> IntegrityExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".exe", ".dll", ".sys", ".ocx"
    };

    private readonly List<FileSystemWatcher> _watchers = new();
    private readonly object _watcherSync = new();
    private readonly ConcurrentDictionary<FileSystemWatcher, FileSystemWatchRoot> _watcherRoots = new();
    private readonly ConcurrentDictionary<FileSystemWatcher, byte> _recoveringWatchers = new();
    private readonly ConcurrentDictionary<FileSystemWatcher, Task> _watcherRecoveryTasks = new();
    private int _expectedWatcherCount;
    private readonly ConcurrentDictionary<string, long> _recentNotifications =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly BackupDeletionBurstDetector _backupDeletionBurstDetector = new();
    private readonly string _monixDataDirectory;
    private readonly string[] _monixRuntimeWriteDirectories = new[] { "telemetry", "logs", "cache", "temp" }
        .Select(name => Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, name)))
        .ToArray();
    private CancellationTokenSource? _shutdown;
    private UsnJournalSensor? _usnSensor;

    public FileSystemDetectionModule()
        : base(new DetectionModuleDescriptor(
            "FILESYSTEM",
            "File System and Storage Detection",
            "FILESYS",
            "File and directory activity",
            "activity",
            "Windows ReadDirectoryChangesW · FileSystemWatcher + NTFS USN Journal",
            "Vigilancia segmentada con FileSystemWatcher y lectura suplementaria del USN Journal por volumen cuando Windows concede acceso. No incluye cachés, árboles de juegos/build ni AppData Local completo. Ninguna de estas fuentes atribuye por sí sola PID o usuario responsable; USN tampoco garantiza rutas completas.",
            ["MONITOR", "DETECT", "INTEGRITY"]))
    {
        _monixDataDirectory = Path.GetFullPath(Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "North Assembly",
            "Monix"));
    }

    protected override async Task OnStartAsync(CancellationToken cancellationToken)
    {
        _shutdown = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        var roots = BuildWatchRoots();
        _expectedWatcherCount = roots.Count;
        var failedRoots = 0;

        foreach (var root in roots)
        {
            cancellationToken.ThrowIfCancellationRequested();
            FileSystemWatcher? watcher = null;
            try
            {
                watcher = CreateWatcher(root);
                _watcherRoots[watcher] = root;
                lock (_watcherSync)
                    _watchers.Add(watcher);
                watcher.EnableRaisingEvents = true;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException)
            {
                failedRoots++;
                if (watcher is not null)
                {
                    _watcherRoots.TryRemove(watcher, out _);
                    lock (_watcherSync)
                        _watchers.Remove(watcher);
                    watcher.Dispose();
                }

                Publish(
                    "WARNING",
                    "CONFIRMED",
                    $"FILESYS-ROOT-{SanitizeId(root.Path)}",
                    $"No se pudo vigilar {root.Path}: {ex.GetType().Name}: {ex.Message}",
                    subcategory: "Disponibilidad de ruta",
                    nature: "diagnostics");
            }
        }

        var activeWatchers = GetWatchers();
        if (activeWatchers.Length == 0)
            throw new InvalidOperationException("No se ha podido iniciar ningún observador en las ubicaciones seleccionadas.");

        var checkpointPath = Path.Combine(_monixDataDirectory, "Detection", "usn-journal-checkpoints.json");
        _usnSensor = new UsnJournalSensor(
            checkpointPath,
            OnUsnRecord,
            OnUsnHealthChanged);

        var usnResult = await _usnSensor.StartAsync(cancellationToken).ConfigureAwait(false);
        var usnCoverageMissing = usnResult.Volumes.Count == 0 || usnResult.UnavailableVolumes > 0;
        var unavailableSources = failedRoots + usnResult.UnavailableVolumes + (usnResult.Volumes.Count == 0 ? 1 : 0);
        var recursiveCount = roots.Count(item => item.IncludeSubdirectories);

        SetState(
            unavailableSources == 0 ? DetectionModuleState.Active : DetectionModuleState.Degraded,
            $"FSW={activeWatchers.Length}/{roots.Count}; USN={usnResult.ActiveVolumes} activos, {usnResult.UnavailableVolumes} no disponibles; cobertura USN ausente={usnCoverageMissing}.");

        Publish(
            unavailableSources == 0 ? "INFO" : "WARNING",
            "CONFIRMED",
            "FILESYS-READY",
            $"[WATCHERS={activeWatchers.Length}] [RECURSIVE={recursiveCount}] [FAILED_ROOTS={failedRoots}] [USN_ACTIVE_VOLUMES={usnResult.ActiveVolumes}] [USN_UNAVAILABLE_VOLUMES={usnResult.UnavailableVolumes}] [WATCHED_PATHS={string.Join("; ", activeWatchers.Select(item => item.Path))}] FileSystemWatcher y USN Journal inicializados. La cobertura continúa siendo segmentada; USN no atribuye PID ni usuario.",
            subcategory: "Disponibilidad de fuente",
            nature: "diagnostics");

        foreach (var volume in usnResult.Volumes)
        {
            Publish(
                volume.Available ? "INFO" : "WARNING",
                "CONFIRMED",
                $"FILESYS-USN-{SanitizeId(volume.Volume)}",
                $"[VOLUME={volume.Volume}] [JOURNAL_ID={volume.JournalId?.ToString() ?? "N/D"}] [NEXT_USN={volume.NextUsn?.ToString() ?? "N/D"}] {volume.Detail}",
                subcategory: "Estado USN Journal",
                source: "NTFS USN Journal · FSCTL_QUERY_USN_JOURNAL",
                requirements: "Acceso de lectura al volumen; el diario no se crea ni modifica automáticamente.",
                nature: "diagnostics");
        }
    }

    private void OnUsnRecord(UsnJournalSensorEvent record)
    {
        var reason = record.Reason.ToString();
        var message =
            $"[VOLUME={record.Volume}] [USN={record.Usn}] " +
            $"[FILE_REFERENCE={record.FileReference}] [PARENT_REFERENCE={record.ParentFileReference}] " +
            $"[FILE_NAME={record.FileName}] [REASON=0x{(uint)record.Reason:X8}:{reason}] " +
            $"[ATTRIBUTES=0x{record.FileAttributes:X8}] " +
            $"El Journal NTFS registró {record.EventKind}: «{record.FileName}» en {record.Volume}. " +
            "La fuente no proporciona PID, usuario responsable ni ruta completa.";
        Publish(
            "INFO",
            "CONFIRMED",
            $"USN-{record.EventKind}",
            message,
            category: "FILESYS",
            subcategory: "Actividad NTFS",
            source: "NTFS USN Journal · FSCTL_READ_USN_JOURNAL",
            requirements: "Registro de cambio NTFS; sin atribución de proceso o usuario.",
            nature: "activity",
            timestamp: record.TimestampUtc,
            timestampQuality: record.TimestampUtc.HasValue
                ? DetectionTimestampQuality.NativeEventTimestamp
                : DetectionTimestampQuality.CaptureTimeFallback);
    }

    private void OnUsnHealthChanged(string volume, string detail)
    {
        var isCaptureGap = detail.StartsWith("[CAPTURE_GAP] ", StringComparison.Ordinal);
        var readableDetail = isCaptureGap ? detail["[CAPTURE_GAP] ".Length..] : detail;
        var dropped = _usnSensor?.DroppedEvents;
        SetState(DetectionModuleState.Degraded, $"USN {volume}: {readableDetail}");
        Publish(
            "WARNING",
            "CONFIRMED",
            $"FILESYS-USN-HEALTH-{SanitizeId(volume)}",
            $"[VOLUME={volume}] [SOURCE=USN_JOURNAL] [CAPTURE_HEALTH=DEGRADED] {readableDetail}",
            subcategory: "Disponibilidad y continuidad de captura",
            source: "NTFS USN Journal",
            requirements: "Acceso de lectura al Journal NTFS y checkpoints persistentes.",
            nature: "diagnostics",
            cumulativeDroppedEvents: dropped > 0 ? dropped : null,
            captureGapDetail: isCaptureGap ? $"USN Journal ({volume}): {readableDetail}" : null,
            captureGapAtUtc: isCaptureGap ? DateTimeOffset.UtcNow : null);
    }

    private FileSystemWatcher CreateWatcher(FileSystemWatchRoot root)
    {
        var watcher = new FileSystemWatcher(root.Path)
        {
            IncludeSubdirectories = root.IncludeSubdirectories,
            Filter = "*",
            NotifyFilter = NotifyFilters.FileName |
                           NotifyFilters.DirectoryName |
                           NotifyFilters.LastWrite,
            InternalBufferSize = 64 * 1024,
            EnableRaisingEvents = false
        };

        watcher.Created += FileCreated;
        watcher.Changed += FileChanged;
        watcher.Deleted += FileDeleted;
        watcher.Renamed += FileRenamed;
        watcher.Error += WatcherError;
        return watcher;
    }

    private FileSystemWatcher[] GetWatchers()
    {
        lock (_watcherSync)
            return _watchers.ToArray();
    }

    private void DisposeWatcher(FileSystemWatcher watcher)
    {
        try
        {
            watcher.EnableRaisingEvents = false;
        }
        catch (ObjectDisposedException)
        {
        }

        watcher.Created -= FileCreated;
        watcher.Changed -= FileChanged;
        watcher.Deleted -= FileDeleted;
        watcher.Renamed -= FileRenamed;
        watcher.Error -= WatcherError;
        watcher.Dispose();
    }

    private static IReadOnlyList<FileSystemWatchRoot> BuildWatchRoots()
    {
        var roots = new Dictionary<string, FileSystemWatchRoot>(StringComparer.OrdinalIgnoreCase);
        var drives = DriveInfo.GetDrives()
            .Where(drive => drive.DriveType == DriveType.Fixed)
            .ToArray();
        var systemRoot = Path.GetPathRoot(Environment.SystemDirectory) ?? @"C:\\";

        void Add(string path, bool recursive)
        {
            if (string.IsNullOrWhiteSpace(path))
                return;

            try
            {
                var fullPath = Path.GetFullPath(path);
                var pathRoot = Path.GetPathRoot(fullPath) ?? string.Empty;
                if (fullPath.Length > pathRoot.Length)
                    fullPath = fullPath.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
                if (!Directory.Exists(fullPath))
                    return;

                if (roots.TryGetValue(fullPath, out var existing))
                {
                    if (recursive && !existing.IncludeSubdirectories)
                        roots[fullPath] = existing with { IncludeSubdirectories = true };
                    return;
                }

                roots[fullPath] = new FileSystemWatchRoot(fullPath, recursive);
            }
            catch (Exception ex) when (ex is ArgumentException or IOException or UnauthorizedAccessException)
            {
            }
        }

        static bool IsNoisyTopLevel(string name)
        {
            var value = name.Trim();
            return value.Equals("$Recycle.Bin", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("System Volume Information", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("SteamLibrary", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("Riot Games", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("XboxGames", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("Games", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("Medal", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("temp", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("tmp", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("logs", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals(".git", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("node_modules", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("build", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("build-debug", StringComparison.OrdinalIgnoreCase) ||
                   value.Contains("temp", StringComparison.OrdinalIgnoreCase) ||
                   value.Contains("cache", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("Archivos de programa", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("Documents and Settings", StringComparison.OrdinalIgnoreCase) ||
                   value.Equals("PerfLogs", StringComparison.OrdinalIgnoreCase);
        }

        foreach (var drive in drives)
        {
            try
            {
                if (!drive.IsReady)
                    continue;

                var driveRoot = drive.RootDirectory.FullName;
                Add(driveRoot, recursive: false);

                if (driveRoot.Equals(systemRoot, StringComparison.OrdinalIgnoreCase))
                {
                    var usersRoot = Path.Combine(driveRoot, "Users");
                    if (Directory.Exists(usersRoot))
                    {
                        foreach (var profile in Directory.GetDirectories(usersRoot))
                        {
                            var profileName = Path.GetFileName(profile);
                            if (profileName.Equals("Public", StringComparison.OrdinalIgnoreCase) ||
                                profileName.Equals("Default", StringComparison.OrdinalIgnoreCase) ||
                                profileName.Equals("Default User", StringComparison.OrdinalIgnoreCase))
                                continue;

                            foreach (var folder in new[]
                            {
                                "Desktop", "Documents", "Downloads", "Pictures", "Videos", "Music", "OneDrive"
                            })
                            {
                                Add(Path.Combine(profile, folder), recursive: true);
                            }

                            Add(
                                Path.Combine(profile, "AppData", "Roaming", "Microsoft", "Windows",
                                    "Start Menu", "Programs", "Startup"),
                                recursive: true);
                        }
                    }

                    Add(Path.Combine(driveRoot, "Windows", "System32", "drivers"), recursive: true);
                    Add(Path.Combine(driveRoot, "Windows", "System32", "spool", "drivers"), recursive: true);
                    Add(
                        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
                            "Microsoft", "Windows", "Start Menu", "Programs", "Startup"),
                        recursive: true);

                    foreach (var directory in Directory.GetDirectories(driveRoot))
                    {
                        var name = Path.GetFileName(directory);
                        if (name.Equals("Windows", StringComparison.OrdinalIgnoreCase) ||
                            name.Equals("Users", StringComparison.OrdinalIgnoreCase) ||
                            name.Equals("Program Files", StringComparison.OrdinalIgnoreCase) ||
                            name.Equals("Program Files (x86)", StringComparison.OrdinalIgnoreCase) ||
                            name.Equals("ProgramData", StringComparison.OrdinalIgnoreCase) ||
                            IsNoisyTopLevel(name))
                            continue;

                        Add(directory, recursive: true);
                    }

                    continue;
                }

                foreach (var directory in Directory.GetDirectories(driveRoot))
                {
                    var name = Path.GetFileName(directory);
                    if (IsNoisyTopLevel(name))
                        continue;

                    // Do not recursively watch Monix's own source/build tree.
                    if (name.Equals("North Assembly", StringComparison.OrdinalIgnoreCase))
                    {
                        foreach (var child in Directory.GetDirectories(directory))
                        {
                            if (Path.GetFileName(child).Equals("Monix", StringComparison.OrdinalIgnoreCase))
                                continue;
                            if (!IsNoisyTopLevel(Path.GetFileName(child)))
                                Add(child, recursive: true);
                        }

                        continue;
                    }

                    Add(directory, recursive: true);
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException)
            {
            }
        }

        return roots.Values
            .OrderBy(item => item.Path, StringComparer.OrdinalIgnoreCase)
            .ToArray();
    }

    private void FileCreated(object sender, FileSystemEventArgs args) =>
        HandleChange("CREATE", args.FullPath, "Creación");

    private void FileChanged(object sender, FileSystemEventArgs args)
    {
        // Child activity changes parent-directory timestamps; those are not separate file modifications.
        if (Directory.Exists(args.FullPath))
            return;

        HandleChange("CHANGE", args.FullPath, "Modificación");
    }

    private void FileDeleted(object sender, FileSystemEventArgs args) =>
        HandleChange("DELETE", args.FullPath, "Eliminación");

    private void FileRenamed(object sender, RenamedEventArgs args)
    {
        if (IsExcluded(args.FullPath) && IsExcluded(args.OldFullPath))
            return;

        if (IsDuplicate("RENAME", args.FullPath))
            return;

        Publish(
            "INFO",
            "CONFIRMED",
            "FILE-RENAME",
            $"[OPERATION=RENAME] [OLD={args.OldFullPath}] [NEW={args.FullPath}] [ACTOR=N/D] [PID=N/D]",
            "FILESYS",
            "Renombrado",
            "FileSystemWatcher",
            "La notificación no expone el proceso ni el usuario autor.",
            "activity");

        InspectExecutableAsync(args.FullPath, _shutdown?.Token ?? CancellationToken.None);
    }

    private void HandleChange(string operation, string path, string subcategory)
    {
        if (IsExcluded(path) ||
            (operation == "CHANGE" && IsLowValueChangePath(path)) ||
            IsDuplicate(operation, path))
        {
            return;
        }

        if (operation == "DELETE")
        {
            var burst = _backupDeletionBurstDetector.Observe(path, DateTimeOffset.UtcNow);
            if (burst is not null)
            {
                var samples = string.Join("; ", burst.SamplePaths);
                Publish(
                    "WARNING",
                    "CONFIRMED",
                    "BACKUP-MASS-DELETION",
                    $"[ROOT={burst.RootPath}] [DELETED_FILES={burst.DeletedFileCount}] [WINDOW_SECONDS={(burst.WindowEnd - burst.WindowStart).TotalSeconds:0.0}] [SAMPLE_PATHS={samples}]",
                    "BACKUP",
                    "Eliminación concentrada en repositorio de copias",
                    "FileSystemWatcher · BackupDeletionBurstDetector",
                    "Umbral: 12 archivos distintos en 30 segundos dentro de una carpeta de copia reconocida. Detecta actividad de borrado; no confirma que la copia haya quedado inutilizable ni identifica al proceso responsable.",
                    "integrity");
            }
        }

        var extension = Path.GetExtension(path);
        var isExecutable = IntegrityExtensions.Contains(extension);
        var severity = operation switch
        {
            "DELETE" when isExecutable => "WARNING",
            "CHANGE" when isExecutable => "WARNING",
            "CREATE" when isExecutable => "INFO",
            "DELETE" => "INFO",
            _ => "INFO"
        };
        var nature = isExecutable ? "integrity" : "activity";
        var id = operation switch
        {
            "CREATE" => "FILE-CREATE",
            "CHANGE" => "FILE-CHANGE",
            "DELETE" => "FILE-DELETE",
            _ => "FILE-EVENT"
        };

        Publish(
            severity,
            "CONFIRMED",
            id,
            $"[OPERATION={operation}] [PATH={path}] [EXTENSION={extension}] [ACTOR=N/D] [PID=N/D]",
            "FILESYS",
            isExecutable ? "Integridad de ejecutables" : subcategory,
            "FileSystemWatcher · ReadDirectoryChangesW",
            "Cobertura recursiva por unidad; no incluye atribución fiable del proceso ni del usuario.",
            nature);

        if (isExecutable && operation is "CREATE" or "CHANGE")
            InspectExecutableAsync(path, _shutdown?.Token ?? CancellationToken.None);
    }

    private void InspectExecutableAsync(string path, CancellationToken cancellationToken)
    {
        if (!IntegrityExtensions.Contains(Path.GetExtension(path)) || cancellationToken.IsCancellationRequested)
            return;

        _ = Task.Run(async () =>
        {
            for (var attempt = 0; attempt < 4 && !cancellationToken.IsCancellationRequested; attempt++)
            {
                await Task.Delay(TimeSpan.FromMilliseconds(700), cancellationToken).ConfigureAwait(false);
                try
                {
                    if (!File.Exists(path))
                        return;

                    var hash = WindowsFileIntegrity.ComputeSha256(path);
                    var signature = WindowsFileIntegrity.VerifyAuthenticode(path);
                    var signatureVerified = signature.Status == "VALID";
                    var catalogSignatureNotChecked =
                        signature.Status == "UNVERIFIED_NO_EMBEDDED_SIGNATURE_CATALOG_NOT_CHECKED";
                    Publish(
                        signatureVerified || catalogSignatureNotChecked ? "INFO" : "WARNING",
                        signatureVerified || catalogSignatureNotChecked ? "CONFIRMED" : "PROBABLE",
                        "FILE-INTEGRITY",
                        $"[PATH={path}] [SHA256={hash}] [AUTHENTICODE={signature.Status}] [PUBLISHER={signature.Publisher}]",
                        "FILESYS",
                        "Hash y firma Authenticode",
                        "SHA-256 · WinVerifyTrust",
                        "Requiere que el archivo siga accesible tras la operación.",
                        "integrity");
                    return;
                }
                catch (IOException) when (attempt < 3)
                {
                }
                catch (IOException ex)
                {
                    Publish(
                        "WARNING",
                        "CONFIRMED",
                        "FILE-INTEGRITY-IO",
                        $"No se pudo completar la lectura de integridad de {path}: {ex.Message}",
                        "FILESYS",
                        "Lectura de archivo",
                        "SHA-256 · FileStream",
                        "El archivo pudo moverse, bloquearse o desaparecer durante la comprobación.",
                        "diagnostics");
                    return;
                }
                catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
                {
                    return;
                }
                catch (UnauthorizedAccessException)
                {
                    Publish(
                        "WARNING",
                        "CONFIRMED",
                        "FILE-INTEGRITY-ACCESS",
                        $"No se pudo leer el ejecutable para calcular hash y firma: {path}",
                        "FILESYS",
                        "Acceso al archivo",
                        "SHA-256 · WinVerifyTrust",
                        "Permiso de lectura del archivo.",
                        "diagnostics");
                    return;
                }
                catch (System.Security.Cryptography.CryptographicException ex)
                {
                    Publish(
                        "WARNING",
                        "PROBABLE",
                        "FILE-INTEGRITY-CRYPTO",
                        $"No se pudo verificar el certificado de {path}: {ex.Message}",
                        "FILESYS",
                        "Firma digital",
                        "WinVerifyTrust",
                        "La verificación puede depender de certificados de confianza instalados.",
                        "integrity");
                    return;
                }
            }
        }, cancellationToken);
    }

    private bool IsExcluded(string path)
    {
        if (string.IsNullOrWhiteSpace(path))
            return true;

        try
        {
            var fullPath = Path.GetFullPath(path);
            return IsWithinDirectory(fullPath, _monixDataDirectory) ||
                   _monixRuntimeWriteDirectories.Any(root => IsWithinDirectory(fullPath, root)) ||
                   IsTransientWindhawkWorkspaceDirectory(fullPath) ||
                   IsTransientChromeWorkspaceDirectory(fullPath) ||
                   Path.GetFileName(fullPath).StartsWith("__PSScriptPolicyTest_", StringComparison.OrdinalIgnoreCase) ||
                   IsLowValueDatabaseMaintenancePath(fullPath) ||
                   IsKnownLockChurnPath(fullPath);
        }
        catch (ArgumentException)
        {
            return true;
        }
        catch (PathTooLongException)
        {
            return true;
        }
    }

    private static bool IsLowValueChangePath(string path)
    {
        try
        {
            var fullPath = Path.GetFullPath(path).Replace(Path.AltDirectorySeparatorChar, Path.DirectorySeparatorChar);
            var fileName = Path.GetFileName(fullPath);
            var extension = Path.GetExtension(fileName);

            // High-churn application telemetry and journal files produce repetitive writes.
            // Their creation, deletion and rename operations remain visible to the monitor.
            var isChromeProfile = fullPath.Contains("\\Google\\Chrome\\User Data\\", StringComparison.OrdinalIgnoreCase) ||
                                  fullPath.Contains("\\Packages\\", StringComparison.OrdinalIgnoreCase) &&
                                  fullPath.Contains("\\EBWebView\\", StringComparison.OrdinalIgnoreCase);
            var browserStateFile =
                fileName.Equals("Cookies", StringComparison.OrdinalIgnoreCase) ||
                fileName.Equals("Reporting and NEL", StringComparison.OrdinalIgnoreCase) ||
                fileName.Equals("Network Persistent State", StringComparison.OrdinalIgnoreCase) ||
                fileName.Equals("QuotaManager", StringComparison.OrdinalIgnoreCase);

            if ((isChromeProfile && browserStateFile) ||
                (fullPath.Contains("\\Malwarebytes\\MBAMService\\LOGS\\", StringComparison.OrdinalIgnoreCase) &&
                 fileName.Equals("mbae-protector.xpe", StringComparison.OrdinalIgnoreCase)) ||
                fileName.Equals("__sentry-event", StringComparison.OrdinalIgnoreCase) ||
                fullPath.Contains("\\sentry\\", StringComparison.OrdinalIgnoreCase) ||
                fileName.StartsWith("StartupProfileData-NonInteractive", StringComparison.OrdinalIgnoreCase))
            {
                return true;
            }

            if (extension.Equals(".log", StringComparison.OrdinalIgnoreCase) ||
                extension.Equals(".lock", StringComparison.OrdinalIgnoreCase) ||
                extension.Equals(".journal", StringComparison.OrdinalIgnoreCase) ||
                extension.Equals(".tmp", StringComparison.OrdinalIgnoreCase) ||
                extension.Equals(".cache", StringComparison.OrdinalIgnoreCase) ||
                extension.Equals(".wal", StringComparison.OrdinalIgnoreCase) ||
                fileName.EndsWith("-journal", StringComparison.OrdinalIgnoreCase))
            {
                return true;
            }

            var isDatabaseStore =
                fullPath.Contains("\\indexeddb\\", StringComparison.OrdinalIgnoreCase) ||
                fullPath.Contains("\\leveldb\\", StringComparison.OrdinalIgnoreCase) ||
                fullPath.Contains(".indexeddb.leveldb\\", StringComparison.OrdinalIgnoreCase);
            return isDatabaseStore &&
                   (fileName.Equals("LOG", StringComparison.OrdinalIgnoreCase) ||
                    fileName.Equals("LOCK", StringComparison.OrdinalIgnoreCase));
        }
        catch (ArgumentException)
        {
            return false;
        }
        catch (PathTooLongException)
        {
            return false;
        }
    }

    private static bool IsLowValueDatabaseMaintenancePath(string fullPath)
    {
        var directory = Path.GetDirectoryName(fullPath);
        if (string.IsNullOrWhiteSpace(directory))
            return false;

        var storeName = Path.GetFileName(directory.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar));
        var isHighChurnStore =
            storeName.Equals("IndexedDB", StringComparison.OrdinalIgnoreCase) ||
            storeName.Equals("LevelDB", StringComparison.OrdinalIgnoreCase) ||
            storeName.EndsWith(".indexeddb.leveldb", StringComparison.OrdinalIgnoreCase) ||
            storeName.EndsWith(".leveldb", StringComparison.OrdinalIgnoreCase);

        if (!isHighChurnStore)
            return false;

        var fileName = Path.GetFileName(fullPath);
        var extension = Path.GetExtension(fileName);
        return fileName.Equals("LOG", StringComparison.OrdinalIgnoreCase) ||
               fileName.Equals("LOG.old", StringComparison.OrdinalIgnoreCase) ||
               fileName.Equals("LOCK", StringComparison.OrdinalIgnoreCase) ||
               fileName.Equals("CURRENT", StringComparison.OrdinalIgnoreCase) ||
               fileName.StartsWith("MANIFEST-", StringComparison.OrdinalIgnoreCase) ||
               extension.Equals(".tmp", StringComparison.OrdinalIgnoreCase) ||
               extension.Equals(".old", StringComparison.OrdinalIgnoreCase) ||
               extension.Equals(".log", StringComparison.OrdinalIgnoreCase);
    }

    private static bool IsKnownLockChurnPath(string fullPath)
    {
        var normalized = fullPath.Replace(Path.AltDirectorySeparatorChar, Path.DirectorySeparatorChar);
        var fileName = Path.GetFileName(normalized);
        var inMalwarebytesLogs =
            normalized.Contains("\\Malwarebytes\\Logs\\", StringComparison.OrdinalIgnoreCase) ||
            normalized.Contains("\\Malwarebytes\\MBAMService\\Logs\\", StringComparison.OrdinalIgnoreCase) ||
            normalized.Contains("\\Malwarebytes\\MBAMService\\LOGS\\", StringComparison.OrdinalIgnoreCase);

        return inMalwarebytesLogs &&
               fileName.StartsWith("MBAMSI", StringComparison.OrdinalIgnoreCase) &&
               fileName.EndsWith(".lock", StringComparison.OrdinalIgnoreCase);
    }

    private static bool IsTransientChromeWorkspaceDirectory(string fullPath)
    {
        const string tempMarker = "\\AppData\\Local\\Temp\\";
        var normalized = fullPath.Replace(Path.AltDirectorySeparatorChar, Path.DirectorySeparatorChar);
        var markerIndex = normalized.IndexOf(tempMarker, StringComparison.OrdinalIgnoreCase);
        if (markerIndex < 0)
            return false;

        var relative = normalized[(markerIndex + tempMarker.Length)..];
        var firstSegment = relative.Split(Path.DirectorySeparatorChar, StringSplitOptions.RemoveEmptyEntries)
            .FirstOrDefault();

        if (string.IsNullOrWhiteSpace(firstSegment))
            return false;

        // Chrome updater/component workers create disposable unpacking and BITS workspaces.
        // Suppress only these named top-level workspaces under the user's Temp directory.
        return firstSegment.StartsWith("chrome_chrome_Unpacker_", StringComparison.OrdinalIgnoreCase) ||
               firstSegment.StartsWith("chrome_chrome_BITS_", StringComparison.OrdinalIgnoreCase);
    }

    private static bool IsTransientWindhawkWorkspaceDirectory(string fullPath)
    {
        // Windhawk's mod-task/mod-status workers create short-lived wrapper directories
        // named <session>_<timestamp>_<pid>_<mod>. Filter only that wrapper directory;
        // child files below it remain visible to the filesystem watcher.
        const string marker = "\\Windhawk\\Engine\\ModsWritable\\";
        var markerIndex = fullPath.IndexOf(marker, StringComparison.OrdinalIgnoreCase);
        if (markerIndex < 0)
            return false;

        var relative = fullPath[(markerIndex + marker.Length)..];
        var segments = relative.Split(Path.DirectorySeparatorChar, StringSplitOptions.RemoveEmptyEntries);
        if (segments.Length != 2 ||
            !(segments[0].Equals("mod-task", StringComparison.OrdinalIgnoreCase) ||
              segments[0].Equals("mod-status", StringComparison.OrdinalIgnoreCase)) ||
            Path.HasExtension(segments[1]))
        {
            return false;
        }

        var identity = segments[1].Split('_', 4, StringSplitOptions.None);
        return identity.Length == 4 &&
               uint.TryParse(identity[0], out _) &&
               ulong.TryParse(identity[1], out _) &&
               uint.TryParse(identity[2], out _) &&
               identity[3].Length > 0;
    }

    private static bool IsWithinDirectory(string candidate, string directory)
    {
        var normalizedDirectory = Path.GetFullPath(directory)
            .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        return candidate.Equals(normalizedDirectory, StringComparison.OrdinalIgnoreCase) ||
               candidate.StartsWith(normalizedDirectory + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase);
    }

    private bool IsDuplicate(string operation, string path)
    {
        var key = operation + "|" + Path.GetFullPath(path);
        var executable = IntegrityExtensions.Contains(Path.GetExtension(path));
        var deduplicationWindowMilliseconds =
            operation == "CHANGE" && !executable ? 6000L : 1800L;
        var now = Environment.TickCount64;

        while (true)
        {
            if (!_recentNotifications.TryGetValue(key, out var previous))
            {
                if (_recentNotifications.TryAdd(key, now))
                    break;

                continue;
            }

            if (now - previous < deduplicationWindowMilliseconds)
                return true;

            if (_recentNotifications.TryUpdate(key, now, previous))
                break;
        }

        if (_recentNotifications.Count > 10_000)
        {
            foreach (var item in _recentNotifications)
            {
                if (now - item.Value > 30_000)
                    _recentNotifications.TryRemove(item.Key, out _);
            }
        }

        return false;
    }

    private void WatcherError(object sender, ErrorEventArgs args)
    {
        if (sender is not FileSystemWatcher watcher)
            return;

        var exception = args.GetException();
        var overflow = exception is InternalBufferOverflowException;
        var reason = overflow
            ? $"Se desbordó el búfer de ReadDirectoryChangesW para «{watcher.Path}». Se ha perdido la continuidad durante un intervalo; esos cambios no se pueden reconstruir desde esta notificación."
            : $"El observador de «{watcher.Path}» falló: {exception.GetType().Name}: {exception.Message}. Monix intentará restablecer la suscripción.";

        SetState(DetectionModuleState.Degraded, reason);
        Publish(
            overflow ? "WARNING" : "ERROR",
            "CONFIRMED",
            "FILESYS-CAPTURE-GAP",
            $"[WATCHED_PATH={watcher.Path}] [RECOVERY=QUEUED] {reason}",
            subcategory: "Continuidad de captura",
            source: "FileSystemWatcher · ReadDirectoryChangesW",
            requirements: "Acceso de lectura al directorio; el intervalo perdido requiere reconciliación externa.",
            nature: "diagnostics");

        var shutdown = _shutdown;
        if (!_watcherRoots.TryGetValue(watcher, out var root) ||
            shutdown is null ||
            shutdown.IsCancellationRequested ||
            !_recoveringWatchers.TryAdd(watcher, 0))
            return;

        var recoveryTask = Task.Run(
            () => RecoverWatcherAsync(watcher, root, exception, shutdown.Token),
            CancellationToken.None);
        _watcherRecoveryTasks[watcher] = recoveryTask;
    }

    private async Task RecoverWatcherAsync(
        FileSystemWatcher failedWatcher,
        FileSystemWatchRoot root,
        Exception originalError,
        CancellationToken cancellationToken)
    {
        FileSystemWatcher? replacement = null;
        try
        {
            // Short backoff lets Windows release resources associated with the failed
            // notification buffer. The old subscription remains registered until the
            // replacement has successfully started.
            await Task.Delay(TimeSpan.FromMilliseconds(350), cancellationToken).ConfigureAwait(false);
            if (cancellationToken.IsCancellationRequested)
                return;

            var current = GetWatchers();
            if (!current.Contains(failedWatcher))
                return;

            replacement = CreateWatcher(root);
            _watcherRoots[replacement] = root;
            replacement.EnableRaisingEvents = true;

            var replaced = false;
            lock (_watcherSync)
            {
                var index = _watchers.IndexOf(failedWatcher);
                if (index >= 0)
                {
                    _watchers[index] = replacement;
                    replaced = true;
                }
            }

            if (!replaced)
            {
                _watcherRoots.TryRemove(replacement, out _);
                DisposeWatcher(replacement);
                replacement = null;
                return;
            }

            _watcherRoots.TryRemove(failedWatcher, out _);
            DisposeWatcher(failedWatcher);
            replacement = null; // Ownership transferred to _watchers.

            var activeWatchers = GetWatchers();
            var watcherCoverageRestored = activeWatchers.Length == _expectedWatcherCount;
            var usnCoverageRestored = _usnSensor is not null &&
                                     _usnSensor.ActiveVolumeCount > 0 &&
                                     _usnSensor.UnavailableVolumeCount == 0;
            var restored = watcherCoverageRestored && usnCoverageRestored;
            SetState(
                restored ? DetectionModuleState.Active : DetectionModuleState.Degraded,
                restored
                    ? $"{activeWatchers.Length} rutas y cobertura USN disponibles; se ha restablecido {root.Path}. El intervalo de pérdida permanece registrado."
                    : $"FSW={activeWatchers.Length}/{_expectedWatcherCount}; USN activos={_usnSensor?.ActiveVolumeCount ?? 0}, no disponibles={_usnSensor?.UnavailableVolumeCount ?? 0}; se ha restablecido {root.Path}, pero la cobertura global sigue degradada.");

            Publish(
                "INFO",
                "CONFIRMED",
                "FILESYS-CAPTURE-RESTORED",
                $"[WATCHED_PATH={root.Path}] [RECURSIVE={root.IncludeSubdirectories}] [ACTIVE_WATCHERS={activeWatchers.Length}] [EXPECTED_WATCHERS={_expectedWatcherCount}] La suscripción de cambios del directorio se ha abierto de nuevo. El intervalo anterior sigue marcado como discontinuidad y no se afirma que sus eventos hayan sido recuperados. Error original: {originalError.GetType().Name}.",
                subcategory: "Recuperación de fuente",
                source: "FileSystemWatcher · ReadDirectoryChangesW",
                requirements: "Directorio accesible para lectura",
                nature: "diagnostics");
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException or ObjectDisposedException or InvalidOperationException)
        {
            if (replacement is not null)
            {
                _watcherRoots.TryRemove(replacement, out _);
                DisposeWatcher(replacement);
            }

            SetState(
                DetectionModuleState.Degraded,
                $"No se pudo restablecer {root.Path}: {ex.GetType().Name}: {ex.Message}");
            Publish(
                "ERROR",
                "CONFIRMED",
                "FILESYS-CAPTURE-RECOVERY-FAILED",
                $"[WATCHED_PATH={root.Path}] [RECOVERY=FAILED] [ERROR={ex.GetType().Name}] No se pudo reabrir el observador: {ex.Message}. La ruta queda sin cobertura hasta que se reinicie el detector.",
                subcategory: "Recuperación de fuente",
                source: "FileSystemWatcher · ReadDirectoryChangesW",
                requirements: "Permiso de lectura al directorio y recursos de notificación disponibles",
                nature: "diagnostics");
        }
        finally
        {
            _recoveringWatchers.TryRemove(failedWatcher, out _);
            _watcherRecoveryTasks.TryRemove(failedWatcher, out _);
        }
    }

    private sealed record FileSystemWatchRoot(string Path, bool IncludeSubdirectories);

    private static string SanitizeId(string value) =>
        new(value.Where(char.IsLetterOrDigit).ToArray());

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        _shutdown?.Cancel();

        if (_usnSensor is not null)
        {
            await _usnSensor.DisposeAsync().ConfigureAwait(false);
            _usnSensor = null;
        }

        var recoveries = _watcherRecoveryTasks.Values.ToArray();
        if (recoveries.Length > 0)
        {
            try
            {
                await Task.WhenAll(recoveries).WaitAsync(TimeSpan.FromSeconds(4)).ConfigureAwait(false);
            }
            catch (TimeoutException)
            {
            }
            catch (OperationCanceledException)
            {
            }
            catch (AggregateException)
            {
            }
        }

        FileSystemWatcher[] watchers;
        lock (_watcherSync)
        {
            watchers = _watchers.ToArray();
            _watchers.Clear();
        }

        foreach (var watcher in watchers)
        {
            _watcherRoots.TryRemove(watcher, out _);
            DisposeWatcher(watcher);
        }

        _watcherRoots.Clear();
        _recoveringWatchers.Clear();
        _watcherRecoveryTasks.Clear();
        _shutdown?.Dispose();
        _shutdown = null;
    }
}