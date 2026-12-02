namespace Monix.Desktop.Services.Detection;

public sealed record UdpEndpointObservation(
    string LocalAddress,
    ushort LocalPort,
    uint ProcessId,
    string ProcessName);

public sealed record UdpEndpointChangeBatch(
    string Action,
    uint ProcessId,
    string ProcessName,
    IReadOnlyList<UdpEndpointObservation> Endpoints,
    bool IsAggregated);

public static class UdpEndpointChangeAggregator
{
    // Windows commonly allocates dynamic client ports from 49152 upward.
    // These are grouped for readability, not discarded.
    public const ushort HighPortThreshold = 49152;

    public static IReadOnlyList<UdpEndpointChangeBatch> CreateBatches(
        string action,
        IEnumerable<UdpEndpointObservation> observations)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(action);
        ArgumentNullException.ThrowIfNull(observations);

        var snapshot = observations
            .Where(item => item is not null)
            .ToArray();

        var batches = new List<UdpEndpointChangeBatch>();

        foreach (var endpoint in snapshot.Where(item => item.LocalPort < HighPortThreshold))
        {
            batches.Add(new UdpEndpointChangeBatch(
                action,
                endpoint.ProcessId,
                endpoint.ProcessName,
                [endpoint],
                IsAggregated: false));
        }

        var highPortGroups = snapshot
            .Where(item => item.LocalPort >= HighPortThreshold)
            .GroupBy(item => (
                item.ProcessId,
                ProcessName: (item.ProcessName ?? string.Empty).ToUpperInvariant()))
            .OrderBy(group => group.Key.ProcessId)
            .ThenBy(group => group.Key.ProcessName, StringComparer.OrdinalIgnoreCase);

        foreach (var group in highPortGroups)
        {
            var endpoints = group
                .OrderBy(item => item.LocalPort)
                .ThenBy(item => item.LocalAddress, StringComparer.OrdinalIgnoreCase)
                .ToArray();

            if (endpoints.Length == 1)
            {
                batches.Add(new UdpEndpointChangeBatch(
                    action,
                    group.Key.ProcessId,
                    endpoints[0].ProcessName,
                    endpoints,
                    IsAggregated: false));
                continue;
            }

            batches.Add(new UdpEndpointChangeBatch(
                action,
                group.Key.ProcessId,
                endpoints[0].ProcessName,
                endpoints,
                IsAggregated: true));
        }

        return batches;
    }

}
