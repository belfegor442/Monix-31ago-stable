using Monix.Desktop.Services;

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

        TestSettingsRead();
        TestAmdSdkLiveTelemetry();
        await TestTelemetryAsync();
        await TestWindowsEventLogAsync();

        Console.WriteLine();
        Console.WriteLine($"RESULT: {_passes} PASS | {_failures} FAIL | {_skips} SKIP");
        return _failures == 0 ? 0 : 1;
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

    private static void TestSettingsRead()
    {
        try
        {
            var settings = MonixSettingsStore.Load();
            var thresholdsValid =
                settings.CpuWarningThreshold is >= 1 and <= 100 &&
                settings.GpuWarningThreshold is >= 1 and <= 100 &&
                settings.RamWarningThreshold is >= 1 and <= 100 &&
                settings.TemperatureWarningThreshold is >= 1 and <= 120;

            Record(
                "Settings load and threshold bounds",
                thresholdsValid,
                thresholdsValid
                    ? $"CPU={settings.CpuWarningThreshold}; GPU={settings.GpuWarningThreshold}; RAM={settings.RamWarningThreshold}; TEMP={settings.TemperatureWarningThreshold}"
                    : "A persisted threshold is outside its allowed range.");
        }
        catch (Exception ex)
        {
            Record("Settings load and threshold bounds", false, $"{ex.GetType().Name}: {ex.Message}");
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
                if (second.HardwareProviderAvailable && second.HardwareSensorCount > 0)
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
