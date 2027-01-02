#include "ui_panels.h"
#include "assets.h"
#include "audio.h"
#include "config.h"
#include "loc.h"
#include "military.h"
#include "renderer.h"
#include "save_system.h"
#include "settlement_systems.h"
#include "ui_drawers.h"
#include "utils.h"
#include "vfx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// Minimal Indie Strategy Responsive HUD Layout (Enlarged for Crisp Readability + Global GetUiScale())
static const int TOPBAR_H = 46;

static const int PANEL_X = UI_PANEL_X;
static const int PANEL_Y = UI_PANEL_Y;
static const int PANEL_W = UI_PANEL_W;
static const int PANEL_H = UI_PANEL_H;

static const int OUTLINER_W = 274;
static const int OUTLINER_Y = 54;
static const int OUTLINER_HDR_H = 38;
static const int OUTLINER_FULL_H = 308;
static inline int GetOutlinerX() { return GetUiW() - OUTLINER_W - 14; }

// M5-2: Bottom-Right Interactive Minimap & 4-Lens Selector (frees full left rail for large 539x681 Info Drawers!)
static const int MM_W = 196;
static const int MM_H = 192;
static const int MM_MAP_S = 140;
static inline int GetMinimapX() { return GetUiW() - MM_W - 14; }
static inline int GetMinimapMapX() { return GetMinimapX() + 28; }
static inline int GetMinimapY() { return GetUiH() - MM_H - 10; }
static inline int GetMinimapMapY() { return GetMinimapY() + 24; }

static const int DOCK_COUNT = 11;
static const int DOCK_ITEM_W = 72;
static const int DOCK_W = DOCK_COUNT * DOCK_ITEM_W + 16; // 808
static const int DOCK_H = 50;

// Dynamic Top Bar resource hit-test bounds updated on render (eliminates hardcoded X mismatch!)
static float g_topPopStartX  = 330.0f;
static float g_topPopEndX    = 470.0f;
static float g_topArmsStartX = 470.0f;
static float g_topLandStartX = 556.0f;
static float g_topLandEndX   = 636.0f;
static inline int GetDockX() {
    int centered = (GetUiW() - DOCK_W) / 2;
    int maxRight = GetMinimapX() - DOCK_W - 12;
    return std::max(14, std::min(centered, maxRight));
}
static inline int GetDockY() { return GetUiH() - DOCK_H - 10; }

static const int MENU_W = 820;
static const int MENU_H = 168;
static inline int GetMenuX() {
    int centered = (GetUiW() - MENU_W) / 2;
    int maxRight = GetMinimapX() - MENU_W - 12;
    return std::max(14, std::min(centered, maxRight));
}
static inline int GetMenuY() { return GetDockY() - MENU_H - 10; }

Rectangle GetMinimapCanvasRect() {
    return Rectangle{ (float)GetMinimapMapX(), (float)GetMinimapMapY(), (float)MM_MAP_S, (float)MM_MAP_S };
}

float ComputeEffectiveUiScale(int uiScaleMode) {
    int vw = GetViewW();
    int vh = GetViewH();
    float autoS = fminf((float)vw / 1280.0f, (float)vh / 800.0f);
    if (autoS < 0.90f) autoS = 0.90f;
    if (autoS > 1.75f) autoS = 1.75f;
    if (uiScaleMode <= 0) return autoS;

    static const float kManualScales[5] = { 1.0f, 1.00f, 1.15f, 1.25f, 1.40f };
    int idx = std::max(1, std::min(4, uiScaleMode));
    float desired = kManualScales[idx];
    float maxSafe = fmaxf(1.0f, fminf((float)vw / 1060.0f, (float)vh / 660.0f));
    return fminf(desired, maxSafe);
}

void ApplyUiScaleSettings(const UserSettings& s) {
    SetActiveUiScale(ComputeEffectiveUiScale(s.uiScaleMode));
}

// ============================================================================
// USER SETTINGS (LANGUAGE, RESOLUTION PRESETS, BORDERLESS FULLSCREEN)
// ============================================================================
struct ResolutionPreset {
    int width;
    int height;
    const char* tagKo;
    const char* tagEn;
};

static const ResolutionPreset kResPresets[6] = {
    { 1280,  720, "HD 16:9",     "HD 16:9" },
    { 1280,  800, "기본 16:10",  "Default 16:10" },
    { 1440,  900, "WXGA+ 16:10", "WXGA+ 16:10" },
    { 1600,  900, "HD+ 16:9",    "HD+ 16:9" },
    { 1920, 1080, "FHD 16:9",    "FHD 16:9" },
    { 2560, 1440, "QHD 16:9",    "QHD 16:9" }
};

int GetResolutionPresetCount() {
    return 6;
}

void GetResolutionPreset(int idx, int& outW, int& outH, const char*& outLabel) {
    int clamped = std::max(0, std::min(5, idx));
    outW = kResPresets[clamped].width;
    outH = kResPresets[clamped].height;
    outLabel = (GetLanguage() == LANG_KO) ? kResPresets[clamped].tagKo : kResPresets[clamped].tagEn;
}

bool LoadUserSettings(UserSettings& out, const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        while (!val.empty() && (val.back() == '\r' || val.back() == '\n' || val.back() == ' ')) val.pop_back();
        if (key == "language") {
            out.language = (val == "en" || val == "1") ? 1 : 0;
        } else if (key == "resIndex") {
            try { out.resIndex = std::max(0, std::min(5, std::stoi(val))); } catch (...) {}
        } else if (key == "fullscreen") {
            out.fullscreen = (val == "1" || val == "true");
        } else if (key == "uiScale") {
            try { out.uiScaleMode = std::max(0, std::min(4, std::stoi(val))); } catch (...) {}
        } else if (key == "colorblind") {
            out.colorblindMode = (val == "1" || val == "true") ? 1 : 0;
        } else if (key == "masterVol") {
            try { out.masterVol = std::max(0, std::min(100, std::stoi(val))); } catch (...) {}
        } else if (key == "bgmVol") {
            try { out.bgmVol = std::max(0, std::min(100, std::stoi(val))); } catch (...) {}
        } else if (key == "sfxVol") {
            try { out.sfxVol = std::max(0, std::min(100, std::stoi(val))); } catch (...) {}
        } else if (key == "muted") {
            out.muted = (val == "1" || val == "true");
        }
    }
    return true;
}

bool SaveUserSettings(const UserSettings& s, const std::string& path) {
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) return false;
    out << "language=" << (s.language == 1 ? "en" : "ko") << "\n";
    out << "resIndex=" << std::max(0, std::min(5, s.resIndex)) << "\n";
    out << "fullscreen=" << (s.fullscreen ? 1 : 0) << "\n";
    out << "uiScale=" << std::max(0, std::min(4, s.uiScaleMode)) << "\n";
    out << "colorblind=" << (s.colorblindMode != 0 ? 1 : 0) << "\n";
    out << "masterVol=" << std::max(0, std::min(100, s.masterVol)) << "\n";
    out << "bgmVol=" << std::max(0, std::min(100, s.bgmVol)) << "\n";
    out << "sfxVol=" << std::max(0, std::min(100, s.sfxVol)) << "\n";
    out << "muted=" << (s.muted ? 1 : 0) << "\n";
    return out.good();
}

void ApplyAudioSettings(const UserSettings& s) {
    SetAudioVolumes((float)s.masterVol / 100.0f,
                    (float)s.bgmVol / 100.0f,
                    (float)s.sfxVol / 100.0f,
                    s.muted);
}

void ApplyColorblindSettings(const UserSettings& s) {
    SetColorblindMode(s.colorblindMode != 0);
}

void ApplyDisplaySettings(const UserSettings& s) {
    ApplyColorblindSettings(s);
    if (!IsWindowReady()) return;
    bool curBorderless = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
    if (s.fullscreen) {
        if (!curBorderless) {
            ToggleBorderlessWindowed();
        }
    } else {
        if (curBorderless) {
            ToggleBorderlessWindowed();
        }
        int w = SCREEN_WIDTH, h = SCREEN_HEIGHT;
        const char* lbl = nullptr;
        GetResolutionPreset(s.resIndex, w, h, lbl);
        SetWindowSize(w, h);
        int mon = GetCurrentMonitor();
        int monW = GetMonitorWidth(mon);
        int monH = GetMonitorHeight(mon);
        Vector2 monPos = GetMonitorPosition(mon);
        if (monW > 0 && monH > 0) {
            int px = (int)monPos.x + std::max(0, (monW - w) / 2);
            int py = (int)monPos.y + std::max(32, (monH - h) / 2);
            SetWindowPosition(px, py);
        }
    }
    ApplyUiScaleSettings(s);
}

void OpenSettingsModal(UIState& ui) {
    ui.settings.language = (GetLanguage() == LANG_EN) ? 1 : 0;
    ui.draftSettings = ui.settings;
    ui.draggingAudioSlider = -1;
    ui.settingsStatusMsg.clear();
    ui.showSettingsModal = true;
    PlayUiSfx(SFX_UI_PANEL);
}

const char* GetHeatmapLensName(HeatmapLens lens) {
    switch (lens) {
        case LENS_WARMTH:  return TR("보온", "Warm");
        case LENS_DEFENSE: return TR("방어", "Def");
        case LENS_WEALTH:  return TR("가문", "Rich");
        case LENS_WORK:    return TR("인력", "Work");
        default:           return TR("기본", "Off");
    }
}

Vector2 MinimapPointToGrid(Vector2 mousePos) {
    float nx = (mousePos.x - (float)GetMinimapMapX()) / (float)MM_MAP_S;
    float ny = (mousePos.y - (float)GetMinimapMapY()) / (float)MM_MAP_S;
    float gx = fmaxf(0.0f, fminf((float)(GRID_SIZE - 1), nx * (float)(GRID_SIZE - 1)));
    float gy = fmaxf(0.0f, fminf((float)(GRID_SIZE - 1), ny * (float)(GRID_SIZE - 1)));
    return Vector2{ gx, gy };
}

// Quiet Accent & Surface Helpers
static const Color COL_SURFACE_BAR  = { 15, 17, 20, 240 };
static const Color COL_HAIRLINE     = UI_COL_HAIRLINE;
static const Color COL_HAIRLINE_HOV = UI_COL_HAIRLINE_HOV;
static const Color COL_DIVIDER      = UI_COL_DIVIDER;
static const Color COL_TRACK        = UI_COL_TRACK;
static const Color COL_DANGER_BG    = UI_COL_DANGER_BG;
static const Color COL_DANGER_HOV   = UI_COL_DANGER_HOV;
static const Color COL_DANGER_LINE  = UI_COL_DANGER_LINE;

struct AlertChip {
    int kind = 0; // 1=firewood, 2=expand, 3=advance sector, 4=invasion
    Rectangle rect = { 0, 0, 0, 0 };
    Color accent = WHITE;
    const char* label = "";
};

struct ToastEntry {
    int id = 0;
    const char* title = "";
    std::string body;
    Color accent = WHITE;
    bool dismissible = true;
};

float GetSpeedMultiplier(int speedStep) {
    switch (speedStep) {
        case 1: return 1.0f;
        case 2: return 2.0f;
        case 3: return 4.0f;
        case 4: return 8.0f;
        case 5: return 15.0f;
        default: return 1.0f;
    }
}

bool HasMobilizedTroops(const GameState& gs) {
    for (const auto& n : gs.npcs) {
        if (n.isMilitia || n.isHiredMerc || n.isLord) return true;
    }
    return false;
}

void DrawTextRight(const char* text, float rightX, float y, float fontSize, Color col, bool bold) {
    if (!text) return;
    Vector2 sz = MeasureTextUI(text, fontSize, bold);
    if (bold) DrawTextBold(text, rightX - sz.x, y, fontSize, col);
    else DrawTextUI(text, rightX - sz.x, y, fontSize, col);
}

std::string FitTextToWidth(const std::string& text, float maxW, float fontSize) {
    if (MeasureTextUI(text.c_str(), fontSize, false).x <= maxW) return text;
    std::string cur = text;
    while (!cur.empty()) {
        // Pop one full UTF-8 codepoint from end
        size_t i = cur.size() - 1;
        while (i > 0 && ((unsigned char)cur[i] & 0xC0) == 0x80) i--;
        cur.erase(i);
        std::string cand = cur + "..";
        if (MeasureTextUI(cand.c_str(), fontSize, false).x <= maxW) return cand;
    }
    return "";
}

void DrawFlatButton(Rectangle r, const char* label, bool hovered, bool active,
                    bool danger, bool disabled, float fontSize,
                    Color accentOverride) {
    Color bg = disabled ? Color{ 22, 24, 28, 185 }
             : (danger ? (hovered ? COL_DANGER_HOV : COL_DANGER_BG)
                       : (active ? COLOR_CARD_ACTIVE : (hovered ? COLOR_CARD_HOVER : COLOR_CARD)));
    Color bd = disabled ? Color{ 255, 255, 255, 10 }
             : (danger ? COL_DANGER_LINE
                       : (accentOverride.a > 0
                              ? Color{ accentOverride.r, accentOverride.g, accentOverride.b, hovered ? (unsigned char)145 : (unsigned char)78 }
                              : (hovered ? COL_HAIRLINE_HOV : COL_HAIRLINE)));
    DrawRectangleRounded(r, 0.16f, 5, bg);
    DrawRectangleRoundedLinesEx(r, 0.16f, 5, 1.0f, bd);

    if (active && !disabled) {
        Color acc = (accentOverride.a > 0) ? accentOverride : COLOR_GOLD;
        DrawRectangle((int)r.x + 10, (int)(r.y + r.height - 2.0f), (int)r.width - 20, 2, acc);
    }

    Color txtCol = disabled ? Color{ 104, 108, 116, 255 }
                 : (danger ? Color{ 238, 186, 188, 255 }
                           : (active ? ((accentOverride.a > 0) ? accentOverride : COLOR_GOLD)
                                     : (accentOverride.a > 0 && hovered ? accentOverride : COLOR_TEXT_LIGHT)));
    DrawTextCentered(label, r, fontSize, txtCol, active || fontSize >= 14.0f, false);
}

void DrawThinBar(Rectangle r, float ratio, Color fillCol) {
    float clamped = fmaxf(0.0f, fminf(1.0f, ratio));
    DrawRectangleRounded(r, 0.5f, 3, COL_TRACK);
    if (clamped > 0.01f) {
        float fw = fmaxf(r.height, r.width * clamped);
        if (fw > r.width) fw = r.width;
        DrawRectangleRounded(Rectangle{ r.x, r.y, fw, r.height }, 0.5f, 3, fillCol);
    }
}

void DrawDivider(float x, float y, float w) {
    DrawLineEx(Vector2{ x, y }, Vector2{ x + w, y }, 1.0f, COL_DIVIDER);
}

void DrawKVRow(const char* label, const std::string& val, float x, float y, float w,
               Color valCol, float fontSize, bool valBold,
               Color labelCol) {
    DrawTextUI(label, x, y, fontSize, labelCol);
    DrawTextRight(val.c_str(), x + w, y, fontSize, valCol, valBold);
}

std::string GetCampaignObjectiveText(const GameState& gs) {
    if (gs.campaignStage == 1)
        return TR("벌목장·밭·여관 건설 및 인구 7명 달성", "Build Woodcutter, Farm, Inn & reach 7 Pop");
    if (gs.campaignStage == 2)
        return TR("영토 Lv2 확장 및 대장간·철제무기 제작", "Expand Territory Lv2 & forge Iron Weapons");
    if (gs.campaignStage == 3)
        return TR("영토 Lv3 확장 및 3곳의 접경 던전 정복", "Expand Territory Lv3 & clear all 3 Dungeons");
    return TR("구역 개척 완료 — 시청에서 다음 구역 진출", "Sector Cleared — Advance at Town Hall");
}

static std::vector<AlertChip> GetAlertChips(const GameState& gs) {
    std::vector<AlertChip> out;
    const EconomyConfig& ec = GetConfig().economy;
    float cx = 636.0f;
    float maxChipRight = (float)GetUiW() - 486.0f;

    auto pushChip = [&](int kind, Color accent, const char* label) {
        Vector2 sz = MeasureTextUI(label, 13.5f, false);
        float w = sz.x + 26.0f;
        if (cx + w > maxChipRight) return;
        out.push_back(AlertChip{ kind, Rectangle{ cx, 9.0f, w, 28.0f }, accent, label });
        cx += w + 6.0f;
    };

    if (gs.invasionActive) {
        pushChip(4, GetSemanticBadColor(), TR("침공 진행 중", "Invasion"));
    }
    if (gs.emigrationWarningDays >= 2) {
        pushChip(9, GetSemanticBadColor(), TR("이탈 경고", "Emigration"));
    }
    if (CountSickCitizens(gs) > 0) {
        pushChip(10, GetSemanticBadColor(), TR("질병 발생", "Illness"));
    }
    if (gs.festivalDaysLeft > 0 && gs.activeFestival != FESTIVAL_NONE) {
        pushChip(11, COLOR_GOLD, GetFestivalName(gs.activeFestival));
    }
    if (gs.activeDrama.active) {
        pushChip(5, COLOR_GOLD, TR("영지 사건", "Event"));
    }
    if (gs.settlementUnrest >= 40.0f) {
        pushChip(7, GetSemanticBadColor(), TR("소요 경보", "Unrest"));
    }
    if (HasDormantWardPylon(gs)) {
        pushChip(6, COLOR_DARK_CORE, TR("결계 연료", "Ward Fuel"));
    }
    if ((gs.townMeat + gs.townPlant) < 30) {
        pushChip(8, COLOR_HUNGER, TR("식량 부족", "Low Food"));
    }
    if (gs.townFirewood < 15) {
        pushChip(1, COLOR_FIREWOOD, TR("땔감 부족", "Low Wood"));
    }
    if ((gs.territoryLevel == 1 && gs.gold >= ec.expandLv2Cost) ||
        (gs.territoryLevel == 2 && gs.gold >= ec.expandLv3Cost)) {
        pushChip(2, COLOR_GOLD, TR("영토 확장", "Expand"));
    }
    if (gs.campaignStage >= 4) {
        pushChip(3, GetSemanticGoodColor(), TR("구역 완료", "Next Sector"));
    }
    return out;
}

static std::vector<ToastEntry> CollectActiveToasts(const GameState& gs, const UIState& ui) {
    std::vector<ToastEntry> toasts;
    if (ui.commandMode) {
        toasts.push_back(ToastEntry{
            4,
            TR("부대 지휘 모드", "Command Mode"),
            TR("좌드래그 선택 · 우클릭 이동/공격 · ESC 해제", "L-Drag select · R-Click move/attack · ESC exit"),
            COLOR_SELECT, false
        });
    }
    if (gs.bannerTimer > 0.0f && !gs.bannerMsg.empty()) {
        toasts.push_back(ToastEntry{ 1, TR("알림", "Notice"), gs.bannerMsg, gs.bannerColor, true });
    }
    if (gs.taxNotifyTimer > 0.0f) {
        std::string tMsg = (GetLanguage() == LANG_KO)
            ? ("일일 세금 정산: +" + std::to_string(gs.lastCollectedTax) + "g")
            : ("Daily Tax Collected: +" + std::to_string(gs.lastCollectedTax) + "g");
        toasts.push_back(ToastEntry{ 2, TR("세금 정산", "Tax"), tMsg, COLOR_SURPLUS, true });
    }
    if (gs.deceasedNotifyTimer > 0.0f) {
        std::string dMsg = (GetLanguage() == LANG_KO)
            ? (gs.lastDeceasedName + " 사망")
            : (gs.lastDeceasedName + " perished");
        toasts.push_back(ToastEntry{ 3, TR("비보", "Casualty"), dMsg, COLOR_HEALTH, true });
    }
    return toasts;
}

static Rectangle GetToastRect(int idx, int total, bool showBuildMenu) {
    (void)total;
    float baseBottom = showBuildMenu
        ? fminf((float)(GetMinimapY() - 8), (float)(GetMenuY() - 10))
        : (float)(GetMinimapY() - 8);
    float w = 360.0f;
    float h = 60.0f;
    float y = baseBottom - (idx + 1) * h - idx * 8.0f;
    return Rectangle{ (float)GetUiW() - w - 14.0f, y, w, h };
}

// ============================================================================
// SHARED SETTINGS MODAL (LANGUAGE · DISPLAY MODE · RESOLUTION · UI SCALE · AUDIO)
// ============================================================================
static Rectangle GetSettingsModalRect() {
    float mw = 620.0f, mh = 668.0f;
    return Rectangle{ ((float)GetUiW() - mw) * 0.5f, ((float)GetUiH() - mh) * 0.5f, mw, mh };
}

static void ApplySliderAtMouse(UIState& ui, int sliderIdx, float mouseX) {
    Rectangle mr = GetSettingsModalRect();
    float trackX = mr.x + 144.0f;
    float trackW = 382.0f;
    float t = fmaxf(0.0f, fminf(1.0f, (mouseX - trackX) / trackW));
    int pct = (int)roundf(t * 20.0f) * 5;
    if (sliderIdx == 0) { ui.draftSettings.masterVol = pct; ui.settings.masterVol = pct; }
    else if (sliderIdx == 1) { ui.draftSettings.bgmVol = pct; ui.settings.bgmVol = pct; }
    else if (sliderIdx == 2) { ui.draftSettings.sfxVol = pct; ui.settings.sfxVol = pct; }
    if (pct > 0 && ui.settings.muted && sliderIdx == 0) {
        ui.draftSettings.muted = false;
        ui.settings.muted = false;
    }
    ApplyAudioSettings(ui.settings);
}

void UpdateSettingsModalDrag(UIState& ui, Vector2 mousePos) {
    if (!ui.showSettingsModal) {
        ui.draggingAudioSlider = -1;
        return;
    }
    if (ui.draggingAudioSlider >= 0) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            ApplySliderAtMouse(ui, ui.draggingAudioSlider, mousePos.x);
        } else {
            int doneIdx = ui.draggingAudioSlider;
            ui.draggingAudioSlider = -1;
            SaveUserSettings(ui.settings);
            if (doneIdx == 0 || doneIdx == 2) PlayUiSfx(SFX_GOLD, 0.75f);
        }
    }
}

static bool HandleSettingsModalClick(UIState& ui, Vector2 mousePos) {
    if (!ui.showSettingsModal) return false;
    Rectangle mr = GetSettingsModalRect();
    if (!CheckCollisionPointRec(mousePos, mr)) {
        ui.showSettingsModal = false;
        ui.draggingAudioSlider = -1;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }

    // Section 1: Language (instant live preview + immediate save)
    Rectangle rKo = { mr.x + 24.0f,  mr.y + 80.0f, 280.0f, 36.0f };
    Rectangle rEn = { mr.x + 316.0f, mr.y + 80.0f, 280.0f, 36.0f };
    if (CheckCollisionPointRec(mousePos, rKo)) {
        ui.draftSettings.language = 0;
        ui.settings.language = 0;
        SetLanguage(LANG_KO);
        SaveUserSettings(ui.settings);
        ui.settingsStatusMsg = "언어가 한국어로 적용되었습니다.";
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, rEn)) {
        ui.draftSettings.language = 1;
        ui.settings.language = 1;
        SetLanguage(LANG_EN);
        SaveUserSettings(ui.settings);
        ui.settingsStatusMsg = "Language switched to English.";
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }

    // Section 2: Display Mode (Windowed / Borderless Fullscreen)
    Rectangle rWin  = { mr.x + 24.0f,  mr.y + 150.0f, 280.0f, 34.0f };
    Rectangle rFull = { mr.x + 316.0f, mr.y + 150.0f, 280.0f, 34.0f };
    if (CheckCollisionPointRec(mousePos, rWin)) {
        ui.draftSettings.fullscreen = false;
        ui.settingsStatusMsg.clear();
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, rFull)) {
        ui.draftSettings.fullscreen = true;
        ui.settingsStatusMsg = TR("전체 화면은 현재 모니터 해상도에 맞춰 자동 적용됩니다.",
                                  "Borderless Fullscreen matches your monitor's native resolution.");
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }

    // Section 3: Resolution Presets (3 x 2 grid)
    for (int i = 0; i < 6; ++i) {
        int col = i % 3;
        int row = i / 3;
        Rectangle rr = { mr.x + 24.0f + col * 193.0f, mr.y + 218.0f + row * 48.0f, 185.0f, 42.0f };
        if (CheckCollisionPointRec(mousePos, rr)) {
            ui.draftSettings.resIndex = i;
            ui.draftSettings.fullscreen = false;
            ui.settingsStatusMsg.clear();
            PlayUiSfx(SFX_UI_CLICK);
            return true;
        }
    }

    // Section 3.5: UI Scale (Instant Live Preview + Immediate Save)
    for (int k = 0; k < 5; ++k) {
        Rectangle sr = { mr.x + 24.0f + k * 116.0f, mr.y + 344.0f, 108.0f, 30.0f };
        if (CheckCollisionPointRec(mousePos, sr)) {
            ui.draftSettings.uiScaleMode = k;
            ui.settings.uiScaleMode = k;
            ApplyUiScaleSettings(ui.settings);
            SaveUserSettings(ui.settings);
            ui.settingsStatusMsg = TR("UI 크기가 즉시 적용되었습니다.", "UI scale applied immediately.");
            PlayUiSfx(SFX_UI_CLICK);
            return true;
        }
    }

    // Section 4: Audio BGM Mode Cycle + Mute Toggle + 3 Volume Sliders (Master / BGM / SFX)
    Rectangle rBgmMode = { mr.x + mr.width - 284.0f, mr.y + 394.0f, 150.0f, 24.0f };
    if (CheckCollisionPointRec(mousePos, rBgmMode)) {
        CycleBgmMode();
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }
    Rectangle rMute = { mr.x + mr.width - 124.0f, mr.y + 394.0f, 100.0f, 24.0f };
    if (CheckCollisionPointRec(mousePos, rMute)) {
        ui.draftSettings.muted = !ui.draftSettings.muted;
        ui.settings.muted = ui.draftSettings.muted;
        ApplyAudioSettings(ui.settings);
        SaveUserSettings(ui.settings);
        if (!ui.settings.muted) PlayUiSfx(SFX_UI_CLICK);
        return true;
    }
    for (int s = 0; s < 3; ++s) {
        Rectangle hitR = { mr.x + 136.0f, mr.y + 426.0f + s * 32.0f, 398.0f, 24.0f };
        if (CheckCollisionPointRec(mousePos, hitR)) {
            ui.draggingAudioSlider = s;
            ApplySliderAtMouse(ui, s, mousePos.x);
            return true;
        }
    }

    // Section 4.5: Colorblind Accessibility & External Mods Reload
    Rectangle rCb = { mr.x + 24.0f, mr.y + 556.0f, 280.0f, 30.0f };
    if (CheckCollisionPointRec(mousePos, rCb)) {
        ui.draftSettings.colorblindMode = (ui.draftSettings.colorblindMode == 0) ? 1 : 0;
        ui.settings.colorblindMode = ui.draftSettings.colorblindMode;
        ApplyColorblindSettings(ui.settings);
        SaveUserSettings(ui.settings);
        ui.settingsStatusMsg = (ui.settings.colorblindMode != 0)
            ? TR("색약 고대비 팔레트(파랑·주황)가 적용되었습니다.", "High-contrast Colorblind Palette (Blue/Orange) enabled.")
            : TR("기본 색상 팔레트로 복원되었습니다.", "Restored default color palette.");
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }
    Rectangle rMod = { mr.x + 316.0f, mr.y + 556.0f, 280.0f, 30.0f };
    if (CheckCollisionPointRec(mousePos, rMod)) {
        std::string rErr;
        if (LoadGameConfigWithMods("data", "mods", &rErr)) {
            ReloadGameAssets();
            ReloadAudioSystem();
            int mc = GetActiveModCount();
            ui.settingsStatusMsg = (GetLanguage() == LANG_KO)
                ? ("데이터·모드 재로드 완료 (활성 모드 " + std::to_string(mc) + "개)")
                : ("Reloaded data & mods (" + std::to_string(mc) + " active mods)");
            PlayUiSfx(SFX_GOLD, 0.78f);
        } else {
            ui.settingsStatusMsg = std::string(TR("재로드 오류: ", "Reload Error: ")) + rErr;
            PlayUiSfx(SFX_UI_CLICK, 0.7f);
        }
        return true;
    }

    // Footer: Apply & Save / Close
    Rectangle rApply = { mr.x + 24.0f,  mr.y + mr.height - 54.0f, 386.0f, 38.0f };
    Rectangle rClose = { mr.x + 422.0f, mr.y + mr.height - 54.0f, 174.0f, 38.0f };
    if (CheckCollisionPointRec(mousePos, rApply)) {
        ui.settings = ui.draftSettings;
        ui.pendingApplySettings = true;
        SetLanguage(ui.settings.language == 1 ? LANG_EN : LANG_KO);
        ApplyUiScaleSettings(ui.settings);
        ApplyColorblindSettings(ui.settings);
        ApplyAudioSettings(ui.settings);
        SaveUserSettings(ui.settings);
        ui.settingsStatusMsg = TR("설정이 적용 및 저장되었습니다. (settings.cfg)",
                                  "Settings applied and saved (settings.cfg).");
        PlayUiSfx(SFX_GOLD, 0.85f);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, rClose)) {
        ui.showSettingsModal = false;
        ui.draggingAudioSlider = -1;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }
    return true;
}

