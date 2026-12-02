using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.ComponentModel;

namespace Monix.Desktop.Services.Detection;

public sealed class NetworkDetectionModule : DetectionModuleBase
{
    private const int AfInet = 2;
    private const int AfInet6 = 23;
    private const int TcpTableOwnerPidAll = 5;
    private const int UdpTableOwnerPid = 1;
    private const uint ErrorInsufficientBuffer = 122;
    private readonly Dictionary<string, TcpEndpoint> _tcp = new(StringComparer.Ordinal);
    private readonly Dictionary<string, UdpEndpoint> _udp = new(StringComparer.Ordinal);
    private CancellationTokenSource? _shutdown;
    private Task? _worker;
    private bool _hasBaseline;

    public NetworkDetectionModule()
        : base(new DetectionModuleDescriptor(
            "NETWORK",
            "Network and Communications Detection",
            "NETWORK",
            "TCP and UDP connection metadata",
            "activity",
            "IP Helper API · GetExtendedTcpTable / GetExtendedUdpTable",
            "Consulta local de tablas TCP/UDP con PID propietario cada 1 segundo; las instantáneas no capturan cargas útiles y UDP no aporta el destino remoto.",
            ["MONITOR", "DETECT", "TELEMETRY"]))
    {
    }

    protected override Task OnStartAsync(CancellationToken cancellationToken)
    {
        _shutdown = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        _worker = Task.Run(() => MonitorAsync(_shutdown.Token), CancellationToken.None);
        return Task.CompletedTask;
    }

    private async Task MonitorAsync(CancellationToken cancellationToken)
    {
        using var timer = new PeriodicTimer(TimeSpan.FromSeconds(1));
        do
        {
            cancellationToken.ThrowIfCancellationRequested();
            try
            {
                var currentTcp = ReadTcpConnections();
                var currentUdp = ReadUdpEndpoints();
                if (!_hasBaseline)
                {
                    foreach (var item in currentTcp)
                    {
                        _tcp[item.Key] = item.Value;
                        if (item.Value.State is "ESTABLISHED" or "LISTEN")
                        {
                            var listener = item.Value.State == "LISTEN";
                            var wildcard = item.Value.LocalAddress is "0.0.0.0" or "::";
                            Publish(
                                "INFO",
                                "CONFIRMED",
                                "NET-TCP-BASELINE",
                                $"[PROTOCOL=TCP] [STATE={item.Value.State}] [BIND={(wildcard ? "ALL_INTERFACES" : "SPECIFIC_ADDRESS")}] [LOCAL={item.Value.LocalAddress}:{item.Value.LocalPort}] " +
                                $"[REMOTE={item.Value.RemoteAddress}:{item.Value.RemotePort}] [PID={item.Value.ProcessId}] [PROCESS={item.Value.ProcessName}]",
                                "NETWORK",
                                listener ? "Puerto TCP en escucha (inicio)" : "Conexión TCP existente al iniciar",
                                "IP Helper API · TCP_TABLE_OWNER_PID_ALL",
                                "Inventario tomado al iniciar Monix; no representa necesariamente el momento exacto de apertura de la conexión.",
                                listener ? "configuration" : "activity");
                        }
                    }

                    foreach (var item in currentUdp)
                        _udp[item.Key] = item.Value;

                    PublishUdpBatches(
                        UdpEndpointChangeAggregator.CreateBatches(
                            "EXISTING",
                            currentUdp.Values.Select(ToObservation)),
                        isBaseline: true);

                    _hasBaseline = true;
                    Publish(
                        "INFO",
                        "CONFIRMED",
                        "NET-BASELINE",
                        $"Inventario de red inicializado: {_tcp.Count} endpoints TCP y {_udp.Count} endpoints UDP. Se registrarán altas y bajas posteriores.",
                        subcategory: "Inicialización",
                        nature: "diagnostics");
                }
                else
                {
                    CompareTcp(currentTcp);
                    CompareUdp(currentUdp);
                }

                if (State == DetectionModuleState.Degraded)
                    SetState(DetectionModuleState.Active);
            }
            catch (Win32Exception ex)
            {
                SetState(DetectionModuleState.Degraded, ex.Message);
                Publish(
                    "ERROR",
                    "CONFIRMED",
                    "NET-IPHELPER-ERROR",
                    $"No se pudieron consultar las tablas de conexiones de Windows: {ex.Message} (Win32={ex.NativeErrorCode}).",
                    subcategory: "Disponibilidad de fuente",
                    nature: "diagnostics");
            }
            catch (DllNotFoundException ex)
            {
                SetState(DetectionModuleState.Unavailable, ex.Message);
                Publish(
                    "ERROR",
                    "CONFIRMED",
                    "NET-IPHELPER-MISSING",
                    $"No está disponible iphlpapi.dll: {ex.Message}",
                    subcategory: "Disponibilidad de fuente",
                    nature: "diagnostics");
                return;
            }
        }
        while (await timer.WaitForNextTickAsync(cancellationToken).ConfigureAwait(false));
    }

