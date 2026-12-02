using System.IO;
using System.Windows.Media;
using System.Windows.Threading;

namespace Monix.Desktop.Services.Audio;

public enum MonixSoundCue
{
    Button,
    Navigation,
    Open,
    Close,
    Startup,
    Shutdown,
    Success,
    Warning,
    Error,
    Question,
    Thinking,
    Processing,
    Log,
    Print
}

public sealed class MonixSoundService : IDisposable
{
    private const int MaximumConcurrentEffects = 4;
    private static readonly string[] MechanicalButtonSounds =
    [
        "Mechanical/Keyboard/MechanicalKeys/CMPTKey_MechanicalKey_HA_TerminalUI_16.wav",
        "Mechanical/Keyboard/MechanicalKeys/CMPTKey_MechanicalKey_HA_TerminalUI_27.wav",
        "Mechanical/Keyboard/MechanicalKeys/CMPTKey_MechanicalKey_HA_TerminalUI_57.wav",
        "Mechanical/Keyboard/MechanicalKeys/CMPTKey_MechanicalKey_HA_TerminalUI_59.wav",
        "Mechanical/Keyboard/MechanicalKeys/CMPTKey_MechanicalKey_HA_TerminalUI_65.wav",
        "Mechanical/Keyboard/LaptopKeys/CMPTKey_LaptopKey_HA_TerminalUI_03.wav",
        "Mechanical/Keyboard/LaptopKeys/CMPTKey_LaptopKey_HA_TerminalUI_06.wav",
        "Mechanical/Keyboard/LaptopKeys/CMPTKey_LaptopKey_HA_TerminalUI_10.wav"
    ];

    private static readonly string[] MechanicalNavigationSounds =
    [
        "Mechanical/Buttons/VCR/MACHAppl_VCRButton_HA_TerminalUI_04.wav",
        "Mechanical/Buttons/VCR/MACHAppl_VCRButton_HA_TerminalUI_08.wav",
        "Mechanical/Buttons/VCR/MACHAppl_VCRButton_HA_TerminalUI_13.wav",
        "Mechanical/Buttons/VCR/MACHAppl_VCRButton_HA_TerminalUI_18.wav",
        "Mechanical/Buttons/VCR/MACHAppl_VCRButton_HA_TerminalUI_23.wav"
    ];

    private static readonly IReadOnlyDictionary<MonixSoundCue, string> SoundFiles =
        new Dictionary<MonixSoundCue, string>
        {
            [MonixSoundCue.Navigation] = "Mechanical/Buttons/VCR/MACHAppl_VCRButton_HA_TerminalUI_13.wav",
            [MonixSoundCue.Open] = "open1.wav",
            [MonixSoundCue.Close] = "open2.wav",
            [MonixSoundCue.Startup] = "Mechanical/Power/MACHAppl_PowerUp_HA_TerminalUI_02.wav",
            [MonixSoundCue.Shutdown] = "Mechanical/Power/MACHAppl_PowerDown_HA_TerminalUI_01.wav",
            [MonixSoundCue.Success] = "success.wav",
            [MonixSoundCue.Warning] = "question.wav",
            [MonixSoundCue.Error] = "operation.denied.wav",
            [MonixSoundCue.Question] = "question.wav",
            [MonixSoundCue.Thinking] = "thinking.wav",
            [MonixSoundCue.Processing] = "processing.wav",
            [MonixSoundCue.Log] = "log.wav",
            [MonixSoundCue.Print] = "Mechanical/Printing/OneShot/MACHOffc_AddingMachinePrint_HA_TerminalUI_03.wav"
        };

    private readonly Dispatcher _dispatcher;
    private readonly string _soundRoot;
    private readonly List<MediaPlayer> _activePlayers = [];
    private MediaPlayer? _ambientPlayer;
    private bool _enabled = true;
    private bool _ambienceEnabled;
    private bool _disposed;
    private double _volume = 0.28;
    private int _buttonSoundIndex;
    private int _navigationSoundIndex;
    private DateTime _lastButtonSoundUtc = DateTime.MinValue;
    private DateTime _lastNavigationSoundUtc = DateTime.MinValue;
    private DateTime _lastWarningSoundUtc = DateTime.MinValue;
    private DateTime _lastErrorSoundUtc = DateTime.MinValue;

    public MonixSoundService(Dispatcher dispatcher)
    {
        _dispatcher = dispatcher ?? throw new ArgumentNullException(nameof(dispatcher));
        _soundRoot = Path.Combine(AppContext.BaseDirectory, "Sound");
    }

    public void Configure(bool enabled, int volumePercent, bool mechanicalAmbienceEnabled)
    {
        RunOnDispatcher(() =>
        {
            if (_disposed)
                return;

            _enabled = enabled;
            _volume = Math.Clamp(volumePercent, 0, 100) / 100d;
            _ambienceEnabled = mechanicalAmbienceEnabled;

            foreach (var player in _activePlayers)
                player.Volume = _volume;

            if (_ambientPlayer is not null)
                _ambientPlayer.Volume = _volume * 0.12;

            if (!_enabled)
            {
                StopAllEffects();
                StopAmbience();
                return;
            }

            if (_ambienceEnabled)
                StartAmbience();
            else
                StopAmbience();
        });
    }

    public void Play(MonixSoundCue cue)
    {
        RunOnDispatcher(() =>
        {
            if (_disposed || !_enabled || _volume <= 0 || IsRateLimited(cue))
                return;

            if (cue == MonixSoundCue.Button)
            {
                PlayNextMechanicalButton();
                return;
            }

            if (cue == MonixSoundCue.Navigation)
            {
                PlayNextNavigationSound();
                return;
            }

            if (SoundFiles.TryGetValue(cue, out var relativePath))
                PlayFile(relativePath, GetCueGain(cue));
        });
    }