static void DrawSettingsModal(const UIState& ui, Vector2 mousePos) {
    if (!ui.showSettingsModal) return;
    int uw = GetUiW();
    int uh = GetUiH();
    int vw = GetViewW();
    int vh = GetViewH();
    DrawRectangle(0, 0, uw, uh, Color{ 8, 10, 12, 186 });

    Rectangle mr = GetSettingsModalRect();
    DrawRectangleRounded(mr, 0.04f, 6, COLOR_PANEL);
    DrawRectangleRoundedLinesEx(mr, 0.04f, 6, 1.0f, COL_HAIRLINE_HOV);
    DrawRectangle((int)mr.x + 24, (int)mr.y, (int)mr.width - 48, 2, COLOR_GOLD);

    // Header + Live Current Summary
    DrawTextBold(TR("설정", "Settings"), mr.x + 24.0f, mr.y + 14.0f, 20.0f, COLOR_TEXT_LIGHT);
    std::string curSummary = std::string((GetLanguage() == LANG_KO) ? "한국어" : "English") + " · " +
                             std::to_string(vw) + "×" + std::to_string(vh) + " · UI " +
                             std::to_string((int)roundf(GetUiScale() * 100.0f)) + "%";
    DrawTextRight(curSummary.c_str(), mr.x + mr.width - 24.0f, mr.y + 19.0f, 13.0f, COLOR_GOLD);
    DrawDivider(mr.x + 22.0f, mr.y + 46.0f, mr.width - 44.0f);

    // 1. Language Section
    DrawTextUI(TR("언어 설정 (즉시 적용)", "Language (Instant)"), mr.x + 24.0f, mr.y + 56.0f, 13.0f, COLOR_TEXT_MUTED);
    Rectangle rKo = { mr.x + 24.0f,  mr.y + 80.0f, 280.0f, 36.0f };
    Rectangle rEn = { mr.x + 316.0f, mr.y + 80.0f, 280.0f, 36.0f };
    DrawFlatButton(rKo, "한국어 (Korean)", CheckCollisionPointRec(mousePos, rKo), GetLanguage() == LANG_KO, false, false, 14.0f, COLOR_GOLD);
    DrawFlatButton(rEn, "English (영어)",  CheckCollisionPointRec(mousePos, rEn), GetLanguage() == LANG_EN, false, false, 14.0f, COLOR_GOLD);

    // 2. Display Mode Section
    DrawTextUI(TR("화면 모드", "Display Mode"), mr.x + 24.0f, mr.y + 126.0f, 13.0f, COLOR_TEXT_MUTED);
    Rectangle rWin  = { mr.x + 24.0f,  mr.y + 150.0f, 280.0f, 34.0f };
    Rectangle rFull = { mr.x + 316.0f, mr.y + 150.0f, 280.0f, 34.0f };
    DrawFlatButton(rWin,  TR("창 모드", "Windowed"), CheckCollisionPointRec(mousePos, rWin), !ui.draftSettings.fullscreen, false, false, 13.5f);
    DrawFlatButton(rFull, TR("전체 화면 (테두리 없음)", "Borderless Fullscreen"), CheckCollisionPointRec(mousePos, rFull), ui.draftSettings.fullscreen, false, false, 13.5f);

    // 3. Resolution Preset Section (3 x 2 Grid)
    DrawTextUI(TR("해상도 설정", "Resolution"), mr.x + 24.0f, mr.y + 194.0f, 13.0f, COLOR_TEXT_MUTED);
    int mon = IsWindowReady() ? GetCurrentMonitor() : 0;
    int monW = IsWindowReady() ? GetMonitorWidth(mon) : 1920;
    int monH = IsWindowReady() ? GetMonitorHeight(mon) : 1080;
    std::string monStr = std::string(TR("모니터 ", "Monitor ")) + std::to_string(monW) + "×" + std::to_string(monH);
    DrawTextRight(monStr.c_str(), mr.x + mr.width - 24.0f, mr.y + 194.0f, 12.5f, COLOR_TEXT_MUTED);

    for (int i = 0; i < 6; ++i) {
        int col = i % 3;
        int row = i / 3;
        int pw = 0, ph = 0;
        const char* pTag = "";
        GetResolutionPreset(i, pw, ph, pTag);
        Rectangle rr = { mr.x + 24.0f + col * 193.0f, mr.y + 218.0f + row * 48.0f, 185.0f, 42.0f };
        bool sel = (!ui.draftSettings.fullscreen && ui.draftSettings.resIndex == i);
        bool hov = CheckCollisionPointRec(mousePos, rr);
        DrawRectangleRounded(rr, 0.14f, 5, sel ? COLOR_CARD_ACTIVE : (hov ? COLOR_CARD_HOVER : COLOR_CARD));
        DrawRectangleRoundedLinesEx(rr, 0.14f, 5, 1.0f, sel ? Color{ 214, 184, 122, 160 } : (hov ? COL_HAIRLINE_HOV : COL_HAIRLINE));
        if (sel) DrawRectangle((int)rr.x + 10, (int)(rr.y + rr.height - 2.0f), (int)rr.width - 20, 2, COLOR_GOLD);

        std::string dimStr = std::to_string(pw) + " × " + std::to_string(ph);
        DrawTextBold(dimStr.c_str(), rr.x + 12.0f, rr.y + 5.0f, 13.5f, sel ? COLOR_GOLD : COLOR_TEXT_LIGHT);
        DrawTextUI(pTag, rr.x + 12.0f, rr.y + 23.0f, 11.5f, COLOR_TEXT_MUTED);
    }

    // 3.5. UI Scale Section (Auto / 100% / 115% / 125% / 140% — Instant)
    DrawTextUI(TR("UI 크기 (즉시 적용 · 고해상도 자동 확대)", "UI Scale (Instant · Auto HiDPI)"),
               mr.x + 24.0f, mr.y + 322.0f, 13.0f, COLOR_TEXT_MUTED);
    std::string effScaleStr = std::string(TR("적용 배율 ", "Active ")) + std::to_string((int)roundf(GetUiScale() * 100.0f)) + "%";
    DrawTextRight(effScaleStr.c_str(), mr.x + mr.width - 24.0f, mr.y + 322.0f, 12.5f, COLOR_GOLD);
    const char* scaleLbls[5] = { TR("자동", "Auto"), "100%", "115%", "125%", "140%" };
    for (int k = 0; k < 5; ++k) {
        Rectangle sr = { mr.x + 24.0f + k * 116.0f, mr.y + 344.0f, 108.0f, 30.0f };
        DrawFlatButton(sr, scaleLbls[k], CheckCollisionPointRec(mousePos, sr),
                       ui.draftSettings.uiScaleMode == k, false, false, 13.0f, COLOR_GOLD);
    }

    // 4. Audio Section (Adaptive BGM & 2D Spatial SFX Sliders + BGM Track Mode + Mute Toggle)
    DrawDivider(mr.x + 22.0f, mr.y + 384.0f, mr.width - 44.0f);
    DrawTextUI(TR("오디오 설정 (DONG AH RI 3 · SFX)", "Audio (DONG AH RI 3 · Spatial SFX)"),
               mr.x + 24.0f, mr.y + 396.0f, 13.0f, COLOR_TEXT_MUTED);
    static const char* kBgmModeKo[BGM_MODE_COUNT] = {
        "음악: 자동 적응", "음악: 원곡 편곡", "음악: 평시 마을", "음악: 겨울·야간", "음악: 전투·침공"
    };
    static const char* kBgmModeEn[BGM_MODE_COUNT] = {
        "BGM: Auto", "BGM: Arranged", "BGM: Village", "BGM: Night", "BGM: Battle"
    };
    int bm = (int)GetBgmMode();
    if (bm < 0 || bm >= BGM_MODE_COUNT) bm = 0;
    Rectangle rBgmMode = { mr.x + mr.width - 284.0f, mr.y + 394.0f, 150.0f, 24.0f };
    DrawFlatButton(rBgmMode, (GetLanguage() == LANG_KO) ? kBgmModeKo[bm] : kBgmModeEn[bm],
                   CheckCollisionPointRec(mousePos, rBgmMode), bm != BGM_MODE_AUTO, false, false, 12.0f, COLOR_SURPLUS);
    Rectangle rMute = { mr.x + mr.width - 124.0f, mr.y + 394.0f, 100.0f, 24.0f };
    DrawFlatButton(rMute, ui.draftSettings.muted ? TR("음소거 해제", "Unmute") : TR("전체 음소거", "Mute All"),
                   CheckCollisionPointRec(mousePos, rMute), ui.draftSettings.muted, ui.draftSettings.muted, false, 12.0f);

    const char* volLabels[3] = {
        TR("마스터 음량", "Master"),
        TR("배경음악", "BGM"),
        TR("효과음", "SFX")
    };
    const int volVals[3] = { ui.draftSettings.masterVol, ui.draftSettings.bgmVol, ui.draftSettings.sfxVol };
    const Color volCols[3] = { COLOR_GOLD, COLOR_SURPLUS, COLOR_WARMTH };
    float trackX = mr.x + 144.0f;
    float trackW = 382.0f;
    for (int s = 0; s < 3; ++s) {
        float ry = mr.y + 428.0f + s * 32.0f;
        DrawTextUI(volLabels[s], mr.x + 24.0f, ry + 1.0f, 13.5f, ui.draftSettings.muted ? COLOR_TEXT_MUTED : COLOR_TEXT_LIGHT);
        Rectangle trackR = { trackX, ry + 7.0f, trackW, 7.0f };
        float ratio = (float)volVals[s] / 100.0f;
        Color barCol = ui.draftSettings.muted ? Color{ 90, 94, 100, 180 } : volCols[s];
        DrawThinBar(trackR, ratio, barCol);
        float knobX = trackX + trackW * ratio;
        bool hovK = CheckCollisionPointRec(mousePos, Rectangle{ trackX - 8.0f, ry - 3.0f, trackW + 16.0f, 24.0f });
        DrawCircle((int)knobX, (int)(ry + 10.0f), (ui.draggingAudioSlider == s || hovK) ? 7.5f : 6.0f,
                   ui.draftSettings.muted ? COLOR_TEXT_MUTED : COLOR_TEXT_LIGHT);
        DrawCircle((int)knobX, (int)(ry + 10.0f), 3.2f, barCol);
        std::string pctStr = std::to_string(volVals[s]) + "%";
        DrawTextRight(pctStr.c_str(), mr.x + mr.width - 24.0f, ry + 1.0f, 13.0f, barCol, true);
    }

    DrawDivider(mr.x + 22.0f, mr.y + 524.0f, mr.width - 44.0f);
    // 4.5. Colorblind High-Contrast Palette & External mods/ Loader
    DrawTextUI(TR("접근성 · 외부 모드 (mods/ 오버라이드)", "Accessibility · External Mods (mods/)"),
               mr.x + 24.0f, mr.y + 534.0f, 13.0f, COLOR_TEXT_MUTED);
    int activeMods = GetActiveModCount();
    std::string modCntStr = (GetLanguage() == LANG_KO)
        ? ("활성 모드 " + std::to_string(activeMods) + "개")
        : (std::to_string(activeMods) + " Active Mods");
    DrawTextRight(modCntStr.c_str(), mr.x + mr.width - 24.0f, mr.y + 534.0f, 12.5f,
                  activeMods > 0 ? GetSemanticGoodColor() : COLOR_TEXT_MUTED, activeMods > 0);
    Rectangle rCb  = { mr.x + 24.0f,  mr.y + 556.0f, 280.0f, 30.0f };
    Rectangle rMod = { mr.x + 316.0f, mr.y + 556.0f, 280.0f, 30.0f };
    bool cbOn = (ui.draftSettings.colorblindMode != 0);
    DrawFlatButton(rCb,
                   cbOn ? TR("색약 고대비: ON (파랑·주황)", "Colorblind Mode: ON (Blue/Orange)")
                        : TR("색약 고대비: OFF (기본)", "Colorblind Mode: OFF (Default)"),
                   CheckCollisionPointRec(mousePos, rCb), cbOn, false, false, 12.5f, GetSemanticGoodColor());
    DrawFlatButton(rMod, TR("모드·데이터 재로드 [F10]", "Reload Mods & Data [F10]"),
                   CheckCollisionPointRec(mousePos, rMod), false, false, false, 12.5f, COLOR_GOLD);

    bool hasPending = (ui.draftSettings.resIndex != ui.settings.resIndex ||
                       ui.draftSettings.fullscreen != ui.settings.fullscreen);
    if (!ui.settingsStatusMsg.empty()) {
        DrawTextUI(ui.settingsStatusMsg.c_str(), mr.x + 24.0f, mr.y + 594.0f, 12.5f, GetSemanticGoodColor());
    } else if (hasPending) {
        DrawTextUI(TR("변경된 해상도/화면 모드를 반영하려면 [적용 및 저장]을 누르세요.",
                      "Click [Apply & Save] to apply the selected display settings."),
                   mr.x + 24.0f, mr.y + 594.0f, 12.5f, COLOR_GOLD);
    } else {
        DrawTextUI(TR("설정은 settings.cfg 저장 · mods/<폴더>에 JSON/에셋 오버라이드 지원",
                      "Saved to settings.cfg · Drop JSON/asset overrides in mods/<folder>"),
                   mr.x + 24.0f, mr.y + 594.0f, 12.0f, COLOR_TEXT_MUTED);
    }

    Rectangle rApply = { mr.x + 24.0f,  mr.y + mr.height - 54.0f, 386.0f, 38.0f };
    Rectangle rClose = { mr.x + 422.0f, mr.y + mr.height - 54.0f, 174.0f, 38.0f };
    DrawFlatButton(rApply,
                   hasPending ? TR("적용 및 저장 *", "Apply & Save *") : TR("적용 및 저장", "Apply & Save"),
                   CheckCollisionPointRec(mousePos, rApply), true, false, false, 14.5f, COLOR_GOLD);
    DrawFlatButton(rClose, TR("닫기", "Close"), CheckCollisionPointRec(mousePos, rClose), false, false, false, 14.0f);
}

// ============================================================================
// M5-4: MULTI-SLOT SAVE / LOAD & 3-SLOT ROLLING AUTOSAVE MANAGER MODAL (T-33)
// ============================================================================
static Rectangle GetSaveSlotsModalRect() {
    float mw = 684.0f, mh = 552.0f;
    return Rectangle{ ((float)GetUiW() - mw) * 0.5f, ((float)GetUiH() - mh) * 0.5f, mw, mh };
}

void OpenSaveSlotsModal(UIState& ui, bool saveMode) {
    ui.saveModalSaveMode = saveMode;
    ui.pendingDeleteSlot = -1;
    ui.cachedSaveSlots = ListAllSaveSlots();
    ui.saveModalStatusMsg.clear();
    ui.showSaveModal = true;
    PlayUiSfx(SFX_UI_PANEL);
}

static const char* GetSaveSlotTitle(int slotId) {
    switch (slotId) {
        case 0: return TR("빠른 저장 · F5", "Quick Save · F5");
        case 1: return TR("수동 슬롯 1", "Manual Slot 1");
        case 2: return TR("수동 슬롯 2", "Manual Slot 2");
        case 3: return TR("수동 슬롯 3", "Manual Slot 3");
        case 4: return TR("자동 저장 1 (최신)", "AutoSave 1 (Newest)");
        case 5: return TR("자동 저장 2", "AutoSave 2");
        case 6: return TR("자동 저장 3", "AutoSave 3");
        default: return TR("슬롯", "Slot");
    }
}

static bool HandleSaveSlotsModalClick(GameState& gs, UIState& ui, Vector2 mousePos) {
    if (!ui.showSaveModal) return false;
    Rectangle mr = GetSaveSlotsModalRect();
    if (!CheckCollisionPointRec(mousePos, mr)) {
        ui.showSaveModal = false;
        ui.pendingDeleteSlot = -1;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }

    if ((int)ui.cachedSaveSlots.size() < SAVE_SLOT_COUNT) {
        ui.cachedSaveSlots = ListAllSaveSlots();
    }

    bool inGameIronman = (ui.screen == SCREEN_PLAYING && gs.ruleset.ironman);
    for (int i = 0; i < SAVE_SLOT_COUNT; ++i) {
        const SaveSlotInfo& s = ui.cachedSaveSlots[(size_t)i];
        float ry = mr.y + 58.0f + i * 60.0f;
        Rectangle rSave = { mr.x + mr.width - 236.0f, ry + 11.0f, 68.0f, 32.0f };
        Rectangle rLoad = { mr.x + mr.width - 162.0f, ry + 11.0f, 80.0f, 32.0f };
        Rectangle rDel  = { mr.x + mr.width - 76.0f,  ry + 11.0f, 54.0f, 32.0f };

        if (ui.saveModalSaveMode && !s.isAuto && CheckCollisionPointRec(mousePos, rSave)) {
            ui.pendingDeleteSlot = -1;
            if (inGameIronman) {
                ui.saveModalStatusMsg = TR("철인 모드에서는 매일 자동저장만 사용됩니다.",
                                           "Ironman Mode uses daily AutoSave only.");
                PlayUiSfx(SFX_UI_CLICK, 0.7f);
                return true;
            }
            if (SaveGameToSlot(gs, i)) {
                ui.hasSaveFile = true;
                ui.cachedSaveSlots = ListAllSaveSlots();
                ui.saveModalStatusMsg = std::string(GetSaveSlotTitle(i)) + TR("에 저장했습니다.", " saved successfully.");
                PlayUiSfx(SFX_GOLD, 0.82f);
            } else {
                ui.saveModalStatusMsg = TR("저장에 실패했습니다!", "Failed to save slot!");
                PlayUiSfx(SFX_UI_CLICK, 0.7f);
            }
            return true;
        }
        if (s.exists && CheckCollisionPointRec(mousePos, rLoad)) {
            ui.pendingDeleteSlot = -1;
            if (inGameIronman) {
                ui.saveModalStatusMsg = TR("철인 모드에서는 수동 불러오기가 잠겨 있습니다.",
                                           "Ironman Mode locks manual loading in-session.");
                PlayUiSfx(SFX_UI_CLICK, 0.7f);
                return true;
            }
            if (LoadGame(gs, s.path)) {
                ui.screen = SCREEN_PLAYING;
                ResetSessionTransientUI(ui);
                ui.showPauseMenu = false;
                ui.showSaveModal = false;
                ui.isTimePaused = false;
                ResetTutorialForNewGame(ui, false);
                PlayUiSfx(SFX_UI_PANEL, 0.9f);
                ShowBanner(gs, std::string(GetSaveSlotTitle(i)) + TR(" 불러오기 완료", " loaded."), COLOR_GOLD, 3.0f);
            } else {
                ui.saveModalStatusMsg = TR("손상되었거나 읽을 수 없는 세이브 파일입니다.", "Could not load this save file.");
            }
            return true;
        }
        if (s.exists && CheckCollisionPointRec(mousePos, rDel)) {
            if (ui.pendingDeleteSlot == i) {
                DeleteSaveSlot(i);
                ui.pendingDeleteSlot = -1;
                ui.cachedSaveSlots = ListAllSaveSlots();
                ui.hasSaveFile = HasAnySaveSlot();
                ui.saveModalStatusMsg = std::string(GetSaveSlotTitle(i)) + TR("을(를) 삭제했습니다.", " deleted.");
                PlayUiSfx(SFX_DEMOLISH, 0.65f);
            } else {
                ui.pendingDeleteSlot = i;
                ui.saveModalStatusMsg = std::string(GetSaveSlotTitle(i)) + TR(" 삭제 확인: 한 번 더 클릭하세요.", " — Click again to confirm delete.");
                PlayUiSfx(SFX_UI_CLICK, 0.8f);
            }
            return true;
        }
    }

    Rectangle rRef   = { mr.x + mr.width - 242.0f, mr.y + mr.height - 52.0f, 104.0f, 34.0f };
    Rectangle rClose = { mr.x + mr.width - 128.0f, mr.y + mr.height - 52.0f, 104.0f, 34.0f };
    if (CheckCollisionPointRec(mousePos, rRef)) {
        ui.pendingDeleteSlot = -1;
        ui.cachedSaveSlots = ListAllSaveSlots();
        ui.hasSaveFile = HasAnySaveSlot();
        ui.saveModalStatusMsg = TR("슬롯 목록을 새로고침했습니다.", "Save slots refreshed.");
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, rClose)) {
        ui.showSaveModal = false;
        ui.pendingDeleteSlot = -1;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }
    ui.pendingDeleteSlot = -1;
    return true;
}

static void DrawSaveSlotsModal(const GameState& gs, const UIState& ui, Vector2 mousePos) {
    if (!ui.showSaveModal) return;
    int uw = GetUiW();
    int uh = GetUiH();
    DrawRectangle(0, 0, uw, uh, Color{ 8, 10, 12, 188 });

    Rectangle mr = GetSaveSlotsModalRect();
    DrawRectangleRounded(mr, 0.04f, 6, COLOR_PANEL);
    DrawRectangleRoundedLinesEx(mr, 0.04f, 6, 1.0f, COL_HAIRLINE_HOV);
    DrawRectangle((int)mr.x + 24, (int)mr.y, (int)mr.width - 48, 2, COLOR_GOLD);

    DrawTextBold(ui.saveModalSaveMode ? TR("저장 / 불러오기 슬롯 관리", "Save & Load Slot Manager")
                                      : TR("저장 슬롯 불러오기", "Load Saved Settlement"),
                 mr.x + 24.0f, mr.y + 14.0f, 19.0f, COLOR_TEXT_LIGHT);
    DrawTextRight(TR("매일 자동저장 3슬롯 순환 · F5 빠른저장", "Daily 3-Slot AutoSave · F5 QuickSave"),
                  mr.x + mr.width - 24.0f, mr.y + 18.0f, 12.0f, COLOR_TEXT_MUTED);
    DrawDivider(mr.x + 22.0f, mr.y + 46.0f, mr.width - 44.0f);

    bool inGameIronman = (ui.screen == SCREEN_PLAYING && gs.ruleset.ironman);
    for (int i = 0; i < SAVE_SLOT_COUNT; ++i) {
        SaveSlotInfo s;
        if (i < (int)ui.cachedSaveSlots.size()) s = ui.cachedSaveSlots[(size_t)i];
        else { s.slotId = i; s.isAuto = (i >= 4); }

        float ry = mr.y + 58.0f + i * 60.0f;
        Rectangle rowR = { mr.x + 22.0f, ry, mr.width - 44.0f, 54.0f };
        Color rowBg = s.exists ? COLOR_CARD : Color{ 19, 21, 25, 220 };
        Color rowBd = (i == 0) ? Color{ 214, 184, 122, 85 }
                    : (s.isAuto ? Color{ 118, 152, 198, 70 } : COL_HAIRLINE);
        DrawRectangleRounded(rowR, 0.12f, 4, rowBg);
        DrawRectangleRoundedLinesEx(rowR, 0.12f, 4, 1.0f, rowBd);

        Color titleCol = (i == 0) ? COLOR_GOLD : (s.isAuto ? COLOR_WARMTH : COLOR_TEXT_LIGHT);
        DrawTextBold(GetSaveSlotTitle(i), rowR.x + 12.0f, ry + 7.0f, 14.0f, titleCol);
        if (s.exists) {
            std::string ts = s.timestampStr;
            if (s.ironman) ts += TR(" · [철인]", " · [IRONMAN]");
            DrawTextUI(ts.c_str(), rowR.x + 168.0f, ry + 8.0f, 12.0f, s.ironman ? GetSemanticBadColor() : COLOR_TEXT_MUTED);
            std::string meta = (GetLanguage() == LANG_KO)
                ? ("Y" + std::to_string(s.year) + " " + GetSeasonName((Season)s.season) + " " + std::to_string(s.day) + "일 · " +
                   std::to_string(s.sector) + "구역 · " + std::to_string(s.gold) + "g · " +
                   std::to_string(s.population) + "명 · 탐색 " + std::to_string(s.exploredPct) + "%")
                : ("Y" + std::to_string(s.year) + " " + GetSeasonName((Season)s.season) + " D" + std::to_string(s.day) + " · Sec " +
                   std::to_string(s.sector) + " · " + std::to_string(s.gold) + "g · Pop " +
                   std::to_string(s.population) + " · Map " + std::to_string(s.exploredPct) + "%");
            DrawTextUI(FitTextToWidth(meta, 400.0f, 12.5f).c_str(), rowR.x + 12.0f, ry + 29.0f, 12.5f, COLOR_TEXT_LIGHT);
        } else {
            DrawTextUI(s.isAuto ? TR("매일 종료 시 자동 백업됩니다.", "Filled automatically at end of each day.")
                                : TR("비어 있는 슬롯", "Empty slot"),
                       rowR.x + 12.0f, ry + 29.0f, 12.5f, COLOR_TEXT_MUTED);
        }

        Rectangle rSave = { mr.x + mr.width - 236.0f, ry + 11.0f, 68.0f, 32.0f };
        Rectangle rLoad = { mr.x + mr.width - 162.0f, ry + 11.0f, 80.0f, 32.0f };
        Rectangle rDel  = { mr.x + mr.width - 76.0f,  ry + 11.0f, 54.0f, 32.0f };
        if (ui.saveModalSaveMode && !s.isAuto) {
            DrawFlatButton(rSave, TR("저장", "Save"), !inGameIronman && CheckCollisionPointRec(mousePos, rSave),
                           false, false, inGameIronman, 12.5f, COLOR_GOLD);
        }
        if (s.exists) {
            DrawFlatButton(rLoad, TR("불러오기", "Load"),
                           !inGameIronman && CheckCollisionPointRec(mousePos, rLoad),
                           false, false, inGameIronman, 12.5f, GetSemanticGoodColor());
            bool confirmDel = (ui.pendingDeleteSlot == i);
            DrawFlatButton(rDel, confirmDel ? TR("확인?", "Sure?") : TR("삭제", "Del"),
                           CheckCollisionPointRec(mousePos, rDel),
                           confirmDel, true, false, 11.5f);
        }
    }

    DrawDivider(mr.x + 22.0f, mr.y + 484.0f, mr.width - 44.0f);
    if (!ui.saveModalStatusMsg.empty()) {
        DrawTextUI(ui.saveModalStatusMsg.c_str(), mr.x + 24.0f, mr.y + 506.0f, 13.0f, GetSemanticGoodColor());
    } else if (inGameIronman) {
        DrawTextUI(TR("철인 모드 활성 중: 수동 불러오기 잠금", "Ironman Active: Manual loading locked"),
                   mr.x + 24.0f, mr.y + 506.0f, 12.5f, GetSemanticBadColor());
    } else {
        DrawTextUI(TR("슬롯 파일 위치: savegame.dat / saves/*.dat", "Files stored in savegame.dat & saves/*.dat"),
                   mr.x + 24.0f, mr.y + 506.0f, 12.0f, COLOR_TEXT_MUTED);
    }
    Rectangle rRef   = { mr.x + mr.width - 242.0f, mr.y + mr.height - 52.0f, 104.0f, 34.0f };
    Rectangle rClose = { mr.x + mr.width - 128.0f, mr.y + mr.height - 52.0f, 104.0f, 34.0f };
    DrawFlatButton(rRef, TR("새로고침", "Refresh"), CheckCollisionPointRec(mousePos, rRef), false, false, false, 13.0f);
    DrawFlatButton(rClose, TR("닫기", "Close"), CheckCollisionPointRec(mousePos, rClose), false, false, false, 13.0f);
}

// ============================================================================
// SMART WORLD INSPECT PICKING (OVERLAP BUILDING PRIORITY & CLICK-CYCLING)
// ============================================================================
static bool IsInteractiveBuildingType(const Building& b) {
    if (b.isRuined && b.type != NONE) return true;
    switch (b.type) {
        case TOWN_HALL:
        case TOWN_SQUARE:
        case PEASANT_HUT:
        case FARMLAND:
        case WOODCUTTER:
        case BLACKSMITH:
        case ADVENTURER_LODGING:
        case TAVERN:
        case WATCHTOWER:
        case WARD_PYLON:
        case MEMORIAL:
        case INFIRMARY:
            return true;
        default:
            return false;
    }
}

