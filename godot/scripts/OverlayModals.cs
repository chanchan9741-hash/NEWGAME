using System;
using System.IO;
using System.Text.Json;
using Godot;

namespace MedievalKeep;

public sealed class UserSettingsData
{
    public int Language { get; set; }           // 0=KO, 1=EN
    public int ResIndex { get; set; } = 1;      // 0..5
    public bool Fullscreen { get; set; }
    public int UiScaleMode { get; set; }        // 0=Auto, 1=100%, 2=115%, 3=125%, 4=140%
    public bool ColorblindMode { get; set; }
    public int MasterVol { get; set; } = 80;
    public int BgmVol { get; set; } = 70;
    public int SfxVol { get; set; } = 85;
    public bool Muted { get; set; }

    public static readonly (int W, int H, string Label, string SubKo, string SubEn)[] ResPresets =
    {
        (1280, 720,  "1280 × 720",  "HD 16:9",     "HD 16:9"),
        (1280, 800,  "1280 × 800",  "기본 16:10",  "Default 16:10"),
        (1440, 900,  "1440 × 900",  "WXGA+ 16:10", "WXGA+ 16:10"),
        (1600, 900,  "1600 × 900",  "HD+ 16:9",    "HD+ 16:9"),
        (1920, 1080, "1920 × 1080", "FHD 16:9",    "FHD 16:9"),
        (2560, 1440, "2560 × 1440", "QHD 16:9",    "QHD 16:9")
    };

    public static readonly (float Scale, string Ko, string En)[] ScalePresets =
    {
        (1.00f, "자동", "Auto"),
        (1.00f, "100%", "100%"),
        (1.15f, "115%", "115%"),
        (1.25f, "125%", "125%"),
        (1.40f, "140%", "140%")
    };

    public static UserSettingsData Load(string path)
    {
        var s = new UserSettingsData();
        if (!File.Exists(path)) return s;
        try
        {
            foreach (string raw in File.ReadAllLines(path))
            {
                int eq = raw.IndexOf('=');
                if (eq <= 0) continue;
                string k = raw.Substring(0, eq).Trim();
                string v = raw.Substring(eq + 1).Trim();
                switch (k)
                {
                    case "language":   s.Language = (v == "en" || v == "1") ? 1 : 0; break;
                    case "resIndex":   if (int.TryParse(v, out int r)) s.ResIndex = Math.Clamp(r, 0, 5); break;
                    case "fullscreen": s.Fullscreen = (v == "1" || v.Equals("true", StringComparison.OrdinalIgnoreCase)); break;
                    case "uiScale":    if (int.TryParse(v, out int u)) s.UiScaleMode = Math.Clamp(u, 0, 4); break;
                    case "colorblind": s.ColorblindMode = (v == "1" || v.Equals("true", StringComparison.OrdinalIgnoreCase)); break;
                    case "masterVol":  if (int.TryParse(v, out int mv)) s.MasterVol = Math.Clamp(mv, 0, 100); break;
                    case "bgmVol":     if (int.TryParse(v, out int bv)) s.BgmVol = Math.Clamp(bv, 0, 100); break;
                    case "sfxVol":     if (int.TryParse(v, out int sv)) s.SfxVol = Math.Clamp(sv, 0, 100); break;
                    case "muted":      s.Muted = (v == "1" || v.Equals("true", StringComparison.OrdinalIgnoreCase)); break;
                }
            }
        }
        catch { }
        return s;
    }

    public void Save(string path)
    {
        try
        {
            string txt =
                $"language={(Language == 1 ? "en" : "ko")}\n" +
                $"resIndex={Math.Clamp(ResIndex, 0, 5)}\n" +
                $"fullscreen={(Fullscreen ? 1 : 0)}\n" +
                $"uiScale={Math.Clamp(UiScaleMode, 0, 4)}\n" +
                $"colorblind={(ColorblindMode ? 1 : 0)}\n" +
                $"masterVol={Math.Clamp(MasterVol, 0, 100)}\n" +
                $"bgmVol={Math.Clamp(BgmVol, 0, 100)}\n" +
                $"sfxVol={Math.Clamp(SfxVol, 0, 100)}\n" +
                $"muted={(Muted ? 1 : 0)}\n";
            File.WriteAllText(path, txt);
        }
        catch { }
    }
}

public sealed class OverlayModalsController
{
    private readonly Control _root;
    private readonly MedievalCoreClient _core;
    private readonly AudioManager _audio;
    private readonly AssetBank _assets;
    private readonly UserSettingsData _settings;
    private readonly string _settingsPath;

    private readonly Action _onStartOrLoadGame;
    private readonly Action _onReturnToTitle;
    private readonly Action _onApplySettings;
    private readonly Action<string> _onOpenTutorialTarget;

    // 1. Editorial Twilight Title Screen (matches m54_title.png)
    public Control TitleLayer { get; }
    private readonly Label _titleMain, _titleSub, _lblOriginHdr, _lblOriginPassive, _lblTitleFooter;
    private readonly TextureRect _lordPortraitRect;
    private readonly Button[] _originBtns = new Button[4];
    private readonly Button _btnRuinsToggle;
    private readonly Button _btnNewStart, _btnCustomToggle, _btnContinue, _btnTitleSlots;
    private readonly Button _btnTitleSettings, _btnTitleGuide, _btnTitleQuit;
    private readonly PanelContainer _customSubBox;
    private readonly Button _btnChallengeCycle;
    private readonly Label _lblSeedVal;
    private int _selectedOrigin;
    private bool _ruinsOnboarding = true;
    private int _selectedChallenge;
    private uint _mapSeed = 1042;
    private readonly Random _seedRng = new();

    // 2. Pause Menu Modal
    public Control PauseLayer { get; }
    public PanelContainer PauseModal { get; }
    private readonly Label _pauseTitle;
    private readonly Button _btnResume, _btnQuickSave, _btnPauseSaveLoad, _btnPauseSettings, _btnPauseTutorial, _btnPauseTitle, _btnPauseQuit;

    // 3. 7-Slot Save/Load Manager Modal (matches m54_save_slots.png)
    public Control SaveLayer { get; }
    public PanelContainer SaveModal { get; }
    private readonly Label _saveTitle, _saveSubHdr, _saveFooterHint, _saveStatusLbl;
    private readonly VBoxContainer _saveSlotsBox;
    private readonly Button _btnSaveRefresh, _btnSaveClose;
    private bool _saveMode = true;
    private int _pendingDeleteSlot = -1;

    // 4. Settings Modal (matches m54_settings_cb_mods.png)
    public Control SettingsLayer { get; }
    public PanelContainer SettingsModal { get; }
    private readonly Label _setTitle, _setSummary, _lblLangSec, _lblDispSec, _lblResSec, _lblMonitorRes;
    private readonly Label _lblScaleSec, _lblScaleCur, _lblAudSec, _lblAccSec, _setStatus;
    private readonly Button _btnSetLangKo, _btnSetLangEn, _btnSetWin, _btnSetFull;
    private readonly Button[] _resBtns = new Button[6];
    private readonly Button[] _scaleBtns = new Button[5];
    private readonly HSlider _slMaster, _slBgm, _slSfx;
    private readonly Label _lblMasterName, _lblBgmName, _lblSfxName;
    private readonly Label _lblMasterPct, _lblBgmPct, _lblSfxPct;
    private readonly Button _btnSetBgmMode, _btnSetMute, _btnSetCb, _btnSetMods, _btnSetApply, _btnSetClose;

    // 5. 8-Step Interactive Tutorial Card
    public PanelContainer TutorialCard { get; }
    private readonly Label _tutHeader, _tutBody;
    private readonly Button _btnTutPrev, _btnTutNext, _btnTutAction, _btnTutMin;
    private int _tutStep;
    private bool _tutMinimized;

    public bool IsOnTitleScreen => TitleLayer.Visible;
    public bool IsAnyModalOpen => PauseLayer.Visible || SaveLayer.Visible || SettingsLayer.Visible;

