using Microsoft.Win32;
using System.IO;
using System.Security;
using System.Security.Cryptography;
using System.Text;
using System.ComponentModel;

namespace Monix.Desktop.Services.Detection;

public sealed class RegistryPersistenceDetectionModule : DetectionModuleBase
{
    private static readonly RegistrySnapshotTarget[] Targets =
    [
        new(RegistryHive.CurrentUser, @"Software\Microsoft\Windows\CurrentVersion\Run", "HKCU"),
        new(RegistryHive.CurrentUser, @"Software\Microsoft\Windows\CurrentVersion\RunOnce", "HKCU"),
        new(RegistryHive.CurrentUser, @"Software\Microsoft\Windows\CurrentVersion\Policies\Explorer\Run", "HKCU"),
        new(RegistryHive.LocalMachine, @"Software\Microsoft\Windows\CurrentVersion\Run", "HKLM"),
        new(RegistryHive.LocalMachine, @"Software\Microsoft\Windows\CurrentVersion\RunOnce", "HKLM"),
        new(RegistryHive.LocalMachine, @"Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Run", "HKLM"),
        new(RegistryHive.LocalMachine, @"Software\Microsoft\Windows NT\CurrentVersion\Winlogon", "HKLM")
    ];

    private static readonly TimeSpan ReconciliationInterval = TimeSpan.FromSeconds(60);
    private static readonly TimeSpan WatchRetryInterval = TimeSpan.FromSeconds(15);

    private readonly Dictionary<string, string> _baseline = new(StringComparer.OrdinalIgnoreCase);
    private CancellationTokenSource? _shutdown;
    private Task? _worker;

    public RegistryPersistenceDetectionModule()
        : base(new DetectionModuleDescriptor(
            "REGISTRY-PERSISTENCE",
            "Registry Persistence and Startup Monitoring",
            "REGISTRY",
            "Autostart and logon configuration",
            "configuration",
            "RegNotifyChangeKeyValue · asynchronous native subscriptions + 60-second reconciliation",
            "Subscribes to value/name changes on selected Run, RunOnce, Explorer Policy and Winlogon keys. Uses read-only registry handles, watches the nearest existing parent when a target key is absent, and reconciles snapshots every 60 seconds. No process attribution is inferred.",
            ["MONITOR", "DETECT", "INTEGRITY", "CONFIGURATION"]))
    {
    }

    protected override Task OnStartAsync(CancellationToken cancellationToken)
    {
        _shutdown = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        _worker = Task.Run(() => MonitorAsync(_shutdown.Token), CancellationToken.None);
        return Task.CompletedTask;
    }