static float GetBuildingPickHeight(const Building& b) {
    if (b.isRuined) return 24.0f;
    switch (b.type) {
        case TOWN_HALL:          return 68.0f;
        case WATCHTOWER:         return 62.0f;
        case WARD_PYLON:         return 56.0f;
        case TAVERN:
        case ADVENTURER_LODGING: return 54.0f;
        case BLACKSMITH:
        case WOODCUTTER:
        case PEASANT_HUT:        return (b.level >= 2) ? 56.0f : 48.0f;
        case INFIRMARY:          return 46.0f;
        case MEMORIAL:           return 44.0f;
        case TOWN_SQUARE:        return 26.0f;
        case FARMLAND:           return 24.0f;
        default:                 return 22.0f;
    }
}

static bool IsNpcHiddenInsideHouse(const GameState& gs, const NPC& n) {
    if (!n.isSleeping) return false;
    int gx = ClampGridCoord((int)floorf(n.gridPos.x + 0.5f));
    int gy = ClampGridCoord((int)floorf(n.gridPos.y + 0.5f));
    const Building& hb = gs.grid[gy][gx];
    return (!hb.isRuined && (hb.type == PEASANT_HUT || hb.type == ADVENTURER_LODGING || hb.type == TAVERN));
}

static bool IsTilePanelSelected(const UIState& ui, int tx, int ty) {
    return (ui.selectedTileX == tx && ui.selectedTileY == ty &&
            (ui.activePanel == PANEL_HOUSE || ui.activePanel == PANEL_WORKPLACE ||
             ui.activePanel == PANEL_TOWNHALL || ui.activePanel == PANEL_PLAZA ||
             ui.activePanel == PANEL_TILE));
}

InspectPickResult ResolveInspectPick(const GameState& gs, const UIState& ui,
                                     Vector2 worldMouse, int rawGridX, int rawGridY) {
    InspectPickResult res;

    // 1. Resolve interactive Building / Ruin tile (checks foreground tall roofs/walls first, then exact tile diamond)
    int bldX = -1, bldY = -1;
    int bestDepth = -9999;
    float bestBldDist = 1e9f;
    for (int dy = 0; dy <= 2; ++dy) {
        for (int dx = 0; dx <= 2; ++dx) {
            int cx = rawGridX + dx;
            int cy = rawGridY + dy;
            if (cx < 0 || cx >= GRID_SIZE || cy < 0 || cy >= GRID_SIZE) continue;
            const Building& b = gs.grid[cy][cx];
            if (!IsInteractiveBuildingType(b)) continue;
            if (dx == 0 && dy == 0) continue; // Exact diamond checked below
            if (b.type == FARMLAND || b.type == TOWN_SQUARE || b.isRuined) continue; // Flat tiles: base diamond only
            Vector2 tp = GetIsometricPos((float)cx, (float)cy);
            float halfW = (b.type == TOWN_HALL) ? 38.0f : 30.0f;
            float topY = tp.y - GetBuildingPickHeight(b);
            float botY = tp.y + 8.0f;
            if (fabsf(worldMouse.x - tp.x) <= halfW && worldMouse.y >= topY && worldMouse.y <= botY) {
                int depth = cx + cy;
                float d = GridDist(worldMouse.x, worldMouse.y, tp.x, (topY + botY) * 0.5f);
                if (depth > bestDepth || (depth == bestDepth && d < bestBldDist)) {
                    bestDepth = depth;
                    bestBldDist = d;
                    bldX = cx;
                    bldY = cy;
                }
            }
        }
    }
    if (bldX < 0 && rawGridX >= 0 && rawGridX < GRID_SIZE && rawGridY >= 0 && rawGridY < GRID_SIZE &&
        IsInteractiveBuildingType(gs.grid[rawGridY][rawGridX])) {
        bldX = rawGridX;
        bldY = rawGridY;
    }

    // 2. Check Monsters (tight visible body hitbox; hidden in Fog of War unless Visible == 2 or devMode)
    int hitMonId = -1;
    float bestMonD = 1e9f;
    for (const auto& m : gs.monsters) {
        int mgx = ClampGridCoord((int)floorf(m.gridPos.x + 0.5f));
        int mgy = ClampGridCoord((int)floorf(m.gridPos.y + 0.5f));
        if (gs.fogEnabled && !ui.devMode && !IsTileVisible(gs, mgx, mgy)) continue;
        Vector2 mw = GetIsometricPos(m.gridPos.x, m.gridPos.y);
        float halfW = m.isBoss ? 18.0f : 14.0f;
        float topY = mw.y - (m.isBoss ? 44.0f : 34.0f);
        float botY = mw.y + 6.0f;
        if (fabsf(worldMouse.x - mw.x) <= halfW && worldMouse.y >= topY && worldMouse.y <= botY) {
            float d = GridDist(worldMouse.x, worldMouse.y, mw.x, mw.y - 14.0f);
            if (d < bestMonD) { bestMonD = d; hitMonId = m.id; }
        }
    }

    // 3. Check Dungeons (exact tile or tight body radius; hidden until Explored >= 1 or devMode)
    int hitDngId = -1;
    float bestDngD = 26.0f;
    for (const auto& dng : gs.dungeons) {
        if (gs.fogEnabled && !ui.devMode && !IsTileExplored(gs, dng.x, dng.y)) continue;
        if (dng.x == rawGridX && dng.y == rawGridY) { hitDngId = dng.id; break; }
        Vector2 dw = GetIsometricPos((float)dng.x, (float)dng.y);
        float d = GridDist(worldMouse.x, worldMouse.y, dw.x, dw.y - 10.0f);
        if (d < bestDngD) { bestDngD = d; hitDngId = dng.id; }
    }

    // 4. Check visible outdoor NPCs (skip hidden sleeping indoor NPCs; tight upright character torso hitbox!)
    int hitNpc = -1;
    float bestNpcD = 1e9f;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
        const NPC& n = gs.npcs[i];
        if (IsNpcHiddenInsideHouse(gs, n)) continue;
        Vector2 nw = GetIsometricPos(n.gridPos.x, n.gridPos.y);
        if (fabsf(worldMouse.x - nw.x) <= 11.0f &&
            worldMouse.y >= nw.y - 34.0f && worldMouse.y <= nw.y + 4.0f) {
            float d = GridDist(worldMouse.x, worldMouse.y, nw.x, nw.y - 16.0f);
            if (d < bestNpcD) {
                bestNpcD = d;
                hitNpc = (int)i;
            }
        }
    }

    // 5. Smart Overlap Resolution & Click-Cycling:
    //    - Monsters & Dungeons always easy to inspect when clicked directly
    //    - When BOTH an interactive Building/Ruin AND a visible NPC overlap at the cursor:
    //        * Clicking again while viewing that Building cycles to the NPC!
    //        * Clicking again while viewing that NPC cycles directly to the Building!
    //        * On first click: Ruins & regular Citizens overlapping a Building prioritize the BUILDING first,
    //          while Combat Units (Lord/Adventurer/Militia/Guard) prioritize the Unit first (click 2 -> Building).
    if (hitMonId != -1) {
        res.kind = PICK_MONSTER;
        res.monsterId = hitMonId;
        return res;
    }
    if (hitDngId != -1 && hitNpc == -1) {
        res.kind = PICK_DUNGEON;
        res.dungeonId = hitDngId;
        return res;
    }

    bool hasInteractiveBld = (bldX >= 0 && bldY >= 0);
    if (hasInteractiveBld && hitNpc != -1) {
        const Building& b = gs.grid[bldY][bldX];
        const NPC& n = gs.npcs[hitNpc];
        bool bldAlreadySel = IsTilePanelSelected(ui, bldX, bldY);
        bool npcAlreadySel = (ui.activePanel == PANEL_NPC && ui.selectedNpcIndex == hitNpc);
        bool isCombatUnit = (n.isLord || n.isAdventurer || n.isMilitia || n.isGuard);

        bool pickBuilding = false;
        if (npcAlreadySel) {
            pickBuilding = true;  // Click 2 on same spot: cycle NPC -> Building
        } else if (bldAlreadySel) {
            pickBuilding = false; // Click 2 on same spot: cycle Building -> NPC
        } else {
            // Click 1: Ruins & regular working/walking Citizens yield to the Building underneath!
            pickBuilding = (b.isRuined || !isCombatUnit);
        }

        if (pickBuilding) {
            res.kind = PICK_TILE;
            res.tileX = bldX;
            res.tileY = bldY;
        } else {
            res.kind = PICK_NPC;
            res.npcIndex = hitNpc;
        }
        return res;
    }

    if (hitNpc != -1) {
        res.kind = PICK_NPC;
        res.npcIndex = hitNpc;
        return res;
    }
    if (hitDngId != -1) {
        res.kind = PICK_DUNGEON;
        res.dungeonId = hitDngId;
        return res;
    }
    if (hasInteractiveBld) {
        res.kind = PICK_TILE;
        res.tileX = bldX;
        res.tileY = bldY;
        return res;
    }
    if (rawGridX >= 0 && rawGridX < GRID_SIZE && rawGridY >= 0 && rawGridY < GRID_SIZE) {
        res.kind = PICK_TILE;
        res.tileX = rawGridX;
        res.tileY = rawGridY;
    }
    return res;
}

// ============================================================================
// INTERACTIVE 8-STEP IN-GAME TUTORIAL COACH & 4-TAB ILLUSTRATED GUIDE
// ============================================================================
static const int TUTORIAL_STEP_COUNT = 8;

void ResetTutorialForNewGame(UIState& ui, bool enableCoach) {
    ui.showTutorialPanel = enableCoach;
    ui.tutorialMinimized = false;
    ui.tutorialStep = 0;
    ui.tutorialAutoFollow = true;
    ui.tutorialVisitedWorkplace = false;
    ui.tutorialVisitedEconomy = false;
    ui.tutorialVisitedQuests = false;
    ui.tutorialVisitedMilitary = false;
    ui.tutorialVisitedHouse = false;
    ui.tutorialVisitedPlaza = false;
    ui.tutorialVisitedCampaign = false;
    ui.tutorialVisitedChronicle = false;
}

static bool HasActiveBuildingType(const GameState& gs, BuildingType bt) {
    for (int y = 0; y < GRID_SIZE; ++y)
        for (int x = 0; x < GRID_SIZE; ++x)
            if (gs.grid[y][x].type == bt && !gs.grid[y][x].isRuined) return true;
    return false;
}

static bool FindBuildingTile(const GameState& gs, BuildingType bt, bool wantRuined, int& outX, int& outY) {
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (gs.grid[y][x].type == bt && gs.grid[y][x].isRuined == wantRuined) {
                outX = x; outY = y;
                return true;
            }
        }
    }
    return false;
}

void SyncTutorialState(const GameState& gs, UIState& ui) {
    if (ui.activePanel == PANEL_WORKPLACE) ui.tutorialVisitedWorkplace = true;
    else if (ui.activePanel == PANEL_ECONOMY) ui.tutorialVisitedEconomy = true;
    else if (ui.activePanel == PANEL_QUESTS) ui.tutorialVisitedQuests = true;
    else if (ui.activePanel == PANEL_MILITARY) ui.tutorialVisitedMilitary = true;
    else if (ui.activePanel == PANEL_HOUSE) ui.tutorialVisitedHouse = true;
    else if (ui.activePanel == PANEL_PLAZA) ui.tutorialVisitedPlaza = true;
    else if (ui.activePanel == PANEL_CAMPAIGN) ui.tutorialVisitedCampaign = true;
    else if (ui.activePanel == PANEL_CHRONICLE) ui.tutorialVisitedChronicle = true;

    if (!ui.showTutorialPanel || !ui.tutorialAutoFollow) return;
    if (gs.onboardingStage > 0) {
        int wantStep = gs.onboardingStage - 1;
        if (wantStep > ui.tutorialStep && ui.tutorialStep < 4) {
            ui.tutorialStep = wantStep;
        }
    } else if (ui.tutorialStep == 3 && (gs.lordDeployed || HasMobilizedTroops(gs) || gs.totalMonstersKilled >= 1)) {
        ui.tutorialStep = 4;
    }
}

bool GetActiveTutorialTargetTile(const GameState& gs, const UIState& ui, int& outX, int& outY, const char*& outLabel) {
    if (!ui.showTutorialPanel || ui.screen != SCREEN_PLAYING) return false;
    int tx = -1, ty = -1;
    if (ui.tutorialStep == 0) {
        if (FindBuildingTile(gs, FARMLAND, true, tx, ty)) {
            outX = tx; outY = ty; outLabel = TR("클릭해 복구: 옛 밭", "Click to Restore: Old Farm");
            return true;
        }
        if (FindBuildingTile(gs, WOODCUTTER, true, tx, ty)) {
            outX = tx; outY = ty; outLabel = TR("클릭해 복구: 옛 벌목장", "Click to Restore: Woodcutter");
            return true;
        }
    } else if (ui.tutorialStep == 1) {
        if (FindBuildingTile(gs, BLACKSMITH, true, tx, ty)) {
            outX = tx; outY = ty; outLabel = TR("클릭해 복구: 옛 대장간", "Click to Restore: Blacksmith");
            return true;
        }
        if (FindBuildingTile(gs, BLACKSMITH, false, tx, ty) && !ui.tutorialVisitedWorkplace) {
            outX = tx; outY = ty; outLabel = TR("클릭: 대장간 인원·제작", "Click: Smith Workers & Craft");
            return true;
        }
    } else if (ui.tutorialStep == 2) {
        if (FindBuildingTile(gs, ADVENTURER_LODGING, true, tx, ty)) {
            outX = tx; outY = ty; outLabel = TR("클릭해 복구: 불탄 여관", "Click to Restore: Burned Inn");
            return true;
        }
    } else if (ui.tutorialStep == 3) {
        for (const auto& mon : gs.monsters) {
            int mgx = ClampGridCoord((int)floorf(mon.gridPos.x + 0.5f));
            int mgy = ClampGridCoord((int)floorf(mon.gridPos.y + 0.5f));
            if (gs.fogEnabled && !ui.devMode && !IsTileVisible(gs, mgx, mgy)) continue;
            if (mon.gridPos.x >= 25.0f && mon.gridPos.x <= 33.0f && mon.gridPos.y >= 17.0f && mon.gridPos.y <= 24.0f) {
                outX = (int)roundf(mon.gridPos.x);
                outY = (int)roundf(mon.gridPos.y);
                outLabel = TR("동문 습격대 방어!", "Defend East Gate Raid!");
                return true;
            }
        }
        if (gs.onboardingStage == 4) {
            outX = 29; outY = 20; outLabel = TR("동문 방위 지점", "East Gate Defense");
            return true;
        }
    } else if (ui.tutorialStep == 4 && !ui.tutorialVisitedHouse) {
        if (FindBuildingTile(gs, PEASANT_HUT, false, tx, ty)) {
            outX = tx; outY = ty; outLabel = TR("클릭: 가문 금고·뒤뜰 확인", "Click: Family Vault & Yard");
            return true;
        }
    }
    return false;
}

static Rectangle GetTutorialPanelRect(const UIState& ui) {
    int uw = GetUiW();
    float leftBound = (ui.activePanel != PANEL_NONE)
        ? ((float)UI_PANEL_X + (float)UI_PANEL_W * UI_DRAWER_SCALE + 10.0f)
        : 16.0f;
    float rightBound = (float)GetOutlinerX() - 10.0f;
    float availW = fmaxf(320.0f, rightBound - leftBound);
    float w = ui.tutorialMinimized ? fminf(316.0f, availW) : fminf(494.0f, availW);
    float h = ui.tutorialMinimized ? 36.0f : 206.0f;
    float x = ((float)uw - w) * 0.5f;
    if (x < leftBound) x = leftBound;
    if (x + w > rightBound) x = fmaxf(leftBound, rightBound - w);
    float y = 52.0f;
    if (ui.activeLens != LENS_NONE) y += 34.0f;
    return Rectangle{ x, y, w, h };
}

static void GetTutorialStepData(const GameState& gs, const UIState& ui, int step,
                                const char*& title, const char*& task1, bool& done1,
                                const char*& task2, bool& done2,
                                const char*& desc1, const char*& desc2,
                                const char*& act1Lbl, const char*& act2Lbl) {
    bool hasFarm = HasActiveBuildingType(gs, FARMLAND);
    bool hasWood = HasActiveBuildingType(gs, WOODCUTTER);
    bool hasSmith = HasActiveBuildingType(gs, BLACKSMITH);
    bool hasInn = HasActiveBuildingType(gs, ADVENTURER_LODGING);
    bool hasQuest = !gs.quests.empty();
    bool hasDefense = gs.lordDeployed || HasMobilizedTroops(gs) || gs.totalMonstersKilled >= 1;
    int hutCnt = 0;
    for (int y = 0; y < GRID_SIZE; ++y)
        for (int x = 0; x < GRID_SIZE; ++x)
            if (gs.grid[y][x].type == PEASANT_HUT && !gs.grid[y][x].isRuined) hutCnt++;
    bool clearedAnyDungeon = (gs.dungeonsClearedTotal > 0);
    for (const auto& d : gs.dungeons) if (d.cleared) clearedAnyDungeon = true;

    switch (step) {
        case 0:
            title = TR("1/8 · 카메라·시간 & 고향 폐허 복구", "1/8 · Camera, Time & Restore Ruins");
            task1 = TR("옛 밭(18,22) 좌클릭 → [폐허 복구 50g]로 식량 재개", "Click Old Farm (18,22) → [Restore 50g] for Food");
            done1 = hasFarm;
            task2 = TR("옛 벌목장(18,19) 좌클릭 → [폐허 복구 75g]로 겨울 땔감 확보", "Click Woodcutter (18,19) → [Restore 75g] for Firewood");
            done2 = hasWood;
            desc1 = TR("WASD/휠드래그로 시점을 이동하고 Space(일시정지) 중에도 지시할 수 있습니다.", "Pan with WASD/Mid-Drag; you can build & inspect while paused (Space).");
            desc2 = TR("어두운 폐허를 좌클릭하면 50% 할인가로 복구되며 완료 시 식량+40·땔감+30을 받습니다.", "Click dark ruins to restore at 50% cost. Reward: +40 Food & +30 Firewood.");
            act1Lbl = TR("폐허 위치 보기", "Focus Ruin");
            act2Lbl = TR("건설 창 [B]", "Build [B]");
            break;
        case 1:
            title = TR("2/8 · 대장간 재건 & 작업장 인원 배정", "2/8 · Blacksmith & Worker Caps");
            task1 = TR("옛 대장간(22,18) 복구해 무기·갑옷 제작 & 장비 수리 가동", "Restore Old Blacksmith (22,18) for gear & repairs");
            done1 = hasSmith;
            task2 = TR("작업장(밭·벌목장·대장간) 클릭해 담당 가문·인원 상한(0~6) 확인", "Click any workplace to check Family assignment & worker cap (0-6)");
            done2 = ui.tutorialVisitedWorkplace;
            desc1 = TR("대장간은 모험가·징집병 장비 제작과 마모 수리로 안정적인 서비스 수입을 올립니다.", "Blacksmiths craft weapons/armor and earn steady repair fees from heroes.");
            desc2 = TR("작업장마다 인원 상한을 나눠 두면 주민들이 한곳에 몰리지 않고 균형 있게 일합니다.", "Setting worker caps spreads villagers evenly across food, wood & smithing.");
            act1Lbl = TR("대장간 보기", "Focus Smith");
            act2Lbl = TR("경제/근무표 [Tab]", "Roster [Tab]");
            break;
        case 2:
            title = TR("3/8 · 모험가 여관 복구 & 길드 의뢰·파티", "3/8 · Inn, Adventurers & Guild Quests");
            task1 = TR("불탄 모험가 여관(18,21) 복구 → 4직업 모험가 방문 시작", "Restore Burned Inn (18,21) → 4-class Adventurers arrive");
            done1 = hasInn;
            task2 = TR("[Q] 의뢰소에서 현상금 의뢰 등록 또는 파티·길드 등급 탭 확인", "Open [Q] Quests to post a bounty or inspect Parties & Guild Rank");
            done2 = hasQuest || ui.tutorialVisitedQuests;
            desc1 = TR("여관이 열리면 전사·궁수·마법사·성직자 모험가가 찾아와 숙박비(20g)와 장비비를 냅니다.", "Warrior/Archer/Mage/Cleric heroes pay lodging (20g) & buy/enhance gear.");
            desc2 = TR("4인 파티가 결성되면 황금 시너지(+20% 공/-15% 피격)로 던전 원정을 보낼 수 있습니다.", "4-member parties unlock Golden Synergy (+20% ATK/-15% DMG) for dungeon raids.");
            act1Lbl = TR("여관 위치 보기", "Focus Inn");
            act2Lbl = TR("의뢰소 [Q]", "Quests [Q]");
            break;
        case 3:
            title = TR("4/8 · 동문 방위 실전 & RTS 부대 지휘", "4/8 · East Gate Defense & RTS Command");
            task1 = TR("[M] 군사 창에서 영주 출정 또는 민병대 징집 · 용병 고용", "Open [M] Military: Deploy Lord, Rally Militia, or Hire Mercs");
            done1 = hasDefense;
            task2 = TR("[C] 지휘 모드: 좌드래그 선택 → 우클릭 이동/공격 · [V] 영주 스킬", "[C] Cmd Mode: L-Drag select → R-Click attack · [V] Lord Skill");
            done2 = ui.commandMode || gs.totalMonstersKilled >= 1 || ui.tutorialVisitedMilitary;
            desc1 = TR("영주 출정 시 5타일 지휘 오라(사기 감소 -30%)와 [V] 액티브 스킬을 쓸 수 있습니다.", "Deploying your Lord grants a 5-tile Morale Aura (-30% drain) & [V] active skill.");
            desc2 = TR("단축키 [F] 5종 진형 · [R] 전술 후퇴 · [Ctrl+1~4] 부대 저장으로 정교하게 지휘하세요!", "Use [F] 5 Formations, [R] Retreat & [Ctrl+1-4] Control Groups in battle!");
            act1Lbl = TR("동문 보기", "Focus East Gate");
            act2Lbl = TR("군사 창 [M]", "Military [M]");
            break;
        case 4:
            title = TR("5/8 · 민가·가문 공동 금고 & 자율 증축", "5/8 · Homes, Family Wealth & Upgrades");
            task1 = TR("[B] 건설 창에서만 좌클릭 건설·우클릭 철거(50% 환급) 작동", "Building/Demolishing (50% refund) works only while [B] Build Bar is open");
            done1 = ui.showBuildMenu || hutCnt >= 4;
            task2 = TR("민가를 좌클릭해 가문 공동 재산·자율 증축(Lv1~3)·Lv2 뒤뜰 확인", "Click any House to inspect Family Wealth, Auto-Upgrade & Lv2 Backyards");
            done2 = ui.tutorialVisitedHouse;
            desc1 = TR("일반 화면 좌클릭은 안전한 상세 조회입니다. 주민 가문은 돈을 모아 집을 스스로 증축합니다!", "Normal L-Click safely inspects. Wealthy families auto-upgrade houses & yards!");
            desc2 = TR("Lv2 민가의 [화덕] 뒤뜰이나 [마력 결계석(보온)]을 두면 겨울 한파 동상을 완벽히 막습니다.", "Lv2 [Thermal Hearth] yards or [Thermal Ward Pylons] stop winter frostbite.");
            act1Lbl = TR("민가 보기", "Focus House");
            act2Lbl = TR("건설 창 [B]", "Build [B]");
            break;
        case 5:
            title = TR("6/8 · 세율 슬라이더 · 계절 근무표 · 광장 교역", "6/8 · Tax Slider, Roster & Plaza Trade");
            task1 = TR("[Tab] 경제 창에서 세율 슬라이더(0~200%)·임금·30일 차트 확인", "Open [Tab] Economy: tune Tax Slider (0-200%), Wages & 30-day Charts");
            done1 = ui.tutorialVisitedEconomy;
            task2 = TR("[광장]에서 6대 시장 국면 시세 확인 & 식량·땔감 자동 교역", "Open [Plaza] to check 6 Market Regimes & Auto-Trade food/wood");
            done2 = ui.tutorialVisitedPlaza;
            desc1 = TR("세율이 너무 높으면 불만과 이주가 늘고, 적정 세율(80~110%)은 세수와 가문 성장을 함께 잡습니다.", "Excessive taxes cause unrest; balanced 80-110% keeps both treasury & families thriving.");
            desc2 = TR("봄~겨울 계절 근무표 프리셋을 켜두면 겨울엔 벌목 비중을 높여 동상을 자동 예방합니다.", "Enable Seasonal Roster presets to shift labor toward firewood automatically in Winter.");
            act1Lbl = TR("경제 창 [Tab]", "Economy [Tab]");
            act2Lbl = TR("광장 열기", "Open Plaza");
            break;
        case 6:
            title = TR("7/8 · 영토 확장 · 히트맵 · 3대 던전 정복", "7/8 · Expansion, Heatmaps & Dungeons");
            task1 = TR("[E] 영토 Lv2→Lv3 확장으로 건설 안전구역 넓히기", "Press [E] to expand Territory Lv2→Lv3 and widen safe build land");
            done1 = (gs.territoryLevel >= 2);
            task2 = TR("[H] 4종 히트맵(보온·방어·가문·인력) 점검 & 접경 던전 3곳 공략", "Cycle [H] 4 Heatmaps (Warm/Def/Wealth/Work) & clear 3 Dungeons");
            done2 = (ui.activeLens != LENS_NONE) || clearedAnyDungeon;
            desc1 = TR("던전에서 얻는 어둠의 코어는 [마력 결계석] 연료와 대장간 [룬 무기·갑옷]의 핵심 재료입니다.", "Dark Cores from dungeons fuel [Ward Pylons] and forge top-tier [Runic Gear].");
            desc2 = TR("미니맵 우클릭(지휘 모드)으로 원거리 부대 이동, [H] 렌즈로 취약 지점을 한눈에 보세요.", "R-Click minimap in Command Mode to rally troops; use [H] to audit weak spots.");
            act1Lbl = TR("히트맵 전환 [H]", "Heatmap [H]");
            act2Lbl = TR("시청 열기", "Town Hall");
            break;
        default:
            title = TR("8/8 · 제국 본진 보급 · 4대 파벌 · 멀티 엔딩", "8/8 · Empire Holdings, Factions & Endings");
            task1 = TR("[K] 제국 창에서 4대 파벌 평판·칙령(최대 3개)·보급 마차 확인", "Open [K] Empire: check 4 Factions, 6 Edicts (max 3) & Supply Caravans");
            done1 = ui.tutorialVisitedCampaign;
            task2 = TR("[L] 연대기에서 영지 사건 선택지·위령비 추모·유품 기록 확인", "Open [L] Chronicle: resolve Drama events & review settlement history");
            done2 = ui.tutorialVisitedChronicle;
            desc1 = TR("1구역 던전 3곳을 모두 소탕하면 다음 생물군계로 진출하며 이전 영지가 영구 보급지가 됩니다.", "Clearing all 3 dungeons unlocks the next biome; old towns send supply caravans every 3d.");
            desc2 = TR("4대 엔딩(변경백·자유도시·철혈성채·아케인)을 달성하고 영구 특권으로 무한 개척을 이어가세요!", "Unlock 4 Multi-Endings with permanent Sandbox Legacy Perks! Press [T] anytime to toggle.");
            act1Lbl = TR("제국 창 [K]", "Empire [K]");
            act2Lbl = TR("연대기 [L]", "Chronicle [L]");
            break;
    }
}

