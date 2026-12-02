using System.Management;

namespace Monix.Desktop.Services;

/// <summary>
/// Windows GPU Engine performance-counter fallback. Uses real engine utilization
/// counters; it never estimates load from temperature, clocks, power or memory.
/// </summary>
public sealed class GpuPerformanceCounterReader
{
    private static readonly TimeSpan CacheDuration = TimeSpan.FromSeconds(2);
    private readonly object _sync = new();
    private DateTime _lastReadUtc = DateTime.MinValue;
    private double? _cachedValue;

    public double? ReadPercent()
    {
        lock (_sync)
        {
            if (DateTime.UtcNow - _lastReadUtc < CacheDuration)
                return _cachedValue;

            _lastReadUtc = DateTime.UtcNow;
            _cachedValue = ReadWmiCounters();
            return _cachedValue;
        }
    }

    private static double? ReadWmiCounters()
    {
        try
        {
            var options = new EnumerationOptions
            {
                Timeout = TimeSpan.FromSeconds(2),
                ReturnImmediately = false,
                Rewindable = false
            };
            using var searcher = new ManagementObjectSearcher(
                new ManagementScope(@"\\.\root\CIMV2"),
                new ObjectQuery("SELECT Name, UtilizationPercentage FROM Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine"),
                options);
            using var results = searcher.Get();

            var samples = new List<GpuEngineSample>();
            foreach (ManagementObject item in results)
            {
                using (item)
                {
                    var name = Convert.ToString(item["Name"], System.Globalization.CultureInfo.InvariantCulture);
                    if (string.IsNullOrWhiteSpace(name) ||
                        item["UtilizationPercentage"] is null)
                        continue;

                    var value = Convert.ToDouble(item["UtilizationPercentage"],
                        System.Globalization.CultureInfo.InvariantCulture);
                    if (double.IsFinite(value) && value >= 0)
                        samples.Add(new GpuEngineSample(name, value));
                }
            }

            return SelectUtilization(samples);
        }
        catch (Exception ex) when (ex is ManagementException or System.Runtime.InteropServices.COMException or
                                   UnauthorizedAccessException or InvalidOperationException or
                                   FormatException or InvalidCastException or OverflowException)
        {
            return null;
        }
    }

    public static double? SelectPreferredUtilization(double? vendorSensorPercent, double? windowsEnginePercent)
    {
        if (vendorSensorPercent.HasValue && double.IsFinite(vendorSensorPercent.Value) &&
            vendorSensorPercent.Value is >= 0 and <= 100)
            return vendorSensorPercent.Value;

        return windowsEnginePercent.HasValue && double.IsFinite(windowsEnginePercent.Value)
            ? Math.Clamp(windowsEnginePercent.Value, 0, 100)
            : null;
    }

    public static double? SelectUtilization(IEnumerable<GpuEngineSample> samples)
    {
        var valid = samples
            .Where(sample => !string.IsNullOrWhiteSpace(sample.Name) &&
                             double.IsFinite(sample.UtilizationPercent) &&
                             sample.UtilizationPercent >= 0)
            .ToArray();
        if (valid.Length == 0)
            return null;

        // GPU Engine instances are process-scoped. Taking only the largest PID
        // under-reports adapter load when several processes use the same engine.
        // Sum PIDs within one physical engine, then select the busiest 3D engine.
        // Do not add independent Copy/Video/3D engines together.
        var threeDimensional = valid
            .Where(sample => sample.Name.Contains("engtype_3D", StringComparison.OrdinalIgnoreCase))
            .ToArray();
        var preferred = threeDimensional.Length > 0 ? threeDimensional : valid;
        var grouped = preferred
            .Select(sample => (Sample: sample, Key: GetEngineGroupKey(sample.Name)))
            .ToArray();

        var parsedGroups = grouped.Where(item => item.Key is not null).ToArray();
        if (parsedGroups.Length == grouped.Length && parsedGroups.Length > 0)
        {
            var busiestEngine = parsedGroups
                .GroupBy(item => item.Key!, StringComparer.OrdinalIgnoreCase)
                .Select(group => group.Sum(item => item.Sample.UtilizationPercent))
                .DefaultIfEmpty(0)
                .Max();
            return Math.Clamp(busiestEngine, 0, 100);
        }

        // Compatibility fallback for provider names that do not expose the
        // standard LUID/physical-adapter/engine identity fields.
        return Math.Clamp(preferred.Max(sample => sample.UtilizationPercent), 0, 100);
    }

    private static string? GetEngineGroupKey(string name)
    {
        var luidStart = name.IndexOf("_luid_", StringComparison.OrdinalIgnoreCase);
        var physicalStart = name.IndexOf("_phys_", StringComparison.OrdinalIgnoreCase);
        var engineStart = name.IndexOf("_eng_", StringComparison.OrdinalIgnoreCase);
        var typeStart = name.IndexOf("_engtype_", StringComparison.OrdinalIgnoreCase);
        if (luidStart < 0 || physicalStart <= luidStart || engineStart <= physicalStart || typeStart <= engineStart)
            return null;

        var luid = name[(luidStart + 6)..physicalStart];
        var physical = name[(physicalStart + 6)..engineStart];
        var engine = name[(engineStart + 5)..typeStart];
        var type = name[(typeStart + 9)..];
        if (string.IsNullOrWhiteSpace(luid) || string.IsNullOrWhiteSpace(physical) ||
            string.IsNullOrWhiteSpace(engine) || string.IsNullOrWhiteSpace(type))
            return null;

        return $"{luid}|{physical}|{engine}|{type}";
    }
}

public readonly record struct GpuEngineSample(string Name, double UtilizationPercent);
