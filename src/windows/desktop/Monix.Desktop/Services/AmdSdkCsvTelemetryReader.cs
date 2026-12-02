using System.Globalization;
using System.IO;
using System.Text;

namespace Monix.Desktop.Services;

public sealed class AmdSdkCsvTelemetryReader
{
    private const int TailBytes = 64 * 1024;
    private static readonly TimeSpan MaximumSampleAge = TimeSpan.FromSeconds(5);
    private readonly string _directory;
    private readonly AmdSdkTelemetryReader _jsonFallback;
    private string? _headerFile;
    private string? _cachedCsvPath;
    private DateTimeOffset _lastCsvDiscoveryUtc = DateTimeOffset.MinValue;
    private string[]? _headers;
    private Dictionary<string, int>? _columns;

    public AmdSdkCsvTelemetryReader(string directory)
    {
        _directory = directory ?? throw new ArgumentNullException(nameof(directory));
        _jsonFallback = new AmdSdkTelemetryReader(directory);
    }

    public AmdSdkCpuSample? ReadLatest(out string status)
    {
        var csvSample = ReadCsvLatest(out status);
        if (csvSample is not null)
            return csvSample;

        var jsonSample = _jsonFallback.ReadLatest(out var jsonStatus);
        if (jsonSample is null)
        {
            if (jsonStatus.Contains("STALE", StringComparison.OrdinalIgnoreCase) ||
                status.Contains("FILE ERROR", StringComparison.OrdinalIgnoreCase))
                status = jsonStatus;
            return null;
        }

        status = jsonStatus + " · JSON";
        return new AmdSdkCpuSample(
            jsonSample.Timestamp,
            jsonSample.PackageTemperatureC,
            jsonSample.PptCurrentWatts,
            jsonSample.VddPowerWatts,
            jsonSample.SocPowerWatts,
            jsonSample.FmaxMHz,
            jsonSample.PeakSpeedMHz,
            jsonSample.PeakCoreVoltageV,
            jsonSample.AverageCoreVoltageV,
            jsonSample.SocVoltageV,
            jsonSample.FabricClockMHz,
            jsonSample.ChtcLimitC,
            jsonSample.Cores.Select(core => new AmdSdkCoreSample(
                core.Index,
                core.EffectiveFrequencyMHz,
                core.CurrentFrequencyMHz,
                core.C0ResidencyPercent,
                core.TemperatureC)).ToArray(),
            jsonSample.FilePath,
            jsonSample.AgeSeconds)
        {
            MemoryClockMHz = jsonSample.MemoryClockMHz,
            MemoryVddioMillivolts = jsonSample.MemoryVddioMillivolts
        };
    }