static bool HandleTutorialPanelClick(GameState& gs, UIState& ui, Vector2 mousePos) {
    if (!ui.showTutorialPanel) return false;
    Rectangle r = GetTutorialPanelRect(ui);
    if (!CheckCollisionPointRec(mousePos, r)) return false;

    if (ui.tutorialMinimized) {
        Rectangle closeBtn = { r.x + r.width - 30.0f, r.y + 6.0f, 24.0f, 24.0f };
        if (CheckCollisionPointRec(mousePos, closeBtn)) {
            ui.showTutorialPanel = false;
            PlayUiSfx(SFX_UI_CLICK, 0.8f);
            return true;
        }
        ui.tutorialMinimized = false;
        PlayUiSfx(SFX_UI_PANEL, 0.85f);
        return true;
    }

    // Top-right buttons: Guide (?), Minimize (-), Close (x)
    Rectangle guideBtn = { r.x + r.width - 116.0f, r.y + 6.0f, 52.0f, 24.0f };
    Rectangle minBtn   = { r.x + r.width - 58.0f,  r.y + 6.0f, 24.0f, 24.0f };
    Rectangle clsBtn   = { r.x + r.width - 30.0f,  r.y + 6.0f, 24.0f, 24.0f };
    if (CheckCollisionPointRec(mousePos, guideBtn)) {
        ui.showControlsModal = true;
        PlayUiSfx(SFX_UI_PANEL);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, minBtn)) {
        ui.tutorialMinimized = true;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, clsBtn)) {
        ui.showTutorialPanel = false;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }

    // Footer buttons: Prev, Action 1, Action 2, Next/Finish (adapts cleanly to compact width when Info Drawer is open)
    float by = r.y + r.height - 38.0f;
    float navW = (r.width < 450.0f) ? 62.0f : 74.0f;
    float actW = (r.width - 24.0f - navW * 2.0f - 18.0f) * 0.5f;
    Rectangle prevR = { r.x + 12.0f,                    by, navW, 28.0f };
    Rectangle act1R = { r.x + 12.0f + navW + 6.0f,      by, actW, 28.0f };
    Rectangle act2R = { r.x + 12.0f + navW + 12.0f + actW, by, actW, 28.0f };
    Rectangle nextR = { r.x + r.width - 12.0f - navW,   by, navW, 28.0f };

    if (CheckCollisionPointRec(mousePos, prevR) && ui.tutorialStep > 0) {
        ui.tutorialStep--;
        ui.tutorialAutoFollow = false;
        PlayUiSfx(SFX_UI_CLICK);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, nextR)) {
        if (ui.tutorialStep + 1 < TUTORIAL_STEP_COUNT) {
            ui.tutorialStep++;
            ui.tutorialAutoFollow = false;
            PlayUiSfx(SFX_UI_CLICK);
        } else {
            ui.showTutorialPanel = false;
            PlayUiSfx(SFX_GOLD, 0.85f);
            ShowBanner(gs, TR("튜토리얼 완료! 우측 상단 [?] 또는 [T]로 언제든 다시 열 수 있습니다.",
                              "Tutorial complete! Reopen anytime via top-right [?] or [T]."), COLOR_SURPLUS, 3.5f);
        }
        return true;
    }
    if (CheckCollisionPointRec(mousePos, act1R)) {
        int tx = -1, ty = -1;
        const char* lbl = nullptr;
        if (ui.tutorialStep <= 4 && GetActiveTutorialTargetTile(gs, ui, tx, ty, lbl)) {
            ui.minimapJumpTarget = Vector2{ (float)tx, (float)ty };
            if (ui.tutorialStep <= 2 && gs.grid[ty][tx].isRuined) {
                ClearInspectSelection(ui);
                ui.selectedTileX = tx; ui.selectedTileY = ty;
                ui.activePanel = PANEL_TILE;
                ui.showBuildMenu = false;
            } else if (ui.tutorialStep == 1 && !gs.grid[ty][tx].isRuined) {
                ClearInspectSelection(ui);
                ui.selectedTileX = tx; ui.selectedTileY = ty;
                ui.activePanel = PANEL_WORKPLACE;
                ui.showBuildMenu = false;
            } else if (ui.tutorialStep == 4 && gs.grid[ty][tx].type == PEASANT_HUT) {
                ClearInspectSelection(ui);
                ui.selectedTileX = tx; ui.selectedTileY = ty;
                ui.activePanel = PANEL_HOUSE;
                ui.showBuildMenu = false;
            }
        } else if (ui.tutorialStep == 0) {
            ui.minimapJumpTarget = Vector2{ 18.0f, 20.0f };
        } else if (ui.tutorialStep == 1) {
            ui.minimapJumpTarget = Vector2{ 22.0f, 18.0f };
        } else if (ui.tutorialStep == 2) {
            ui.minimapJumpTarget = Vector2{ 18.0f, 21.0f };
        } else if (ui.tutorialStep == 3) {
            ui.minimapJumpTarget = Vector2{ 29.0f, 20.0f };
        } else if (ui.tutorialStep == 4) {
            if (FindBuildingTile(gs, PEASANT_HUT, false, tx, ty)) {
                ui.minimapJumpTarget = Vector2{ (float)tx, (float)ty };
                ClearInspectSelection(ui);
                ui.selectedTileX = tx; ui.selectedTileY = ty;
                ui.activePanel = PANEL_HOUSE;
                ui.showBuildMenu = false;
            }
        } else if (ui.tutorialStep == 5) {
            ui.activePanel = PANEL_ECONOMY; ui.showBuildMenu = false;
        } else if (ui.tutorialStep == 6) {
            ui.activeLens = (HeatmapLens)(((int)ui.activeLens + 1) % (int)LENS_COUNT);
        } else {
            ui.activePanel = PANEL_CAMPAIGN; ui.showBuildMenu = false;
        }
        PlayUiSfx(SFX_UI_PANEL, 0.85f);
        return true;
    }
    if (CheckCollisionPointRec(mousePos, act2R)) {
        if (ui.tutorialStep == 0 || ui.tutorialStep == 4) {
            ui.showBuildMenu = true;
            ClearInspectSelection(ui);
            ui.commandMode = false;
            ClearTroopSelection(gs);
        } else if (ui.tutorialStep == 1) {
            ui.activePanel = PANEL_ECONOMY; ui.showBuildMenu = false;
        } else if (ui.tutorialStep == 2) {
            ui.activePanel = PANEL_QUESTS; ui.showBuildMenu = false;
        } else if (ui.tutorialStep == 3) {
            ui.activePanel = PANEL_MILITARY; ui.showBuildMenu = false;
        } else if (ui.tutorialStep == 5) {
            ui.activePanel = PANEL_PLAZA; ui.showBuildMenu = false;
        } else if (ui.tutorialStep == 6) {
            ui.activePanel = PANEL_TOWNHALL; ui.showBuildMenu = false;
        } else {
            ui.activePanel = PANEL_CHRONICLE; ui.showBuildMenu = false;
        }
        PlayUiSfx(SFX_UI_PANEL, 0.85f);
        return true;
    }
    return true;
}

static void DrawTutorialPanel(const GameState& gs, const UIState& ui, Vector2 mousePos) {
    if (!ui.showTutorialPanel || ui.showPauseMenu || ui.showSettingsModal || ui.showControlsModal) return;

    const char *title = "", *task1 = "", *task2 = "", *desc1 = "", *desc2 = "", *act1Lbl = "", *act2Lbl = "";
    bool done1 = false, done2 = false;
    GetTutorialStepData(gs, ui, ui.tutorialStep, title, task1, done1, task2, done2, desc1, desc2, act1Lbl, act2Lbl);

    Rectangle r = GetTutorialPanelRect(ui);
    DrawRectangleRounded(r, 0.05f, 6, Color{ 16, 18, 22, 246 });
    DrawRectangleRoundedLinesEx(r, 0.05f, 6, 1.0f, Color{ 214, 184, 122, 130 });
    DrawRectangle((int)r.x + 14, (int)r.y, (int)r.width - 28, 2, COLOR_GOLD);

    if (ui.tutorialMinimized) {
        std::string mini = std::string(TR("튜토리얼 ", "Tutorial ")) + title;
        DrawTextBold(FitTextToWidth(mini, r.width - 78.0f, 13.5f).c_str(), r.x + 12.0f, r.y + 9.0f, 13.5f, COLOR_GOLD);
        Rectangle expR = { r.x + r.width - 66.0f, r.y + 6.0f, 32.0f, 24.0f };
        Rectangle clsR = { r.x + r.width - 30.0f, r.y + 6.0f, 24.0f, 24.0f };
        DrawFlatButton(expR, "+", CheckCollisionPointRec(mousePos, expR), false, false, false, 14.0f, COLOR_GOLD);
        DrawFlatButton(clsR, "×", CheckCollisionPointRec(mousePos, clsR), false, false, false, 14.0f);
        return;
    }

    // Header
    DrawTextBold(title, r.x + 14.0f, r.y + 9.0f, 15.0f, COLOR_GOLD);
    Rectangle guideBtn = { r.x + r.width - 116.0f, r.y + 6.0f, 52.0f, 24.0f };
    Rectangle minBtn   = { r.x + r.width - 58.0f,  r.y + 6.0f, 24.0f, 24.0f };
    Rectangle clsBtn   = { r.x + r.width - 30.0f,  r.y + 6.0f, 24.0f, 24.0f };
    DrawFlatButton(guideBtn, TR("가이드", "Guide"), CheckCollisionPointRec(mousePos, guideBtn), false, false, false, 12.0f);
    DrawFlatButton(minBtn, "–", CheckCollisionPointRec(mousePos, minBtn), false, false, false, 14.0f);
    DrawFlatButton(clsBtn, "×", CheckCollisionPointRec(mousePos, clsBtn), false, false, false, 14.0f);

    // 8-step subtle progress bar
    DrawThinBar(Rectangle{ r.x + 14.0f, r.y + 35.0f, r.width - 28.0f, 4.0f },
                (float)(ui.tutorialStep + 1) / (float)TUTORIAL_STEP_COUNT, COLOR_GOLD);

    // Live 2-item Checklist
    auto drawCheck = [&](float cy, const char* txt, bool done) {
        DrawRectangleRounded(Rectangle{ r.x + 14.0f, cy, r.width - 28.0f, 25.0f }, 0.18f, 4,
                             done ? Color{ 34, 52, 40, 210 } : Color{ 26, 29, 35, 220 });
        DrawTextBold(done ? "✓" : "○", r.x + 22.0f, cy + 4.0f, 14.0f, done ? COLOR_SURPLUS : COLOR_GOLD);
        DrawTextUI(FitTextToWidth(txt, r.width - 60.0f, 13.0f).c_str(),
                   r.x + 42.0f, cy + 5.0f, 13.0f, done ? COLOR_SURPLUS : COLOR_TEXT_LIGHT);
    };
    drawCheck(r.y + 46.0f, task1, done1);
    drawCheck(r.y + 75.0f, task2, done2);

    // Detailed 2-line Practical Explanation
    DrawTextUI(FitTextToWidth(desc1, r.width - 28.0f, 12.5f).c_str(), r.x + 14.0f, r.y + 109.0f, 12.5f, COLOR_TEXT_LIGHT);
    DrawTextUI(FitTextToWidth(desc2, r.width - 28.0f, 12.5f).c_str(), r.x + 14.0f, r.y + 131.0f, 12.5f, COLOR_TEXT_MUTED);
    DrawDivider(r.x + 14.0f, r.y + 158.0f, r.width - 28.0f);

    // Footer Action Bar (adapts cleanly when docked next to large Left Info Drawer)
    float by = r.y + r.height - 38.0f;
    float navW = (r.width < 450.0f) ? 62.0f : 74.0f;
    float actW = (r.width - 24.0f - navW * 2.0f - 18.0f) * 0.5f;
    Rectangle prevR = { r.x + 12.0f,                       by, navW, 28.0f };
    Rectangle act1R = { r.x + 12.0f + navW + 6.0f,         by, actW, 28.0f };
    Rectangle act2R = { r.x + 12.0f + navW + 12.0f + actW, by, actW, 28.0f };
    Rectangle nextR = { r.x + r.width - 12.0f - navW,      by, navW, 28.0f };

    DrawFlatButton(prevR, TR("◀ 이전", "< Prev"), CheckCollisionPointRec(mousePos, prevR), false, false, ui.tutorialStep <= 0, 12.0f);
    DrawFlatButton(act1R, act1Lbl, CheckCollisionPointRec(mousePos, act1R), true, false, false, 12.0f, COLOR_GOLD);
    DrawFlatButton(act2R, act2Lbl, CheckCollisionPointRec(mousePos, act2R), false, false, false, 12.0f, COLOR_SURPLUS);
    DrawFlatButton(nextR, (ui.tutorialStep + 1 < TUTORIAL_STEP_COUNT) ? TR("다음 ▶", "Next >") : TR("완료", "Done"),
                   CheckCollisionPointRec(mousePos, nextR), done1 && done2, false, false, 12.0f, COLOR_GOLD);
}

// ============================================================================
// 4-TAB ILLUSTRATED GUIDE & ENCYCLOPEDIA MODAL (TITLE SCREEN & IN-GAME)
// ============================================================================
static Rectangle GetGuideModalRect() {
    float mw = 760.0f, mh = 572.0f;
    return Rectangle{ ((float)GetUiW() - mw) * 0.5f, ((float)GetUiH() - mh) * 0.5f, mw, mh };
}

static bool HandleControlsGuideModalClick(UIState& ui, Vector2 mousePos) {
    if (!ui.showControlsModal) return false;
    Rectangle mr = GetGuideModalRect();
    if (!CheckCollisionPointRec(mousePos, mr)) {
        ui.showControlsModal = false;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }
    for (int t = 0; t < 4; ++t) {
        Rectangle tr = { mr.x + 22.0f + t * 180.0f, mr.y + 56.0f, 174.0f, 34.0f };
        if (CheckCollisionPointRec(mousePos, tr)) {
            ui.guideTab = t;
            PlayUiSfx(SFX_UI_CLICK);
            return true;
        }
    }
    if (ui.screen == SCREEN_PLAYING) {
        Rectangle tutBtn = { mr.x + 24.0f, mr.y + mr.height - 54.0f, 280.0f, 38.0f };
        if (CheckCollisionPointRec(mousePos, tutBtn)) {
            ui.showControlsModal = false;
            ui.showPauseMenu = false;
            ui.showTutorialPanel = true;
            ui.tutorialMinimized = false;
            PlayUiSfx(SFX_UI_PANEL);
            return true;
        }
    }
    Rectangle closeBtn = { mr.x + mr.width - 178.0f, mr.y + mr.height - 54.0f, 154.0f, 38.0f };
    if (CheckCollisionPointRec(mousePos, closeBtn)) {
        ui.showControlsModal = false;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return true;
    }
    return true;
}

static void DrawControlsGuideModal(const UIState& ui, Vector2 mousePos) {
    if (!ui.showControlsModal) return;
    int uw = GetUiW();
    int uh = GetUiH();
    DrawRectangle(0, 0, uw, uh, Color{ 8, 10, 12, 188 });

    Rectangle mr = GetGuideModalRect();
    DrawRectangleRounded(mr, 0.035f, 6, COLOR_PANEL);
    DrawRectangleRoundedLinesEx(mr, 0.035f, 6, 1.0f, COL_HAIRLINE_HOV);
    DrawRectangle((int)mr.x + 24, (int)mr.y, (int)mr.width - 48, 2, COLOR_GOLD);

    DrawTextBold(TR("영지 개척 튜토리얼 & 가이드", "Frontier Tutorial & Field Guide"),
                 mr.x + 24.0f, mr.y + 15.0f, 20.0f, COLOR_TEXT_LIGHT);
    DrawTextRight(TR("ESC 닫기 · 인게임 [T] 단계별 코치", "ESC Close · In-Game [T] Step Coach"),
                  mr.x + mr.width - 24.0f, mr.y + 20.0f, 13.0f, COLOR_TEXT_MUTED);
    DrawDivider(mr.x + 22.0f, mr.y + 46.0f, mr.width - 44.0f);

    const char* tabs[4] = {
        TR("1 · 초보자 시작 흐름", "1 · Starter Flow"),
        TR("2 · 건설·경제·가문", "2 · Build & Economy"),
        TR("3 · 전투·모험가·RTS", "3 · Combat & RTS"),
        TR("4 · 단축키 일람", "4 · All Shortcuts")
    };
    for (int t = 0; t < 4; ++t) {
        Rectangle tr = { mr.x + 22.0f + t * 180.0f, mr.y + 56.0f, 174.0f, 34.0f };
        DrawFlatButton(tr, tabs[t], CheckCollisionPointRec(mousePos, tr), ui.guideTab == t, false, false, 13.5f, COLOR_GOLD);
    }

    float bx = mr.x + 24.0f;
    float bw = mr.width - 48.0f;
    float by = mr.y + 104.0f;

    auto drawCardBlock = [&](float y, float h, const char* head, Color hCol, const char* l1, const char* l2) {
        Rectangle cr = { bx, y, bw, h };
        DrawRectangleRounded(cr, 0.12f, 5, COLOR_CARD);
        DrawRectangleRoundedLinesEx(cr, 0.12f, 5, 1.0f, COL_HAIRLINE);
        DrawRectangle((int)cr.x, (int)cr.y + 10, 3, (int)cr.height - 20, hCol);
        DrawTextBold(head, cr.x + 14.0f, cr.y + 8.0f, 14.5f, hCol);
        DrawTextUI(l1, cr.x + 14.0f, cr.y + 30.0f, 13.2f, COLOR_TEXT_LIGHT);
        if (l2 && l2[0] != '\0') {
            DrawTextUI(l2, cr.x + 14.0f, cr.y + 50.0f, 12.8f, COLOR_TEXT_MUTED);
        }
    };

    if (ui.guideTab == 0) {
        drawCardBlock(by + 0.0f,   74.0f, TR("1단계 · 고향 폐허 복구 (식량·땔감 우선)", "Step 1 · Restore Hometown Ruins (Food & Wood First)"), COLOR_GOLD,
            TR("바닥의 어두운 [폐허] 타일을 좌클릭하면 50% 할인가로 즉시 복구할 수 있습니다.", "L-Click dark [Ruin] tiles to restore them immediately at 50% discount."),
            TR("옛 밭(식량)과 옛 벌목장(땔감)을 먼저 복구해 겨울 동상과 굶주림을 막으세요.", "Restore Farm (Food) & Woodcutter (Firewood) first to prevent hunger & winter frostbite."));
        drawCardBlock(by + 82.0f,  74.0f, TR("2단계 · 대장간 재건 & 작업장 인원 분배", "Step 2 · Rebuild Blacksmith & Balance Labor"), COLOR_SURPLUS,
            TR("대장간을 복구하면 철/룬 무기와 갑옷을 제작하고 전투로 닳은 장비를 수리해 수입을 얻습니다.", "Blacksmiths craft Iron/Runic gear and repair worn hero equipment for steady income."),
            TR("각 작업장을 클릭해 담당 가문과 최대 인원(0~6)을 설정하면 일손이 고르게 나뉩니다.", "Click any workplace to set family priority & worker cap (0-6) for balanced output."));
        drawCardBlock(by + 164.0f, 74.0f, TR("3단계 · 모험가 여관 개장 & 현상금 의뢰", "Step 3 · Reopen Adventurer Inn & Post Quests"), COLOR_WARMTH,
            TR("여관이 열리면 전사·궁수·마법사·성직자 모험가가 찾아와 숙박·장비·강화 비용을 지불합니다.", "Reopening the Inn attracts 4-class adventurers who pay lodging, weapons & enchants."),
            TR("[Q] 의뢰소에서 토벌·던전 코어 의뢰를 걸고, 4인 파티가 결성되면 던전 원정을 보내세요.", "Post bounties in [Q] Quests and dispatch 4-man Golden Synergy parties into dungeons."));
        drawCardBlock(by + 246.0f, 74.0f, TR("4단계 · 영주 출정 · 민병대 · RTS 전술 방어", "Step 4 · Lord Deployment, Militia & RTS Defense"), COLOR_HEALTH,
            TR("습격이나 마왕군 침공 시 [M] 군사 창에서 영주를 출정시키거나 민병대·용병을 소집하세요.", "During raids/invasions, open [M] Military to deploy your Lord, rally Militia, or hire Mercs."),
            TR("[C] 지휘 모드에서 좌드래그 선택 → 우클릭 이동/공격, [V] 영주 지휘 스킬을 활용하세요.", "Use [C] Command Mode (L-Drag select → R-Click attack) and [V] Lord Command Skill."));
        drawCardBlock(by + 328.0f, 66.0f, TR("5단계 · 영토 확장(Lv2~3) · 3대 던전 · 다음 구역", "Step 5 · Expand Territory, Clear 3 Dungeons & Advance"), COLOR_DARK_CORE,
            TR("[E]로 영토를 넓히고 던전 3곳을 소탕하면 [시청]에서 다음 생물군계로 진출할 수 있습니다.", "Expand with [E], clear all 3 dungeons, then advance to the next biome at [Town Hall]."),
            TR("이전 영지는 본진 보급지가 되어 3일마다 마차로 자원을 보내주며 4대 엔딩을 해금합니다.", "Cleared towns become permanent holdings sending caravans every 3 days toward 4 endings."));
    } else if (ui.guideTab == 1) {
        drawCardBlock(by + 0.0f,   74.0f, TR("건설 모드 [B] vs 일반 상세 조회", "Build Mode [B] vs Normal Inspection"), COLOR_GOLD,
            TR("건물 신축과 철거(50% 환급 · 숲 벌채 시 땔감+15)는 [B] 건설 창이 열린 상태에서만 작동합니다.", "Placing & demolishing (50% refund; clearing forest gives +15 wood) only work in [B] Build Mode."),
            TR("평소 화면에서는 NPC·민가·작업장·던전 어디를 좌클릭해도 안전하게 상세 창이 열립니다.", "Outside Build Mode, L-Clicking any NPC, house, workplace, or dungeon safely inspects it."));
        drawCardBlock(by + 82.0f,  74.0f, TR("가문 공동 재산 & 자율 증축 / Lv2 뒤뜰", "Shared Family Treasury & Autonomous Upgrades"), COLOR_SURPLUS,
            TR("주민 가문은 임금·배당을 공동 금고에 모으며 여유가 생기면 스스로 집을 Lv1→Lv3 증축합니다.", "Families pool wages in a Shared Treasury and automatically upgrade homes Lv1→Lv3."),
            TR("Lv2 이상 민가엔 텃밭(식량)·닭장(고기)·화덕(겨울 보온) 뒤뜰을 증설할 수 있습니다.", "Lv2+ houses support Vegetable Garden, Chicken Coop, or Thermal Hearth backyards."));
        drawCardBlock(by + 164.0f, 74.0f, TR("세율 슬라이더 · 임금 · 계절 근무표 [Tab]", "Tax Slider, Wage Policy & Seasonal Roster [Tab]"), COLOR_WARMTH,
            TR("[Tab] 경제 창에서 세율을 0~200% 슬라이더로 미세 조정하고 30일 현금흐름 차트를 확인하세요.", "Tune taxes continuously (0-200%) in [Tab] Economy and monitor 30-day interactive charts."),
            TR("계절 근무표 자동 전환을 켜면 겨울마다 벌목 인력을 늘려 땔감 고갈을 예방합니다.", "Enable auto Seasonal Roster presets to prioritize woodcutters automatically every Winter."));
        drawCardBlock(by + 246.0f, 74.0f, TR("광장 제국 거래소 & 마력 결계석", "Imperial Exchange Plaza & Arcane Ward Pylons"), COLOR_DARK_CORE,
            TR("[광장]에서 6대 시장 국면(호황·기근·전쟁 특등)을 보고 식량·땔감·전리품을 교역·자동매매하세요.", "Trade goods across 6 dynamic Market Regimes in [Plaza] with optional Auto-Trade rules."),
            TR("마력 결계석은 어둠의 코어로 가동되며 [보온]·[둔화]·[성화] 3모드를 전환할 수 있습니다.", "Ward Pylons burn Dark Cores to project Thermal (anti-frost), Snare, or Sanctified auras."));
        drawCardBlock(by + 328.0f, 66.0f, TR("제국 4대 파벌 · 칙령 [K] & 연대기 [L]", "4 Imperial Factions, Edicts [K] & Chronicle [L]"), COLOR_GOLD,
            TR("[K] 제국 창에서 최대 3개 칙령을 발효하고, 파벌 평판이 30 미만으로 떨어지지 않게 관리하세요.", "Enact up to 3 Edicts in [K] Empire and keep faction reputations above 30 to avoid penalties."),
            TR("[L] 연대기에서는 영지 사건 딜레마를 선택하고 전사자 위령비 연금·명명 유품을 관리합니다.", "Resolve emergent dilemmas in [L] Chronicle and honor fallen heroes with Memorial pensions."));
    } else if (ui.guideTab == 2) {
        drawCardBlock(by + 0.0f,   74.0f, TR("4직업 모험가 · Lv5 2차 전직 · 4인 황금 파티", "4 Classes, Lv5 Archetypes & Golden Parties"), COLOR_GOLD,
            TR("전사(방패 강타/도발)·궁수(일제 사격/카이팅)·마법사(비전 폭발)·성직자(성역 치유/해제).", "Warrior (Slam/Taunt), Archer (Volley/Kite), Mage (Arcane Nova), Cleric (Sanctuary/Cleanse)."),
            TR("Lv5 도달 시 성기사·광전사 등 8종 2차 직업으로 승급하며, 4인 파티는 +20% 공/-15% 피격!", "At Lv5 heroes promote into 8 Archetypes; full 4-class parties gain +20% ATK / -15% DMG!"));
        drawCardBlock(by + 82.0f,  74.0f, TR("영주 출신 배경 & 현장 지휘 [M] / [V]", "Protagonist Lord Origin & Field Command [M]/[V]"), COLOR_SURPLUS,
            TR("영주 출정 시 반경 5타일 아군 사기 감소 -30% 오라가 적용되며 [V]로 지휘 스킬을 발동합니다.", "Deploying your Lord grants a 5-tile Morale Aura (-30% drain) and 60s [V] Command Skill."),
            TR("영주가 중상을 입으면 5일간 영주관에서 요양하므로 체력이 낮을 땐 복귀시키세요.", "If severely wounded, the Lord evacuates to recover for 5 days—recall when HP gets low."));
        drawCardBlock(by + 164.0f, 74.0f, TR("RTS 부대 조작 · 진형 [F] · 부대 지정 [Ctrl+1~4]", "RTS Controls, 5 Formations [F] & Control Groups"), COLOR_WARMTH,
            TR("[C] 지휘 모드: 좌드래그로 다수 선택 → 우클릭으로 이동/점사. 미니맵 우클릭 이동도 지원!", "In [C] Command Mode: L-Drag box select → R-Click move/focus; R-Click minimap works too!"),
            TR("[Ctrl+1~4] 부대 저장, [1~4] 즉시 선택(더블탭 시 카메라 이동), [F] 5종 진형, [R] 후퇴.", "[Ctrl+1-4] assign squads, [1-4] recall (double-tap focuses), [F] 5 formations, [R] retreat."));
        drawCardBlock(by + 246.0f, 74.0f, TR("장비 내구도 · 마법부여 · 명명(Named) 유품", "Durability, Enchanting & Named Heirlooms"), COLOR_DARK_CORE,
            TR("전투로 마모된 장비는 대장간에서 자동/수동 수리하며, 전리품으로 4종 속성을 부여합니다.", "Worn weapons/armor repair at the Blacksmith; monster loot unlocks 4 weapon enchants."),
            TR("공훈을 세운 무기는 고유 칭호가 각인되며 전사 시 유품 보관함에서 전승·경매할 수 있습니다.", "Heroic weapons earn Named titles and enter the Heirloom Vault to bestow or auction."));
        drawCardBlock(by + 328.0f, 66.0f, TR("방어 시설 & 침공 예고 대응", "Fortifications & Invasion Telegraph"), COLOR_HEALTH,
            TR("침공 24시간 전 미니맵과 배너로 진입 방위가 예고됩니다. 망루·방책·결계석으로 요격하세요.", "Invasions telegraph their gate 24h early on the minimap. Hold them with Towers, Walls & Wards."),
            TR("몬스터는 방책을 실제로 타격해 돌파할 수 있으니 성문 앞 수비선을 미리 배치하세요.", "Raiders can breach fences—station militia, mercs, or your Lord near the threatened gate."));
    } else {
        struct KeyRow { const char* key; const char* desc; };
        const KeyRow leftCol[10] = {
            { "WASD / 방향키", TR("카메라 이동 (휠 드래그 가능)", "Pan Camera (or Middle-Drag)") },
            { "마우스 휠",     TR("화면 줌 인 / 아웃", "Zoom Camera In / Out") },
            { "Home",         TR("영주관(시청) 중심으로 이동", "Center Camera on Town Hall") },
            { "Ctrl+F1~F4",   TR("카메라 위치 북마크 저장/이동", "Save / Jump Camera Bookmarks") },
            { "Space",        TR("일시정지 / 재개 (정지 중 명령)", "Pause / Resume (Build & Order)") },
            { "+ / -",        TR("게임 배속 조절 (1x ~ 15x)", "Game Speed (1x to 15x)") },
            { "B",            TR("건설 창 열기/닫기 (1·2·3 탭)", "Toggle Build Menu (1/2/3 tabs)") },
            { "좌클릭 / 우클릭", TR("일반: 상세정보 / 건설: 설치·철거", "Normal: Inspect / Build: Place·Clear") },
            { "T",            TR("단계별 튜토리얼 코치 켜기/끄기", "Toggle Interactive Tutorial Coach") },
            { "H",            TR("4종 히트맵 렌즈 전환", "Cycle 4 Tactical Heatmaps") }
        };
        const KeyRow rightCol[10] = {
            { "C",            TR("RTS 부대 지휘 모드 전환", "Toggle RTS Command Mode") },
            { "Ctrl+1~4 / 1~4", TR("부대 지정 저장 / 소환(더블탭)", "Assign / Recall Squads (2x Focus)") },
            { "F / R",        TR("5종 진형 전환 / 전술 후퇴", "Cycle 5 Formations / Retreat") },
            { "V",            TR("영주 액티브 지휘 스킬 발동", "Trigger Lord Command Skill") },
            { "Q / M",        TR("의뢰·길드 파티 / 군사·영주 창", "Quests & Parties / Military") },
            { "Tab / E",      TR("경제·세율·차트 / 영토 확장", "Economy & Charts / Expand Land") },
            { "L / K",        TR("영지 연대기·사건 / 제국·파벌", "Chronicle & Events / Empire") },
            { "F5 / F9",      TR("빠른 저장 / 빠른 불러오기", "Quick Save / Quick Load") },
            { "F10",          TR("외부 data/*.json 핫리로드", "Hot-Reload data/*.json") },
            { "ESC",          TR("창 닫기 / 일시정지·설정 메뉴", "Close Panel / Pause & Settings") }
        };
        float colW = (bw - 16.0f) * 0.5f;
        for (int i = 0; i < 10; ++i) {
            float ry = by + 4.0f + i * 38.0f;
            auto drawKeyItem = [&](float kx, const KeyRow& kr) {
                Rectangle kBox = { kx, ry, 114.0f, 28.0f };
                DrawRectangleRounded(kBox, 0.2f, 4, COLOR_CARD_ACTIVE);
                DrawRectangleRoundedLinesEx(kBox, 0.2f, 4, 1.0f, Color{ 214, 184, 122, 110 });
                DrawTextCentered(kr.key, kBox, 12.0f, COLOR_GOLD, true, false);
                DrawTextUI(kr.desc, kx + 122.0f, ry + 6.0f, 13.0f, COLOR_TEXT_LIGHT);
            };
            drawKeyItem(bx, leftCol[i]);
            drawKeyItem(bx + colW + 16.0f, rightCol[i]);
        }
    }

    DrawDivider(mr.x + 22.0f, mr.y + mr.height - 64.0f, mr.width - 44.0f);
    if (ui.screen == SCREEN_PLAYING) {
        Rectangle tutBtn = { mr.x + 24.0f, mr.y + mr.height - 54.0f, 280.0f, 38.0f };
        DrawFlatButton(tutBtn, TR("인게임 단계별 튜토리얼 코치 열기 [T]", "Open Step-by-Step Coach [T]"),
                       CheckCollisionPointRec(mousePos, tutBtn), true, false, false, 13.5f, COLOR_GOLD);
    } else {
        DrawTextUI(TR("새 게임 시작 시 '튜토리얼·폐허 복구 ON'을 켜면 단계별 안내가 자동 표시됩니다.",
                      "Keep 'Tutorial & Ruins ON' enabled on New Game for guided step-by-step coaching."),
                   mr.x + 24.0f, mr.y + mr.height - 42.0f, 13.0f, COLOR_TEXT_MUTED);
    }
    Rectangle closeBtn = { mr.x + mr.width - 178.0f, mr.y + mr.height - 54.0f, 154.0f, 38.0f };
    DrawFlatButton(closeBtn, TR("닫기", "Close"), CheckCollisionPointRec(mousePos, closeBtn), false, false, false, 14.0f);
}

