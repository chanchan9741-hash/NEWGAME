using System;
using System.IO;
using System.Text.Json;
using Godot;

namespace MedievalKeep;

public partial class MainGame : Node
{
    private MedievalCoreClient? _core;
    private AssetBank _assets = null!;
    private Pixel3DBaker _baker3D = null!;
    private AudioManager _audio = null!;
    private IsoWorld _world = null!;
    private Camera2D _camera = null!;
    private MinimapWidget _minimap = null!;
    private DrawerController _drawers = null!;
    private OverlayModalsController _overlays = null!;
    private UserSettingsData _settings = null!;
    private string _settingsPath = "";
    private readonly CoreAudioEvent[] _audioBuf = new CoreAudioEvent[64];

    private Control _gameplayHud = null!;
    private bool _paused;
    private readonly float[] _speeds = { 1.0f, 2.0f, 4.0f, 8.0f, 15.0f };
    private int _speedIdx = 0;
    private bool _isPanning;
    private Vector2 _lastMousePos;
    private Vector2 _camVelocity;
    private float _targetZoom = 0.95f;
    private float _hudTimer;
    private float _gridSyncTimer;
    private float _minimapTimer;
    private Vector2 _lastMinimapCamPos;
    private float _lastMinimapCamZoom;
    private float _titleOrbitTime;
    private CorePickResult _activeInspect;
    private string _lastInspectJson = "";

    // CLI Screenshot capture (--capture-out=<file> OR --capture-dir=<dir>) & FPS Benchmark (--bench-frames=N)
    private string? _captureOutPath;
    private string? _captureDir;
    private int _captureStage = -1;
    private int _captureWaitFrames;
    private int _benchTargetFrames;
    private int _benchWarmup = 20;
    private readonly System.Collections.Generic.List<double> _benchFrameMs = new();

    // Top Bar widgets (matches ui_drawer_overview.png)
    private Button _btnSectorBadge = null!;
    private Label _lblGold = null!, _lblFood = null!, _lblWood = null!, _lblPop = null!, _lblGear = null!, _lblTerr = null!;
    private Button _btnAlertPill = null!;
    private Label _lblDate = null!;
    private Button _btnPause = null!, _btnSpdDown = null!, _btnSpdVal = null!, _btnSpdUp = null!;
    private Button _btn3DToggle = null!, _btnFog = null!, _btnMute = null!, _btnTutorial = null!, _btnLang = null!, _btnMenu = null!;

    // Floating Banner & Heatmap Legend
    private PanelContainer _bannerPanel = null!, _lensLegendPanel = null!;
    private Label _lblBanner = null!, _lblLensLegend = null!;

    // Smart Inspect Card (with Portrait/Building Icon)
    private PanelContainer _inspectCard = null!;
    private TextureRect _inspectPortrait = null!;
    private PanelContainer _inspectPortFrame = null!;
    private Label _lblInspectTitle = null!, _lblInspectSub = null!, _lblInspectBody = null!;
    private VBoxContainer _inspectActionsBox = null!;

    // RTS Bar & Categorized 3-Tab Visual Build Panel (matches ui_drawer_build.png)
    private PanelContainer _rtsBarPanel = null!, _buildPanel = null!;
    private Button _btnRally = null!, _btnLordDeploy = null!, _btnLordSkill = null!, _btnRetreat = null!;
    private readonly Button[] _formButtons = new Button[5];

    private int _buildCategory = 1; // 0=Admin/Def, 1=Prod/Craft, 2=Housing/Guild
    private readonly Button[] _buildCatTabs = new Button[3];
    private Label _lblBuildRightHint = null!;
    private HBoxContainer _buildCardsRow = null!;

    // Centered Floating Bottom Dock (matches ui_drawer_overview.png)
    private static readonly (string Key, string Ko, string En)[] DockItems =
    {
        ("build",      "건설 B",   "Build B"),
        ("command",    "지휘 C",   "RTS C"),
        ("quests",     "의뢰 J",   "Quest J"),
        ("military",   "군사 M",   "Army M"),
        ("economy",    "경제 E",   "Econ E"),
        ("townhall",   "시청 T",   "Hall T"),
        ("plaza",      "광장",     "Plaza"),
        ("chronicle",  "연대기 L", "Log L"),
        ("campaign",   "제국 G",   "Empire G"),
        ("population", "인구 P",   "Pop P")
    };
    private readonly Button[] _dockButtons = new Button[DockItems.Length];

    private static readonly (int Bt, string DescKo, string DescEn)[][] BuildCategories =
    {
        new[] // 0: 행정·방어
        {
            (2,  "장거리 화살 방어",       "Ranged Arrow Tower"),
            (11, "외곽 방어 목책",         "Perimeter Palisade"),
            (4,  "이동속도 +35% 도로",     "Road · Move +35%"),
            (13, "서리·불꽃·치유 결계",    "Frost/Fire/Heal Ward"),
            (14, "전사자 추모 · 사기↑",    "Morale Memorial")
        },
        new[] // 1: 생산·제작
        {
            (12, "땔감 +25 생산",          "Firewood +25"),
            (5,  "작물 +80 수확",          "Crops +80 Harvest"),
            (3,  "무기·갑옷 제작",         "Forge Gear & Runes")
        },
        new[] // 2: 주거·길드
        {
            (1,  "주민 3명 주거 · 증축",   "3 Beds · Upgradeable"),
            (9,  "모험가 정착 · 휴식",     "Adventurer Lodging"),
            (10, "스트레스 해소 · 수익",   "Relieves Stress · Gold"),
            (15, "질병 치료 · 전염 차단",  "Heals & Prevents Plague")
        }
    };

    public override void _Ready()
    {
        ParseCliArgs();
        bool isCaptureMode = !string.IsNullOrEmpty(_captureDir) || !string.IsNullOrEmpty(_captureOutPath) || _benchTargetFrames > 0;

        string godotRoot = ProjectSettings.GlobalizePath("res://").TrimEnd('/', '\\');
        string workspaceRoot = Directory.GetParent(godotRoot)?.FullName ?? godotRoot;
        _settingsPath = Path.Combine(workspaceRoot, "settings.cfg");
        _settings = isCaptureMode ? new UserSettingsData() : UserSettingsData.Load(_settingsPath);

        GD.Print($"[MainGame] Booting Medieval Keep (Godot 4.7.2 + C++17 Core DLL ABI v4) workspace={workspaceRoot}");

        _assets = new AssetBank(workspaceRoot);
        _core = new MedievalCoreClient(workspaceRoot);
        _core.SetLanguage(_settings.Language);
        _core.SetColorblindMode(_settings.ColorblindMode);

        // Adaptive OST + Spatial 2D SFX Manager
        _audio = new AudioManager { Name = "AudioManager" };
        AddChild(_audio);
        _audio.Initialize(workspaceRoot, silentMode: isCaptureMode);

        // Live Godot SubViewport 3D->Dot Baker
        _baker3D = new Pixel3DBaker { Name = "Pixel3DBaker" };
        AddChild(_baker3D);
        _baker3D.Initialize(workspaceRoot);

        // World + Camera
        _world = new IsoWorld
        {
            Name = "IsoWorld",
            Assets = _assets,
            Baker3D = _baker3D,
            UseLive3DPixelArt = true
        };
        AddChild(_world);

        _camera = new Camera2D
        {
            Name = "MainCamera",
            Position = IsoWorld.GridToIso(20.0f, 20.0f),
            Zoom = new Vector2(_targetZoom, _targetZoom),
            Enabled = true
        };
        AddChild(_camera);
        _world.ActiveCamera = _camera;

        BuildHud();

        if (_benchTargetFrames > 0)
        {
            _core.PlaceBuilding(17, 18, 3);
            _core.PlaceBuilding(17, 21, 12);
            _core.ToggleLordDeploy();
            for (int i = 0; i < 40; i++) _core.Step(0.05f, 2.0f, false);
            _overlays.HideTitleScreen();
            _gameplayHud.Visible = true;
            DisplayServer.WindowSetVsyncMode(DisplayServer.VSyncMode.Disabled);
            SyncWorldAndHud(0.0f, forceHud: true, forceGrid: true);
        }
        else if (!isCaptureMode)
        {
            _overlays.ApplyDisplaySettings();
            _overlays.ShowTitleScreen();
            _gameplayHud.Visible = false;
        }
        else if (!string.IsNullOrEmpty(_captureDir))
        {
            Directory.CreateDirectory(_captureDir);
            // Set up a bright daylight village with Blacksmith, Woodcutter, Farm, deployed Lord & active villagers
            _core.PlaceBuilding(17, 18, 3);  // Blacksmith (3D->Dot)
            _core.PlaceBuilding(17, 21, 12); // Woodcutter
            _core.ToggleLordDeploy();
            for (int i = 0; i < 45; i++) _core.Step(0.05f, 2.0f, false);
            _overlays.ShowTitleScreen();
            _gameplayHud.Visible = false;
            SyncWorldAndHud(0.0f, forceHud: true, forceGrid: true);
            _captureStage = 0;
            _captureWaitFrames = 14;
        }
        else
        {
            _overlays.HideTitleScreen();
            _gameplayHud.Visible = true;
            for (int i = 0; i < 45; i++) _core.Step(0.05f, 2.0f, false);
            SyncWorldAndHud(0.0f, forceHud: true, forceGrid: true);
            _captureStage = 99;
            _captureWaitFrames = 14;
        }
    }

    public override void _ExitTree()
    {
        _core?.Dispose();
        _core = null;
    }

    private void ParseCliArgs()
    {
        foreach (string arg in OS.GetCmdlineUserArgs())
        {
            if (arg.StartsWith("--capture-out=", StringComparison.OrdinalIgnoreCase))
                _captureOutPath = arg.Substring("--capture-out=".Length).Trim('"');
            else if (arg.StartsWith("--capture-dir=", StringComparison.OrdinalIgnoreCase))
                _captureDir = arg.Substring("--capture-dir=".Length).Trim('"');
            else if (arg.StartsWith("--bench-frames=", StringComparison.OrdinalIgnoreCase) &&
                     int.TryParse(arg.Substring("--bench-frames=".Length), out int bf))
                _benchTargetFrames = Math.Clamp(bf, 30, 1000);
        }
    }

