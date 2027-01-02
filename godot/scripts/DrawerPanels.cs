using System;
using System.Collections.Generic;
using System.Text.Json;
using Godot;

namespace MedievalKeep;

public sealed class DrawerController
{
    private readonly MedievalCoreClient _core;
    private readonly Action<bool> _onRefresh;
    private readonly Action<Vector2> _onFocusGrid;

    // Left Slide-Out Drawer (docked flush near left edge — NO left rail!)
    public PanelContainer DrawerRoot { get; }
    private readonly Label _drawerTitle;
    private readonly HBoxContainer _tabBar;
    private readonly VBoxContainer _bodyBox;

    // Right Collapsible Outliner ("개척 현황", matches ui_drawer_overview.png)
    public PanelContainer OutlinerRoot { get; }
    private readonly Label _outlinerTitle;
    private readonly Button _btnOutlinerToggle;
    private readonly VBoxContainer _outlinerBody;
    private bool _outlinerCollapsed;

    // Drama Event Modal
    public Control DramaLayer { get; }
    public PanelContainer DramaModal { get; }
    private readonly Label _dramaTitle;
    private readonly Label _dramaDesc;
    private readonly Button _btnDramaA;
    private readonly Button _btnDramaB;

    // Cached outliner metadata for TopBar display
    public string OutlinerWeather { get; private set; } = "";
    public string OutlinerBiomeShort { get; private set; } = "";

    // State
    public string ActiveDrawer { get; private set; } = "";
    public int ActiveTab { get; private set; }
    public int ChronicleFilter { get; private set; } = -1;

    private string _lastDrawerJson = "";
    private string _lastOutlinerJson = "";
    private string _lastDramaJson = "";
    private int _lastTab = -1;
    private int _lastChronFilter = -99;
    private string _lastDrawerName = "";