bool UpgradePeasantHut(GameState& gs, int x, int y) {
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE) return false;
    Building& b = gs.grid[y][x];
    if (b.type != PEASANT_HUT || b.level >= 3) return false;
    const BuildingConfig& bc = GetConfig().buildings;
    int goldCost = (b.level == 1) ? bc.houseUpgradeLv2Gold : bc.houseUpgradeLv3Gold;
    int woodCost = (b.level == 1) ? bc.houseUpgradeLv2Wood : bc.houseUpgradeLv3Wood;
    bool hasMason = false;
    for (const auto& n : gs.npcs) {
        if (!n.isAdventurer && n.homeX == x && n.homeY == y && n.familyId > 0) {
            if (const FamilyAccount* fa = FindFamilyAccount(gs, n.familyId)) {
                if (fa->trait == TRAIT_MASON) { hasMason = true; break; }
            }
        }
    }
    if (hasMason) woodCost = std::max(5, (int)roundf((float)woodCost * 0.80f));
    if (gs.gold < goldCost || gs.townFirewood < woodCost) {
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("증축에 골드 " + std::to_string(goldCost) + "g 및 땔감 " + std::to_string(woodCost) + "개가 필요합니다!")
            : ("Need " + std::to_string(goldCost) + "g & " + std::to_string(woodCost) + " Firewood to Upgrade!");
        ShowBanner(gs, msg, COLOR_HEALTH, 2.5f);
        return false;
    }
    gs.gold -= goldCost;
    gs.townFirewood -= woodCost;
    b.level++;
    PlayWorldSfx(SFX_BUILD, Vector2{ (float)x, (float)y }, 0.95f);
    SpawnConstructionBurst(gs, Vector2{ (float)x, (float)y });
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("민가 Lv " + std::to_string(b.level) + " 증축 완료! (최대 " + std::to_string(GetHouseFamilyCapacity(b.level)) + "가족 수용)")
        : ("House Upgraded to Lv " + std::to_string(b.level) + "! (Max " + std::to_string(GetHouseFamilyCapacity(b.level)) + " Families)");
    ShowBanner(gs, msg, COLOR_MOOD, 3.0f);
    return true;
}

// ============================================================================
// TITLE SCREEN (MINIMAL LEFT-RAIL EDITORIAL LAYOUT)
// ============================================================================
void HandleTitleScreen(GameState& gs, UIState& ui, Vector2 mousePos, bool leftClicked) {
    if (!leftClicked) return;

    if (ui.showSettingsModal) {
        HandleSettingsModalClick(ui, mousePos);
        return;
    }

    if (ui.showSaveModal) {
        HandleSaveSlotsModalClick(gs, ui, mousePos);
        return;
    }

    if (ui.showControlsModal) {
        HandleControlsGuideModalClick(ui, mousePos);
        return;
    }

    if (ui.showRulesModal) {
        Rectangle mr = { (float)(GetUiW() / 2 - 340), (float)(GetUiH() / 2 - 243), 680.0f, 486.0f };
        if (!CheckCollisionPointRec(mousePos, mr)) {
            ui.showRulesModal = false;
            return;
        }
        // Challenge preset buttons (5)
        for (int c = 0; c < (int)CHALLENGE_COUNT; ++c) {
            Rectangle cr = { mr.x + 22.0f + c * 128.0f, mr.y + 82.0f, 122.0f, 30.0f };
            if (CheckCollisionPointRec(mousePos, cr)) {
                ApplyChallengePreset(ui.pendingRuleset, (ChallengeMode)c);
                ui.rulesetStatusMsg.clear();
                return;
            }
        }
        // Row 0: Days per season (6, 10, 14, 20)
        const int dayOpts[4] = { 6, 10, 14, 20 };
        for (int k = 0; k < 4; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 74.0f, mr.y + 174.0f, 68.0f, 24.0f };
            if (CheckCollisionPointRec(mousePos, r)) { ui.pendingRuleset.daysPerSeason = dayOpts[k]; return; }
        }
        // Row 1: Winter severity (0.7, 1.0, 1.5, 2.0)
        const float winOpts[4] = { 0.7f, 1.0f, 1.5f, 2.0f };
        for (int k = 0; k < 4; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 74.0f, mr.y + 204.0f, 68.0f, 24.0f };
            if (CheckCollisionPointRec(mousePos, r)) { ui.pendingRuleset.winterSeverity = winOpts[k]; return; }
        }
        // Row 2: Invasion intensity (0.5, 1.0, 1.5, 2.0)
        const float invOpts[4] = { 0.5f, 1.0f, 1.5f, 2.0f };
        for (int k = 0; k < 4; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 74.0f, mr.y + 234.0f, 68.0f, 24.0f };
            if (CheckCollisionPointRec(mousePos, r)) { ui.pendingRuleset.invasionIntensity = invOpts[k]; return; }
        }
        // Row 3: Starting wealth tier (0, 1, 2)
        for (int k = 0; k < 3; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 99.0f, mr.y + 264.0f, 93.0f, 24.0f };
            if (CheckCollisionPointRec(mousePos, r)) { ui.pendingRuleset.startingWealthTier = k; return; }
        }
        // Row 4: Ironman toggle
        if (CheckCollisionPointRec(mousePos, Rectangle{ mr.x + 366.0f, mr.y + 294.0f, 290.0f, 24.0f })) {
            if (ui.pendingRuleset.challenge != CHALLENGE_IRON_TREASURY) {
                ui.pendingRuleset.ironman = !ui.pendingRuleset.ironman;
            }
            return;
        }
        // Seed buttons: Random, Copy, Paste
        if (CheckCollisionPointRec(mousePos, Rectangle{ mr.x + 22.0f, mr.y + 368.0f, 204.0f, 30.0f })) {
            ui.pendingRuleset.mapSeed = (unsigned int)GetRandomValue(1000, 99999);
            ui.rulesetStatusMsg = TR("새 랜덤 맵 시드가 생성되었습니다.", "Generated a new random map seed.");
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ mr.x + 238.0f, mr.y + 368.0f, 204.0f, 30.0f })) {
            std::string code = FormatRulesetSeedCode(ui.pendingRuleset);
            SetClipboardText(code.c_str());
            ui.rulesetStatusMsg = TR("클립보드에 시드 코드를 복사했습니다.", "Seed code copied to clipboard.");
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ mr.x + 454.0f, mr.y + 368.0f, 204.0f, 30.0f })) {
            const char* clip = GetClipboardText();
            if (clip && ParseRulesetSeedCode(clip, ui.pendingRuleset)) {
                ui.rulesetStatusMsg = TR("클립보드 시드 코드를 적용했습니다!", "Applied seed code from clipboard!");
            } else {
                ui.rulesetStatusMsg = TR("유효한 MK- 시드 코드가 클립보드에 없습니다.", "No valid MK- seed code in clipboard.");
            }
            return;
        }
        // Bottom Start / Close buttons
        if (CheckCollisionPointRec(mousePos, Rectangle{ mr.x + 22.0f, mr.y + 432.0f, 440.0f, 36.0f })) {
            ui.showRulesModal = false;
            InitFrontierMap(gs, 1, ui.selectedNewGameOrigin, ui.enableRuinsOnboarding, &ui.pendingRuleset);
            ui.screen = SCREEN_PLAYING;
            ResetSessionTransientUI(ui);
            ui.showPauseMenu = false;
            ui.isTimePaused = false;
            ResetTutorialForNewGame(ui, ui.enableRuinsOnboarding);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ mr.x + 474.0f, mr.y + 432.0f, 184.0f, 36.0f })) {
            ui.showRulesModal = false;
            return;
        }
        return;
    }

    // Ruins Onboarding & Tutorial toggle pill
    if (CheckCollisionPointRec(mousePos, Rectangle{ 204.0f, 224.0f, 152.0f, 26.0f })) {
        ui.enableRuinsOnboarding = !ui.enableRuinsOnboarding;
        PlayUiSfx(SFX_UI_CLICK);
        return;
    }

    // Minimal 4-Origin selector pills
    for (int o = 0; o < 4; ++o) {
        Rectangle oBtn = { 56.0f + o * 76.0f, 256.0f, 72.0f, 32.0f };
        if (CheckCollisionPointRec(mousePos, oBtn)) {
            ui.selectedNewGameOrigin = (LordOrigin)o;
            PlayUiSfx(SFX_UI_CLICK);
            return;
        }
    }

    for (int i = 0; i < 6; ++i) {
        Rectangle btn = { 56.0f, 332.0f + i * 48.0f, 300.0f, 42.0f };
        if (CheckCollisionPointRec(mousePos, btn)) {
            if (i == 0) {
                InitFrontierMap(gs, 1, ui.selectedNewGameOrigin, ui.enableRuinsOnboarding, &ui.pendingRuleset);
                ui.screen = SCREEN_PLAYING;
                ResetSessionTransientUI(ui);
                ui.showPauseMenu = false;
                ui.isTimePaused = false;
                ResetTutorialForNewGame(ui, ui.enableRuinsOnboarding);
                PlayUiSfx(SFX_UI_PANEL);
            } else if (i == 1) {
                ui.rulesetStatusMsg.clear();
                ui.showRulesModal = true;
                PlayUiSfx(SFX_UI_PANEL);
            } else if (i == 2) {
                Rectangle slotPill = { btn.x + 216.0f, btn.y + 5.0f, 82.0f, 32.0f };
                if (CheckCollisionPointRec(mousePos, slotPill)) {
                    OpenSaveSlotsModal(ui, false);
                    return;
                }
                std::string latestPath = GetLatestSaveSlotPath();
                if (!latestPath.empty() && LoadGame(gs, latestPath)) {
                    ui.screen = SCREEN_PLAYING;
                    ResetSessionTransientUI(ui);
                    ui.showPauseMenu = false;
                    ui.isTimePaused = false;
                    ResetTutorialForNewGame(ui, false);
                    PlayUiSfx(SFX_UI_PANEL);
                    ShowBanner(gs, TR("최근 저장 데이터를 불러왔습니다.", "Loaded latest settlement save."), COLOR_GOLD, 3.0f);
                } else if (ui.hasSaveFile) {
                    OpenSaveSlotsModal(ui, false);
                }
            } else if (i == 3) {
                OpenSettingsModal(ui);
            } else if (i == 4) {
                ui.showControlsModal = true;
                PlayUiSfx(SFX_UI_PANEL);
            } else if (i == 5) {
                ui.shouldExit = true;
            }
            return;
        }
    }
}

void DrawTitleScreen(const GameState& gs, const UIState& ui, Vector2 mousePos, float time) {
    (void)gs;
    (void)time;

    // Key pixel-art establishing title backdrop with aspect-preserving cover fit across all resolutions
    const int vw = GetUiW();
    const int vh = GetUiH();
    const GameAssets& as = GetAssets();
    if (as.bgTitle.id > 0) {
        float bw = (float)as.bgTitle.width;
        float bh = (float)as.bgTitle.height;
        float sc = fmaxf((float)vw / fmaxf(1.0f, bw), (float)vh / fmaxf(1.0f, bh));
        float dw = bw * sc;
        float dh = bh * sc;
        Rectangle bSrc = { 0.0f, 0.0f, bw, bh };
        Rectangle bDst = { ((float)vw - dw) * 0.5f, ((float)vh - dh) * 0.5f, dw, dh };
        DrawTexturePro(as.bgTitle, bSrc, bDst, Vector2{ 0.0f, 0.0f }, 0.0f, Color{ 235, 232, 228, 255 });
    }

    // Solid matte left gradient scrim so editorial typography stays razor-sharp
    DrawRectangle(0, 0, 368, vh, Color{ 13, 15, 18, 242 });
    DrawRectangleGradientH(368, 0, 310, vh, Color{ 13, 15, 18, 242 }, Color{ 13, 15, 18, 0 });
    DrawRectangle(0, 0, vw, vh, Color{ 10, 12, 14, 36 });

    // Clean Editorial Title Typography
    DrawTextUI("FRONTIER BUILDER  ·  v1.0", 56.0f, 96.0f, 13.5f, COLOR_TEXT_MUTED);
    DrawTextBold(TR("메디벌 킵", "MEDIEVAL KEEP"), 54.0f, 118.0f, 46.0f, COLOR_TEXT_LIGHT);
    DrawTextUI(TR("접경 영지 경영 · 부대 전술 시뮬레이션", "Frontier Settlement & Tactical Command"),
               56.0f, 176.0f, 16.0f, COLOR_TEXT_MUTED);
    DrawDivider(56.0f, 212.0f, 300.0f);

    // Protagonist Lord Origin Selector + Ruins Onboarding Toggle + Pixel Portrait
    DrawTextUI(TR("영주 출신 배경", "Lord Origin"), 56.0f, 228.0f, 13.5f, COLOR_TEXT_MUTED);
    Rectangle ruinTog = { 204.0f, 224.0f, 152.0f, 26.0f };
    DrawFlatButton(ruinTog, ui.enableRuinsOnboarding ? TR("튜토리얼·폐허 ON", "Tutorial·Ruins ON") : TR("표준 개척 시작", "Standard Start"),
                   CheckCollisionPointRec(mousePos, ruinTog), ui.enableRuinsOnboarding, false, false, 12.0f, COLOR_GOLD);
    for (int o = 0; o < 4; ++o) {
        Rectangle oBtn = { 56.0f + o * 76.0f, 256.0f, 72.0f, 32.0f };
        bool isSel = ((int)ui.selectedNewGameOrigin == o);
        DrawFlatButton(oBtn, GetLordOriginShortName((LordOrigin)o), CheckCollisionPointRec(mousePos, oBtn),
                       isSel, false, false, 13.5f);
    }
    const Texture2D* lordPort = GetLordOriginPortraitTex(ui.selectedNewGameOrigin);
    if (lordPort && lordPort->id > 0) {
        Rectangle pBox = { 374.0f, 226.0f, 88.0f, 88.0f };
        DrawRectangleRounded(Rectangle{ pBox.x - 2, pBox.y - 2, pBox.width + 4, pBox.height + 4 }, 0.08f, 4, Color{ 18, 20, 24, 235 });
        DrawTexturePro(*lordPort, Rectangle{ 0, 0, (float)lordPort->width, (float)lordPort->height }, pBox, Vector2{ 0, 0 }, 0.0f, WHITE);
        DrawRectangleRoundedLinesEx(Rectangle{ pBox.x - 2, pBox.y - 2, pBox.width + 4, pBox.height + 4 }, 0.08f, 4, 1.2f, COLOR_GOLD);
    }
    DrawTextUI(GetLordOriginPassiveDesc(ui.selectedNewGameOrigin), 56.0f, 294.0f, 13.0f, COLOR_GOLD);
    DrawDivider(56.0f, 320.0f, 300.0f);

    std::string contLabel = ui.hasSaveFile
        ? TR("이어하기", "Continue")
        : TR("이어하기 (저장 없음)", "Continue (No Save)");
    std::string rulesLabel = (ui.pendingRuleset.challenge != CHALLENGE_NONE)
        ? (std::string(TR("챌린지 · ", "Challenge · ")) + GetChallengeName(ui.pendingRuleset.challenge))
        : (ui.pendingRuleset.ironman ? TR("커스텀 · 철인 모드", "Custom · Ironman")
                                     : TR("커스텀 · 챌린지", "Custom & Challenges"));
    std::string settingsLabel = std::string(TR("설정 · ", "Settings · ")) +
                                ((GetLanguage() == LANG_KO) ? "한 / " : "EN / ") +
                                std::to_string(GetViewW()) + "×" + std::to_string(GetViewH());
    const char* labels[6] = {
        TR("새 게임 시작", "New Game"),
        rulesLabel.c_str(),
        contLabel.c_str(),
        settingsLabel.c_str(),
        TR("튜토리얼 · 조작 가이드", "Tutorial & Guide"),
        TR("게임 종료", "Exit")
    };

    for (int i = 0; i < 6; ++i) {
        Rectangle btn = { 56.0f, 332.0f + i * 48.0f, 300.0f, 42.0f };
        bool disabled = (i == 2 && !ui.hasSaveFile);
        bool hovered = !disabled && CheckCollisionPointRec(mousePos, btn);
        if (hovered) {
            Color wash = (i == 5) ? Color{ 186, 76, 76, 36 } : Color{ 255, 255, 255, 16 };
            DrawRectangleRounded(btn, 0.14f, 4, wash);
            DrawRectangle((int)btn.x, (int)btn.y + 8, 3, (int)btn.height - 16, (i == 5) ? COLOR_HEALTH : COLOR_GOLD);
        }
        bool rulesCustom = (i == 1 && (ui.pendingRuleset.challenge != CHALLENGE_NONE || ui.pendingRuleset.ironman));
        Color txtCol = disabled ? Color{ 90, 94, 100, 220 }
                     : (i == 0 ? (hovered ? COLOR_GOLD : COLOR_TEXT_LIGHT)
                               : (i == 5 && hovered ? COLOR_HEALTH
                                                    : (rulesCustom ? COLOR_GOLD : (hovered ? COLOR_TEXT_LIGHT : Color{ 196, 198, 200, 255 }))));
        if (i == 0 || hovered || rulesCustom) DrawTextBold(labels[i], btn.x + 16.0f, btn.y + 10.0f, 17.0f, txtCol);
        else DrawTextUI(labels[i], btn.x + 16.0f, btn.y + 10.0f, 17.0f, txtCol);
        if (i == 2) {
            Rectangle slotPill = { btn.x + 216.0f, btn.y + 5.0f, 82.0f, 32.0f };
            DrawFlatButton(slotPill, TR("슬롯", "Slots"), CheckCollisionPointRec(mousePos, slotPill),
                           false, false, false, 13.0f, ui.hasSaveFile ? COLOR_GOLD : Color{ 0, 0, 0, 0 });
        }
    }

    if (ui.showRulesModal) {
        DrawRectangle(0, 0, vw, vh, Color{ 8, 10, 12, 185 });
        Rectangle mr = { (float)(vw / 2 - 340), (float)(vh / 2 - 243), 680.0f, 486.0f };
        DrawRectangleRounded(mr, 0.04f, 6, COLOR_PANEL);
        DrawRectangleRoundedLinesEx(mr, 0.04f, 6, 1.0f, COL_HAIRLINE_HOV);
        DrawTextBold(TR("커스텀 룰셋 · 맵 시드 · 테마 챌린지", "Custom Rules, Map Seed & Theme Challenges"),
                     mr.x + 22.0f, mr.y + 16.0f, 17.0f, COLOR_TEXT_LIGHT);
        DrawDivider(mr.x + 20.0f, mr.y + 46.0f, mr.width - 40.0f);

        DrawTextUI(TR("테마 챌린지 프리셋", "Theme Challenge Preset"), mr.x + 22.0f, mr.y + 58.0f, 12.0f, COLOR_TEXT_MUTED);
        const char* cShort[5] = {
            TR("표준 개척", "Standard"),
            TR("영원한 겨울", "Endless Winter"),
            TR("무징집 길드", "Guild Only"),
            TR("붉은 달", "Blood Moon"),
            TR("빈털터리 재건", "Iron Treasury")
        };
        for (int c = 0; c < (int)CHALLENGE_COUNT; ++c) {
            Rectangle cr = { mr.x + 22.0f + c * 128.0f, mr.y + 82.0f, 122.0f, 30.0f };
            DrawFlatButton(cr, cShort[c], CheckCollisionPointRec(mousePos, cr),
                           (int)ui.pendingRuleset.challenge == c, false, false, 11.5f);
        }
        DrawTextUI(GetChallengeRuleDesc(ui.pendingRuleset.challenge), mr.x + 22.0f, mr.y + 120.0f, 12.0f, COLOR_GOLD);
        std::string gLine = std::string(GetChallengeGoalDesc(ui.pendingRuleset.challenge)) +
                            TR(" · 보상 칭호: ", " · Title: ") + GetChallengeRewardTitle(ui.pendingRuleset.challenge);
        DrawTextUI(gLine.c_str(), mr.x + 22.0f, mr.y + 139.0f, 11.5f, COLOR_TEXT_MUTED);

        DrawDivider(mr.x + 20.0f, mr.y + 162.0f, mr.width - 40.0f);
        DrawTextUI(TR("계절당 일수", "Days per Season"), mr.x + 22.0f, mr.y + 178.0f, 12.5f, COLOR_TEXT_LIGHT);
        const int dayOpts[4] = { 6, 10, 14, 20 };
        for (int k = 0; k < 4; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 74.0f, mr.y + 174.0f, 68.0f, 24.0f };
            std::string lbl = std::to_string(dayOpts[k]) + TR("일", "d");
            DrawFlatButton(r, lbl.c_str(), CheckCollisionPointRec(mousePos, r),
                           ui.pendingRuleset.daysPerSeason == dayOpts[k], false, false, 11.5f);
        }

        DrawTextUI(TR("겨울 혹한 배율", "Winter Severity"), mr.x + 22.0f, mr.y + 208.0f, 12.5f, COLOR_TEXT_LIGHT);
        const float winOpts[4] = { 0.7f, 1.0f, 1.5f, 2.0f };
        const char* winLbls[4] = { "0.7x", "1.0x", "1.5x", "2.0x" };
        for (int k = 0; k < 4; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 74.0f, mr.y + 204.0f, 68.0f, 24.0f };
            DrawFlatButton(r, winLbls[k], CheckCollisionPointRec(mousePos, r),
                           fabsf(ui.pendingRuleset.winterSeverity - winOpts[k]) < 0.05f, false, false, 11.5f);
        }

        DrawTextUI(TR("마왕군 침공 강도", "Invasion Intensity"), mr.x + 22.0f, mr.y + 238.0f, 12.5f, COLOR_TEXT_LIGHT);
        const float invOpts[4] = { 0.5f, 1.0f, 1.5f, 2.0f };
        const char* invLbls[4] = { "0.5x", "1.0x", "1.5x", "2.0x" };
        for (int k = 0; k < 4; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 74.0f, mr.y + 234.0f, 68.0f, 24.0f };
            DrawFlatButton(r, invLbls[k], CheckCollisionPointRec(mousePos, r),
                           fabsf(ui.pendingRuleset.invasionIntensity - invOpts[k]) < 0.05f, false, false, 11.5f);
        }

        DrawTextUI(TR("초기 영지 자금", "Starting Treasury"), mr.x + 22.0f, mr.y + 268.0f, 12.5f, COLOR_TEXT_LIGHT);
        const char* wLbls[3] = { TR("궁핍 400g", "Poor 400g"), TR("표준 1000g", "Std 1000g"), TR("풍족 1800g", "Rich 1800g") };
        for (int k = 0; k < 3; ++k) {
            Rectangle r = { mr.x + 366.0f + k * 99.0f, mr.y + 264.0f, 93.0f, 24.0f };
            DrawFlatButton(r, wLbls[k], CheckCollisionPointRec(mousePos, r),
                           ui.pendingRuleset.startingWealthTier == k, false, false, 11.0f);
        }

        DrawTextUI(TR("철인 모드 (수동 로드 잠금 · 매일 자동저장)", "Ironman (No manual load · Daily autosave)"),
                   mr.x + 22.0f, mr.y + 298.0f, 12.0f, COLOR_TEXT_LIGHT);
        Rectangle irBtn = { mr.x + 366.0f, mr.y + 294.0f, 290.0f, 24.0f };
        DrawFlatButton(irBtn,
                       ui.pendingRuleset.ironman ? TR("철인 모드 ON (자동저장 전용)", "IRONMAN ON (Auto-save only)")
                                                 : TR("철인 모드 OFF (자유 저장/로드)", "Ironman OFF (Free Save/Load)"),
                       CheckCollisionPointRec(mousePos, irBtn), ui.pendingRuleset.ironman,
                       ui.pendingRuleset.ironman, false, 11.5f);

        DrawDivider(mr.x + 20.0f, mr.y + 330.0f, mr.width - 40.0f);
        std::string seedCode = FormatRulesetSeedCode(ui.pendingRuleset);
        DrawKVRow(TR("맵 시드 공유 코드", "Shareable Map Seed Code"), seedCode,
                  mr.x + 22.0f, mr.y + 340.0f, mr.width - 44.0f, COLOR_GOLD, 13.0f, true);
        Rectangle rRand = { mr.x + 22.0f,  mr.y + 368.0f, 204.0f, 30.0f };
        Rectangle rCopy = { mr.x + 238.0f, mr.y + 368.0f, 204.0f, 30.0f };
        Rectangle rLoad = { mr.x + 454.0f, mr.y + 368.0f, 204.0f, 30.0f };
        DrawFlatButton(rRand, TR("랜덤 시드 생성", "Random Seed"), CheckCollisionPointRec(mousePos, rRand), false, false, false, 12.0f);
        DrawFlatButton(rCopy, TR("시드 코드 복사", "Copy Seed Code"), CheckCollisionPointRec(mousePos, rCopy), false, false, false, 12.0f, COLOR_GOLD);
        DrawFlatButton(rLoad, TR("클립보드 코드 적용", "Paste Seed Code"), CheckCollisionPointRec(mousePos, rLoad), false, false, false, 12.0f, COLOR_SURPLUS);
        if (!ui.rulesetStatusMsg.empty()) {
            DrawTextUI(ui.rulesetStatusMsg.c_str(), mr.x + 22.0f, mr.y + 404.0f, 11.5f, COLOR_SURPLUS);
        }

        Rectangle rStart = { mr.x + 22.0f,  mr.y + 432.0f, 440.0f, 36.0f };
        Rectangle rClose = { mr.x + 474.0f, mr.y + 432.0f, 184.0f, 36.0f };
        DrawFlatButton(rStart, TR("이 설정으로 새 게임 시작", "Start New Game With Rules"),
                       CheckCollisionPointRec(mousePos, rStart), true, false, false, 13.5f, COLOR_GOLD);
        DrawFlatButton(rClose, TR("닫기", "Close"), CheckCollisionPointRec(mousePos, rClose), false, false, false, 13.0f);
    }

    int modCntTitle = GetActiveModCount();
    std::string footerHint = TR("Enter 시작  ·  설정에서 언어/해상도/UI 크기/색약 변경", "Enter to Start  ·  Settings: Lang/Res/Scale/Accessibility");
    if (modCntTitle > 0) {
        footerHint += (GetLanguage() == LANG_KO)
            ? ("  ·  모드 " + std::to_string(modCntTitle) + "개 활성")
            : ("  ·  " + std::to_string(modCntTitle) + " Mods Active");
    }
    DrawTextUI(footerHint.c_str(), 56.0f, (float)vh - 44.0f, 13.5f, Color{ 146, 152, 160, 235 });

    if (ui.showControlsModal) {
        DrawControlsGuideModal(ui, mousePos);
    }

    if (ui.showSaveModal) {
        DrawSaveSlotsModal(gs, ui, mousePos);
    }

    if (ui.showSettingsModal) {
        DrawSettingsModal(ui, mousePos);
    }
}

