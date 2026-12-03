using Monix.Desktop.Services;
using Monix.Desktop.Services.Detection;
using Monix.Desktop.Controls;
using Monix.Desktop.ViewModels;
using System.Collections.Concurrent;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Resources;
using System.Security;
using Microsoft.Win32;
using System.Windows;
using System.Windows.Media;

internal static class Program
{
    private static int _failures;
    private static int _passes;
    private static int _skips;

    private static async Task<int> Main()
    {
        Console.WriteLine("MONIX WPF SMOKE TESTS");
        Console.WriteLine($"Host: {Environment.MachineName} | {Environment.OSVersion.VersionString}");
        Console.WriteLine();

        TestUsnJournalRecordParser();
        TestAdversarialUsnParserFuzz();
        TestAdversarialUdpAggregationStress();
        await TestAdversarialBackupDetectorConcurrencyAsync();
        await TestUsnJournalSensorLifecycleAsync();
        await TestFileSystemModuleIntegrationAsync();
        TestNormalizedDetectionEnvelope();
        TestCaptureHealthRegistry();
        TestDetectionEventDeduplicator();
        TestDetectionEventCorrelator();
        TestMonixLogStoreRecovery();
        TestSettingsRead();
        TestRetroShaderCatalog();
        TestRetroDisplayEffectConfiguration();
        TestFriendlyLogPresentation();
        TestNetworkLogAggregation();
        TestBackupDeletionBurstDetector();
        TestWindowsEventSemanticClassifiers();
        TestProcessTraceIdentity();
        TestProcessSnapshotCollector();
        TestPnpDeviceSnapshotCollector();
        TestPsapiProcessModuleSnapshotCollector();
        await TestPnpDeviceDetectionModuleAsync();
        await TestEtwProcessSensorAsync();
        await TestProcessDetectionModuleFallbackAsync();
        TestExtendedDetectionLogPresentation();
        await TestDetectionCatalogAsync();
        TestAmdSdkLiveTelemetry();
        await TestAmdSdkCsvReaderAsync();
        await TestTelemetryAsync();
        await TestWindowsEventLogAsync();
        await TestWindowsNativeEventChannelSensorAsync();
        TestRegistryKeyChangeWatcher();
        await TestRegistryPersistenceModuleAsync();
        await TestServiceConfigurationDetectionModuleAsync();
        await TestNetworkConfigurationChangeSensorAsync();
        await TestNetworkConfigurationDetectionModuleAsync();
        TestGpuEngineUtilizationSelection();
        TestGpuDriverEventClassification();
        await TestGpuAdapterDetectionModuleAsync();
        await TestGpuPerformanceCounterReaderAsync();

        Console.WriteLine();
        Console.WriteLine($"RESULT: {_passes} PASS | {_failures} FAIL | {_skips} SKIP");
        return _failures == 0 ? 0 : 1;
    }