    private AmdSdkCpuSample? ReadCsvLatest(out string status)
    {
        status = "AMD RYZEN MASTER: WAITING";
        try
        {
            if (!Directory.Exists(_directory))
            {
                status = "AMD RYZEN MASTER: DATA DIRECTORY MISSING";
                return null;
            }

            var file = ResolveLatestCsv();
            if (file is null)
            {
                status = "AMD RYZEN MASTER: WAITING FOR SDK";
                return null;
            }

            using var stream = new FileStream(
                file.FullName, FileMode.Open, FileAccess.Read,
                FileShare.ReadWrite | FileShare.Delete);

            if (stream.Length < 512)
            {
                status = "AMD RYZEN MASTER: WAITING FOR CSV";
                return null;
            }

            if (!string.Equals(_headerFile, file.FullName, StringComparison.OrdinalIgnoreCase) ||
                _headers is null || _columns is null)
            {
                if (!TryReadHeader(stream, out var headers))
                {
                    status = "AMD RYZEN MASTER: INVALID CSV HEADER";
                    return null;
                }

                _headerFile = file.FullName;
                _headers = headers;
                _columns = headers
                    .Select((name, index) => (Name: Normalize(name), Index: index))
                    .Where(item => item.Name.Length > 0)
                    .GroupBy(item => item.Name, StringComparer.OrdinalIgnoreCase)
                    .ToDictionary(group => group.Key, group => group.First().Index,
                        StringComparer.OrdinalIgnoreCase);
            }

            if (!TryReadLatestRow(stream, out var values))
            {
                status = "AMD RYZEN MASTER: WAITING FOR SAMPLE";
                return null;
            }

            var sample = CreateSample(values, file.FullName);
            if (sample is null)
            {
                status = "AMD RYZEN MASTER: INVALID SAMPLE";
                return null;
            }

            var age = DateTimeOffset.Now - sample.Timestamp;
            if (age < TimeSpan.FromSeconds(-2) || age > MaximumSampleAge)
            {
                status = $"AMD RYZEN MASTER: STALE · {Math.Max(0, age.TotalSeconds):0.0}s";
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
        catch (ArgumentException)
        {
            status = "AMD RYZEN MASTER: INVALID CSV";
            return null;
        }
    }

    private FileInfo? ResolveLatestCsv()
    {
        var nowUtc = DateTimeOffset.UtcNow;
        FileInfo? cached = null;

        if (!string.IsNullOrWhiteSpace(_cachedCsvPath))
        {
            cached = new FileInfo(_cachedCsvPath);
            try
            {
                cached.Refresh();
                if (cached.Exists &&
                    nowUtc - cached.LastWriteTimeUtc <= MaximumSampleAge)
                    return cached;
            }
            catch (IOException)
            {
                cached = null;
                _cachedCsvPath = null;
            }
            catch (UnauthorizedAccessException)
            {
                cached = null;
                _cachedCsvPath = null;
            }
        }

        // If a cached CSV has stopped advancing, throttle directory discovery.
        // The AMD SDK creates a new timestamped CSV when the supervisor restarts it.
        if (nowUtc - _lastCsvDiscoveryUtc < TimeSpan.FromSeconds(2))
            return cached is { Exists: true } ? cached : null;

        _lastCsvDiscoveryUtc = nowUtc;
        FileInfo? latest = null;

        foreach (var candidatePath in Directory.EnumerateFiles(
                     _directory,
                     "RMSDK_Parameter_log_MonixCPU_*.csv",
                     SearchOption.TopDirectoryOnly))
        {
            try
            {
                var candidate = new FileInfo(candidatePath);
                candidate.Refresh();
                if (!candidate.Exists)
                    continue;

                if (latest is null || candidate.LastWriteTimeUtc > latest.LastWriteTimeUtc)
                    latest = candidate;
            }
            catch (IOException)
            {
                // A logger may rotate or replace a file while enumeration runs.
            }
            catch (UnauthorizedAccessException)
            {
            }
        }

        var previousPath = _cachedCsvPath;
        _cachedCsvPath = latest?.FullName;

        if (!string.Equals(previousPath, _cachedCsvPath, StringComparison.OrdinalIgnoreCase))
        {
            _headerFile = null;
            _headers = null;
            _columns = null;
        }

        return latest;
    }

    private bool TryReadHeader(FileStream stream, out string[] headers)
    {
        headers = Array.Empty<string>();
        stream.Position = 0;
        var count = (int)Math.Min(stream.Length, 16 * 1024);
        var bytes = new byte[count];
        var read = stream.Read(bytes, 0, count);
        if (read <= 0)
            return false;

        var text = Encoding.Latin1.GetString(bytes, 0, read);
        foreach (var rawLine in text.Split('\n'))
        {
            var line = rawLine.Trim('\r', '\0');
            if (!line.StartsWith("Date ,Time ,", StringComparison.OrdinalIgnoreCase))
                continue;

            headers = SplitCsv(line).Select(Normalize).ToArray();
            return headers.Length >= 20;
        }

        return false;
    }

    private bool TryReadLatestRow(FileStream stream, out string[] values)
    {
        values = Array.Empty<string>();
        var length = stream.Length;
        var count = (int)Math.Min(length, TailBytes);
        var bytes = new byte[count];
        stream.Position = length - count;

        var totalRead = 0;
        while (totalRead < count)
        {
            var read = stream.Read(bytes, totalRead, count - totalRead);
            if (read <= 0)
                break;
            totalRead += read;
        }

        if (totalRead == 0)
            return false;

        var lines = Encoding.Latin1.GetString(bytes, 0, totalRead).Split('\n');
        for (var index = lines.Length - 1; index >= 0; index--)
        {
            var line = lines[index].Trim('\r', '\0', ' ');
            if (!LooksLikeTimestampRow(line))
                continue;

            var candidate = SplitCsv(line);
            if (_headers is null || candidate.Length < _headers.Length - 1)
                continue;

            values = candidate;
            return true;
        }

        return false;
    }

    private AmdSdkCpuSample? CreateSample(string[] values, string filePath)
    {
        if (_columns is null)
            return null;

        string? Read(string column)
        {
            if (!_columns.TryGetValue(Normalize(column), out var index) ||
                index < 0 || index >= values.Length)
                return null;
            return values[index].Trim().Trim('\0');
        }

        double? Number(string column)
        {
            var value = Read(column);
            if (string.IsNullOrWhiteSpace(value) ||
                value.Equals("NA", StringComparison.OrdinalIgnoreCase) ||
                !double.TryParse(value, NumberStyles.Float, CultureInfo.InvariantCulture, out var number) ||
                !double.IsFinite(number) || number < 0)
                return null;
            return number;
        }

        var dateText = Read("Date");
        var timeText = Read("Time");
        if (string.IsNullOrWhiteSpace(dateText) || string.IsNullOrWhiteSpace(timeText))
            return null;

        var formats = new[]
        {
            "yyyy-MM-dd HH:mm:ss.ffffff",
            "yyyy-MM-dd HH:mm:ss.fffffff",
            "yyyy-MM-dd HH:mm:ss.fff",
            "yyyy-MM-dd HH:mm:ss"
        };

        if (!DateTime.TryParseExact($"{dateText} {timeText}", formats,
                CultureInfo.InvariantCulture, DateTimeStyles.AssumeLocal, out var localTimestamp))
            return null;

        var packageTemperature = Number("Current Temperature (Celsius)");
        if (packageTemperature is null || packageTemperature <= 0 || packageTemperature > 125)
            return null;

        var cores = new List<AmdSdkCoreSample>();
        for (var core = 0; core < 64; core++)
        {
            var prefix = $"Core {core} ";
            var effective = Number(prefix + "EffectiveFrequency (MHz)");
            var current = Number(prefix + "CurrentFrequency (MHz)");
            var residency = Number(prefix + "C0 Residency (%)");
            var temperature = Number(prefix + "CurrentTemperature (C)");

            if (effective is null && current is null && residency is null && temperature is null)
                break;

            cores.Add(new AmdSdkCoreSample(core, effective, current, residency, temperature));
        }

        if (cores.Count == 0)
            return null;

        return new AmdSdkCpuSample(
            Timestamp: new DateTimeOffset(DateTime.SpecifyKind(localTimestamp, DateTimeKind.Local)),
            PackageTemperatureC: packageTemperature.Value,
            PptCurrentWatts: Number("PPT Current Value (W)"),
            VddPowerWatts: Number("VDDCR(VDD) Power (W)"),
            SocPowerWatts: Number("VDDCR(SOC) Power (W)"),
            FmaxMHz: Number("Fmax(CPU Clock) frequency (MHz)"),
            PeakSpeedMHz: Number("Peak Speed (MHz)"),
            PeakCoreVoltageV: Number("PeakCore(s) Voltage (V)"),
            AverageCoreVoltageV: Number("Average Core Voltage (V)"),
            SocVoltageV: Number("VDDCR_SOC (V)"),
            FabricClockMHz: Number("Fabric Clock Frequency (MHz)"),
            ChtcLimitC: Number("cHTC Limit (Celsius)"),
            Cores: cores,
            FilePath: filePath,
            AgeSeconds: 0);
    }

    private static bool LooksLikeTimestampRow(string line)
    {
        var comma = line.IndexOf(',');
        return comma == 10 && DateOnly.TryParseExact(line[..comma], "yyyy-MM-dd",
            CultureInfo.InvariantCulture, DateTimeStyles.None, out _);
    }

    private static string[] SplitCsv(string line)
    {
        var result = new List<string>();
        var value = new StringBuilder();
        var quoted = false;

        for (var index = 0; index < line.Length; index++)
        {
            var ch = line[index];
            if (ch == '"')
            {
                if (quoted && index + 1 < line.Length && line[index + 1] == '"')
                {
                    value.Append('"');
                    index++;
                }
                else
                {
                    quoted = !quoted;
                }
            }
            else if (ch == ',' && !quoted)
            {
                result.Add(value.ToString());
                value.Clear();
            }
            else
            {
                value.Append(ch);
            }
        }

        result.Add(value.ToString());
        return result.ToArray();
    }

    private static string Normalize(string value) =>
        value.Trim().Trim('\0').Replace('\t', ' ');
}

public sealed record AmdSdkCoreSample(
    int Index,
    double? EffectiveFrequencyMHz,
    double? CurrentFrequencyMHz,
    double? C0ResidencyPercent,
    double? TemperatureC);

public sealed record AmdSdkCpuSample(
    DateTimeOffset Timestamp,
    double PackageTemperatureC,
    double? PptCurrentWatts,
    double? VddPowerWatts,
    double? SocPowerWatts,
    double? FmaxMHz,
    double? PeakSpeedMHz,
    double? PeakCoreVoltageV,
    double? AverageCoreVoltageV,
    double? SocVoltageV,
    double? FabricClockMHz,
    double? ChtcLimitC,
    IReadOnlyList<AmdSdkCoreSample> Cores,
    string FilePath,
    double AgeSeconds)
{
    public int CoreCount => Cores.Count;
    public double? MemoryClockMHz { get; init; }
    public double? MemoryVddioMillivolts { get; init; }

    public double? PeakCurrentCoreFrequencyMHz
    {
        get
        {
            var values = Cores.Where(item => item.CurrentFrequencyMHz is > 0)
                .Select(item => item.CurrentFrequencyMHz!.Value).ToArray();
            return values.Length > 0 ? values.Max() : PeakSpeedMHz;
        }
    }
}