    private void CompareTcp(Dictionary<string, TcpEndpoint> current)
    {
        var now = DateTimeOffset.UtcNow;
        foreach (var pair in current)
        {
            var endpoint = pair.Value;
            if (_tcp.TryGetValue(pair.Key, out var previous))
            {
                if (!string.Equals(previous.State, endpoint.State, StringComparison.Ordinal))
                {
                    var ownerUnresolved = endpoint.ProcessId == 0 && previous.ProcessId > 0;
                    var previousOwner = ownerUnresolved
                        ? $" [LAST_PID={previous.ProcessId}] [LAST_PROCESS={previous.ProcessName}] [OWNER=LAST_OBSERVED]"
                        : string.Empty;

                    Publish(
                        "INFO",
                        "CONFIRMED",
                        "NET-TCP-STATE",
                        $"[PROTOCOL=TCP] [OLD_STATE={previous.State}] [NEW_STATE={endpoint.State}] " +
                        $"[LOCAL={endpoint.LocalAddress}:{endpoint.LocalPort}] [REMOTE={endpoint.RemoteAddress}:{endpoint.RemotePort}] " +
                        $"[PID={endpoint.ProcessId}] [PROCESS={endpoint.ProcessName}]{previousOwner}",
                        "NETWORK",
                        "Cambio de estado TCP",
                        "IP Helper API · diferencia entre instantáneas",
                        ownerUnresolved
                            ? "Windows dejó de proporcionar el PID al entrar en la fase de cierre; se conserva solo el último proceso observado para esta misma conexión."
                            : "El cambio se observa entre sondeos; no se conoce el instante exacto de transición.",
                        "activity");
                }

                continue;
            }

            var listener = endpoint.State == "LISTEN";
            var terminal = endpoint.State is "TIME-WAIT" or "CLOSED" or "DELETE-TCB";
            var wildcard = endpoint.LocalAddress is "0.0.0.0" or "::";
            Publish(
                "INFO",
                "CONFIRMED",
                endpoint.State == "TIME-WAIT" ? "NET-TCP-TIME-WAIT" :
                    terminal ? "NET-TCP-CLOSED" : "NET-TCP-OPEN",
                $"[PROTOCOL=TCP] [STATE={endpoint.State}] [BIND={(wildcard ? "ALL_INTERFACES" : "SPECIFIC_ADDRESS")}] [LOCAL={endpoint.LocalAddress}:{endpoint.LocalPort}] " +
                $"[REMOTE={endpoint.RemoteAddress}:{endpoint.RemotePort}] [PID={endpoint.ProcessId}] [PROCESS={endpoint.ProcessName}]",
                "NETWORK",
                terminal ? "Conexión TCP en fase final de cierre" : listener ? "Puerto TCP en escucha" : "Conexión TCP",
                "IP Helper API · TCP_TABLE_OWNER_PID_ALL",
                terminal
                    ? "Estado terminal observado; TIME-WAIT no representa una conexión nueva."
                    : "El sondeo cada 1 segundo puede omitir conexiones de vida más corta; dirección de tráfico no inferida.",
                terminal ? "activity" : listener ? "configuration" : "activity");
        }

        foreach (var pair in _tcp)
        {
            if (current.ContainsKey(pair.Key) ||
                pair.Value.State is "TIME-WAIT" or "CLOSED" or "DELETE-TCB")
            {
                continue;
            }

            var elapsed = now - pair.Value.FirstSeen;
            Publish(
                "INFO",
                "CONFIRMED",
                "NET-TCP-CLOSED",
                $"[PROTOCOL=TCP] [LOCAL={pair.Value.LocalAddress}:{pair.Value.LocalPort}] " +
                $"[REMOTE={pair.Value.RemoteAddress}:{pair.Value.RemotePort}] [PID={pair.Value.ProcessId}] " +
                $"[PROCESS={pair.Value.ProcessName}] [OBSERVED_DURATION={elapsed.TotalSeconds:0.0}s]",
                "NETWORK",
                "Cierre de conexión TCP",
                "IP Helper API · diferencia entre instantáneas",
                "Duración observada por Monix; puede diferir de la duración real si la conexión se abrió antes de la línea base.",
                "activity");
        }

        foreach (var pair in current.ToArray())
        {
            if (_tcp.TryGetValue(pair.Key, out var previous))
                current[pair.Key] = pair.Value with { FirstSeen = previous.FirstSeen };
            else
                current[pair.Key] = pair.Value with { FirstSeen = now };
        }

        _tcp.Clear();
        foreach (var pair in current)
            _tcp[pair.Key] = pair.Value;
    }

