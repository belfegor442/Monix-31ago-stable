using System.IO;

namespace Monix.Desktop.Services.Detection;

public sealed record BackupDeletionBurst(
    string RootPath,
    int DeletedFileCount,
    DateTimeOffset WindowStart,
    DateTimeOffset WindowEnd,
    IReadOnlyList<string> SamplePaths);

/// <summary>
/// Detects concentrated deletion bursts only inside explicitly named backup repositories.
/// This is an activity signal, not proof of malicious intent or successful backup destruction.
/// </summary>
public sealed class BackupDeletionBurstDetector
{
    public static readonly TimeSpan DetectionWindow = TimeSpan.FromSeconds(30);
    public static readonly TimeSpan AlertCooldown = TimeSpan.FromMinutes(2);
    public const int MinimumDistinctFiles = 12;
    private const int MaximumSamples = 5;

    private static readonly HashSet<string> BackupDirectoryNames = new(StringComparer.OrdinalIgnoreCase)
    {
        "backup", "backups", "backupset", "backupsets", "windowsimagebackup",
        "filehistory", "file history", "systemimage", "system image",
        "veeam", "acronis", "macrium", "cobian", "duplicati", "restic",
        "borg", "backblaze", "crashplan", "idrive", "carbonite", "uraniumbackup"
    };

    private readonly object _sync = new();
    private readonly Dictionary<string, RootWindow> _windows = new(StringComparer.OrdinalIgnoreCase);

    public static bool TryGetBackupRoot(string path, out string rootPath)
    {
        rootPath = string.Empty;
        if (string.IsNullOrWhiteSpace(path))
            return false;

        try
        {
            var fullPath = Path.GetFullPath(path);
            var root = Path.GetPathRoot(fullPath);
            if (string.IsNullOrWhiteSpace(root))
                return false;

            var relative = fullPath[root.Length..];
            var segments = relative.Split(
                [Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar],
                StringSplitOptions.RemoveEmptyEntries);

            var current = root.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            foreach (var segment in segments)
            {
                current = current.Length == 0
                    ? segment
                    : current + Path.DirectorySeparatorChar + segment;

                if (!BackupDirectoryNames.Contains(segment))
                    continue;

                rootPath = current;
                return true;
            }
        }
        catch (Exception ex) when (ex is ArgumentException or IOException or UnauthorizedAccessException)
        {
        }

        return false;
    }

    public BackupDeletionBurst? Observe(string path, DateTimeOffset timestamp)
    {
        if (!TryGetBackupRoot(path, out var rootPath))
            return null;

        var normalizedPath = Path.GetFullPath(path);
        lock (_sync)
        {
            if (!_windows.TryGetValue(rootPath, out var window))
            {
                window = new RootWindow();
                _windows[rootPath] = window;
            }

            while (window.Deletions.Count > 0 &&
                   timestamp - window.Deletions.Peek().Timestamp > DetectionWindow)
            {
                window.Deletions.Dequeue();
            }

            if (window.Deletions.Any(item =>
                    item.Path.Equals(normalizedPath, StringComparison.OrdinalIgnoreCase)))
                return null;

            window.Deletions.Enqueue((normalizedPath, timestamp));
            if (window.Deletions.Count < MinimumDistinctFiles ||
                timestamp - window.LastAlert < AlertCooldown)
            {
                Prune(timestamp);
                return null;
            }

            var entries = window.Deletions.ToArray();
            window.LastAlert = timestamp;
            return new BackupDeletionBurst(
                rootPath,
                entries.Length,
                entries[0].Timestamp,
                entries[^1].Timestamp,
                entries.Take(MaximumSamples).Select(item => item.Path).ToArray());
        }
    }

    private void Prune(DateTimeOffset now)
    {
        if (_windows.Count <= 128)
            return;

        foreach (var pair in _windows.ToArray())
        {
            while (pair.Value.Deletions.Count > 0 &&
                   now - pair.Value.Deletions.Peek().Timestamp > DetectionWindow)
                pair.Value.Deletions.Dequeue();

            if (pair.Value.Deletions.Count == 0 &&
                now - pair.Value.LastAlert > AlertCooldown)
                _windows.Remove(pair.Key);
        }
    }

    private sealed class RootWindow
    {
        public Queue<(string Path, DateTimeOffset Timestamp)> Deletions { get; } = new();
        public DateTimeOffset LastAlert { get; set; } = DateTimeOffset.MinValue;
    }
}
