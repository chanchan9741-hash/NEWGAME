using System;
using System.IO;
using Godot;

namespace MedievalKeep;

public enum BgmModeKind
{
    Auto = 0,
    OriginalArranged = 1,
    Day = 2,
    Night = 3,
    Combat = 4
}

public partial class AudioManager : Node
{
    private const int BgmCount = 4;
    private const int SfxCount = 16;

    private static readonly string[] BgmRelPaths =
    {
        "audio/bgm/bgm_dongahri_arranged.wav",
        "audio/bgm/bgm_day_gemini.mp3",
        "audio/bgm/bgm_night_gemini.mp3",
        "audio/bgm/bgm_combat_gemini.mp3"
    };

    private static readonly float[] BgmTrims = { 0.78f, 0.70f, 0.74f, 0.76f };

    private static readonly string[] SfxRelPaths =
    {
        "audio/sfx/sfx_ui_click.wav",
        "audio/sfx/sfx_ui_panel.wav",
        "audio/sfx/sfx_gold.wav",
        "audio/sfx/sfx_build.wav",
        "audio/sfx/sfx_demolish.wav",
        "audio/sfx/sfx_sword.wav",
        "audio/sfx/sfx_bow.wav",
        "audio/sfx/sfx_magic.wav",
        "audio/sfx/sfx_heal.wav",
        "audio/sfx/sfx_hit.wav",
        "audio/sfx/sfx_kill.wav",
        "audio/sfx/sfx_work_smith.wav",
        "audio/sfx/sfx_work_chop.wav",
        "audio/sfx/sfx_levelup.wav",
        "audio/sfx/sfx_warhorn.wav",
        "audio/sfx/sfx_cheer.wav"
    };

    private readonly AudioStreamPlayer[] _bgmPlayers = new AudioStreamPlayer[BgmCount];
    private readonly float[] _bgmWeights = new float[BgmCount];
    private readonly AudioStream?[] _sfxStreams = new AudioStream?[SfxCount];
    private readonly float[] _sfxCooldowns = new float[SfxCount];

    private readonly AudioStreamPlayer[] _uiPool = new AudioStreamPlayer[6];
    private readonly AudioStreamPlayer2D[] _worldPool = new AudioStreamPlayer2D[10];
    private int _uiCursor;
    private int _worldCursor;

    private readonly Random _rng = new(0x5A17D09);
    private float _combatHoldTimer;
    private bool _silentMode;

    public float MasterVol { get; set; } = 0.80f;
    public float BgmVol { get; set; } = 0.70f;
    public float SfxVol { get; set; } = 0.85f;
    public bool Muted { get; set; }
    public BgmModeKind BgmMode { get; set; } = BgmModeKind.Auto;
    public int LoadedBgmCount { get; private set; }
    public int LoadedSfxCount { get; private set; }

    public void Initialize(string workspaceRoot, bool silentMode)
    {
        _silentMode = silentMode;
        string assetsDir = Path.Combine(workspaceRoot, "assets");

        for (int i = 0; i < BgmCount; i++)
        {
            var p = new AudioStreamPlayer { Name = $"BgmTrack_{i}", VolumeDb = -80.0f };
            AddChild(p);
            _bgmPlayers[i] = p;

            string full = Path.Combine(assetsDir, BgmRelPaths[i].Replace('/', Path.DirectorySeparatorChar));
            AudioStream? stream = LoadAudioFile(full);
            if (stream != null)
            {
                p.Stream = stream;
                p.Finished += () => { if (p.Stream != null && !_silentMode) p.Play(); };
                LoadedBgmCount++;
            }
        }

        for (int i = 0; i < SfxCount; i++)
        {
            string full = Path.Combine(assetsDir, SfxRelPaths[i].Replace('/', Path.DirectorySeparatorChar));
            _sfxStreams[i] = LoadAudioFile(full);
            if (_sfxStreams[i] != null) LoadedSfxCount++;
        }

        for (int i = 0; i < _uiPool.Length; i++)
        {
            _uiPool[i] = new AudioStreamPlayer { Name = $"UiSfx_{i}" };
            AddChild(_uiPool[i]);
        }
        for (int i = 0; i < _worldPool.Length; i++)
        {
            _worldPool[i] = new AudioStreamPlayer2D
            {
                Name = $"WorldSfx_{i}",
                MaxDistance = 1350.0f,
                Attenuation = 1.6f
            };
            AddChild(_worldPool[i]);
        }

        if (!silentMode && LoadedBgmCount > 0 && _bgmPlayers[0].Stream != null)
        {
            _bgmWeights[0] = 1.0f;
            _bgmPlayers[0].Play();
        }
        GD.Print($"[AudioManager] Loaded BGM={LoadedBgmCount}/{BgmCount}, SFX={LoadedSfxCount}/{SfxCount}, silent={silentMode}");
    }

    public string GetModeLabel(bool ko) => BgmMode switch
    {
        BgmModeKind.OriginalArranged => ko ? "DONG AH RI 3 (원곡 편곡)" : "DONG AH RI 3 (Arranged)",
        BgmModeKind.Day              => ko ? "평화 · 낮 (Gemini OST)" : "Peaceful Day (OST)",
        BgmModeKind.Night            => ko ? "밤 · 겨울 (Gemini OST)" : "Night & Winter (OST)",
        BgmModeKind.Combat           => ko ? "전투 · 공성 (Gemini OST)" : "Battle & Siege (OST)",
        _                            => ko ? "자동 적응형 (3축 믹스)" : "Adaptive Auto (3-Axis)"
    };

