#ifndef UI_PANELS_H
#define UI_PANELS_H

#include "types.h"
#include "save_system.h"
#include "raylib.h"
#include <string>
#include <vector>

struct UserSettings {
    int language = 0;         // 0 = Korean (LANG_KO), 1 = English (LANG_EN)
    int resIndex = 1;         // 0=1280x720, 1=1280x800, 2=1440x900, 3=1600x900, 4=1920x1080, 5=2560x1440
    bool fullscreen = false;  // Borderless windowed fullscreen
    int uiScaleMode = 0;      // 0=Auto, 1=100%, 2=115%, 3=125%, 4=140%
    int colorblindMode = 0;   // 0=Default, 1=High-Contrast Colorblind (Okabe-Ito Blue/Orange)
    int masterVol = 80;       // 0..100
    int bgmVol = 70;          // 0..100
    int sfxVol = 85;          // 0..100
    bool muted = false;       // Global mute toggle
};

enum GameScreen {
    SCREEN_TITLE = 0,
    SCREEN_PLAYING
};

enum ActivePanel {
    PANEL_NONE = 0,
    PANEL_NPC,
    PANEL_HOUSE,
    PANEL_WORKPLACE,
    PANEL_TOWNHALL,
    PANEL_PLAZA,
    PANEL_QUESTS,
    PANEL_MILITARY,
    PANEL_ECONOMY,
    PANEL_MONSTER,
    PANEL_DUNGEON,
    PANEL_TILE,
    PANEL_CHRONICLE,
    PANEL_CAMPAIGN,
    PANEL_POPULATION
};

// M5-2: 4 Tactical Heatmap Overlay Lenses (T-19)
enum HeatmapLens {
    LENS_NONE = 0,
    LENS_WARMTH,   // Winter chill & thermal ward / hearth protection
    LENS_DEFENSE,  // Watchtower range, Ward Pylon fields, Lord aura & monster threat
    LENS_WEALTH,   // Family Treasury house wealth & autonomous upgrade readiness
    LENS_WORK,     // Workplace labor occupancy & family-priority bonus
    LENS_COUNT
};

struct UIState {
    GameScreen screen = SCREEN_TITLE;
    bool showControlsModal = false;
    int guideTab = 0;          // 0=Starter Flow, 1=Build/Economy/Family, 2=Combat/Guild/RTS, 3=Shortcuts
    bool showTutorialPanel = false;
    bool tutorialMinimized = false;
    int tutorialStep = 0;      // 0..7 (8 interactive lessons)
    bool tutorialAutoFollow = true;
    bool tutorialVisitedWorkplace = false;
    bool tutorialVisitedEconomy = false;
    bool tutorialVisitedQuests = false;
    bool tutorialVisitedMilitary = false;
    bool tutorialVisitedHouse = false;
    bool tutorialVisitedPlaza = false;
    bool tutorialVisitedCampaign = false;
    bool tutorialVisitedChronicle = false;
    bool showRulesModal = false;
    bool showSettingsModal = false;
    bool showSaveModal = false;
    bool saveModalSaveMode = false;
    int pendingDeleteSlot = -1;
    std::vector<SaveSlotInfo> cachedSaveSlots;
    std::string saveModalStatusMsg;
    bool pendingApplySettings = false;
    int draggingAudioSlider = -1; // -1=none, 0=Master, 1=BGM, 2=SFX
    UserSettings settings;
    UserSettings draftSettings;
    std::string settingsStatusMsg;
    bool hasSaveFile = false;

    // RTS Control Groups (Ctrl+1..4 assign, 1..4 recall/double-tap focus) & Camera Bookmarks (Ctrl+F1..F4)
    std::vector<int> controlGroups[4];
    Vector2 camBookmarks[4] = { {0,0}, {0,0}, {0,0}, {0,0} };
    bool hasCamBookmark[4] = { false, false, false, false };
    int lastGroupKey = -1;
    float lastGroupTapTime = -10.0f;

    bool showBuildMenu = false;
    int buildCategory = 3; // 1=Civic/Defense, 2=Production, 3=Housing/Guild
    BuildingType selectedType = PEASANT_HUT;
    bool commandMode = false;
    bool isDraggingBox = false;
    bool isDraggingTaxSlider = false;
    Vector2 dragStart = { 0.0f, 0.0f };
    int selectedNpcIndex = -1;
    int selectedMonsterId = -1;
    int selectedDungeonId = -1;
    int selectedTileX = -1;
    int selectedTileY = -1;
    ActivePanel activePanel = PANEL_NONE;
    bool showPauseMenu = false;
    bool shouldExit = false;
    bool devMode = false;
    bool isTimePaused = false;
    int speedStep = 1; // 1..5 => 1x, 2x, 4x, 8x, 15x
    bool outlinerCollapsed = false;
    float timeScale = 1.0f;
    LordOrigin selectedNewGameOrigin = LORD_KNIGHT;
    bool enableRuinsOnboarding = true;
    int campaignTab = 0; // 0=Holdings & Supply, 1=Factions & Edicts
    int questsTab = 0;   // 0=Quest Board, 1=Guild Rank & Parties
    int partyPage = 0;   // Paging for 4+ Adventurer Parties
    int econTab = 0;     // 0=Finance & Roster, 1=30-Day Time-Series Charts
    int plazaTab = 0;    // 0=Imperial Exchange, 1=Citizen Quotas
    int popTab = 0;      // 0=External Immigration & Policies, 1=Families & Births
    int popFamilyPage = 0; // Paging for 4+ families in PANEL_POPULATION
    int selectedHeirloomIdx = 0;     // M4-2 Deep: Heirloom Vault browser index
    int selectedRecipientNpcId = -1; // M4-2 Deep: Chosen heirloom bestow recipient (-1 = auto)
    int selectedEnchantChoice = 0;   // M2 Deep: 0=Auto, 1=Venom, 2=Beast, 3=Crushing, 4=Vampiric
    int chronicleFilter = -1;        // M4-3 Deep: -1=All, 0..4=Category
    HeatmapLens activeLens = LENS_NONE;
    Vector2 cameraGridCenter = { 20.0f, 20.0f };
    float cameraZoom = 0.9f;
    int hoverGridX = -1;
    int hoverGridY = -1;
    int hoverInspectNpc = -1;
    int hoverInspectTileX = -1;
    int hoverInspectTileY = -1;
    Vector2 minimapJumpTarget = { -1.0f, -1.0f };
    Vector2 minimapCommandTarget = { -1.0f, -1.0f };
    CustomRuleset pendingRuleset;
    std::string rulesetStatusMsg;
};