    private static readonly (string KoTitle, string EnTitle, string KoBody, string EnBody, string ActionKey)[] TutorialSteps =
    {
        ("1/8 · 고향 폐허 복구 & 1차 생존", "1/8 · Restore Ruins & Survival",
         "폐허가 된 밭·벌목장을 클릭해 절반 비용으로 복구하거나, [B] 건설 모드로 민가·밭·벌목장을 세워 식량과 땔감을 확보하세요.",
         "Click ruins to restore at 50% cost, or press [B] to build Houses, Farms & Woodcutters for food and firewood.", "build"),
        ("2/8 · 작업장 인원 배정 & 대장간", "2/8 · Workplace Caps & Forge",
         "밭·벌목장·대장간을 클릭하면 인원 상한(0~6명), 우선 가문, 대장간 철/룬 무기·갑옷 제작 큐를 직접 조율할 수 있습니다.",
         "Click Farms, Woodcutters or Blacksmiths to tune worker caps (0-6), family priority, and weapon/armor queues.", "inspect"),
        ("3/8 · 모험가 여관 & 의뢰 게시판 [J]", "3/8 · Adventurer Inn & Quests [J]",
         "모험가 여관과 주점을 건설하면 4직군 모험가가 정착합니다. [J] 의뢰 게시판에서 토벌·던전 퀘스트를 발주하고 4인 파티를 파견하세요.",
         "Build an Inn & Tavern to attract 4-class adventurers. Open [J] Quests to post bounties and dispatch 4-hero parties.", "quests"),
        ("4/8 · 민병 소집 · 영주 출진 · RTS [C]", "4/8 · Militia, Lord & RTS [C]",
         "[C] 부대 지휘 모드에서 민병을 소집하고 주인공 영주를 출진시키세요. 좌드래그 선택 · 우클릭 이동/공격 · 5종 진형 · [Q] 지휘 스킬!",
         "Press [C] for RTS Command: rally Militia, deploy your Lord, box-select troops, RMB move/attack, pick formations & [Q] skill!", "command"),
        ("5/8 · 가문 번식 · 특성 · 의무소 · 축제 [P]", "5/8 · Families, Traits, Infirmary & Festivals [P]",
         "[P] 인구 패널에서 정착 매력도와 가문별 출산 4조건([O]/[X]), 12종 특성·질병 예방용 의무소 및 사계절 축제를 관리하세요.",
         "Open [P] Population to track settlement attraction, 4-condition family births, Infirmary hygiene & 4 seasonal festivals.", "population"),
        ("6/8 · 3주체 경제 · 교역소 · 30일 차트 [E]", "6/8 · Economy, Exchange & 30d Charts [E]",
         "[E] 경제 패널에서 세율(0~200%)·임금·물가·계절 근무표를 설정하고 제국 교역소 수출입과 30일 시계열 차트를 확인하세요.",
         "Open [E] Economy to tune tax/wage/price policies, trade at the Imperial Exchange, and inspect 30-day trend charts.", "economy"),
        ("7/8 · 전술 히트맵 [1~4] & 시청 연구 [T]", "7/8 · Tactical Heatmaps [1-4] & Research [T]",
         "[1] 보온 · [2] 방어 · [3] 가문재산 · [4] 작업장 히트맵으로 취약 지점을 한눈에 파악하고, [T] 시청에서 핵심 연구와 영토 확장을 진행하세요.",
         "Toggle [1-4] Heatmaps (Warmth/Defense/Wealth/Work) to spot bottlenecks, and open [T] Town Hall for research & expansion.", "townhall"),
        ("8/8 · 개척 캠페인 · 4대 파벌 · 연대기 [G/L]", "8/8 · Frontier Campaign, Factions & Chronicle [G/L]",
         "던전을 정복해 다음 바이옴으로 진출하면 후방 영지가 보급 마차를 보냅니다. [G]에서 4대 파벌·6칙령·4대 멀티엔딩을 달성하세요!",
         "Conquer dungeons to advance sectors with supply caravans. Open [G] for 4 Factions, 6 Edicts & 4 Multi-Endings!", "campaign")
    };

    public OverlayModalsController(
        Control hudRoot,
        MedievalCoreClient core,
        AudioManager audio,
        AssetBank assets,
        UserSettingsData settings,
        string settingsPath,
        Action onStartOrLoadGame,
        Action onReturnToTitle,
        Action onApplySettings,
        Action<string> onOpenTutorialTarget)
    {
        _root = hudRoot;
        _core = core;
        _audio = audio;
        _assets = assets;
        _settings = settings;
        _settingsPath = settingsPath;
        _onStartOrLoadGame = onStartOrLoadGame;
        _onReturnToTitle = onReturnToTitle;
        _onApplySettings = onApplySettings;
        _onOpenTutorialTarget = onOpenTutorialTarget;

        // ==================== 1. TITLE SCREEN (m54_title.png parity) ====================
        TitleLayer = new Control { Name = "TitleScreen", MouseFilter = Control.MouseFilterEnum.Stop };
        TitleLayer.SetAnchorsPreset(Control.LayoutPreset.FullRect);

        // Full-bleed pixel-art twilight illustration
        var bgImg = new TextureRect
        {
            Texture = _assets.Get("illustrations/title_bg.png"),
            ExpandMode = TextureRect.ExpandModeEnum.IgnoreSize,
            StretchMode = TextureRect.StretchModeEnum.KeepAspectCovered,
            MouseFilter = Control.MouseFilterEnum.Ignore
        };
        bgImg.SetAnchorsPreset(Control.LayoutPreset.FullRect);
        TitleLayer.AddChild(bgImg);

        // Smooth studio left-to-right matte dark scrim
        var grad = new Gradient();
        grad.Offsets = new[] { 0.0f, 0.31f, 0.56f, 0.80f };
        grad.Colors = new[]
        {
            new Color(0.043f, 0.047f, 0.055f, 0.96f),
            new Color(0.043f, 0.047f, 0.055f, 0.88f),
            new Color(0.043f, 0.047f, 0.055f, 0.32f),
            new Color(0.043f, 0.047f, 0.055f, 0.00f)
        };
        var gradTex = new GradientTexture2D
        {
            Gradient = grad,
            Width = 512, Height = 8,
            FillFrom = new Vector2(0, 0),
            FillTo = new Vector2(1, 0)
        };
        var scrim = new TextureRect
        {
            Texture = gradTex,
            ExpandMode = TextureRect.ExpandModeEnum.IgnoreSize,
            StretchMode = TextureRect.StretchModeEnum.Scale,
            MouseFilter = Control.MouseFilterEnum.Ignore
        };
        scrim.SetAnchorsPreset(Control.LayoutPreset.FullRect);
        TitleLayer.AddChild(scrim);

        // Left Editorial Menu Column
        var leftCol = new VBoxContainer { Name = "TitleColumn" };
        leftCol.SetAnchorsPreset(Control.LayoutPreset.LeftWide);
        leftCol.OffsetLeft = 52; leftCol.OffsetRight = 480;
        leftCol.OffsetTop = 86; leftCol.OffsetBottom = -52;
        leftCol.AddThemeConstantOverride("separation", 10);
        TitleLayer.AddChild(leftCol);

        var eyebrow = new Label { Text = "FRONTIER BUILDER  ·  v1.2" };
        eyebrow.AddThemeFontSizeOverride("font_size", 11);
        eyebrow.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        leftCol.AddChild(eyebrow);

        _titleMain = new Label { Text = "메디벌 킵" };
        _titleMain.AddThemeFontSizeOverride("font_size", 34);
        _titleMain.AddThemeColorOverride("font_color", new Color(0.96f, 0.95f, 0.92f));
        leftCol.AddChild(_titleMain);

        _titleSub = new Label();
        _titleSub.AddThemeFontSizeOverride("font_size", 13);
        _titleSub.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        leftCol.AddChild(_titleSub);

        leftCol.AddChild(new Control { CustomMinimumSize = new Vector2(0, 14) });

        // Lord Origin Selector + Framed Pixel-Art Portrait
        var originSplit = new HBoxContainer();
        originSplit.AddThemeConstantOverride("separation", 14);
        var originLeft = new VBoxContainer { CustomMinimumSize = new Vector2(304, 0) };
        originLeft.AddThemeConstantOverride("separation", 6);

        var origTopRow = new HBoxContainer();
        origTopRow.AddThemeConstantOverride("separation", 8);
        _lblOriginHdr = new Label { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, VerticalAlignment = VerticalAlignment.Center };
        _lblOriginHdr.AddThemeFontSizeOverride("font_size", 12);
        _lblOriginHdr.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        origTopRow.AddChild(_lblOriginHdr);

        _btnRuinsToggle = new Button { ToggleMode = true, ButtonPressed = true, CustomMinimumSize = new Vector2(150, 26) };
        _btnRuinsToggle.AddThemeFontSizeOverride("font_size", 11);
        UiTheme.StyleGoldTabButton(_btnRuinsToggle);
        _btnRuinsToggle.Pressed += () => { _ruinsOnboarding = !_ruinsOnboarding; _audio.PlayUi(0); RefreshTexts(); };
        origTopRow.AddChild(_btnRuinsToggle);
        originLeft.AddChild(origTopRow);

        var origBtnsRow = new HBoxContainer();
        origBtnsRow.AddThemeConstantOverride("separation", 5);
        for (int i = 0; i < 4; i++)
        {
            int oi = i;
            var ob = new Button { ToggleMode = true, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 30) };
            ob.AddThemeFontSizeOverride("font_size", 12);
            UiTheme.StyleGoldTabButton(ob);
            ob.Pressed += () => { _selectedOrigin = oi; _audio.PlayUi(0); RefreshTexts(); };
            _originBtns[i] = ob;
            origBtnsRow.AddChild(ob);
        }
        originLeft.AddChild(origBtnsRow);