// ============================================================================
// UI HIT-TEST
// ============================================================================
bool IsMouseOverUI(const GameState& gs, const UIState& ui, Vector2 mousePos) {
    if (ui.screen == SCREEN_TITLE || ui.showPauseMenu || ui.showSettingsModal ||
        ui.showControlsModal || ui.showSaveModal || ui.isDraggingTaxSlider) return true;

    // Enlarged Top Bar
    if (mousePos.y <= (float)TOPBAR_H) return true;

    // Interactive Tutorial Coach Card
    if (ui.showTutorialPanel && CheckCollisionPointRec(mousePos, GetTutorialPanelRect(ui))) {
        return true;
    }

    // Left Scaled Minimal Drawer
    if (ui.activePanel != PANEL_NONE && CheckCollisionPointRec(mousePos, GetScaledDrawerRect())) {
        return true;
    }

    // Right Collapsible Outliner
    float outH = ui.outlinerCollapsed ? (float)OUTLINER_HDR_H : (float)OUTLINER_FULL_H;
    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)GetOutlinerX(), (float)OUTLINER_Y, (float)OUTLINER_W, outH })) {
        return true;
    }

    // Bottom Dock, RTS Strip & Build Bar
    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)GetDockX(), (float)GetDockY(), (float)DOCK_W, (float)DOCK_H })) return true;
    if (!ui.showBuildMenu) {
        bool hasStrip = ui.commandMode;
        for (int k = 0; k < 4 && !hasStrip; ++k) {
            if (!ui.controlGroups[k].empty() || ui.hasCamBookmark[k]) hasStrip = true;
        }
        if (hasStrip && CheckCollisionPointRec(mousePos, Rectangle{ (float)GetDockX(), (float)(GetDockY() - 28), 440.0f, 24.0f })) return true;
    }
    if (ui.showBuildMenu && CheckCollisionPointRec(mousePos, Rectangle{ (float)GetMenuX(), (float)GetMenuY(), (float)MENU_W, (float)MENU_H })) return true;

    // Bottom-Right Minimap & Lens Selector
    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)GetMinimapX(), (float)GetMinimapY(), (float)MM_W, (float)MM_H })) return true;

    // Bottom-Right Toasts
    auto toasts = CollectActiveToasts(gs, ui);
    for (int i = 0; i < (int)toasts.size(); ++i) {
        if (CheckCollisionPointRec(mousePos, GetToastRect(i, (int)toasts.size(), ui.showBuildMenu))) return true;
    }
    return false;
}

// ============================================================================
// UI INTERACTIONS
// ============================================================================
void HandleUIInteractions(GameState& gs, UIState& ui, Vector2 mousePos, bool leftClicked) {
    if (!leftClicked) return;

    // 0. Settings Modal, Save Slots Modal & 4-Tab Guide Modal (highest modal priority during gameplay)
    if (ui.showSettingsModal) {
        HandleSettingsModalClick(ui, mousePos);
        return;
    }
    if (ui.showSaveModal) {
        HandleSaveSlotsModalClick(gs, ui, mousePos);
        return;
    }
    if (ui.showControlsModal) {
        HandleControlsGuideModalClick(ui, mousePos);
        return;
    }

    const int vw = GetUiW();
    const int vh = GetUiH();

    // 0.5. Campaign Multi-Ending Overlay (Choice-Driven when multiple Endings qualify!)
    if (gs.achievedEnding != ENDING_NONE && !gs.endingDismissed) {
        const Texture2D* endIll = GetEndingIllustrationTex(gs.achievedEnding);
        float illH = (endIll && endIll->id > 0) ? 116.0f : 0.0f;
        Rectangle er = { (float)(vw / 2 - 280), (float)(vh / 2 - (205 + illH * 0.5f)), 560.0f, 410.0f + illH };
        for (int e = 0; e < 4; ++e) {
            EndingType et = (EndingType)(e + 1);
            Rectangle tabR = { er.x + 24.0f + e * 130.0f, er.y + 38.0f, 122.0f, 24.0f };
            if (IsEndingQualified(gs, et) && CheckCollisionPointRec(mousePos, tabR)) {
                gs.achievedEnding = et;
                gs.activeLegacyPerk = et;
                return;
            }
        }
        Rectangle contBtn = { er.x + 24.0f,  er.y + er.height - 56.0f, 316.0f, 38.0f };
        Rectangle titlBtn = { er.x + 352.0f, er.y + er.height - 56.0f, 184.0f, 38.0f };
        if (CheckCollisionPointRec(mousePos, contBtn)) {
            if (gs.activeLegacyPerk == ENDING_NONE) gs.activeLegacyPerk = gs.achievedEnding;
            gs.endingDismissed = true;
            return;
        }
        if (CheckCollisionPointRec(mousePos, titlBtn)) {
            gs.endingDismissed = true;
            ResetSessionTransientUI(ui);
            ui.hasSaveFile = HasAnySaveSlot();
            ui.screen = SCREEN_TITLE;
            return;
        }
        return;
    }

    // 1. Pause Menu Modal (7 items including Save Slots, Tutorial & Guide)
    if (ui.showPauseMenu) {
        int pmW = 356, pmH = 446;
        int pmX = (vw - pmW) / 2;
        int pmY = (vh - pmH) / 2;
        for (int i = 0; i < 7; ++i) {
            Rectangle r = { (float)pmX + 28, (float)pmY + 64.0f + i * 52.0f, 300.0f, 42.0f };
            if (CheckCollisionPointRec(mousePos, r)) {
                if (i == 0) {
                    ui.showPauseMenu = false;
                } else if (i == 1) {
                    OpenSaveSlotsModal(ui, true);
                } else if (i == 2) {
                    if (gs.ruleset.ironman) {
                        ShowBanner(gs, TR("철인 모드: 수동 불러오기가 잠겨 있습니다!",
                                          "IRONMAN MODE: Manual load is disabled!"), GetSemanticBadColor(), 3.0f);
                    } else {
                        OpenSaveSlotsModal(ui, false);
                    }
                } else if (i == 3) {
                    ui.showControlsModal = true;
                    PlayUiSfx(SFX_UI_PANEL);
                } else if (i == 4) {
                    OpenSettingsModal(ui);
                } else if (i == 5) {
                    ui.showPauseMenu = false;
                    ResetSessionTransientUI(ui);
                    ui.hasSaveFile = HasAnySaveSlot();
                    ui.screen = SCREEN_TITLE;
                } else if (i == 6) {
                    ui.shouldExit = true;
                }
                return;
            }
        }
        return;
    }

    // 2. Enlarged Top Bar Clicks (Right controls anchored cleanly to live UI viewport right edge)
    if (mousePos.y <= (float)TOPBAR_H) {
        float rxOff = (float)(vw - SCREEN_WIDTH);
        if (CheckCollisionPointRec(mousePos, Rectangle{ 976.0f + rxOff, 7.0f, 34.0f, 32.0f })) {
            ui.isTimePaused = !ui.isTimePaused;
            PlayUiSfx(SFX_UI_CLICK);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ 1016.0f + rxOff, 7.0f, 26.0f, 32.0f })) {
            ui.speedStep = std::max(1, ui.speedStep - 1);
            PlayUiSfx(SFX_UI_CLICK, 0.85f);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ 1044.0f + rxOff, 7.0f, 38.0f, 32.0f })) {
            ui.speedStep = (ui.speedStep % 5) + 1;
            ui.isTimePaused = false;
            PlayUiSfx(SFX_UI_CLICK);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ 1084.0f + rxOff, 7.0f, 26.0f, 32.0f })) {
            ui.speedStep = std::min(5, ui.speedStep + 1);
            ui.isTimePaused = false;
            PlayUiSfx(SFX_UI_CLICK, 0.85f);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ 1118.0f + rxOff, 7.0f, 32.0f, 32.0f })) {
            ui.settings.muted = !ui.settings.muted;
            ui.draftSettings.muted = ui.settings.muted;
            ApplyAudioSettings(ui.settings);
            SaveUserSettings(ui.settings);
            if (!ui.settings.muted) PlayUiSfx(SFX_UI_CLICK);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ 1156.0f + rxOff, 7.0f, 32.0f, 32.0f })) {
            ui.showControlsModal = !ui.showControlsModal;
            PlayUiSfx(SFX_UI_PANEL);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ 1194.0f + rxOff, 7.0f, 36.0f, 32.0f })) {
            ToggleLanguage();
            ui.settings.language = (GetLanguage() == LANG_EN) ? 1 : 0;
            ui.draftSettings.language = ui.settings.language;
            SaveUserSettings(ui.settings);
            PlayUiSfx(SFX_UI_CLICK);
            return;
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ 1236.0f + rxOff, 7.0f, 34.0f, 32.0f })) {
            ui.showPauseMenu = true;
            PlayUiSfx(SFX_UI_PANEL);
            return;
        }

        // Inline alert chips
        auto alerts = GetAlertChips(gs);
        for (const auto& al : alerts) {
            if (CheckCollisionPointRec(mousePos, al.rect)) {
                PlayUiSfx(SFX_UI_CLICK);
                if (al.kind == 1) {
                    ui.showBuildMenu = true;
                    ui.buildCategory = 2;
                    ui.selectedType = WOODCUTTER;
                    ClearInspectSelection(ui);
                    ui.commandMode = false;
                    ClearTroopSelection(gs);
                } else if (al.kind == 2) {
                    ExpandTerritory(gs);
                } else if (al.kind == 3) {
                    ui.activePanel = PANEL_TOWNHALL;
                    ui.showBuildMenu = false;
                } else if (al.kind == 4) {
                    ui.activePanel = PANEL_MILITARY;
                    ui.commandMode = true;
                    ui.showBuildMenu = false;
                } else if (al.kind == 5) {
                    ui.activePanel = PANEL_CHRONICLE;
                    ui.showBuildMenu = false;
                } else if (al.kind == 6) {
                    for (int wy = 0; wy < GRID_SIZE; ++wy) {
                        for (int wx = 0; wx < GRID_SIZE; ++wx) {
                            if (gs.grid[wy][wx].type == WARD_PYLON && !gs.grid[wy][wx].isRuined &&
                                gs.grid[wy][wx].wardEnabled && gs.grid[wy][wx].wardFuel <= 0.0f) {
                                ClearInspectSelection(ui);
                                ui.selectedTileX = wx;
                                ui.selectedTileY = wy;
                                ui.activePanel = PANEL_TILE;
                                ui.showBuildMenu = false;
                                return;
                            }
                        }
                    }
                } else if (al.kind == 7) {
                    ui.activePanel = PANEL_ECONOMY;
                    ui.econTab = 0;
                    ui.showBuildMenu = false;
                } else if (al.kind == 8) {
                    ui.activePanel = PANEL_PLAZA;
                    ui.plazaTab = 0;
                    ui.showBuildMenu = false;
                } else if (al.kind == 9 || al.kind == 10 || al.kind == 11) {
                    ui.activePanel = PANEL_POPULATION;
                    ui.popTab = 0;
                    ui.showBuildMenu = false;
                }
                return;
            }
        }

        // Left resource quick shortcuts (exact hit-tested against rendered Top Bar positions!)
        if (mousePos.x <= 112.0f) {
            ui.activePanel = (ui.activePanel == PANEL_CAMPAIGN) ? PANEL_NONE : PANEL_CAMPAIGN;
            ui.showBuildMenu = false;
        } else if (mousePos.x >= g_topPopStartX && mousePos.x < g_topPopEndX) {
            ui.activePanel = (ui.activePanel == PANEL_POPULATION) ? PANEL_NONE : PANEL_POPULATION;
            ui.showBuildMenu = false;
        } else if (mousePos.x >= g_topArmsStartX && mousePos.x < g_topLandStartX) {
            ui.activePanel = (ui.activePanel == PANEL_MILITARY) ? PANEL_NONE : PANEL_MILITARY;
            ui.showBuildMenu = false;
        } else if (mousePos.x >= g_topLandStartX && mousePos.x < g_topLandEndX) {
            ExpandTerritory(gs);
        } else if (mousePos.x < g_topPopStartX) {
            ui.activePanel = (ui.activePanel == PANEL_ECONOMY) ? PANEL_NONE : PANEL_ECONOMY;
            ui.showBuildMenu = false;
        }
        return;
    }

    // 2.5. Interactive Tutorial Coach Card Clicks
    if (HandleTutorialPanelClick(gs, ui, mousePos)) return;

    // 3. Right Compact Outliner
    const int outX = GetOutlinerX();
    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)(outX + OUTLINER_W - 34), (float)(OUTLINER_Y + 6), 28.0f, 26.0f })) {
        ui.outlinerCollapsed = !ui.outlinerCollapsed;
        PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return;
    }
    if (!ui.outlinerCollapsed &&
        CheckCollisionPointRec(mousePos, Rectangle{ (float)outX, (float)OUTLINER_Y, (float)OUTLINER_W, (float)OUTLINER_FULL_H })) {
        if (mousePos.y >= OUTLINER_Y + 40 && mousePos.y < OUTLINER_Y + 90) {
            if (gs.onboardingStage > 0) { ui.showTutorialPanel = true; ui.tutorialMinimized = false; }
            else { ui.activePanel = PANEL_TOWNHALL; ui.showBuildMenu = false; }
        } else if (mousePos.y >= OUTLINER_Y + 90 && mousePos.y < OUTLINER_Y + 122) {
            ui.activePanel = PANEL_QUESTS; ui.showBuildMenu = false;
        } else if (mousePos.y >= OUTLINER_Y + 136 && mousePos.y < OUTLINER_Y + 252) {
            int idx = (int)((mousePos.y - (OUTLINER_Y + 144)) / 35.0f);
            if (idx >= 0 && idx < (int)gs.dungeons.size()) {
                const Dungeon& d = gs.dungeons[idx];
                if (gs.fogEnabled && !ui.devMode && !IsTileExplored(gs, d.x, d.y)) {
                    ShowBanner(gs, TR("미탐색 던전입니다. 궁수 정찰이나 망루 건설로 시야를 확보하세요!",
                                      "Unexplored dungeon. Scout with Archers or build a Watchtower first!"), COLOR_WARMTH, 3.0f);
                } else {
                    ClearInspectSelection(ui);
                    ui.selectedDungeonId = d.id;
                    ui.activePanel = PANEL_DUNGEON;
                    ui.showBuildMenu = false;
                }
            }
        } else if (mousePos.y >= OUTLINER_Y + 254) {
            ui.activePanel = PANEL_MILITARY; ui.showBuildMenu = false;
        }
        return;
    }

    // 4. Bottom Unified Minimal Toolbar (10 items) + RTS Control Group / Bookmark Strip
    const int dockX = GetDockX();
    const int dockY = GetDockY();
    if (!ui.showBuildMenu) {
        bool hasStrip = ui.commandMode;
        for (int k = 0; k < 4 && !hasStrip; ++k) {
            if (!ui.controlGroups[k].empty() || ui.hasCamBookmark[k]) hasStrip = true;
        }
        if (hasStrip && CheckCollisionPointRec(mousePos, Rectangle{ (float)dockX, (float)(dockY - 28), 440.0f, 24.0f })) {
            float sx = (float)dockX + 2.0f;
            float sy = (float)(dockY - 28);
            for (int g = 0; g < 4; ++g) {
                Rectangle gr = { sx + g * 56.0f, sy, 52.0f, 22.0f };
                if (CheckCollisionPointRec(mousePos, gr) && !ui.controlGroups[g].empty()) {
                    ClearTroopSelection(gs);
                    float cx = 0.0f, cy = 0.0f;
                    int matched = 0;
                    for (int uid : ui.controlGroups[g]) {
                        int idx = FindNpcById(gs, uid);
                        if (idx >= 0 && (gs.npcs[idx].isMilitia || gs.npcs[idx].isHiredMerc || gs.npcs[idx].isLord)) {
                            gs.npcs[idx].isSelected = true;
                            cx += gs.npcs[idx].gridPos.x;
                            cy += gs.npcs[idx].gridPos.y;
                            matched++;
                        }
                    }
                    if (matched > 0) {
                        ui.commandMode = true;
                        ui.minimapJumpTarget = Vector2{ cx / (float)matched, cy / (float)matched };
                        PlayUiSfx(SFX_UI_CLICK, 0.8f);
                    }
                    return;
                }
            }
            for (int b = 0; b < 4; ++b) {
                Rectangle br = { sx + 236.0f + b * 48.0f, sy, 44.0f, 22.0f };
                if (CheckCollisionPointRec(mousePos, br) && ui.hasCamBookmark[b]) {
                    ui.minimapJumpTarget = GetCartesianCoords(ui.camBookmarks[b]);
                    PlayUiSfx(SFX_UI_CLICK, 0.75f);
                    return;
                }
            }
            return;
        }
    }
    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)dockX, (float)dockY, (float)DOCK_W, (float)DOCK_H })) {
        for (int i = 0; i < DOCK_COUNT; ++i) {
            Rectangle ir = { (float)(dockX + 8 + i * DOCK_ITEM_W), (float)(dockY + 4), (float)(DOCK_ITEM_W - 2), (float)(DOCK_H - 8) };
            if (CheckCollisionPointRec(mousePos, ir)) {
                PlayUiSfx(SFX_UI_CLICK, 0.8f);
                if (i == 0) {
                    ui.showBuildMenu = !ui.showBuildMenu;
                    if (ui.showBuildMenu) { ClearInspectSelection(ui); ui.commandMode = false; ClearTroopSelection(gs); }
                } else if (i == 1) {
                    ui.commandMode = !ui.commandMode;
                    if (ui.commandMode) ui.showBuildMenu = false;
                    else ClearTroopSelection(gs);
                } else if (i == 2) {
                    ui.activePanel = (ui.activePanel == PANEL_QUESTS) ? PANEL_NONE : PANEL_QUESTS;
                    ui.showBuildMenu = false;
                } else if (i == 3) {
                    ui.activePanel = (ui.activePanel == PANEL_MILITARY) ? PANEL_NONE : PANEL_MILITARY;
                    ui.showBuildMenu = false;
                } else if (i == 4) {
                    ui.activePanel = (ui.activePanel == PANEL_ECONOMY) ? PANEL_NONE : PANEL_ECONOMY;
                    ui.showBuildMenu = false;
                } else if (i == 5) {
                    ui.activePanel = (ui.activePanel == PANEL_POPULATION) ? PANEL_NONE : PANEL_POPULATION;
                    ui.showBuildMenu = false;
                } else if (i == 6) {
                    ui.activePanel = (ui.activePanel == PANEL_TOWNHALL) ? PANEL_NONE : PANEL_TOWNHALL;
                    ui.showBuildMenu = false;
                } else if (i == 7) {
                    ui.activePanel = (ui.activePanel == PANEL_PLAZA) ? PANEL_NONE : PANEL_PLAZA;
                    ui.showBuildMenu = false;
                } else if (i == 8) {
                    ui.activePanel = (ui.activePanel == PANEL_CHRONICLE) ? PANEL_NONE : PANEL_CHRONICLE;
                    ui.showBuildMenu = false;
                } else if (i == 9) {
                    ui.activePanel = (ui.activePanel == PANEL_CAMPAIGN) ? PANEL_NONE : PANEL_CAMPAIGN;
                    ui.showBuildMenu = false;
                } else if (i == 10) {
                    ExpandTerritory(gs);
                }
                return;
            }
        }
        return;
    }

    // 5. Bottom-Right Toast Dismissal
    auto toasts = CollectActiveToasts(gs, ui);
    for (int i = 0; i < (int)toasts.size(); ++i) {
        if (CheckCollisionPointRec(mousePos, GetToastRect(i, (int)toasts.size(), ui.showBuildMenu))) {
            if (toasts[i].id == 1) gs.bannerTimer = 0.0f;
            else if (toasts[i].id == 2) gs.taxNotifyTimer = 0.0f;
            else if (toasts[i].id == 3) gs.deceasedNotifyTimer = 0.0f;
            return;
        }
    }

    // 5.5. Bottom-Right Interactive Minimap & 4-Lens Selector
    const int mmX = GetMinimapX();
    const int mmY = GetMinimapY();
    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)mmX, (float)mmY, (float)MM_W, (float)MM_H })) {
        Rectangle mapR = GetMinimapCanvasRect();
        if (CheckCollisionPointRec(mousePos, mapR)) {
            ui.minimapJumpTarget = MinimapPointToGrid(mousePos);
            return;
        }
        for (int l = 0; l < 4; ++l) {
            Rectangle lr = { (float)(mmX + 6 + l * 46), (float)(mmY + 166), 44.0f, 22.0f };
            if (CheckCollisionPointRec(mousePos, lr)) {
                HeatmapLens target = (HeatmapLens)(l + 1);
                ui.activeLens = (ui.activeLens == target) ? LENS_NONE : target;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                return;
            }
        }
        return;
    }

    // 6. Left Side Drawer Interactions (13 Panels, scaled consistently)
    if (ui.activePanel != PANEL_NONE && CheckCollisionPointRec(mousePos, GetScaledDrawerRect())) {
        HandleDrawerInteractions(gs, ui, mousePos);
        return;
    }

    // 7. Bottom Minimal Build Drawer
    const int menuX = GetMenuX();
    const int menuY = GetMenuY();
    if (ui.showBuildMenu && CheckCollisionPointRec(mousePos, Rectangle{ (float)menuX, (float)menuY, (float)MENU_W, (float)MENU_H })) {
        for (int t = 0; t < 3; ++t) {
            Rectangle tr = { (float)(menuX + 14 + t * 148), (float)(menuY + 8), 140.0f, 32.0f };
            if (CheckCollisionPointRec(mousePos, tr)) {
                ui.buildCategory = t + 1;
                ui.selectedType = (t == 0) ? TOWN_HALL : (t == 1 ? WOODCUTTER : PEASANT_HUT);
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                return;
            }
        }
        BuildingType cat1[6] = { TOWN_HALL, TOWN_SQUARE, WATCHTOWER, WARD_PYLON, ROAD, FENCE };
        BuildingType cat2[3] = { WOODCUTTER, FARMLAND, BLACKSMITH };
        BuildingType cat3[5] = { PEASANT_HUT, ADVENTURER_LODGING, TAVERN, MEMORIAL, INFIRMARY };
        BuildingType* arr = (ui.buildCategory == 1) ? cat1 : (ui.buildCategory == 2 ? cat2 : cat3);
        int cnt = (ui.buildCategory == 1) ? 6 : (ui.buildCategory == 2 ? 3 : 5);
        int gap = 10;
        int cardW = (MENU_W - 28 - gap * (cnt - 1)) / cnt;
        int sx = menuX + 14;
        int sy = menuY + 52;
        for (int i = 0; i < cnt; ++i) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)(sx + i * (cardW + gap)), (float)sy, (float)cardW, 104.0f })) {
                ui.selectedType = arr[i];
                ui.commandMode = false;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                return;
            }
        }
    }
}

