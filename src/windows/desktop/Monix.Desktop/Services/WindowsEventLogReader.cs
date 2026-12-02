using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.Json;

namespace Monix.Desktop.Services;

public static class WindowsEventLogReader
{
    public static async Task<IReadOnlyList<WindowsEventEntry>> ReadLatestAsync(
        int maximumCount = 40,
        CancellationToken cancellationToken = default)
    {
        maximumCount = Math.Clamp(maximumCount, 1, 2_000);

        var powershell = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.Windows),
            "System32",
            "WindowsPowerShell",
            "v1.0",
            "powershell.exe");

        if (!File.Exists(powershell))
            return Array.Empty<WindowsEventEntry>();

        var script = "[Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false); " +
                     "$ErrorActionPreference='SilentlyContinue'; " +
                     "$items=@(Get-WinEvent -LogName System,Application -MaxEvents " +
                     maximumCount.ToString(System.Globalization.CultureInfo.InvariantCulture) +
                     " | ForEach-Object { [PSCustomObject]@{ " +
                     "Channel=$_.LogName; Id=$_.Id; RecordId=$_.RecordId; Level=$_.LevelDisplayName; " +
                     "Timestamp=$_.TimeCreated.ToString('dd/MM/yyyy HH:mm:ss'); " +
                     "Provider=$_.ProviderName; " +
                     "Message=(($_.Message -replace '[\\r\\n]+',' ').Trim()) } }); " +
                     "ConvertTo-Json -InputObject $items -Compress -Depth 3";

        var start = new ProcessStartInfo(powershell)
        {
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            StandardOutputEncoding = new UTF8Encoding(encoderShouldEmitUTF8Identifier: false),
            StandardErrorEncoding = new UTF8Encoding(encoderShouldEmitUTF8Identifier: false),
            WorkingDirectory = AppContext.BaseDirectory
        };
        start.ArgumentList.Add("-NoLogo");
        start.ArgumentList.Add("-NoProfile");
        start.ArgumentList.Add("-NonInteractive");
        start.ArgumentList.Add("-ExecutionPolicy");
        start.ArgumentList.Add("Bypass");
        start.ArgumentList.Add("-Command");
        start.ArgumentList.Add(script);

        using var process = new Process { StartInfo = start };
        try
        {
            if (!process.Start())
                return Array.Empty<WindowsEventEntry>();

            var outputTask = process.StandardOutput.ReadToEndAsync(cancellationToken);
            var errorTask = process.StandardError.ReadToEndAsync(cancellationToken);

            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            timeout.CancelAfter(TimeSpan.FromSeconds(12));

            try
            {
                await process.WaitForExitAsync(timeout.Token);
            }
            catch (OperationCanceledException)
            {
                try
                {
                    process.Kill(entireProcessTree: true);
                }
                catch (InvalidOperationException)
                {
                }
                catch (System.ComponentModel.Win32Exception)
                {
                }

                try
                {
                    await Task.WhenAll(outputTask, errorTask).WaitAsync(TimeSpan.FromSeconds(2));
                }
                catch (Exception)
                {
                }

                if (cancellationToken.IsCancellationRequested)
                    throw;

                return Array.Empty<WindowsEventEntry>();
            }

            var output = await outputTask;
            await errorTask;
            if (process.ExitCode != 0 || string.IsNullOrWhiteSpace(output))
                return Array.Empty<WindowsEventEntry>();

            return Parse(output);
        }
        catch (OperationCanceledException)
        {
            throw;
        }
        catch (InvalidOperationException)
        {
            return Array.Empty<WindowsEventEntry>();
        }
        catch (System.ComponentModel.Win32Exception)
        {
            return Array.Empty<WindowsEventEntry>();
        }
        catch (JsonException)
        {
            return Array.Empty<WindowsEventEntry>();
        }
    }

    private static IReadOnlyList<WindowsEventEntry> Parse(string json)
    {
        using var document = JsonDocument.Parse(json);
        var root = document.RootElement;
        var entries = new List<WindowsEventEntry>();

        if (root.ValueKind == JsonValueKind.Array)
        {
            foreach (var item in root.EnumerateArray())
                AddEntry(item, entries);
        }
        else if (root.ValueKind == JsonValueKind.Object)
        {
            AddEntry(root, entries);
        }

        return entries;
    }

    private static void AddEntry(JsonElement item, ICollection<WindowsEventEntry> entries)
    {
        string Read(string name) =>
            item.TryGetProperty(name, out var value) && value.ValueKind != JsonValueKind.Null
                ? value.ToString()
                : string.Empty;

        entries.Add(new WindowsEventEntry(
            Read("Channel"),
            Read("Id"),
            string.IsNullOrWhiteSpace(Read("Level")) ? "Information" : Read("Level"),
            Read("Timestamp"),
            Read("Provider"),
            Read("Message"),
            Read("RecordId")));
    }
}

public sealed record WindowsEventEntry(
    string Channel,
    string Id,
    string Level,
    string Timestamp,
    string Provider,
    string Message,
    string RecordId);