    private void CompareUdp(Dictionary<string, UdpEndpoint> current)
    {
        var opened = current
            .Where(pair => !_udp.ContainsKey(pair.Key))
            .Select(pair => pair.Value)
            .Select(ToObservation)
            .ToArray();

        var released = _udp
            .Where(pair => !current.ContainsKey(pair.Key))
            .Select(pair => pair.Value)
            .Select(ToObservation)
            .ToArray();

        PublishUdpBatches(
            UdpEndpointChangeAggregator.CreateBatches("OPENED", opened),
            isBaseline: false);
        PublishUdpBatches(
            UdpEndpointChangeAggregator.CreateBatches("RELEASED", released),
            isBaseline: false);

        _udp.Clear();
        foreach (var pair in current)
            _udp[pair.Key] = pair.Value;
    }

    private void PublishUdpBatches(
        IReadOnlyList<UdpEndpointChangeBatch> batches,
        bool isBaseline)
    {
        foreach (var batch in batches)
        {
            var action = isBaseline ? "EXISTING" : batch.Action;
            var endpoints = batch.Endpoints;
            var wildcard = endpoints.Any(item => item.LocalAddress is "0.0.0.0" or "::");

            if (batch.IsAggregated)
            {
                var ports = string.Join(", ", endpoints
                    .Select(item => item.LocalPort)
                    .Distinct()
                    .OrderBy(port => port));
                var addresses = string.Join(", ", endpoints
                    .Select(item => item.LocalAddress)
                    .Distinct(StringComparer.OrdinalIgnoreCase)
                    .OrderBy(address => address, StringComparer.OrdinalIgnoreCase));
                var endpointList = string.Join("; ", endpoints
                    .Select(item => $"{item.LocalAddress}:{item.LocalPort}"));
                var id = isBaseline ? "NET-UDP-BASELINE-SUMMARY" : "NET-UDP-RANGE-SUMMARY";
                var eventName = action switch
                {
                    "OPENED" => "Apertura agrupada de endpoints UDP",
                    "RELEASED" => "Liberación agrupada de endpoints UDP",
                    _ => "Inventario agrupado de endpoints UDP"
                };

                Publish(
                    "INFO",
                    "CONFIRMED",
                    id,
                    $"[PROTOCOL=UDP] [ACTION={action}] [COUNT={endpoints.Count}] [PORTS={ports}] " +
                    $"[ADDRESSES={addresses}] [ENDPOINTS={endpointList}] [BIND={(wildcard ? "ALL_INTERFACES" : "SPECIFIC_ADDRESS")}] " +
                    $"[PID={batch.ProcessId}] [PROCESS={batch.ProcessName}]",
                    "NETWORK",
                    eventName,
                    "IP Helper API · UDP_TABLE_OWNER_PID",
                    "Resumen de varios endpoints UDP locales de rango alto del mismo proceso; no incluye destinos ni cargas útiles.",
                    isBaseline ? "configuration" : action == "OPENED" ? "configuration" : "activity");
                continue;
            }

            var endpoint = endpoints[0];
            var singleId = isBaseline
                ? "NET-UDP-BASELINE"
                : action == "OPENED" ? "NET-UDP-OPEN" : "NET-UDP-CLOSED";
            var singleDescription = isBaseline
                ? "Endpoint UDP existente al iniciar"
                : action == "OPENED" ? "Endpoint UDP asociado a proceso" : "Liberación de endpoint UDP";
            Publish(
                "INFO",
                "CONFIRMED",
                singleId,
                $"[PROTOCOL=UDP] [ACTION={action}] [BIND={(wildcard ? "ALL_INTERFACES" : "SPECIFIC_ADDRESS")}] " +
                $"[LOCAL={endpoint.LocalAddress}:{endpoint.LocalPort}] [PID={endpoint.ProcessId}] [PROCESS={endpoint.ProcessName}]",
                "NETWORK",
                singleDescription,
                isBaseline ? "IP Helper API · UDP_TABLE_OWNER_PID" : "IP Helper API · diferencia entre instantáneas",
                "UDP se observa como endpoint local; esta tabla no incluye destinos ni cargas útiles.",
                isBaseline || action == "OPENED" ? "configuration" : "activity");
        }
    }