// ============================================================================
// HUD & PANELS RENDERING (ENLARGED MINIMAL MATTE CHARCOAL)
// ============================================================================
void DrawHUDAndPanels(const GameState& gs, const UIState& ui, Vector2 mousePos) {
    const EconomyConfig& ec = GetConfig().economy;

    int militiaCnt = 0, advCnt = 0, guardCnt = 0;
    for (const auto& n : gs.npcs) {
        if (n.isMilitia) militiaCnt++;
        if (n.isAdventurer) advCnt++;
        if (n.isGuard) guardCnt++;
    }

    // =========================================================================
    // 1. ENLARGED EDGE-TO-EDGE TOP BAR (46px, crisp readable typography)
    // =========================================================================
    const int vw = GetUiW();
    const int vh = GetUiH();
    const float rxOff = (float)(vw - SCREEN_WIDTH);
    DrawRectangle(0, 0, vw, TOPBAR_H, COL_SURFACE_BAR);
    DrawLineEx(Vector2{ 0.0f, (float)TOPBAR_H }, Vector2{ (float)vw, (float)TOPBAR_H }, 1.0f, COL_HAIRLINE);

    // Sector & Biome badge
    std::string secTag = (GetLanguage() == LANG_KO)
        ? (std::to_string(gs.frontierSector) + "구역·" + GetBiomeShortName(gs.currentBiome))
        : ("S" + std::to_string(gs.frontierSector) + "·" + GetBiomeShortName(gs.currentBiome));
    Rectangle secR = { 10.0f, 7.0f, 98.0f, 32.0f };
    DrawFlatButton(secR, secTag.c_str(), CheckCollisionPointRec(mousePos, secR), ui.activePanel == PANEL_CAMPAIGN, false, false, 13.5f);

    // Clean inline resource counters with 20x20 pixel icons & dynamic collision-free spacing
    const GameAssets& as = GetAssets();
    float resCursor = 116.0f;
    auto drawRes = [&](const Texture2D& ic, const char* lbl, const std::string& val, Color valCol) {
        float tx = resCursor;
        if (ic.id > 0) {
            DrawTexturePro(ic, Rectangle{ 0, 0, (float)ic.width, (float)ic.height },
                           Rectangle{ tx, 13.0f, 20.0f, 20.0f }, Vector2{ 0, 0 }, 0.0f, WHITE);
            tx += 23.0f;
        }
        DrawTextUI(lbl, tx, 15.0f, 13.5f, COLOR_TEXT_MUTED);
        Vector2 lw = MeasureTextUI(lbl, 13.5f, false);
        DrawTextBold(val.c_str(), tx + lw.x + 4.0f, 13.5f, 15.5f, valCol);
        Vector2 vwSz = MeasureTextUI(val.c_str(), 15.5f, true);
        resCursor = tx + lw.x + 4.0f + vwSz.x + 14.0f;
    };

    int totalFood = gs.townMeat + gs.townPlant;
    int civCntTop = GetCivilianCount(gs);
    int hutCapTop = GetTotalHousingCapacity(gs);
    int innCapTop = GetInnCapacity(gs);
    drawRes(as.icGold, TR("금", "G"), std::to_string(gs.gold) + "g", (gs.econ.lastDayNet >= 0) ? COLOR_GOLD : GetSemanticBadColor());
    drawRes(as.icFood, TR("식", "F"), std::to_string(totalFood), (totalFood < 30) ? GetSemanticBadColor() : COLOR_TEXT_LIGHT);
    drawRes(as.icWood, TR("목", "W"), std::to_string(gs.townFirewood), (gs.townFirewood < 15) ? GetSemanticBadColor() : COLOR_TEXT_LIGHT);

    g_topPopStartX = resCursor - 6.0f;
    drawRes(as.icPop, TR("주민", "Civ"), std::to_string(civCntTop) + "/" + std::to_string(hutCapTop),
            (gs.emigrationWarningDays >= 2 || civCntTop >= hutCapTop) ? GetSemanticBadColor() : COLOR_TEXT_LIGHT);
    if (innCapTop > 0 || advCnt > 0) {
        drawRes(Texture2D{}, TR("모험가", "Hero"), std::to_string(advCnt) + "/" + std::to_string(innCapTop), COLOR_INN);
    }
    g_topPopEndX = resCursor - 6.0f;

    g_topArmsStartX = g_topPopEndX;
    drawRes(as.icArms, TR("장", "A"), std::to_string(gs.townWeapons) + "/" + std::to_string(gs.townRareWeapons), COLOR_TEXT_LIGHT);
    g_topLandStartX = resCursor - 6.0f;
    drawRes(as.icLand, TR("토", "L"), "Lv" + std::to_string(gs.territoryLevel), COLOR_TEXT_LIGHT);
    g_topLandEndX = resCursor;

    // Subtle inline alert chips
    auto alerts = GetAlertChips(gs);
    for (const auto& al : alerts) {
        if (al.rect.x < resCursor + 4.0f) continue;
        bool hov = CheckCollisionPointRec(mousePos, al.rect);
        DrawRectangleRounded(al.rect, 0.25f, 4, hov ? Color{ 44, 34, 34, 244 } : Color{ 26, 27, 31, 232 });
        DrawRectangleRoundedLinesEx(al.rect, 0.25f, 4, 1.0f, Color{ al.accent.r, al.accent.g, al.accent.b, 125 });
        DrawCircle((int)al.rect.x + 11, (int)(al.rect.y + al.rect.height * 0.5f), 3.2f, al.accent);
        DrawTextUI(al.label, al.rect.x + 19.0f, al.rect.y + 6.0f, 13.5f, al.accent);
    }

    // Right Date / Clock & Inline Time Controls
    float dayDur = fmaxf(1.0f, GetConfig().sim.dayDuration);
    float gameHourDisp = (gs.dayTimer / dayDur) * 24.0f;
    int gameH = (int)gameHourDisp % 24;
    int gameM = (int)((gameHourDisp - (int)gameHourDisp) * 60.0f);
    std::string clkStr = std::string(GetSeasonName(gs.currentSeason)) + " " + std::to_string(gs.currentDay) +
                         (GetLanguage() == LANG_KO ? "일" : "d") +
                         ((gs.currentWeather != WEATHER_CLEAR) ? (std::string(" · ") + GetWeatherName(gs.currentWeather)) : "") +
                         " · " +
                         (gameH < 10 ? "0" : "") + std::to_string(gameH) + ":" +
                         (gameM < 10 ? "0" : "") + std::to_string(gameM);
    Color clkCol = ui.isTimePaused ? COLOR_GOLD : ((gameHourDisp >= 22.0f || gameHourDisp < 5.0f) ? COLOR_WARMTH : COLOR_TEXT_LIGHT);
    Vector2 clkSz = MeasureTextUI(clkStr.c_str(), 14.5f, false);
    float clkLeftX = (966.0f + rxOff) - clkSz.x;
    DrawTextUI(clkStr.c_str(), clkLeftX, 13.5f, 14.5f, clkCol);
    // Subtle 3px day progress hair aligned directly under the clock
    float dayProg = fminf(1.0f, gs.dayTimer / dayDur);
    DrawRectangle((int)clkLeftX, TOPBAR_H - 3, (int)clkSz.x, 3, COL_TRACK);
    DrawRectangle((int)clkLeftX, TOPBAR_H - 3, (int)(clkSz.x * dayProg), 3, Color{ 214, 184, 122, 175 });

    Rectangle playR = { 976.0f + rxOff, 7.0f, 34.0f, 32.0f };
    bool playHov = CheckCollisionPointRec(mousePos, playR);
    DrawFlatButton(playR, "", playHov, ui.isTimePaused, false, false, 13.5f);
    if (ui.isTimePaused) {
        DrawTriangle(Vector2{ 989.0f + rxOff, 15.0f }, Vector2{ 989.0f + rxOff, 31.0f }, Vector2{ 1000.0f + rxOff, 23.0f }, COLOR_GOLD);
    } else {
        DrawRectangle((int)(988.0f + rxOff), 16, 4, 14, COLOR_TEXT_LIGHT);
        DrawRectangle((int)(995.0f + rxOff), 16, 4, 14, COLOR_TEXT_LIGHT);
    }

    Rectangle spdMinus = { 1016.0f + rxOff, 7.0f, 26.0f, 32.0f };
    Rectangle spdValR  = { 1044.0f + rxOff, 7.0f, 38.0f, 32.0f };
    Rectangle spdPlus  = { 1084.0f + rxOff, 7.0f, 26.0f, 32.0f };
    std::string spdTxt = std::to_string((int)GetSpeedMultiplier(ui.speedStep)) + "x";
    DrawFlatButton(spdMinus, "-", CheckCollisionPointRec(mousePos, spdMinus), false, false, ui.speedStep <= 1, 15.0f);
    DrawFlatButton(spdValR, spdTxt.c_str(), CheckCollisionPointRec(mousePos, spdValR), !ui.isTimePaused && ui.speedStep > 1, false, false, 14.0f);
    DrawFlatButton(spdPlus, "+", CheckCollisionPointRec(mousePos, spdPlus), false, false, ui.speedStep >= 5, 15.0f);

    // Quick 1-click Audio Mute Toggle icon button (enlarged 32x32)
    Rectangle muteR = { 1118.0f + rxOff, 7.0f, 32.0f, 32.0f };
    DrawFlatButton(muteR, "", CheckCollisionPointRec(mousePos, muteR), false, ui.settings.muted, false, 13.0f);
    Color spkCol = ui.settings.muted ? COLOR_HEALTH : COLOR_TEXT_LIGHT;
    float sx0 = 1125.0f + rxOff;
    DrawRectangle((int)sx0, 19, 5, 8, spkCol);
    // Counter-clockwise winding (screen Y-down): left-mid -> bottom-right -> top-right
    DrawTriangle(Vector2{ sx0 + 3.0f, 23.0f }, Vector2{ sx0 + 10.0f, 30.0f }, Vector2{ sx0 + 10.0f, 16.0f }, spkCol);
    if (ui.settings.muted) {
        DrawLineEx(Vector2{ sx0 + 12.0f, 18.0f }, Vector2{ sx0 + 18.0f, 28.0f }, 1.8f, COLOR_HEALTH);
        DrawLineEx(Vector2{ sx0 + 18.0f, 18.0f }, Vector2{ sx0 + 12.0f, 28.0f }, 1.8f, COLOR_HEALTH);
    } else {
        DrawLineEx(Vector2{ sx0 + 13.0f, 19.0f }, Vector2{ sx0 + 13.0f, 27.0f }, 1.7f, COLOR_GOLD);
        DrawLineEx(Vector2{ sx0 + 17.0f, 17.0f }, Vector2{ sx0 + 17.0f, 29.0f }, 1.7f, COLOR_GOLD);
    }

    // Quick Tutorial & 4-Tab Guide Button (?)
    Rectangle helpR = { 1156.0f + rxOff, 7.0f, 32.0f, 32.0f };
    DrawFlatButton(helpR, "?", CheckCollisionPointRec(mousePos, helpR), ui.showControlsModal || ui.showTutorialPanel, false, false, 16.0f, COLOR_GOLD);

    Rectangle langR = { 1194.0f + rxOff, 7.0f, 36.0f, 32.0f };
    DrawFlatButton(langR, (GetLanguage() == LANG_KO) ? "한" : "EN", CheckCollisionPointRec(mousePos, langR), false, false, false, 14.0f);

    Rectangle menuR = { 1236.0f + rxOff, 7.0f, 34.0f, 32.0f };
    DrawFlatButton(menuR, "", CheckCollisionPointRec(mousePos, menuR), ui.showPauseMenu);
    for (int l = 0; l < 3; ++l) {
        DrawLineEx(Vector2{ 1245.0f + rxOff, 17.0f + l * 6.0f }, Vector2{ 1261.0f + rxOff, 17.0f + l * 6.0f }, 1.8f, COLOR_TEXT_LIGHT);
    }

    // Quiet Paused / Dev strip below top bar
    if (ui.isTimePaused && !ui.showPauseMenu && !ui.showSettingsModal && !ui.showControlsModal && !ui.showTutorialPanel) {
        DrawTextPill(TR("일시정지 · Space", "Paused · Space"), (float)vw * 0.5f, 58.0f, 14.0f, COLOR_GOLD, Color{ 16, 18, 21, 244 });
    }
    if (ui.devMode) {
        DrawTextPill(TR("DEV: [T]15x · [Y]계절 · [G]+1000g", "DEV: [T]15x · [Y]Season · [G]+1000g"),
                     (float)vw * 0.5f, (ui.isTimePaused && !ui.showPauseMenu && !ui.showTutorialPanel) ? 88.0f : 58.0f,
                     13.0f, COLOR_HUNGER, Color{ 28, 22, 20, 240 });
    }

    // M5-2 Top-Center Heatmap Legend & Live Hover Tile Diagnostic Pill
    if (ui.activeLens != LENS_NONE && !ui.showPauseMenu && !ui.showSettingsModal && !ui.showControlsModal && !ui.showSaveModal) {
        float ly = 52.0f;
        if (ui.isTimePaused && !ui.showTutorialPanel) ly += 30.0f;
        if (ui.devMode) ly += 30.0f;
        float lw = 600.0f, lx = ((float)vw - lw) * 0.5f;
        Rectangle legR = { lx, ly, lw, 30.0f };
        DrawRectangleRounded(legR, 0.28f, 6, Color{ 15, 17, 20, 244 });
        DrawRectangleRoundedLinesEx(legR, 0.28f, 6, 1.0f, Color{ 214, 184, 122, 110 });

        std::string lHead = std::string(TR("렌즈: ", "Lens: ")) + GetHeatmapLensName(ui.activeLens);
        DrawTextBold(lHead.c_str(), lx + 12.0f, ly + 7.0f, 13.0f, COLOR_GOLD);

        Color swCol[3]{};
        const char* swTxt[3]{};
        if (ui.activeLens == LENS_WARMTH) {
            swCol[0] = Color{ 242, 152, 56, 255 };  swTxt[0] = TR("온기 결계", "Thermal");
            swCol[1] = Color{ 214, 184, 122, 255 }; swTxt[1] = TR("난방 주거", "Heated");
            swCol[2] = Color{ 82, 154, 228, 255 };  swTxt[2] = TR("한파 위험", "Cold");
        } else if (ui.activeLens == LENS_DEFENSE) {
            swCol[0] = Color{ 84, 176, 240, 255 };  swTxt[0] = TR("망루 사거리", "Tower");
            swCol[1] = Color{ 196, 128, 245, 255 }; swTxt[1] = TR("방어 결계", "Ward");
            swCol[2] = GetSemanticEnemyColor();     swTxt[2] = TR("위협 구역", "Threat");
        } else if (ui.activeLens == LENS_WEALTH) {
            swCol[0] = COLOR_GOLD;                  swTxt[0] = TR("부유 200g+", "Rich");
            swCol[1] = GetSemanticGoodColor();      swTxt[1] = TR("안정 80g+", "Stable");
            swCol[2] = GetSemanticBadColor();       swTxt[2] = TR("빈곤", "Poor");
        } else {
            swCol[0] = GetSemanticGoodColor();      swTxt[0] = TR("여력", "Open");
            swCol[1] = COLOR_GOLD;                  swTxt[1] = TR("만원", "Full");
            swCol[2] = GetSemanticBadColor();       swTxt[2] = TR("공석", "Idle");
        }
        float sx = lx + 104.0f;
        for (int s = 0; s < 3; ++s) {
            DrawRectangle((int)sx, (int)(ly + 9.0f), 9, 9, swCol[s]);
            DrawTextUI(swTxt[s], sx + 13.0f, ly + 7.0f, 11.5f, COLOR_TEXT_LIGHT);
            sx += 82.0f;
        }

        // Live Hover Tile Diagnostic on Right Side
        std::string diag = TR("[H] 전환 · 타일 가리키기", "[H] Cycle · Hover tile");
        Color dCol = COLOR_TEXT_MUTED;
        if (ui.hoverGridX >= 0 && ui.hoverGridX < GRID_SIZE &&
            ui.hoverGridY >= 0 && ui.hoverGridY < GRID_SIZE) {
            int hx = ui.hoverGridX, hy = ui.hoverGridY;
            const Building& hb = gs.grid[hy][hx];
            std::string coord = "(" + std::to_string(hx) + "," + std::to_string(hy) + ") ";
            if (gs.fogEnabled && !ui.devMode && gs.fogGrid[hy][hx] == 0) {
                diag = coord + TR("미탐색 구역", "Unexplored Area");
                dCol = COLOR_TEXT_MUTED;
            } else if (ui.activeLens == LENS_WARMTH) {
                bool therm = IsTileUnderWard(gs, (float)hx, (float)hy, WARD_THERMAL);
                bool hearth = (hb.type == PEASANT_HUT && hb.backyard == BACKYARD_HEARTH);
                diag = coord + (therm ? TR("보온 결계 보호", "Thermal Ward")
                              : (hearth ? TR("난방 별채 안전", "Heated Home")
                                        : (gs.currentSeason == WINTER ? TR("동상 노출 구역", "Frostbite Risk")
                                                                      : TR("기온 보통", "Temperate"))));
                dCol = (therm || hearth) ? COLOR_GOLD : (gs.currentSeason == WINTER ? COLOR_WARMTH : COLOR_TEXT_LIGHT);
            } else if (ui.activeLens == LENS_DEFENSE) {
                float effWtR = fmaxf(3.0f, GetConfig().combat.watchtower.range - ((gs.currentWeather == WEATHER_BLIZZARD) ? 1.5f : 0.0f));
                bool inWt = false;
                for (int wy = 0; wy < GRID_SIZE && !inWt; ++wy)
                    for (int wx = 0; wx < GRID_SIZE && !inWt; ++wx)
                        if (gs.grid[wy][wx].type == WATCHTOWER && !gs.grid[wy][wx].isRuined &&
                            GridDist((float)hx, (float)hy, (float)wx, (float)wy) <= effWtR) inWt = true;
                bool inWard = IsTileUnderWard(gs, (float)hx, (float)hy, WARD_SNARE) ||
                              IsTileUnderWard(gs, (float)hx, (float)hy, WARD_SANCTIFIED);
                bool threat = false;
                for (const auto& mon : gs.monsters) {
                    int mgx = ClampGridCoord((int)floorf(mon.gridPos.x + 0.5f));
                    int mgy = ClampGridCoord((int)floorf(mon.gridPos.y + 0.5f));
                    if (gs.fogEnabled && !ui.devMode && !IsTileVisible(gs, mgx, mgy)) continue;
                    if (GridDist((float)hx, (float)hy, mon.gridPos.x, mon.gridPos.y) <= 4.0f) { threat = true; break; }
                }
                diag = coord + (threat ? TR("몬스터 위협!", "Monster Threat!")
                              : (inWt && inWard ? TR("망루+결계 이중방어", "Tower + Ward")
                              : (inWard ? TR("결계 보호 구역", "Ward Protected")
                              : (inWt ? TR("망루 사거리 내", "In Tower Range")
                                      : TR("무방비 구역", "Unprotected")))));
                dCol = threat ? GetSemanticBadColor() : ((inWt || inWard) ? GetSemanticGoodColor() : COLOR_TEXT_MUTED);
            } else if (ui.activeLens == LENS_WEALTH) {
                if (hb.type == PEASANT_HUT) {
                    float fg = GetHouseFamiliesGold(gs, hx, hy);
                    diag = coord + TR("가문 재산 ", "Family ") + std::to_string((int)fg) + "g";
                    dCol = (fg >= 200.0f) ? COLOR_GOLD : ((fg >= 80.0f) ? GetSemanticGoodColor() : GetSemanticBadColor());
                } else {
                    diag = coord + GetBuildingName(hb.type);
                    dCol = COLOR_TEXT_LIGHT;
                }
            } else {
                if (hb.type == FARMLAND || hb.type == WOODCUTTER || hb.type == BLACKSMITH) {
                    int cw = CountAssignedWorkers(gs, hx, hy);
                    int mw = GetBuildingMaxWorkers(hb);
                    diag = coord + std::string(GetBuildingName(hb.type)) + " " +
                           std::to_string(cw) + "/" + std::to_string(mw);
                    if (hb.type == FARMLAND && hb.farmState == 1) {
                        diag += TR(" (생장)", " (Growing)");
                        dCol = GetSemanticGoodColor();
                    } else {
                        dCol = (cw >= mw && mw > 0) ? COLOR_GOLD : ((cw > 0) ? GetSemanticGoodColor() : GetSemanticBadColor());
                    }
                } else {
                    diag = coord + GetBuildingName(hb.type);
                    dCol = COLOR_TEXT_LIGHT;
                }
            }
        }
        DrawTextRight(diag.c_str(), lx + lw - 12.0f, ly + 7.0f, 11.5f, dCol);
    }

    // =========================================================================
    // 2. ENLARGED COLLAPSIBLE RIGHT STATUS STRIP
    // =========================================================================
    const int outX = GetOutlinerX();
    float outH = ui.outlinerCollapsed ? (float)OUTLINER_HDR_H : (float)OUTLINER_FULL_H;
    Rectangle outR = { (float)outX, (float)OUTLINER_Y, (float)OUTLINER_W, outH };
    DrawRectangleRounded(outR, 0.04f, 5, Color{ 16, 18, 21, 242 });
    DrawRectangleRoundedLinesEx(outR, 0.04f, 5, 1.0f, COL_HAIRLINE);

    DrawTextBold(TR("개척 현황", "Frontier"), outX + 14.0f, OUTLINER_Y + 9.0f, 16.0f, COLOR_TEXT_LIGHT);
    Rectangle colBtn = { (float)(outX + OUTLINER_W - 34), (float)(OUTLINER_Y + 6), 28.0f, 26.0f };
    if (CheckCollisionPointRec(mousePos, colBtn)) {
        DrawRectangleRounded(colBtn, 0.2f, 4, Color{ 255, 255, 255, 16 });
    }
    DrawTextCentered(ui.outlinerCollapsed ? "+" : "–", colBtn, 17.0f, COLOR_TEXT_MUTED, true, false);

    if (!ui.outlinerCollapsed) {
        DrawDivider((float)outX + 12.0f, (float)OUTLINER_Y + 38.0f, (float)OUTLINER_W - 24.0f);

        std::string stageStr = (gs.onboardingStage > 0)
            ? std::string(GetOnboardingStageText(gs.onboardingStage))
            : (gs.ruleset.challenge != CHALLENGE_NONE && !gs.challengeCompleted && !gs.challengeFailed
                   ? (std::string(GetChallengeName(gs.ruleset.challenge)) + " · " +
                      (gs.ruleset.challenge == CHALLENGE_ENDLESS_WINTER ? (std::to_string(gs.totalDaysElapsed) + "/60d")
                       : (gs.ruleset.challenge == CHALLENGE_BLOOD_MOON ? (TR("침공 ", "W ") + std::to_string(gs.invasionsRepelled) + "/4")
                       : (gs.ruleset.challenge == CHALLENGE_IRON_TREASURY ? (TR("차관 ", "Debt ") + std::to_string(gs.imperialLoanDebt) + "g")
                                                                          : TR("무징집 1구역", "Guild S1")))))
                   : (std::to_string(gs.campaignStage) + TR("단계 · ", "/3 · ") +
                      ((gs.campaignStage == 1) ? TR("벌목·밭·여관·인구7", "Wood, Farm, Inn, Pop7")
                       : (gs.campaignStage == 2) ? TR("영토Lv2·대장간", "Land Lv2 & Smith")
                       : (gs.campaignStage == 3) ? TR("영토Lv3·던전 3곳", "Land Lv3 & 3 Dungeons")
                                                 : TR("다음 구역 진출", "Advance Sector"))));
        DrawTextUI(TR("목표", "Objective"), outX + 14.0f, OUTLINER_Y + 44.0f, 13.0f, COLOR_TEXT_MUTED);
        DrawTextBold(FitTextToWidth(stageStr, (float)OUTLINER_W - 28.0f, 14.0f).c_str(), outX + 14.0f, OUTLINER_Y + 63.0f, 14.0f, COLOR_GOLD);

        // Latest active quest (1 concise line)
        std::string qLine = TR("활성 의뢰 없음 [Q]", "No active quest [Q]");
        Color qCol = COLOR_TEXT_MUTED;
        for (int qi = (int)gs.quests.size() - 1; qi >= 0; --qi) {
            if (gs.quests[qi].active || !gs.quests[qi].completed) {
                qLine = gs.quests[qi].title + " (" + std::to_string(gs.quests[qi].progress) + "/" + std::to_string(gs.quests[qi].targetCount) + ")";
                qCol = COLOR_TEXT_LIGHT;
                break;
            }
        }
        DrawTextUI(FitTextToWidth(qLine, (float)OUTLINER_W - 28.0f, 13.5f).c_str(), outX + 14.0f, OUTLINER_Y + 93.0f, 13.5f, qCol);

        DrawDivider((float)outX + 12.0f, (float)OUTLINER_Y + 118.0f, (float)OUTLINER_W - 24.0f);
        DrawTextUI(TR("던전", "Dungeons"), outX + 14.0f, OUTLINER_Y + 125.0f, 13.0f, COLOR_TEXT_MUTED);
        for (size_t di = 0; di < gs.dungeons.size() && di < 3; ++di) {
            const Dungeon& d = gs.dungeons[di];
            float dy = (float)OUTLINER_Y + 146.0f + di * 35.0f;
            bool explored = (!gs.fogEnabled || ui.devMode || IsTileExplored(gs, d.x, d.y));
            bool dSel = (ui.activePanel == PANEL_DUNGEON && ui.selectedDungeonId == d.id);
            if (!explored) {
                DrawTextUI(TR("??? (미탐색 · 정찰 필요)", "??? (Unexplored · Scout)"), outX + 14.0f, dy, 13.0f, COLOR_TEXT_MUTED);
                DrawThinBar(Rectangle{ (float)outX + 14.0f, dy + 20.0f, (float)OUTLINER_W - 28.0f, 6.0f },
                            0.0f, COLOR_TEXT_MUTED);
            } else {
                DrawTextUI(GetDungeonDisplayName(d).c_str(), outX + 14.0f, dy, 14.0f,
                           dSel ? COLOR_GOLD : (d.cleared ? COLOR_TEXT_MUTED : COLOR_TEXT_LIGHT));
                float hpRatio = d.cleared ? 1.0f : fmaxf(0.04f, fminf(1.0f, d.health / fmaxf(1.0f, d.maxHealth)));
                DrawThinBar(Rectangle{ (float)outX + 14.0f, dy + 20.0f, (float)OUTLINER_W - 28.0f, 6.0f },
                            hpRatio, d.cleared ? GetSemanticGoodColor() : GetSemanticBadColor());
            }
        }

        DrawDivider((float)outX + 12.0f, (float)OUTLINER_Y + 254.0f, (float)OUTLINER_W - 24.0f);
        std::string fLine = (GetLanguage() == LANG_KO)
            ? ("경비 " + std::to_string(guardCnt) + " · 징집 " + std::to_string(militiaCnt) + " · 용병 " + std::to_string(advCnt) +
               (gs.lordDeployed ? " · 영주" : ""))
            : ("Guard " + std::to_string(guardCnt) + " · Mil " + std::to_string(militiaCnt) + " · Adv " + std::to_string(advCnt) +
               (gs.lordDeployed ? " · Lord" : ""));
        DrawTextUI(TR("병력", "Forces"), outX + 14.0f, OUTLINER_Y + 261.0f, 13.0f, COLOR_TEXT_MUTED);
        DrawTextBold(fLine.c_str(), outX + 14.0f, OUTLINER_Y + 280.0f, 14.0f, gs.invasionActive ? COLOR_HEALTH : COLOR_TEXT_LIGHT);
    }

    // =========================================================================
    // 2.5. BOTTOM-RIGHT INTERACTIVE MINIMAP & 4-LENS SELECTOR (T-19, T-32)
    // =========================================================================
    {
        const int mmX = GetMinimapX();
        const int mmMapX = GetMinimapMapX();
        const int mmY = GetMinimapY();
        const int mmMapY = GetMinimapMapY();
        Rectangle mmCard = { (float)mmX, (float)mmY, (float)MM_W, (float)MM_H };
        DrawRectangleRounded(mmCard, 0.04f, 5, Color{ 15, 17, 20, 240 });
        DrawRectangleRoundedLinesEx(mmCard, 0.04f, 5, 1.0f, COL_HAIRLINE);

        std::string mapHdr = std::string(TR("지도 ", "Map ")) + std::to_string(GetFogExploredPct(gs)) + "%";
        DrawTextBold(mapHdr.c_str(), (float)mmX + 10.0f, (float)mmY + 4.0f, 13.5f, COLOR_TEXT_LIGHT);
        std::string lensTag = std::string("[H] ") + GetHeatmapLensName(ui.activeLens);
        DrawTextRight(lensTag.c_str(), (float)(mmX + MM_W - 10), (float)mmY + 5.0f, 12.0f,
                      (ui.activeLens != LENS_NONE) ? COLOR_GOLD : COLOR_TEXT_MUTED, ui.activeLens != LENS_NONE);

        Rectangle mapR = { (float)mmMapX, (float)mmMapY, (float)MM_MAP_S, (float)MM_MAP_S };
        DrawRectangleRec(mapR, Color{ 20, 24, 24, 255 });

        float cell = (float)MM_MAP_S / (float)GRID_SIZE;
        // Safe territory boundary outline
        int minS = (gs.territoryLevel == 1) ? 14 : (gs.territoryLevel == 2 ? 7 : 0);
        int maxS = (gs.territoryLevel == 1) ? 25 : (gs.territoryLevel == 2 ? 32 : GRID_SIZE - 1);
        Rectangle safeR = {
            (float)mmMapX + minS * cell,
            (float)mmMapY + minS * cell,
            (maxS - minS + 1) * cell,
            (maxS - minS + 1) * cell
        };
        DrawRectangleRec(safeR, Color{ 34, 48, 38, 175 });
        DrawRectangleLinesEx(safeR, 1.0f, Color{ 214, 184, 122, 95 });

        // Grid buildings
        for (int gy = 0; gy < GRID_SIZE; ++gy) {
            for (int gx = 0; gx < GRID_SIZE; ++gx) {
                const Building& mb = gs.grid[gy][gx];
                if (mb.type == NONE) continue;
                Color mc = Color{ 90, 96, 102, 220 };
                if (mb.type == FOREST) mc = Color{ 38, 92, 46, 210 };
                else if (mb.type == ROAD || mb.type == TOWN_SQUARE) mc = Color{ 118, 122, 126, 180 };
                else if (mb.type == PEASANT_HUT) mc = Color{ 196, 138, 84, 245 };
                else if (mb.type == FARMLAND) mc = Color{ 138, 106, 62, 230 };
                else if (mb.type == WOODCUTTER) mc = Color{ 120, 168, 92, 240 };
                else if (mb.type == BLACKSMITH) mc = Color{ 206, 78, 76, 245 };
                else if (mb.type == TOWN_HALL) mc = Color{ 132, 184, 230, 255 };
                else if (mb.type == WATCHTOWER || mb.type == WARD_PYLON) mc = Color{ 164, 114, 224, 255 };
                else if (mb.type == INFIRMARY) mc = Color{ 98, 214, 152, 255 };
                else if (mb.type == FENCE) mc = Color{ 130, 126, 116, 175 };
                DrawRectangle((int)(mmMapX + gx * cell), (int)(mmMapY + gy * cell),
                              (int)ceilf(cell), (int)ceilf(cell), mc);
            }
        }
        // Watchtower & Ward Pylon Coverage Circles on Minimap
        float mmWtRange = fmaxf(3.0f, GetConfig().combat.watchtower.range - ((gs.currentWeather == WEATHER_BLIZZARD) ? 1.5f : 0.0f));
        for (int gy = 0; gy < GRID_SIZE; ++gy) {
            for (int gx = 0; gx < GRID_SIZE; ++gx) {
                const Building& mb = gs.grid[gy][gx];
                if (mb.isRuined) continue;
                if (mb.type == WATCHTOWER) {
                    DrawCircleLines((int)(mmMapX + gx * cell), (int)(mmMapY + gy * cell),
                                    mmWtRange * cell, Color{ 84, 176, 240, 85 });
                } else if (mb.type == WARD_PYLON && mb.wardEnabled && mb.wardFuel > 0.0f) {
                    Color wc = (mb.wardMode == WARD_THERMAL) ? Color{ 242, 162, 72, 115 }
                             : (mb.wardMode == WARD_SNARE ? Color{ 102, 198, 238, 115 } : Color{ 214, 146, 248, 115 });
                    DrawCircleLines((int)(mmMapX + gx * cell), (int)(mmMapY + gy * cell),
                                    GetWardEffectiveRadius(gs, mb.wardMode) * cell, wc);
                }
            }
        }
        // Dungeons (hidden until explored in Fog of War)
        for (const auto& dng : gs.dungeons) {
            if (gs.fogEnabled && !ui.devMode && !IsTileExplored(gs, dng.x, dng.y)) continue;
            Color dc = dng.cleared ? GetSemanticGoodColor() : Color{ 214, 72, 168, 255 };
            DrawRectangle((int)(mmMapX + dng.x * cell) - 1, (int)(mmMapY + dng.y * cell) - 1, 5, 5, dc);
        }
        // Fog of War Minimap Shroud / Unexplored Mask
        if (gs.fogEnabled && !ui.devMode) {
            int cSz = (int)ceilf(cell);
            for (int gy = 0; gy < GRID_SIZE; ++gy) {
                for (int gx = 0; gx < GRID_SIZE; ++gx) {
                    uint8_t fg = gs.fogGrid[gy][gx];
                    if (fg == 0) {
                        DrawRectangle((int)(mmMapX + gx * cell), (int)(mmMapY + gy * cell), cSz, cSz, Color{ 10, 12, 18, 215 });
                    } else if (fg == 1) {
                        DrawRectangle((int)(mmMapX + gx * cell), (int)(mmMapY + gy * cell), cSz, cSz, Color{ 12, 15, 22, 92 });
                    }
                }
            }
        }
        // NPCs & Monsters (pulsing beacon for Invasion Raiders; wild monsters hidden outside real-time vision)
        for (const auto& n : gs.npcs) {
            Color nc = n.isLord ? COLOR_GOLD : (n.isAdventurer ? GetAdventurerClassColor(n.advClass) : Color{ 220, 226, 234, 220 });
            DrawRectangle((int)(mmMapX + n.gridPos.x * cell), (int)(mmMapY + n.gridPos.y * cell), 2, 2, nc);
        }
        float invPulse = 4.0f + 2.5f * sinf((float)GetTime() * 8.0f);
        // Physical Supply Caravan marker on Minimap
        if (gs.activeCaravan.active) {
            int ccx = (int)(mmMapX + gs.activeCaravan.gridPos.x * cell);
            int ccy = (int)(mmMapY + gs.activeCaravan.gridPos.y * cell);
            DrawCircle(ccx, ccy, 3.0f, gs.activeCaravan.ambushed ? GetSemanticBadColor() : COLOR_GOLD);
            if (gs.activeCaravan.ambushed) DrawCircleLines(ccx, ccy, invPulse, GetSemanticBadColor());
        }
        // Invasion 24h Cardinal Gate Telegraph Beacon on Minimap
        if (gs.invasionTelegraphDays > 0) {
            const int tGates[4][2] = { {20, 2}, {37, 20}, {20, 37}, {2, 20} };
            int ti = std::max(0, std::min(3, gs.invasionGateDir));
            int txm = (int)(mmMapX + tGates[ti][0] * cell);
            int tym = (int)(mmMapY + tGates[ti][1] * cell);
            DrawCircleLines(txm, tym, invPulse + 1.0f, GetSemanticEnemyColor());
            DrawCircle(txm, tym, 2.5f, COLOR_GOLD);
        }
        for (const auto& mon : gs.monsters) {
            int mgx = ClampGridCoord((int)floorf(mon.gridPos.x + 0.5f));
            int mgy = ClampGridCoord((int)floorf(mon.gridPos.y + 0.5f));
            if (gs.fogEnabled && !ui.devMode && !IsTileVisible(gs, mgx, mgy)) continue;
            int mx = (int)(mmMapX + mon.gridPos.x * cell);
            int my = (int)(mmMapY + mon.gridPos.y * cell);
            DrawRectangle(mx, my, 3, 3, GetSemanticEnemyColor());
            if (mon.isInvasionRaider) {
                DrawCircleLines(mx + 1, my + 1, invPulse, GetSemanticEnemyColor());
            }
        }

        // Zoom-Accurate Camera Viewport Reticle (tracks live physical viewport dimensions!)
        float effZoom = fmaxf(0.35f, fminf(2.2f, ui.cameraZoom));
        float retW = fmaxf(12.0f, fminf((float)MM_MAP_S - 4.0f, ((float)GetViewW() / (effZoom * (float)TILE_WIDTH)) * cell * 0.62f));
        float retH = fmaxf(10.0f, fminf((float)MM_MAP_S - 4.0f, ((float)GetViewH() / (effZoom * (float)TILE_HEIGHT)) * cell * 0.62f));
        float cx = (float)mmMapX + fmaxf(0.0f, fminf((float)(GRID_SIZE - 1), ui.cameraGridCenter.x)) * cell;
        float cy = (float)mmMapY + fmaxf(0.0f, fminf((float)(GRID_SIZE - 1), ui.cameraGridCenter.y)) * cell;
        float rx0 = fmaxf((float)mmMapX + 1.0f, fminf((float)(mmMapX + MM_MAP_S) - retW - 1.0f, cx - retW * 0.5f));
        float ry0 = fmaxf((float)mmMapY + 1.0f, fminf((float)(mmMapY + MM_MAP_S) - retH - 1.0f, cy - retH * 0.5f));
        DrawRectangleLinesEx(Rectangle{ rx0, ry0, retW, retH }, 1.4f, ui.commandMode ? COLOR_SELECT : COLOR_GOLD);
        DrawRectangleLinesEx(mapR, 1.0f, ui.commandMode ? Color{ 102, 212, 134, 150 } : COL_HAIRLINE);

        // 4 Enlarged Mini Lens Toggle Buttons
        for (int l = 0; l < 4; ++l) {
            HeatmapLens lens = (HeatmapLens)(l + 1);
            Rectangle lr = { (float)(mmX + 6 + l * 46), (float)(mmY + 166), 44.0f, 22.0f };
            DrawFlatButton(lr, GetHeatmapLensName(lens), CheckCollisionPointRec(mousePos, lr),
                           ui.activeLens == lens, false, false, 12.0f);
        }
    }

    // =========================================================================
    // 3. ENLARGED BOTTOM UNIFIED MINIMAL TOOLBAR (796 x 50) + RTS SQUAD/BOOKMARK STRIP
    // =========================================================================
    const int dockX = GetDockX();
    const int dockY = GetDockY();
    if (!ui.showBuildMenu) {
        bool hasStrip = ui.commandMode;
        for (int k = 0; k < 4 && !hasStrip; ++k) {
            if (!ui.controlGroups[k].empty() || ui.hasCamBookmark[k]) hasStrip = true;
        }
        if (hasStrip) {
            float sx = (float)dockX + 2.0f;
            float sy = (float)(dockY - 28);
            for (int g = 0; g < 4; ++g) {
                int aliveCnt = 0;
                for (int uid : ui.controlGroups[g]) {
                    int idx = FindNpcById(gs, uid);
                    if (idx >= 0 && (gs.npcs[idx].isMilitia || gs.npcs[idx].isHiredMerc || gs.npcs[idx].isLord)) aliveCnt++;
                }
                Rectangle gr = { sx + g * 56.0f, sy, 52.0f, 22.0f };
                std::string gLbl = "[" + std::to_string(g + 1) + ":" + std::to_string(aliveCnt) + "]";
                DrawFlatButton(gr, gLbl.c_str(), aliveCnt > 0 && CheckCollisionPointRec(mousePos, gr),
                               aliveCnt > 0 && ui.lastGroupKey == g, false, aliveCnt == 0, 11.0f, GetSemanticAllyColor());
            }
            for (int b = 0; b < 4; ++b) {
                Rectangle br = { sx + 236.0f + b * 48.0f, sy, 44.0f, 22.0f };
                std::string bLbl = "F" + std::to_string(b + 1);
                DrawFlatButton(br, bLbl.c_str(), ui.hasCamBookmark[b] && CheckCollisionPointRec(mousePos, br),
                               ui.hasCamBookmark[b], false, !ui.hasCamBookmark[b], 11.0f, COLOR_GOLD);
            }
        }
    }
    Rectangle dockR = { (float)dockX, (float)dockY, (float)DOCK_W, (float)DOCK_H };
    DrawRectangleRounded(dockR, 0.22f, 6, COL_SURFACE_BAR);
    DrawRectangleRoundedLinesEx(dockR, 0.22f, 6, 1.0f, COL_HAIRLINE);

    const char* dockLabels[DOCK_COUNT] = {
        TR("건설 B", "Build B"),
        TR("지휘 C", "Cmd C"),
        TR("의뢰 Q", "Quest Q"),
        TR("군사 M", "Mil M"),
        TR("경제", "Econ"),
        TR("인구 P", "Pop P"),
        TR("시청", "Hall"),
        TR("광장", "Plaza"),
        TR("연대기 L", "Log L"),
        TR("제국 K", "Emp K"),
        TR("확장 E", "Land E")
    };
    bool expandReady = (gs.territoryLevel == 1 && gs.gold >= ec.expandLv2Cost) || (gs.territoryLevel == 2 && gs.gold >= ec.expandLv3Cost);
    bool dockActive[DOCK_COUNT] = {
        ui.showBuildMenu,
        ui.commandMode,
        ui.activePanel == PANEL_QUESTS,
        ui.activePanel == PANEL_MILITARY,
        ui.activePanel == PANEL_ECONOMY,
        ui.activePanel == PANEL_POPULATION,
        ui.activePanel == PANEL_TOWNHALL,
        ui.activePanel == PANEL_PLAZA,
        ui.activePanel == PANEL_CHRONICLE,
        ui.activePanel == PANEL_CAMPAIGN,
        false
    };

    for (int i = 0; i < DOCK_COUNT; ++i) {
        Rectangle ir = { (float)(dockX + 8 + i * DOCK_ITEM_W), (float)(dockY + 5), (float)(DOCK_ITEM_W - 2), (float)(DOCK_H - 10) };
        bool hov = CheckCollisionPointRec(mousePos, ir);
        if (dockActive[i] || hov) {
            DrawRectangleRounded(ir, 0.18f, 4, dockActive[i] ? COLOR_CARD_ACTIVE : Color{ 255, 255, 255, 14 });
        }
        if (dockActive[i]) {
            Color acc = (i == 1) ? COLOR_SELECT : COLOR_GOLD;
            DrawRectangle((int)ir.x + 10, (int)(ir.y + ir.height - 3.0f), (int)ir.width - 20, 3, acc);
        } else if ((i == 10 && expandReady) || (i == 8 && gs.activeDrama.active) || (i == 9 && gs.campaignStage >= 4) || (i == 5 && gs.emigrationWarningDays >= 2)) {
            DrawCircle((int)(ir.x + ir.width - 8.0f), (int)ir.y + 8, 3.0f, (i == 5 && gs.emigrationWarningDays >= 2) ? GetSemanticBadColor() : COLOR_GOLD);
        }
        Color col = dockActive[i] ? ((i == 1) ? COLOR_SELECT : COLOR_GOLD)
                  : (hov ? COLOR_TEXT_LIGHT : Color{ 204, 208, 214, 255 });
        DrawTextCentered(dockLabels[i], ir, 13.5f, col, dockActive[i] || hov, false);
    }

    // =========================================================================
    // 4. ENLARGED MINIMAL BUILD BAR (820 x 168)
    // =========================================================================
    if (ui.showBuildMenu) {
        const int menuX = GetMenuX();
        const int menuY = GetMenuY();
        Rectangle mRect = { (float)menuX, (float)menuY, (float)MENU_W, (float)MENU_H };
        DrawRectangleRounded(mRect, 0.06f, 6, COLOR_PANEL);
        DrawRectangleRoundedLinesEx(mRect, 0.06f, 6, 1.0f, COL_HAIRLINE);

        const char* tabTitles[3] = {
            TR("1 · 행정·방어", "1 · Civic"),
            TR("2 · 생산·제작", "2 · Craft"),
            TR("3 · 주거·길드", "3 · Homes")
        };
        for (int t = 0; t < 3; ++t) {
            Rectangle tr = { (float)(menuX + 14 + t * 148), (float)(menuY + 8), 140.0f, 32.0f };
            bool active = (ui.buildCategory == (t + 1));
            bool hov = CheckCollisionPointRec(mousePos, tr);
            if (active || hov) DrawRectangleRounded(tr, 0.16f, 4, active ? COLOR_CARD_ACTIVE : Color{ 255, 255, 255, 12 });
            if (active) DrawRectangle((int)tr.x + 10, (int)(tr.y + tr.height - 2.0f), (int)tr.width - 20, 2, COLOR_GOLD);
            DrawTextCentered(tabTitles[t], tr, 15.0f, active ? COLOR_GOLD : COLOR_TEXT_MUTED, active, false);
        }

        DrawTextRight(TR("좌클릭 건설 · 우클릭 철거(50%) · ESC 닫기", "L-Click Place · R-Click Clear (50%) · ESC"),
                      (float)(menuX + MENU_W - 16), (float)(menuY + 15), 13.5f, COLOR_TEXT_MUTED);
        DrawDivider((float)menuX + 14.0f, (float)menuY + 44.0f, (float)MENU_W - 28.0f);

        BuildingType cat1[6] = { TOWN_HALL, TOWN_SQUARE, WATCHTOWER, WARD_PYLON, ROAD, FENCE };
        const char* desc1[6] = {
            TR("연구·개척", "Admin/Tech"), TR("소매 시장", "Plaza Trade"),
            TR("화살 방어", "Guard Tower"), TR("보온·둔화·성화", "Arcane Ward"),
            TR("이동 가속", "Fast Road"), TR("침입 차단", "Stone Wall")
        };
        BuildingType cat2[3] = { WOODCUTTER, FARMLAND, BLACKSMITH };
        const char* desc2[3] = {
            TR("땔감 +25 생산", "Chops +25 Wood"),
            TR("작물 +80 수확", "Produces +80 Plant"),
            TR("무기·갑옷 제작", "Crafts & Enhances")
        };
        BuildingType cat3[5] = { PEASANT_HUT, ADVENTURER_LODGING, TAVERN, MEMORIAL, INFIRMARY };
        const char* desc3[5] = {
            TR("가문 거주 (Lv1~3)", "Family Home (Lv1-3)"),
            TR("모험가 숙박 (20g)", "Adventurer Inn (20g)"),
            TR("식사·휴식 (15g)", "Tavern (15g/visit)"),
            TR("추모·사기·연금", "Fallen Morale/Pension"),
            TR("질병 치료 · 방역", "Cures Disease · -60% Spread")
        };

        BuildingType* arr = (ui.buildCategory == 1) ? cat1 : (ui.buildCategory == 2 ? cat2 : cat3);
        const char** dArr = (ui.buildCategory == 1) ? desc1 : (ui.buildCategory == 2 ? desc2 : desc3);
        int cnt = (ui.buildCategory == 1) ? 6 : (ui.buildCategory == 2 ? 3 : 5);
        int gap = 10;
        int cardW = (MENU_W - 28 - gap * (cnt - 1)) / cnt;
        int sx = menuX + 14;
        int sy = menuY + 52;

        for (int i = 0; i < cnt; ++i) {
            Rectangle cr = { (float)(sx + i * (cardW + gap)), (float)sy, (float)cardW, 104.0f };
            BuildingType bt = arr[i];
            bool sel = (ui.selectedType == bt);
            bool hov = CheckCollisionPointRec(mousePos, cr);
            DrawRectangleRounded(cr, 0.12f, 4, sel ? COLOR_CARD_ACTIVE : (hov ? COLOR_CARD_HOVER : COLOR_CARD));
            DrawRectangleRoundedLinesEx(cr, 0.12f, 4, 1.0f, hov ? COL_HAIRLINE_HOV : COL_HAIRLINE);
            if (sel) DrawRectangle((int)cr.x + 8, (int)(cr.y + cr.height - 3.0f), (int)cr.width - 16, 3, COLOR_GOLD);

            const Texture2D* bIc = GetBuildingIconTex(bt);
            if (bIc && bIc->id > 0) {
                DrawTexturePro(*bIc, Rectangle{ 0, 0, (float)bIc->width, (float)bIc->height },
                               Rectangle{ cr.x + 10.0f, cr.y + 10.0f, 28.0f, 28.0f }, Vector2{ 0, 0 }, 0.0f, WHITE);
                DrawTextBold(GetBuildingNameSafe(bt), cr.x + 42.0f, cr.y + 14.0f, cnt >= 5 ? 13.0f : 16.0f, sel ? COLOR_GOLD : COLOR_TEXT_LIGHT);
            } else {
                DrawCircle((int)cr.x + 14, (int)cr.y + 22, 5.0f, GetBuildingColorSafe(bt));
                DrawTextBold(GetBuildingNameSafe(bt), cr.x + 25.0f, cr.y + 14.0f, cnt >= 5 ? 13.5f : 16.0f, sel ? COLOR_GOLD : COLOR_TEXT_LIGHT);
            }
            int cost = GetBuildingCostSafe(bt);
            DrawTextBold((std::to_string(cost) + "g").c_str(), cr.x + 12.0f, cr.y + 46.0f, 14.5f,
                         (gs.gold >= cost) ? COLOR_GOLD : COLOR_HEALTH);
            DrawTextUI(dArr[i], cr.x + 12.0f, cr.y + 73.0f, cnt >= 5 ? 12.0f : 13.5f, COLOR_TEXT_MUTED);
        }
    }

    // =========================================================================
    // 5. BOTTOM-RIGHT ENLARGED TOASTS
    // =========================================================================
    auto toasts = CollectActiveToasts(gs, ui);
    for (int i = 0; i < (int)toasts.size(); ++i) {
        Rectangle tr = GetToastRect(i, (int)toasts.size(), ui.showBuildMenu);
        bool hov = CheckCollisionPointRec(mousePos, tr);
        DrawRectangleRounded(tr, 0.12f, 4, hov ? COLOR_CARD_HOVER : Color{ 16, 18, 21, 242 });
        DrawRectangleRoundedLinesEx(tr, 0.12f, 4, 1.0f, COL_HAIRLINE);
        DrawCircle((int)tr.x + 16, (int)tr.y + 17, 3.5f, toasts[i].accent);
        DrawTextBold(toasts[i].title, tr.x + 26.0f, tr.y + 9.0f, 14.0f, toasts[i].accent);
        if (toasts[i].dismissible) {
            DrawTextRight("×", tr.x + tr.width - 12.0f, tr.y + 6.0f, 16.0f, COLOR_TEXT_MUTED);
        }
        DrawTextUI(FitTextToWidth(toasts[i].body, tr.width - 26.0f, 13.5f).c_str(),
                   tr.x + 14.0f, tr.y + 33.0f, 13.5f, COLOR_TEXT_LIGHT);
    }

    // =========================================================================
    // 5.5. INTERACTIVE 8-STEP TUTORIAL COACH CARD
    // =========================================================================
    DrawTutorialPanel(gs, ui, mousePos);

    // =========================================================================
    // 6. MINIMAL LEFT SIDE DRAWER (13 PANELS, SCALED)
    // =========================================================================
    if (ui.activePanel != PANEL_NONE) {
        DrawActiveDrawerPanel(gs, ui, mousePos);
    }

    // =========================================================================
    // 7. ENLARGED MINIMAL PAUSE MODAL (7 ITEMS INCLUDING SAVE SLOTS, TUTORIAL & GUIDE)
    // =========================================================================
    if (ui.showPauseMenu && !ui.showSettingsModal && !ui.showControlsModal && !ui.showSaveModal) {
        DrawRectangle(0, 0, vw, vh, Color{ 8, 10, 12, 175 });
        int pmW = 356, pmH = 446;
        int pmX = (vw - pmW) / 2;
        int pmY = (vh - pmH) / 2;
        Rectangle pmR = { (float)pmX, (float)pmY, (float)pmW, (float)pmH };
        DrawRectangleRounded(pmR, 0.04f, 6, COLOR_PANEL);
        DrawRectangleRoundedLinesEx(pmR, 0.04f, 6, 1.0f, COL_HAIRLINE_HOV);
        DrawTextCentered(TR("일시정지", "PAUSED"), Rectangle{ (float)pmX, (float)pmY + 12, (float)pmW, 38.0f }, 20.0f, COLOR_TEXT_LIGHT, true, false);
        DrawDivider((float)pmX + 24.0f, (float)pmY + 52.0f, (float)pmW - 48.0f);

        const char* setLbl = TR("설정 (언어·해상도·UI·색약·음량)", "Settings (Lang·Res·Scale·Audio)");
        const char* loadLbl = gs.ruleset.ironman ? TR("철인 모드 (로드 잠금)", "Ironman (Load Locked)") : TR("불러오기 · 슬롯 (F9)", "Load · Slots (F9)");
        const char* pBtns[7] = {
            TR("계속하기 · ESC", "Resume · ESC"),
            TR("저장 · 슬롯 관리 (F5)", "Save · Slot Manager (F5)"),
            loadLbl,
            TR("튜토리얼 · 조작 가이드", "Tutorial & Field Guide"),
            setLbl,
            TR("메인 화면으로", "Title Screen"),
            TR("게임 종료 · Q", "Exit · Q")
        };
        for (int i = 0; i < 7; ++i) {
            Rectangle r = { (float)pmX + 28, (float)pmY + 64.0f + i * 52.0f, 300.0f, 42.0f };
            DrawFlatButton(r, pBtns[i], CheckCollisionPointRec(mousePos, r), i == 0, i == 6, (i == 2 && gs.ruleset.ironman), 14.5f,
                           (i == 3) ? COLOR_GOLD : Color{ 0, 0, 0, 0 });
        }
    }

    // =========================================================================
    // 7.4. 4-TAB TUTORIAL & GUIDE MODAL (IN-GAME)
    // =========================================================================
    if (ui.showControlsModal) {
        DrawControlsGuideModal(ui, mousePos);
    }

    // =========================================================================
    // 7.45. MULTI-SLOT SAVE / LOAD MANAGER MODAL (T-33)
    // =========================================================================
    if (ui.showSaveModal) {
        DrawSaveSlotsModal(gs, ui, mousePos);
    }

    // =========================================================================
    // 7.5. SETTINGS MODAL (LANGUAGE · DISPLAY MODE · RESOLUTION · UI SCALE · AUDIO · MODS)
    // =========================================================================
    if (ui.showSettingsModal) {
        DrawSettingsModal(ui, mousePos);
    }

    // =========================================================================
    // 8. CAMPAIGN MULTI-ENDING OVERLAY (T-28 Choice-Driven + Saga Highlights + Legacy Perk)
    // =========================================================================
    if (gs.achievedEnding != ENDING_NONE && !gs.endingDismissed) {
        DrawRectangle(0, 0, vw, vh, Color{ 8, 10, 12, 196 });
        const Texture2D* endIll = GetEndingIllustrationTex(gs.achievedEnding);
        float illH = (endIll && endIll->id > 0) ? 116.0f : 0.0f;
        Rectangle er = { (float)(vw / 2 - 280), (float)(vh / 2 - (205 + illH * 0.5f)), 560.0f, 410.0f + illH };
        DrawRectangleRounded(er, 0.04f, 6, COLOR_PANEL);
        DrawRectangleRoundedLinesEx(er, 0.04f, 6, 1.0f, Color{ 214, 184, 122, 145 });
        DrawRectangle((int)er.x + 24, (int)er.y, (int)er.width - 48, 2, COLOR_GOLD);

        DrawTextUI(TR("CAMPAIGN ENDING  ·  달성한 운명을 선택해 선포하세요", "CAMPAIGN ENDING · SELECT YOUR DESTINY"),
                   er.x + 24.0f, er.y + 14.0f, 11.0f, COLOR_TEXT_MUTED);
        const char* endShort[4] = { TR("변경백", "Margrave"), TR("자유도시", "Free City"), TR("철혈성채", "Citadel"), TR("아케인", "Arcane") };
        for (int e = 0; e < 4; ++e) {
            EndingType et = (EndingType)(e + 1);
            bool qual = IsEndingQualified(gs, et) || (gs.achievedEnding == et);
            Rectangle tabR = { er.x + 24.0f + e * 130.0f, er.y + 38.0f, 122.0f, 24.0f };
            DrawFlatButton(tabR, endShort[e], qual && CheckCollisionPointRec(mousePos, tabR),
                           gs.achievedEnding == et, false, !qual, 11.5f, COLOR_GOLD);
        }
        if (endIll && endIll->id > 0) {
            Rectangle iBox = { er.x + 24.0f, er.y + 70.0f, 512.0f, 108.0f };
            DrawTexturePro(*endIll, Rectangle{ 0, 0, (float)endIll->width, (float)endIll->height }, iBox, Vector2{ 0, 0 }, 0.0f, WHITE);
            DrawRectangleLinesEx(iBox, 1.0f, COLOR_GOLD);
        }

        float yOff = illH;
        DrawTextBold(GetEndingTitle(gs.achievedEnding), er.x + 24.0f, er.y + 70.0f + yOff, 18.5f, COLOR_GOLD);
        std::string epilogue = GetEndingDesc(gs.achievedEnding);
        std::string line1 = FitTextToWidth(epilogue, 512.0f, 12.5f);
        if (line1 == epilogue) {
            DrawTextUI(epilogue.c_str(), er.x + 24.0f, er.y + 100.0f + yOff, 12.5f, COLOR_TEXT_LIGHT);
        } else {
            size_t splitAt = epilogue.size() / 2;
            while (splitAt < epilogue.size() && epilogue[splitAt] != ' ') splitAt++;
            if (splitAt >= epilogue.size()) splitAt = epilogue.size() / 2;
            DrawTextUI(epilogue.substr(0, splitAt).c_str(), er.x + 24.0f, er.y + 98.0f + yOff, 12.5f, COLOR_TEXT_LIGHT);
            DrawTextUI(epilogue.substr(splitAt + (splitAt < epilogue.size() && epilogue[splitAt] == ' ' ? 1 : 0)).c_str(),
                       er.x + 24.0f, er.y + 118.0f + yOff, 12.5f, COLOR_TEXT_LIGHT);
        }

        DrawDivider(er.x + 24.0f, er.y + 146.0f + yOff, er.width - 48.0f);
        float rx = er.x + 24.0f, rw = er.width - 48.0f;
        std::string sTime = std::to_string(gs.currentYear) + TR("년 · 총 ", "Y · ") +
                            std::to_string(gs.totalDaysElapsed) + TR("일 · ", "d · ") +
                            std::to_string(gs.frontierSector) + TR("구역 (본진 ", " Sectors (") +
                            std::to_string(gs.holdings.size()) + TR("곳)", " holdings)");
        DrawKVRow(TR("개척 기록", "Campaign Record"), sTime, rx, er.y + 158.0f + yOff, rw, COLOR_TEXT_LIGHT);
        std::string sCombat = TR("던전 ", "Dungeons ") + std::to_string(gs.dungeonsClearedTotal) +
                              TR("곳 · 침공 ", " · Waves ") + std::to_string(gs.invasionsRepelled) +
                              TR("회 격퇴 · 보급 ", " · Caravans ") + std::to_string(gs.totalCaravansArrived);
        DrawKVRow(TR("전투 · 보급", "Combat & Supply"), sCombat, rx, er.y + 184.0f + yOff, rw, COLOR_SURPLUS);

        // Saga Highlights: MVP Hero & Richest Family
        std::string mvpStr = TR("영주 ", "Lord ") + std::string(GetLordOriginShortName(gs.lordOrigin));
        int bestLv = 0;
        for (const auto& n : gs.npcs) {
            if (n.isAdventurer && n.adventurerLevel > bestLv) {
                bestLv = n.adventurerLevel;
                mvpStr = n.name + " Lv" + std::to_string(n.adventurerLevel) + " (" +
                         (n.archetype != ARCH_NONE ? GetArchetypeName(n.archetype) : GetAdventurerClassShortName(n.advClass)) + ")";
            }
        }
        DrawKVRow(TR("대표 영웅 · 명성", "MVP Hero · Guild"),
                  mvpStr + " · " + GetGuildRankLabel(GetGuildRankIndex(gs)),
                  rx, er.y + 210.0f + yOff, rw, COLOR_GOLD, 12.0f);
        DrawKVRow(TR("샌드박스 영구 특권", "Sandbox Legacy Perk"),
                  GetLegacyPerkDesc(gs.achievedEnding),
                  rx, er.y + 236.0f + yOff, rw, COLOR_SURPLUS, 12.0f, true);
        DrawKVRow(TR("맵 시드 코드", "Map Seed Code"), FormatRulesetSeedCode(gs.ruleset),
                  rx, er.y + 262.0f + yOff, rw, COLOR_GOLD, 12.0f, true);
        DrawKVRow(TR("영지 연대기", "Chronicle Entries"),
                  std::to_string(gs.chronicle.size()) + TR("건 기록 · 위령비 ", " entries · Fallen ") +
                  std::to_string(gs.fallenHeroesCount) + TR("명", ""),
                  rx, er.y + 288.0f + yOff, rw, COLOR_TEXT_MUTED);

        DrawDivider(er.x + 24.0f, er.y + 324.0f + yOff, er.width - 48.0f);
        Rectangle contBtn = { er.x + 24.0f,  er.y + er.height - 56.0f, 316.0f, 38.0f };
        Rectangle titlBtn = { er.x + 352.0f, er.y + er.height - 56.0f, 184.0f, 38.0f };
        DrawFlatButton(contBtn, TR("특권 계승 · 무한 샌드박스 계속", "Claim Perk & Continue Sandbox"),
                       CheckCollisionPointRec(mousePos, contBtn), true, false, false, 13.0f, COLOR_GOLD);
        DrawFlatButton(titlBtn, TR("메인 화면으로", "Title Screen"),
                       CheckCollisionPointRec(mousePos, titlBtn), false, false, false, 13.0f);
    }
}