    public override void _Process(double delta)
    {
        if (_core == null) return;
        float dt = (float)delta;

        if (_overlays.IsOnTitleScreen)
        {
            _titleOrbitTime += dt * 0.25f;
            Vector2 center = IsoWorld.GridToIso(20.0f, 20.0f);
            _camera.Position = center + new Vector2(MathF.Cos(_titleOrbitTime) * 90.0f, MathF.Sin(_titleOrbitTime) * 44.0f);
            if (_captureStage < 0) _core.Step(dt, 0.4f, false);
        }
        else
        {
            if (_benchTargetFrames > 0)
            {
                _titleOrbitTime += dt * 1.1f;
                Vector2 center = IsoWorld.GridToIso(20.0f, 20.0f);
                _camera.Position = center + new Vector2(MathF.Cos(_titleOrbitTime) * 140.0f, MathF.Sin(_titleOrbitTime) * 70.0f);
                _core.Step(dt, 2.0f, false);
            }
            else
            {
                if (!_overlays.IsAnyModalOpen && !_drawers.DramaLayer.Visible)
                    HandleCameraKeyboard(dt);
                if (_captureStage < 0)
                    _core.Step(dt, _speeds[_speedIdx], _paused || _overlays.IsAnyModalOpen || _drawers.DramaLayer.Visible);
            }
        }

        // Smooth zoom damping (silky scroll-wheel feel)
        if (MathF.Abs(_camera.Zoom.X - _targetZoom) > 0.0008f)
        {
            float z = Mathf.Lerp(_camera.Zoom.X, _targetZoom, Math.Min(1.0f, dt * 16.0f));
            _camera.Zoom = new Vector2(z, z);
        }

        int evCnt = _core.DrainAudio(_audioBuf);
        if (!_overlays.IsOnTitleScreen) _audio.DispatchCoreEvents(_audioBuf, evCnt);
        _audio.UpdateAdaptiveBgm(_world.LatestHud, _overlays.IsOnTitleScreen, dt);

        _hudTimer += dt;
        bool updateHud = _hudTimer >= 0.25f;
        if (updateHud) _hudTimer = 0.0f;

        _gridSyncTimer += dt;
        bool syncGrid = _gridSyncTimer >= 0.20f;
        if (syncGrid) _gridSyncTimer = 0.0f;

        if (!_overlays.IsOnTitleScreen)
            _world.UpdateHoverFromWorldPos(_camera.GetGlobalMousePosition());
        SyncWorldAndHud(dt, updateHud, syncGrid);

        if (_benchTargetFrames > 0)
            StepBenchmark(delta);
        else if (_captureStage >= 0)
            ProcessCaptureSequence();
    }

    private void StepBenchmark(double delta)
    {
        if (_baker3D.HasPendingBakes || _benchWarmup > 0)
        {
            if (!_baker3D.HasPendingBakes) _benchWarmup--;
            return;
        }
        _benchFrameMs.Add(delta * 1000.0);
        if (_benchFrameMs.Count >= _benchTargetFrames)
        {
            _benchFrameMs.Sort();
            double sum = 0;
            foreach (double ms in _benchFrameMs) sum += ms;
            double avgMs = sum / _benchFrameMs.Count;
            double p50 = _benchFrameMs[_benchFrameMs.Count / 2];
            double p95 = _benchFrameMs[(int)(_benchFrameMs.Count * 0.95)];
            double maxMs = _benchFrameMs[_benchFrameMs.Count - 1];
            double drawCalls = Performance.GetMonitor(Performance.Monitor.RenderTotalDrawCallsInFrame);
            double prims = Performance.GetMonitor(Performance.Monitor.RenderTotalPrimitivesInFrame);
            GD.Print($"[BENCH] Frames={_benchFrameMs.Count} AvgFPS={1000.0 / Math.Max(0.01, avgMs):0.0} AvgMs={avgMs:0.00} P50={p50:0.00}ms P95={p95:0.00}ms Max={maxMs:0.00}ms DrawCalls={drawCalls:0} Prims={prims:0}");
            GetTree().Quit(0);
        }
    }

    private void ProcessCaptureSequence()
    {
        if (_core == null) return;
        if (_baker3D.HasPendingBakes || _captureWaitFrames > 0)
        {
            if (_captureWaitFrames > 0) _captureWaitFrames--;
            SyncWorldAndHud(0.0f, forceHud: true);
            return;
        }

        if (_captureStage == 99 && !string.IsNullOrEmpty(_captureOutPath))
        {
            SaveViewportPng(_captureOutPath);
            GetTree().Quit(0);
            return;
        }
        if (string.IsNullOrEmpty(_captureDir)) return;

        switch (_captureStage)
        {
            case 0: // 1. Title Screen (title_bg.png + Lord Portrait + editorial menu)
                SaveViewportPng(Path.Combine(_captureDir, "v2_01_title.png"));
                _overlays.HideTitleScreen();
                _gameplayHud.Visible = true;
                _camera.Position = IsoWorld.GridToIso(20.0f, 20.0f);
                _camera.Zoom = new Vector2(0.95f, 0.95f);
                SyncWorldAndHud(0.0f, forceHud: true);
                _captureStage = 1;
                _captureWaitFrames = 6;
                break;

            case 1: // 2. Live Sunlit Overview (verify ALL characters visible in 4 dirs + trees + dungeons + HUD)
                SaveViewportPng(Path.Combine(_captureDir, "v2_02_overview.png"));
                _buildCategory = 1;
                _world.SelectedBuildType = 3; // Blacksmith highlighted
                SetBuildMode(true);
                SyncWorldAndHud(0.0f, forceHud: true);
                _captureStage = 2;
                _captureWaitFrames = 4;
                break;

            case 2: // 3. Categorized 3-Tab Visual Build Panel
                SaveViewportPng(Path.Combine(_captureDir, "v2_03_build.png"));
                SetBuildMode(false);
                _drawers.OpenDrawer("economy", 0);
                SyncWorldAndHud(0.0f, forceHud: true);
                _captureStage = 3;
                _captureWaitFrames = 4;
                break;

            case 3: // 4. Economy Drawer (flat hairline v1.2 aesthetic)
                SaveViewportPng(Path.Combine(_captureDir, "v2_04_economy.png"));
                _drawers.CloseDrawer();
                _overlays.OpenSettingsModal();
                SyncWorldAndHud(0.0f, forceHud: true);
                _captureStage = 4;
                _captureWaitFrames = 4;
                break;

            case 4: // 5. Settings Modal (2x3 resolution cards, 5-col scale, 3 color-coded sliders)
                SaveViewportPng(Path.Combine(_captureDir, "v2_05_settings.png"));
                _overlays.CloseAllModals();
                _overlays.OpenSaveModal(saveMode: true);
                SyncWorldAndHud(0.0f, forceHud: true);
                _captureStage = 5;
                _captureWaitFrames = 4;
                break;

            case 5: // 6. 7-Slot Save Modal
                SaveViewportPng(Path.Combine(_captureDir, "v2_06_saves.png"));
                _overlays.CloseAllModals();
                // Turn off Fog to verify explored Dungeons + Crimson Outliner Bars + Lord Portrait Inspect!
                _core.TriggerPolicy(CorePolicyCode.ToggleFog);
                // Inspect the deployed Lord NPC (find first IsLord NPC)
                foreach (CoreNpcSnap n in _world.NpcSpan)
                {
                    if (n.IsLord != 0)
                    {
                        _activeInspect = new CorePickResult { Kind = 1, IdOrX = n.Id, TileY = 0 };
                        _world.ActiveInspect = _activeInspect;
                        _lastInspectJson = "";
                        break;
                    }
                }
                _drawers.ForceRebuild();
                SyncWorldAndHud(0.0f, forceHud: true);
                _captureStage = 6;
                _captureWaitFrames = 4;
                break;

            case 6: // 7. Portrait Inspect Card (Lord) + Daylight Unfogged World
                SaveViewportPng(Path.Combine(_captureDir, "v2_07_inspect.png"));
                ClearInspect();
                SyncWorldAndHud(0.0f, forceHud: true);
                _captureStage = 7;
                _captureWaitFrames = 3;
                break;

            case 7: // 8. Unfogged Overview with Crimson Dungeon Bars in Outliner
                SaveViewportPng(Path.Combine(_captureDir, "v2_08_unfogged_outliner.png"));
                GD.Print($"[MainGame] All 8 v2 captures completed! Assets={_assets.LoadedCount} Cached3D={_baker3D.CachedCharCount}");
                GetTree().Quit(0);
                break;
        }
    }

    private void SaveViewportPng(string outPath)
    {
        string? dir = Path.GetDirectoryName(outPath);
        if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
        Image img = GetViewport().GetTexture().GetImage();
        Error err = img.SavePng(outPath);
        GD.Print($"[MainGame] Captured ({img.GetWidth()}x{img.GetHeight()}) -> {outPath} err={err}");
    }

    private void HandleCameraKeyboard(float dt)
    {
        Vector2 move = Vector2.Zero;
        if (Input.IsKeyPressed(Key.W) || Input.IsKeyPressed(Key.Up)) move.Y -= 1;
        if (Input.IsKeyPressed(Key.S) || Input.IsKeyPressed(Key.Down)) move.Y += 1;
        if (Input.IsKeyPressed(Key.A) || Input.IsKeyPressed(Key.Left)) move.X -= 1;
        if (Input.IsKeyPressed(Key.D) || Input.IsKeyPressed(Key.Right)) move.X += 1;

        float maxSpeed = 540.0f / Math.Max(0.35f, _camera.Zoom.X);
        Vector2 targetVel = move != Vector2.Zero ? move.Normalized() * maxSpeed : Vector2.Zero;
        _camVelocity = _camVelocity.Lerp(targetVel, Math.Min(1.0f, dt * 16.0f));
        if (_camVelocity.LengthSquared() > 0.25f)
            _camera.Position += _camVelocity * dt;
    }