    private static UdpEndpointObservation ToObservation(UdpEndpoint endpoint) =>
        new(endpoint.LocalAddress, endpoint.LocalPort, endpoint.ProcessId, endpoint.ProcessName);

    private static Dictionary<string, TcpEndpoint> ReadTcpConnections()
    {
        var result = new Dictionary<string, TcpEndpoint>(StringComparer.Ordinal);
        ReadTcpV4(result);
        ReadTcpV6(result);
        return result;
    }

    private static void ReadTcpV4(IDictionary<string, TcpEndpoint> result)
    {
        using var table = QueryTcpTable(AfInet);
        var rowSize = Marshal.SizeOf<MibTcpRowOwnerPid>();
        var count = ReadRowCount(table.Handle, table.Length, rowSize);
        for (var index = 0; index < count; index++)
        {
            var pointer = IntPtr.Add(table.Handle, sizeof(uint) + index * rowSize);
            var row = Marshal.PtrToStructure<MibTcpRowOwnerPid>(pointer);
            var local = new IPAddress(BitConverter.GetBytes(row.LocalAddress)).ToString();
            var remote = new IPAddress(BitConverter.GetBytes(row.RemoteAddress)).ToString();
            var localPort = ConvertPort(row.LocalPort);
            var remotePort = ConvertPort(row.RemotePort);
            var state = TcpStateName(row.State);
            var processName = ResolveProcessName(row.ProcessId);
            var endpoint = new TcpEndpoint(
                local, localPort, remote, remotePort, row.ProcessId, processName, state, DateTimeOffset.UtcNow);
            result[endpoint.Key] = endpoint;
        }
    }

    private static void ReadTcpV6(IDictionary<string, TcpEndpoint> result)
    {
        using var table = QueryTcpTable(AfInet6);
        var rowSize = Marshal.SizeOf<MibTcp6RowOwnerPid>();
        var count = ReadRowCount(table.Handle, table.Length, rowSize);
        for (var index = 0; index < count; index++)
        {
            var pointer = IntPtr.Add(table.Handle, sizeof(uint) + index * rowSize);
            var row = Marshal.PtrToStructure<MibTcp6RowOwnerPid>(pointer);
            var local = new IPAddress(row.LocalAddress ?? new byte[16], row.LocalScopeId).ToString();
            var remote = new IPAddress(row.RemoteAddress ?? new byte[16], row.RemoteScopeId).ToString();
            var localPort = ConvertPort(row.LocalPort);
            var remotePort = ConvertPort(row.RemotePort);
            var state = TcpStateName(row.State);
            var processName = ResolveProcessName(row.ProcessId);
            var endpoint = new TcpEndpoint(
                local, localPort, remote, remotePort, row.ProcessId, processName, state, DateTimeOffset.UtcNow);
            result[endpoint.Key] = endpoint;
        }
    }