    public void CycleBgmMode()
    {
        BgmMode = (BgmModeKind)(((int)BgmMode + 1) % 5);
    }

    public void UpdateAdaptiveBgm(CoreHudSnap hud, bool isTitleScreen, float dt)
    {
        for (int i = 0; i < SfxCount; i++)
            if (_sfxCooldowns[i] > 0.0f) _sfxCooldowns[i] = Math.Max(0.0f, _sfxCooldowns[i] - dt);

        if (_silentMode || LoadedBgmCount == 0) return;

        if (hud.CombatAudioIntensity > 0.20f || hud.InvasionActive != 0)
            _combatHoldTimer = 6.0f;
        else if (_combatHoldTimer > 0.0f)
            _combatHoldTimer = Math.Max(0.0f, _combatHoldTimer - dt);

        int desiredTrack = 0;
        if (BgmMode != BgmModeKind.Auto)
        {
            desiredTrack = (int)BgmMode - 1;
        }
        else if (isTitleScreen)
        {
            desiredTrack = 0; // DONG AH RI 3 Studio Chamber Arrangement!
        }
        else if (_combatHoldTimer > 0.1f)
        {
            desiredTrack = 3; // Combat
        }
        else
        {
            float hour = (hud.DayTimer / Math.Max(1.0f, hud.DayDuration)) * 24.0f;
            bool isNightOrWinter = (hour >= 19.5f || hour < 5.5f || hud.CurrentSeason == 3);
            if (isNightOrWinter) desiredTrack = 2;
            else desiredTrack = (hud.CurrentDay % 2 == 1) ? 0 : 1; // Alternate Original Arranged & Gemini Day
        }

        if (_bgmPlayers[desiredTrack].Stream == null) desiredTrack = 0;

        float effBgm = Muted ? 0.0f : (MasterVol * BgmVol);
        for (int i = 0; i < BgmCount; i++)
        {
            AudioStreamPlayer p = _bgmPlayers[i];
            if (p.Stream == null) continue;
            float target = (i == desiredTrack) ? 1.0f : 0.0f;
            _bgmWeights[i] = Mathf.MoveToward(_bgmWeights[i], target, dt * 0.55f);

            float lin = _bgmWeights[i] * effBgm * BgmTrims[i];
            if (lin > 0.004f)
            {
                if (!p.Playing) p.Play();
                p.VolumeDb = Mathf.LinearToDb(lin);
            }
            else
            {
                p.VolumeDb = -80.0f;
                if (p.Playing && _bgmWeights[i] <= 0.001f) p.Stop();
            }
        }
    }

    public void PlayUi(int sfxId, float volScale = 1.0f)
    {
        if (_silentMode || Muted || sfxId < 0 || sfxId >= SfxCount) return;
        AudioStream? stream = _sfxStreams[sfxId];
        if (stream == null || _sfxCooldowns[sfxId] > 0.0f) return;
        _sfxCooldowns[sfxId] = 0.045f;

        float lin = Math.Clamp(MasterVol * SfxVol * volScale, 0.0f, 1.5f);
        if (lin <= 0.004f) return;

        AudioStreamPlayer p = _uiPool[_uiCursor++ % _uiPool.Length];
        p.Stream = stream;
        p.VolumeDb = Mathf.LinearToDb(lin);
        p.PitchScale = 0.96f + (float)_rng.NextDouble() * 0.08f;
        p.Play();
    }

    public void DispatchCoreEvents(CoreAudioEvent[] events, int count)
    {
        if (_silentMode || Muted || count <= 0) return;
        for (int i = 0; i < count; i++)
        {
            CoreAudioEvent ev = events[i];
            if (ev.SfxId < 0 || ev.SfxId >= SfxCount) continue;
            if (ev.IsWorld == 0)
            {
                PlayUi(ev.SfxId, ev.Volume);
                continue;
            }
            AudioStream? stream = _sfxStreams[ev.SfxId];
            if (stream == null || _sfxCooldowns[ev.SfxId] > 0.0f) continue;
            _sfxCooldowns[ev.SfxId] = 0.06f;

            float lin = Math.Clamp(MasterVol * SfxVol * ev.Volume, 0.0f, 1.5f);
            if (lin <= 0.004f) continue;

            AudioStreamPlayer2D p2 = _worldPool[_worldCursor++ % _worldPool.Length];
            p2.GlobalPosition = IsoWorld.GridToIso(ev.GridX, ev.GridY);
            p2.Stream = stream;
            p2.VolumeDb = Mathf.LinearToDb(lin);
            p2.PitchScale = 0.94f + (float)_rng.NextDouble() * 0.12f;
            p2.Play();
        }
    }

    private static AudioStream? LoadAudioFile(string fullPath)
    {
        if (!File.Exists(fullPath)) return null;
        try
        {
            if (fullPath.EndsWith(".wav", StringComparison.OrdinalIgnoreCase))
                return AudioStreamWav.LoadFromFile(fullPath);
            if (fullPath.EndsWith(".mp3", StringComparison.OrdinalIgnoreCase))
            {
                AudioStreamMP3? mp3 = AudioStreamMP3.LoadFromFile(fullPath);
                if (mp3 != null) mp3.Loop = true;
                return mp3;
            }
        }
        catch (Exception ex)
        {
            GD.PushWarning($"[AudioManager] Failed to load {fullPath}: {ex.Message}");
        }
        return null;
    }
}