    public override void _UnhandledInput(InputEvent @event)
    {
        if (_core == null) return;

        if (_overlays.IsOnTitleScreen)
        {
            if (@event is InputEventKey tk && tk.Pressed && !tk.Echo && (tk.Keycode == Key.Enter || tk.Keycode == Key.KpEnter) && !_overlays.IsAnyModalOpen)
            {
                _core.NewGame(0, true, 0, 1042);
                _overlays.HideTitleScreen();
                _gameplayHud.Visible = true;
                _camera.Position = IsoWorld.GridToIso(20.0f, 20.0f);
                SyncWorldAndHud(0, true);
            }
            return;
        }

        if (@event is InputEventKey key && key.Pressed && !key.Echo)
        {
            if (key.Keycode == Key.Escape)
            {
                if (_overlays.IsAnyModalOpen) { _overlays.TogglePauseMenu(); return; }
                if (_world.BuildMode) { SetBuildMode(false); return; }
                if (_world.CommandMode) { SetCommandMode(false); return; }
                if (_drawers.DrawerRoot.Visible) { _drawers.CloseDrawer(); RefreshControlLabels(); return; }
                if (_activeInspect.Kind != 0) { ClearInspect(); return; }
                _overlays.TogglePauseMenu();
                return;
            }
            if (_overlays.IsAnyModalOpen || _drawers.DramaLayer.Visible) return;

            switch (key.Keycode)
            {
                case Key.Space: _paused = !_paused; _audio.PlayUi(0); RefreshControlLabels(); break;
                case Key.B: SetBuildMode(!_world.BuildMode); break;
                case Key.C: SetCommandMode(!_world.CommandMode); break;
                case Key.P: ToggleDrawerClean("population"); break;
                case Key.E or Key.Tab: ToggleDrawerClean("economy"); break;
                case Key.J: ToggleDrawerClean("quests"); break;
                case Key.M: ToggleDrawerClean("military"); break;
                case Key.G or Key.K: ToggleDrawerClean("campaign"); break;
                case Key.T: ToggleDrawerClean("townhall"); break;
                case Key.L: ToggleDrawerClean("chronicle"); break;
                case Key.H: SetHeatmapLens((_world.ActiveLens + 1) % 5); break;
                case Key.F5: _core.ExecAction("save_slot", 0); SyncWorldAndHud(0, true); break;
                case Key.F9: if (_core.ExecAction("load_slot", 0) != 0) { _drawers.ForceRebuild(); SyncWorldAndHud(0, true); } break;
                case Key.Key0: SetHeatmapLens(0); break;
                case Key.Key1: SetHeatmapLens(_world.ActiveLens == 1 ? 0 : 1); break;
                case Key.Key2: SetHeatmapLens(_world.ActiveLens == 2 ? 0 : 2); break;
                case Key.Key3: SetHeatmapLens(_world.ActiveLens == 3 ? 0 : 3); break;
                case Key.Key4: SetHeatmapLens(_world.ActiveLens == 4 ? 0 : 4); break;
                case Key.R: if (_world.CommandMode) { _core.IssueRetreatOrder(); SyncWorldAndHud(0, true); } break;
                case Key.Q: _core.TriggerLordSkill(); SyncWorldAndHud(0, true); break;
                case Key.F10: _core.ReloadConfigs(); _audio.PlayUi(2); break;
                case Key.Equal or Key.KpAdd: _speedIdx = Math.Min(_speeds.Length - 1, _speedIdx + 1); RefreshControlLabels(); break;
                case Key.Minus or Key.KpSubtract: _speedIdx = Math.Max(0, _speedIdx - 1); RefreshControlLabels(); break;
            }
        }

        if (_overlays.IsAnyModalOpen || _drawers.DramaLayer.Visible) return;

        if (@event is InputEventMouseButton mb)
        {
            Vector2 worldMouse = _camera.GetGlobalMousePosition();
            if (mb.ButtonIndex == MouseButton.WheelUp && mb.Pressed)
            {
                _targetZoom = Math.Clamp(_targetZoom * 1.12f, 0.45f, 2.2f);
            }
            else if (mb.ButtonIndex == MouseButton.WheelDown && mb.Pressed)
            {
                _targetZoom = Math.Clamp(_targetZoom * 0.89f, 0.45f, 2.2f);
            }
            else if (mb.ButtonIndex == MouseButton.Middle)
            {
                _isPanning = mb.Pressed;
                _lastMousePos = mb.Position;
            }
            else if (mb.ButtonIndex == MouseButton.Left)
            {
                if (_world.BuildMode && mb.Pressed)
                {
                    if (_world.HoverX >= 0 && _world.HoverY >= 0)
                    {
                        _core.PlaceBuilding(_world.HoverX, _world.HoverY, _world.SelectedBuildType);
                        _drawers.ForceRebuild();
                        SyncWorldAndHud(0, true);
                    }
                }
                else if (_world.CommandMode)
                {
                    if (mb.Pressed)
                    {
                        _world.IsDraggingBox = true;
                        _world.DragWorldStart = worldMouse;
                        _world.DragWorldEnd = worldMouse;
                    }
                    else if (_world.IsDraggingBox)
                    {
                        _world.IsDraggingBox = false;
                        float dx = Math.Abs(worldMouse.X - _world.DragWorldStart.X);
                        float dy = Math.Abs(worldMouse.Y - _world.DragWorldStart.Y);
                        if (dx < 8.0f && dy < 8.0f) _core.SelectTroopAtWorld(worldMouse.X, worldMouse.Y);
                        else _core.SelectTroopsInWorldRect(
                            Math.Min(_world.DragWorldStart.X, worldMouse.X), Math.Min(_world.DragWorldStart.Y, worldMouse.Y),
                            Math.Max(_world.DragWorldStart.X, worldMouse.X), Math.Max(_world.DragWorldStart.Y, worldMouse.Y));
                        _audio.PlayUi(0);
                        SyncWorldAndHud(0, true);
                    }
                }
                else if (mb.Pressed)
                {
                    if (_core.PickWorld(worldMouse.X, worldMouse.Y, _world.HoverX, _world.HoverY, _activeInspect, out CorePickResult pick))
                    {
                        _activeInspect = pick;
                        _world.ActiveInspect = pick;
                        _lastInspectJson = "";
                        _audio.PlayUi(0, 0.75f);
                        SyncWorldAndHud(0, true);
                    }
                }
            }
            else if (mb.ButtonIndex == MouseButton.Right && mb.Pressed)
            {
                if (_world.BuildMode && _world.HoverX >= 0 && _world.HoverY >= 0)
                {
                    _core.DemolishBuilding(_world.HoverX, _world.HoverY);
                    _drawers.ForceRebuild();
                    SyncWorldAndHud(0, true);
                }
                else if (_world.CommandMode)
                {
                    int rc = _core.IssueAttackOrMoveAtWorld(worldMouse.X, worldMouse.Y, _world.HoverX, _world.HoverY);
                    if (rc > 0 && _world.HoverX >= 0 && _world.HoverY >= 0)
                    {
                        _world.MoveOrderPulseGrid = new Vector2(_world.HoverX, _world.HoverY);
                        _world.MoveOrderPulseTimer = 0.75f;
                        _audio.PlayUi(0, 0.8f);
                    }
                    SyncWorldAndHud(0, true);
                }
                else if (_activeInspect.Kind != 0)
                {
                    ClearInspect();
                    _audio.PlayUi(0, 0.65f);
                }
            }
        }
        else if (@event is InputEventMouseMotion mm)
        {
            if (_isPanning)
            {
                Vector2 delta = mm.Position - _lastMousePos;
                _lastMousePos = mm.Position;
                _camera.Position -= delta / _camera.Zoom;
            }
            if (_world.IsDraggingBox) _world.DragWorldEnd = _camera.GetGlobalMousePosition();
        }
    }

    private void ToggleDrawerClean(string key, int tab = 0)
    {
        if (_world.BuildMode) SetBuildMode(false);
        _drawers.ToggleDrawer(key, tab);
        _audio.PlayUi(1);
        RefreshControlLabels();
    }

    private void ClearInspect()
    {
        _activeInspect = default;
        _world.ActiveInspect = default;
        _lastInspectJson = "";
        _inspectCard.Visible = false;
        _drawers.OutlinerRoot.Visible = true;
    }

    private void SetBuildMode(bool on)
    {
        _world.BuildMode = on;
        if (on) { SetCommandMode(false); _drawers.CloseDrawer(); RebuildBuildCards(); }
        _buildPanel.Visible = on;
        _audio.PlayUi(1, 0.8f);
        RefreshControlLabels();
    }

    private void SetCommandMode(bool on)
    {
        _world.CommandMode = on;
        if (on) { _world.BuildMode = false; _buildPanel.Visible = false; ClearInspect(); }
        else _world.IsDraggingBox = false;
        _rtsBarPanel.Visible = on;
        _audio.PlayUi(1, 0.8f);
        RefreshControlLabels();
    }

    private void SetHeatmapLens(int lens)
    {
        int next = (lens < 0) ? ((_world.ActiveLens + 1) % 5) : (_world.ActiveLens == lens ? 0 : lens);
        _world.ActiveLens = next;
        _lensLegendPanel.Visible = next > 0;
        _audio.PlayUi(0, 0.75f);
        SyncWorldAndHud(0, true);
    }

    private void HandleTutorialAction(string actionKey)
    {
        switch (actionKey)
        {
            case "build": SetBuildMode(true); break;
            case "command": SetCommandMode(true); break;
            case "population" or "economy" or "quests" or "townhall" or "campaign":
                ToggleDrawerClean(actionKey);
                break;
            default:
                _camera.Position = IsoWorld.GridToIso(20.0f, 20.0f);
                break;
        }
    }