    private static Dictionary<string, UdpEndpoint> ReadUdpEndpoints()
    {
        var result = new Dictionary<string, UdpEndpoint>(StringComparer.Ordinal);
        ReadUdpV4(result);
        ReadUdpV6(result);
        return result;
    }

    private static void ReadUdpV4(IDictionary<string, UdpEndpoint> result)
    {
        using var table = QueryUdpTable(AfInet);
        var rowSize = Marshal.SizeOf<MibUdpRowOwnerPid>();
        var count = ReadRowCount(table.Handle, table.Length, rowSize);
        for (var index = 0; index < count; index++)
        {
            var pointer = IntPtr.Add(table.Handle, sizeof(uint) + index * rowSize);
            var row = Marshal.PtrToStructure<MibUdpRowOwnerPid>(pointer);
            var local = new IPAddress(BitConverter.GetBytes(row.LocalAddress)).ToString();
            var port = ConvertPort(row.LocalPort);
            var processName = ResolveProcessName(row.ProcessId);
            var endpoint = new UdpEndpoint(local, port, row.ProcessId, processName);
            result[endpoint.Key] = endpoint;
        }
    }

    private static void ReadUdpV6(IDictionary<string, UdpEndpoint> result)
    {
        using var table = QueryUdpTable(AfInet6);
        var rowSize = Marshal.SizeOf<MibUdp6RowOwnerPid>();
        var count = ReadRowCount(table.Handle, table.Length, rowSize);
        for (var index = 0; index < count; index++)
        {
            var pointer = IntPtr.Add(table.Handle, sizeof(uint) + index * rowSize);
            var row = Marshal.PtrToStructure<MibUdp6RowOwnerPid>(pointer);
            var local = new IPAddress(row.LocalAddress ?? new byte[16], row.LocalScopeId).ToString();
            var port = ConvertPort(row.LocalPort);
            var processName = ResolveProcessName(row.ProcessId);
            var endpoint = new UdpEndpoint(local, port, row.ProcessId, processName);
            result[endpoint.Key] = endpoint;
        }
    }

    private static NativeTable QueryTcpTable(int addressFamily)
    {
        uint length = 0;
        var status = GetExtendedTcpTable(IntPtr.Zero, ref length, true, addressFamily, TcpTableOwnerPidAll, 0);
        if (status != ErrorInsufficientBuffer && status != 0)
            throw new Win32Exception((int)status);

        if (length == 0)
            return new NativeTable(IntPtr.Zero, 0);

        var buffer = Marshal.AllocHGlobal(checked((int)length));
        status = GetExtendedTcpTable(buffer, ref length, true, addressFamily, TcpTableOwnerPidAll, 0);
        if (status != 0)
        {
            Marshal.FreeHGlobal(buffer);
            throw new Win32Exception((int)status);
        }

        return new NativeTable(buffer, checked((int)length));
    }

    private static NativeTable QueryUdpTable(int addressFamily)
    {
        uint length = 0;
        var status = GetExtendedUdpTable(IntPtr.Zero, ref length, true, addressFamily, UdpTableOwnerPid, 0);
        if (status != ErrorInsufficientBuffer && status != 0)
            throw new Win32Exception((int)status);

        if (length == 0)
            return new NativeTable(IntPtr.Zero, 0);

        var buffer = Marshal.AllocHGlobal(checked((int)length));
        status = GetExtendedUdpTable(buffer, ref length, true, addressFamily, UdpTableOwnerPid, 0);
        if (status != 0)
        {
            Marshal.FreeHGlobal(buffer);
            throw new Win32Exception((int)status);
        }

        return new NativeTable(buffer, checked((int)length));
    }

    private static int ReadRowCount(IntPtr buffer, int length, int rowSize)
    {
        if (buffer == IntPtr.Zero || length < sizeof(uint) || rowSize <= 0)
            return 0;

        var declaredCount = Math.Max(0, Marshal.ReadInt32(buffer));
        var physicallyAvailable = Math.Max(0, (length - sizeof(uint)) / rowSize);
        return Math.Min(Math.Min(declaredCount, physicallyAvailable), 100_000);
    }

    private static ushort ConvertPort(uint networkPort)
    {
        var raw = unchecked((short)(networkPort & 0xFFFF));
        return unchecked((ushort)IPAddress.NetworkToHostOrder(raw));
    }

