using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Windows.Media;

namespace Monix.Desktop.ViewModels;

public sealed class DashboardViewModel : INotifyPropertyChanged
{
    private readonly List<LogRow> _allLogs;
    private readonly List<EventRow> _allEvents;
    private bool _showLogErrors;
    private bool _showEventErrors;
    private bool _isPaused;
    private string _logSearch = string.Empty;
    private string _currentClock = DateTime.Now.ToString("HH:mm:ss  dd/MM/yyyy");

    public event PropertyChangedEventHandler? PropertyChanged;

    public DashboardViewModel()
    {
        Processes = new ObservableCollection<ProcessRow>
        {
            new("2480", "Monix.exe", "3.2%", "145 MB", "En ejec.", true),
            new("1764", "explorer.exe", "1.8%", "132 MB", "En ejec."),
            new("3220", "chrome.exe", "6.4%", "412 MB", "En ejec."),
            new("3896", "discord.exe", "2.1%", "275 MB", "En ejec."),
            new("4104", "steam.exe", "1.5%", "198 MB", "En ejec."),
            new("4520", "svchost.exe", "0.7%", "87 MB", "En ejec."),
            new("4788", "dwm.exe", "0.9%", "120 MB", "En ejec."),
            new("5024", "NVIDIA Share.exe", "0.6%", "64 MB", "En ejec.")
        };

        _allLogs = new List<LogRow>
        {
            new("14:36:12", "Monix.Core", "INFO", "-", "Inicio OK."),
            new("14:36:13", "System", "DEBUG", "-", "Carga módulos."),
            new("14:36:15", "GPU", "INFO", "-", "GPU OK."),
            new("14:36:17", "Windows", "NOTICE", "-", "Servicio activo."),
            new("14:36:19", "Network", "WARNING", "1001", "Latencia alta."),
            new("14:36:22", "Disk", "ERROR", "2003", "Error de lectura."),
            new("14:36:24", "System", "CRITICAL", "0xA1", "Temperatura alta."),
            new("14:36:26", "Monix.Core", "FATAL", "-", "Fallo crítico.")
        };
        Logs = new ObservableCollection<LogRow>(_allLogs);

        _allEvents = new List<EventRow>
        {
            new("Application", "1000", "Error", "18/11/2026 14:32:18"),
            new("System", "7040", "Warning", "18/11/2026 14:31:47"),
            new("Security", "4624", "Info", "18/11/2026 14:31:12"),
            new("Setup", "1042", "Info", "18/11/2026 14:30:55"),
            new("Application", "1002", "Error", "18/11/2026 14:30:21"),
            new("System", "7036", "Info", "18/11/2026 14:29:50"),
            new("Security", "4672", "Info", "18/11/2026 14:28:33"),
            new("Application", "16384", "Info", "18/11/2026 14:27:19")
        };
        Events = new ObservableCollection<EventRow>(_allEvents);
    }

    public ObservableCollection<ProcessRow> Processes { get; }
    public ObservableCollection<LogRow> Logs { get; }
    public ObservableCollection<EventRow> Events { get; }

    public int CpuPercent => 12;
    public int RamPercent => 43;
    public int GpuPercent => 27;
    public int DiskPercent => 31;
    public string Uptime => "00:12:37";

    public string CurrentClock
    {
        get => _currentClock;
        set => SetField(ref _currentClock, value);
    }

    public bool IsPaused
    {
        get => _isPaused;
        private set
        {
            if (SetField(ref _isPaused, value))
                OnPropertyChanged(nameof(PauseButtonText));
        }
    }

    public string PauseButtonText => IsPaused ? "[Reanudar]" : "[Pausar]";

    public void TogglePause() => IsPaused = !IsPaused;

    public void ToggleLogFilter()
    {
        _showLogErrors = !_showLogErrors;
        RefreshLogs();
    }

    public void SearchLogs(string query)
    {
        _logSearch = query.Trim();
        RefreshLogs();
    }

    public void ClearLogs()
    {
        _allLogs.Clear();
        Logs.Clear();
    }

    public void ToggleEventFilter()
    {
        _showEventErrors = !_showEventErrors;
        RefreshEvents();
    }

    public void RefreshEvents()
    {
        Events.Clear();
        foreach (var row in _allEvents.Where(row => !_showEventErrors || row.Level.Equals("Error", StringComparison.OrdinalIgnoreCase)))
            Events.Add(row);
    }

    private void RefreshLogs()
    {
        Logs.Clear();
        IEnumerable<LogRow> query = _allLogs;
        if (_showLogErrors)
            query = query.Where(row => row.Level is "WARNING" or "ERROR" or "CRITICAL" or "FATAL");
        if (!string.IsNullOrWhiteSpace(_logSearch))
            query = query.Where(row =>
                row.Source.Contains(_logSearch, StringComparison.OrdinalIgnoreCase) ||
                row.Level.Contains(_logSearch, StringComparison.OrdinalIgnoreCase) ||
                row.Message.Contains(_logSearch, StringComparison.OrdinalIgnoreCase));
        foreach (var row in query)
            Logs.Add(row);
    }

    private bool SetField<T>(ref T field, T value, [CallerMemberName] string? name = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value))
            return false;
        field = value;
        OnPropertyChanged(name);
        return true;
    }

    private void OnPropertyChanged([CallerMemberName] string? name = null) =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

public sealed record ProcessRow(string Pid, string Name, string Cpu, string Memory, string State, bool Highlighted = false)
{
    public Brush RowBackground => Highlighted
        ? new SolidColorBrush(Color.FromRgb(0, 54, 12))
        : Brushes.Transparent;
}

public sealed record LogRow(string Time, string Source, string Level, string Id, string Message)
{
    public Brush LevelBrush => Level switch
    {
        "DEBUG" => Brushes.DeepSkyBlue,
        "INFO" => Brushes.LimeGreen,
        "NOTICE" => Brushes.Yellow,
        "WARNING" => Brushes.Gold,
        "ERROR" or "CRITICAL" or "FATAL" => Brushes.OrangeRed,
        _ => Brushes.LightGreen
    };
}

public sealed record EventRow(string Channel, string Id, string Level, string Timestamp)
{
    public Brush LevelBrush => Level switch
    {
        "Error" => Brushes.OrangeRed,
        "Warning" => Brushes.Gold,
        _ => Brushes.DeepSkyBlue
    };
}