    private void SyncWorldAndHud(float dt, bool forceHud, bool forceGrid = false)
    {
        if (_core == null) return;
        if (!_core.GetHudSnap(out CoreHudSnap hud)) return;
        _world.SyncFromCore(_core, hud, dt, syncGrid: forceGrid || forceHud);
        if (_overlays.IsOnTitleScreen) return;

        _minimapTimer += dt;
        bool camMoved = _camera.Position.DistanceSquaredTo(_lastMinimapCamPos) > 4.0f
                     || MathF.Abs(_camera.Zoom.X - _lastMinimapCamZoom) > 0.005f;
        if (forceGrid || forceHud || camMoved || _minimapTimer >= 0.08f)
        {
            _minimapTimer = 0.0f;
            _lastMinimapCamPos = _camera.Position;
            _lastMinimapCamZoom = _camera.Zoom.X;
            _minimap.RedrawMap(forceTerrainRebuild: forceGrid);
        }
        if (!forceHud) return;

        bool ko = hud.Language == 0;
        _drawers.Refresh(ko);

        // Top Bar (matches ui_drawer_overview.png)
        string biome = string.IsNullOrEmpty(_drawers.OutlinerBiomeShort) ? (ko ? "평원" : "Plains") : _drawers.OutlinerBiomeShort;
        _btnSectorBadge.Text = ko ? $"{hud.FrontierSector}구역 {biome}" : $"Sec.{hud.FrontierSector} {biome}";

        int totalFood = hud.TownMeat + hud.TownPlant;
        int totalWep = hud.TownWeapons + hud.TownRareWeapons;
        int totalArm = hud.TownIronArmor + hud.TownRunicArmor;

        _lblGold.Text = ko ? $"금 {hud.Gold}g" : $"{hud.Gold}g";
        _lblFood.Text = ko ? $"식 {totalFood}" : $"F {totalFood}";
        _lblFood.AddThemeColorOverride("font_color", totalFood < 20 ? UiTheme.ColBad : UiTheme.ColText);
        _lblWood.Text = ko ? $"목 {hud.TownFirewood}" : $"W {hud.TownFirewood}";
        _lblWood.AddThemeColorOverride("font_color", hud.TownFirewood < 15 ? UiTheme.ColBad : UiTheme.ColText);
        _lblPop.Text = ko ? $"인 {hud.CitizenCount}/{hud.HousingCap}" : $"P {hud.CitizenCount}/{hud.HousingCap}";
        _lblGear.Text = ko ? $"장 {totalWep}/{totalArm}" : $"G {totalWep}/{totalArm}";
        _lblTerr.Text = ko ? $"토 Lv{hud.TerritoryLevel}" : $"T Lv{hud.TerritoryLevel}";

        // Contextual Inline Alert Pill
        string alertTxt = "";
        Color alertCol = UiTheme.ColWarn;
        if (hud.InvasionActive != 0) { alertTxt = ko ? "● 마왕군 침공 중" : "● Invasion Active"; alertCol = UiTheme.ColBad; }
        else if (hud.SickCount > 0) { alertTxt = ko ? $"● 환자 {hud.SickCount}명" : $"● {hud.SickCount} Sick"; alertCol = UiTheme.ColBad; }
        else if (hud.TownFirewood < 15) { alertTxt = ko ? "● 땔감 부족" : "● Low Firewood"; alertCol = UiTheme.ColWarn; }
        else if (totalFood < 25) { alertTxt = ko ? "● 식량 부족" : "● Low Food"; alertCol = UiTheme.ColWarn; }
        else if (hud.SettlementUnrest >= 45.0f) { alertTxt = ko ? $"● 소요 {(int)hud.SettlementUnrest}%" : $"● Unrest {(int)hud.SettlementUnrest}%"; alertCol = UiTheme.ColBad; }

        _btnAlertPill.Visible = !string.IsNullOrEmpty(alertTxt);
        if (_btnAlertPill.Visible)
        {
            _btnAlertPill.Text = alertTxt;
            _btnAlertPill.AddThemeColorOverride("font_color", alertCol);
        }

        string seasonName = _core.GetSeasonName(hud.CurrentSeason);
        string weatherName = string.IsNullOrEmpty(_drawers.OutlinerWeather) ? (ko ? "맑음" : "Clear") : _drawers.OutlinerWeather;
        int hour = Mathf.FloorToInt((hud.DayTimer / Math.Max(1.0f, hud.DayDuration)) * 24.0f) % 24;
        _lblDate.Text = ko
            ? $"{seasonName} {hud.CurrentDay}일 · {weatherName} · {hour:00}:00"
            : $"{seasonName} D{hud.CurrentDay} · {weatherName} · {hour:00}:00";

        // Banner toast (auto-shifts right when Left Drawer is open so it NEVER overlaps!)
        string banner = _core.GetBannerText();
        bool showBanner = hud.BannerTimer > 0.05f && !string.IsNullOrWhiteSpace(banner);
        _bannerPanel.Visible = showBanner;
        if (showBanner)
        {
            _lblBanner.Text = banner;
            Color bc = new Color(hud.BannerR / 255f, hud.BannerG / 255f, hud.BannerB / 255f, 1f);
            if (bc.Luminance < 0.45f) bc = bc.Lightened(0.32f);
            _lblBanner.AddThemeColorOverride("font_color", bc);
            bool drawerOpen = _drawers.DrawerRoot.Visible;
            _bannerPanel.OffsetLeft = drawerOpen ? -90 : -240;
            _bannerPanel.OffsetRight = drawerOpen ? 350 : 240;
            float bTop = _lensLegendPanel.Visible ? 90 : 54;
            _bannerPanel.OffsetTop = bTop;
            _bannerPanel.OffsetBottom = bTop + 32;
        }

        // Minimap header & lens buttons
        _minimap.RefreshState(ko, _world.ActiveLens, hud.FogExploredPct, hud.FogEnabled != 0);

        // RTS bar
        _btnFog.Text = ko ? "안개" : "FoW";
        _btnFog.SetPressedNoSignal(hud.FogEnabled != 0);
        _btnRally.Text = hud.MilitiaCount > 0 ? (ko ? $"민병 해산 ({hud.MilitiaCount})" : $"Disband ({hud.MilitiaCount})") : (ko ? "민병 소집" : "Rally Militia");
        _btnLordDeploy.Text = hud.LordDeployed != 0 ? (ko ? "영주 귀환" : "Recall Lord") : (ko ? "영주 출진" : "Deploy Lord");
        _btnLordSkill.Text = hud.LordSkillCooldown > 0.5f ? (ko ? $"스킬 ({hud.LordSkillCooldown:0}s)" : $"Skill ({hud.LordSkillCooldown:0}s)") : (ko ? "지휘 스킬 [Q]" : "Lord Skill [Q]");
        for (int f = 0; f < 5; f++)
        {
            _formButtons[f].Text = _core.GetFormationName(f);
            _formButtons[f].SetPressedNoSignal(hud.Formation == f);
        }

        UpdateInspectCard(ko);
        RefreshControlLabels();
    }

    private void UpdateInspectCard(bool ko)
    {
        if (_core == null || _activeInspect.Kind == 0)
        {
            _inspectCard.Visible = false;
            _drawers.OutlinerRoot.Visible = true;
            return;
        }
        string json = _core.GetInspectJson(_activeInspect);
        if (string.IsNullOrWhiteSpace(json) || json == "{}") { ClearInspect(); return; }
        if (json == _lastInspectJson && _inspectCard.Visible) return;
        _lastInspectJson = json;

        foreach (Node ch in _inspectActionsBox.GetChildren()) { _inspectActionsBox.RemoveChild(ch); ch.QueueFree(); }

        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement root = doc.RootElement;
            string kind = root.GetProperty("kind").GetString() ?? "";
            _lblInspectTitle.Text = root.GetProperty("title").GetString() ?? "";

            void AddBtn(Container p, string txt, Action onClick, bool pressed = false)
            {
                var b = new Button { Text = txt, ToggleMode = pressed, ButtonPressed = pressed, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 28) };
                b.AddThemeFontSizeOverride("font_size", 11);
                UiTheme.StyleGoldTabButton(b);
                b.Pressed += () => { onClick(); _lastInspectJson = ""; _drawers.ForceRebuild(); SyncWorldAndHud(0, true); };
                p.AddChild(b);
            }

            Texture2D? portTex = null;