        _lblOriginPassive = new Label();
        _lblOriginPassive.AddThemeFontSizeOverride("font_size", 11);
        _lblOriginPassive.AddThemeColorOverride("font_color", new Color(0.70f, 0.72f, 0.75f));
        originLeft.AddChild(_lblOriginPassive);
        originSplit.AddChild(originLeft);

        // Framed Lord Portrait (88x88)
        var portFrame = new PanelContainer { CustomMinimumSize = new Vector2(90, 90), SizeFlagsVertical = Control.SizeFlags.ShrinkBegin };
        portFrame.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(new Color(0.08f, 0.09f, 0.11f, 0.96f), UiTheme.ColGold, radius: 4, padX: 2, padY: 2));
        _lordPortraitRect = new TextureRect
        {
            ExpandMode = TextureRect.ExpandModeEnum.IgnoreSize,
            StretchMode = TextureRect.StretchModeEnum.KeepAspectCovered,
            CustomMinimumSize = new Vector2(84, 84)
        };
        portFrame.AddChild(_lordPortraitRect);
        originSplit.AddChild(portFrame);
        leftCol.AddChild(originSplit);

        leftCol.AddChild(new Control { CustomMinimumSize = new Vector2(0, 10) });

        // Editorial Menu List (304px width matching m54_title.png)
        var menuList = new VBoxContainer { CustomMinimumSize = new Vector2(304, 0), SizeFlagsHorizontal = Control.SizeFlags.ShrinkBegin };
        menuList.AddThemeConstantOverride("separation", 4);

        _btnNewStart = MakeEditorialBtn(primary: true);
        _btnNewStart.Pressed += () => StartNewCampaign(openGuide: false);
        menuList.AddChild(_btnNewStart);

        _btnCustomToggle = MakeEditorialBtn(primary: false);
        _btnCustomToggle.Pressed += () => { if (_customSubBox != null) _customSubBox.Visible = !_customSubBox.Visible; _audio.PlayUi(0); };
        menuList.AddChild(_btnCustomToggle);

        // Collapsible Challenge & Seed sub-card
        _customSubBox = new PanelContainer { Visible = false };
        _customSubBox.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(new Color(0.08f, 0.09f, 0.11f, 0.92f), UiTheme.ColBorder, radius: 4, padX: 10, padY: 8));
        var cSubV = new VBoxContainer();
        cSubV.AddThemeConstantOverride("separation", 6);
        _btnChallengeCycle = new Button { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
        _btnChallengeCycle.Pressed += () => { _selectedChallenge = (_selectedChallenge + 1) % 5; _audio.PlayUi(0); RefreshTexts(); };
        cSubV.AddChild(_btnChallengeCycle);
        var seedRow = new HBoxContainer();
        seedRow.AddThemeConstantOverride("separation", 6);
        _lblSeedVal = new Label { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, VerticalAlignment = VerticalAlignment.Center };
        _lblSeedVal.AddThemeFontSizeOverride("font_size", 11);
        _lblSeedVal.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        seedRow.AddChild(_lblSeedVal);
        var btnRandSeed = new Button { Text = "Random" };
        btnRandSeed.AddThemeFontSizeOverride("font_size", 11);
        btnRandSeed.Pressed += () => { _mapSeed = (uint)_seedRng.Next(1000, 99999); _audio.PlayUi(0); RefreshTexts(); };
        seedRow.AddChild(btnRandSeed);
        cSubV.AddChild(seedRow);
        _customSubBox.AddChild(cSubV);
        menuList.AddChild(_customSubBox);

        var contRow = new HBoxContainer();
        contRow.AddThemeConstantOverride("separation", 8);
        _btnContinue = MakeEditorialBtn(primary: false);
        _btnContinue.SizeFlagsHorizontal = Control.SizeFlags.ExpandFill;
        _btnContinue.Pressed += () =>
        {
            _audio.PlayUi(0);
            if (_core.ExecAction("load_latest") != 0)
            {
                TitleLayer.Visible = false;
                _onStartOrLoadGame();
            }
        };
        contRow.AddChild(_btnContinue);
        _btnTitleSlots = new Button { CustomMinimumSize = new Vector2(80, 32) };
        _btnTitleSlots.AddThemeFontSizeOverride("font_size", 12);
        _btnTitleSlots.Pressed += () => { _audio.PlayUi(1); OpenSaveModal(saveMode: false); };
        contRow.AddChild(_btnTitleSlots);
        menuList.AddChild(contRow);

        _btnTitleSettings = MakeEditorialBtn(primary: false);
        _btnTitleSettings.Pressed += () => { _audio.PlayUi(1); OpenSettingsModal(); };
        menuList.AddChild(_btnTitleSettings);

        _btnTitleGuide = MakeEditorialBtn(primary: false);
        _btnTitleGuide.Pressed += () => StartNewCampaign(openGuide: true);
        menuList.AddChild(_btnTitleGuide);

        _btnTitleQuit = MakeEditorialBtn(primary: false);
        _btnTitleQuit.Pressed += () => _root.GetTree().Quit(0);
        menuList.AddChild(_btnTitleQuit);

        leftCol.AddChild(menuList);

        _lblTitleFooter = new Label();
        _lblTitleFooter.SetAnchorsPreset(Control.LayoutPreset.BottomLeft);
        _lblTitleFooter.OffsetLeft = 52; _lblTitleFooter.OffsetBottom = -22; _lblTitleFooter.OffsetTop = -44; _lblTitleFooter.OffsetRight = 560;
        _lblTitleFooter.AddThemeFontSizeOverride("font_size", 11);
        _lblTitleFooter.AddThemeColorOverride("font_color", new Color(0.54f, 0.57f, 0.60f));
        TitleLayer.AddChild(_lblTitleFooter);

        hudRoot.AddChild(TitleLayer);

        // ==================== 2. PAUSE MENU MODAL ====================
        (PauseLayer, PauseModal) = MakeModalShell("PauseModal", 330, 310);
        var pBox = new VBoxContainer();
        pBox.AddThemeConstantOverride("separation", 7);
        _pauseTitle = new Label { HorizontalAlignment = HorizontalAlignment.Center };
        _pauseTitle.AddThemeFontSizeOverride("font_size", 16);
        _pauseTitle.AddThemeColorOverride("font_color", UiTheme.ColGold);
        pBox.AddChild(_pauseTitle);
        pBox.AddChild(new HSeparator());

        _btnResume = new Button(); _btnResume.Pressed += () => { PauseLayer.Visible = false; _audio.PlayUi(0); }; pBox.AddChild(_btnResume);
        _btnQuickSave = new Button(); _btnQuickSave.Pressed += () => { _core.ExecAction("save_slot", 0); PauseLayer.Visible = false; }; pBox.AddChild(_btnQuickSave);
        _btnPauseSaveLoad = new Button(); _btnPauseSaveLoad.Pressed += () => { PauseLayer.Visible = false; OpenSaveModal(saveMode: true); }; pBox.AddChild(_btnPauseSaveLoad);
        _btnPauseSettings = new Button(); _btnPauseSettings.Pressed += () => { PauseLayer.Visible = false; OpenSettingsModal(); }; pBox.AddChild(_btnPauseSettings);
        _btnPauseTutorial = new Button(); _btnPauseTutorial.Pressed += () => { if (TutorialCard != null) TutorialCard.Visible = !TutorialCard.Visible; PauseLayer.Visible = false; RefreshTexts(); }; pBox.AddChild(_btnPauseTutorial);
        _btnPauseTitle = new Button(); _btnPauseTitle.Pressed += () => { PauseLayer.Visible = false; ShowTitleScreen(); _onReturnToTitle(); }; pBox.AddChild(_btnPauseTitle);
        _btnPauseQuit = new Button(); UiTheme.StyleDangerButton(_btnPauseQuit); _btnPauseQuit.Pressed += () => _root.GetTree().Quit(0); pBox.AddChild(_btnPauseQuit);
        PauseModal.AddChild(pBox);
        hudRoot.AddChild(PauseLayer);

        // ==================== 3. 7-SLOT SAVE/LOAD MODAL (m54_save_slots.png parity) ====================
        (SaveLayer, SaveModal) = MakeModalShell("SaveModal", 660, 560);
        var sBox = new VBoxContainer();
        sBox.AddThemeConstantOverride("separation", 8);

        var sHdr = new HBoxContainer();
        _saveTitle = new Label();
        _saveTitle.AddThemeFontSizeOverride("font_size", 17);
        _saveTitle.AddThemeColorOverride("font_color", UiTheme.ColText);
        sHdr.AddChild(_saveTitle);
        sHdr.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
        _saveSubHdr = new Label { VerticalAlignment = VerticalAlignment.Center };
        _saveSubHdr.AddThemeFontSizeOverride("font_size", 11);
        _saveSubHdr.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        sHdr.AddChild(_saveSubHdr);
        sBox.AddChild(sHdr);
        sBox.AddChild(new HSeparator());

        var sScroll = new ScrollContainer { SizeFlagsVertical = Control.SizeFlags.ExpandFill, HorizontalScrollMode = ScrollContainer.ScrollMode.Disabled };
        _saveSlotsBox = new VBoxContainer { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
        _saveSlotsBox.AddThemeConstantOverride("separation", 2);
        sScroll.AddChild(_saveSlotsBox);
        sBox.AddChild(sScroll);

        sBox.AddChild(new HSeparator());
        _saveStatusLbl = new Label { Visible = false };
        _saveStatusLbl.AddThemeFontSizeOverride("font_size", 11);
        _saveStatusLbl.AddThemeColorOverride("font_color", UiTheme.ColGood);
        sBox.AddChild(_saveStatusLbl);

        var sFoot = new HBoxContainer();
        sFoot.AddThemeConstantOverride("separation", 8);
        _saveFooterHint = new Label { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, VerticalAlignment = VerticalAlignment.Center };
        _saveFooterHint.AddThemeFontSizeOverride("font_size", 11);
        _saveFooterHint.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        sFoot.AddChild(_saveFooterHint);
        _btnSaveRefresh = new Button { CustomMinimumSize = new Vector2(96, 32) };
        _btnSaveRefresh.Pressed += () => { _audio.PlayUi(0); RebuildSaveSlots(); };
        sFoot.AddChild(_btnSaveRefresh);
        _btnSaveClose = new Button { CustomMinimumSize = new Vector2(96, 32) };
        _btnSaveClose.Pressed += () => { SaveLayer.Visible = false; _pendingDeleteSlot = -1; _audio.PlayUi(0); };
        sFoot.AddChild(_btnSaveClose);
        sBox.AddChild(sFoot);

        SaveModal.AddChild(sBox);
        hudRoot.AddChild(SaveLayer);

        // ==================== 4. SETTINGS MODAL (m54_settings_cb_mods.png parity) ====================
        (SettingsLayer, SettingsModal) = MakeModalShell("SettingsModal", 684, 622);
        var stBox = new VBoxContainer();
        stBox.AddThemeConstantOverride("separation", 9);

        var stHdr = new HBoxContainer();
        _setTitle = new Label();
        _setTitle.AddThemeFontSizeOverride("font_size", 17);
        _setTitle.AddThemeColorOverride("font_color", UiTheme.ColText);
        stHdr.AddChild(_setTitle);
        stHdr.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
        _setSummary = new Label { VerticalAlignment = VerticalAlignment.Center };
        _setSummary.AddThemeFontSizeOverride("font_size", 11);
        _setSummary.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        stHdr.AddChild(_setSummary);
        stBox.AddChild(stHdr);
        stBox.AddChild(new HSeparator());

        // Language
        _lblLangSec = MakeMutedCap();
        stBox.AddChild(_lblLangSec);
        var langRow = new HBoxContainer();
        langRow.AddThemeConstantOverride("separation", 10);
        _btnSetLangKo = new Button { Text = "한국어 (Korean)", ToggleMode = true, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 34) };
        UiTheme.StyleGoldTabButton(_btnSetLangKo);
        _btnSetLangKo.Pressed += () => { _settings.Language = 0; _core.SetLanguage(0); _audio.PlayUi(0); _onApplySettings(); RefreshTexts(); };
        _btnSetLangEn = new Button { Text = "English (영어)", ToggleMode = true, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 34) };
        UiTheme.StyleGoldTabButton(_btnSetLangEn);
        _btnSetLangEn.Pressed += () => { _settings.Language = 1; _core.SetLanguage(1); _audio.PlayUi(0); _onApplySettings(); RefreshTexts(); };
        langRow.AddChild(_btnSetLangKo); langRow.AddChild(_btnSetLangEn);
        stBox.AddChild(langRow);

        // Display Mode
        _lblDispSec = MakeMutedCap();
        stBox.AddChild(_lblDispSec);
        var dispRow = new HBoxContainer();
        dispRow.AddThemeConstantOverride("separation", 10);
        _btnSetWin = new Button { ToggleMode = true, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 34) };
        UiTheme.StyleGoldTabButton(_btnSetWin);
        _btnSetWin.Pressed += () => { _settings.Fullscreen = false; _audio.PlayUi(0); RefreshTexts(); };
        _btnSetFull = new Button { ToggleMode = true, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 34) };
        UiTheme.StyleGoldTabButton(_btnSetFull);
        _btnSetFull.Pressed += () => { _settings.Fullscreen = true; _audio.PlayUi(0); RefreshTexts(); };
        dispRow.AddChild(_btnSetWin); dispRow.AddChild(_btnSetFull);
        stBox.AddChild(dispRow);

        // 2x3 Resolution Grid Cards
        var resHdr = new HBoxContainer();
        _lblResSec = MakeMutedCap();
        _lblResSec.SizeFlagsHorizontal = Control.SizeFlags.ExpandFill;
        resHdr.AddChild(_lblResSec);
        Vector2I scr = DisplayServer.ScreenGetSize();
        _lblMonitorRes = MakeMutedCap();
        _lblMonitorRes.Text = $"모니터 {scr.X}×{scr.Y}";
        resHdr.AddChild(_lblMonitorRes);
        stBox.AddChild(resHdr);

        var resGrid = new GridContainer { Columns = 3 };
        resGrid.AddThemeConstantOverride("h_separation", 8);
        resGrid.AddThemeConstantOverride("v_separation", 7);
        for (int i = 0; i < 6; i++)
        {
            int ri = i;
            var rb = new Button
            {
                ToggleMode = true,
                Alignment = HorizontalAlignment.Left,
                SizeFlagsHorizontal = Control.SizeFlags.ExpandFill,
                CustomMinimumSize = new Vector2(0, 44)
            };
            rb.AddThemeFontSizeOverride("font_size", 12);
            UiTheme.StyleGoldTabButton(rb);
            rb.Pressed += () => { _settings.ResIndex = ri; _audio.PlayUi(0); RefreshTexts(); };
            _resBtns[i] = rb;
            resGrid.AddChild(rb);
        }
        stBox.AddChild(resGrid);

        // 5-Column UI Scale Selector
        var scHdr = new HBoxContainer();
        _lblScaleSec = MakeMutedCap();
        _lblScaleSec.SizeFlagsHorizontal = Control.SizeFlags.ExpandFill;
        scHdr.AddChild(_lblScaleSec);
        _lblScaleCur = MakeMutedCap();
        _lblScaleCur.AddThemeColorOverride("font_color", UiTheme.ColGold);
        scHdr.AddChild(_lblScaleCur);
        stBox.AddChild(scHdr);

        var scRow = new HBoxContainer();
        scRow.AddThemeConstantOverride("separation", 6);
        for (int i = 0; i < 5; i++)
        {
            int si = i;
            var sb = new Button { ToggleMode = true, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 30) };
            sb.AddThemeFontSizeOverride("font_size", 12);
            UiTheme.StyleGoldTabButton(sb);
            sb.Pressed += () => { _settings.UiScaleMode = si; ApplyDisplaySettings(); _audio.PlayUi(0); RefreshTexts(); };
            _scaleBtns[i] = sb;
            scRow.AddChild(sb);
        }
        stBox.AddChild(scRow);

        // Audio Section + 3 Color-Coded Sliders (Gold / Sage / Blue)
        var audHdr = new HBoxContainer();
        audHdr.AddThemeConstantOverride("separation", 8);
        _lblAudSec = MakeMutedCap();
        _lblAudSec.SizeFlagsHorizontal = Control.SizeFlags.ExpandFill;
        _lblAudSec.VerticalAlignment = VerticalAlignment.Center;
        audHdr.AddChild(_lblAudSec);
        _btnSetBgmMode = new Button { CustomMinimumSize = new Vector2(148, 26) };
        _btnSetBgmMode.AddThemeFontSizeOverride("font_size", 11);
        _btnSetBgmMode.Pressed += () => { _audio.CycleBgmMode(); _audio.PlayUi(0); RefreshTexts(); };
        audHdr.AddChild(_btnSetBgmMode);
        _btnSetMute = new Button { ToggleMode = true, CustomMinimumSize = new Vector2(106, 26) };
        _btnSetMute.AddThemeFontSizeOverride("font_size", 11);
        _btnSetMute.Pressed += () => { _settings.Muted = !_settings.Muted; ApplyAudioLive(); RefreshTexts(); };
        audHdr.AddChild(_btnSetMute);
        stBox.AddChild(audHdr);

        (_lblMasterName, _slMaster, _lblMasterPct) = AddColorSliderRow(stBox, _settings.MasterVol, UiTheme.ColGold, v => { _settings.MasterVol = v; ApplyAudioLive(); RefreshTexts(); });
        (_lblBgmName, _slBgm, _lblBgmPct) = AddColorSliderRow(stBox, _settings.BgmVol, UiTheme.ColGood, v => { _settings.BgmVol = v; ApplyAudioLive(); RefreshTexts(); });
        (_lblSfxName, _slSfx, _lblSfxPct) = AddColorSliderRow(stBox, _settings.SfxVol, UiTheme.ColBlue, v => { _settings.SfxVol = v; ApplyAudioLive(); RefreshTexts(); });

        // Accessibility & Mods
        _lblAccSec = MakeMutedCap();
        stBox.AddChild(_lblAccSec);
        var accRow = new HBoxContainer();
        accRow.AddThemeConstantOverride("separation", 10);
        _btnSetCb = new Button { ToggleMode = true, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 32) };
        _btnSetCb.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(UiTheme.ColCard, UiTheme.ColBorder));
        _btnSetCb.AddThemeStyleboxOverride("pressed", UiTheme.MakeFlatButton(new Color(0.11f, 0.17f, 0.24f, 1.0f), UiTheme.ColBlue, goldBottomBar: false, false, 5, 10, 6));
        _btnSetCb.AddThemeColorOverride("font_pressed_color", UiTheme.ColBlue);
        _btnSetCb.Pressed += () => { _settings.ColorblindMode = !_settings.ColorblindMode; _core.SetColorblindMode(_settings.ColorblindMode); _audio.PlayUi(0); RefreshTexts(); };
        _btnSetMods = new Button { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 32) };
        _btnSetMods.Pressed += () =>
        {
            bool ok = _core.ReloadConfigs();
            _audio.PlayUi(ok ? 2 : 0);
            bool ko = _settings.Language == 0;
            if (_setStatus != null)
            {
                _setStatus.Text = ok ? (ko ? "data/ 및 mods/ JSON·에셋 재로드 완료!" : "Reloaded data/ and mods/!") : "Reload failed.";
                _setStatus.AddThemeColorOverride("font_color", ok ? UiTheme.ColGood : UiTheme.ColBad);
            }
        };
        accRow.AddChild(_btnSetCb); accRow.AddChild(_btnSetMods);
        stBox.AddChild(accRow);

        _setStatus = MakeMutedCap();
        stBox.AddChild(_setStatus);

        var footRow = new HBoxContainer();
        footRow.AddThemeConstantOverride("separation", 10);
        _btnSetApply = new Button { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, SizeFlagsStretchRatio = 1.6f, CustomMinimumSize = new Vector2(0, 38) };
        _btnSetApply.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(UiTheme.ColCardActive, UiTheme.ColGold, goldBottomBar: true));
        _btnSetApply.AddThemeColorOverride("font_color", UiTheme.ColGold);
        _btnSetApply.Pressed += () =>
        {
            ApplyAudioLive();
            ApplyDisplaySettings();
            _settings.Save(_settingsPath);
            _onApplySettings();
            _audio.PlayUi(2);
            bool ko = _settings.Language == 0;
            _setStatus.Text = ko ? "설정이 적용 및 저장되었습니다. (settings.cfg)" : "Settings applied & saved (settings.cfg).";
            _setStatus.AddThemeColorOverride("font_color", UiTheme.ColGood);
        };
        _btnSetClose = new Button { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, SizeFlagsStretchRatio = 1.0f, CustomMinimumSize = new Vector2(0, 38) };
        _btnSetClose.Pressed += () => { SettingsLayer.Visible = false; _audio.PlayUi(0); };
        footRow.AddChild(_btnSetApply); footRow.AddChild(_btnSetClose);
        stBox.AddChild(footRow);

        SettingsModal.AddChild(stBox);
        hudRoot.AddChild(SettingsLayer);

        // ==================== 5. 8-STEP INTERACTIVE TUTORIAL CARD ====================
        TutorialCard = new PanelContainer { Name = "TutorialCard", Visible = false };
        TutorialCard.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 14, padY: 10, goldTopAccent: true));
        TutorialCard.SetAnchorsPreset(Control.LayoutPreset.BottomLeft);
        TutorialCard.OffsetLeft = 14; TutorialCard.OffsetRight = 398; TutorialCard.OffsetTop = -212; TutorialCard.OffsetBottom = -66;
        var tutVBox = new VBoxContainer();
        tutVBox.AddThemeConstantOverride("separation", 6);
        var tutHdr = new HBoxContainer();
        _tutHeader = new Label { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
        _tutHeader.AddThemeFontSizeOverride("font_size", 13);
        _tutHeader.AddThemeColorOverride("font_color", UiTheme.ColGold);
        tutHdr.AddChild(_tutHeader);
        _btnTutMin = new Button { Text = "─", Flat = true };
        _btnTutMin.Pressed += () =>
        {
            _tutMinimized = !_tutMinimized;
            if (_tutBody != null) _tutBody.Visible = !_tutMinimized;
            TutorialCard.OffsetTop = _tutMinimized ? -108 : -212;
            _btnTutMin.Text = _tutMinimized ? "+" : "─";
        };
        tutHdr.AddChild(_btnTutMin);
        var btnTutClose = new Button { Text = "×", Flat = true };
        btnTutClose.Pressed += () => { TutorialCard.Visible = false; _audio.PlayUi(0); };
        tutHdr.AddChild(btnTutClose);
        tutVBox.AddChild(tutHdr);

        _tutBody = new Label { AutowrapMode = TextServer.AutowrapMode.WordSmart, SizeFlagsVertical = Control.SizeFlags.ExpandFill };
        _tutBody.AddThemeFontSizeOverride("font_size", 12);
        tutVBox.AddChild(_tutBody);

        var tutNav = new HBoxContainer();
        tutNav.AddThemeConstantOverride("separation", 6);
        _btnTutPrev = new Button();
        _btnTutPrev.Pressed += () => { _tutStep = Math.Max(0, _tutStep - 1); _audio.PlayUi(0); RefreshTexts(); };
        _btnTutAction = new Button { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
        _btnTutAction.Pressed += () => { _audio.PlayUi(1); _onOpenTutorialTarget(TutorialSteps[_tutStep].ActionKey); };
        _btnTutNext = new Button();
        _btnTutNext.Pressed += () => { _tutStep = Math.Min(TutorialSteps.Length - 1, _tutStep + 1); _audio.PlayUi(0); RefreshTexts(); };
        tutNav.AddChild(_btnTutPrev); tutNav.AddChild(_btnTutAction); tutNav.AddChild(_btnTutNext);
        tutVBox.AddChild(tutNav);
        TutorialCard.AddChild(tutVBox);
        hudRoot.AddChild(TutorialCard);

        ApplyAudioLive();
        RefreshTexts();
    }

    private void StartNewCampaign(bool openGuide)
    {
        _audio.PlayUi(13);
        _core.NewGame(_selectedOrigin, _ruinsOnboarding, _selectedChallenge, _mapSeed);
        TitleLayer.Visible = false;
        TutorialCard.Visible = openGuide || _ruinsOnboarding;
        _tutStep = 0;
        _tutMinimized = false;
        _onStartOrLoadGame();
    }

    public void ShowTitleScreen()
    {
        TitleLayer.Visible = true;
        PauseLayer.Visible = false;
        SaveLayer.Visible = false;
        SettingsLayer.Visible = false;
        TutorialCard.Visible = false;
        RefreshTexts();
    }

    public void HideTitleScreen() => TitleLayer.Visible = false;

    public void TogglePauseMenu()
    {
        if (SaveLayer.Visible || SettingsLayer.Visible)
        {
            SaveLayer.Visible = false;
            SettingsLayer.Visible = false;
            return;
        }
        PauseLayer.Visible = !PauseLayer.Visible;
        RefreshTexts();
    }

    public void OpenSaveModal(bool saveMode)
    {
        _saveMode = saveMode;
        _pendingDeleteSlot = -1;
        _saveStatusLbl.Visible = false;
        SaveLayer.Visible = true;
        RebuildSaveSlots();
    }

    public void OpenSettingsModal()
    {
        bool ko = _settings.Language == 0;
        _setStatus.Text = ko
            ? "설정은 settings.cfg 저장 · mods/ 폴더에 JSON/에셋 오버라이드 지원"
            : "Saved to settings.cfg · supports JSON/asset overrides in mods/";
        _setStatus.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        SettingsLayer.Visible = true;
        RefreshTexts();
    }

    public void CloseAllModals()
    {
        PauseLayer.Visible = false;
        SaveLayer.Visible = false;
        SettingsLayer.Visible = false;
    }

    public void ToggleTutorial()
    {
        TutorialCard.Visible = !TutorialCard.Visible;
        RefreshTexts();
    }

    public void ApplyAudioLive()
    {
        _audio.MasterVol = _settings.MasterVol / 100.0f;
        _audio.BgmVol = _settings.BgmVol / 100.0f;
        _audio.SfxVol = _settings.SfxVol / 100.0f;
        _audio.Muted = _settings.Muted;
    }

    public void ApplyDisplaySettings()
    {
        var (w, h, _, _, _) = UserSettingsData.ResPresets[Math.Clamp(_settings.ResIndex, 0, UserSettingsData.ResPresets.Length - 1)];
        if (_settings.Fullscreen)
        {
            DisplayServer.WindowSetMode(DisplayServer.WindowMode.Fullscreen);
        }
        else
        {
            DisplayServer.WindowSetMode(DisplayServer.WindowMode.Windowed);
            DisplayServer.WindowSetSize(new Vector2I(w, h));
        }
        float uiScale = UserSettingsData.ScalePresets[Math.Clamp(_settings.UiScaleMode, 0, UserSettingsData.ScalePresets.Length - 1)].Scale;
        _root.GetWindow().ContentScaleFactor = uiScale;
    }

    public void RefreshTexts()
    {
        bool ko = _settings.Language == 0;
        bool hasAnySave = false;
        try
        {
            using JsonDocument doc = JsonDocument.Parse(_core.GetPanelJson("saves"));
            hasAnySave = doc.RootElement.GetProperty("hasAny").GetBoolean();
        }
        catch { }

        _titleMain.Text = ko ? "메디벌 킵" : "Medieval Keep";
        _titleSub.Text = ko ? "접경 영지 경영 · 부대 전술 시뮬레이션" : "Frontier Settlement & Tactical Simulation";
        _lblOriginHdr.Text = ko ? "영주 출신 배경" : "Lord Origin";
        _btnRuinsToggle.Text = _ruinsOnboarding
            ? (ko ? "튜토리얼·폐허 ON" : "Tutorial·Ruins ON")
            : (ko ? "튜토리얼·폐허 OFF" : "Tutorial·Ruins OFF");
        _btnRuinsToggle.SetPressedNoSignal(_ruinsOnboarding);

        string[] origKo = { "기사", "마도사", "호위대장", "대장장이" };
        string[] origEn = { "Knight", "Scholar", "Captain", "Smith" };
        string[] passKo =
        {
            "징집·경비 최대 사기 +15 · 방어 피해 -10%",
            "시청 연구 비용 -20% · 마법부여 비용 -25%",
            "모험가 용병 계약비 -25% · 교역 유동성 +25%",
            "대장간 제작 속도 +25% · 장비 수리비 -30%"
        };
        string[] passEn =
        {
            "Militia/Guard Max Morale +15 · Defense Dmg -10%",
            "Town Hall Research -20% · Enchant Cost -25%",
            "Mercenary Fee -25% · Trade Liquidity +25%",
            "Smithy Craft Speed +25% · Repair Cost -30%"
        };
        for (int i = 0; i < 4; i++)
        {
            _originBtns[i].Text = ko ? origKo[i] : origEn[i];
            _originBtns[i].SetPressedNoSignal(_selectedOrigin == i);
        }
        _lblOriginPassive.Text = ko ? passKo[_selectedOrigin] : passEn[_selectedOrigin];
        _lordPortraitRect.Texture = _assets.GetLordPortrait(_selectedOrigin);

        var resInfo = UserSettingsData.ResPresets[_settings.ResIndex];
        _btnNewStart.Text = ko ? "새 게임 시작" : "Start New Game";
        _btnCustomToggle.Text = ko ? "커스텀 · 챌린지" : "Custom · Challenge";
        _btnContinue.Text = ko ? "이어하기" : "Continue";
        _btnContinue.Disabled = !hasAnySave;
        _btnTitleSlots.Text = ko ? "슬롯" : "Slots";
        _btnTitleSettings.Text = ko ? $"설정  ·  한 / {resInfo.W}×{resInfo.H}" : $"Settings  ·  EN / {resInfo.W}×{resInfo.H}";
        _btnTitleGuide.Text = ko ? "튜토리얼 · 조작 가이드" : "Tutorial · Controls";
        _btnTitleQuit.Text = ko ? "게임 종료" : "Quit";
        _lblTitleFooter.Text = ko
            ? "Enter 시작  ·  설정에서 언어/해상도/UI 크기/색약 변경"
            : "Press Enter to start  ·  Configure language/resolution/UI scale/colorblind in Settings";

        string[] chKo = { "표준 캠페인", "끝없는 겨울", "길드 전용", "블러드 문", "철의 금고" };
        string[] chEn = { "Standard", "Endless Winter", "Guild Only", "Blood Moon", "Iron Treasury" };
        _btnChallengeCycle.Text = (ko ? "챌린지: " : "Challenge: ") + (ko ? chKo[_selectedChallenge] : chEn[_selectedChallenge]);
        _lblSeedVal.Text = (ko ? "맵 시드: " : "Map Seed: ") + _mapSeed;

        // Pause Menu
        _pauseTitle.Text = ko ? "일시 정지" : "Paused";
        _btnResume.Text = ko ? "게임으로 돌아가기" : "Resume Game";
        _btnQuickSave.Text = ko ? "빠른 저장 (F5)" : "Quick Save (F5)";
        _btnPauseSaveLoad.Text = ko ? "저장 / 불러오기 슬롯" : "Save / Load Slots";
        _btnPauseSettings.Text = ko ? "설정" : "Settings";
        _btnPauseTutorial.Text = TutorialCard.Visible ? (ko ? "튜토리얼 숨기기" : "Hide Tutorial") : (ko ? "8단계 튜토리얼 보기" : "8-Step Tutorial");
        _btnPauseTitle.Text = ko ? "타이틀 화면으로" : "Return to Title";
        _btnPauseQuit.Text = ko ? "게임 종료" : "Quit to Desktop";

        // Settings Modal
        var scPreset = UserSettingsData.ScalePresets[_settings.UiScaleMode];
        _setTitle.Text = ko ? "설정" : "Settings";
        _setSummary.Text = ko
            ? $"한국어 · {resInfo.W}×{resInfo.H} · UI {(int)(scPreset.Scale * 100)}%"
            : $"English · {resInfo.W}×{resInfo.H} · UI {(int)(scPreset.Scale * 100)}%";
        _lblLangSec.Text = ko ? "언어 설정 (즉시 적용)" : "Language (Immediate)";
        _btnSetLangKo.SetPressedNoSignal(_settings.Language == 0);
        _btnSetLangEn.SetPressedNoSignal(_settings.Language == 1);

        _lblDispSec.Text = ko ? "화면 모드" : "Display Mode";
        _btnSetWin.Text = ko ? "창 모드" : "Windowed";
        _btnSetFull.Text = ko ? "전체 화면 (테두리 없음)" : "Fullscreen (Borderless)";
        _btnSetWin.SetPressedNoSignal(!_settings.Fullscreen);
        _btnSetFull.SetPressedNoSignal(_settings.Fullscreen);

        _lblResSec.Text = ko ? "해상도 설정" : "Resolution";
        Vector2I scr = DisplayServer.ScreenGetSize();
        _lblMonitorRes.Text = ko ? $"모니터 {scr.X}×{scr.Y}" : $"Monitor {scr.X}×{scr.Y}";
        for (int i = 0; i < 6; i++)
        {
            var p = UserSettingsData.ResPresets[i];
            _resBtns[i].Text = $"{p.Label}\n{(ko ? p.SubKo : p.SubEn)}";
            _resBtns[i].SetPressedNoSignal(_settings.ResIndex == i);
        }

        _lblScaleSec.Text = ko ? "UI 크기 (즉시 적용 · 고해상도 자동 확대)" : "UI Scale (Immediate · Auto HiDPI)";
        _lblScaleCur.Text = ko ? $"적용 배율 {(int)(scPreset.Scale * 100)}%" : $"Active {(int)(scPreset.Scale * 100)}%";
        for (int i = 0; i < 5; i++)
        {
            _scaleBtns[i].Text = ko ? UserSettingsData.ScalePresets[i].Ko : UserSettingsData.ScalePresets[i].En;
            _scaleBtns[i].SetPressedNoSignal(_settings.UiScaleMode == i);
        }

        _lblAudSec.Text = ko ? "오디오 설정 (DONG AH RI 3 · SFX)" : "Audio (DONG AH RI 3 · SFX)";
        _btnSetBgmMode.Text = (ko ? "음악: " : "OST: ") + _audio.GetModeLabel(ko);
        _btnSetMute.Text = _settings.Muted ? (ko ? "음소거 해제" : "Unmute") : (ko ? "전체 음소거" : "Mute All");
        _btnSetMute.SetPressedNoSignal(_settings.Muted);
        _lblMasterName.Text = ko ? "마스터 음량" : "Master";
        _lblBgmName.Text = ko ? "배경음악" : "Music (BGM)";
        _lblSfxName.Text = ko ? "효과음" : "Effects (SFX)";
        _lblMasterPct.Text = $"{_settings.MasterVol}%";
        _lblBgmPct.Text = $"{_settings.BgmVol}%";
        _lblSfxPct.Text = $"{_settings.SfxVol}%";

        _lblAccSec.Text = ko ? "접근성 · 외부 모드 (mods/ 오버라이드)" : "Accessibility · External Mods (mods/)";
        _btnSetCb.Text = _settings.ColorblindMode
            ? (ko ? "색약 고대비: ON (파랑·주황)" : "Colorblind High-Contrast: ON")
            : (ko ? "색약 고대비: OFF" : "Colorblind High-Contrast: OFF");
        _btnSetCb.SetPressedNoSignal(_settings.ColorblindMode);
        _btnSetMods.Text = ko ? "모드·데이터 재로드 [F10]" : "Reload Mods & Data [F10]";
        _btnSetApply.Text = ko ? "적용 및 저장" : "Apply & Save";
        _btnSetClose.Text = ko ? "닫기" : "Close";

        // Tutorial
        var step = TutorialSteps[_tutStep];
        _tutHeader.Text = ko ? step.KoTitle : step.EnTitle;
        _tutBody.Text = ko ? step.KoBody : step.EnBody;
        _btnTutPrev.Text = ko ? "< 이전" : "< Prev";
        _btnTutPrev.Disabled = (_tutStep == 0);
        _btnTutNext.Text = ko ? "다음 >" : "Next >";
        _btnTutNext.Disabled = (_tutStep == TutorialSteps.Length - 1);
        _btnTutAction.Text = ko ? "관련 기능 열기" : "Open Panel";
    }

    private void RebuildSaveSlots()
    {
        bool ko = _settings.Language == 0;
        _saveTitle.Text = _saveMode
            ? (ko ? "저장 / 불러오기 슬롯 관리" : "Save / Load Slot Manager")
            : (ko ? "세이브 불러오기" : "Load Saved Campaign");
        _saveSubHdr.Text = ko ? "매일 자동저장 3슬롯 순환 · F5 빠른저장" : "3 Daily AutoSaves · F5 Quick Save";
        _saveFooterHint.Text = ko ? "슬롯 파일 위치: savegame.dat / saves/*.dat" : "Slot files: savegame.dat / saves/*.dat";
        _btnSaveRefresh.Text = ko ? "새로고침" : "Refresh";
        _btnSaveClose.Text = ko ? "닫기" : "Close";

        foreach (Node ch in _saveSlotsBox.GetChildren()) { _saveSlotsBox.RemoveChild(ch); ch.QueueFree(); }

        try
        {
            using JsonDocument doc = JsonDocument.Parse(_core.GetPanelJson("saves"));
            int idx = 0;
            foreach (JsonElement s in doc.RootElement.GetProperty("slots").EnumerateArray())
            {
                if (idx > 0) _saveSlotsBox.AddChild(new HSeparator());
                idx++;

                int slotId = s.GetProperty("slotId").GetInt32();
                bool exists = s.GetProperty("exists").GetBoolean();
                bool isAuto = s.GetProperty("isAuto").GetBoolean();

                string slotName = slotId == 0 ? (ko ? "빠른 저장 · F5" : "Quick Save · F5")
                    : (slotId <= 3 ? (ko ? $"수동 슬롯 {slotId}" : $"Manual Slot {slotId}")
                                   : (slotId == 4 ? (ko ? "자동 저장 1 (최신)" : "AutoSave 1 (Latest)")
                                                  : (ko ? $"자동 저장 {slotId - 3}" : $"AutoSave {slotId - 3}")));

                var pad = new MarginContainer();
                pad.AddThemeConstantOverride("margin_top", 6);
                pad.AddThemeConstantOverride("margin_bottom", 6);
                pad.AddThemeConstantOverride("margin_left", 4);
                pad.AddThemeConstantOverride("margin_right", 4);

                var row = new HBoxContainer();
                row.AddThemeConstantOverride("separation", 8);

                var infoV = new VBoxContainer { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
                infoV.AddThemeConstantOverride("separation", 2);

                var topLine = new HBoxContainer();
                topLine.AddThemeConstantOverride("separation", 12);
                var lblTop = new Label { Text = slotName };
                lblTop.AddThemeFontSizeOverride("font_size", 13);
                lblTop.AddThemeColorOverride("font_color", isAuto ? UiTheme.ColBlue : (exists ? UiTheme.ColGold : UiTheme.ColText));
                topLine.AddChild(lblTop);

                if (exists)
                {
                    var lblTs = new Label { Text = s.GetProperty("timestamp").GetString() ?? "", VerticalAlignment = VerticalAlignment.Center };
                    lblTs.AddThemeFontSizeOverride("font_size", 11);
                    lblTs.AddThemeColorOverride("font_color", UiTheme.ColMuted);
                    topLine.AddChild(lblTs);
                }
                infoV.AddChild(topLine);

                string sub = exists
                    ? (ko ? $"Y{s.GetProperty("year").GetInt32()} {s.GetProperty("season").GetString()} {s.GetProperty("day").GetInt32()}일 · {s.GetProperty("sector").GetInt32()}구역 ({s.GetProperty("biome").GetString()}) · {s.GetProperty("gold").GetInt32()}g · {s.GetProperty("pop").GetInt32()}명"
                          : $"Y{s.GetProperty("year").GetInt32()} {s.GetProperty("season").GetString()} D{s.GetProperty("day").GetInt32()} · Sec {s.GetProperty("sector").GetInt32()} · {s.GetProperty("gold").GetInt32()}g · {s.GetProperty("pop").GetInt32()} pop")
                    : (isAuto ? (ko ? "매일 종료 시 자동 백업됩니다." : "Automatically backed up at end of day.")
                              : (ko ? "비어 있는 슬롯" : "Empty slot"));
                var lblSub = new Label { Text = sub };
                lblSub.AddThemeFontSizeOverride("font_size", 11);
                lblSub.AddThemeColorOverride("font_color", UiTheme.ColMuted);
                infoV.AddChild(lblSub);
                row.AddChild(infoV);

                if (_saveMode && !isAuto)
                {
                    var bSave = new Button { Text = ko ? "저장" : "Save", CustomMinimumSize = new Vector2(68, 30) };
                    bSave.Pressed += () =>
                    {
                        if (_core.ExecAction("save_slot", slotId) != 0)
                        {
                            _saveStatusLbl.Text = ko ? $"{slotName}에 저장되었습니다." : $"Saved to {slotName}.";
                            _saveStatusLbl.Visible = true;
                            RebuildSaveSlots();
                        }
                    };
                    row.AddChild(bSave);
                }

                if (exists)
                {
                    var bLoad = new Button { Text = ko ? "불러오기" : "Load", CustomMinimumSize = new Vector2(76, 30) };
                    bLoad.Pressed += () =>
                    {
                        if (_core.ExecAction("load_slot", slotId) != 0)
                        {
                            SaveLayer.Visible = false;
                            TitleLayer.Visible = false;
                            _onStartOrLoadGame();
                        }
                    };
                    row.AddChild(bLoad);

                    var bDel = new Button
                    {
                        Text = (_pendingDeleteSlot == slotId) ? (ko ? "확인?" : "Sure?") : (ko ? "삭제" : "Del"),
                        CustomMinimumSize = new Vector2(58, 30)
                    };
                    UiTheme.StyleDangerButton(bDel);
                    bDel.Pressed += () =>
                    {
                        if (_pendingDeleteSlot == slotId)
                        {
                            _core.ExecAction("delete_slot", slotId);
                            _pendingDeleteSlot = -1;
                            _saveStatusLbl.Text = ko ? $"{slotName} 삭제됨" : $"Deleted {slotName}";
                            _saveStatusLbl.Visible = true;
                            RebuildSaveSlots();
                        }
                        else
                        {
                            _pendingDeleteSlot = slotId;
                            RebuildSaveSlots();
                        }
                    };
                    row.AddChild(bDel);
                }

                pad.AddChild(row);
                _saveSlotsBox.AddChild(pad);
            }
        }
        catch { }
    }

    private static (Control Layer, PanelContainer Modal) MakeModalShell(string name, int w, int h)
    {
        var layer = new Control { Name = name + "Layer", Visible = false, MouseFilter = Control.MouseFilterEnum.Stop };
        layer.SetAnchorsPreset(Control.LayoutPreset.FullRect);

        var dim = new ColorRect { Color = new Color(0.02f, 0.025f, 0.032f, 0.72f), MouseFilter = Control.MouseFilterEnum.Stop };
        dim.SetAnchorsPreset(Control.LayoutPreset.FullRect);
        layer.AddChild(dim);

        var modal = new PanelContainer { Name = name };
        modal.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 20, padY: 16, goldTopAccent: true));
        modal.SetAnchorsPreset(Control.LayoutPreset.Center);
        modal.OffsetLeft = -w * 0.5f; modal.OffsetRight = w * 0.5f;
        modal.OffsetTop = -h * 0.5f; modal.OffsetBottom = h * 0.5f;
        layer.AddChild(modal);

        var goldBar = new ColorRect { Color = UiTheme.ColGold, MouseFilter = Control.MouseFilterEnum.Ignore };
        goldBar.SetAnchorsPreset(Control.LayoutPreset.Center);
        goldBar.OffsetLeft = -w * 0.5f + 4; goldBar.OffsetRight = w * 0.5f - 4;
        goldBar.OffsetTop = -h * 0.5f; goldBar.OffsetBottom = -h * 0.5f + 2;
        layer.AddChild(goldBar);
        return (layer, modal);
    }

    private static Button MakeEditorialBtn(bool primary)
    {
        var b = new Button
        {
            Alignment = HorizontalAlignment.Left,
            CustomMinimumSize = new Vector2(0, primary ? 40 : 34),
            SizeFlagsHorizontal = Control.SizeFlags.ExpandFill
        };
        b.AddThemeFontSizeOverride("font_size", primary ? 14 : 13);
        if (primary)
        {
            b.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(new Color(0.145f, 0.140f, 0.125f, 0.90f), UiTheme.ColGold, goldBottomBar: false, goldLeftBar: true, radius: 3, padX: 14, padY: 8));
            b.AddThemeStyleboxOverride("hover", UiTheme.MakeFlatButton(new Color(0.195f, 0.185f, 0.155f, 0.96f), UiTheme.ColGold, goldBottomBar: false, goldLeftBar: true, radius: 3, padX: 14, padY: 8));
            b.AddThemeColorOverride("font_color", UiTheme.ColGold);
        }
        else
        {
            b.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(new Color(0, 0, 0, 0), new Color(0, 0, 0, 0), false, false, 3, 12, 6));
            b.AddThemeStyleboxOverride("hover", UiTheme.MakeFlatButton(new Color(1, 1, 1, 0.06f), new Color(0, 0, 0, 0), false, false, 3, 12, 6));
            b.AddThemeStyleboxOverride("disabled", UiTheme.MakeFlatButton(new Color(0, 0, 0, 0), new Color(0, 0, 0, 0), false, false, 3, 12, 6));
            b.AddThemeColorOverride("font_color", new Color(0.84f, 0.83f, 0.80f));
        }
        return b;
    }

    private static Label MakeMutedCap()
    {
        var l = new Label();
        l.AddThemeFontSizeOverride("font_size", 11);
        l.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        return l;
    }

    private static (Label NameLbl, HSlider Slider, Label PctLbl) AddColorSliderRow(
        Container parent, int initialVal, Color barColor, Action<int> onChanged)
    {
        var row = new HBoxContainer();
        row.AddThemeConstantOverride("separation", 12);
        var nameLbl = new Label { CustomMinimumSize = new Vector2(104, 0), VerticalAlignment = VerticalAlignment.Center };
        nameLbl.AddThemeFontSizeOverride("font_size", 12);
        var sl = new HSlider { MinValue = 0, MaxValue = 100, Step = 5, Value = initialVal, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, SizeFlagsVertical = Control.SizeFlags.ShrinkCenter };
        UiTheme.StyleSlider(sl, barColor);
        var pctLbl = new Label { CustomMinimumSize = new Vector2(40, 0), HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center };
        pctLbl.AddThemeFontSizeOverride("font_size", 12);
        pctLbl.AddThemeColorOverride("font_color", barColor);
        sl.ValueChanged += v => onChanged((int)v);
        row.AddChild(nameLbl); row.AddChild(sl); row.AddChild(pctLbl);
        parent.AddChild(row);
        return (nameLbl, sl, pctLbl);
    }
}