    private Task MonitorAsync(CancellationToken cancellationToken)
    {
        var watches = new List<RegistryTargetWatch>(Targets.Length);
        try
        {
            foreach (var target in Targets)
                watches.Add(CreateWatch(target));

            // Arm all native notifications before taking the baseline. Writes that
            // race with baseline capture remain signaled for the first reconciliation.
            var snapshot = CaptureSnapshot(out var readableKeys, out var failedKeys);
            _baseline.Clear();
            foreach (var pair in snapshot)
                _baseline[pair.Key] = pair.Value;

            Publish(
                "INFO",
                "CONFIRMED",
                "REGISTRY-BASELINE",
                $"[VALUES={snapshot.Count}] [KEYS_READ={readableKeys}] [WATCHERS_ACTIVE={watches.Count(watch => watch.Watcher is not null)}] [SOURCE=RegNotifyChangeKeyValue] Línea base de persistencia del registro establecida; no se importan valores históricos.",
                subcategory: "Línea base",
                nature: "diagnostics",
                activeSubscriptions: watches.Count(watch => watch.Watcher is not null),
                expectedSubscriptions: Targets.Length);

            UpdateHealth(watches, readableKeys, failedKeys, "Línea base inicializada.");

            var lastReconciliationUtc = DateTimeOffset.UtcNow;
            while (!cancellationToken.IsCancellationRequested)
            {
                var activeWatches = watches
                    .Where(watch => watch.Watcher is not null)
                    .ToArray();

                var waitHandles = activeWatches
                    .Select(watch => watch.Watcher!.Signal)
                    .Append(cancellationToken.WaitHandle)
                    .ToArray();

                var retryUnavailable = watches.Any(watch => watch.Watcher is null);
                var timeout = retryUnavailable ? WatchRetryInterval : ReconciliationInterval;
                var signaled = WaitHandle.WaitAny(waitHandles, timeout);

                if (signaled == waitHandles.Length - 1 ||
                    cancellationToken.IsCancellationRequested)
                    break;

                var eventSource = "Reconciliación periódica";
                var eventTimestamp = DateTimeOffset.UtcNow;

                if (signaled != WaitHandle.WaitTimeout)
                {
                    var triggered = activeWatches[signaled];
                    eventSource = triggered.BuildSourceDescription();

                    try
                    {
                        // Rearm before reading values so changes that occur while
                        // the snapshot is being collected generate another signal.
                        triggered.Watcher!.Rearm();
                    }
                    catch (Exception ex) when (ex is Win32Exception or ObjectDisposedException or InvalidOperationException)
                    {
                        triggered.ReplaceWatcher(CreateWatch(triggered.Target));
                        eventSource += $" · rearmado: {ex.GetType().Name}";
                    }
                }
                else
                {
                    foreach (var unavailable in watches.Where(watch => watch.Watcher is null).ToArray())
                        unavailable.ReplaceWatcher(CreateWatch(unavailable.Target));
                }

                var current = CaptureSnapshot(out readableKeys, out failedKeys);
                var changesBefore = CountChanges(_baseline, current);
                PublishChanges(current, eventTimestamp, eventSource);

                if (changesBefore == 0 && signaled != WaitHandle.WaitTimeout)
                {
                    Publish(
                        "INFO",
                        "CONFIRMED",
                        "REGISTRY-NOTIFY-NO-DIFF",
                        $"[WATCH_PATH={Sanitize(eventSource, 500)}] Windows notificó un cambio en el registro, pero el snapshot no mostró diferencias de valor persistentes. Puede tratarse de una modificación transitoria, cambio de nombre de subclave o varias escrituras coalescidas.",
                        subcategory: "Notificación nativa",
                        source: "RegNotifyChangeKeyValue · snapshot reconciliation",
                        requirements: "Acceso de lectura y notificación a la clave observada",
                        nature: "diagnostics",
                        timestamp: eventTimestamp);
                }

                UpdateHealth(
                    watches,
                    readableKeys,
                    failedKeys,
                    signaled == WaitHandle.WaitTimeout
                        ? "Reconciliación periódica."
                        : $"Notificación nativa recibida: {eventSource}.");

                if (signaled == WaitHandle.WaitTimeout)
                    lastReconciliationUtc = DateTimeOffset.UtcNow;
                else if (DateTimeOffset.UtcNow - lastReconciliationUtc >= ReconciliationInterval)
                    lastReconciliationUtc = DateTimeOffset.UtcNow;
            }
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or SecurityException or InvalidOperationException or Win32Exception)
        {
            SetState(DetectionModuleState.Degraded, ex.Message);
            Publish(
                "WARNING",
                "CONFIRMED",
                "REGISTRY-CAPTURE-ERROR",
                $"No se pudo completar la captura de cambios del registro: {ex.GetType().Name}: {ex.Message}",
                subcategory: "Disponibilidad de fuente",
                nature: "diagnostics");
        }
        finally
        {
            foreach (var watch in watches)
                watch.Dispose();
        }

        return Task.CompletedTask;
    }

    private static int CountChanges(
        IReadOnlyDictionary<string, string> previous,
        IReadOnlyDictionary<string, string> current)
    {
        var changed = current.Count(pair =>
            !previous.TryGetValue(pair.Key, out var oldValue) ||
            !string.Equals(oldValue, pair.Value, StringComparison.Ordinal));
        var removed = previous.Keys.Count(key => !current.ContainsKey(key));
        return changed + removed;
    }