            if (kind == "npc")
            {
                int nid = root.GetProperty("id").GetInt32();
                bool isLord = root.GetProperty("isLord").GetBoolean();
                bool isAdv = root.GetProperty("isAdventurer").GetBoolean();
                if (isLord)
                {
                    int orig = root.TryGetProperty("lordOrigin", out JsonElement lo) ? lo.GetInt32() : 0;
                    portTex = _assets.GetLordPortrait(orig);
                }
                else if (isAdv)
                {
                    int cls = root.TryGetProperty("advClass", out JsonElement ac) ? ac.GetInt32() : 0;
                    portTex = _assets.GetAdvPortrait(cls);
                }
                else if (root.GetProperty("isGuard").GetBoolean() || root.GetProperty("isMilitia").GetBoolean())
                    portTex = _assets.Get("portraits/portrait_knight.png");
                else
                    portTex = _assets.Get("icons/icon_population.png");

                _lblInspectSub.Text = $"{root.GetProperty("subtitle").GetString()} · {root.GetProperty("family").GetString()}";
                string named = root.GetProperty("namedTitle").GetString() ?? "";
                string wepStr = string.IsNullOrEmpty(named)
                    ? $"T{root.GetProperty("weaponTier").GetInt32()} (+{root.GetProperty("enhance").GetInt32()}) · {root.GetProperty("enchantName").GetString()}"
                    : $"★{named} (+{root.GetProperty("enhance").GetInt32()})";
                _lblInspectBody.Text = ko
                    ? $"체력 {root.GetProperty("hp").GetInt32()}/{root.GetProperty("maxHp").GetInt32()} | 허기 {root.GetProperty("hunger").GetInt32()}% | 보온 {root.GetProperty("warmth").GetInt32()}%\n" +
                      $"기분 {root.GetProperty("mood").GetInt32()}% | 스트레스 {root.GetProperty("stress").GetInt32()}% | 사기 {root.GetProperty("morale").GetInt32()}%\n" +
                      $"연령: {root.GetProperty("ageStage").GetString()} ({root.GetProperty("ageDays").GetInt32()}일) | 자금: {root.GetProperty("gold").GetInt32()}g\n" +
                      $"특성: {root.GetProperty("trait").GetString()} ({root.GetProperty("traitDesc").GetString()})\n" +
                      $"건강: {root.GetProperty("illness").GetString()} | 무기: {wepStr}\n내구도: 무기 {root.GetProperty("weaponDur").GetInt32()}% / 갑옷 {root.GetProperty("armorDur").GetInt32()}%"
                    : $"HP {root.GetProperty("hp").GetInt32()}/{root.GetProperty("maxHp").GetInt32()} | Mood {root.GetProperty("mood").GetInt32()}% | Stress {root.GetProperty("stress").GetInt32()}%\n" +
                      $"Trait: {root.GetProperty("trait").GetString()} | Health: {root.GetProperty("illness").GetString()} | Gold: {root.GetProperty("gold").GetInt32()}g";

                var g = new GridContainer { Columns = 2 };
                g.AddThemeConstantOverride("h_separation", 6); g.AddThemeConstantOverride("v_separation", 5);
                int repC = root.GetProperty("repairCost").GetInt32();
                if (repC > 0) AddBtn(g, ko ? $"장비 수리 ({repC}g)" : $"Repair ({repC}g)", () => _core.ExecAction("repair_npc", nid));
                if (root.GetProperty("weaponTier").GetInt32() > 0 && root.GetProperty("enhance").GetInt32() < 5)
                    AddBtn(g, ko ? "무기 강화" : "Enhance", () => _core.ExecAction("enhance_npc", nid));
                if (root.GetProperty("weaponTier").GetInt32() > 0)
                    AddBtn(g, ko ? $"마법부여 ({root.GetProperty("enchantCost").GetInt32()}g)" : $"Enchant ({root.GetProperty("enchantCost").GetInt32()}g)", () => _core.ExecAction("enchant_npc", nid, 0));
                if (isAdv && !root.GetProperty("isHiredMerc").GetBoolean())
                    AddBtn(g, ko ? $"용병 고용 ({root.GetProperty("mercFee").GetInt32()}g)" : $"Hire Merc ({root.GetProperty("mercFee").GetInt32()}g)", () => _core.ExecAction("hire_merc", nid));
                _inspectActionsBox.AddChild(g);
            }
            else if (kind == "monster" || kind == "dungeon")
            {
                portTex = _assets.Get(kind == "dungeon" ? "icons/icon_bld_dungeon.png" : "icons/icon_wld_alert.png");
                _lblInspectSub.Text = root.GetProperty("subtitle").GetString() ?? "";
                _lblInspectBody.Text = $"HP {root.GetProperty("hp").GetInt32()} / {root.GetProperty("maxHp").GetInt32()}";
            }
            else if (kind == "tile")
            {
                int gx = root.GetProperty("gx").GetInt32(), gy = root.GetProperty("gy").GetInt32();
                int bt = root.GetProperty("buildingType").GetInt32();
                portTex = _assets.GetBuildingIcon(bt) ?? _assets.Get("icons/icon_wld_map.png");
                bool ruined = root.GetProperty("isRuined").GetBoolean();
                bool inTerr = root.GetProperty("inTerritory").GetBoolean();
                _lblInspectSub.Text = ko ? $"좌표 ({gx}, {gy}) · {(inTerr ? "안전 영토" : "접경 황무지")}" : $"Tile ({gx}, {gy}) · {(inTerr ? "Safe" : "Wilds")}";

                if (bt == 0)
                    _lblInspectBody.Text = ko ? "비어 있는 개척지 지형입니다. [B] 건설 모드로 시설을 지을 수 있습니다." : "Open ground. Press [B] to build.";
                else if (ruined)
                {
                    int rc = root.GetProperty("restoreCost").GetInt32();
                    _lblInspectBody.Text = ko ? "파괴된 고향 폐허입니다. 절반 비용으로 복구할 수 있습니다." : "Ruined hometown structure.";
                    AddBtn(_inspectActionsBox, ko ? $"폐허 복구 ({rc}g)" : $"Restore ({rc}g)", () => _core.ExecAction("restore_ruin", gx, gy));
                }
                else
                {
                    int lvl = root.GetProperty("level").GetInt32();
                    int w = root.GetProperty("workers").GetInt32(), mw = root.GetProperty("maxWorkers").GetInt32();
                    _lblInspectBody.Text = ko ? $"내구도: {root.GetProperty("hp").GetInt32()}/{root.GetProperty("maxHp").GetInt32()}" : $"HP: {root.GetProperty("hp").GetInt32()}/{root.GetProperty("maxHp").GetInt32()}";

                    if (bt == 6) AddBtn(_inspectActionsBox, ko ? "시청 연구 · 영토 확장 열기 [T]" : "Open Town Hall [T]", () => ToggleDrawerClean("townhall"));
                    else if (bt == 7) AddBtn(_inspectActionsBox, ko ? "제국 교역소 · 수매 한도 열기 [E]" : "Open Exchange [E]", () => ToggleDrawerClean("economy", 1));
                    else if (bt == 1)
                    {
                        _lblInspectBody.Text += ko
                            ? $"\n민가 Lv.{lvl}/3 · 뒷마당: {root.GetProperty("backyard").GetString()}\n가문 공동 자금: {root.GetProperty("houseGold").GetInt32()}g"
                            : $"\nHouse Lv.{lvl}/3 · Backyard: {root.GetProperty("backyard").GetString()}\nFamily Gold: {root.GetProperty("houseGold").GetInt32()}g";
                        var g = new GridContainer { Columns = 2 };
                        g.AddThemeConstantOverride("h_separation", 5); g.AddThemeConstantOverride("v_separation", 5);
                        if (lvl < 3)
                            AddBtn(g, ko ? $"증축 Lv.{lvl + 1} ({root.GetProperty("upgGold").GetInt32()}g+{root.GetProperty("upgWood").GetInt32()}땔)" : $"Upgrade Lv.{lvl + 1}", () => _core.ExecAction("upgrade_house", gx, gy));
                        bool autoU = root.GetProperty("autoUpgradeAllowed").GetBoolean();
                        AddBtn(g, autoU ? (ko ? "자율증축 ON" : "Auto ON") : (ko ? "자율증축 OFF" : "Auto OFF"), () => _core.ExecAction("toggle_house_auto", gx, gy), pressed: autoU);
                        _inspectActionsBox.AddChild(g);
                        if (root.GetProperty("backyardId").GetInt32() == 0)
                        {
                            var bRow = new HBoxContainer();
                            bRow.AddThemeConstantOverride("separation", 4);
                            AddBtn(bRow, ko ? "텃밭" : "Veg", () => _core.ExecAction("install_backyard", gx, gy, 1));
                            AddBtn(bRow, ko ? "양계장" : "Coop", () => _core.ExecAction("install_backyard", gx, gy, 2));
                            AddBtn(bRow, ko ? "화덕" : "Hearth", () => _core.ExecAction("install_backyard", gx, gy, 3));
                            _inspectActionsBox.AddChild(bRow);
                        }
                    }
                    else if (bt == 3 || bt == 5 || bt == 12)
                    {
                        _lblInspectBody.Text += ko
                            ? $"\n배치 인원: {w} / {mw}명  |  우선 가문: {root.GetProperty("assignedFamily").GetString()}"
                            : $"\nWorkers: {w} / {mw} | Priority: {root.GetProperty("assignedFamily").GetString()}";
                        var wRow = new HBoxContainer();
                        wRow.AddThemeConstantOverride("separation", 4);
                        AddBtn(wRow, ko ? "인원 -" : "Cap -", () => _core.ExecAction("set_workplace_workers", gx, gy, mw - 1));
                        AddBtn(wRow, ko ? "인원 +" : "Cap +", () => _core.ExecAction("set_workplace_workers", gx, gy, mw + 1));
                        AddBtn(wRow, ko ? "가문 순환" : "Family", () => _core.ExecAction("cycle_workplace_family", gx, gy));
                        bool pin = root.GetProperty("rosterPinned").GetBoolean();
                        AddBtn(wRow, pin ? (ko ? "고정 ON" : "Pin ON") : (ko ? "고정" : "Pin"), () => _core.ExecAction("toggle_workplace_pin", gx, gy), pressed: pin);
                        _inspectActionsBox.AddChild(wRow);
                        if (bt == 3)
                        {
                            _lblInspectBody.Text += ko
                                ? $"\n제작 큐: 철무기 {root.GetProperty("craftIron").GetInt32()} · 룬무기 {root.GetProperty("craftRunic").GetInt32()} · 철갑옷 {root.GetProperty("craftIronArmor").GetInt32()} · 룬갑옷 {root.GetProperty("craftRunicArmor").GetInt32()}"
                                : $"\nQueues: Iron {root.GetProperty("craftIron").GetInt32()} · Runic {root.GetProperty("craftRunic").GetInt32()} · Armor {root.GetProperty("craftIronArmor").GetInt32()}/{root.GetProperty("craftRunicArmor").GetInt32()}";
                            var cGrid = new GridContainer { Columns = 2 };
                            cGrid.AddThemeConstantOverride("h_separation", 5); cGrid.AddThemeConstantOverride("v_separation", 4);
                            AddBtn(cGrid, ko ? "+1 철 무기" : "+1 Iron Wep", () => _core.ExecAction("queue_smith", gx, gy, 0));
                            AddBtn(cGrid, ko ? "+1 룬 무기" : "+1 Runic Wep", () => _core.ExecAction("queue_smith", gx, gy, 1));
                            AddBtn(cGrid, ko ? "+1 철 갑옷" : "+1 Iron Armor", () => _core.ExecAction("queue_smith", gx, gy, 2));
                            AddBtn(cGrid, ko ? "+1 룬 갑옷" : "+1 Runic Armor", () => _core.ExecAction("queue_smith", gx, gy, 3));
                            bool autoI = root.GetProperty("autoCraftIron").GetBoolean();
                            AddBtn(cGrid, autoI ? (ko ? "철무기 자동제작 ON" : "Auto-Iron ON") : (ko ? "철무기 자동제작 OFF" : "Auto-Iron OFF"), () => _core.ExecAction("toggle_smith_auto", gx, gy), pressed: autoI);
                            _inspectActionsBox.AddChild(cGrid);
                        }
                    }
                    else if (bt == 2)
                    {
                        _lblInspectBody.Text += ko ? $"\n사격 우선순위: {root.GetProperty("wtPriority").GetString()}" : $"\nTarget: {root.GetProperty("wtPriority").GetString()}";
                        AddBtn(_inspectActionsBox, ko ? "사격 우선순위 변경" : "Cycle Target Priority", () => _core.ExecAction("cycle_wt_prio", gx, gy));
                    }
                    else if (bt == 13)
                    {
                        float fuel = root.GetProperty("wardFuel").GetInt32() / 10.0f;
                        bool en = root.GetProperty("wardEnabled").GetBoolean();
                        _lblInspectBody.Text += ko ? $"\n결계: {root.GetProperty("wardMode").GetString()} | 연료: {fuel:0.0}" : $"\nWard: {root.GetProperty("wardMode").GetString()} | Fuel: {fuel:0.0}";
                        var pRow = new HBoxContainer();
                        AddBtn(pRow, ko ? "모드 전환" : "Mode", () => _core.ExecAction("cycle_ward_mode", gx, gy));
                        AddBtn(pRow, en ? "ON" : "OFF", () => _core.ExecAction("toggle_ward_enabled", gx, gy), pressed: en);
                        AddBtn(pRow, ko ? "충전(핵1)" : "Refuel", () => _core.ExecAction("refuel_ward", gx, gy));
                        _inspectActionsBox.AddChild(pRow);
                    }
                    else if (bt == 15)
                    {
                        _lblInspectBody.Text += ko ? $"\n치료 중인 환자: {root.GetProperty("patients").GetInt32()} / 4명" : $"\nPatients: {root.GetProperty("patients").GetInt32()} / 4";
                        AddBtn(_inspectActionsBox, ko ? "인구·방역 패널 열기 [P]" : "Open Population [P]", () => ToggleDrawerClean("population", 0));
                    }
                }
            }