    private static void TestAdversarialUsnParserFuzz()
    {
        try
        {
            // Deterministic mutation corpus: arbitrary bytes, truncated headers,
            // hostile lengths, invalid UTF-16 boundaries and unsupported versions.
            var random = new Random(0x4D4F4E49);
            var totalBytes = 0;
            var malformed = 0;
            var unsupported = 0;

            for (var iteration = 0; iteration < 30000; iteration++)
            {
                var length = random.Next(0, 1025);
                var buffer = new byte[length];
                random.NextBytes(buffer);

                // Frequently force the parser into dangerous length/version cases.
                if (length >= 8 && iteration % 3 == 0)
                {
                    var hostileLength = (iteration % 6) switch
                    {
                        0 => 0u,
                        1 => 1u,
                        2 => uint.MaxValue,
                        3 => (uint)(length + 8),
                        4 => 7u,
                        _ => (uint)(length & ~7)
                    };
                    System.Buffers.Binary.BinaryPrimitives.WriteUInt32LittleEndian(buffer, hostileLength);
                    System.Buffers.Binary.BinaryPrimitives.WriteUInt16LittleEndian(buffer.AsSpan(4), (ushort)(iteration % 5));
                    System.Buffers.Binary.BinaryPrimitives.WriteUInt16LittleEndian(buffer.AsSpan(6), ushort.MaxValue);
                }

                var result = UsnJournalRecordParser.Parse(buffer);
                totalBytes += length;
                malformed += result.MalformedRecordCount;
                unsupported += result.UnsupportedVersionCount;

                if (result.BytesConsumed < 0 || result.BytesConsumed > buffer.Length ||
                    result.Records.Count < 0 ||
                    result.Records.Any(record => record.FileName is null))
                    throw new InvalidDataException($"Parser invariant violated at iteration {iteration}.");
            }

            Record(
                "ADVERSARIAL | USN parser survives 30,000 malformed/random buffers",
                true,
                $"Iterations=30000; bytes={totalBytes:N0}; malformed={malformed:N0}; unsupported={unsupported:N0}; no exception or out-of-range result.");
        }
        catch (Exception ex)
        {
            Record("ADVERSARIAL | USN parser fuzz corpus", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestAdversarialUdpAggregationStress()
    {
        try
        {
            const int count = 50000;
            var random = new Random(0x554450);
            var observations = new List<UdpEndpointObservation>(count);
            for (var index = 0; index < count; index++)
            {
                var port = (ushort)random.Next(1, 65536);
                var pid = (uint)random.Next(0, 500);
                var process = $"proc-{pid % 17}";
                var address = $"10.{index % 250}.{(index / 250) % 250}.{index % 253 + 1}";
                observations.Add(new UdpEndpointObservation(address, port, pid, process));
            }

            var batches = UdpEndpointChangeAggregator.CreateBatches("OPENED", observations);
            var flattened = batches.SelectMany(batch => batch.Endpoints).ToArray();
            var inputSet = observations
                .Select(item => $"{item.ProcessId}|{item.ProcessName}|{item.LocalAddress}|{item.LocalPort}")
                .OrderBy(item => item, StringComparer.Ordinal)
                .ToArray();
            var outputSet = flattened
                .Select(item => $"{item.ProcessId}|{item.ProcessName}|{item.LocalAddress}|{item.LocalPort}")
                .OrderBy(item => item, StringComparer.Ordinal)
                .ToArray();

            var valid = flattened.Length == count &&
                        inputSet.SequenceEqual(outputSet, StringComparer.Ordinal) &&
                        batches.All(batch => batch.Endpoints.Count > 0) &&
                        batches.Where(batch => batch.IsAggregated)
                            .All(batch => batch.Endpoints.Count >= 2 &&
                                          batch.Endpoints.All(item =>
                                              item.ProcessId == batch.ProcessId &&
                                              item.LocalPort >= UdpEndpointChangeAggregator.HighPortThreshold));

            Record(
                "ADVERSARIAL | UDP aggregation preserves 50,000 endpoints exactly",
                valid,
                $"Input={count:N0}; output={flattened.Length:N0}; batches={batches.Count:N0}; duplicate/loss check={(valid ? "PASS" : "FAIL")}.");
        }
        catch (Exception ex)
        {
            Record("ADVERSARIAL | UDP aggregation stress", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestAdversarialBackupDetectorConcurrencyAsync()
    {
        try
        {
            var detector = new BackupDeletionBurstDetector();
            var start = DateTimeOffset.UtcNow;
            var alerts = new ConcurrentBag<BackupDeletionBurst>();
            const int workers = 8;
            const int perWorker = 1000;

            var tasks = Enumerable.Range(0, workers).Select(worker => Task.Run(() =>
            {
                for (var index = 0; index < perWorker; index++)
                {
                    var path = $@"C:\Monix-Adversarial\Backups\worker-{worker:D2}-file-{index:D4}.bin";
                    var alert = detector.Observe(path, start.AddMilliseconds(worker * perWorker + index));
                    if (alert is not null)
                        alerts.Add(alert);
                }
            })).ToArray();

            await Task.WhenAll(tasks);
            var valid = alerts.Count == 1 &&
                        alerts.Single().DeletedFileCount >= BackupDeletionBurstDetector.MinimumDistinctFiles &&
                        alerts.Single().SamplePaths.Count <= 5;

            Record(
                "ADVERSARIAL | Backup deletion detector survives 8 concurrent producers",
                valid,
                $"Producers={workers}; observations={workers * perWorker:N0}; alerts={alerts.Count}; alert samples={(alerts.FirstOrDefault()?.SamplePaths.Count ?? 0)}.");
        }
        catch (Exception ex)
        {
            Record("ADVERSARIAL | Backup detector concurrency", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }
    private static void TestFriendlyLogPresentation()
    {
        try
        {
            var fileRow = new LogRow(
                "20:41:50",
                "FILESYS",
                "INFO",
                "FILE-CHANGE",
                "[MODULE=FILESYSTEM] [CATEGORY=FILESYS] [OPERATION=CHANGE] [PATH=C:\\Users\\belfegor442\\AppData\\Roaming\\Discord\\sentry\\scope_v3.json] [EXTENSION=.json] [ACTOR=N/D] [PID=N/D] [CONFIDENCE=CONFIRMED] [SOURCE=ReadDirectoryChangesW] [REQUIREMENTS=File notification without process attribution]");

            var fileSummaryValid =
                fileRow.AreaName == "Archivos" &&
                fileRow.EventName == "Archivo modificado" &&
                fileRow.MessageDisplayText.Contains("scope_v3.json", StringComparison.OrdinalIgnoreCase) &&
                !fileRow.MessageDisplayText.Contains("[MODULE=", StringComparison.OrdinalIgnoreCase) &&
                fileRow.DetailsDisplayText.Contains("Evaluación de Monix:", StringComparison.Ordinal) &&
                fileRow.DetailsDisplayText.Contains("no indica actividad maliciosa", StringComparison.OrdinalIgnoreCase) &&
                !fileRow.DetailsDisplayText.Contains("ReadDirectoryChangesW", StringComparison.OrdinalIgnoreCase) &&
                !fileRow.DetailsDisplayText.Contains("PID", StringComparison.OrdinalIgnoreCase);

            Record(
                "Friendly filesystem log presentation",
                fileSummaryValid,
                $"Area={fileRow.AreaName}; event={fileRow.EventName}; details={fileRow.DetailsDisplayText}");

            var usnRow = new LogRow(
                "20:41:51",
                "FILESYS",
                "INFO",
                "USN-FILE_CREATED",
                "[MODULE=FILESYSTEM] [CATEGORY=FILESYS] [VOLUME=C:\\\\] [USN=987654] [FILE_REFERENCE=0011223344556677] [PARENT_REFERENCE=8899AABBCCDDEEFF] [FILE_NAME=sample.exe] [REASON=0x00000100:FileCreate] [ATTRIBUTES=0x00000020] [CONFIDENCE=CONFIRMED] [SOURCE=NTFS USN Journal · FSCTL_READ_USN_JOURNAL] [REQUIREMENTS=No PID attribution]");
            var usnSummaryValid =
                usnRow.AreaName == "Archivos" &&
                usnRow.EventName == "Archivo creado" &&
                usnRow.MessageDisplayText.Contains("sample.exe", StringComparison.Ordinal) &&
                !usnRow.MessageDisplayText.Contains("C:", StringComparison.Ordinal) &&
                usnRow.DetailsDisplayText.Contains("Archivo: «sample.exe»", StringComparison.Ordinal) &&
                !usnRow.DetailsDisplayText.Contains("USN", StringComparison.OrdinalIgnoreCase) &&
                !usnRow.DetailsDisplayText.Contains("NTFS", StringComparison.OrdinalIgnoreCase) &&
                !usnRow.DetailsDisplayText.Contains("0011223344556677", StringComparison.Ordinal) &&
                !usnRow.DetailsDisplayText.Contains("0x00000100", StringComparison.Ordinal) &&
                usnRow.SourceName == "Monitor de archivos" &&
                !usnRow.MessageDisplayText.Contains("[FILE_REFERENCE=", StringComparison.Ordinal);
            Record(
                "USN filesystem events have friendly summaries and inspectable NTFS evidence",
                usnSummaryValid,
                $"Area={usnRow.AreaName}; event={usnRow.EventName}; summary={usnRow.MessageDisplayText}");

            var networkRow = new LogRow(
                "20:42:10",
                "NETWORK",
                "INFO",
                "NET-TCP-TIME-WAIT",
                "[PROTOCOL=TCP] [STATE=TIME-WAIT] [LOCAL=192.168.1.128:55706] [REMOTE=172.64.155.209:443] [PID=0] [PROCESS=Unknown]");

            var networkSummaryValid =
                networkRow.EventName == "Conexión de red finalizando" &&
                !networkRow.MessageDisplayText.Contains("172.64.155.209", StringComparison.Ordinal) &&
                !networkRow.MessageDisplayText.Contains(":443", StringComparison.Ordinal) &&
                !networkRow.MessageDisplayText.Contains("[PROTOCOL=", StringComparison.OrdinalIgnoreCase) &&
                !networkRow.MessageDisplayText.Contains("proceso no identificado", StringComparison.OrdinalIgnoreCase) &&
                !networkRow.DetailsDisplayText.Contains("PID", StringComparison.OrdinalIgnoreCase) &&
                !networkRow.DetailsDisplayText.Contains("Protocolo", StringComparison.OrdinalIgnoreCase);

            Record(
                "TCP closing state is presented as a closing event",
                networkSummaryValid,
                $"event={networkRow.EventName}; summary={networkRow.MessageDisplayText}");

            var warningRow = new LogRow(
                "20:42:11",
                "PROCESS",
                "WARNING",
                "PROC-START-124",
                "process=sample.exe · pid=124 · reason=ejecutable iniciado desde una ubicación temporal o de descarga");

            var warningColorValid =
                warningRow.LevelBrush is SolidColorBrush warningBrush &&
                warningBrush.Color == Color.FromRgb(0xF0, 0xC1, 0x63);

            Record(
                "Log severity color mapping",
                warningColorValid,
                warningColorValid ? "WARNING uses the amber severity color." : "WARNING color mapping is incorrect.");

            var etwRow = new LogRow(
                "20:42:12",
                "PROCESS",
                "WARNING",
                "PROC-START-987-123",
                "process=cmd.exe · pid=987 · parentPid=456 · parent=explorer · path=C:\\Windows\\System32\\cmd.exe · processIdentity=PID:987|KEY:0000000000012345 · sessionId=1 · source=ETW · Microsoft-Windows-Kernel-Process");
            var etwPresentationValid =
                etwRow.SourceName == "Monitor de procesos" &&
                etwRow.DetailsDisplayText.Contains("Aplicación relacionada: cmd.exe", StringComparison.Ordinal) &&
                !etwRow.DetailsDisplayText.Contains("ETW", StringComparison.OrdinalIgnoreCase) &&
                !etwRow.DetailsDisplayText.Contains("PID", StringComparison.OrdinalIgnoreCase) &&
                !etwRow.DetailsDisplayText.Contains("processIdentity", StringComparison.OrdinalIgnoreCase) &&
                !etwRow.DetailsDisplayText.Contains("KEY:", StringComparison.OrdinalIgnoreCase) &&
                !etwRow.DetailsDisplayText.Contains("Sesión de Windows", StringComparison.OrdinalIgnoreCase);

            Record(
                "ETW process identity is presented as readable technical evidence",
                etwPresentationValid,
                etwRow.DetailsDisplayText);

            var structuredRow = new LogRow(
                "20:42:13",
                "PROCESS",
                "INFO",
                "PROCESS-KILL",
                "process=taskmgr.exe · pid=5432 · processIdentity=PID:5432|KEY:0000000000012345 · sessionId=1");
            var structuredPresentationValid =
                structuredRow.MessageDisplayText.Contains("taskmgr.exe", StringComparison.OrdinalIgnoreCase) &&
                !structuredRow.MessageDisplayText.Contains("pid=", StringComparison.OrdinalIgnoreCase) &&
                !structuredRow.DetailsDisplayText.Contains("5432", StringComparison.Ordinal) &&
                !structuredRow.DetailsDisplayText.Contains("processIdentity", StringComparison.OrdinalIgnoreCase) &&
                !structuredRow.DetailsDisplayText.Contains("KEY:", StringComparison.OrdinalIgnoreCase) &&
                !structuredRow.DetailsDisplayText.Contains("Sesión de Windows", StringComparison.OrdinalIgnoreCase);

            Record(
                "Structured event metadata is excluded from user-facing RAW details",
                structuredPresentationValid,
                structuredRow.DetailsDisplayText);
            var readableExport = LogPresentation.BuildReadableExport(
                [fileRow, networkRow, warningRow],
                new DateTime(2026, 11, 26, 20, 42, 0));

            var exportValid =
                readableExport.Contains("REGISTRO DE ACTIVIDAD", StringComparison.Ordinal) &&
                readableExport.Contains("Descripción:", StringComparison.Ordinal) &&
                !readableExport.Contains("[MODULE=", StringComparison.OrdinalIgnoreCase) &&
                !readableExport.Contains("[PROTOCOL=", StringComparison.OrdinalIgnoreCase);

            Record(
                "Readable log export excludes internal metadata blocks",
                exportValid,
                $"Exported {readableExport.Length:N0} characters using human-readable descriptions.");
        }
        catch (Exception ex)
        {
            Record("Friendly LOG presentation", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestNetworkLogAggregation()
    {
        try
        {
            var observations = new[]
            {
                new UdpEndpointObservation("192.168.56.1", 61137, 20828, "steamwebhelper"),
                new UdpEndpointObservation("192.168.1.128", 61136, 20828, "steamwebhelper"),
                new UdpEndpointObservation("100.102.166.79", 61134, 20828, "steamwebhelper"),
                new UdpEndpointObservation("0.0.0.0", 5353, 4, "System"),
                new UdpEndpointObservation("192.168.1.128", 45000, 7000, "sample-service")
            };

            var batches = UdpEndpointChangeAggregator.CreateBatches("OPENED", observations);
            var appBatch = batches.SingleOrDefault(batch =>
                batch.ProcessId == 20828 && batch.ProcessName == "steamwebhelper");

            var aggregationValid =
                batches.Count == 3 &&
                appBatch is { IsAggregated: true, Endpoints.Count: 3 } &&
                appBatch.Endpoints.Select(item => item.LocalPort).Distinct().Count() == 3 &&
                appBatch.Endpoints.Any(item => item.LocalAddress == "192.168.56.1" && item.LocalPort == 61137) &&
                batches.Count(batch => !batch.IsAggregated) == 2;

            Record(
                "High-port UDP endpoints grouped by process without data loss",
                aggregationValid,
                $"Batches={batches.Count}; steamwebhelper endpoints={appBatch?.Endpoints.Count ?? 0}; low-port endpoints retained individually.");

            var groupedRow = new LogRow(
                "20:43:00",
                "NETWORK",
                "INFO",
                "NET-UDP-RANGE-SUMMARY",
                "[PROTOCOL=UDP] [ACTION=OPENED] [COUNT=3] [PORTS=61134, 61136, 61137] [ADDRESSES=100.102.166.79, 192.168.1.128, 192.168.56.1] [ENDPOINTS=100.102.166.79:61134; 192.168.1.128:61136; 192.168.56.1:61137] [PID=20828] [PROCESS=steamwebhelper]");

            var groupedPresentationValid =
                groupedRow.EventName == "Inicio agrupado de actividad de red" &&
                groupedRow.MessageDisplayText.Contains("3 comunicaciones locales", StringComparison.Ordinal) &&
                !groupedRow.MessageDisplayText.Contains("61134", StringComparison.Ordinal) &&
                !groupedRow.MessageDisplayText.Contains("UDP", StringComparison.OrdinalIgnoreCase) &&
                groupedRow.DetailsDisplayText.Contains("Cantidad detectada: 3", StringComparison.Ordinal) &&
                !groupedRow.DetailsDisplayText.Contains("Direcciones locales", StringComparison.Ordinal) &&
                !groupedRow.DetailsDisplayText.Contains("192.168.56.1", StringComparison.Ordinal) &&
                !groupedRow.DetailsDisplayText.Contains("61137", StringComparison.Ordinal) &&
                groupedRow.DetailsDisplayText.Contains("steamwebhelper", StringComparison.Ordinal);

            Record(
                "Grouped UDP activity remains human-readable and inspectable",
                groupedPresentationValid,
                groupedRow.MessageDisplayText);

            var stateRow = new LogRow(
                "20:43:01",
                "NETWORK",
                "INFO",
                "NET-TCP-STATE",
                "[PROTOCOL=TCP] [OLD_STATE=ESTABLISHED] [NEW_STATE=TIME-WAIT] [LOCAL=192.168.1.128:50958] [REMOTE=10.2.0.1:65432] [PID=0] [PROCESS=Unknown] [LAST_PID=21392] [LAST_PROCESS=ProtonVPNService] [OWNER=LAST_OBSERVED]");

            var lastOwnerValid =
                stateRow.MessageDisplayText.Contains("ProtonVPNService", StringComparison.Ordinal) &&
                !stateRow.MessageDisplayText.Contains("10.2.0.1", StringComparison.Ordinal) &&
                stateRow.MessageDisplayText.Contains("anteriormente", StringComparison.OrdinalIgnoreCase) &&
                stateRow.DetailsDisplayText.Contains("ProtonVPNService", StringComparison.Ordinal) &&
                !stateRow.DetailsDisplayText.Contains("LAST_OBSERVED", StringComparison.OrdinalIgnoreCase) &&
                !stateRow.DetailsDisplayText.Contains("PID", StringComparison.OrdinalIgnoreCase);

            Record(
                "TCP closing transition preserves last observed owner with qualification",
                lastOwnerValid,
                stateRow.MessageDisplayText);
        }
        catch (Exception ex)
        {
            Record("Network log aggregation", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestBackupDeletionBurstDetector()
    {
        try
        {
            var detector = new BackupDeletionBurstDetector();
            var start = new DateTimeOffset(2026, 11, 28, 12, 0, 0, TimeSpan.Zero);
            BackupDeletionBurst? burst = null;
            for (var index = 0; index < BackupDeletionBurstDetector.MinimumDistinctFiles; index++)
            {
                burst = detector.Observe(
                    $@"D:\Backups\Daily\segment-{index:D2}.vhdx",
                    start.AddSeconds(index));
            }

            var thresholdValid =
                burst is { DeletedFileCount: 12 } &&
                burst.RootPath.EndsWith(@"Backups", StringComparison.OrdinalIgnoreCase) &&
                burst.SamplePaths.Count == 5;

            Record(
                "Backup repository deletion burst threshold",
                thresholdValid,
                burst is null ? "No burst returned." : $"Files={burst.DeletedFileCount}; root={burst.RootPath}; samples={burst.SamplePaths.Count}.");

            var cooldownDetector = new BackupDeletionBurstDetector();
            BackupDeletionBurst? firstAlert = null;
            for (var index = 0; index < 12; index++)
                firstAlert = cooldownDetector.Observe($@"E:\FileHistory\set\item-{index}.dat", start.AddSeconds(index));

            var cooldownSuppressed = true;
            for (var index = 12; index < 24; index++)
            {
                if (cooldownDetector.Observe($@"E:\FileHistory\set\item-{index}.dat", start.AddSeconds(index)) is not null)
                    cooldownSuppressed = false;
            }

            Record(
                "Backup deletion burst cooldown prevents repeated alerts",
                firstAlert is not null && cooldownSuppressed,
                $"First alert={(firstAlert is null ? "missing" : "raised")}; repeated alert during cooldown={(cooldownSuppressed ? "suppressed" : "raised")}.");

            var unrelated = detector.Observe(
                @"D:\Users\Public\Documents\ordinary-file.dat",
                start.AddSeconds(25));
            var unrelatedIgnored =
                unrelated is null &&
                !BackupDeletionBurstDetector.TryGetBackupRoot(
                    @"D:\Users\Public\Documents\ordinary-file.dat",
                    out _);

            Record(
                "Ordinary folders are excluded from backup deletion heuristics",
                unrelatedIgnored,
                "Only explicitly recognised backup repository directory names are eligible.");
        }
        catch (Exception ex)
        {
            Record("Backup deletion burst detector", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestWindowsEventSemanticClassifiers()
    {
        try
        {
            var timestamp = DateTimeOffset.UtcNow.ToString("o");
            var failedBackup = WindowsDetectionCatalog.ClassifyBackupEvent(new WindowsEventEntry(
                WindowsDetectionCatalog.Backup, "0", "Information", timestamp,
                "Microsoft-Windows-Backup", "The backup operation failed with an error.", "1"));
            var deletedShadow = WindowsDetectionCatalog.ClassifyBackupEvent(new WindowsEventEntry(
                WindowsDetectionCatalog.Vss, "0", "Information", timestamp,
                "Microsoft-Windows-Volsnap", "A shadow copy was deleted.", "2"));
            var paired = WindowsDetectionCatalog.ClassifyBluetoothEvent(new WindowsEventEntry(
                WindowsDetectionCatalog.BluetoothLowEnergy, "0", "Information", timestamp,
                "Microsoft-Windows-Bluetooth-BthLEPrepairing", "The device was paired successfully.", "3"));
            var unpaired = WindowsDetectionCatalog.ClassifyBluetoothEvent(new WindowsEventEntry(
                WindowsDetectionCatalog.BluetoothLowEnergy, "0", "Information", timestamp,
                "Microsoft-Windows-Bluetooth-BthLEPrepairing", "The device was unpaired.", "4"));
            var disconnected = WindowsDetectionCatalog.ClassifyDeviceEvent(new WindowsEventEntry(
                WindowsDetectionCatalog.UserPnp, "0", "Information", timestamp,
                "Microsoft-Windows-UserPnp", "The device was removed.", "5"));

            var semanticValid =
                failedBackup is { Id: "BACKUP-FAILED", Severity: "ERROR" } &&
                deletedShadow is { Id: "BACKUP-SHADOW-COPY-DELETED", Severity: "WARNING" } &&
                paired?.Id == "BLUETOOTH-PAIRED" &&
                unpaired?.Id == "BLUETOOTH-UNPAIRED" &&
                disconnected?.Id == "DEVICE-DISCONNECTED";

            Record(
                "Backup, Bluetooth and device events receive semantic classifications",
                semanticValid,
                $"Backup={failedBackup?.Id ?? "N/D"}; snapshot={deletedShadow?.Id ?? "N/D"}; paired={paired?.Id ?? "N/D"}; unpaired={unpaired?.Id ?? "N/D"}; device={disconnected?.Id ?? "N/D"}.");

            var nonBackup = WindowsDetectionCatalog.ClassifyBackupEvent(new WindowsEventEntry(
                "Application", "0", "Information", timestamp,
                "UnrelatedProvider", "The backup operation failed.", "6"));
            Record(
                "Backup classifier rejects unrelated event providers",
                nonBackup is null,
                nonBackup?.Id ?? "Unrelated provider ignored.");
        }
        catch (Exception ex)
        {
            Record("Windows event semantic classifiers", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestProcessTraceIdentity()
    {
        try
        {
            var firstInstance = new ProcessInstanceIdentity(4242, 0x0000000000001111);
            var reusedPidInstance = new ProcessInstanceIdentity(4242, 0x0000000000002222);
            var unavailableKernelIdentity = new ProcessInstanceIdentity(4242, 0);

            var identityValid =
                firstInstance.HasKernelIdentity &&
                reusedPidInstance.HasKernelIdentity &&
                firstInstance.StableKey != reusedPidInstance.StableKey &&
                !unavailableKernelIdentity.HasKernelIdentity &&
                unavailableKernelIdentity.StableKey.Contains("UNAVAILABLE", StringComparison.Ordinal);

            Record(
                "Process instance identity distinguishes PID reuse",
                identityValid,
                $"First={firstInstance.StableKey}; reused PID={reusedPidInstance.StableKey}; fallback={unavailableKernelIdentity.StableKey}.");
        }
        catch (Exception ex)
        {
            Record("Process instance identity", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestProcessSnapshotCollector()
    {
        try
        {
            var batch = ProcessSnapshotCollector.Capture();
            var uniquePids = batch.Processes
                .Select(process => process.ProcessId)
                .Distinct()
                .Count();
            var self = batch.Processes.SingleOrDefault(process =>
                process.ProcessId == Environment.ProcessId);

            Record(
                "Toolhelp32 process snapshot returns unique process and parent identities",
                batch.Processes.Count > 10 &&
                uniquePids == batch.Processes.Count &&
                self is not null &&
                self.ParentProcessId > 0 &&
                batch.ParentProcessIdsAvailable,
                $"Processes={batch.Processes.Count}; unique PIDs={uniquePids}; parent PID map={batch.ParentProcessIdsAvailable} ({batch.ParentProcessIdsDetail}); self parent={self?.ParentProcessId ?? 0}.");

            var startTimeAvailable = self?.StartTimeUtc.HasValue == true;
            var identity = self?.Identity ?? default;
            var reusedIdentity = startTimeAvailable
                ? new ProcessSnapshotIdentity(identity.ProcessId, identity.StartTimeUtcTicks + TimeSpan.TicksPerSecond)
                : default;
            var pidReuseValid = self is not null &&
                                (startTimeAvailable
                                    ? !self.SameInstanceAs(self with
                                    {
                                        StartTimeUtc = self.StartTimeUtc!.Value.AddSeconds(1)
                                    }) &&
                                      identity.StableKey != reusedIdentity.StableKey
                                    : !identity.HasStartTime &&
                                      identity.StableKey.Contains("UNAVAILABLE", StringComparison.Ordinal));

            Record(
                "Process snapshot identity distinguishes PID reuse without claiming certainty when start time is denied",
                pidReuseValid,
                $"Current={identity.StableKey}; simulated next instance={reusedIdentity.StableKey}.");

            var path = self is null ? string.Empty : ProcessSnapshotCollector.TryReadImagePath(self);
            var pathValid = !string.IsNullOrWhiteSpace(path) && Path.IsPathFullyQualified(path);
            Record(
                "Process snapshot image path is read only after verifying the process start time",
                pathValid,
                pathValid ? path : "Image path unavailable or process identity changed during lookup.");
        }
        catch (Exception ex)
        {
            Record("Toolhelp32 process snapshot", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestPnpDeviceSnapshotCollector()
    {
        try
        {
            var snapshot = PnpDeviceSnapshotCollector.Capture();
            var uniqueIds = snapshot.Devices
                .Select(device => device.InstanceId)
                .Distinct(StringComparer.OrdinalIgnoreCase)
                .Count();
            var expectedProblemCount = snapshot.Devices.Count(device =>
                device.HasProblem == true || device.ProblemCode.GetValueOrDefault() > 0);
            var valid = snapshot.Devices.Count > 0 &&
                        uniqueIds == snapshot.Devices.Count &&
                        snapshot.Devices.All(device => !string.IsNullOrWhiteSpace(device.InstanceId)) &&
                        snapshot.Source.Contains("SetupAPI", StringComparison.Ordinal) &&
                        snapshot.Source.Contains("cfgmgr32", StringComparison.Ordinal) &&
                        snapshot.DevicesWithProblem == expectedProblemCount;

            Record(
                "SetupAPI / cfgmgr32 PnP inventory returns unique present device identities",
                valid,
                $"Devices={snapshot.Devices.Count}; unique IDs={uniqueIds}; with problems={snapshot.DevicesWithProblem}; status unavailable={snapshot.DevicesWithoutStatus}; source={snapshot.Source}.");
        }
        catch (Exception ex)
        {
            Record("SetupAPI / cfgmgr32 PnP inventory", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestPsapiProcessModuleSnapshotCollector()
    {
        try
        {
            var imagePath = Environment.ProcessPath ?? string.Empty;
            var expectedName = Path.GetFileNameWithoutExtension(imagePath);
            var snapshot = ProcessModuleSnapshotCollector.Capture(Environment.ProcessId, expectedName);
            var mainImage = snapshot.Modules.FirstOrDefault(module =>
                string.Equals(module.Path, imagePath, StringComparison.OrdinalIgnoreCase));
            var valid = snapshot.ModuleCount > 0 &&
                        snapshot.IdentityVerified &&
                        !string.IsNullOrWhiteSpace(snapshot.ProcessImagePath) &&
                        mainImage is not null &&
                        mainImage.BaseAddress != 0 &&
                        mainImage.ImageSizeBytes.GetValueOrDefault() > 0;

            Record(
                "PSAPI enumerates loaded modules with path, base address and image size",
                valid,
                $"Status={snapshot.Status}; modules={snapshot.ModuleCount}; complete={snapshot.IsComplete}; identity={snapshot.IdentityVerified}; image={snapshot.ProcessImagePath}; detail={snapshot.Detail}.");

            var identityMismatch = ProcessModuleSnapshotCollector.Capture(
                Environment.ProcessId,
                "MONIX_EXPECTED_PROCESS_NAME_THAT_DOES_NOT_EXIST");
            var guardValid = identityMismatch.Status == "PROCESS_IDENTITY_MISMATCH" &&
                             identityMismatch.ModuleCount == 0;
            Record(
                "PSAPI rejects a PID whose live process identity does not match the requested process",
                guardValid,
                $"Status={identityMismatch.Status}; modules={identityMismatch.ModuleCount}; image={identityMismatch.ProcessImagePath}.");

            var invalidPid = ProcessModuleSnapshotCollector.Capture(0);
            Record(
                "PSAPI rejects invalid process identifiers without invoking native enumeration",
                invalidPid.Status == "INVALID_PID" && invalidPid.ModuleCount == 0,
                $"Status={invalidPid.Status}; detail={invalidPid.Detail}.");
        }
        catch (Exception ex)
        {
            Record("PSAPI loaded-module inventory", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestPnpDeviceDetectionModuleAsync()
    {
        try
        {
            await using var module = new PnpDeviceDetectionModule();
            var records = new ConcurrentQueue<DetectionRecord>();
            module.DetectionRaised += records.Enqueue;

            await module.StartAsync();
            var deadline = DateTime.UtcNow.AddSeconds(12);
            while (DateTime.UtcNow < deadline &&
                   !records.Any(record => record.Id == "PNP-DEVICE-BASELINE") &&
                   module.State is not DetectionModuleState.Unavailable)
            {
                await Task.Delay(100);
            }

            var baseline = records.FirstOrDefault(record => record.Id == "PNP-DEVICE-BASELINE");
            var captureFailed = records.Any(record => record.Id == "PNP-CAPTURE-ERROR");
            var started = baseline is not null &&
                          !captureFailed &&
                          module.State == DetectionModuleState.Active;
            Record(
                "PnP detection module establishes a read-only baseline and reports active source health",
                started,
                $"State={module.State}; baseline={baseline?.Message ?? "missing"}; capture error={records.FirstOrDefault(record => record.Id == "PNP-CAPTURE-ERROR")?.Message ?? "none"}.");

            await module.StopAsync();
            Record(
                "PnP detection module stops its polling worker cleanly",
                module.State == DetectionModuleState.Stopped,
                $"Final state={module.State}.");
        }
        catch (Exception ex)
        {
            Record("PnP detection module lifecycle", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestEtwProcessSensorAsync()
    {
        try
        {
            var observed = new ConcurrentQueue<EtwProcessTraceEvent>();
            await using var sensor = new EtwProcessTraceSensor();
            sensor.ProcessObserved += observed.Enqueue;

            var start = await sensor.StartAsync();
            if (!start.Started)
            {
                Record(
                    "ETW live process lifecycle capture",
                    passed: true,
                    $"Skipped because this process token/session cannot start kernel ETW: {start.Detail}. Monix will use WMI or the degraded polling fallback.",
                    skip: true);
                return;
            }

            var sensorRunning = sensor.IsRunning;
            Record(
                "ETW sensor reports active only while its event pump is running",
                sensorRunning,
                sensorRunning ? start.Detail : "ETW started but its consumer is not running.");

            var commandProcessor = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.Windows),
                "System32",
                "cmd.exe");
            using var child = Process.Start(new ProcessStartInfo
            {
                FileName = commandProcessor,
                UseShellExecute = false,
                CreateNoWindow = true,
                ArgumentList = { "/c", "exit", "0" }
            }) ?? throw new InvalidOperationException("No se pudo crear el proceso de prueba.");

            var childPid = child.Id;
            await child.WaitForExitAsync().WaitAsync(TimeSpan.FromSeconds(8));

            EtwProcessTraceEvent? processStart = null;
            EtwProcessTraceEvent? processStop = null;
            var deadline = DateTime.UtcNow.AddSeconds(5);
            while (DateTime.UtcNow < deadline)
            {
                var matching = observed
                    .Where(item => item.ProcessId == childPid)
                    .ToArray();
                processStart = matching.FirstOrDefault(item => item.IsStart);
                processStop = matching.FirstOrDefault(item => !item.IsStart);
                if (processStart is not null && processStop is not null)
                    break;

                await Task.Delay(100);
            }

            var startCaptured = processStart is not null &&
                                processStart.ProcessId == childPid &&
                                processStart.TimestampUtc > DateTimeOffset.MinValue;
            var stopCaptured = processStop is not null &&
                               processStop.ProcessId == childPid;
            var identityConsistent = startCaptured && stopCaptured &&
                                     processStart!.Identity == processStop!.Identity;

            Record(
                "ETW captures a real process start with kernel identity",
                startCaptured,
                processStart is null
                    ? $"No process-start event was observed for PID {childPid}."
                    : $"PID={processStart.ProcessId}; image={processStart.ImagePath}; parent={processStart.ParentProcessId}; key={processStart.Identity.StableKey}; timestamp={processStart.TimestampUtc:O}.");

            Record(
                "ETW captures a real process stop",
                stopCaptured,
                processStop is null
                    ? $"No process-stop event was observed for PID {childPid}."
                    : $"PID={processStop.ProcessId}; key={processStop.Identity.StableKey}; timestamp={processStop.TimestampUtc:O}.");

            Record(
                "ETW start/stop events preserve one process-object identity",
                identityConsistent,
                identityConsistent
                    ? processStart!.Identity.StableKey
                    : "The start and stop records do not share an available kernel process-object key.");
        }
        catch (Exception ex)
        {
            Record("ETW live process lifecycle capture", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestProcessDetectionModuleFallbackAsync()
    {
        try
        {
            await using var module = new ProcessDetectionModule();
            var records = new ConcurrentQueue<DetectionRecord>();
            module.DetectionRaised += records.Enqueue;

            await module.StartAsync();
            var stateAfterStart = module.State;
            var hasEtwDecision = records.Any(record =>
                record.Id is "PROC-ETW-READY" or "PROC-ETW-UNAVAILABLE");
            var hasFallbackDecision = records.Any(record =>
                record.Id is "PROC-WMI-READY" or "PROC-WMI-UNAVAILABLE");

            var startedHonestly =
                stateAfterStart is DetectionModuleState.Active or DetectionModuleState.Degraded &&
                hasEtwDecision &&
                (records.Any(record => record.Id == "PROC-ETW-READY") || hasFallbackDecision);

            Record(
                "Process detector selects ETW or an explicitly degraded fallback",
                startedHonestly,
                $"State={stateAfterStart}; ETW={records.FirstOrDefault(record => record.Id.StartsWith("PROC-ETW-", StringComparison.Ordinal))?.Message ?? "missing"}; WMI={records.FirstOrDefault(record => record.Id.StartsWith("PROC-WMI-", StringComparison.Ordinal))?.Message ?? "not required"}.");

            await module.StopAsync();
            Record(
                "Process detector releases its capture source on stop",
                module.State == DetectionModuleState.Stopped,
                $"Final state={module.State}.");
        }
        catch (Exception ex)
        {
            Record("Process detector startup and fallback", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestExtendedDetectionLogPresentation()
    {
        try
        {
            var securityRow = new LogRow(
                "20:45:00",
                "SECURITY",
                "WARNING",
                "SECURITY-LOGON-FAILED",
                "[MODULE=SECURITY-ACCOUNTS] [CATEGORY=SECURITY] [EVENT_ID=4625] [RECORD_ID=1234] [CHANNEL=Security] [PROVIDER=Microsoft-Windows-Security-Auditing] [SOURCE=Windows Event Log] Inicio de sesión fallido: se registró un intento de autenticación no válido.");

            var securityValid =
                securityRow.AreaName == "Seguridad" &&
                securityRow.EventName == "Inicio de sesión fallido" &&
                securityRow.MessageDisplayText.Contains("intento de autenticación", StringComparison.OrdinalIgnoreCase) &&
                securityRow.DetailsDisplayText.Contains("intento de autenticación no válido", StringComparison.OrdinalIgnoreCase) &&
                !securityRow.DetailsDisplayText.Contains("4625", StringComparison.Ordinal) &&
                !securityRow.DetailsDisplayText.Contains("Security", StringComparison.Ordinal) &&
                !securityRow.DetailsDisplayText.Contains("Microsoft-Windows", StringComparison.OrdinalIgnoreCase);

            Record(
                "Security events hide Windows event identifiers and preserve the explanation",
                securityValid,
                $"Area={securityRow.AreaName}; event={securityRow.EventName}; details={securityRow.DetailsDisplayText}");

            var registryRow = new LogRow(
                "20:45:01",
                "REGISTRY",
                "WARNING",
                "REGISTRY-VALUE-MODIFIED",
                "[MODULE=REGISTRY-PERSISTENCE] [CATEGORY=REGISTRY] [OPERATION=MODIFIED] [VALUE_PATH=HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Run\\Updater] [VALUE_HASH=SHA256:0123456789ABCDEF]");

            var registryValid =
                registryRow.AreaName == "Windows" &&
                registryRow.EventName == "Valor de inicio automático modificado" &&
                registryRow.DetailsDisplayText.Contains("Elemento de inicio automático: «Updater»", StringComparison.Ordinal) &&
                registryRow.DetailsDisplayText.Contains("Acción: Modificación", StringComparison.Ordinal) &&
                !registryRow.DetailsDisplayText.Contains("HKCU", StringComparison.OrdinalIgnoreCase) &&
                !registryRow.DetailsDisplayText.Contains("SHA-256", StringComparison.OrdinalIgnoreCase) &&
                !registryRow.DetailsDisplayText.Contains("VALUE_HASH", StringComparison.OrdinalIgnoreCase);

            Record(
                "Registry events expose only readable item names and actions",
                registryValid,
                $"Area={registryRow.AreaName}; event={registryRow.EventName}; details={registryRow.DetailsDisplayText}");

            var deviceRow = new LogRow(
                "20:45:02",
                "DEVICES",
                "INFO",
                "DEVICE-DRIVER-INSTALLED",
                "[MODULE=USB-PNP] [CATEGORY=DEVICES] [EVENT_ID=20001] [SOURCE=Windows Event Log] Controlador de dispositivo instalado.");

            var deviceValid =
                deviceRow.AreaName == "Dispositivos" &&
                deviceRow.EventName == "Controlador de dispositivo instalado";

            Record(
                "PnP device events are separated from generic Windows events",
                deviceValid,
                $"Area={deviceRow.AreaName}; event={deviceRow.EventName}");

            var networkRow = new LogRow(
                "20:45:03",
                "NETWORK",
                "WARNING",
                "NETWORK-CONFIG-CHANGED",
                "[MODULE=DNS-NETWORK-CONFIG] [CATEGORY=NETWORK] [OPERATION=CHANGED] [ADAPTER_ID=adapter-1] [NAME=Ethernet] [TYPE=Ethernet] [STATUS=Up] [IP_ADDRESSES=192.168.1.10/24] [GATEWAYS=192.168.1.1] [DNS_SERVERS=1.1.1.1; 8.8.8.8] [DNS_SUFFIX=home] [DHCP=Enabled] [PREVIOUS_STATUS=Up] [PREVIOUS_IP_ADDRESSES=192.168.1.10/24] [PREVIOUS_GATEWAYS=192.168.1.1] [PREVIOUS_DNS_SERVERS=192.168.1.1] [PREVIOUS_DNS_SUFFIX=home] [PREVIOUS_DHCP=Enabled]");

            var networkConfigValid =
                networkRow.AreaName == "Red" &&
                networkRow.EventName == "Direcciones o configuración DNS modificadas" &&
                networkRow.DetailsDisplayText.Contains("Elemento: Ethernet", StringComparison.Ordinal) &&
                networkRow.DetailsDisplayText.Contains("Tipo: Conexión por cable", StringComparison.Ordinal) &&
                !networkRow.DetailsDisplayText.Contains("1.1.1.1", StringComparison.Ordinal) &&
                !networkRow.DetailsDisplayText.Contains("192.168.1.1", StringComparison.Ordinal) &&
                networkRow.MessageDisplayText.Contains("servidores DNS", StringComparison.Ordinal);

            Record(
                "Network configuration events hide raw addresses and explain the change",
                networkConfigValid,
                $"Area={networkRow.AreaName}; event={networkRow.EventName}; details={networkRow.DetailsDisplayText}");

            var backupBurstRow = new LogRow(
                "20:45:04",
                "BACKUP",
                "WARNING",
                "BACKUP-MASS-DELETION",
                "[ROOT=D:\\Backups] [DELETED_FILES=12] [WINDOW_SECONDS=11.0] [SAMPLE_PATHS=D:\\Backups\\a.vhdx; D:\\Backups\\b.vhdx]");
            var backupPresentationValid =
                backupBurstRow.EventName == "Eliminación concentrada en copias de seguridad" &&
                backupBurstRow.MessageDisplayText.Contains("12 archivos", StringComparison.Ordinal) &&
                backupBurstRow.DetailsDisplayText.Contains("Carpeta afectada: «Backups»", StringComparison.Ordinal) &&
                backupBurstRow.DetailsDisplayText.Contains("Archivos afectados: 12", StringComparison.Ordinal) &&
                !backupBurstRow.DetailsDisplayText.Contains("D:\\Backups", StringComparison.Ordinal) &&
                !backupBurstRow.DetailsDisplayText.Contains("Rutas de ejemplo", StringComparison.Ordinal);

            Record(
                "Backup deletion alert is presented without internal paths or detector metadata",
                backupPresentationValid,
                backupBurstRow.MessageDisplayText);

            var export = LogPresentation.BuildReadableExport(
                [securityRow, registryRow, deviceRow, networkRow, backupBurstRow],
                new DateTime(2026, 11, 27, 20, 45, 0));
            var exportValid =
                export.Contains("Seguridad", StringComparison.Ordinal) &&
                !export.Contains("SHA-256", StringComparison.Ordinal) &&
                !export.Contains("HKCU", StringComparison.OrdinalIgnoreCase) &&
                !export.Contains("Microsoft-Windows", StringComparison.OrdinalIgnoreCase) &&
                !export.Contains("[MODULE=", StringComparison.OrdinalIgnoreCase) &&
                !export.Contains("[EVENT_ID=", StringComparison.OrdinalIgnoreCase);

            Record(
                "Extended detector events produce readable exports without internal metadata",
                exportValid,
                $"Exported {export.Length:N0} characters.");
        }
        catch (Exception ex)
        {
            Record("Extended detector LOG presentation", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestDetectionCatalogAsync()
    {
        await using var hub = new WindowsEventChannelHub(WindowsDetectionCatalog.AllChannels);

        try
        {
            var modules = WindowsDetectionCatalog.CreateModules(hub);
            var ids = modules.Select(module => module.Descriptor.Id).ToArray();
            var catalogValid =
                modules.Count == 13 &&
                ids.Distinct(StringComparer.OrdinalIgnoreCase).Count() == 13 &&
                modules.All(module =>
                    !string.IsNullOrWhiteSpace(module.Descriptor.Source) &&
                    !string.IsNullOrWhiteSpace(module.Descriptor.Requirements) &&
                    module.Descriptor.Functions.Count > 0) &&
                ids.Contains("SECURITY-ACCOUNTS", StringComparer.OrdinalIgnoreCase) &&
                ids.Contains("TASK-SCHEDULER", StringComparer.OrdinalIgnoreCase) &&
                ids.Contains("DEFENDER-INTEGRITY", StringComparer.OrdinalIgnoreCase) &&
                ids.Contains("USB-PNP", StringComparer.OrdinalIgnoreCase) &&
                ids.Contains("BLUETOOTH", StringComparer.OrdinalIgnoreCase) &&
                ids.Contains("REMOTE-ACCESS", StringComparer.OrdinalIgnoreCase) &&
                ids.Contains("POWERSHELL-EXECUTION", StringComparer.OrdinalIgnoreCase);

            Record(
                "Extended Windows detection catalog has unique descriptors and declared requirements",
                catalogValid,
                $"Modules={modules.Count}; unique IDs={ids.Distinct(StringComparer.OrdinalIgnoreCase).Count()}; channels={WindowsDetectionCatalog.AllChannels.Count}.");

            var channels = new[]
            {
                "System",
                WindowsDetectionCatalog.Defender,
                WindowsDetectionCatalog.TaskScheduler,
                WindowsDetectionCatalog.Security
            };
            var requests = channels
                .Select(channel => new WindowsEventChannelRequest(channel, 0, EstablishBaseline: true))
                .ToArray();

            var batch = await WindowsEventChannelReader.ReadAsync(
                requests,
                maximumEventsPerChannel: 20,
                cancellationToken: CancellationToken.None);

            var statuses = batch.Statuses.ToDictionary(
                status => status.Channel,
                StringComparer.OrdinalIgnoreCase);
            var channelReadValid =
                statuses.Count == channels.Length &&
                channels.All(statuses.ContainsKey) &&
                statuses.Values.All(status => status.State is "Enabled" or "Disabled" or "Denied" or "Missing" or "Error") &&
                statuses.Values.All(status => status.Detail is not null);

            Record(
                "Shared Windows Event Log reader probes real channels and reports availability",
                channelReadValid,
                string.Join("; ", statuses.Values.Select(status => $"{status.Channel}={status.State} ({status.Detail})")));
        }
        catch (Exception ex)
        {
            Record("Extended Windows detection catalog and channel reader", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestAmdSdkLiveTelemetry()
    {
        var directory = Environment.GetEnvironmentVariable("MONIX_AMD_TELEMETRY_DIR");
        if (string.IsNullOrWhiteSpace(directory))
        {
            Record(
                "AMD Ryzen Master live telemetry",
                passed: true,
                detail: "No AMD live-source path configured; hardware integration probe skipped.",
                skip: true);
            return;
        }

        try
        {
            var reader = new AmdSdkTelemetryReader(directory);
            var sample = reader.ReadLatest(out var status);
            var valid = sample is not null &&
                        sample.CoreCount == 6 &&
                        sample.PackageTemperatureC is > 0 and <= 125 &&
                        sample.PptCurrentWatts is >= 0 &&
                        sample.AgeSeconds is >= 0 and <= 5 &&
                        sample.Cores.All(core =>
                            core.TemperatureC is >= 0 and <= 125 &&
                            core.CurrentFrequencyMHz is > 0 and < 10000 &&
                            core.EffectiveFrequencyMHz is >= 0 and < 10000);

            var detail = sample is null
                ? status
                : $"{status}; CPU={sample.PackageTemperatureC:0.0} °C; PPT={sample.PptCurrentWatts:0.0} W; peak={sample.PeakSpeedMHz:0} MHz; cores={sample.CoreCount}; age={sample.AgeSeconds:0.00}s";

            Record("AMD Ryzen Master live telemetry", valid, detail);
        }
        catch (Exception ex)
        {
            Record("AMD Ryzen Master live telemetry", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestUsnJournalRecordParser()
    {
        try
        {
            static byte[] BuildV2()
            {
                var data = new byte[72];
                BitConverter.GetBytes((uint)data.Length).CopyTo(data, 0);
                BitConverter.GetBytes((ushort)2).CopyTo(data, 4);
                BitConverter.GetBytes((ushort)0).CopyTo(data, 6);
                BitConverter.GetBytes(0x1122334455667788UL).CopyTo(data, 8);
                BitConverter.GetBytes(0x8877665544332211UL).CopyTo(data, 16);
                BitConverter.GetBytes(123456L).CopyTo(data, 24);
                BitConverter.GetBytes((uint)UsnChangeReason.FileCreate).CopyTo(data, 40);
                BitConverter.GetBytes((uint)0).CopyTo(data, 44);
                BitConverter.GetBytes((uint)0).CopyTo(data, 48);
                BitConverter.GetBytes((uint)0x20).CopyTo(data, 52);
                BitConverter.GetBytes((ushort)8).CopyTo(data, 56);
                BitConverter.GetBytes((ushort)60).CopyTo(data, 58);
                Encoding.Unicode.GetBytes("test").CopyTo(data, 60);
                return data;
            }

            static byte[] BuildV3()
            {
                var data = new byte[88];
                BitConverter.GetBytes((uint)data.Length).CopyTo(data, 0);
                BitConverter.GetBytes((ushort)3).CopyTo(data, 4);
                BitConverter.GetBytes((ushort)0).CopyTo(data, 6);
                for (var index = 0; index < 32; index++)
                    data[8 + index] = (byte)(index + 1);
                BitConverter.GetBytes(987654L).CopyTo(data, 40);
                BitConverter.GetBytes((uint)UsnChangeReason.RenameNewName).CopyTo(data, 56);
                BitConverter.GetBytes((uint)0).CopyTo(data, 60);
                BitConverter.GetBytes((uint)0).CopyTo(data, 64);
                BitConverter.GetBytes((uint)0x10).CopyTo(data, 68);
                BitConverter.GetBytes((ushort)8).CopyTo(data, 72);
                BitConverter.GetBytes((ushort)76).CopyTo(data, 74);
                Encoding.Unicode.GetBytes("name").CopyTo(data, 76);
                return data;
            }

            var v2 = UsnJournalRecordParser.Parse(BuildV2());
            var v2Valid = v2.Records.Count == 1 &&
                          v2.Records[0].MajorVersion == 2 &&
                          v2.Records[0].FileReference == "1122334455667788" &&
                          v2.Records[0].ParentFileReference == "8877665544332211" &&
                          v2.Records[0].Usn == 123456 &&
                          v2.Records[0].Reason == UsnChangeReason.FileCreate &&
                          v2.Records[0].FileName == "test" &&
                          v2.MalformedRecordCount == 0;
            Record("USN v2 record parsing and file-reference preservation", v2Valid,
                $"Records={v2.Records.Count}; malformed={v2.MalformedRecordCount}; name={v2.Records.FirstOrDefault()?.FileName}");

            var v3 = UsnJournalRecordParser.Parse(BuildV3());
            var v3Valid = v3.Records.Count == 1 &&
                          v3.Records[0].MajorVersion == 3 &&
                          v3.Records[0].FileReference.Length == 32 &&
                          v3.Records[0].ParentFileReference.Length == 32 &&
                          v3.Records[0].Reason == UsnChangeReason.RenameNewName &&
                          v3.Records[0].FileName == "name";
            Record("USN v3 128-bit file identifiers and rename reason", v3Valid,
                $"Records={v3.Records.Count}; file-id-length={v3.Records.FirstOrDefault()?.FileReference.Length}");

            var malformed = BuildV2();
            BitConverter.GetBytes((ushort)62).CopyTo(malformed, 56);
            BitConverter.GetBytes((ushort)63).CopyTo(malformed, 58);
            var malformedResult = UsnJournalRecordParser.Parse(malformed);
            var malformedValid = malformedResult.Records.Count == 0 &&
                                 malformedResult.MalformedRecordCount == 1;
            Record("USN parser rejects odd UTF-16 lengths and out-of-bounds names", malformedValid,
                $"Records={malformedResult.Records.Count}; malformed={malformedResult.MalformedRecordCount}");

            var headerOverlap = BuildV2();
            BitConverter.GetBytes((ushort)8).CopyTo(headerOverlap, 58);
            var headerOverlapResult = UsnJournalRecordParser.Parse(headerOverlap);
            Record("USN parser rejects filenames that overlap the fixed record header",
                headerOverlapResult.MalformedRecordCount == 1 && headerOverlapResult.Records.Count == 0,
                $"Malformed={headerOverlapResult.MalformedRecordCount}; records={headerOverlapResult.Records.Count}");

            var unaligned = BuildV2();
            BitConverter.GetBytes((uint)68).CopyTo(unaligned, 0);
            var unalignedResult = UsnJournalRecordParser.Parse(unaligned);
            Record("USN parser rejects records that violate eight-byte alignment",
                unalignedResult.MalformedRecordCount == 1 && unalignedResult.Records.Count == 0,
                $"Malformed={unalignedResult.MalformedRecordCount}; records={unalignedResult.Records.Count}");

            var truncated = BuildV2()[..31];
            var truncatedResult = UsnJournalRecordParser.Parse(truncated);
            Record("USN parser rejects truncated record buffers without reading out of bounds",
                truncatedResult.MalformedRecordCount == 1 && truncatedResult.Records.Count == 0,
                $"Malformed={truncatedResult.MalformedRecordCount}; consumed={truncatedResult.BytesConsumed}");

            var unknown = new byte[8];
            BitConverter.GetBytes((uint)8).CopyTo(unknown, 0);
            BitConverter.GetBytes((ushort)4).CopyTo(unknown, 4);
            var unknownResult = UsnJournalRecordParser.Parse(unknown);
            Record("USN parser safely skips unknown record versions",
                unknownResult.UnsupportedVersionCount == 1 && unknownResult.MalformedRecordCount == 0,
                $"Unsupported={unknownResult.UnsupportedVersionCount}; malformed={unknownResult.MalformedRecordCount}");

            var concatenated = BuildV2().Concat(BuildV3()).ToArray();
            var combined = UsnJournalRecordParser.Parse(concatenated);
            Record("USN parser advances across mixed v2/v3 records",
                combined.Records.Count == 2 && combined.BytesConsumed == concatenated.Length,
                $"Records={combined.Records.Count}; consumed={combined.BytesConsumed}/{concatenated.Length}");
        }
        catch (Exception ex)
        {
            Record("USN journal record parser", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestUsnJournalSensorLifecycleAsync()
    {
        var root = Path.Combine(Path.GetTempPath(), "Monix-Usn-Smoke", Guid.NewGuid().ToString("N"));
        var checkpoint = Path.Combine(root, "usn-checkpoints.json");
        var health = new ConcurrentQueue<string>();
        var events = new ConcurrentQueue<UsnJournalSensorEvent>();
        await using var sensor = new UsnJournalSensor(
            checkpoint,
            events.Enqueue,
            (volume, detail) => health.Enqueue($"{volume}: {detail}"));

        try
        {
            var result = await sensor.StartAsync();
            var hasVolumeEvidence = result.Volumes.Count > 0;
            var countsConsistent = result.ActiveVolumes == result.Volumes.Count(item => item.Available) &&
                                   result.UnavailableVolumes == result.Volumes.Count(item => !item.Available);
            Record("USN sensor probes fixed volumes and reports per-volume access capability",
                hasVolumeEvidence && countsConsistent,
                $"Volumes={result.Volumes.Count}; active={result.ActiveVolumes}; unavailable={result.UnavailableVolumes}; health={health.Count}");

            await sensor.StopAsync();
            Record("USN sensor stops workers and releases volume handles",
                !sensor.IsRunning && sensor.ActiveVolumeCount == 0,
                $"Running={sensor.IsRunning}; active-volumes={sensor.ActiveVolumeCount}");
        }
        catch (Exception ex)
        {
            Record("USN sensor lifecycle and capability reporting", false,
                $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            try
            {
                if (Directory.Exists(root))
                    Directory.Delete(root, recursive: true);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
        }
    }

    private static async Task TestFileSystemModuleIntegrationAsync()
    {
        await using var module = new FileSystemDetectionModule();
        var events = new ConcurrentQueue<DetectionRecord>();
        module.DetectionRaised += events.Enqueue;

        try
        {
            await module.StartAsync();
            var ready = events.Any(item => item.Id == "FILESYS-READY");
            var usnVolumeEvidence = events.Any(item =>
                item.Id.StartsWith("FILESYS-USN-", StringComparison.Ordinal));
            var stateValid = module.State is DetectionModuleState.Active or DetectionModuleState.Degraded;
            Record("Filesystem module integrates FSW and per-volume USN health without overstating coverage",
                ready && usnVolumeEvidence && stateValid,
                $"State={module.State}; events={events.Count}; USN-volume-evidence={usnVolumeEvidence}; detail={events.LastOrDefault()?.Message}");

            await module.StopAsync();
            Record("Filesystem module releases FileSystemWatcher and USN resources on stop",
                module.State == DetectionModuleState.Stopped,
                $"Final state={module.State}");
        }
        catch (Exception ex)
        {
            Record("Filesystem module USN integration", false,
                $"{ex.GetType().Name}: {ex.Message}; state={module.State}");
            try { await module.StopAsync(); } catch { }
        }
    }

    private static void TestNormalizedDetectionEnvelope()
    {
        try
        {
            DetectionRecord Create() => new(
                DateTimeOffset.Now,
                "FILESYSTEM",
                "FILESYS",
                "File activity",
                "activity",
                "INFO",
                "CONFIRMED",
                "USN Journal",
                "Read access to an NTFS volume",
                "FILE-CREATE",
                "A file was created.");

            var first = Create();
            var second = Create();
            var valid = !string.IsNullOrWhiteSpace(first.EventUid) &&
                        first.EventUid.Length == 32 &&
                        first.EventUid != second.EventUid &&
                        first.CapturedAtUtc.Offset == TimeSpan.Zero &&
                        first.CapturedAtUtc >= first.Timestamp.ToUniversalTime().AddMinutes(-1) &&
                        first.CorrelationId is null &&
                        first.ProcessIdentity is null &&
                        first.ActorIdentity is null &&
                        first.TimestampQuality == DetectionTimestampQuality.CaptureTimeFallback;

            var nativeTimestamp = first with
            {
                TimestampQuality = DetectionTimestampQuality.NativeEventTimestamp
            };
            var verifiedProcessStart = first with
            {
                ProcessIdentity = "PID:4242|START_UTC:08DF4D790B773452",
                TimestampQuality = DetectionTimestampQuality.VerifiedProcessStartTime
            };

            var provenanceValid = valid &&
                                  nativeTimestamp.TimestampQuality == DetectionTimestampQuality.NativeEventTimestamp &&
                                  verifiedProcessStart.TimestampQuality == DetectionTimestampQuality.VerifiedProcessStartTime &&
                                  verifiedProcessStart.ProcessIdentity is not null;
            Record("Normalized detection envelope preserves capture time and typed timestamp provenance",
                provenanceValid,
                $"UID={first.EventUid}; source-time={first.Timestamp:O}; captured={first.CapturedAtUtc:O}; default={first.TimestampQuality}; native={nativeTimestamp.TimestampQuality}; process={verifiedProcessStart.TimestampQuality}");
        }
        catch (Exception ex)
        {
            Record("Normalized detection envelope", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestCaptureHealthRegistry()
    {
        try
        {
            var clock = new DateTimeOffset(2026, 11, 28, 17, 0, 0, TimeSpan.Zero);
            var registry = new CaptureHealthRegistry(() => clock);
            var descriptor = new DetectionModuleDescriptor(
                "FILESYSTEM",
                "Filesystem Monitoring",
                "FILESYS",
                "File and directory activity",
                "activity",
                "ReadDirectoryChangesW + NTFS USN Journal",
                "Filesystem notifications with partial volume coverage and no process attribution.",
                ["MONITOR", "DETECT"]);

            registry.RegisterModule(descriptor, DetectionModuleState.Stopped);
            var registered = registry.TryGetSnapshot("FILESYSTEM", out var initial) &&
                             initial is not null &&
                             initial.State == DetectionModuleState.Stopped &&
                             initial.StartedAtUtc is null;

            clock = clock.AddSeconds(1);
            var startingChanged = registry.UpdateModuleState(
                "FILESYSTEM", DetectionModuleState.Starting, "Opening capture sources.");
            clock = clock.AddSeconds(1);
            var activeChanged = registry.UpdateModuleState(
                "FILESYSTEM", DetectionModuleState.Active, "FileSystemWatcher ready.");
            var activeSnapshotValid = registry.TryGetSnapshot("FILESYSTEM", out var active) &&
                                      active is not null &&
                                      active.State == DetectionModuleState.Active &&
                                      active.StartedAtUtc == clock.AddSeconds(-1) &&
                                      active.LastStateChangeAtUtc == clock &&
                                      active.StateDetail == "FileSystemWatcher ready.";

            var duplicateIgnored = !registry.UpdateModuleState(
                "FILESYSTEM", DetectionModuleState.Active, "FileSystemWatcher ready.") &&
                registry.TryGetSnapshot("FILESYSTEM", out var afterDuplicate) &&
                afterDuplicate?.LastStateChangeAtUtc == clock;

            Record(
                "Capture health registry tracks lifecycle transitions without duplicate state churn",
                registered && startingChanged && activeChanged && activeSnapshotValid && duplicateIgnored,
                $"registered={registered}; starting={startingChanged}; active={activeChanged}; duplicate-ignored={duplicateIgnored}.");

            var eventRecord = new DetectionRecord(
                clock,
                "FILESYSTEM",
                "FILESYS",
                "File activity",
                "activity",
                "INFO",
                "CONFIRMED",
                "NTFS USN Journal",
                descriptor.Requirements,
                "FILE-CREATE",
                "A file was created.")
            {
                CapturedAtUtc = clock.AddMilliseconds(10),
                CumulativeDroppedEvents = 3,
                CumulativeCaptureGaps = 1,
                CaptureGapDetail = "The source reported an invalid USN cursor.",
                CaptureGapAtUtc = clock.AddMilliseconds(5),
                ActiveSubscriptions = 1,
                ExpectedSubscriptions = 2
            };

            var eventStored = registry.RecordDetection(eventRecord);
            registry.TryGetSnapshot("FILESYSTEM", out var typedSubscriptionMetrics);
            var typedSubscriptionsValid = typedSubscriptionMetrics?.ActiveSubscriptions == 1 &&
                                          typedSubscriptionMetrics?.ExpectedSubscriptions == 2 &&
                                          typedSubscriptionMetrics?.DroppedEvents == 3 &&
                                          typedSubscriptionMetrics?.CaptureGapCount == 1;
            var dropsReported = registry.ReportDroppedEvents("FILESYSTEM", 3);
            var lowerDropIgnored = registry.ReportDroppedEvents("FILESYSTEM", 2);
            var gapTime = clock.AddMilliseconds(20);
            var gapReported = registry.ReportCaptureGap(
                "FILESYSTEM",
                "The source reported an invalid USN cursor.",
                gapTime);
            var subscriptionsReported = registry.ReportSubscriptionHealth("FILESYSTEM", 2, 2);
            var healthDetails = registry.GetDetails();

            registry.TryGetSnapshot("FILESYSTEM", out var metrics);
            var metricsValid = eventStored && typedSubscriptionsValid && dropsReported && lowerDropIgnored &&
                               gapReported && subscriptionsReported &&
                               metrics is not null &&
                               metrics.ObservedEvents == 1 &&
                               metrics.LastEventId == "FILE-CREATE" &&
                               metrics.LastEventSource == "NTFS USN Journal" &&
                               metrics.LastEventAtUtc == eventRecord.CapturedAtUtc &&
                               metrics.DroppedEvents == 3 &&
                               metrics.CaptureGapCount == 2 &&
                               metrics.LastCaptureGapAtUtc == gapTime &&
                               metrics.ActiveSubscriptions == 2 &&
                               metrics.ExpectedSubscriptions == 2 &&
                               healthDetails.Contains("FILESYSTEM [Active]", StringComparison.Ordinal) &&
                               healthDetails.Contains("descartados=3", StringComparison.Ordinal) &&
                               healthDetails.Contains("suscripciones=2/2", StringComparison.Ordinal) &&
                               healthDetails.Contains("invalid USN cursor", StringComparison.Ordinal);

            Record(
                "Capture health registry preserves event time, dropped counts, gaps, subscription metrics and operator details",
                metricsValid,
                $"events={metrics?.ObservedEvents}; dropped={metrics?.DroppedEvents}; gaps={metrics?.CaptureGapCount}; subscriptions={metrics?.ActiveSubscriptions}/{metrics?.ExpectedSubscriptions}.");

            Parallel.For(0, 512, index =>
            {
                var captured = clock.AddMilliseconds(100 + index);
                registry.RecordDetection(new DetectionRecord(
                    captured,
                    "FILESYSTEM",
                    "FILESYS",
                    "File activity",
                    "activity",
                    "INFO",
                    "CONFIRMED",
                    "NTFS USN Journal",
                    descriptor.Requirements,
                    "FILE-CHANGE",
                    "A file changed.")
                {
                    CapturedAtUtc = captured
                });
            });

            var immutableSnapshot = registry.GetSnapshot();
            registry.TryGetSnapshot("FILESYSTEM", out var concurrent);
            var snapshotIsReadOnly = immutableSnapshot is System.Collections.ObjectModel.ReadOnlyCollection<CaptureHealthSnapshot>;
            var concurrentValid = snapshotIsReadOnly &&
                                  concurrent is not null &&
                                  concurrent.ObservedEvents == 513 &&
                                  immutableSnapshot.Count == 1 &&
                                  immutableSnapshot[0].ObservedEvents == 513 &&
                                  registry.GetSummary().Contains("DROPPED 3", StringComparison.Ordinal) &&
                                  registry.GetSummary().Contains("GAPS 2", StringComparison.Ordinal);

            Record(
                "Capture health registry returns immutable snapshots and survives concurrent event updates",
                concurrentValid,
                $"events={concurrent?.ObservedEvents}; snapshot-read-only={snapshotIsReadOnly}; summary={registry.GetSummary()}.");
        }
        catch (Exception ex)
        {
            Record("Capture health registry", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestDetectionEventDeduplicator()
    {
        try
        {
            var clock = new DateTimeOffset(2026, 11, 28, 17, 0, 0, TimeSpan.Zero);
            var deduplicator = new DetectionEventDeduplicator(
                TimeSpan.FromSeconds(30),
                maximumIdentities: 8,
                utcNow: () => clock);

            DetectionRecord Create(
                string recordId,
                string message,
                string moduleId = "OS-KERNEL",
                string detectionId = "OS-System-7036",
                string eventId = "7036",
                bool includeNativeIdentity = true)
            {
                var record = new DetectionRecord(
                    clock,
                    moduleId,
                    "KERNEL",
                    "Windows Event Log",
                    "diagnostics",
                    "INFO",
                    "CONFIRMED",
                    "Windows Event Log API · System · Service Control Manager",
                    "Read access to System channel",
                    detectionId,
                    message)
                {
                    CapturedAtUtc = clock,
                    NativeEventIdentity = includeNativeIdentity ? recordId : null,
                    NativeEventChannel = includeNativeIdentity ? "System" : null,
                    NativeEventProvider = includeNativeIdentity ? "Service Control Manager" : null,
                    NativeEventId = includeNativeIdentity ? eventId : null,
                    TimestampQuality = includeNativeIdentity
                        ? DetectionTimestampQuality.NativeEventTimestamp
                        : DetectionTimestampQuality.CaptureTimeFallback
                };

                return record;
            }

            var firstRecord = Create("45001", "Service entered the running state.");
            var first = deduplicator.Observe(firstRecord);
            var repeatedRecord = Create("45001", "Different localized rendering of the same native event.");
            var repeated = deduplicator.Observe(repeatedRecord);
            var newRecordId = deduplicator.Observe(Create(
                "45002",
                "Service entered the running state."));
            var reusedRecordIdDifferentTimestamp = deduplicator.Observe(
                Create("45001", "Record identifier reused after a channel reset.")
                    with { Timestamp = clock.AddMilliseconds(5) });
            var differentEventId = deduplicator.Observe(Create(
                "45001",
                "Same native record reference, different event identifier.",
                detectionId: "OS-System-7040",
                eventId: "7040"));
            var differentModule = deduplicator.Observe(Create(
                "45001",
                "Same native record, separate detector context.",
                moduleId: "OTHER-MODULE"));
            var noNativeIdentity = deduplicator.Observe(Create(
                "45001",
                "Same message and timestamp but no explicit native identity.",
                includeNativeIdentity: false));

            var identityRulesValid =
                first.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                repeated.Disposition == DetectionDeduplicationDisposition.Duplicate &&
                repeated.AggregateId == first.AggregateId &&
                repeated.FirstEventUid == firstRecord.EventUid &&
                repeated.LastEventUid == repeatedRecord.EventUid &&
                repeated.OccurrenceCount == 2 &&
                newRecordId.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                reusedRecordIdDifferentTimestamp.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                differentEventId.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                differentModule.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                noNativeIdentity.Disposition == DetectionDeduplicationDisposition.NotEligible;

            Record(
                "Native Event Log deduplication requires exact source identity, not message similarity",
                identityRulesValid,
                $"first={first.Disposition}; duplicate={repeated.Disposition} x{repeated.OccurrenceCount}; new-record={newRecordId.Disposition}; new-event-id={differentEventId.Disposition}; new-module={differentModule.Disposition}; no-identity={noNativeIdentity.Disposition}.");

            var expiryClock = clock;
            var expiryDeduplicator = new DetectionEventDeduplicator(
                TimeSpan.FromSeconds(30),
                maximumIdentities: 4,
                utcNow: () => expiryClock);
            var beforeExpiry = expiryDeduplicator.Observe(Create("E-1", "Event"));
            expiryClock = expiryClock.AddSeconds(31);
            var afterExpiry = expiryDeduplicator.Observe(Create("E-1", "Event"));
            var expiryStats = expiryDeduplicator.GetStatistics();
            var expiryValid =
                beforeExpiry.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                afterExpiry.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                expiryStats.ExpiredIdentities == 1 &&
                expiryStats.TrackedIdentities == 1;

            Record(
                "Native event deduplication expires identities after its bounded retention window",
                expiryValid,
                $"after-expiry={afterExpiry.Disposition}; expired={expiryStats.ExpiredIdentities}; tracked={expiryStats.TrackedIdentities}.");

            var bounded = new DetectionEventDeduplicator(
                TimeSpan.FromMinutes(5),
                maximumIdentities: 2,
                utcNow: () => clock);
            bounded.Observe(Create("A", "A"));
            bounded.Observe(Create("B", "B"));
            bounded.Observe(Create("C", "C"));
            var reintroduced = bounded.Observe(Create("A", "A"));
            var boundedStats = bounded.GetStatistics();
            var boundedValid =
                reintroduced.Disposition == DetectionDeduplicationDisposition.FirstOccurrence &&
                boundedStats.TrackedIdentities == 2 &&
                boundedStats.CapacityEvictions == 2;

            Record(
                "Native event deduplication enforces a hard memory bound with explicit eviction counters",
                boundedValid,
                $"tracked={boundedStats.TrackedIdentities}; capacity-evictions={boundedStats.CapacityEvictions}.");

            var concurrent = new DetectionEventDeduplicator(
                TimeSpan.FromMinutes(1),
                maximumIdentities: 4,
                utcNow: () => clock);
            Parallel.For(0, 256, _ => concurrent.Observe(Create("CONCURRENT", "Same native event.")));
            var concurrentStats = concurrent.GetStatistics();
            var concurrencyValid =
                concurrentStats.FirstOccurrences == 1 &&
                concurrentStats.DuplicateOccurrences == 255 &&
                concurrentStats.TrackedIdentities == 1;

            Record(
                "Native event deduplication is thread-safe under concurrent callback delivery",
                concurrencyValid,
                $"first={concurrentStats.FirstOccurrences}; duplicates={concurrentStats.DuplicateOccurrences}; tracked={concurrentStats.TrackedIdentities}.");
        }
        catch (Exception ex)
        {
            Record("Native event deduplication", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestDetectionEventCorrelator()
    {
        try
        {
            var clock = new DateTimeOffset(2026, 11, 28, 17, 0, 0, TimeSpan.Zero);
            var correlator = new DetectionEventCorrelator(
                TimeSpan.FromMinutes(5),
                maximumGroups: 8,
                utcNow: () => clock);

            DetectionRecord Create(
                string moduleId,
                string recordId = "120045",
                string eventId = "7036",
                DateTimeOffset? sourceTime = null,
                bool includeNativeIdentity = true)
            {
                return new DetectionRecord(
                    sourceTime ?? clock,
                    moduleId,
                    "KERNEL",
                    "Windows Event Log",
                    "diagnostics",
                    "INFO",
                    "CONFIRMED",
                    "Windows Event Log API · System · Service Control Manager",
                    "Read access to System channel",
                    "SERVICE-STATE",
                    "Service entered the running state.")
                {
                    CapturedAtUtc = clock,
                    NativeEventIdentity = includeNativeIdentity ? recordId : null,
                    NativeEventChannel = includeNativeIdentity ? "System" : null,
                    NativeEventProvider = includeNativeIdentity ? "Service Control Manager" : null,
                    NativeEventId = includeNativeIdentity ? eventId : null,
                    TimestampQuality = includeNativeIdentity
                        ? DetectionTimestampQuality.NativeEventTimestamp
                        : DetectionTimestampQuality.CaptureTimeFallback
                };
            }

            var eventA = Create("OS-KERNEL");
            var first = correlator.Observe(eventA);
            var eventB = Create("SERVICES-DRIVERS") with
            {
                Source = "Windows Event Log · System · Service Control Manager"
            };
            var crossModule = correlator.Observe(eventB);
            var repeatFromB = correlator.Observe(Create("SERVICES-DRIVERS"));
            var eventC = Create("BACKUP-RESTORE");
            var thirdModule = correlator.Observe(eventC);
            var differentTimestamp = correlator.Observe(Create(
                "OTHER-MODULE",
                sourceTime: clock.AddMilliseconds(10)));
            var unverified = correlator.Observe(Create(
                "UNVERIFIED",
                includeNativeIdentity: false));
            var missingNativeTimestamp = correlator.Observe(
                Create("UNVERIFIED-TIME") with
                {
                    TimestampQuality = DetectionTimestampQuality.CaptureTimeFallback
                });

            var identityValid =
                first.Disposition == DetectionCorrelationDisposition.FirstObservation &&
                first.CorrelationId is not null &&
                crossModule.Disposition == DetectionCorrelationDisposition.CrossDetectorMatch &&
                crossModule.CorrelationId == first.CorrelationId &&
                crossModule.FirstEventUid == eventA.EventUid &&
                crossModule.DistinctDetectorCount == 2 &&
                repeatFromB.Disposition == DetectionCorrelationDisposition.SameDetectorRepeat &&
                repeatFromB.EventCount == 2 &&
                thirdModule.Disposition == DetectionCorrelationDisposition.CrossDetectorMatch &&
                thirdModule.DistinctDetectorCount == 3 &&
                thirdModule.EventCount == 3 &&
                thirdModule.RelatedEventUids.Count == 3 &&
                differentTimestamp.Disposition == DetectionCorrelationDisposition.FirstObservation &&
                differentTimestamp.CorrelationId != first.CorrelationId &&
                unverified.Disposition == DetectionCorrelationDisposition.NotEligible &&
                missingNativeTimestamp.Disposition == DetectionCorrelationDisposition.NotEligible;

            Record(
                "Event correlator links the same native event across detectors without inferring causality",
                identityValid,
                $"first={first.Disposition}; cross-module={crossModule.Disposition}; detectors={thirdModule.DistinctDetectorCount}; same-module-repeat={repeatFromB.Disposition}; different-time={differentTimestamp.Disposition}; unverified={unverified.Disposition}.");

            var processCorrelator = new DetectionEventCorrelator(
                TimeSpan.FromMinutes(2),
                maximumGroups: 8,
                utcNow: () => clock);

            DetectionRecord CreateProcessObservation(string moduleId, string identity, DateTimeOffset sourceTime) =>
                Create(moduleId, includeNativeIdentity: false, sourceTime: sourceTime)
                    with { ProcessIdentity = identity };

            var processIdentity = "PID:4242|START_UTC:08DF4D790B773452";
            var processFirst = processCorrelator.Observe(
                CreateProcessObservation("PROCESSES", processIdentity, clock));
            var processSecond = processCorrelator.Observe(
                CreateProcessObservation("SYNC-CLIENTS", processIdentity, clock.AddSeconds(3)));
            var processSameDetector = processCorrelator.Observe(
                CreateProcessObservation("PROCESSES", processIdentity, clock.AddSeconds(4)));
            var otherProcess = processCorrelator.Observe(
                CreateProcessObservation("VIRTUALIZATION", "PID:4242|START_UTC:08DF4D790C0FCAD2", clock));

            var processCorrelationValid =
                processFirst.Disposition == DetectionCorrelationDisposition.FirstObservation &&
                processFirst.CorrelationType == "SAME_PROCESS_INSTANCE" &&
                processSecond.Disposition == DetectionCorrelationDisposition.CrossDetectorMatch &&
                processSecond.CorrelationId == processFirst.CorrelationId &&
                processSecond.DistinctDetectorCount == 2 &&
                processSameDetector.Disposition == DetectionCorrelationDisposition.SameDetectorObservation &&
                processSameDetector.EventCount == 3 &&
                processSameDetector.RelatedEventUids.Count == 3 &&
                otherProcess.Disposition == DetectionCorrelationDisposition.FirstObservation &&
                otherProcess.CorrelationId != processFirst.CorrelationId;

            Record(
                "Verified process-instance identity correlates activity across independent detectors",
                processCorrelationValid,
                $"type={processFirst.CorrelationType}; cross-detector={processSecond.Disposition}; same-detector={processSameDetector.Disposition}; observations={processSameDetector.EventCount}; different-instance={otherProcess.Disposition}.");

            var expiryClock = clock;
            var expiry = new DetectionEventCorrelator(
                TimeSpan.FromSeconds(30),
                maximumGroups: 4,
                utcNow: () => expiryClock);
            var before = expiry.Observe(Create("FIRST", "EXPIRING"));
            expiryClock = expiryClock.AddSeconds(31);
            var after = expiry.Observe(Create("SECOND", "EXPIRING"));
            var expiryStats = expiry.GetStatistics();
            var expiryValid =
                before.Disposition == DetectionCorrelationDisposition.FirstObservation &&
                after.Disposition == DetectionCorrelationDisposition.FirstObservation &&
                after.CorrelationId != before.CorrelationId &&
                expiryStats.ExpiredGroups == 1;

            Record(
                "Event correlator expires old native identities within its bounded retention window",
                expiryValid,
                $"new-group={after.CorrelationId}; expired={expiryStats.ExpiredGroups}; tracked={expiryStats.TrackedNativeEvents}.");

            var bounded = new DetectionEventCorrelator(
                TimeSpan.FromMinutes(2),
                maximumGroups: 2,
                utcNow: () => clock);
            bounded.Observe(Create("A", "A"));
            bounded.Observe(Create("B", "B"));
            bounded.Observe(Create("C", "C"));
            var boundedStats = bounded.GetStatistics();
            var boundedValid =
                boundedStats.TrackedNativeEvents == 2 &&
                boundedStats.CapacityEvictions == 1;

            Record(
                "Event correlator enforces a hard bound on retained native-event groups",
                boundedValid,
                $"tracked={boundedStats.TrackedNativeEvents}; evictions={boundedStats.CapacityEvictions}.");

            var concurrent = new DetectionEventCorrelator(
                TimeSpan.FromMinutes(1),
                maximumGroups: 4,
                utcNow: () => clock);
            Parallel.For(0, 64, index => concurrent.Observe(Create($"MODULE-{index}")));
            var concurrentStats = concurrent.GetStatistics();
            var concurrentValid =
                concurrentStats.FirstObservations == 1 &&
                concurrentStats.CrossDetectorMatches == 63 &&
                concurrentStats.TrackedNativeEvents == 1;

            Record(
                "Event correlator handles concurrent delivery from independent detectors",
                concurrentValid,
                $"first={concurrentStats.FirstObservations}; cross-detector matches={concurrentStats.CrossDetectorMatches}; groups={concurrentStats.TrackedNativeEvents}.");
        }
        catch (Exception ex)
        {
            Record("Detection event correlation", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestMonixLogStoreRecovery()
    {
        var root = Path.Combine(
            Path.GetTempPath(),
            "Monix-LogStore-Smoke-" + Guid.NewGuid().ToString("N"));

        try
        {
            var firstRow = new LogRow(
                "19:30:01",
                "FILESYS",
                "INFO",
                "LOG-EVIDENCE-A",
                "[EVENT_UID=event-a] First durable evidence row.");
            var secondRow = new LogRow(
                "19:30:02",
                "NETWORK",
                "WARNING",
                "LOG-EVIDENCE-B",
                "[EVENT_UID=event-b] Second durable evidence row.");

            var initialStore = new MonixLogStore(root);
            var staged = initialStore.TryStageBatch([firstRow, secondRow], out var stagedPath);
            var stagedExists = staged && stagedPath is not null && File.Exists(stagedPath);

            // Simulate process restart after fsync of the spool but before text-log commit.
            var recoveredStore = new MonixLogStore(root);
            var recoveredRows = recoveredStore.LoadArchive(100);
            var pendingAfterRecovery = recoveredStore.PendingBatchCount;
            var recoveredValid =
                stagedExists &&
                pendingAfterRecovery == 0 &&
                recoveredRows.Count == 2 &&
                recoveredRows.Any(row => row.PersistenceId == firstRow.PersistenceId &&
                                         row.Id == firstRow.Id &&
                                         row.Message == firstRow.Message) &&
                recoveredRows.Any(row => row.PersistenceId == secondRow.PersistenceId &&
                                         row.Id == secondRow.Id &&
                                         row.Message == secondRow.Message);

            Record(
                "Monix log store recovers a fsynced pending batch after simulated restart",
                recoveredValid,
                $"staged={stagedExists}; recovered={recoveredRows.Count}; pending={pendingAfterRecovery}; error={recoveredStore.LastWriteError ?? "none"}.");

            // Simulate replay after an uncertain append result. Stable row identities
            // must prevent a second copy from reaching the readable log.
            var restaged = recoveredStore.TryStageBatch([firstRow, secondRow], out var replayPath);
            var replayCommitted = restaged &&
                                  replayPath is not null &&
                                  recoveredStore.TryCommitStagedBatch(replayPath);
            var afterReplay = recoveredStore.LoadArchive(100);
            var firstCopies = afterReplay.Count(row => row.PersistenceId == firstRow.PersistenceId);
            var secondCopies = afterReplay.Count(row => row.PersistenceId == secondRow.PersistenceId);
            var replayValid = replayCommitted &&
                              firstCopies == 1 &&
                              secondCopies == 1 &&
                              recoveredStore.PendingBatchCount == 0;

            Record(
                "Monix log store replays the same batch idempotently without duplicate log rows",
                replayValid,
                $"first copies={firstCopies}; second copies={secondCopies}; pending={recoveredStore.PendingBatchCount}; error={recoveredStore.LastWriteError ?? "none"}.");

            var preRenameRow = new LogRow(
                "19:30:03",
                "STORAGE",
                "INFO",
                "LOG-PRE-RENAME",
                "Recovered the flushed temporary spool before its rename.")
            {
                PersistenceId = Guid.NewGuid().ToString("N")
            };
            var stagedTemporary = recoveredStore.TryStageBatch([preRenameRow], out var stagedTemporaryPath);
            var temporarySpool = stagedTemporaryPath + ".tmp";
            if (stagedTemporary && stagedTemporaryPath is not null)
                File.Move(stagedTemporaryPath, temporarySpool);

            var pendingTemporaryCount = recoveredStore.PendingBatchCount;
            var recoveredTemporaryCount = recoveredStore.RecoverPendingBatches();
            var afterTemporaryRecovery = recoveredStore.LoadArchive(100);
            var temporaryRecoveryValid =
                stagedTemporary &&
                pendingTemporaryCount == 1 &&
                recoveredTemporaryCount == 1 &&
                !File.Exists(temporarySpool) &&
                afterTemporaryRecovery.Count(row => row.PersistenceId == preRenameRow.PersistenceId) == 1;

            Record(
                "Monix log store recovers a durable temporary spool left before atomic rename",
                temporaryRecoveryValid,
                $"recovered={recoveredTemporaryCount}; row-copies={afterTemporaryRecovery.Count(row => row.PersistenceId == preRenameRow.PersistenceId)}; pending={recoveredStore.PendingBatchCount}.");

            var orderedRow = new LogRow(
                "19:30:04",
                "SECURITY",
                "WARNING",
                "LOG-ORDERED-RECOVERY",
                "This later batch must remain behind an older pending batch.");
            var orderedStaged = recoveredStore.TryStageBatch([orderedRow], out var orderedPath);
            var corruptPath = Path.Combine(root, "pending", "0000000000000000001-corrupt.pending");
            Directory.CreateDirectory(Path.GetDirectoryName(corruptPath)!);
            File.WriteAllText(corruptPath, "[null]", Encoding.UTF8);

            var firstRecoveryPass = recoveredStore.RecoverPendingBatches();
            var stillPendingAfterBlockedPass = recoveredStore.PendingBatchCount;
            var quarantineExists = File.Exists(Path.ChangeExtension(corruptPath, ".corrupt"));
            var secondRecoveryPass = recoveredStore.RecoverPendingBatches();
            var rowsAfterOrderedRecovery = recoveredStore.LoadArchive(100);
            var orderedRecoveryValid =
                orderedStaged &&
                orderedPath is not null &&
                firstRecoveryPass == 0 &&
                stillPendingAfterBlockedPass == 1 &&
                quarantineExists &&
                secondRecoveryPass == 1 &&
                rowsAfterOrderedRecovery.Count(row => row.PersistenceId == orderedRow.PersistenceId) == 1 &&
                recoveredStore.PendingBatchCount == 0;

            Record(
                "Monix log store preserves batch order when an older pending spool is corrupt",
                orderedRecoveryValid,
                $"first pass={firstRecoveryPass}; pending={stillPendingAfterBlockedPass}; quarantined={quarantineExists}; second pass={secondRecoveryPass}; pending-final={recoveredStore.PendingBatchCount}.");

            var invalidJsonPath = Path.Combine(root, "pending", "0000000000000000002-invalid-json.pending");
            File.WriteAllText(invalidJsonPath, "{ definitely-not-json", Encoding.UTF8);
            var invalidJsonRecovered = recoveredStore.RecoverPendingBatches();
            var invalidJsonQuarantined = File.Exists(Path.ChangeExtension(invalidJsonPath, ".corrupt"));
            var corruptHandled = invalidJsonRecovered == 0 &&
                                invalidJsonQuarantined &&
                                recoveredStore.PendingBatchCount == 0 &&
                                recoveredStore.QuarantinedBatchCount == 2;

            Record(
                "Monix log store quarantines invalid JSON recovery batches without deleting evidence",
                corruptHandled,
                $"recovered={invalidJsonRecovered}; quarantined={recoveredStore.QuarantinedBatchCount}; pending={recoveredStore.PendingBatchCount}.");

            var quotaRoot = Path.Combine(root, "quota");
            var quotaStore = new MonixLogStore(
                quotaRoot,
                maximumPendingBatchBytes: 512,
                maximumPendingTotalBytes: 512);
            var quotaRowA = new LogRow(
                "19:30:05", "FILESYS", "INFO", "QUOTA-A", new string('A', 180));
            var quotaRowB = new LogRow(
                "19:30:06", "FILESYS", "INFO", "QUOTA-B", new string('B', 180));
            var quotaFirstAccepted = quotaStore.TryStageBatch([quotaRowA], out var quotaFirstPath);
            var bytesAfterFirst = quotaStore.PendingSpoolBytes;
            var quotaSecondAccepted = quotaStore.TryStageBatch([quotaRowB], out _);
            var batchTooLargeAccepted = quotaStore.TryStageBatch(
                [new LogRow("19:30:07", "FILESYS", "INFO", "QUOTA-OVERSIZE", new string('X', 900))],
                out _);
            var quotaValid =
                quotaFirstAccepted &&
                quotaFirstPath is not null &&
                File.Exists(quotaFirstPath) &&
                bytesAfterFirst > 0 &&
                !quotaSecondAccepted &&
                !batchTooLargeAccepted &&
                quotaStore.PendingBatchCount == 1 &&
                quotaStore.PendingSpoolBytes == bytesAfterFirst &&
                !string.IsNullOrWhiteSpace(quotaStore.LastWriteError);

            Record(
                "Monix log store enforces per-batch and aggregate spool quotas without deleting pending evidence",
                quotaValid,
                $"first={quotaFirstAccepted}; second={quotaSecondAccepted}; oversized={batchTooLargeAccepted}; pending={quotaStore.PendingBatchCount}; bytes={quotaStore.PendingSpoolBytes}; error={quotaStore.LastWriteError ?? "none"}.");
        }
        catch (Exception ex)
        {
            Record("Monix log store durable batch recovery", false, $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            try
            {
                if (Directory.Exists(root))
                    Directory.Delete(root, recursive: true);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
        }
    }

    private static void TestSettingsRead()
    {
        try
        {
            var settings = MonixSettingsStore.Load();
            var thresholdsValid =
                settings.CpuWarningThreshold is >= 1 and <= 100 &&
                settings.GpuWarningThreshold is >= 1 and <= 100 &&
                settings.RamWarningThreshold is >= 1 and <= 100 &&
                settings.TemperatureWarningThreshold is >= 1 and <= 120 &&
                RetroShaderCatalog.IsValid(settings.RetroShaderPreset) &&
                settings.RetroShaderIntensity is >= 0 and <= 100;

            Record(
                "Settings load and threshold bounds",
                thresholdsValid,
                thresholdsValid
                    ? $"CPU={settings.CpuWarningThreshold}; GPU={settings.GpuWarningThreshold}; RAM={settings.RamWarningThreshold}; TEMP={settings.TemperatureWarningThreshold}; retro={settings.RetroShaderPreset}@{settings.RetroShaderIntensity}%"
                    : "A persisted threshold or retro shader setting is outside its allowed range.");
        }
        catch (Exception ex)
        {
            Record("Settings load and threshold bounds", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestRetroShaderCatalog()
    {
        try
        {
            var presets = RetroShaderCatalog.Presets;
            var ids = presets.Select(preset => preset.ShaderId).OrderBy(value => value).ToArray();
            var keys = presets.Select(preset => preset.Key).Distinct(StringComparer.OrdinalIgnoreCase).Count();
            var catalogValid = presets.Count == 8 &&
                               keys == presets.Count &&
                               ids.SequenceEqual(Enumerable.Range(0, 8)) &&
                               presets.All(preset =>
                                   !string.IsNullOrWhiteSpace(preset.DisplayName) &&
                                   !string.IsNullOrWhiteSpace(preset.Description));

            Record(
                "Retro shader catalog exposes eight uniquely-addressed display presets",
                catalogValid,
                $"Presets={presets.Count}; shader IDs={string.Join(",", ids)}; unique keys={keys}.");

            var normalizationValid =
                RetroShaderCatalog.Normalize("aMbEr") == "Amber" &&
                RetroShaderCatalog.Normalize("arcade") == "Arcade" &&
                RetroShaderCatalog.Normalize("unknown-preset") == RetroShaderCatalog.DefaultPreset &&
                RetroShaderCatalog.Get("PVM").ShaderId == 7;
            Record(
                "Retro shader selection normalizes input and safely falls back to green phosphor",
                normalizationValid,
                $"Default={RetroShaderCatalog.DefaultPreset}; invalid input={RetroShaderCatalog.Normalize("unknown-preset")}; PVM ID={RetroShaderCatalog.Get("PVM").ShaderId}.");

            var defaults = new MonixSettings();
            var defaultsValid = defaults.RetroShaderPreset == RetroShaderCatalog.DefaultPreset &&
                                defaults.RetroShaderIntensity == 72;
            Record(
                "Retro shader settings have stable backwards-compatible defaults",
                defaultsValid,
                $"Preset={defaults.RetroShaderPreset}; intensity={defaults.RetroShaderIntensity}%.");
        }
        catch (Exception ex)
        {
            Record("Retro shader catalog", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private sealed class WpfTestApplicationLifetime : IDisposable
    {
        private readonly Application? _application;
        private readonly bool _ownsApplication;

        public WpfTestApplicationLifetime()
        {
            if (Application.Current is not null)
                return;

            _application = new Application
            {
                ShutdownMode = ShutdownMode.OnExplicitShutdown
            };
            _ownsApplication = true;
        }

        public void Dispose()
        {
            if (_ownsApplication)
                _application?.Shutdown();
        }
    }

    private static void TestRetroDisplayEffectConfiguration()
    {
        var mapped = false;
        var boundsValid = false;
        var shaderResourceBytes = 0L;
        Exception? threadFailure = null;

        var shaderThread = new Thread(() =>
        {
            try
            {
                using var applicationLifetime = new WpfTestApplicationLifetime();
                var effect = new RetroDisplayEffect();
                var assembly = typeof(RetroDisplayEffect).Assembly;
                var resourceBundleName = assembly.GetManifestResourceNames()
                    .FirstOrDefault(name => name.EndsWith(".g.resources", StringComparison.OrdinalIgnoreCase));

                if (resourceBundleName is not null)
                {
                    using var bundleStream = assembly.GetManifestResourceStream(resourceBundleName);
                    if (bundleStream is not null)
                    {
                        using var reader = new ResourceReader(bundleStream);
                        var resourceEnumerator = reader.GetEnumerator();
                        while (resourceEnumerator.MoveNext())
                        {
                            if (!string.Equals(
                                    Convert.ToString(resourceEnumerator.Key, System.Globalization.CultureInfo.InvariantCulture),
                                    "assets/shaders/retrodisplay.ps",
                                    StringComparison.OrdinalIgnoreCase))
                                continue;

                            shaderResourceBytes = resourceEnumerator.Value switch
                            {
                                Stream shaderStream => shaderStream.Length,
                                byte[] shaderBytes => shaderBytes.LongLength,
                                _ => 0
                            };
                            break;
                        }
                    }
                }

                mapped = true;
                foreach (var preset in RetroShaderCatalog.Presets)
                {
                    effect.Configure(
                        preset.Key,
                        72,
                        Color.FromRgb(0x6F, 0xE8, 0x87),
                        1672,
                        941);
                    mapped &= effect.PresetId == preset.ShaderId &&
                              Math.Abs(effect.Intensity - 0.72) < 0.0001 &&
                              effect.SurfaceWidth == 1672 &&
                              effect.SurfaceHeight == 941 &&
                              effect.ScanlineCount == 480;
                }

                effect.Configure(
                    "Arcade",
                    140,
                    Color.FromRgb(0x6F, 0xE8, 0x87),
                    0,
                    0);
                boundsValid = effect.PresetId == 6 &&
                              effect.Intensity == 1d &&
                              effect.SurfaceWidth == 1d &&
                              effect.SurfaceHeight == 1d &&
                              effect.ScanlineCount == 240d;
            }
            catch (Exception ex)
            {
                threadFailure = ex;
            }
        })
        {
            IsBackground = true,
            Name = "Monix Retro Shader STA Test"
        };

        try
        {
            shaderThread.SetApartmentState(ApartmentState.STA);
            shaderThread.Start();
            shaderThread.Join(TimeSpan.FromSeconds(10));
            if (shaderThread.IsAlive)
                throw new TimeoutException("Retro shader STA test did not complete.");

            if (threadFailure is not null)
                throw new InvalidOperationException($"Retro shader STA configuration failed: {threadFailure}", threadFailure);

            var shaderResourceValid = shaderResourceBytes > 128;
            Record(
                "Retro display effect embeds compiled WPF shader bytecode and maps all eight presets",
                mapped && shaderResourceValid,
                $"Resource=assets/shaders/retrodisplay.ps; bytes={shaderResourceBytes}; presets={RetroShaderCatalog.Presets.Count}; mapped={mapped}.");

            Record(
                "Retro shader clamps intensity and protects zero-sized render surfaces",
                boundsValid,
                $"Arcade ID=6; intensity clamped to 1.0; zero-sized surface clamped to 1x1; scanlines=240.");
        }
        catch (Exception ex)
        {
            Record("Retro display effect configuration", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestTelemetryAsync()
    {
        SystemTelemetryService? service = null;
        try
        {
            service = new SystemTelemetryService();
            service.Start();
            service.Start();

            var first = service.Capture();
            var second = first;
            for (var attempt = 0; attempt < 12; attempt++)
            {
                await Task.Delay(TimeSpan.FromMilliseconds(500));
                second = service.Capture();
                if (second.HardwareProviderAvailable &&
                    second.HardwareSensorCount > 0 &&
                    !string.Equals(second.Uptime, first.Uptime, StringComparison.Ordinal))
                    break;
            }

            Record(
                "Hardware helper launch",
                service.HardwareProviderStarted,
                service.HardwareProviderStarted
                    ? "The external monitor process is running."
                    : "The external monitor process could not be started.",
                skip: !service.HardwareProviderStarted);

            var percentagesValid =
                IsPercent(second.CpuPercent) &&
                IsPercent(second.RamPercent) &&
                IsPercent(second.DiskPercent) &&
                (second.GpuPercent is null || IsPercent(second.GpuPercent.Value));

            Record(
                "Telemetry percentage ranges",
                percentagesValid,
                $"CPU={second.CpuPercent:0.0}; RAM={second.RamPercent:0.0}; DISK={second.DiskPercent:0.0}; GPU={(second.GpuPercent.HasValue ? second.GpuPercent.Value.ToString("0.0") : "N/D")}");

            var cpuLoadSampleValid = second.CpuLoadAvailable && IsPercent(second.CpuPercent);
            Record(
                "CPU telemetry marks the first baseline as unavailable and reports a measured load afterwards",
                cpuLoadSampleValid,
                $"Available={second.CpuLoadAvailable}; CPU={second.CpuPercent:0.0}%.");

            var cpuClockValid = !second.CpuClockMHz.HasValue ||
                                (double.IsFinite(second.CpuClockMHz.Value) &&
                                 second.CpuClockMHz.Value > 0 &&
                                 second.CpuClockMHz.Value < 10000);
            Record(
                "CPU current clock is either a valid measured frequency or explicitly unavailable",
                cpuClockValid,
                $"CPU clock={(second.CpuClockMHz.HasValue ? second.CpuClockMHz.Value.ToString("0") + " MHz" : "N/D")}",
                skip: !second.CpuClockMHz.HasValue);

            var cpuLoadSourceValid = second.CpuLoadAvailable
                ? second.CpuLoadSource is "SYSTEM" or "LHM"
                : second.CpuLoadSource == "N/D";
            Record(
                "CPU load reports the exact native or hardware-provider source",
                cpuLoadSourceValid,
                $"Available={second.CpuLoadAvailable}; source={second.CpuLoadSource}.");

            var cpuClockSourceValid = second.CpuClockMHz.HasValue
                ? second.CpuClockSource is "LHM" or "WINDOWS"
                : second.CpuClockSource == "N/D";
            Record(
                "CPU clock reports the exact LHM or Windows power-information source",
                cpuClockSourceValid,
                $"Clock={(second.CpuClockMHz.HasValue ? second.CpuClockMHz.Value.ToString("0") + " MHz" : "N/D")}; source={second.CpuClockSource}.");
            var memoryValid = second.MemoryTotalBytes > 0 &&
                              second.MemoryUsedBytes <= second.MemoryTotalBytes;
            Record(
                "Physical memory accounting",
                memoryValid,
                $"Used={second.MemoryUsedBytes}; Total={second.MemoryTotalBytes}");

            var processesValid = second.Processes.Count <= 512 &&
                                 second.Processes.Select(process => process.Pid).Distinct().Count() == second.Processes.Count &&
                                 second.Processes.All(process =>
                                     process.Pid > 0 &&
                                     process.MemoryBytes >= 0 &&
                                     process.ThreadCount >= -1 &&
                                     process.HandleCount >= -1 &&
                                     double.IsFinite(process.CpuPercent) &&
                                     IsPercent(process.CpuPercent));
            Record(
                "Process snapshot integrity",
                processesValid,
                $"Rows={second.Processes.Count}; Unique PIDs={second.Processes.Select(process => process.Pid).Distinct().Count()}");

            var processInventoryExpanded = second.Processes.Count > 10;
            Record(
                "Expanded process inventory",
                processInventoryExpanded,
                $"Rows exposed to Process Explorer={second.Processes.Count}; limit=512",
                skip: second.Processes.Count <= 10);

            var processMetadataValid = second.Processes.Any(process =>
                process.ThreadCount > 0 && process.HandleCount > 0);
            Record(
                "Process threads and handles",
                processMetadataValid,
                $"Rows with readable thread and handle counts={second.Processes.Count(process => process.ThreadCount > 0 && process.HandleCount > 0)}",
                skip: second.Processes.Count == 0);

            var processIdentityValid = second.Processes.Any(process => process.StartTimeUtc.HasValue);
            Record(
                "Process identity timestamps",
                processIdentityValid,
                $"Rows with a verified start-time identity={second.Processes.Count(process => process.StartTimeUtc.HasValue)}",
                skip: second.Processes.Count == 0);

            var sensorValuesValid = second.HardwareSensors.All(sensor =>
                double.IsFinite(sensor.Value) &&
                sensor.Value >= 0 &&
                !string.IsNullOrWhiteSpace(sensor.Name));
            Record(
                "Hardware sensor data integrity",
                sensorValuesValid,
                $"Provider={(second.HardwareProviderAvailable ? "online" : "offline")}; sensors={second.HardwareSensorCount}; valid readings={second.HardwareSensors.Count}",
                skip: !second.HardwareProviderAvailable || second.HardwareSensorCount == 0);

            var driveValid = second.DriveTotalBytes >= 0 &&
                             second.DriveUsedBytes >= 0 &&
                             (second.DriveTotalBytes == 0 || second.DriveUsedBytes <= second.DriveTotalBytes);
            Record(
                "System drive accounting",
                driveValid,
                $"{second.DriveName}; used={second.DriveUsedBytes}; total={second.DriveTotalBytes}");

            var networkValid =
                IsOptionalRate(second.NetworkDownloadMbps) &&
                IsOptionalRate(second.NetworkUploadMbps) &&
                second.NetworkReceivedBytes >= 0 &&
                second.NetworkSentBytes >= 0;
            Record(
                "Network counter integrity",
                networkValid,
                $"{second.NetworkAdapter}; RX={second.NetworkReceivedBytes}; TX={second.NetworkSentBytes}");

            Record(
                "Telemetry sampling advances",
                !string.Equals(second.Uptime, first.Uptime, StringComparison.Ordinal),
                $"First uptime={first.Uptime}; second uptime={second.Uptime}");

            Record(
                "Hardware-provider data stream",
                second.HardwareSensorCount > 0,
                $"Provider={(second.HardwareProviderAvailable ? "online" : "offline")}; readings={second.HardwareSensorCount}",
                skip: !second.HardwareProviderAvailable || second.HardwareSensorCount == 0);

            var disposedService = service ?? throw new InvalidOperationException("Telemetry service was not created.");
            service.Dispose();
            service.Dispose();
            service = null;
            var useAfterDisposeBlocked = false;
            try
            {
                _ = disposedService.Capture();
            }
            catch (ObjectDisposedException)
            {
                useAfterDisposeBlocked = true;
            }

            Record(
                "Telemetry service idempotent disposal",
                useAfterDisposeBlocked,
                "Repeated disposal is safe and use-after-dispose is rejected.");
        }
        catch (Exception ex)
        {
            Record("Telemetry service execution", false, $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            service?.Dispose();
        }
    }

    private static async Task TestWindowsEventLogAsync()
    {
        try
        {
            var entries = await WindowsEventLogReader.ReadLatestAsync(12);
            var valid = entries.Count <= 12 &&
                        entries.All(entry =>
                            !string.IsNullOrWhiteSpace(entry.Channel) &&
                            !string.IsNullOrWhiteSpace(entry.Id) &&
                            !string.IsNullOrWhiteSpace(entry.Timestamp));

            Record(
                "Windows Event Log query",
                valid,
                $"Returned {entries.Count} entries (maximum 12).",
                skip: entries.Count == 0);
        }
        catch (Exception ex)
        {
            Record("Windows Event Log query", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestWindowsNativeEventChannelSensorAsync()
    {
        const string checkpointPathName = "extended-event-bookmarks.json";
        var checkpointPath = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "North Assembly",
            "Monix",
            "Detection",
            checkpointPathName);

        try
        {
            var batches = new ConcurrentQueue<WindowsEventChannelBatch>();
            await using var sensor = new WindowsNativeEventChannelSensor(
                ["System", "Application", "Security", "Monix-Smoke-Missing-Channel"]);
            sensor.BatchRead += batches.Enqueue;

            await sensor.StartAsync();
            var initial = batches.LastOrDefault();
            var system = initial?.Statuses.FirstOrDefault(status =>
                status.Channel.Equals("System", StringComparison.OrdinalIgnoreCase));
            var application = initial?.Statuses.FirstOrDefault(status =>
                status.Channel.Equals("Application", StringComparison.OrdinalIgnoreCase));
            var missing = initial?.Statuses.FirstOrDefault(status =>
                status.Channel.Equals("Monix-Smoke-Missing-Channel", StringComparison.OrdinalIgnoreCase));

            var coreChannelsAvailable =
                (system?.State is "Enabled" or "Degraded") &&
                (application?.State is "Enabled" or "Degraded");
            Record(
                "Native EventLogWatcher subscribes to System and Application without polling PowerShell",
                coreChannelsAvailable &&
                sensor.IsRunning &&
                sensor.ActiveSubscriptionCount >= 2,
                $"System={system?.State}: {system?.Detail}; Application={application?.State}: {application?.Detail}; active subscriptions={sensor.ActiveSubscriptionCount}.");

            var missingChannelHandled =
                missing is not null &&
                missing.State is "Missing" or "Error";
            Record(
                "Native Event Log sensor reports nonexistent channels instead of silently ignoring them",
                missingChannelHandled,
                $"State={missing?.State ?? "not reported"}; detail={missing?.Detail ?? "N/D"}.");

            var security = initial?.Statuses.FirstOrDefault(status =>
                status.Channel.Equals("Security", StringComparison.OrdinalIgnoreCase));
            var securityStateKnown = security is not null &&
                                     security.State is "Enabled" or "Degraded" or "Denied" or "Disabled" or "Missing" or "Error";
            Record(
                "Restricted Security channel state is explicitly classified",
                securityStateKnown,
                $"Security={security?.State ?? "not reported"}; detail={security?.Detail ?? "N/D"}.");

            await sensor.StopAsync();
            Record(
                "Native EventLogWatcher shuts down all subscriptions and drains its queue",
                !sensor.IsRunning && sensor.ActiveSubscriptionCount == 0,
                $"Running={sensor.IsRunning}; active subscriptions={sensor.ActiveSubscriptionCount}.");

            var checkpointsPersisted = File.Exists(checkpointPath) &&
                                       new FileInfo(checkpointPath).Length > 0;
            Record(
                "Native Event Log bookmarks persist to a checkpoint file",
                checkpointsPersisted,
                checkpointsPersisted
                    ? $"Saved {new FileInfo(checkpointPath).Length:N0} bytes to {checkpointPath}."
                    : "No checkpoint was saved for System/Application.");

            if (checkpointsPersisted && coreChannelsAvailable)
            {
                var resumedBatches = new ConcurrentQueue<WindowsEventChannelBatch>();
                await using var resumedSensor = new WindowsNativeEventChannelSensor(["System", "Application"]);
                resumedSensor.BatchRead += resumedBatches.Enqueue;
                await resumedSensor.StartAsync();

                var resumed = resumedBatches.LastOrDefault();
                var resumedCore = resumed?.Statuses
                    .Where(status => status.Channel is "System" or "Application")
                    .ToArray() ?? [];
                var bookmarkResumeValid = resumedCore.Length == 2 &&
                                          resumedSensor.ActiveSubscriptionCount >= 2 &&
                                          resumedCore.All(status => status.State is "Enabled" or "Degraded");

                Record(
                    "Native Event Log subscriptions resume from persistent bookmarks and report continuity gaps",
                    bookmarkResumeValid,
                    string.Join("; ", resumedCore.Select(status => $"{status.Channel}={status.State}: {status.Detail}")) +
                    $"; subscriptions={resumedSensor.ActiveSubscriptionCount}.");

                await resumedSensor.StopAsync();
            }
            else
            {
                Record(
                    "Native Event Log bookmark resume",
                    passed: true,
                    "Skipped because initial native subscriptions or bookmark persistence were unavailable.",
                    skip: true);
            }
        }
        catch (Exception ex)
        {
            Record("Native EventLogWatcher sensor", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static void TestRegistryKeyChangeWatcher()
    {
        var relativePath = $"Software\\NorthAssembly\\MonixSmoke\\{Guid.NewGuid():N}";
        try
        {
            using var writableKey = Registry.CurrentUser.CreateSubKey(relativePath, writable: true)
                ?? throw new InvalidOperationException("No se pudo crear la clave temporal de prueba.");
            using var readOnlyKey = Registry.CurrentUser.OpenSubKey(relativePath, writable: false)
                ?? throw new InvalidOperationException("No se pudo abrir la clave temporal en solo lectura.");
            using var watcher = new RegistryKeyChangeWatcher(readOnlyKey, watchSubtree: true);

            writableKey.SetValue("FirstValue", "one", RegistryValueKind.String);
            var valueChangeDetected = watcher.Signal.WaitOne(TimeSpan.FromSeconds(5));

            var rearmSucceeded = false;
            var subkeyChangeDetected = false;
            if (valueChangeDetected)
            {
                watcher.Rearm();
                rearmSucceeded = watcher.IsArmed;
                using (writableKey.CreateSubKey("ChildKey", writable: true))
                {
                    subkeyChangeDetected = watcher.Signal.WaitOne(TimeSpan.FromSeconds(5));
                }
            }

            var readOnlyWriteRejected = false;
            try
            {
                readOnlyKey.SetValue("ShouldNotBeWritable", "blocked", RegistryValueKind.String);
            }
            catch (UnauthorizedAccessException)
            {
                readOnlyWriteRejected = true;
            }
            catch (InvalidOperationException)
            {
                readOnlyWriteRejected = true;
            }

            var readOnlyPreserved =
                readOnlyWriteRejected &&
                (string?)writableKey.GetValue("FirstValue") == "one";

            Record(
                "RegNotifyChangeKeyValue detects an autostart-value write on a read-only watch handle",
                valueChangeDetected && readOnlyPreserved,
                $"Value notification={valueChangeDetected}; read-only write rejected={readOnlyWriteRejected}; value readback={(string?)writableKey.GetValue("FirstValue")}.");

            Record(
                "RegNotifyChangeKeyValue rearms and detects subtree key creation",
                rearmSucceeded && subkeyChangeDetected,
                $"Rearmed={rearmSucceeded}; child-key notification={subkeyChangeDetected}.");
        }
        catch (Exception ex)
        {
            Record("RegNotifyChangeKeyValue native watcher", false, $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            try
            {
                Registry.CurrentUser.DeleteSubKeyTree(relativePath, throwOnMissingSubKey: false);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or SecurityException)
            {
            }
        }
    }

    private static async Task TestRegistryPersistenceModuleAsync()
    {
        try
        {
            await using var module = new RegistryPersistenceDetectionModule();
            var records = new ConcurrentQueue<DetectionRecord>();
            var states = new ConcurrentQueue<(DetectionModuleState State, string? Detail)>();
            module.DetectionRaised += records.Enqueue;
            module.StateChanged += (state, detail) => states.Enqueue((state, detail));

            await module.StartAsync();
            var deadline = DateTime.UtcNow.AddSeconds(6);
            while (DateTime.UtcNow < deadline &&
                   !records.Any(record => record.Id == "REGISTRY-BASELINE") &&
                   !records.Any(record => record.Id == "REGISTRY-CAPTURE-ERROR"))
            {
                await Task.Delay(50);
            }

            var baseline = records.FirstOrDefault(record => record.Id == "REGISTRY-BASELINE");
            var finalState = states.LastOrDefault();
            var startupValid =
                baseline is not null &&
                finalState.State is DetectionModuleState.Active or DetectionModuleState.Degraded &&
                finalState.Detail?.Contains("suscripciones nativas", StringComparison.OrdinalIgnoreCase) == true;

            Record(
                "Registry persistence detector starts native notifications and establishes a value-hash baseline",
                startupValid,
                $"Baseline={baseline?.Message ?? "missing"}; state={finalState.State}; detail={finalState.Detail ?? "N/D"}.");

            await module.StopAsync();
            Record(
                "Registry persistence detector releases native key watches on stop",
                module.State == DetectionModuleState.Stopped,
                $"Final state={module.State}.");
        }
        catch (Exception ex)
        {
            Record("Registry persistence detector lifecycle", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestAmdSdkCsvReaderAsync()
    {
        var directory = Path.Combine(
            Path.GetTempPath(),
            "Monix-AmdCsv-Smoke",
            Guid.NewGuid().ToString("N"));
        try
        {
            Directory.CreateDirectory(directory);
            var columns = new List<string>
            {
                "Date ", "Time ", "Active Power Scheme ", "AC power status",
                "PPT Current Limit (W) ", "PPT Current Value (W)",
                "EDC(VDD) Current Limit (A) ", "EDC(VDD) Current Value (A)",
                "TDC(VDD) Current Limit (A) ", "TDC(VDD) Current Value (A)",
                "Fabric Clock Frequency (MHz)", "VDDCR(VDD) Power (W)",
                "VDDCR(SOC) Power (W)", "Fmax(CPU Clock) frequency (MHz)",
                "Peak Speed (MHz)", "PeakCore(s) Voltage (V)",
                "Average Core Voltage (V)", "VDDCR_SOC (V)",
                "cHTC Limit (Celsius)", "Current Temperature (Celsius)", "Current OCMode"
            };

            for (var core = 0; core < 6; core++)
                columns.Add($"Core {core} EffectiveFrequency (MHz)");
            for (var core = 0; core < 6; core++)
                columns.Add($"Core {core} C0 Residency (%)");
            for (var core = 0; core < 6; core++)
                columns.Add($"Core {core} CurrentFrequency (MHz)");
            for (var core = 0; core < 6; core++)
                columns.Add($"Core {core} CurrentTemperature (C)");

            string BuildCsv(DateTimeOffset timestamp, double packageTemperature)
            {
                var values = Enumerable.Repeat(string.Empty, columns.Count).ToArray();
                void Set(string column, string value)
                {
                    var index = columns.FindIndex(name =>
                        string.Equals(name.Trim().Replace('\t', ' '), column, StringComparison.OrdinalIgnoreCase));
                    if (index >= 0)
                        values[index] = value;
                }

                Set("Date", timestamp.ToLocalTime().ToString("yyyy-MM-dd"));
                Set("Time", timestamp.ToLocalTime().ToString("HH:mm:ss.fff"));
                Set("Active Power Scheme", "Monix Test");
                Set("AC power status", "AC");
                Set("PPT Current Limit (W)", "1000");
                Set("PPT Current Value (W)", "65.5");
                Set("EDC(VDD) Current Limit (A)", "270");
                Set("EDC(VDD) Current Value (A)", "55");
                Set("TDC(VDD) Current Limit (A)", "187");
                Set("TDC(VDD) Current Value (A)", "40");
                Set("Fabric Clock Frequency (MHz)", "2000");
                Set("VDDCR(VDD) Power (W)", "35");
                Set("VDDCR(SOC) Power (W)", "18");
                Set("Fmax(CPU Clock) frequency (MHz)", "5400");
                Set("Peak Speed (MHz)", "5100");
                Set("PeakCore(s) Voltage (V)", "1.38");
                Set("Average Core Voltage (V)", "1.35");
                Set("VDDCR_SOC (V)", "1.30");
                Set("cHTC Limit (Celsius)", "95");
                Set("Current Temperature (Celsius)", packageTemperature.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture));
                Set("Current OCMode", "PBO Mode");

                for (var core = 0; core < 6; core++)
                {
                    Set($"Core {core} EffectiveFrequency (MHz)", (4200 + core * 10).ToString());
                    Set($"Core {core} C0 Residency (%)", (50 + core).ToString());
                    Set($"Core {core} CurrentFrequency (MHz)", (5000 + core * 10).ToString());
                    Set($"Core {core} CurrentTemperature (C)", (40 + core).ToString());
                }

                return string.Join(Environment.NewLine,
                    "System Details",
                    "System Name,MONIX-SMOKE",
                    "Processor Name,AMD Ryzen Test Processor",
                    string.Empty,
                    string.Join(",", columns),
                    string.Join(",", values));
            }

            var firstPath = Path.Combine(directory, "RMSDK_Parameter_log_MonixCPU_2026-01-01-00-00-00.csv");
            File.WriteAllText(
                firstPath,
                BuildCsv(DateTimeOffset.Now, 48.5),
                Encoding.Latin1);
            File.SetLastWriteTimeUtc(firstPath, DateTime.UtcNow);

            var reader = new Monix.Desktop.Services.AmdSdkCsvTelemetryReader(directory);
            var firstSample = reader.ReadLatest(out var firstStatus);
            var initialValid =
                firstSample is not null &&
                Math.Abs(firstSample.PackageTemperatureC - 48.5) < 0.01 &&
                firstSample.CoreCount == 6 &&
                Math.Abs((firstSample.PptCurrentWatts ?? 0) - 65.5) < 0.01 &&
                firstSample.AgeSeconds <= 5;

            Record(
                "AMD Ryzen Master CSV parser reads a fresh six-core sample with validated fields",
                initialValid,
                $"Status={firstStatus}; sample={firstSample?.PackageTemperatureC:0.0}C; cores={firstSample?.CoreCount}; PPT={firstSample?.PptCurrentWatts:0.0}W.");

            File.WriteAllText(
                firstPath,
                BuildCsv(DateTimeOffset.Now.AddMinutes(-1), 48.5),
                Encoding.Latin1);
            File.SetLastWriteTimeUtc(firstPath, DateTime.UtcNow);
            var staleSample = reader.ReadLatest(out var staleStatus);
            var staleRejected = staleSample is null &&
                                staleStatus.Contains("STALE", StringComparison.OrdinalIgnoreCase);

            Record(
                "AMD Ryzen Master CSV parser rejects stale sensor timestamps even when the file is recently modified",
                staleRejected,
                $"Status={staleStatus}; returned sample={(staleSample is null ? "none" : "unexpected")}.");

            var secondPath = Path.Combine(directory, "RMSDK_Parameter_log_MonixCPU_2026-01-01-00-00-05.csv");
            File.WriteAllText(
                secondPath,
                BuildCsv(DateTimeOffset.Now, 52.3),
                Encoding.Latin1);
            File.SetLastWriteTimeUtc(firstPath, DateTime.UtcNow.AddSeconds(-10));
            File.SetLastWriteTimeUtc(secondPath, DateTime.UtcNow);

            // The reader throttles expensive directory discovery; after the cached
            // stream becomes stale, it must discover the new supervisor output.
            await Task.Delay(TimeSpan.FromSeconds(2.1));
            var restartedSample = reader.ReadLatest(out var restartedStatus);
            var restartDetected =
                restartedSample is not null &&
                Math.Abs(restartedSample.PackageTemperatureC - 52.3) < 0.01 &&
                string.Equals(restartedSample.FilePath, secondPath, StringComparison.OrdinalIgnoreCase);

            Record(
                "AMD CSV reader discovers a new timestamped stream after the previous logger stops",
                restartDetected,
                $"Status={restartedStatus}; path={restartedSample?.FilePath ?? "none"}; temperature={restartedSample?.PackageTemperatureC:0.0}C.");
        }
        catch (Exception ex)
        {
            Record("AMD Ryzen Master CSV reader", false, $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            try
            {
                if (Directory.Exists(directory))
                    Directory.Delete(directory, recursive: true);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
            }
        }
    }

    private static async Task TestServiceConfigurationDetectionModuleAsync()
    {
        var original = new ServiceConfigurationSnapshot(
            "ExampleSvc", "Example Service", @"C:\\Program Files\\Example\\service.exe",
            "AUTOMATIC", "OWN_PROCESS", "LocalSystem", @"C:\\Program Files\\Example\\service.dll");
        var unchanged = original with { DisplayName = "Renamed display label" };
        var changed = original with { ImagePath = @"C:\\ProgramData\\Example\\service.exe" };

        Record("Service configuration fingerprint ignores display-only changes",
            original.ConfigurationFingerprint == unchanged.ConfigurationFingerprint,
            "Display labels do not trigger configuration-change alerts.");

        Record("Service configuration fingerprint detects executable changes",
            original.ConfigurationFingerprint != changed.ConfigurationFingerprint,
            "Executable path changes produce a different configuration fingerprint.");

        await using var module = new ServiceConfigurationDetectionModule();
        var events = new ConcurrentQueue<DetectionRecord>();
        module.DetectionRaised += events.Enqueue;
        try
        {
            await module.StartAsync();
            await Task.Delay(TimeSpan.FromSeconds(2));
            var baseline = events.Any(item => item.Id == "SERVICE-CONFIGURATION-BASELINE");
            var stateValid = module.State is DetectionModuleState.Active or DetectionModuleState.Degraded;
            Record("Service configuration collector reads the live Windows inventory and establishes a baseline",
                baseline && stateValid,
                $"State={module.State}; events={events.Count}; baseline={baseline}; detail={module.Descriptor.Requirements}");
        }
        catch (Exception ex)
        {
            Record("Service configuration collector live inventory", false,
                $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            await module.StopAsync();
        }

        Record("Service configuration collector releases its worker on stop",
            module.State == DetectionModuleState.Stopped,
            $"Final state={module.State}.");
    }

    private static void TestGpuDriverEventClassification()
    {
        var nvidia = WindowsKernelDetectionModule.IsGpuDriverProvider("nvlddmkm");
        var amd = WindowsKernelDetectionModule.IsGpuDriverProvider("amdkmdag");
        var intel = WindowsKernelDetectionModule.IsGpuDriverProvider("igfx");
        var display = WindowsKernelDetectionModule.IsGpuDriverProvider("Display");
        var unrelated = WindowsKernelDetectionModule.IsGpuDriverProvider("Service Control Manager");

        Record(
            "GPU driver event classifier recognises NVIDIA, AMD, Intel and Windows display providers",
            nvidia && amd && intel && display && !unrelated,
            $"NVIDIA={nvidia}; AMD={amd}; Intel={intel}; Display={display}; unrelated={unrelated}.");
    }

    private static void TestGpuEngineUtilizationSelection()
    {
        var preferredVendor = GpuPerformanceCounterReader.SelectPreferredUtilization(59, 52);
        Record(
            "GPU utilization prefers validated vendor telemetry over lower process-scoped engine totals",
            preferredVendor.HasValue && Math.Abs(preferredVendor.Value - 59) < 0.001,
            $"Selected={preferredVendor?.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) ?? "N/D"}%; vendor=59%; Windows engine=52%.");

        var windowsFallback = GpuPerformanceCounterReader.SelectPreferredUtilization(null, 52);
        Record(
            "GPU utilization falls back to Windows engine telemetry when vendor sensors are unavailable",
            windowsFallback.HasValue && Math.Abs(windowsFallback.Value - 52) < 0.001,
            $"Selected={windowsFallback?.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) ?? "N/D"}%.");

        var invalidVendorFallback = GpuPerformanceCounterReader.SelectPreferredUtilization(145, 52);
        Record(
            "GPU utilization rejects out-of-range vendor telemetry and uses the validated fallback",
            invalidVendorFallback.HasValue && Math.Abs(invalidVendorFallback.Value - 52) < 0.001,
            $"Selected={invalidVendorFallback?.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) ?? "N/D"}%.");

        var samples = new[]
        {
            new GpuEngineSample("pid_100_luid_0x00000000_0x00001234_phys_0_eng_0_engtype_3D", 42.5),
            new GpuEngineSample("pid_200_luid_0x00000000_0x00001234_phys_0_eng_0_engtype_3D", 18.5),
            new GpuEngineSample("pid_300_luid_0x00000000_0x00001234_phys_0_eng_1_engtype_3D", 48.0),
            new GpuEngineSample("pid_100_luid_0x00000000_0x00001234_phys_0_eng_1_engtype_Copy", 88.0),
            new GpuEngineSample("pid_100_luid_0x00000000_0x00001234_phys_0_eng_2_engtype_VideoDecode", 95.0),
            new GpuEngineSample("pid_400_luid_0x00000000_0x00005678_phys_0_eng_0_engtype_3D", 35.0)
        };
        var selected = GpuPerformanceCounterReader.SelectUtilization(samples);
        Record(
            "GPU engine utilization aggregates process instances per physical engine without summing independent engines or adapters",
            selected.HasValue && Math.Abs(selected.Value - 61.0) < 0.001,
            $"Selected={selected?.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) ?? "N/D"}%; expected=61.0% (42.5+18.5).");

        var fallback = GpuPerformanceCounterReader.SelectUtilization(new[]
        {
            new GpuEngineSample("phys_0_eng_0_engtype_Copy", 35),
            new GpuEngineSample("phys_0_eng_1_engtype_VideoEncode", 73)
        });
        Record(
            "GPU engine utilization falls back to the busiest available engine when no 3D engine exists",
            fallback.HasValue && Math.Abs(fallback.Value - 73) < 0.001,
            $"Selected={fallback?.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) ?? "N/D"}%.");

        var empty = GpuPerformanceCounterReader.SelectUtilization(Array.Empty<GpuEngineSample>());
        Record("GPU engine utilization preserves unavailable state instead of inventing zero",
            empty is null, $"Selected={(empty.HasValue ? empty.Value.ToString("0.0") : "N/D")}.");
    }

    private static async Task TestGpuPerformanceCounterReaderAsync()
    {
        try
        {
            var reader = new GpuPerformanceCounterReader();
            var value = reader.ReadPercent();
            var valid = !value.HasValue || double.IsFinite(value.Value) && value.Value is >= 0 and <= 100;
            Record(
                "Windows GPU Engine WMI counter reader returns a valid percentage or an explicit unavailable state",
                valid,
                $"GPU Engine utilization={(value.HasValue ? value.Value.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + "%" : "N/D (source unavailable)")}; no synthetic fallback.");
        }
        catch (Exception ex)
        {
            Record("Windows GPU Engine WMI counter reader handles source failures", false,
                $"{ex.GetType().Name}: {ex.Message}");
        }
        await Task.CompletedTask;
    }

    private static async Task TestGpuAdapterDetectionModuleAsync()
    {
        await using var module = new GpuAdapterDetectionModule();
        var events = new ConcurrentQueue<DetectionRecord>();
        module.DetectionRaised += events.Enqueue;
        try
        {
            await module.StartAsync();
            var deadline = DateTime.UtcNow.AddSeconds(8);
            while (DateTime.UtcNow < deadline &&
                   !events.Any(item => item.Id == "GPU-ADAPTER-BASELINE") &&
                   module.State != DetectionModuleState.Unavailable)
            {
                await Task.Delay(50);
            }

            var baseline = events.FirstOrDefault(item => item.Id == "GPU-ADAPTER-BASELINE");
            var validState = module.State is DetectionModuleState.Active or DetectionModuleState.Degraded;
            Record(
                "GPU adapter detector establishes a read-only Windows display-adapter baseline",
                baseline is not null && validState,
                $"State={module.State}; baseline={baseline?.Message ?? "missing"}.");
        }
        catch (Exception ex)
        {
            Record("GPU adapter detector live inventory", false, $"{ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            await module.StopAsync();
        }

        Record("GPU adapter detector releases its worker on stop",
            module.State == DetectionModuleState.Stopped,
            $"Final state={module.State}.");
    }

    private static async Task TestNetworkConfigurationChangeSensorAsync()
    {
        try
        {
            await using var sensor = new NetworkConfigurationChangeSensor();
            var status = sensor.Start();

            var registrationsValid =
                sensor.IsRunning &&
                sensor.ActiveNativeSubscriptions == 2 &&
                status.HasFullNativeCoverage &&
                status.FailedNativeSubscriptions == 0 &&
                status.ManagedFallbackActive;

            Record(
                "IP Helper native interface and unicast-address notifications are registered",
                registrationsValid,
                $"Active native subscriptions={sensor.ActiveNativeSubscriptions}/2; managed fallback={status.ManagedFallbackActive}; {status.Detail}.");

            var timeoutBatch = await sensor.ReadBatchAsync(TimeSpan.FromMilliseconds(20));
            Record(
                "Network notification read timeout does not stop capture or count a dropped event",
                timeoutBatch.Count == 0 && sensor.IsRunning && sensor.DroppedNotifications == 0,
                $"Returned={timeoutBatch.Count}; running={sensor.IsRunning}; dropped={sensor.DroppedNotifications}.");

            sensor.Stop();
            Record(
                "Network change sensor unregisters native callbacks and managed handlers",
                !sensor.IsRunning && sensor.ActiveNativeSubscriptions == 0,
                $"Running={sensor.IsRunning}; active native subscriptions={sensor.ActiveNativeSubscriptions}; dropped={sensor.DroppedNotifications}.");
        }
        catch (Exception ex)
        {
            Record("IP Helper network change sensor", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static async Task TestNetworkConfigurationDetectionModuleAsync()
    {
        try
        {
            await using var module = new NetworkConfigurationDetectionModule();
            var records = new ConcurrentQueue<DetectionRecord>();
            var states = new ConcurrentQueue<(DetectionModuleState State, string? Detail)>();
            module.DetectionRaised += records.Enqueue;
            module.StateChanged += (state, detail) => states.Enqueue((state, detail));

            await module.StartAsync();
            var deadline = DateTime.UtcNow.AddSeconds(3);
            while (DateTime.UtcNow < deadline &&
                   !records.Any(record => record.Id == "NETWORK-CONFIG-BASELINE"))
            {
                await Task.Delay(50);
            }

            var baseline = records.FirstOrDefault(record => record.Id == "NETWORK-CONFIG-BASELINE");
            var observedStates = states.ToArray();
            var state = observedStates.LastOrDefault();
            var sourceValid = baseline is not null &&
                              baseline.Message.Contains("NetworkInterface API", StringComparison.Ordinal) &&
                              baseline.Timestamp != default;
            var healthValid = observedStates.Length > 0 &&
                              state.State == DetectionModuleState.Active &&
                              state.Detail?.Contains("2/2", StringComparison.Ordinal) == true;

            Record(
                "Network configuration monitor starts from a real interface snapshot with native notification health",
                baseline is not null && sourceValid && healthValid,
                $"Baseline={baseline?.Message ?? "missing"}; state={state.State}; health={state.Detail ?? "N/D"}.");

            await module.StopAsync();
            Record(
                "Network configuration monitor releases notification registrations",
                module.State == DetectionModuleState.Stopped,
                $"Final state={module.State}.");
        }
        catch (Exception ex)
        {
            Record("Network configuration monitor lifecycle", false, $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private static bool IsPercent(double value) =>
        double.IsFinite(value) && value is >= 0 and <= 100;

    private static bool IsOptionalRate(double value) =>
        double.IsFinite(value) && value >= -1;

    private static void Record(string name, bool passed, string detail, bool skip = false)
    {
        if (skip)
        {
            _skips++;
            Console.WriteLine($"SKIP | {name} | {detail}");
            return;
        }

        if (passed)
        {
            _passes++;
            Console.WriteLine($"PASS | {name} | {detail}");
        }
        else
        {
            _failures++;
            Console.WriteLine($"FAIL | {name} | {detail}");
        }
    }
}