// M5-2: Minimap & Heatmap Lens helpers
const char* GetHeatmapLensName(HeatmapLens lens);
Rectangle GetMinimapCanvasRect();
Vector2 MinimapPointToGrid(Vector2 mousePos);

// User Settings (Language, Resolution, Borderless Fullscreen, UI Scale, Audio)
int GetResolutionPresetCount();
void GetResolutionPreset(int idx, int& outW, int& outH, const char*& outLabel);
float ComputeEffectiveUiScale(int uiScaleMode);
void ApplyUiScaleSettings(const UserSettings& s);
bool LoadUserSettings(UserSettings& out, const std::string& path = "settings.cfg");
bool SaveUserSettings(const UserSettings& s, const std::string& path = "settings.cfg");
void ApplyDisplaySettings(const UserSettings& s);
void ApplyAudioSettings(const UserSettings& s);
void ApplyColorblindSettings(const UserSettings& s);
void OpenSettingsModal(UIState& ui);
void OpenSaveSlotsModal(UIState& ui, bool saveMode);
void UpdateSettingsModalDrag(UIState& ui, Vector2 mousePos);

// Smart World Inspect Picking (building-first for overlapping citizens/ruins, skips sleeping indoor NPCs, click-cycles overlaps)
enum InspectPickKind {
    PICK_NONE = 0,
    PICK_NPC,
    PICK_MONSTER,
    PICK_DUNGEON,
    PICK_TILE
};
struct InspectPickResult {
    InspectPickKind kind = PICK_NONE;
    int npcIndex = -1;
    int monsterId = -1;
    int dungeonId = -1;
    int tileX = -1;
    int tileY = -1;
};
InspectPickResult ResolveInspectPick(const GameState& gs, const UIState& ui, Vector2 worldMouse, int rawGridX, int rawGridY);

// Interactive 8-Step Tutorial Helpers
void ResetTutorialForNewGame(UIState& ui, bool enableCoach);
void SyncTutorialState(const GameState& gs, UIState& ui);
bool GetActiveTutorialTargetTile(const GameState& gs, const UIState& ui, int& outX, int& outY, const char*& outLabel);

// Returns time multiplier for speed steps 1..5 (1, 2, 4, 8, 15)
float GetSpeedMultiplier(int speedStep);

// Clears active inspection/management drawer and entity selection IDs
inline void ClearInspectSelection(UIState& ui) {
    ui.activePanel = PANEL_NONE;
    ui.selectedNpcIndex = -1;
    ui.selectedMonsterId = -1;
    ui.selectedDungeonId = -1;
}

// Resets session-scoped transient UI state (control groups, bookmarks, modal flags) on New Game / Load / Title Return
inline void ResetSessionTransientUI(UIState& ui) {
    ClearInspectSelection(ui);
    for (int g = 0; g < 4; ++g) {
        ui.controlGroups[g].clear();
        ui.hasCamBookmark[g] = false;
        ui.camBookmarks[g] = { 0.0f, 0.0f };
    }
    ui.lastGroupKey = -1;
    ui.lastGroupTapTime = -10.0f;
    ui.pendingDeleteSlot = -1;
    ui.partyPage = 0;
    ui.popFamilyPage = 0;
    ui.isDraggingBox = false;
    ui.isDraggingTaxSlider = false;
    ui.draggingAudioSlider = -1;
    ui.commandMode = false;
    ui.showBuildMenu = false;
    ui.activeLens = LENS_NONE;
    ui.minimapJumpTarget = { -1.0f, -1.0f };
    ui.minimapCommandTarget = { -1.0f, -1.0f };
}

// Shared house upgrade helper (used by UI and smoke test)
bool UpgradePeasantHut(GameState& gs, int x, int y);

// Title Screen
void HandleTitleScreen(GameState& gs, UIState& ui, Vector2 mousePos, bool leftClicked);
void DrawTitleScreen(const GameState& gs, const UIState& ui, Vector2 mousePos, float time);

// Hit-test check so world clicks do not fire through UI panels
bool IsMouseOverUI(const GameState& gs, const UIState& ui, Vector2 mousePos);

// Process minimal HUD clicks (Top Bar, Outliner, Bottom Dock, Build Bar, Toasts, Pause Modal, Left Drawer)
void HandleUIInteractions(GameState& gs, UIState& ui, Vector2 mousePos, bool leftClicked);

// Draw all minimal HUD overlays, active drawer panel, build bar, outliner, and pause modal
void DrawHUDAndPanels(const GameState& gs, const UIState& ui, Vector2 mousePos);

#endif // UI_PANELS_H