    private void UpdateHealth(
        IReadOnlyCollection<RegistryTargetWatch> watches,
        int readableKeys,
        int failedKeys,
        string reason)
    {
        var active = watches.Count(watch => watch.Watcher is not null);
        var exact = watches.Count(watch => watch.Watcher is not null && watch.IsExactTarget);
        var missing = watches.Count - active;
        var state = active == Targets.Length && failedKeys == 0 && readableKeys > 0
            ? DetectionModuleState.Active
            : DetectionModuleState.Degraded;

        var unavailableDetail = string.Join(
            "; ",
            watches.Where(watch => watch.Watcher is null)
                .Select(watch => $"{watch.Target.DisplayHive}\\{watch.Target.Path}: {watch.Detail}")
                .Take(4));
        if (watches.Count(watch => watch.Watcher is null) > 4)
            unavailableDetail += $"; y {watches.Count(watch => watch.Watcher is null) - 4} más";

        var detail =
            $"{active}/{Targets.Length} suscripciones nativas activas ({exact} sobre la clave exacta); " +
            $"{readableKeys}/{Targets.Length} claves consultables; errores de lectura={failedKeys}; suscripciones sin cobertura={missing}. " +
            (string.IsNullOrWhiteSpace(unavailableDetail) ? string.Empty : $"Sin cobertura: {unavailableDetail}. ") +
            reason;

        if (state != State || !string.Equals(detail, _lastHealthDetail, StringComparison.Ordinal))
        {
            _lastHealthDetail = detail;
            SetState(state, detail);
        }
    }

    private string _lastHealthDetail = string.Empty;

    private static RegistryTargetWatch CreateWatch(RegistrySnapshotTarget target)
    {
        try
        {
            using var hive = RegistryKey.OpenBaseKey(target.Hive, RegistryView.Default);
            var candidate = target.Path;

            while (!string.IsNullOrWhiteSpace(candidate))
            {
                var key = hive.OpenSubKey(candidate, writable: false);
                if (key is not null)
                {
                    try
                    {
                        var watcher = new RegistryKeyChangeWatcher(key, watchSubtree: true);
                        return new RegistryTargetWatch(target, watcher, candidate);
                    }
                    catch
                    {
                        key.Dispose();
                        throw;
                    }
                }

                var separator = candidate.LastIndexOf('\\');
                candidate = separator > 0 ? candidate[..separator] : string.Empty;
            }

            return new RegistryTargetWatch(
                target,
                null,
                string.Empty,
                "No existe la clave objetivo ni un antecesor accesible para observar su creación.");
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or SecurityException or Win32Exception)
        {
            return new RegistryTargetWatch(
                target,
                null,
                string.Empty,
                $"{ex.GetType().Name}: {ex.Message}");
        }
    }

