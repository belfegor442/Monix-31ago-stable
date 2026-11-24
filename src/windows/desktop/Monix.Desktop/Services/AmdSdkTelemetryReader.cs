using System.IO;
using System.Text.Json;

namespace Monix.Desktop.Services;

public sealed class AmdSdkTelemetryReader
{
    private static readonly TimeSpan MaximumSampleAge = TimeSpan.FromSeconds(5);
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = true
    };

    private readonly string _directory;
    private readonly string _snapshotPath;

    public AmdSdkTelemetryReader(string directory)
    {
        _directory = directory ?? throw new ArgumentNullException(nameof(directory));
        _snapshotPath = Path.Combine(_directory, "amd-cpu-live.json");
    }

    public AmdCpuTelemetrySnapshot? ReadLatest(out string status)
    {
        status = "AMD RYZEN MASTER: WAITING";
        try
        {
            if (!File.Exists(_snapshotPath))
            {
                status = "AMD RYZEN MASTER: WAITING FOR LIVE SAMPLE";
                return null;
            }

            using var stream = new FileStream(
                _snapshotPath,
                FileMode.Open,
                FileAccess.Read,
                FileShare.ReadWrite | FileShare.Delete);

            var sample = JsonSerializer.Deserialize<AmdCpuTelemetrySnapshot>(stream, JsonOptions);
            if (sample is null)
            {
                status = "AMD RYZEN MASTER: INVALID JSON";
                return null;
            }

            var age = DateTimeOffset.UtcNow - sample.Timestamp.ToUniversalTime();
            if (age < TimeSpan.FromSeconds(-2) || age > MaximumSampleAge)
            {
                status = $"AMD RYZEN MASTER: STALE · {Math.Max(0, age.TotalSeconds):0.0}s";
                return null;
            }

            if (!double.IsFinite(sample.PackageTemperatureC) ||
                sample.PackageTemperatureC is <= 0 or > 125 ||
                sample.Cores is null ||
                sample.CoreCount is < 1 or > 64 ||
                sample.Cores.Any(core =>
                    core.Index < 0 ||
                    core.TemperatureC is < 0 or > 125 ||
                    core.CurrentFrequencyMHz is < 0 or > 10000 ||
                    core.EffectiveFrequencyMHz is < 0 or > 10000 ||
                    core.C0ResidencyPercent is < 0 or > 100))
            {
                status = "AMD RYZEN MASTER: INVALID SENSOR VALUES";
                return null;
            }

            status = $"AMD RYZEN MASTER: ONLINE · {sample.CoreCount}C · {Math.Max(0, age.TotalSeconds):0.0}s";
            return sample with { AgeSeconds = Math.Max(0, age.TotalSeconds) };
        }
        catch (IOException ex)
        {
            status = $"AMD RYZEN MASTER: FILE ERROR · {ex.GetType().Name}";
            return null;
        }
        catch (UnauthorizedAccessException)
        {
            status = "AMD RYZEN MASTER: ACCESS DENIED";
            return null;
        }
        catch (JsonException)
        {
            status = "AMD RYZEN MASTER: INVALID JSON";
            return null;
        }
    }
}

public sealed record AmdCpuCoreTelemetry(
    int Index,
    double? EffectiveFrequencyMHz,
    double? CurrentFrequencyMHz,
    double? C0ResidencyPercent,
    double? TemperatureC);

public sealed record AmdCpuTelemetrySnapshot(
    DateTimeOffset Timestamp,
    double PackageTemperatureC,
    double? PptLimitWatts,
    double? PptCurrentWatts,
    double? EdcLimitAmps,
    double? EdcCurrentAmps,
    double? TdcLimitAmps,
    double? TdcCurrentAmps,
    double? VddPowerWatts,
    double? SocPowerWatts,
    double? FmaxMHz,
    double? PeakSpeedMHz,
    double? PeakCoreVoltageV,
    double? AverageCoreVoltageV,
    double? SocVoltageV,
    double? FabricClockMHz,
    double? ChtcLimitC,
    string OperatingMode,
    IReadOnlyList<AmdCpuCoreTelemetry> Cores,
    string FilePath,
    double AgeSeconds)
{
    public int CoreCount => Cores.Count;

    public double? PeakCurrentCoreFrequencyMHz
    {
        get
        {
            var values = Cores
                .Where(core => core.CurrentFrequencyMHz is > 0)
                .Select(core => core.CurrentFrequencyMHz!.Value)
                .ToArray();
            return values.Length > 0 ? values.Max() : PeakSpeedMHz;
        }
    }

    public double? AverageEffectiveFrequencyMHz
    {
        get
        {
            var values = Cores
                .Where(core => core.EffectiveFrequencyMHz is > 0)
                .Select(core => core.EffectiveFrequencyMHz!.Value)
                .ToArray();
            return values.Length > 0 ? values.Average() : null;
        }
    }

    public double? MemoryClockMHz { get; init; }
    public double? MemoryVddioMillivolts { get; init; }
}