    public DrawerController(Control hudRoot, MedievalCoreClient core, Action<bool> onRefresh, Action<Vector2> onFocusGrid)
    {
        _core = core;
        _onRefresh = onRefresh;
        _onFocusGrid = onFocusGrid;

        // --- 1. LEFT SLIDE-OUT DRAWER (matches ui_drawer_econ.png) ---
        DrawerRoot = new PanelContainer { Name = "LeftDrawer", Visible = false, MouseFilter = Control.MouseFilterEnum.Stop };
        DrawerRoot.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 16, padY: 14));
        DrawerRoot.SetAnchorsPreset(Control.LayoutPreset.LeftWide);
        DrawerRoot.OffsetLeft = 14;
        DrawerRoot.OffsetRight = 474;
        DrawerRoot.OffsetTop = 58;
        DrawerRoot.OffsetBottom = -66;

        var dVBox = new VBoxContainer();
        dVBox.AddThemeConstantOverride("separation", 8);
        DrawerRoot.AddChild(dVBox);

        var hdr = new HBoxContainer();
        hdr.AddThemeConstantOverride("separation", 8);
        _drawerTitle = new Label { VerticalAlignment = VerticalAlignment.Center };
        _drawerTitle.AddThemeFontSizeOverride("font_size", 16);
        _drawerTitle.AddThemeColorOverride("font_color", UiTheme.ColText);
        hdr.AddChild(_drawerTitle);
        hdr.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
        _tabBar = new HBoxContainer();
        _tabBar.AddThemeConstantOverride("separation", 6);
        hdr.AddChild(_tabBar);
        var btnClose = new Button { Text = "×", Flat = true, CustomMinimumSize = new Vector2(26, 26) };
        btnClose.AddThemeFontSizeOverride("font_size", 16);
        btnClose.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        btnClose.AddThemeColorOverride("font_hover_color", UiTheme.ColText);
        btnClose.Pressed += () => { CloseDrawer(); _onRefresh(true); };
        hdr.AddChild(btnClose);
        dVBox.AddChild(hdr);

        dVBox.AddChild(new HSeparator());

        var scroll = new ScrollContainer
        {
            SizeFlagsVertical = Control.SizeFlags.ExpandFill,
            HorizontalScrollMode = ScrollContainer.ScrollMode.Disabled
        };
        _bodyBox = new VBoxContainer { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
        _bodyBox.AddThemeConstantOverride("separation", 8);
        scroll.AddChild(_bodyBox);
        dVBox.AddChild(scroll);
        hudRoot.AddChild(DrawerRoot);

        // --- 2. RIGHT COLLAPSIBLE OUTLINER ("개척 현황") ---
        OutlinerRoot = new PanelContainer { Name = "RightOutliner", MouseFilter = Control.MouseFilterEnum.Stop };
        OutlinerRoot.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 12, padY: 10));
        OutlinerRoot.SetAnchorsPreset(Control.LayoutPreset.TopRight);
        OutlinerRoot.OffsetLeft = -246;
        OutlinerRoot.OffsetRight = -12;
        OutlinerRoot.OffsetTop = 58;
        OutlinerRoot.OffsetBottom = 404;

        var oVBox = new VBoxContainer();
        oVBox.AddThemeConstantOverride("separation", 5);
        OutlinerRoot.AddChild(oVBox);

        var oHdr = new HBoxContainer();
        _outlinerTitle = new Label { Text = "개척 현황", VerticalAlignment = VerticalAlignment.Center };
        _outlinerTitle.AddThemeFontSizeOverride("font_size", 13);
        _outlinerTitle.AddThemeColorOverride("font_color", UiTheme.ColText);
        oHdr.AddChild(_outlinerTitle);
        oHdr.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
        _btnOutlinerToggle = new Button { Text = "─", Flat = true, CustomMinimumSize = new Vector2(22, 22) };
        _btnOutlinerToggle.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        _btnOutlinerToggle.Pressed += ToggleOutliner;
        oHdr.AddChild(_btnOutlinerToggle);
        oVBox.AddChild(oHdr);
        oVBox.AddChild(new HSeparator());

        var oScroll = new ScrollContainer
        {
            SizeFlagsVertical = Control.SizeFlags.ExpandFill,
            HorizontalScrollMode = ScrollContainer.ScrollMode.Disabled
        };
        _outlinerBody = new VBoxContainer { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
        _outlinerBody.AddThemeConstantOverride("separation", 4);
        oScroll.AddChild(_outlinerBody);
        oVBox.AddChild(oScroll);
        hudRoot.AddChild(OutlinerRoot);

        // --- 3. EMERGENT DRAMA EVENT MODAL ---
        DramaLayer = new Control { Name = "DramaLayer", Visible = false, MouseFilter = Control.MouseFilterEnum.Stop };
        DramaLayer.SetAnchorsPreset(Control.LayoutPreset.FullRect);
        var dim = new ColorRect { Color = new Color(0.02f, 0.025f, 0.032f, 0.65f), MouseFilter = Control.MouseFilterEnum.Stop };
        dim.SetAnchorsPreset(Control.LayoutPreset.FullRect);
        DramaLayer.AddChild(dim);

        DramaModal = new PanelContainer { Name = "DramaModal" };
        DramaModal.AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 20, padY: 16, goldTopAccent: true));
        DramaModal.SetAnchorsPreset(Control.LayoutPreset.Center);
        DramaModal.OffsetLeft = -250; DramaModal.OffsetRight = 250;
        DramaModal.OffsetTop = -126; DramaModal.OffsetBottom = 126;
        var drBox = new VBoxContainer();
        drBox.AddThemeConstantOverride("separation", 10);
        _dramaTitle = new Label { HorizontalAlignment = HorizontalAlignment.Center };
        _dramaTitle.AddThemeFontSizeOverride("font_size", 16);
        _dramaTitle.AddThemeColorOverride("font_color", UiTheme.ColGold);
        drBox.AddChild(_dramaTitle);
        drBox.AddChild(new HSeparator());
        _dramaDesc = new Label { AutowrapMode = TextServer.AutowrapMode.WordSmart, SizeFlagsVertical = Control.SizeFlags.ExpandFill };
        _dramaDesc.AddThemeFontSizeOverride("font_size", 13);
        drBox.AddChild(_dramaDesc);
        var drBtns = new HBoxContainer();
        drBtns.AddThemeConstantOverride("separation", 10);
        _btnDramaA = new Button { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 34) };
        UiTheme.StyleGoldTabButton(_btnDramaA);
        _btnDramaA.Pressed += () => { _core.ExecAction("resolve_drama", 1); DramaLayer.Visible = false; ForceRebuild(); _onRefresh(true); };
        _btnDramaB = new Button { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, CustomMinimumSize = new Vector2(0, 34) };
        _btnDramaB.Pressed += () => { _core.ExecAction("resolve_drama", 0); DramaLayer.Visible = false; ForceRebuild(); _onRefresh(true); };
        drBtns.AddChild(_btnDramaA);
        drBtns.AddChild(_btnDramaB);
        drBox.AddChild(drBtns);
        DramaModal.AddChild(drBox);
        DramaLayer.AddChild(DramaModal);
        hudRoot.AddChild(DramaLayer);
    }

    public void ToggleDrawer(string name, int defaultTab = 0)
    {
        if (ActiveDrawer == name && DrawerRoot.Visible && ActiveTab == defaultTab)
        {
            CloseDrawer();
            return;
        }
        OpenDrawer(name, defaultTab);
    }

    public void OpenDrawer(string name, int tab = 0)
    {
        ActiveDrawer = name;
        ActiveTab = tab;
        DrawerRoot.Visible = true;
        ForceRebuild();
        Refresh(_core.GetLanguage() == 0);
    }

    public void CloseDrawer()
    {
        ActiveDrawer = "";
        DrawerRoot.Visible = false;
    }

    public void ForceRebuild()
    {
        _lastDrawerJson = "";
        _lastOutlinerJson = "";
        _lastDramaJson = "";
    }

    private void ToggleOutliner()
    {
        _outlinerCollapsed = !_outlinerCollapsed;
        _btnOutlinerToggle.Text = _outlinerCollapsed ? "+" : "─";
        _outlinerBody.Visible = !_outlinerCollapsed;
        OutlinerRoot.OffsetBottom = _outlinerCollapsed ? 100 : 404;
    }

    public void Refresh(bool ko)
    {
        _outlinerTitle.Text = ko ? "개척 현황" : "Frontier Status";
        RefreshOutliner(ko);
        RefreshDrama();

        if (!DrawerRoot.Visible || string.IsNullOrEmpty(ActiveDrawer)) return;
        string json = _core.GetPanelJson(ActiveDrawer);
        if (json == _lastDrawerJson && ActiveTab == _lastTab && ActiveDrawer == _lastDrawerName && ChronicleFilter == _lastChronFilter)
            return;

        _lastDrawerJson = json;
        _lastTab = ActiveTab;
        _lastDrawerName = ActiveDrawer;
        _lastChronFilter = ChronicleFilter;

        ClearChildren(_tabBar);
        ClearChildren(_bodyBox);

        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement root = doc.RootElement;
            switch (ActiveDrawer)
            {
                case "population": BuildPopulationDrawer(root, ko); break;
                case "economy":    BuildEconomyDrawer(root, ko); break;
                case "quests":     BuildQuestsDrawer(root, ko); break;
                case "military":   BuildMilitaryDrawer(root, ko); break;
                case "campaign":   BuildCampaignDrawer(root, ko); break;
                case "townhall":   BuildTownHallDrawer(root, ko); break;
                case "chronicle":  BuildChronicleDrawer(root, ko); break;
            }
        }
        catch (Exception ex)
        {
            _bodyBox.AddChild(MakeMutedLabel($"Render error: {ex.Message}"));
        }
    }

    private void RefreshOutliner(bool ko)
    {
        string json = _core.GetPanelJson("outliner");
        if (json == _lastOutlinerJson) return;
        _lastOutlinerJson = json;
        ClearChildren(_outlinerBody);

        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement r = doc.RootElement;

            if (r.TryGetProperty("weather", out JsonElement wEl)) OutlinerWeather = wEl.GetString() ?? "";
            if (r.TryGetProperty("biomeShort", out JsonElement bEl)) OutlinerBiomeShort = bEl.GetString() ?? "";

            // Emergency Invasion / Festival / Drama callouts
            if (r.GetProperty("invasionActive").GetBoolean())
                _outlinerBody.AddChild(MakeColorLabel(ko ? "● 마왕군 침공 교전 중!" : "● Demon Invasion Active!", UiTheme.ColBad, 12));
            else if (r.GetProperty("invasionTelegraph").GetInt32() > 0)
                _outlinerBody.AddChild(MakeColorLabel(ko ? "● 내일 마왕군 선봉 도착" : "● Invasion Tomorrow", UiTheme.ColWarn, 12));

            int fDays = r.GetProperty("festivalDays").GetInt32();
            if (fDays > 0)
                _outlinerBody.AddChild(MakeColorLabel($"★ {r.GetProperty("festival").GetString()} ({fDays}d)", UiTheme.ColGold, 11));

            if (r.GetProperty("dramaActive").GetBoolean())
            {
                var btnD = new Button { Text = (ko ? "[사건] " : "[Event] ") + r.GetProperty("dramaTitle").GetString(), Alignment = HorizontalAlignment.Left };
                btnD.AddThemeFontSizeOverride("font_size", 11);
                UiTheme.StyleGoldTabButton(btnD);
                btnD.Pressed += () => DramaLayer.Visible = true;
                _outlinerBody.AddChild(btnD);
            }

            // 1. 목표 (Campaign / Onboarding Goal)
            _outlinerBody.AddChild(MakeMutedCap(ko ? "목표" : "Objective"));
            string goalText = r.GetProperty("onboardingStage").GetInt32() > 0
                ? (r.GetProperty("onboardingText").GetString() ?? "")
                : (r.TryGetProperty("campaignGoal", out JsonElement cg) ? (cg.GetString() ?? "") : "");
            _outlinerBody.AddChild(MakeColorLabel(goalText, UiTheme.ColGold, 11, wrap: true));

            // 2. 의뢰 요약
            int actQ = r.GetProperty("activeQuests").GetInt32();
            int pCnt = r.GetProperty("parties").GetInt32();
            string qSummary = actQ > 0
                ? (ko ? $"활성 의뢰 {actQ}건 · 파티 {pCnt}개 [J]" : $"{actQ} Active Quests · {pCnt} Parties [J]")
                : (ko ? "활성 의뢰 없음 [J]" : "No Active Quests [J]");
            var qBtn = new Button { Text = qSummary, Flat = true, Alignment = HorizontalAlignment.Left };
            qBtn.AddThemeFontSizeOverride("font_size", 11);
            qBtn.AddThemeColorOverride("font_color", actQ > 0 ? UiTheme.ColText : UiTheme.ColMuted);
            qBtn.AddThemeColorOverride("font_hover_color", UiTheme.ColGold);
            qBtn.Pressed += () => OpenDrawer("quests");
            _outlinerBody.AddChild(qBtn);

            _outlinerBody.AddChild(new HSeparator());

            // 3. 던전 (with crimson HP bars / unexplored "???" masking — matches ui_drawer_overview.png!)
            _outlinerBody.AddChild(MakeMutedCap(ko ? "던전" : "Dungeons"));
            foreach (JsonElement d in r.GetProperty("dungeons").EnumerateArray())
            {
                bool cleared = d.GetProperty("cleared").GetBoolean();
                bool explored = !d.TryGetProperty("explored", out JsonElement exEl) || exEl.GetBoolean();
                int hp = d.TryGetProperty("hp", out JsonElement hpEl) ? hpEl.GetInt32() : 100;
                int maxHp = d.TryGetProperty("maxHp", out JsonElement mhpEl) ? Math.Max(1, mhpEl.GetInt32()) : 100;
                int dx = d.GetProperty("x").GetInt32(), dy = d.GetProperty("y").GetInt32();

                var dItem = new VBoxContainer();
                dItem.AddThemeConstantOverride("separation", 3);

                if (!explored)
                {
                    var unk = MakeColorLabel(ko ? "??? (미탐색 · 정찰 필요)" : "??? (Unexplored · Scout)", new Color(0.42f, 0.45f, 0.49f), 11);
                    dItem.AddChild(unk);
                    var bar = new ProgressBar { MinValue = 0, MaxValue = 100, Value = 0, ShowPercentage = false, CustomMinimumSize = new Vector2(0, 4) };
                    dItem.AddChild(bar);
                }
                else
                {
                    string dLabel = cleared ? $"✓ {d.GetProperty("name").GetString()}" : (d.GetProperty("name").GetString() ?? "");
                    var btn = new Button { Text = dLabel, Flat = true, Alignment = HorizontalAlignment.Left };
                    btn.AddThemeFontSizeOverride("font_size", 11);
                    btn.AddThemeColorOverride("font_color", cleared ? UiTheme.ColGood : UiTheme.ColText);
                    btn.AddThemeColorOverride("font_hover_color", UiTheme.ColGold);
                    btn.Pressed += () => _onFocusGrid(new Vector2(dx, dy));
                    dItem.AddChild(btn);

                    var bar = new ProgressBar
                    {
                        MinValue = 0,
                        MaxValue = maxHp,
                        Value = cleared ? maxHp : Math.Clamp(hp, 0, maxHp),
                        ShowPercentage = false,
                        CustomMinimumSize = new Vector2(0, 4)
                    };
                    bar.AddThemeStyleboxOverride("fill", new StyleBoxFlat
                    {
                        BgColor = cleared ? UiTheme.ColGood : UiTheme.ColBad,
                        CornerRadiusTopLeft = 2, CornerRadiusTopRight = 2, CornerRadiusBottomLeft = 2, CornerRadiusBottomRight = 2
                    });
                    dItem.AddChild(bar);
                }
                _outlinerBody.AddChild(dItem);
            }

            _outlinerBody.AddChild(new HSeparator());

            // 4. 병력 (Garrison Summary)
            _outlinerBody.AddChild(MakeMutedCap(ko ? "병력" : "Garrison"));
            int guards = r.TryGetProperty("guards", out JsonElement gEl) ? gEl.GetInt32() : 0;
            int militia = r.TryGetProperty("militia", out JsonElement miEl) ? miEl.GetInt32() : 0;
            int mercs = r.TryGetProperty("mercs", out JsonElement meEl) ? meEl.GetInt32() : 0;
            _outlinerBody.AddChild(MakeColorLabel(
                ko ? $"경비 {guards} · 징집 {militia} · 용병 {mercs}" : $"Guard {guards} · Militia {militia} · Merc {mercs}",
                UiTheme.ColText, 12));
        }
        catch { }
    }

    private void RefreshDrama()
    {
        string json = _core.GetPanelJson("drama");
        if (json == _lastDramaJson) return;
        _lastDramaJson = json;
        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement r = doc.RootElement;
            bool active = r.GetProperty("active").GetBoolean();
            DramaLayer.Visible = active;
            if (active)
            {
                _dramaTitle.Text = r.GetProperty("title").GetString() ?? "";
                _dramaDesc.Text = r.GetProperty("desc").GetString() ?? "";
                _btnDramaA.Text = r.GetProperty("optA").GetString() ?? "Option A";
                _btnDramaB.Text = r.GetProperty("optB").GetString() ?? "Option B";
            }
        }
        catch { }
    }

    // ==================== 1. POPULATION & FAMILIES (M6-1 + M6-2) ====================
    private void BuildPopulationDrawer(JsonElement r, bool ko)
    {
        _drawerTitle.Text = ko ? "인구 · 가문 대시보드" : "Population & Families";
        AddTabs(ko ? new[] { "이주·정책", "가문·번식" } : new[] { "Immigration", "Families" });

        if (ActiveTab == 0)
        {
            JsonElement attr = r.GetProperty("attraction");
            int totalAttr = attr.GetProperty("total").GetInt32();

            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeSmallRow(
                ko ? $"정착 매력도 {totalAttr}/100" : $"Attraction {totalAttr}/100",
                ko ? $"일일 이주 +{attr.GetProperty("dailyRate").GetInt32()}%" : $"+{attr.GetProperty("dailyRate").GetInt32()}%/day",
                UiTheme.ColGold));
            s1.AddChild(MakeProgressRow(ko ? "외부 이주민 유입" : "Immigrant Arrival", r.GetProperty("immProgress").GetInt32(), 100, UiTheme.ColGood));
            string blocker = attr.GetProperty("blocker").GetString() ?? "";
            if (!string.IsNullOrEmpty(blocker))
                s1.AddChild(MakeColorLabel($"● {blocker}", UiTheme.ColWarn, 11, wrap: true));

            var grid = new GridContainer { Columns = 3, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
            grid.AddThemeConstantOverride("h_separation", 8);
            grid.AddThemeConstantOverride("v_separation", 4);
            void AddFactor(string lbl, int v)
            {
                if (v == 0 && lbl != "기본" && lbl != "Base") return;
                string txt = v >= 0 ? $"{lbl} +{v}" : $"{lbl} {v}";
                Color c = v > 0 ? UiTheme.ColGood : (v < 0 ? UiTheme.ColBad : UiTheme.ColMuted);
                var chip = new Label { Text = txt, AutowrapMode = TextServer.AutowrapMode.Off, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
                chip.AddThemeFontSizeOverride("font_size", 11);
                chip.AddThemeColorOverride("font_color", c);
                grid.AddChild(chip);
            }
            AddFactor(ko ? "기본" : "Base", attr.GetProperty("base").GetInt32());
            AddFactor(ko ? "빈 침상" : "Housing", attr.GetProperty("housing").GetInt32());
            AddFactor(ko ? "생필품" : "Supply", attr.GetProperty("supply").GetInt32());
            AddFactor(ko ? "세율" : "Tax", attr.GetProperty("tax").GetInt32());
            AddFactor(ko ? "임금" : "Wage", attr.GetProperty("wage").GetInt32());
            AddFactor(ko ? "편의·의무" : "Infra", attr.GetProperty("infra").GetInt32());
            AddFactor(ko ? "번영" : "Prosperity", attr.GetProperty("prosperity").GetInt32());
            AddFactor(ko ? "칙허장" : "Charter", attr.GetProperty("charter").GetInt32());
            AddFactor(ko ? "불안" : "Unrest", attr.GetProperty("unrest").GetInt32());
            AddFactor(ko ? "위협" : "Hazard", attr.GetProperty("hazard").GetInt32());
            AddFactor(ko ? "비극" : "Tragedy", attr.GetProperty("tragedy").GetInt32());
            s1.AddChild(grid);

            _bodyBox.AddChild(new HSeparator());

            JsonElement adv = r.GetProperty("adv");
            var sAdv = MakeFlatSection(_bodyBox);
            sAdv.AddChild(MakeProgressRow(
                ko ? $"모험가 유입 ({adv.GetProperty("count").GetInt32()}/{adv.GetProperty("cap").GetInt32()})"
                   : $"Hero Arrival ({adv.GetProperty("count").GetInt32()}/{adv.GetProperty("cap").GetInt32()})",
                adv.GetProperty("progress").GetInt32(), 100, UiTheme.ColPlum));
            sAdv.AddChild(MakeMutedLabel(adv.GetProperty("status").GetString() ?? ""));

            _bodyBox.AddChild(new HSeparator());

            var s2 = MakeFlatSection(_bodyBox);
            s2.AddChild(MakeMutedCap(ko ? "인구 · 위생 · 사계절 축제" : "Population, Hygiene & Festivals"));
            var pGrid = new GridContainer { Columns = 2 };
            pGrid.AddThemeConstantOverride("h_separation", 8);
            pGrid.AddThemeConstantOverride("v_separation", 6);

            int chDays = r.GetProperty("charterDays").GetInt32();
            bool birthSub = r.GetProperty("birthSubsidy").GetBoolean();
            int sanDays = r.GetProperty("sanitationDays").GetInt32();
            int festDays = r.GetProperty("festivalDaysLeft").GetInt32();

            AddActionButton(pGrid, chDays > 0 ? (ko ? $"칙허장 활성 ({chDays}일)" : $"Charter ({chDays}d)")
                                              : (ko ? "정착민 칙허장 (120g)" : "Settler Charter (120g)"),
                            "settler_charter", pressed: chDays > 0);
            AddActionButton(pGrid, birthSub ? (ko ? "출산 장려금 ON (30g)" : "Birth Subsidy ON")
                                            : (ko ? "출산 장려금 OFF" : "Birth Subsidy OFF"),
                            "toggle_birth_subsidy", pressed: birthSub);
            AddActionButton(pGrid, sanDays > 0 ? (ko ? $"긴급 방역 중 ({sanDays}일)" : $"Sanitation ({sanDays}d)")
                                               : (ko ? "긴급 방역 선포 (50g)" : "Sanitation (50g)"),
                            "emergency_sanitation", pressed: sanDays > 0);
            AddActionButton(pGrid, festDays > 0 ? $"{r.GetProperty("activeFestival").GetString()} ({festDays}d)"
                                                : $"{r.GetProperty("seasonFestivalName").GetString()} (100g+15식)",
                            "host_festival", pressed: festDays > 0);
            s2.AddChild(pGrid);
            s2.AddChild(MakeMutedLabel(r.GetProperty("seasonFestivalDesc").GetString() ?? ""));

            JsonElement tot = r.GetProperty("totals");
            s2.AddChild(MakeSmallRow(ko ? "누적 이주 / 출산 / 혼인 / 이탈" : "Imm / Birth / Marry / Emig",
                $"{tot.GetProperty("immigrants").GetInt32()} / {tot.GetProperty("births").GetInt32()} / {tot.GetProperty("marriages").GetInt32()} / {tot.GetProperty("emigrants").GetInt32()}"));
            s2.AddChild(MakeSmallRow(ko ? "의무소 / 환자 / 누적 완치 / 축제" : "Infirmary / Sick / Cured / Fest",
                $"{(r.GetProperty("hasInfirmary").GetBoolean() ? "ON" : "OFF")} / {r.GetProperty("sickCount").GetInt32()} / {tot.GetProperty("cured").GetInt32()} / {tot.GetProperty("festivals").GetInt32()}"));
        }
        else
        {
            int famCnt = 0;
            foreach (JsonElement f in r.GetProperty("families").EnumerateArray())
            {
                if (famCnt > 0) _bodyBox.AddChild(new HSeparator());
                famCnt++;
                int fid = f.GetProperty("id").GetInt32();
                var sec = MakeFlatSection(_bodyBox);
                var topRow = new HBoxContainer();
                topRow.AddThemeConstantOverride("separation", 6);
                topRow.AddChild(MakeColorLabel($"{f.GetProperty("surname").GetString()} · {f.GetProperty("trait").GetString()}", UiTheme.ColGold, 12));
                topRow.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
                topRow.AddChild(MakeColorLabel($"{f.GetProperty("gold").GetInt32()}g", UiTheme.ColText, 12));
                int hx = f.GetProperty("homeX").GetInt32(), hy = f.GetProperty("homeY").GetInt32();
                if (hx >= 0)
                {
                    var btnLoc = new Button { Text = ko ? "이동" : "Go" };
                    btnLoc.AddThemeFontSizeOverride("font_size", 11);
                    btnLoc.Pressed += () => _onFocusGrid(new Vector2(hx, hy));
                    topRow.AddChild(btnLoc);
                }
                bool autoUpg = f.GetProperty("autoUpg").GetBoolean();
                AddActionButton(topRow, autoUpg ? (ko ? "자율 ON" : "Auto ON") : (ko ? "자율 OFF" : "Auto OFF"),
                                "toggle_family_auto", fid, pressed: autoUpg, expand: false);
                sec.AddChild(topRow);

                sec.AddChild(MakeMutedLabel(ko
                    ? $"아동 {f.GetProperty("children").GetInt32()} · 청년 {f.GetProperty("youths").GetInt32()} · 장년 {f.GetProperty("adults").GetInt32()} · 노년 {f.GetProperty("elders").GetInt32()}  |  빈침상 {f.GetProperty("freeBeds").GetInt32()} · 기분 {f.GetProperty("mood").GetInt32()}%"
                    : $"Child {f.GetProperty("children").GetInt32()} · Youth {f.GetProperty("youths").GetInt32()} · Adult {f.GetProperty("adults").GetInt32()} · Elder {f.GetProperty("elders").GetInt32()} | FreeBeds {f.GetProperty("freeBeds").GetInt32()}"));

                sec.AddChild(MakeProgressRow(
                    ko ? $"출산 진행 (+{f.GetProperty("dailyRate").GetInt32()}%/일)"
                       : $"Birth Progress (+{f.GetProperty("dailyRate").GetInt32()}%/d)",
                    f.GetProperty("birthProg").GetInt32(), 100, UiTheme.ColGood));

                var cRow = new HBoxContainer();
                cRow.AddThemeConstantOverride("separation", 10);
                void AddCond(string txt, bool ok) => cRow.AddChild(MakeColorLabel((ok ? "[O] " : "[X] ") + txt, ok ? UiTheme.ColGood : UiTheme.ColBad, 11));
                AddCond(ko ? "빈침상" : "Bed", f.GetProperty("cBed").GetBoolean());
                AddCond(ko ? "부부" : "Couple", f.GetProperty("cCouple").GetBoolean());
                AddCond(ko ? "생존" : "Supply", f.GetProperty("cSurv").GetBoolean());
                AddCond(ko ? "기분·자금" : "Mood/Gold", f.GetProperty("cMood").GetBoolean());
                sec.AddChild(cRow);
            }
            if (famCnt == 0) _bodyBox.AddChild(MakeMutedLabel(ko ? "정착한 가문이 없습니다. 매력도를 높여 이주민을 유치하세요." : "No settled families yet."));
        }
    }

    // ==================== 2. ECONOMY DASHBOARD (matches ui_drawer_econ.png!) ====================
    private void BuildEconomyDrawer(JsonElement r, bool ko)
    {
        _drawerTitle.Text = ko ? "경제 대시보드" : "Economy Dashboard";
        AddTabs(ko ? new[] { "재정·근무", "교역·광장", "30일 추이" } : new[] { "Finance", "Exchange", "30d Trend" });

        if (ActiveTab == 0)
        {
            JsonElement ld = r.GetProperty("lastDay");
            int net = ld.GetProperty("net").GetInt32();
            int projTax = r.GetProperty("projectedTax").GetInt32();
            int fixedExp = r.TryGetProperty("fixedExpenses", out JsonElement fe) ? fe.GetInt32() : ld.GetProperty("upkeep").GetInt32();

            // Section 1: Overview Ledger (clean flat rows, matches ui_drawer_econ.png)
            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeSmallRow(
                ko ? $"번영 {r.GetProperty("prosperity").GetInt32()} · {r.GetProperty("prosperityTier").GetString()}"
                   : $"Prosperity {r.GetProperty("prosperity").GetInt32()} · {r.GetProperty("prosperityTier").GetString()}",
                ko ? $"시황: {r.GetProperty("marketRegime").GetString()}" : $"Market: {r.GetProperty("marketRegime").GetString()}",
                UiTheme.ColText));
            s1.AddChild(MakeSmallRow(
                ko ? "일일 예산 (예상 세수 · 고정)" : "Daily Budget (Tax · Fixed)",
                $"+{projTax}g · -{fixedExp}g",
                projTax >= fixedExp ? UiTheme.ColGood : UiTheme.ColWarn));
            s1.AddChild(MakeSmallRow(
                ko ? "전일 세·업·교 / 임·유·순수지" : "Tax·Svc·Trd / Wage·Upk·Net",
                $"+{ld.GetProperty("tax").GetInt32()}/+{ld.GetProperty("service").GetInt32()}/{ld.GetProperty("marketNet").GetInt32():+#;-#;0} · {net:+#;-#;0}g",
                net >= 0 ? UiTheme.ColGood : UiTheme.ColBad));

            var debtRow = new HBoxContainer();
            debtRow.AddThemeConstantOverride("separation", 6);
            int debt = r.GetProperty("loanDebt").GetInt32();
            debtRow.AddChild(MakeColorLabel(ko ? $"제국 부채: {debt}g  (소요 {r.GetProperty("unrest").GetInt32()}%)" : $"Debt: {debt}g (Unrest {r.GetProperty("unrest").GetInt32()}%)", UiTheme.ColMuted, 11));
            debtRow.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
            AddActionButton(debtRow, ko ? "공채 +300g" : "Bond +300g", "issue_bond", 0, expand: false);
            AddActionButton(debtRow, ko ? "상환 -100g" : "Repay -100g", "repay_loan", 100, expand: false);
            s1.AddChild(debtRow);

            _bodyBox.AddChild(new HSeparator());

            // Section 2: Autonomous toggles (Family Housing & Auto-Trade)
            var s2 = MakeFlatSection(_bodyBox);
            bool autoH = r.GetProperty("globalAutoHouse").GetBoolean();
            bool autoT = r.GetProperty("autoTrade").GetBoolean();
            bool autoR = r.GetProperty("autoRoster").GetBoolean();

            var famRow = new HBoxContainer();
            famRow.AddChild(MakeColorLabel(ko ? "가문 공동 경제 · 자율 증축" : "Family Economy · Auto-Upgrade", UiTheme.ColMuted, 12));
            famRow.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
            AddActionButton(famRow, autoH ? (ko ? "자율증축 ON" : "Auto-House ON") : (ko ? "자율증축 OFF" : "Auto-House OFF"),
                            "toggle_auto_house", pressed: autoH, expand: false);
            s2.AddChild(famRow);

            var trRow = new HBoxContainer();
            trRow.AddChild(MakeColorLabel(ko ? "제국 자동 수출입 (유동성 활용)" : "Imperial Auto-Trade", UiTheme.ColMuted, 12));
            trRow.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
            AddActionButton(trRow, autoT ? (ko ? "자동교역 ON" : "Auto-Trade ON") : (ko ? "자동교역 OFF" : "Auto-Trade OFF"),
                            "toggle_autotrade", pressed: autoT, expand: false);
            s2.AddChild(trRow);

            _bodyBox.AddChild(new HSeparator());

            // Section 3: Seasonal Roster Presets
            var s3 = MakeFlatSection(_bodyBox);
            var rosHdr = new HBoxContainer();
            rosHdr.AddChild(MakeColorLabel(ko ? "계절 근무표 (밭/벌목/대장간)" : "Seasonal Roster (Farm/Wood/Smith)", UiTheme.ColMuted, 12));
            rosHdr.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
            AddActionButton(rosHdr, autoR ? (ko ? "자동전환 ON" : "Auto-Switch ON") : (ko ? "자동전환 OFF" : "Auto-Switch OFF"),
                            "toggle_auto_roster", pressed: autoR, expand: false);
            s3.AddChild(rosHdr);

            var rRow = new HBoxContainer();
            rRow.AddThemeConstantOverride("separation", 6);
            string[] rNames = ko ? new[] { "봄 3/2/1", "여름 2/2/2", "가을 4/2/1", "겨울 0/3/2" }
                                 : new[] { "Spr 3/2/1", "Sum 2/2/2", "Aut 4/2/1", "Win 0/3/2" };
            int actR = r.GetProperty("rosterPreset").GetInt32();
            for (int i = 0; i < 4; i++)
                AddActionButton(rRow, rNames[i], "apply_roster_preset", i, pressed: actR == i);
            s3.AddChild(rRow);

            _bodyBox.AddChild(new HSeparator());

            // Section 4: Tax Rate Slider (0~200%, Gold Track + "-" / "+" buttons, matches ui_drawer_econ.png!)
            var s4 = MakeFlatSection(_bodyBox);
            int taxPct = r.GetProperty("taxRatePct").GetInt32();
            string taxDesc = taxPct <= 60 ? (ko ? "감세 (유입↑)" : "Low (Attract+)")
                           : (taxPct <= 115 ? (ko ? "보통 (균형)" : "Normal (Balanced)")
                           : (taxPct <= 150 ? (ko ? "중과세 (불만↑)" : "Heavy (Unrest+)") : (ko ? "가혹 (이탈 위험)" : "Harsh (Emigration!)")));
            s4.AddChild(MakeSmallRow(
                ko ? "세율 (0~200% 슬라이드)" : "Tax Rate (0~200%)",
                $"{taxPct}% · {taxDesc}",
                taxPct > 130 ? UiTheme.ColWarn : UiTheme.ColGold));

            var taxRow = new HBoxContainer();
            taxRow.AddThemeConstantOverride("separation", 8);
            AddActionButton(taxRow, "─", "set_tax", Math.Max(0, taxPct - 5), expand: false);
            var sl = new HSlider { MinValue = 0, MaxValue = 200, Step = 5, Value = taxPct, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill, SizeFlagsVertical = Control.SizeFlags.ShrinkCenter };
            UiTheme.StyleSlider(sl, UiTheme.ColGold);
            sl.ValueChanged += v => { _core.ExecAction("set_tax", (int)v); _onRefresh(true); };
            taxRow.AddChild(sl);
            AddActionButton(taxRow, "+", "set_tax", Math.Min(200, taxPct + 5), expand: false);
            s4.AddChild(taxRow);

            // Section 5: Wage Policy (3-col gold-accent bar)
            int wp = r.GetProperty("wagePolicy").GetInt32();
            s4.AddChild(MakeSmallRow(ko ? "임금 정책 (작업속도·소득)" : "Wage Policy", ko ? "장려 → 작업속도 +18%" : "High → Work +18%", UiTheme.ColMuted));
            var wRow = new HBoxContainer();
            wRow.AddThemeConstantOverride("separation", 6);
            AddActionButton(wRow, ko ? "긴축 80%" : "Low 80%", "set_wage", 0, pressed: wp == 0);
            AddActionButton(wRow, ko ? "표준 100%" : "Std 100%", "set_wage", 1, pressed: wp == 1);
            AddActionButton(wRow, ko ? "장려 125%" : "High 125%", "set_wage", 2, pressed: wp == 2);
            s4.AddChild(wRow);

            // Section 6: Essential Price Policy (3-col gold-accent bar)
            int pp = r.GetProperty("pricePolicy").GetInt32();
            int fP = r.TryGetProperty("localFoodPrice", out JsonElement fpEl) ? fpEl.GetInt32() : 7;
            int wP = r.TryGetProperty("localWoodPrice", out JsonElement wpEl) ? wpEl.GetInt32() : 12;
            s4.AddChild(MakeSmallRow(ko ? "생필품 물가 · 배급" : "Essential Prices", ko ? $"식량 {fP}g · 땔감 {wP}g" : $"Food {fP}g · Wood {wP}g", UiTheme.ColText));
            var pRow = new HBoxContainer();
            pRow.AddThemeConstantOverride("separation", 6);
            AddActionButton(pRow, ko ? "배급 80%" : "Subsidy 80%", "set_price", 0, pressed: pp == 0);
            AddActionButton(pRow, ko ? "시장 100%" : "Market 100%", "set_price", 1, pressed: pp == 1);
            AddActionButton(pRow, ko ? "할증 125%" : "Markup 125%", "set_price", 2, pressed: pp == 2);
            s4.AddChild(pRow);
        }
        else if (ActiveTab == 1)
        {
            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeSmallRow(ko ? "제국 교역소" : "Imperial Exchange", r.GetProperty("marketRegime").GetString() ?? "", UiTheme.ColGold));
            s1.AddChild(MakeMutedLabel(r.GetProperty("marketRegimeDesc").GetString() ?? ""));
            s1.AddChild(MakeProgressRow(
                ko ? $"일일 상인 유동성 ({r.GetProperty("dailyTradeUsed").GetInt32()}/{r.GetProperty("dailyTradeCap").GetInt32()}g)"
                   : $"Daily Liquidity ({r.GetProperty("dailyTradeUsed").GetInt32()}/{r.GetProperty("dailyTradeCap").GetInt32()}g)",
                r.GetProperty("dailyTradeUsed").GetInt32(), Math.Max(1, r.GetProperty("dailyTradeCap").GetInt32()), UiTheme.ColGold));

            foreach (JsonElement ex in r.GetProperty("exchange").EnumerateArray())
            {
                int cid = ex.GetProperty("id").GetInt32();
                int trend = ex.GetProperty("trend").GetInt32();
                string tTag = trend > 0 ? "▲" : (trend < 0 ? "▼" : "─");
                var row = new HBoxContainer();
                row.AddThemeConstantOverride("separation", 6);
                row.AddChild(MakeColorLabel($"{ex.GetProperty("name").GetString()} [{ex.GetProperty("stock").GetInt32()}] {tTag}", UiTheme.ColText, 12));
                row.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
                AddActionButton(row, ko ? $"수입 -{ex.GetProperty("buy").GetInt32()}g" : $"Buy -{ex.GetProperty("buy").GetInt32()}g", "imperial_trade", cid, 1, expand: false);
                AddActionButton(row, ko ? $"수출 +{ex.GetProperty("sell").GetInt32()}g" : $"Sell +{ex.GetProperty("sell").GetInt32()}g", "imperial_trade", cid, 0, expand: false);
                s1.AddChild(row);
            }

            _bodyBox.AddChild(new HSeparator());

            var s2 = MakeFlatSection(_bodyBox);
            s2.AddChild(MakeMutedCap(ko ? "광장 주민 수매·판매 한도" : "Plaza Citizen Trade Quotas"));
            foreach (JsonElement q in r.GetProperty("quotas").EnumerateArray())
            {
                int qid = q.GetProperty("id").GetInt32();
                var row = new HBoxContainer();
                row.AddThemeConstantOverride("separation", 6);
                row.AddChild(MakeMutedLabel(q.GetProperty("name").GetString() ?? "", wrap: false));
                row.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
                AddActionButton(row, "-5", "adjust_quota", qid, -5, expand: false);
                row.AddChild(MakeColorLabel($" {q.GetProperty("val").GetInt32()} ", UiTheme.ColGold, 12));
                AddActionButton(row, "+5", "adjust_quota", qid, 5, expand: false);
                s2.AddChild(row);
            }
        }
        else
        {
            var goldChart = new TimeSeriesChart { Title = ko ? "금고 잔액 & 일일 순수지 (30일)" : "Treasury & Daily Net (30d)" };
            var resChart = new TimeSeriesChart { Title = ko ? "식량 · 땔감 · 인구 추이 (30일)" : "Food, Wood & Population (30d)" };

            var sGold = new ChartSeries { Label = ko ? "금고" : "Gold", LineColor = UiTheme.ColGold, FillArea = true };
            var sNet = new ChartSeries { Label = ko ? "순수지" : "Net", LineColor = UiTheme.ColGood };
            var sFood = new ChartSeries { Label = ko ? "식량" : "Food", LineColor = UiTheme.ColGood, FillArea = true };
            var sWood = new ChartSeries { Label = ko ? "땔감" : "Wood", LineColor = UiTheme.ColWarn };
            var sPop = new ChartSeries { Label = ko ? "인구×5" : "Pop×5", LineColor = UiTheme.ColBlue };

            foreach (JsonElement h in r.GetProperty("history").EnumerateArray())
            {
                int day = h.GetProperty("day").GetInt32();
                goldChart.Days.Add(day);
                resChart.Days.Add(day);
                sGold.Values.Add(h.GetProperty("gold").GetInt32());
                sNet.Values.Add(h.GetProperty("net").GetInt32());
                sFood.Values.Add(h.GetProperty("food").GetInt32());
                sWood.Values.Add(h.GetProperty("wood").GetInt32());
                sPop.Values.Add(h.GetProperty("pop").GetInt32() * 5.0f);
            }
            goldChart.Series.Add(sGold);
            goldChart.Series.Add(sNet);
            resChart.Series.Add(sFood);
            resChart.Series.Add(sWood);
            resChart.Series.Add(sPop);

            _bodyBox.AddChild(goldChart);
            _bodyBox.AddChild(resChart);
        }
    }

    // ==================== 3. QUESTS, GUILD & ADVENTURER PARTIES ====================
    private void BuildQuestsDrawer(JsonElement r, bool ko)
    {
        _drawerTitle.Text = ko ? "의뢰 게시판 · 길드" : "Quests & Guild";
        AddTabs(ko ? new[] { "의뢰 발주", "길드·파티" } : new[] { "Quests", "Parties" });

        if (ActiveTab == 0)
        {
            var s1 = MakeFlatSection(_bodyBox);
            var bRow = new HBoxContainer();
            bRow.AddChild(MakeMutedCap(ko ? "신규 의뢰 발주" : "Post New Quest"));
            bRow.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
            AddActionButton(bRow, ko ? $"현상금 배율 {r.GetProperty("bountyMult").GetInt32()}%" : $"Bounty {r.GetProperty("bountyMult").GetInt32()}%", "cycle_bounty", expand: false);
            s1.AddChild(bRow);

            var qGrid = new GridContainer { Columns = 2 };
            qGrid.AddThemeConstantOverride("h_separation", 6); qGrid.AddThemeConstantOverride("v_separation", 6);
            AddActionButton(qGrid, ko ? "몬스터 토벌 의뢰" : "Slay Monsters", "post_quest", 0);
            AddActionButton(qGrid, ko ? "던전 어둠의 핵 조달" : "Dungeon Dark Core", "post_quest", 1);
            AddActionButton(qGrid, ko ? "영지 외곽 순찰 소탕" : "Perimeter Sweep", "post_quest", 2);
            AddActionButton(qGrid, ko ? "희귀 전리품 납품" : "Rare Loot Delivery", "post_quest", 3);
            AddActionButton(qGrid, ko ? "마왕군 침공 방어 의뢰" : "Defend Invasion", "post_quest", 4);
            s1.AddChild(qGrid);

            _bodyBox.AddChild(new HSeparator());

            var s2 = MakeFlatSection(_bodyBox);
            s2.AddChild(MakeMutedCap(ko ? "진행 중인 의뢰" : "Active Quests"));
            int count = 0;
            foreach (JsonElement q in r.GetProperty("quests").EnumerateArray())
            {
                count++;
                s2.AddChild(MakeSmallRow(q.GetProperty("title").GetString() ?? "", $"{q.GetProperty("reward").GetInt32()}g · {q.GetProperty("assignee").GetString()}"));
                s2.AddChild(MakeProgressRow($"{q.GetProperty("progress").GetInt32()}/{q.GetProperty("target").GetInt32()}",
                    q.GetProperty("progress").GetInt32(), Math.Max(1, q.GetProperty("target").GetInt32()), UiTheme.ColGold));
            }
            if (count == 0) s2.AddChild(MakeMutedLabel(ko ? "현재 등록된 의뢰가 없습니다." : "No active quests."));
        }
        else
        {
            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeSmallRow(r.GetProperty("guildRank").GetString() ?? "", $"{r.GetProperty("guildRep").GetInt32()}/{r.GetProperty("guildNext").GetInt32()}", UiTheme.ColPlum));
            s1.AddChild(MakeProgressRow(ko ? "길드 명성" : "Guild Reputation", r.GetProperty("guildRep").GetInt32(), Math.Max(1, r.GetProperty("guildNext").GetInt32()), UiTheme.ColPlum));
            s1.AddChild(MakeMutedLabel(r.GetProperty("guildPerk").GetString() ?? ""));

            var activeDungeons = new List<(int Id, string Name)>();
            foreach (JsonElement d in r.GetProperty("dungeons").EnumerateArray())
                activeDungeons.Add((d.GetProperty("id").GetInt32(), d.GetProperty("name").GetString() ?? ""));

            int pCount = 0;
            foreach (JsonElement p in r.GetProperty("parties").EnumerateArray())
            {
                _bodyBox.AddChild(new HSeparator());
                pCount++;
                int pid = p.GetProperty("id").GetInt32();
                var sec = MakeFlatSection(_bodyBox);
                string goldTag = p.GetProperty("golden").GetBoolean() ? (ko ? " ★황금조합" : " ★Golden") : "";
                sec.AddChild(MakeColorLabel($"{p.GetProperty("name").GetString()}{goldTag} · {p.GetProperty("mission").GetString()}", UiTheme.ColGold, 13));
                foreach (JsonElement m in p.GetProperty("members").EnumerateArray())
                {
                    sec.AddChild(MakeSmallRow($"{m.GetProperty("name").GetString()} ({m.GetProperty("cls").GetString()} Lv.{m.GetProperty("lv").GetInt32()})",
                        $"HP {m.GetProperty("hp").GetInt32()}/{m.GetProperty("maxHp").GetInt32()}"));
                }
                var aRow = new HBoxContainer();
                aRow.AddThemeConstantOverride("separation", 6);
                if (activeDungeons.Count > 0)
                    AddActionButton(aRow, ko ? $"던전 파견 ({activeDungeons[0].Name})" : $"Raid {activeDungeons[0].Name}", "dispatch_party", pid, activeDungeons[0].Id);
                AddActionButton(aRow, ko ? "마을 귀환" : "Recall", "recall_party", pid);
                sec.AddChild(aRow);
            }
            if (pCount == 0) _bodyBox.AddChild(MakeMutedLabel(ko ? "결성된 모험가 파티가 없습니다. 여관을 건설해 모험가를 유치하세요." : "No parties yet. Build an Adventurer Inn."));
        }
    }

    // ==================== 4. MILITARY, LORD & HEIRLOOM VAULT ====================
    private void BuildMilitaryDrawer(JsonElement r, bool ko)
    {
        _drawerTitle.Text = ko ? "군사 · 영주 지휘" : "Military & Lord";
        AddTabs(ko ? new[] { "부대·영주", "유품·위령" } : new[] { "Garrison", "Heirlooms" });

        if (ActiveTab == 0)
        {
            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeSmallRow(ko ? "영주 출신" : "Lord Origin", r.GetProperty("lordOrigin").GetString() ?? "", UiTheme.ColGold));
            s1.AddChild(MakeMutedLabel(r.GetProperty("lordPassive").GetString() ?? ""));
            s1.AddChild(MakeSmallRow(ko ? "민병 / 경비 / 용병 / 교관" : "Militia / Guard / Merc / Drill",
                $"{r.GetProperty("militia").GetInt32()} / {r.GetProperty("guards").GetInt32()} / {r.GetProperty("mercs").GetInt32()} / {r.GetProperty("drillmasters").GetInt32()}"));

            var gBtns = new GridContainer { Columns = 2 };
            gBtns.AddThemeConstantOverride("h_separation", 6); gBtns.AddThemeConstantOverride("v_separation", 6);
            var bRally = new Button { Text = r.GetProperty("militia").GetInt32() > 0 ? (ko ? "민병 해산" : "Disband Militia") : (ko ? "민병 소집" : "Rally Militia"), SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
            bRally.Pressed += () => { _core.ToggleMilitiaRally(); ForceRebuild(); _onRefresh(true); };
            gBtns.AddChild(bRally);
            var bLord = new Button { Text = r.GetProperty("lordDeployed").GetBoolean() ? (ko ? "영주 귀환" : "Recall Lord") : (ko ? "영주 출진" : "Deploy Lord"), SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
            bLord.Pressed += () => { _core.ToggleLordDeploy(); ForceRebuild(); _onRefresh(true); };
            gBtns.AddChild(bLord);
            var bSkill = new Button { Text = $"{r.GetProperty("lordSkill").GetString()} ({r.GetProperty("lordCooldown").GetInt32()}s)", SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
            bSkill.Pressed += () => { _core.TriggerLordSkill(); ForceRebuild(); _onRefresh(true); };
            gBtns.AddChild(bSkill);
            int repCost = r.GetProperty("garrisonRepairCost").GetInt32();
            AddActionButton(gBtns, ko ? $"수비대 일괄 수리 ({repCost}g)" : $"Repair All ({repCost}g)", "repair_garrison");
            s1.AddChild(gBtns);

            _bodyBox.AddChild(new HSeparator());

            var s2 = MakeFlatSection(_bodyBox);
            s2.AddChild(MakeSmallRow(
                ko ? $"전술 진형 · {r.GetProperty("formationName").GetString()}" : $"Formation · {r.GetProperty("formationName").GetString()}",
                ko ? $"공 {r.GetProperty("atkMult").GetInt32()}% / 피격 {r.GetProperty("dmgMult").GetInt32()}%" : $"ATK {r.GetProperty("atkMult").GetInt32()}% / DMG {r.GetProperty("dmgMult").GetInt32()}%",
                UiTheme.ColGold));
            int curF = r.GetProperty("formation").GetInt32();
            var fRow = new HBoxContainer();
            fRow.AddThemeConstantOverride("separation", 4);
            for (int f = 0; f < 5; f++)
            {
                int fi = f;
                var fb = new Button { Text = _core.GetFormationName(f), ToggleMode = true, ButtonPressed = (curF == f), SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
                fb.AddThemeFontSizeOverride("font_size", 11);
                UiTheme.StyleGoldTabButton(fb);
                fb.Pressed += () => { _core.SetFormation(fi); ForceRebuild(); _onRefresh(true); };
                fRow.AddChild(fb);
            }
            s2.AddChild(fRow);

            _bodyBox.AddChild(new HSeparator());

            var s3 = MakeFlatSection(_bodyBox);
            s3.AddChild(MakeMutedCap(ko ? $"모험가 용병 고용 (계약비 {r.GetProperty("mercFee").GetInt32()}g)" : $"Hire Mercenaries ({r.GetProperty("mercFee").GetInt32()}g)"));
            int hCnt = 0;
            foreach (JsonElement a in r.GetProperty("hireable").EnumerateArray())
            {
                hCnt++;
                var row = new HBoxContainer();
                row.AddChild(MakeMutedLabel($"{a.GetProperty("name").GetString()} ({a.GetProperty("cls").GetString()} Lv.{a.GetProperty("lv").GetInt32()})", wrap: false));
                row.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
                AddActionButton(row, ko ? "고용" : "Hire", "hire_merc", a.GetProperty("id").GetInt32(), expand: false);
                s3.AddChild(row);
            }
            if (hCnt == 0) s3.AddChild(MakeMutedLabel(ko ? "고용 가능한 대기 모험가가 없습니다." : "No available adventurers."));
            bool pen = r.GetProperty("pension").GetBoolean();
            AddActionButton(s3, pen ? (ko ? "유족 연금 ON (5g/일 · 사기 보너스)" : "Bereavement Pension ON") : (ko ? "유족 연금 OFF" : "Bereavement Pension OFF"), "toggle_pension", pressed: pen);
        }
        else
        {
            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeMutedCap(ko ? "명명(Named) 유품 보관소" : "Named Heirloom Vault"));
            int hCnt = 0;
            foreach (JsonElement h in r.GetProperty("heirlooms").EnumerateArray())
            {
                hCnt++;
                int hid = h.GetProperty("id").GetInt32();
                var row = new HBoxContainer();
                row.AddThemeConstantOverride("separation", 6);
                row.AddChild(MakeColorLabel($"{h.GetProperty("title").GetString()} (+{h.GetProperty("enhance").GetInt32()} · {h.GetProperty("trait").GetString()})", UiTheme.ColGold, 12));
                row.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
                AddActionButton(row, ko ? $"경매 +{h.GetProperty("price").GetInt32()}g" : $"Auction +{h.GetProperty("price").GetInt32()}g", "auction_heirloom", hid, expand: false);
                AddActionButton(row, ko ? "수여" : "Bestow", "bestow_heirloom", hid, expand: false);
                s1.AddChild(row);
            }
            if (hCnt == 0) s1.AddChild(MakeMutedLabel(ko ? "보관된 명명 유품이 없습니다." : "Heirloom vault is empty."));

            _bodyBox.AddChild(new HSeparator());

            var s2 = MakeFlatSection(_bodyBox);
            s2.AddChild(MakeMutedCap(ko ? "전사자 위령 명단" : "Fallen Heroes Honor Roll"));
            int fCnt = 0;
            foreach (JsonElement f in r.GetProperty("fallen").EnumerateArray())
            {
                fCnt++;
                s2.AddChild(MakeSmallRow($"{f.GetProperty("name").GetString()} ({f.GetProperty("role").GetString()} Lv.{f.GetProperty("lv").GetInt32()})",
                    $"Y{f.GetProperty("year").GetInt32()} · {f.GetProperty("kills").GetInt32()} kills"));
            }
            if (fCnt == 0) s2.AddChild(MakeMutedLabel(ko ? "아직 전사한 영웅이 없습니다." : "No fallen heroes recorded."));
        }
    }

    // ==================== 5. CAMPAIGN, FACTIONS, EDICTS & ENDINGS ====================
    private void BuildCampaignDrawer(JsonElement r, bool ko)
    {
        _drawerTitle.Text = ko ? "제국 · 개척 캠페인" : "Empire & Frontier";
        AddTabs(ko ? new[] { "개척·보급", "파벌·칙령", "엔딩" } : new[] { "Frontier", "Factions", "Endings" });

        if (ActiveTab == 0)
        {
            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeSmallRow(ko ? $"현재 구역 {r.GetProperty("sector").GetInt32()}" : $"Sector {r.GetProperty("sector").GetInt32()}", r.GetProperty("biome").GetString() ?? "", UiTheme.ColGold));
            s1.AddChild(MakeMutedLabel(r.GetProperty("biomeDesc").GetString() ?? ""));
            if (r.GetProperty("canAdvance").GetBoolean())
                AddActionButton(s1, ko ? "다음 개척 구역으로 진출!" : "Advance to Next Frontier!", "advance_sector", pressed: true);
            else
                s1.AddChild(MakeMutedLabel(ko ? "현재 구역의 모든 던전을 정복하면 다음 바이옴으로 진출할 수 있습니다." : "Clear all dungeons in this sector to advance."));

            _bodyBox.AddChild(new HSeparator());

            var s2 = MakeFlatSection(_bodyBox);
            s2.AddChild(MakeMutedCap(ko ? "후방 보유 영지 · 보급선" : "Rear Holdings & Supply"));
            int hCnt = 0;
            foreach (JsonElement h in r.GetProperty("holdings").EnumerateArray())
            {
                hCnt++;
                var row = new HBoxContainer();
                row.AddChild(MakeMutedLabel($"Sec.{h.GetProperty("sector").GetInt32()} {h.GetProperty("biome").GetString()} ({h.GetProperty("pop").GetInt32()})", wrap: false));
                row.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
                AddActionButton(row, ko ? "개발 투자" : "Invest", "invest_holding", h.GetProperty("idx").GetInt32(), expand: false);
                s2.AddChild(row);
            }
            if (hCnt == 0) s2.AddChild(MakeMutedLabel(ko ? "첫 번째 개척지 경영 중입니다. 구역 정복 후 후방 영지가 자동 보급합니다." : "Operating your first frontier sector."));
        }
        else if (ActiveTab == 1)
        {
            var s1 = MakeFlatSection(_bodyBox);
            s1.AddChild(MakeMutedCap(ko ? "제국 4대 파벌 우호도" : "Imperial Factions"));
            foreach (JsonElement f in r.GetProperty("factions").EnumerateArray())
            {
                s1.AddChild(MakeProgressRow($"{f.GetProperty("name").GetString()} ({f.GetProperty("rep").GetInt32()}/100)",
                    f.GetProperty("rep").GetInt32(), 100, UiTheme.ColGold));
                s1.AddChild(MakeMutedLabel(f.GetProperty("bonus").GetString() ?? ""));
            }

            _bodyBox.AddChild(new HSeparator());

            var s2 = MakeFlatSection(_bodyBox);
            s2.AddChild(MakeMutedCap(ko ? $"영지 칙령 ({r.GetProperty("activeEdictsCount").GetInt32()}/2 활성)" : $"Edicts ({r.GetProperty("activeEdictsCount").GetInt32()}/2)"));
            foreach (JsonElement e in r.GetProperty("edicts").EnumerateArray())
            {
                bool act = e.GetProperty("active").GetBoolean();
                AddActionButton(s2, $"{(act ? "[활성] " : "")}{e.GetProperty("name").GetString()} — {e.GetProperty("desc").GetString()}",
                                "toggle_edict", e.GetProperty("id").GetInt32(), pressed: act);
            }
        }
        else
        {
            int eIdx = 0;
            foreach (JsonElement e in r.GetProperty("endings").EnumerateArray())
            {
                if (eIdx > 0) _bodyBox.AddChild(new HSeparator());
                eIdx++;
                var sec = MakeFlatSection(_bodyBox);
                bool qual = e.GetProperty("qualified").GetBoolean();
                bool ach = e.GetProperty("achieved").GetBoolean();
                sec.AddChild(MakeColorLabel($"{e.GetProperty("title").GetString()}{(ach ? " [달성]" : "")}",
                    qual || ach ? UiTheme.ColGold : UiTheme.ColText, 13));
                sec.AddChild(MakeMutedLabel(e.GetProperty("desc").GetString() ?? ""));
                if (qual && !ach)
                    AddActionButton(sec, ko ? "운명 선언 (엔딩 달성)" : "Claim Destiny", "claim_ending", e.GetProperty("id").GetInt32(), pressed: true);
            }
        }
    }

    // ==================== 6. TOWN HALL RESEARCH & EXPANSION ====================
    private void BuildTownHallDrawer(JsonElement r, bool ko)
    {
        _drawerTitle.Text = ko ? "시청 · 연구 및 영토" : "Town Hall & Research";
        var s1 = MakeFlatSection(_bodyBox);
        s1.AddChild(MakeMutedCap(ko ? "영지 핵심 연구" : "Settlement Research"));
        foreach (JsonElement tech in r.GetProperty("research").EnumerateArray())
        {
            bool done = tech.GetProperty("done").GetBoolean();
            int cost = tech.GetProperty("cost").GetInt32();
            AddActionButton(s1, done
                ? $"✓ {tech.GetProperty("name").GetString()} — {tech.GetProperty("desc").GetString()}"
                : $"{tech.GetProperty("name").GetString()} ({cost}g) — {tech.GetProperty("desc").GetString()}",
                "buy_research", tech.GetProperty("id").GetInt32(), pressed: done);
        }

        _bodyBox.AddChild(new HSeparator());

        var s2 = MakeFlatSection(_bodyBox);
        int tl = r.GetProperty("territoryLevel").GetInt32();
        int expCost = r.GetProperty("expandCost").GetInt32();
        s2.AddChild(MakeSmallRow(ko ? "안전 영토 단계" : "Safe Territory Level", $"Lv.{tl} / 3", UiTheme.ColGold));
        if (expCost > 0)
            AddActionButton(s2, ko ? $"영토 확장 ({expCost}g)" : $"Expand Territory ({expCost}g)", "expand_territory");
        else
            s2.AddChild(MakeColorLabel(ko ? "최대 영토 개척 완료!" : "Maximum Territory Reached!", UiTheme.ColGood, 12));

        if (r.GetProperty("lordWounded").GetInt32() > 0 && !r.GetProperty("lordTriaged").GetBoolean())
            AddActionButton(s2, ko ? "부상 영주 긴급 치료 (80g)" : "Emergency Lord Triage (80g)", "triage_lord");
    }

    // ==================== 7. SETTLEMENT CHRONICLE ====================
    private void BuildChronicleDrawer(JsonElement r, bool ko)
    {
        _drawerTitle.Text = ko ? "영지 연대기" : "Chronicle";
        var fRow = new HBoxContainer();
        fRow.AddThemeConstantOverride("separation", 4);
        string[] fNames = ko ? new[] { "전체", "이정표", "전투", "전설", "비극", "사건" } : new[] { "All", "Mile", "Combat", "Legend", "Tragedy", "Drama" };
        for (int i = -1; i <= 4; i++)
        {
            int fi = i;
            var fb = new Button { Text = fNames[i + 1], ToggleMode = true, ButtonPressed = (ChronicleFilter == fi), SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
            fb.AddThemeFontSizeOverride("font_size", 11);
            UiTheme.StyleGoldTabButton(fb);
            fb.Pressed += () => { ChronicleFilter = fi; Refresh(ko); };
            fRow.AddChild(fb);
        }
        _bodyBox.AddChild(fRow);
        _bodyBox.AddChild(MakeMutedLabel(ko
            ? $"총 몬스터 토벌: {r.GetProperty("monstersKilled").GetInt32()} · 전사 영웅: {r.GetProperty("fallenCount").GetInt32()}"
            : $"Monsters Slain: {r.GetProperty("monstersKilled").GetInt32()} · Fallen Heroes: {r.GetProperty("fallenCount").GetInt32()}"));

        int shown = 0;
        foreach (JsonElement e in r.GetProperty("entries").EnumerateArray())
        {
            int cat = e.GetProperty("cat").GetInt32();
            if (ChronicleFilter >= 0 && cat != ChronicleFilter) continue;
            shown++;
            if (shown > 40) break;
            int fx = e.GetProperty("fx").GetInt32(), fy = e.GetProperty("fy").GetInt32();
            string line = $"[Y{e.GetProperty("year").GetInt32()} {e.GetProperty("season").GetString()} D{e.GetProperty("day").GetInt32()}] {e.GetProperty("text").GetString()}";
            if (fx >= 0 && fy >= 0)
            {
                var btn = new Button { Text = line, Flat = true, Alignment = HorizontalAlignment.Left };
                btn.AddThemeFontSizeOverride("font_size", 11);
                btn.AddThemeColorOverride("font_color", UiTheme.ColText);
                btn.AddThemeColorOverride("font_hover_color", UiTheme.ColGold);
                btn.Pressed += () => _onFocusGrid(new Vector2(fx, fy));
                _bodyBox.AddChild(btn);
            }
            else
            {
                _bodyBox.AddChild(MakeMutedLabel(line));
            }
        }
        if (shown == 0) _bodyBox.AddChild(MakeMutedLabel(ko ? "해당 카테고리의 연대기 기록이 없습니다." : "No chronicle entries."));
    }

    // ==================== UI BUILDER HELPERS ====================
    private void AddTabs(string[] names)
    {
        for (int i = 0; i < names.Length; i++)
        {
            int idx = i;
            var btn = new Button { Text = names[i], ToggleMode = true, ButtonPressed = (ActiveTab == idx), CustomMinimumSize = new Vector2(68, 28) };
            btn.AddThemeFontSizeOverride("font_size", 11);
            UiTheme.StyleGoldTabButton(btn);
            btn.Pressed += () => { ActiveTab = idx; Refresh(_core.GetLanguage() == 0); };
            _tabBar.AddChild(btn);
        }
    }

    private void AddActionButton(Container parent, string text, string action, int a1 = 0, int a2 = 0, int a3 = 0, bool pressed = false, bool expand = true)
    {
        var btn = new Button
        {
            Text = text,
            ToggleMode = pressed,
            ButtonPressed = pressed,
            SizeFlagsHorizontal = expand ? Control.SizeFlags.ExpandFill : Control.SizeFlags.ShrinkEnd,
            CustomMinimumSize = new Vector2(0, 30)
        };
        btn.AddThemeFontSizeOverride("font_size", 11);
        UiTheme.StyleGoldTabButton(btn);
        btn.Pressed += () =>
        {
            _core.ExecAction(action, a1, a2, a3);
            ForceRebuild();
            _onRefresh(true);
        };
        parent.AddChild(btn);
    }

    private static VBoxContainer MakeFlatSection(Container parent)
    {
        var vb = new VBoxContainer { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill };
        vb.AddThemeConstantOverride("separation", 6);
        parent.AddChild(vb);
        return vb;
    }

    private static Label MakeMutedCap(string text)
    {
        var l = new Label { Text = text };
        l.AddThemeFontSizeOverride("font_size", 11);
        l.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        return l;
    }

    private static Label MakeColorLabel(string text, Color col, int size, bool wrap = false)
    {
        var l = new Label
        {
            Text = text,
            AutowrapMode = wrap ? TextServer.AutowrapMode.WordSmart : TextServer.AutowrapMode.Off
        };
        l.AddThemeFontSizeOverride("font_size", size);
        l.AddThemeColorOverride("font_color", col);
        return l;
    }

    private static Label MakeMutedLabel(string text, bool wrap = true)
    {
        var l = new Label
        {
            Text = text,
            AutowrapMode = wrap ? TextServer.AutowrapMode.WordSmart : TextServer.AutowrapMode.Off
        };
        l.AddThemeFontSizeOverride("font_size", 11);
        l.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        return l;
    }

    private static HBoxContainer MakeSmallRow(string left, string right, Color? rightColor = null)
    {
        var row = new HBoxContainer();
        var l = new Label { Text = left }; l.AddThemeFontSizeOverride("font_size", 12); l.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        var r = new Label { Text = right }; r.AddThemeFontSizeOverride("font_size", 12); r.AddThemeColorOverride("font_color", rightColor ?? UiTheme.ColText);
        row.AddChild(l);
        row.AddChild(new Control { SizeFlagsHorizontal = Control.SizeFlags.ExpandFill });
        row.AddChild(r);
        return row;
    }

    private static VBoxContainer MakeProgressRow(string label, int val, int max, Color fillCol)
    {
        var vb = new VBoxContainer();
        vb.AddThemeConstantOverride("separation", 3);
        vb.AddChild(MakeSmallRow(label, $"{val}/{max}"));
        var pb = new ProgressBar { MinValue = 0, MaxValue = max, Value = Math.Clamp(val, 0, max), ShowPercentage = false, CustomMinimumSize = new Vector2(0, 6) };
        pb.AddThemeStyleboxOverride("fill", new StyleBoxFlat { BgColor = fillCol, CornerRadiusTopLeft = 3, CornerRadiusTopRight = 3, CornerRadiusBottomLeft = 3, CornerRadiusBottomRight = 3 });
        vb.AddChild(pb);
        return vb;
    }

    private static void ClearChildren(Node n)
    {
        foreach (Node ch in n.GetChildren())
        {
            n.RemoveChild(ch);
            ch.QueueFree();
        }
    }
}