            _inspectPortFrame.Visible = (portTex != null);
            _inspectPortrait.Texture = portTex;
            _inspectCard.Visible = true;
            _drawers.OutlinerRoot.Visible = false;
        }
        catch { ClearInspect(); }
    }

    private void RebuildBuildCards()
    {
        if (_core == null) return;
        bool ko = _core.GetLanguage() == 0;
        string[] catKo = { "1 · 행정·방어", "2 · 생산·제작", "3 · 주거·길드" };
        string[] catEn = { "1 · Admin·Def", "2 · Prod·Craft", "3 · House·Guild" };
        for (int i = 0; i < 3; i++)
        {
            _buildCatTabs[i].Text = ko ? catKo[i] : catEn[i];
            _buildCatTabs[i].SetPressedNoSignal(_buildCategory == i);
        }
        _lblBuildRightHint.Text = ko
            ? "좌클릭 건설 · 우클릭 철거(50%) · ESC 닫기"
            : "LMB Build · RMB Demolish(50%) · ESC Close";

        foreach (Node ch in _buildCardsRow.GetChildren()) { _buildCardsRow.RemoveChild(ch); ch.QueueFree(); }

        var items = BuildCategories[_buildCategory];
        foreach (var (bt, descKo, descEn) in items)
        {
            bool selected = (_world.SelectedBuildType == bt);
            var cardBtn = new Button
            {
                ToggleMode = true,
                ButtonPressed = selected,
                CustomMinimumSize = new Vector2(158, 92),
                SizeFlagsHorizontal = Control.SizeFlags.ExpandFill
            };
            cardBtn.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(new Color(0.088f, 0.098f, 0.114f, 0.94f), UiTheme.ColBorder, false, false, 5, 10, 8));
            cardBtn.AddThemeStyleboxOverride("hover", UiTheme.MakeFlatButton(UiTheme.ColCardHover, new Color(1, 1, 1, 0.22f), false, false, 5, 10, 8));
            cardBtn.AddThemeStyleboxOverride("pressed", UiTheme.MakeFlatButton(UiTheme.ColCardActive, UiTheme.ColGold, goldBottomBar: true, false, 5, 10, 8));
            cardBtn.Pressed += () =>
            {
                _world.SelectedBuildType = bt;
                _audio.PlayUi(0, 0.7f);
                RebuildBuildCards();
            };

            var m = new MarginContainer { MouseFilter = Control.MouseFilterEnum.Ignore };
            m.SetAnchorsPreset(Control.LayoutPreset.FullRect);
            m.AddThemeConstantOverride("margin_left", 12);
            m.AddThemeConstantOverride("margin_right", 10);
            m.AddThemeConstantOverride("margin_top", 10);
            m.AddThemeConstantOverride("margin_bottom", 10);
            cardBtn.AddChild(m);

            var v = new VBoxContainer { MouseFilter = Control.MouseFilterEnum.Ignore };
            v.AddThemeConstantOverride("separation", 5);
            m.AddChild(v);

            var top = new HBoxContainer { MouseFilter = Control.MouseFilterEnum.Ignore };
            top.AddThemeConstantOverride("separation", 8);
            Texture2D? ico = _assets.GetBuildingIcon(bt);
            if (ico != null) top.AddChild(UiTheme.MakeIcon(ico, 22));
            var lblName = new Label { Text = _core.GetBuildingName(bt), MouseFilter = Control.MouseFilterEnum.Ignore, VerticalAlignment = VerticalAlignment.Center };
            lblName.AddThemeFontSizeOverride("font_size", 13);
            lblName.AddThemeColorOverride("font_color", selected ? UiTheme.ColGold : UiTheme.ColText);
            top.AddChild(lblName);
            v.AddChild(top);

            var lblCost = new Label { Text = $"{_core.GetBuildingCost(bt)}g", MouseFilter = Control.MouseFilterEnum.Ignore };
            lblCost.AddThemeFontSizeOverride("font_size", 12);
            lblCost.AddThemeColorOverride("font_color", UiTheme.ColGold);
            v.AddChild(lblCost);

            var lblDesc = new Label { Text = ko ? descKo : descEn, MouseFilter = Control.MouseFilterEnum.Ignore };
            lblDesc.AddThemeFontSizeOverride("font_size", 11);
            lblDesc.AddThemeColorOverride("font_color", UiTheme.ColMuted);
            v.AddChild(lblDesc);

            _buildCardsRow.AddChild(cardBtn);
        }
    }

    private void RefreshControlLabels()
    {
        if (_core == null) return;
        bool ko = _core.GetLanguage() == 0;

        _btnPause.Text = _paused ? "▶" : "||";
        _btnPause.SetPressedNoSignal(_paused);
        _btnSpdVal.Text = $"{_speeds[_speedIdx]:0}x";
        _btn3DToggle.SetPressedNoSignal(_world.UseLive3DPixelArt);
        _btnMute.Text = _settings.Muted ? "✕" : "♪";
        _btnMute.SetPressedNoSignal(_settings.Muted);
        _btnTutorial.SetPressedNoSignal(_overlays.TutorialCard.Visible);
        _btnLang.Text = ko ? "한" : "EN";
        _btnRetreat.Text = ko ? "후퇴 [R]" : "Retreat [R]";

        // Bottom Dock active underline states
        for (int i = 0; i < DockItems.Length; i++)
        {
            string key = DockItems[i].Key;
            _dockButtons[i].Text = ko ? DockItems[i].Ko : DockItems[i].En;
            bool active = key switch
            {
                "build"   => _world.BuildMode,
                "command" => _world.CommandMode,
                "plaza"   => _drawers.DrawerRoot.Visible && _drawers.ActiveDrawer == "economy" && _drawers.ActiveTab == 1,
                "economy" => _drawers.DrawerRoot.Visible && _drawers.ActiveDrawer == "economy" && _drawers.ActiveTab != 1,
                _         => _drawers.DrawerRoot.Visible && _drawers.ActiveDrawer == key
            };
            _dockButtons[i].SetPressedNoSignal(active);
        }

        _lblLensLegend.Text = _world.ActiveLens switch
        {
            1 => ko ? "보온 히트맵: 금색=결계/화덕 · 주황=민가 · 청색=한파 노출" : "Warmth: Gold=Ward/Hearth · Amber=House · Blue=Cold",
            2 => ko ? "방어 히트맵: 적색=위협 · 보라=결계 · 청색=망루 · 금색=영주 오라" : "Defense: Red=Threat · Purple=Ward · Blue=Tower · Gold=Lord",
            3 => ko ? "가문 재산 히트맵: 금색=부유(200g+) · 녹색=안정(80g+) · 적색=빈곤" : "Wealth: Gold=Rich(200g+) · Green=Stable · Red=Poor",
            4 => ko ? "작업장 히트맵: 금색=정원 충족 · 녹색=가동 · 적색=유휴/정지" : "Work: Gold=Full · Green=Active · Red=Idle",
            _ => ""
        };
    }

    private void BuildHud()
    {
        var canvas = new CanvasLayer { Name = "HudLayer" };
        AddChild(canvas);

        var root = new Control { Name = "HudRoot", MouseFilter = Control.MouseFilterEnum.Ignore, Theme = UiTheme.CreateMasterTheme() };
        root.SetAnchorsPreset(Control.LayoutPreset.FullRect);
        canvas.AddChild(root);

        _gameplayHud = new Control { Name = "GameplayHud", MouseFilter = Control.MouseFilterEnum.Ignore };
        _gameplayHud.SetAnchorsPreset(Control.LayoutPreset.FullRect);
        root.AddChild(_gameplayHud);

        // ==================== 1. FULL-BLEED 46px TOP BAR (matches ui_drawer_overview.png) ====================
        var topPanel = new PanelContainer { Name = "TopBar", MouseFilter = Control.MouseFilterEnum.Stop };
        var topSb = new StyleBoxFlat
        {
            BgColor = new Color(0.059f, 0.067f, 0.078f, 0.96f),
            BorderColor = new Color(1, 1, 1, 0.11f),
            BorderWidthBottom = 1,
            ContentMarginLeft = 10, ContentMarginRight = 10,
            ContentMarginTop = 5, ContentMarginBottom = 5
        };
        topPanel.AddThemeStyleboxOverride("panel", topSb);
        topPanel.SetAnchorsPreset(Control.LayoutPreset.TopWide);
        topPanel.OffsetLeft = 0; topPanel.OffsetRight = 0; topPanel.OffsetTop = 0; topPanel.OffsetBottom = 46;
        _gameplayHud.AddChild(topPanel);

        var topHBox = new HBoxContainer();
        topHBox.AddThemeConstantOverride("separation", 10);
        topPanel.AddChild(topHBox);

        _btnSectorBadge = new Button { Text = "1구역 평원", CustomMinimumSize = new Vector2(88, 28) };
        _btnSectorBadge.AddThemeFontSizeOverride("font_size", 11);
        _btnSectorBadge.Pressed += () => ToggleDrawerClean("campaign", 0);
        topHBox.AddChild(_btnSectorBadge);

        // Resource icons + stats
        _lblGold = AddTopStat(topHBox, "icons/icon_gold.png", UiTheme.ColGold);
        _lblFood = AddTopStat(topHBox, "icons/icon_food.png", UiTheme.ColText);
        _lblWood = AddTopStat(topHBox, "icons/icon_wood.png", UiTheme.ColText);
        _lblPop  = AddTopStat(topHBox, "icons/icon_population.png", UiTheme.ColText);
        _lblGear = AddTopStat(topHBox, "icons/icon_weapon_gear.png", UiTheme.ColText);
        _lblTerr = AddTopStat(topHBox, "icons/icon_wld_seal.png", UiTheme.ColText);

        topHBox.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });

        // Inline Alert Pill (e.g. "● 땔감 부족")
        _btnAlertPill = new Button { Visible = false, CustomMinimumSize = new Vector2(94, 26) };
        _btnAlertPill.AddThemeFontSizeOverride("font_size", 11);
        _btnAlertPill.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(new Color(0.16f, 0.11f, 0.09f, 0.94f), new Color(0.83f, 0.57f, 0.34f, 0.48f), false, false, 4, 10, 3));
        _btnAlertPill.AddThemeStyleboxOverride("hover", UiTheme.MakeFlatButton(new Color(0.22f, 0.14f, 0.11f, 1.0f), UiTheme.ColWarn, false, false, 4, 10, 3));
        _btnAlertPill.Pressed += () => ToggleDrawerClean("economy", 0);
        topHBox.AddChild(_btnAlertPill);

        topHBox.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });

        // Date & Weather
        _lblDate = new Label { VerticalAlignment = VerticalAlignment.Center };
        _lblDate.AddThemeFontSizeOverride("font_size", 12);
        _lblDate.AddThemeColorOverride("font_color", UiTheme.ColText);
        topHBox.AddChild(_lblDate);

        // Right Controls: || | - 1x + | 3D | 안개 | ♪ | ? | 한 | ≡
        _btnPause = MakeTopIconBtn("||", 30, toggle: true);
        _btnPause.Pressed += () => { _paused = !_paused; _audio.PlayUi(0); RefreshControlLabels(); };
        topHBox.AddChild(_btnPause);

        var spdBox = new HBoxContainer();
        spdBox.AddThemeConstantOverride("separation", 2);
        _btnSpdDown = MakeTopIconBtn("-", 24);
        _btnSpdDown.Pressed += () => { _speedIdx = Math.Max(0, _speedIdx - 1); _audio.PlayUi(0); RefreshControlLabels(); };
        _btnSpdVal = MakeTopIconBtn("1x", 36, toggle: true);
        _btnSpdVal.SetPressedNoSignal(true);
        _btnSpdVal.Pressed += () => { _speedIdx = (_speedIdx + 1) % _speeds.Length; _audio.PlayUi(0); RefreshControlLabels(); };
        _btnSpdUp = MakeTopIconBtn("+", 24);
        _btnSpdUp.Pressed += () => { _speedIdx = Math.Min(_speeds.Length - 1, _speedIdx + 1); _audio.PlayUi(0); RefreshControlLabels(); };
        spdBox.AddChild(_btnSpdDown); spdBox.AddChild(_btnSpdVal); spdBox.AddChild(_btnSpdUp);
        topHBox.AddChild(spdBox);

        _btn3DToggle = MakeTopIconBtn("3D", 32, toggle: true);
        _btn3DToggle.Pressed += () => { _world.UseLive3DPixelArt = !_world.UseLive3DPixelArt; _audio.PlayUi(0); SyncWorldAndHud(0, true); };
        topHBox.AddChild(_btn3DToggle);

        _btnFog = MakeTopIconBtn("안개", 40, toggle: true);
        _btnFog.Pressed += () => { _core?.TriggerPolicy(CorePolicyCode.ToggleFog); _audio.PlayUi(0); SyncWorldAndHud(0, true); };
        topHBox.AddChild(_btnFog);

        _btnMute = MakeTopIconBtn("♪", 30, toggle: true);
        _btnMute.Pressed += () =>
        {
            _settings.Muted = !_settings.Muted;
            _overlays.ApplyAudioLive();
            _settings.Save(_settingsPath);
            RefreshControlLabels();
        };
        topHBox.AddChild(_btnMute);

        _btnTutorial = MakeTopIconBtn("?", 30, toggle: true);
        _btnTutorial.Pressed += () => { _overlays.ToggleTutorial(); _audio.PlayUi(1); RefreshControlLabels(); };
        topHBox.AddChild(_btnTutorial);

        _btnLang = MakeTopIconBtn("한", 32);
        _btnLang.Pressed += () =>
        {
            if (_core == null) return;
            _settings.Language = _core.GetLanguage() == 0 ? 1 : 0;
            _core.SetLanguage(_settings.Language);
            _settings.Save(_settingsPath);
            _drawers.ForceRebuild(); _lastInspectJson = ""; _overlays.RefreshTexts(); _audio.PlayUi(0);
            if (_world.BuildMode) RebuildBuildCards();
            SyncWorldAndHud(0, true);
        };
        topHBox.AddChild(_btnLang);

        _btnMenu = MakeTopIconBtn("≡", 32);
        _btnMenu.Pressed += () => { _overlays.TogglePauseMenu(); _audio.PlayUi(1); };
        topHBox.AddChild(_btnMenu);

        // ==================== 2. DRAWERS, RIGHT OUTLINER & DRAMA MODAL ====================
        _drawers = new DrawerController(_gameplayHud, _core!, force => SyncWorldAndHud(0, force),
            gridPos => _camera.Position = IsoWorld.GridToIso(gridPos.X, gridPos.Y));

        // ==================== 3. HEATMAP LEGEND & BANNER TOAST ====================
        _lensLegendPanel = new PanelContainer { Visible = false, MouseFilter = Control.MouseFilterEnum.Ignore };
        _lensLegendPanel.SetAnchorsPreset(Control.LayoutPreset.CenterTop);
        _lensLegendPanel.OffsetLeft = -270; _lensLegendPanel.OffsetRight = 270; _lensLegendPanel.OffsetTop = 56; _lensLegendPanel.OffsetBottom = 86;
        _lblLensLegend = new Label { HorizontalAlignment = HorizontalAlignment.Center };
        _lblLensLegend.AddThemeFontSizeOverride("font_size", 12);
        _lblLensLegend.AddThemeColorOverride("font_color", UiTheme.ColGold);
        _lensLegendPanel.AddChild(_lblLensLegend);
        _gameplayHud.AddChild(_lensLegendPanel);

        _bannerPanel = new PanelContainer { Visible = false, MouseFilter = Control.MouseFilterEnum.Ignore };
        _bannerPanel.SetAnchorsPreset(Control.LayoutPreset.CenterTop);
        _bannerPanel.OffsetLeft = -240; _bannerPanel.OffsetRight = 240; _bannerPanel.OffsetTop = 92; _bannerPanel.OffsetBottom = 124;
        _lblBanner = new Label { HorizontalAlignment = HorizontalAlignment.Center };
        _bannerPanel.AddChild(_lblBanner);
        _gameplayHud.AddChild(_bannerPanel);

        // ==================== 4. PORTRAIT-ENHANCED SMART INSPECT CARD ====================
        _inspectCard = new PanelContainer { Visible = false, MouseFilter = Control.MouseFilterEnum.Stop };
        _inspectCard.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 14, padY: 12, goldTopAccent: true));
        _inspectCard.SetAnchorsPreset(Control.LayoutPreset.TopRight);
        _inspectCard.OffsetLeft = -346; _inspectCard.OffsetRight = -12; _inspectCard.OffsetTop = 58; _inspectCard.OffsetBottom = 412;

        var insVBox = new VBoxContainer();
        insVBox.AddThemeConstantOverride("separation", 7);

        var insTop = new HBoxContainer();
        insTop.AddThemeConstantOverride("separation", 10);
        _inspectPortFrame = new PanelContainer { CustomMinimumSize = new Vector2(48, 48), SizeFlagsVertical = Control.SizeFlags.ShrinkCenter };
        _inspectPortFrame.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(new Color(0.08f, 0.09f, 0.11f), UiTheme.ColGold, radius: 4, padX: 2, padY: 2));
        _inspectPortrait = new TextureRect
        {
            ExpandMode = TextureRect.ExpandModeEnum.IgnoreSize,
            StretchMode = TextureRect.StretchModeEnum.KeepAspectCovered,
            CustomMinimumSize = new Vector2(44, 44)
        };
        _inspectPortFrame.AddChild(_inspectPortrait);
        insTop.AddChild(_inspectPortFrame);

        var insTitleV = new VBoxContainer { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, SizeFlagsVertical = Control.SizeFlags.ShrinkCenter };
        insTitleV.AddThemeConstantOverride("separation", 2);
        _lblInspectTitle = new Label();
        _lblInspectTitle.AddThemeFontSizeOverride("font_size", 15);
        _lblInspectTitle.AddThemeColorOverride("font_color", UiTheme.ColGold);
        _lblInspectSub = new Label();
        _lblInspectSub.AddThemeFontSizeOverride("font_size", 11);
        _lblInspectSub.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        insTitleV.AddChild(_lblInspectTitle);
        insTitleV.AddChild(_lblInspectSub);
        insTop.AddChild(insTitleV);

        var btnCloseIns = new Button { Text = "×", Flat = true, CustomMinimumSize = new Vector2(24, 24), SizeFlagsVertical = Control.SizeFlags.ShrinkBegin };
        btnCloseIns.AddThemeFontSizeOverride("font_size", 16);
        btnCloseIns.Pressed += ClearInspect;
        insTop.AddChild(btnCloseIns);
        insVBox.AddChild(insTop);

        insVBox.AddChild(new HSeparator());

        _lblInspectBody = new Label { AutowrapMode = TextServer.AutowrapMode.WordSmart };
        _lblInspectBody.AddThemeFontSizeOverride("font_size", 12);
        insVBox.AddChild(_lblInspectBody);

        insVBox.AddChild(new HSeparator());
        _inspectActionsBox = new VBoxContainer();
        _inspectActionsBox.AddThemeConstantOverride("separation", 5);
        insVBox.AddChild(_inspectActionsBox);
        _inspectCard.AddChild(insVBox);
        _gameplayHud.AddChild(_inspectCard);

        // ==================== 5. BOTTOM-RIGHT SQUARE MINIMAP CARD ====================
        _minimap = new MinimapWidget { Name = "Minimap" };
        _minimap.Bind(_world, _camera);
        _minimap.SetAnchorsPreset(Control.LayoutPreset.BottomRight);
        _minimap.OffsetLeft = -212; _minimap.OffsetRight = -12; _minimap.OffsetTop = -246; _minimap.OffsetBottom = -12;
        _minimap.JumpRequested += gridPos => _camera.Position = IsoWorld.GridToIso(gridPos.X, gridPos.Y);
        _minimap.CommandMoveRequested += gridPos =>
        {
            if (_core != null && _world.CommandMode)
            {
                Vector2 wp = IsoWorld.GridToIso(gridPos.X, gridPos.Y);
                _core.IssueAttackOrMoveAtWorld(wp.X, wp.Y, Mathf.FloorToInt(gridPos.X), Mathf.FloorToInt(gridPos.Y));
                _world.MoveOrderPulseGrid = gridPos; _world.MoveOrderPulseTimer = 0.75f;
                SyncWorldAndHud(0, true);
            }
        };
        _minimap.LensRequested += lens => SetHeatmapLens(lens);
        _gameplayHud.AddChild(_minimap);

        // ==================== 6. CENTERED FLOATING BOTTOM DOCK + BUILD PANEL + RTS BAR ====================
        var bottomStack = new VBoxContainer { MouseFilter = Control.MouseFilterEnum.Ignore };
        bottomStack.SetAnchorsPreset(Control.LayoutPreset.BottomWide);
        bottomStack.OffsetLeft = 16; bottomStack.OffsetRight = -224;
        bottomStack.OffsetTop = -226; bottomStack.OffsetBottom = -12;
        bottomStack.Alignment = BoxContainer.AlignmentMode.End;
        bottomStack.AddThemeConstantOverride("separation", 8);
        _gameplayHud.AddChild(bottomStack);

        // 6a. RTS Command Bar (visible in [C] Command Mode)
        _rtsBarPanel = new PanelContainer { SizeFlagsHorizontal = Control.SizeFlags.ShrinkCenter, Visible = false, MouseFilter = Control.MouseFilterEnum.Stop };
        _rtsBarPanel.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 10, padY: 7, goldTopAccent: true));
        var rtsRow = new HBoxContainer();
        rtsRow.AddThemeConstantOverride("separation", 6);
        _btnRally = new Button(); _btnRally.Pressed += () => { _core?.ToggleMilitiaRally(); _drawers.ForceRebuild(); SyncWorldAndHud(0, true); }; rtsRow.AddChild(_btnRally);
        _btnLordDeploy = new Button(); _btnLordDeploy.Pressed += () => { _core?.ToggleLordDeploy(); _drawers.ForceRebuild(); SyncWorldAndHud(0, true); }; rtsRow.AddChild(_btnLordDeploy);
        _btnLordSkill = new Button(); _btnLordSkill.Pressed += () => { _core?.TriggerLordSkill(); SyncWorldAndHud(0, true); }; rtsRow.AddChild(_btnLordSkill);
        _btnRetreat = new Button(); _btnRetreat.Pressed += () => { _core?.IssueRetreatOrder(); SyncWorldAndHud(0, true); }; rtsRow.AddChild(_btnRetreat);
        for (int f = 0; f < 5; f++)
        {
            int fi = f;
            var fb = new Button { ToggleMode = true };
            UiTheme.StyleGoldTabButton(fb);
            fb.Pressed += () => { _core?.SetFormation(fi); SyncWorldAndHud(0, true); };
            _formButtons[f] = fb;
            rtsRow.AddChild(fb);
        }
        _rtsBarPanel.AddChild(rtsRow);
        bottomStack.AddChild(_rtsBarPanel);

        // 6b. Categorized 3-Tab Visual Build Panel (matches ui_drawer_build.png!)
        _buildPanel = new PanelContainer
        {
            Visible = false,
            SizeFlagsHorizontal = Control.SizeFlags.ShrinkCenter,
            CustomMinimumSize = new Vector2(780, 0),
            MouseFilter = Control.MouseFilterEnum.Stop
        };
        _buildPanel.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 14, padY: 12));
        var bVBox = new VBoxContainer();
        bVBox.AddThemeConstantOverride("separation", 10);

        var bCatHdr = new HBoxContainer();
        bCatHdr.AddThemeConstantOverride("separation", 8);
        for (int c = 0; c < 3; c++)
        {
            int ci = c;
            var tb = new Button { ToggleMode = true, CustomMinimumSize = new Vector2(128, 30) };
            tb.AddThemeFontSizeOverride("font_size", 12);
            UiTheme.StyleGoldTabButton(tb);
            tb.Pressed += () => { _buildCategory = ci; _audio.PlayUi(0, 0.7f); RebuildBuildCards(); };
            _buildCatTabs[c] = tb;
            bCatHdr.AddChild(tb);
        }
        bCatHdr.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
        _lblBuildRightHint = new Label { VerticalAlignment = VerticalAlignment.Center };
        _lblBuildRightHint.AddThemeFontSizeOverride("font_size", 11);
        _lblBuildRightHint.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        bCatHdr.AddChild(_lblBuildRightHint);
        bVBox.AddChild(bCatHdr);

        _buildCardsRow = new HBoxContainer();
        _buildCardsRow.AddThemeConstantOverride("separation", 10);
        bVBox.AddChild(_buildCardsRow);
        _buildPanel.AddChild(bVBox);
        bottomStack.AddChild(_buildPanel);

        // 6c. Centered Floating Bottom Dock (matches ui_drawer_overview.png!)
        var dockPanel = new PanelContainer { SizeFlagsHorizontal = Control.SizeFlags.ShrinkCenter, MouseFilter = Control.MouseFilterEnum.Stop };
        dockPanel.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(new Color(0.059f, 0.067f, 0.078f, 0.96f), UiTheme.ColBorder, radius: 6, padX: 8, padY: 5));
        var dockRow = new HBoxContainer();
        dockRow.AddThemeConstantOverride("separation", 4);
        for (int i = 0; i < DockItems.Length; i++)
        {
            string key = DockItems[i].Key;
            var db = new Button
            {
                ToggleMode = true,
                CustomMinimumSize = new Vector2(68, 32)
            };
            db.AddThemeFontSizeOverride("font_size", 12);
            db.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(new Color(0, 0, 0, 0), new Color(0, 0, 0, 0), false, false, 4, 10, 5));
            db.AddThemeStyleboxOverride("hover", UiTheme.MakeFlatButton(new Color(1, 1, 1, 0.07f), new Color(0, 0, 0, 0), false, false, 4, 10, 5));
            db.AddThemeStyleboxOverride("pressed", UiTheme.MakeFlatButton(UiTheme.ColCardActive, UiTheme.ColGold, goldBottomBar: true, false, 4, 10, 5));
            db.AddThemeColorOverride("font_color", UiTheme.ColMuted);
            db.AddThemeColorOverride("font_hover_color", UiTheme.ColText);
            db.AddThemeColorOverride("font_pressed_color", UiTheme.ColGold);
            db.Pressed += () =>
            {
                switch (key)
                {
                    case "build":   SetBuildMode(!_world.BuildMode); break;
                    case "command": SetCommandMode(!_world.CommandMode); break;
                    case "plaza":   ToggleDrawerClean("economy", 1); break;
                    default:        ToggleDrawerClean(key, 0); break;
                }
            };
            _dockButtons[i] = db;
            dockRow.AddChild(db);
        }
        dockPanel.AddChild(dockRow);
        bottomStack.AddChild(dockPanel);

        // ==================== 7. TITLE, PAUSE, SAVE, SETTINGS & TUTORIAL OVERLAYS ====================
        _overlays = new OverlayModalsController(
            root, _core!, _audio, _assets, _settings, _settingsPath,
            onStartOrLoadGame: () =>
            {
                _gameplayHud.Visible = true;
                _paused = false;
                _camera.Position = IsoWorld.GridToIso(20.0f, 20.0f);
                _drawers.CloseDrawer();
                ClearInspect();
                _drawers.ForceRebuild();
                SyncWorldAndHud(0, true);
            },
            onReturnToTitle: () =>
            {
                _gameplayHud.Visible = false;
                _drawers.CloseDrawer();
                ClearInspect();
            },
            onApplySettings: () =>
            {
                _drawers.ForceRebuild();
                _lastInspectJson = "";
                if (_world.BuildMode) RebuildBuildCards();
                SyncWorldAndHud(0, true);
            },
            onOpenTutorialTarget: HandleTutorialAction);
    }

    private Label AddTopStat(Container parent, string iconPath, Color textCol)
    {
        var box = new HBoxContainer();
        box.AddThemeConstantOverride("separation", 5);
        Texture2D? ico = _assets.Get(iconPath);
        if (ico != null) box.AddChild(UiTheme.MakeIcon(ico, 18));
        var lbl = new Label { VerticalAlignment = VerticalAlignment.Center };
        lbl.AddThemeFontSizeOverride("font_size", 12);
        lbl.AddThemeColorOverride("font_color", textCol);
        box.AddChild(lbl);
        parent.AddChild(box);
        return lbl;
    }

    private static Button MakeTopIconBtn(string text, int minW, bool toggle = false)
    {
        var b = new Button { Text = text, ToggleMode = toggle, CustomMinimumSize = new Vector2(minW, 28) };
        b.AddThemeFontSizeOverride("font_size", 11);
        UiTheme.StyleGoldTabButton(b);
        return b;
    }
}