    private static string TcpStateName(uint state) => state switch
    {
        2 => "LISTEN",
        3 => "SYN-SENT",
        4 => "SYN-RECEIVED",
        5 => "ESTABLISHED",
        6 => "FIN-WAIT-1",
        7 => "FIN-WAIT-2",
        8 => "CLOSE-WAIT",
        9 => "CLOSING",
        10 => "LAST-ACK",
        11 => "TIME-WAIT",
        12 => "DELETE-TCB",
        _ => "CLOSED"
    };

    private static string ResolveProcessName(uint processId)
    {
        if (processId == 0)
            return "Unknown";

        try
        {
            using var process = Process.GetProcessById(checked((int)processId));
            return process.ProcessName;
        }
        catch (ArgumentException)
        {
            return "Unknown";
        }
        catch (InvalidOperationException)
        {
            return "Unknown";
        }
        catch (Win32Exception)
        {
            return "AccessDenied";
        }
    }

    private sealed class NativeTable : IDisposable
    {
        public NativeTable(IntPtr handle, int length)
        {
            Handle = handle;
            Length = length;
        }

        public IntPtr Handle { get; }
        public int Length { get; }

        public void Dispose()
        {
            if (Handle != IntPtr.Zero)
                Marshal.FreeHGlobal(Handle);
        }
    }

    private sealed record TcpEndpoint(
        string LocalAddress,
        ushort LocalPort,
        string RemoteAddress,
        ushort RemotePort,
        uint ProcessId,
        string ProcessName,
        string State,
        DateTimeOffset FirstSeen)
    {
        // A TCP connection is identified by its endpoint tuple, not by the owner PID.
        // Windows may report PID 0 during TIME-WAIT after the owning process has exited.
        public string Key =>
            $"{LocalAddress}:{LocalPort}|{RemoteAddress}:{RemotePort}";
    }

    private sealed record UdpEndpoint(
        string LocalAddress,
        ushort LocalPort,
        uint ProcessId,
        string ProcessName)
    {
        public string Key => $"{ProcessId}|{LocalAddress}:{LocalPort}";
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MibTcpRowOwnerPid
    {
        public uint State;
        public uint LocalAddress;
        public uint LocalPort;
        public uint RemoteAddress;
        public uint RemotePort;
        public uint ProcessId;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MibTcp6RowOwnerPid
    {
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
        public byte[]? LocalAddress;
        public uint LocalScopeId;
        public uint LocalPort;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
        public byte[]? RemoteAddress;
        public uint RemoteScopeId;
        public uint RemotePort;
        public uint State;
        public uint ProcessId;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MibUdpRowOwnerPid
    {
        public uint LocalAddress;
        public uint LocalPort;
        public uint ProcessId;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MibUdp6RowOwnerPid
    {
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
        public byte[]? LocalAddress;
        public uint LocalScopeId;
        public uint LocalPort;
        public uint ProcessId;
    }

    [DllImport("iphlpapi.dll", SetLastError = true)]
    private static extern uint GetExtendedTcpTable(
        IntPtr tcpTable,
        ref uint outBufferLength,
        [MarshalAs(UnmanagedType.Bool)] bool sort,
        int ipVersion,
        int tableClass,
        uint reserved);

    [DllImport("iphlpapi.dll", SetLastError = true)]
    private static extern uint GetExtendedUdpTable(
        IntPtr udpTable,
        ref uint outBufferLength,
        [MarshalAs(UnmanagedType.Bool)] bool sort,
        int ipVersion,
        int tableClass,
        uint reserved);

    protected override async Task OnStopAsync(CancellationToken cancellationToken)
    {
        if (_shutdown is null)
            return;

        _shutdown.Cancel();
        if (_worker is not null)
        {
            try
            {
                await _worker.WaitAsync(TimeSpan.FromSeconds(5), cancellationToken).ConfigureAwait(false);
            }
            catch (OperationCanceledException)
            {
            }
            catch (TimeoutException)
            {
                SetState(DetectionModuleState.Degraded, "La captura de red tardó demasiado en detenerse.");
            }
        }

        _shutdown.Dispose();
        _shutdown = null;
        _worker = null;
    }
}