    public void Dispose()
    {
        RunOnDispatcher(() =>
        {
            if (_disposed)
                return;

            _disposed = true;
            StopAllEffects();
            StopAmbience();
        });
    }

    private void PlayNextNavigationSound()
    {
        var relativePath = MechanicalNavigationSounds[_navigationSoundIndex % MechanicalNavigationSounds.Length];
        _navigationSoundIndex++;
        PlayFile(relativePath);
    }
    private void PlayNextMechanicalButton()
    {
        var relativePath = MechanicalButtonSounds[_buttonSoundIndex % MechanicalButtonSounds.Length];
        _buttonSoundIndex++;
        PlayFile(relativePath);
    }

    private double GetCueGain(MonixSoundCue cue) => cue switch
    {
        MonixSoundCue.Warning => 0.34,
        MonixSoundCue.Error => 0.42,
        MonixSoundCue.Success => 0.30,
        MonixSoundCue.Question => 0.24,
        MonixSoundCue.Thinking or MonixSoundCue.Processing => 0.16,
        MonixSoundCue.Log => 0.10,
        MonixSoundCue.Print => 0.26,
        MonixSoundCue.Open or MonixSoundCue.Close => 0.22,
        MonixSoundCue.Startup or MonixSoundCue.Shutdown => 0.34,
        _ => 0.20
    };

    private void PlayFile(string relativePath, double cueGain = 1.0)
    {
        var path = Path.GetFullPath(Path.Combine(_soundRoot, relativePath.Replace('/', Path.DirectorySeparatorChar)));
        if (!File.Exists(path))
            return;

        while (_activePlayers.Count >= MaximumConcurrentEffects)
            ReleasePlayer(_activePlayers[0]);

        var effectiveVolume = Math.Clamp(_volume * cueGain, 0d, 1d);
        var player = new MediaPlayer
        {
            Volume = effectiveVolume
        };

        _activePlayers.Add(player);
        player.MediaOpened += (_, _) =>
        {
            if (_disposed || !_activePlayers.Contains(player))
                return;

            player.Volume = effectiveVolume;
            player.Play();
        };
        player.MediaEnded += (_, _) => ReleasePlayer(player);
        player.MediaFailed += (_, _) => ReleasePlayer(player);

        try
        {
            player.Open(new Uri(path, UriKind.Absolute));
        }
        catch (ArgumentException)
        {
            ReleasePlayer(player);
        }
        catch (InvalidOperationException)
        {
            ReleasePlayer(player);
        }
    }

    private void StartAmbience()
    {
        if (_disposed || !_enabled || !_ambienceEnabled || _ambientPlayer is not null)
            return;

        var path = Path.GetFullPath(Path.Combine(
            _soundRoot,
            "Mechanical",
            "MechAmbienceLoops",
            "CMPTMisc_ComputerAmbienceLoop_HA_TerminalUI_02.wav"));

        if (!File.Exists(path))
            return;

        var player = new MediaPlayer
        {
            Volume = _volume * 0.12
        };

        _ambientPlayer = player;
        player.MediaOpened += (_, _) =>
        {
            if (_disposed || !ReferenceEquals(_ambientPlayer, player))
                return;

            player.Volume = _volume * 0.12;
            player.Play();
        };
        player.MediaEnded += (_, _) =>
        {
            if (_disposed || !ReferenceEquals(_ambientPlayer, player))
                return;

            player.Position = TimeSpan.Zero;
            player.Play();
        };
        player.MediaFailed += (_, _) =>
        {
            if (ReferenceEquals(_ambientPlayer, player))
                StopAmbience();
        };

        try
        {
            player.Open(new Uri(path, UriKind.Absolute));
        }
        catch (ArgumentException)
        {
            StopAmbience();
        }
        catch (InvalidOperationException)
        {
            StopAmbience();
        }
    }

    private void StopAmbience()
    {
        var player = _ambientPlayer;
        _ambientPlayer = null;

        if (player is null)
            return;

        try
        {
            player.Stop();
            player.Close();
        }
        catch (InvalidOperationException)
        {
        }
    }

    private void StopAllEffects()
    {
        foreach (var player in _activePlayers.ToArray())
            ReleasePlayer(player);
    }

    private void ReleasePlayer(MediaPlayer player)
    {
        _activePlayers.Remove(player);

        try
        {
            player.Stop();
            player.Close();
        }
        catch (InvalidOperationException)
        {
        }
    }

    private bool IsRateLimited(MonixSoundCue cue)
    {
        var now = DateTime.UtcNow;
        switch (cue)
        {
            case MonixSoundCue.Button:
                if ((now - _lastButtonSoundUtc).TotalMilliseconds < 65)
                    return true;
                _lastButtonSoundUtc = now;
                return false;

            case MonixSoundCue.Navigation:
                if ((now - _lastNavigationSoundUtc).TotalMilliseconds < 180)
                    return true;
                _lastNavigationSoundUtc = now;
                return false;

            case MonixSoundCue.Warning:
                if ((now - _lastWarningSoundUtc).TotalMilliseconds < 12000)
                    return true;
                _lastWarningSoundUtc = now;
                return false;

            case MonixSoundCue.Question:
                return false;

            case MonixSoundCue.Error:
                if ((now - _lastErrorSoundUtc).TotalMilliseconds < 8000)
                    return true;
                _lastErrorSoundUtc = now;
                return false;

            default:
                return false;
        }
    }

    private void RunOnDispatcher(Action action)
    {
        if (_dispatcher.CheckAccess())
        {
            action();
            return;
        }

        _dispatcher.BeginInvoke(action, DispatcherPriority.Background);
    }
}