    private Dictionary<string, string> CaptureSnapshot(out int readableKeys, out int failedKeys)
    {
        var snapshot = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        readableKeys = 0;
        failedKeys = 0;

        foreach (var target in Targets)
        {
            try
            {
                using var hive = RegistryKey.OpenBaseKey(target.Hive, RegistryView.Default);
                using var key = hive.OpenSubKey(target.Path, writable: false);
                if (key is null)
                    continue;

                readableKeys++;
                foreach (var valueName in key.GetValueNames())
                {
                    var value = key.GetValue(
                        valueName,
                        null,
                        RegistryValueOptions.DoNotExpandEnvironmentNames);
                    var kind = key.GetValueKind(valueName);
                    var material = Encoding.UTF8.GetBytes($"{kind}|{NormalizeValue(value)}");
                    var fingerprint = Convert.ToHexString(SHA256.HashData(material));
                    snapshot[$"{target.DisplayHive}\\{target.Path}\\{valueName}"] =
                        $"{kind}|SHA256:{fingerprint}";
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or SecurityException)
            {
                failedKeys++;
            }
        }

        return snapshot;
    }

    private void PublishChanges(
        IReadOnlyDictionary<string, string> current,
        DateTimeOffset eventTimestamp,
        string eventSource)
    {
        foreach (var pair in current)
        {
            if (!_baseline.TryGetValue(pair.Key, out var oldValue))
            {
                PublishRegistryEvent("CREATED", pair.Key, pair.Value, eventTimestamp, eventSource);
                continue;
            }

            if (!string.Equals(oldValue, pair.Value, StringComparison.Ordinal))
                PublishRegistryEvent("MODIFIED", pair.Key, pair.Value, eventTimestamp, eventSource);
        }

        foreach (var pair in _baseline)
        {
            if (!current.ContainsKey(pair.Key))
                PublishRegistryEvent("REMOVED", pair.Key, string.Empty, eventTimestamp, eventSource);
        }

        _baseline.Clear();
        foreach (var pair in current)
            _baseline[pair.Key] = pair.Value;
    }

    private void PublishRegistryEvent(
        string operation,
        string valuePath,
        string value,
        DateTimeOffset eventTimestamp,
        string eventSource)
    {
        var winlogon = valuePath.Contains("\\Winlogon\\", StringComparison.OrdinalIgnoreCase);
        var severity = winlogon ? "WARNING" : "INFO";
        var safeValue = Sanitize(value, 700);

        Publish(
            severity,
            "CONFIRMED",
            operation switch
            {
                "CREATED" => "REGISTRY-VALUE-CREATED",
                "REMOVED" => "REGISTRY-VALUE-REMOVED",
                _ => "REGISTRY-VALUE-MODIFIED"
            },
            $"[OPERATION={operation}] [VALUE_PATH={Sanitize(valuePath, 500)}] [VALUE_HASH={safeValue}] [WATCH_PATH={Sanitize(eventSource, 500)}]",
            "REGISTRY",
            winlogon ? "Configuración Winlogon" : "Inicio automático",
            "RegNotifyChangeKeyValue · comparación de snapshots",
            "Notificación nativa de cambio seguida de comparación del registro; no incluye atribución fiable del proceso o usuario que lo realizó.",
            "configuration",
            eventTimestamp);
    }

    private static string NormalizeValue(object? value) => value switch
    {
        null => string.Empty,
        byte[] bytes => Convert.ToHexString(bytes),
        string[] strings => string.Join(";", strings),
        Array array => string.Join(";", array.Cast<object?>().Select(item => Convert.ToString(item))),
        _ => Convert.ToString(value, System.Globalization.CultureInfo.InvariantCulture) ?? string.Empty
    };

    private static string Sanitize(string value, int maximumLength)
    {
        var normalized = string.Join(' ', value.Split(['\r', '\n', '\t'], StringSplitOptions.RemoveEmptyEntries));
        normalized = normalized.Replace("[", "(", StringComparison.Ordinal)
            .Replace("]", ")", StringComparison.Ordinal);
        return normalized.Length <= maximumLength ? normalized : normalized[..maximumLength] + "…";
    }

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
            catch (OperationCanceledException) when (_shutdown.IsCancellationRequested)
            {
            }
            catch (TimeoutException)
            {
                SetState(DetectionModuleState.Degraded, "La notificación del registro tardó demasiado en detenerse.");
            }
        }

        _shutdown.Dispose();
        _shutdown = null;
        _worker = null;
    }

    private sealed class RegistryTargetWatch : IDisposable
    {
        public RegistryTargetWatch(
            RegistrySnapshotTarget target,
            RegistryKeyChangeWatcher? watcher,
            string anchorPath,
            string detail = "")
        {
            Target = target;
            Watcher = watcher;
            AnchorPath = anchorPath;
            Detail = detail;
        }

        public RegistrySnapshotTarget Target { get; }
        public RegistryKeyChangeWatcher? Watcher { get; private set; }
        public string AnchorPath { get; private set; }
        public string Detail { get; private set; }
        public bool IsExactTarget =>
            string.Equals(AnchorPath, Target.Path, StringComparison.OrdinalIgnoreCase);

        public string BuildSourceDescription() =>
            $"{Target.DisplayHive}\\{Target.Path} · anchor={Target.DisplayHive}\\{AnchorPath}" +
            (IsExactTarget ? string.Empty : " · watching nearest existing ancestor");

        public void ReplaceWatcher(RegistryTargetWatch replacement)
        {
            Watcher?.Dispose();
            Watcher = replacement.Watcher;
            AnchorPath = replacement.AnchorPath;
            Detail = replacement.Detail;
        }

        public void Dispose()
        {
            Watcher?.Dispose();
            Watcher = null;
        }
    }

    private sealed record RegistrySnapshotTarget(
        RegistryHive Hive,
        string Path,
        string DisplayHive);
}
