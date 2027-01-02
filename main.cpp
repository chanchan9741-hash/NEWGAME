#include "art3d_baker.h"
#include "assets.h"
#include "audio.h"
#include "config.h"
#include "constants.h"
#include "loc.h"
#include "military.h"
#include "raylib.h"
#include "renderer.h"
#include "rlgl.h"
#include "save_system.h"
#include "settlement_systems.h"
#include "simulation.h"
#include "smoke_tests.h"
#include "types.h"
#include "ui_drawers.h"
#include "ui_panels.h"
#include "utils.h"
#include "vfx.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

static void SanitizeActivePanel(const GameState& gs, UIState& ui) {
    if (ui.activePanel == PANEL_NPC &&
        (ui.selectedNpcIndex < 0 || ui.selectedNpcIndex >= (int)gs.npcs.size())) {
        ClearInspectSelection(ui);
    } else if (ui.activePanel == PANEL_MONSTER &&
               FindMonsterById(gs, ui.selectedMonsterId) < 0) {
        ClearInspectSelection(ui);
    } else if (ui.activePanel == PANEL_DUNGEON &&
               FindDungeonById(gs, ui.selectedDungeonId) < 0) {
        ClearInspectSelection(ui);
    } else if ((ui.activePanel == PANEL_HOUSE ||
                ui.activePanel == PANEL_WORKPLACE ||
                ui.activePanel == PANEL_TILE) &&
               (ui.selectedTileX < 0 || ui.selectedTileX >= GRID_SIZE ||
                ui.selectedTileY < 0 || ui.selectedTileY >= GRID_SIZE)) {
        ClearInspectSelection(ui);
    } else if (ui.activePanel == PANEL_HOUSE &&
               gs.grid[ui.selectedTileY][ui.selectedTileX].type != PEASANT_HUT) {
        ClearInspectSelection(ui);
    } else if (ui.activePanel == PANEL_WORKPLACE) {
        BuildingType wbt = gs.grid[ui.selectedTileY][ui.selectedTileX].type;
        if (wbt != FARMLAND && wbt != WOODCUTTER && wbt != BLACKSMITH) {
            ClearInspectSelection(ui);
        }
    }
}

static void HandleCommandModeInput(GameState& gs, UIState& ui, const Camera2D& camera,
                                   Vector2 mousePos, Vector2 worldMouse,
                                   int gridX, int gridY, bool leftPressed) {
    if (leftPressed) {
        ui.isDraggingBox = true;
        ui.dragStart = mousePos;
    }
    if (ui.isDraggingBox && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        ui.isDraggingBox = false;
        float dx = fabsf(mousePos.x - ui.dragStart.x);
        float dy = fabsf(mousePos.y - ui.dragStart.y);
        if (dx < 6.0f && dy < 6.0f) {
            ClearTroopSelection(gs);
            float bestD = 26.0f;
            int bestIdx = -1;
            for (size_t i = 0; i < gs.npcs.size(); ++i) {
                if (gs.npcs[i].isMilitia || gs.npcs[i].isHiredMerc || gs.npcs[i].isLord) {
                    Vector2 wp = GetIsometricPos(gs.npcs[i].gridPos.x, gs.npcs[i].gridPos.y);
                    float d = GridDist(worldMouse.x, worldMouse.y, wp.x, wp.y);
                    if (d < bestD) {
                        bestD = d;
                        bestIdx = (int)i;
                    }
                }
            }
            if (bestIdx != -1) gs.npcs[bestIdx].isSelected = true;
        } else {
            Rectangle box{ std::min(ui.dragStart.x, mousePos.x),
                           std::min(ui.dragStart.y, mousePos.y), dx, dy };
            SelectTroopsInRect(gs, box, camera);
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        bool fogPlay = (gs.fogEnabled && !ui.devMode);
        int hitMonId = -1;
        float bestM = 28.0f;
        for (const auto& m : gs.monsters) {
            int mgx = ClampGridCoord((int)floorf(m.gridPos.x + 0.5f));
            int mgy = ClampGridCoord((int)floorf(m.gridPos.y + 0.5f));
            if (fogPlay && !IsTileVisible(gs, mgx, mgy)) continue;
            Vector2 mw = GetIsometricPos(m.gridPos.x, m.gridPos.y);
            float d = GridDist(worldMouse.x, worldMouse.y, mw.x, mw.y);
            if (d < bestM) {
                bestM = d;
                hitMonId = m.id;
            }
        }
        int hitDngId = -1;
        for (const auto& dng : gs.dungeons) {
            if (!dng.cleared && (!fogPlay || IsTileExplored(gs, dng.x, dng.y)) &&
                abs(dng.x - gridX) <= 1 && abs(dng.y - gridY) <= 1) {
                hitDngId = dng.id;
                break;
            }
        }
        if (hitMonId != -1) IssueAttackMonsterOrder(gs, hitMonId);
        else if (hitDngId != -1) IssueAttackDungeonOrder(gs, hitDngId);
        else if (gridX >= 0 && gridX < GRID_SIZE && gridY >= 0 && gridY < GRID_SIZE) {
            IssueFormationMoveOrder(gs, Vector2{ (float)gridX, (float)gridY });
        }
    }
}

static void HandleBuildModeInput(GameState& gs, UIState& ui, int gridX, int gridY,
                                 bool leftPressed, float time) {
    if (gridX < 0 || gridX >= GRID_SIZE || gridY < 0 || gridY >= GRID_SIZE) return;

    if (leftPressed) {
        BuildingType bt = gs.grid[gridY][gridX].type;
        if (gs.grid[gridY][gridX].isRuined && bt != NONE) {
            if (RestoreRuinedBuilding(gs, gridX, gridY)) {
                PlayWorldSfx(SFX_BUILD, Vector2{ (float)gridX, (float)gridY }, 0.95f);
                SpawnConstructionBurst(gs, Vector2{ (float)gridX, (float)gridY });
            }
        } else if (bt == NONE) {
            if (!IsWithinSafeTerritory(gridX, gridY, gs.territoryLevel)) {
                ShowBanner(gs,
                           TR("경고: 위험한 황무지 밖에는 건설할 수 없습니다!",
                              "WARNING: Cannot build in dangerous wilderness!"),
                           COLOR_HEALTH, 2.5f);
            } else {
                bool blockedByDungeon = false;
                for (const auto& d : gs.dungeons) {
                    if (d.x == gridX && d.y == gridY) blockedByDungeon = true;
                }
                int thCount = 0;
                for (int y = 0; y < GRID_SIZE; ++y) {
                    for (int x = 0; x < GRID_SIZE; ++x) {
                        if (gs.grid[y][x].type == TOWN_HALL) thCount++;
                    }
                }

                if (blockedByDungeon) {
                    ShowBanner(gs,
                               TR("던전 유적 위에는 건설할 수 없습니다!",
                                  "Cannot build on a Dungeon site!"),
                               COLOR_HEALTH, 2.0f);
                } else if (ui.selectedType == TOWN_HALL && thCount >= 1) {
                    ShowBanner(gs,
                               TR("제한: 시청은 구역당 1채만 건설할 수 있습니다!",
                                  "LIMIT: You can only build one Town Hall!"),
                               COLOR_HEALTH, 2.5f);
                } else {
                    int cost = GetBuildingCostSafe(ui.selectedType);
                    if (gs.gold >= cost) {
                        gs.gold -= cost;
                        Building nb;
                        nb.type = ui.selectedType;
                        nb.color = GetBuildingColorSafe(ui.selectedType);
                        nb.spawnTime = time;
                        nb.height = GetBuildingHeightSafe(ui.selectedType);
                        nb.level = 1;
                        nb.autoCraftIron = true;
                        if (nb.type == WARD_PYLON && gs.townDarkCore >= 1) {
                            gs.townDarkCore -= 1;
                            nb.wardFuel = GetConfig().combat.ward.fuelPerCore;
                        }
                        gs.grid[gridY][gridX] = nb;
                        UpdateFogOfWar(gs);
                        PlayWorldSfx(SFX_BUILD, Vector2{ (float)gridX, (float)gridY }, 0.90f);
                        SpawnConstructionBurst(gs, Vector2{ (float)gridX, (float)gridY });
                        if (gs.onboardingStage > 0) UpdateOnboardingProgress(gs);
                    } else {
                        std::string msg = (GetLanguage() == LANG_KO)
                            ? ("골드 부족: 건설에 " + std::to_string(cost) + "g가 필요합니다!")
                            : ("NOT ENOUGH GOLD: Requires " + std::to_string(cost) + "g!");
                        ShowBanner(gs, msg, COLOR_HEALTH, 2.5f);
                    }
                }
            }
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        BuildingType delType = gs.grid[gridY][gridX].type;
        bool wasRuined = gs.grid[gridY][gridX].isRuined;
        if (delType == TOWN_HALL) {
            ShowBanner(gs,
                       TR("제한: 시청은 철거할 수 없습니다!",
                          "LIMIT: Cannot demolish the Town Hall!"),
                       COLOR_HEALTH, 2.0f);
        } else if (IsWithinSafeTerritory(gridX, gridY, gs.territoryLevel)) {
            if (delType != NONE) {
                if (delType == FOREST) {
                    gs.townFirewood += 15;
                } else if (!wasRuined) {
                    // P0-10 Fix: Ruined structures grant 0g refund (blocks Day-1 Ruins demolish exploit!)
                    int refund = GetBuildingCostSafe(delType) / 2;
                    gs.gold += refund;
                    if (refund > 0) {
                        gs.floatTexts.push_back(FloatingText{
                            "+" + std::to_string(refund) + "g",
                            GetIsometricPos((float)gridX, (float)gridY), 1.4f, COLOR_GOLD
                        });
                    }
                }
                gs.grid[gridY][gridX] = Building{};
                UpdateFogOfWar(gs);
                PlayWorldSfx(delType == FOREST ? SFX_WORK_CHOP : SFX_DEMOLISH, Vector2{ (float)gridX, (float)gridY }, 0.85f);
                if (ui.selectedTileX == gridX && ui.selectedTileY == gridY &&
                    (ui.activePanel == PANEL_HOUSE ||
                     ui.activePanel == PANEL_WORKPLACE ||
                     ui.activePanel == PANEL_TILE)) {
                    ClearInspectSelection(ui);
                }
            }
        } else {
            ShowBanner(gs,
                       TR("경고: 안전 영토 밖은 철거할 수 없습니다!",
                          "WARNING: Cannot clear outside safe territory!"),
                       COLOR_HEALTH, 2.0f);
        }
    }
}

static void HandleInspectModeInput(const GameState& gs, UIState& ui,
                                   Vector2 worldMouse, int gridX, int gridY,
                                   bool leftPressed) {
    if (leftPressed) {
        InspectPickResult pick = ResolveInspectPick(gs, ui, worldMouse, gridX, gridY);
        ClearInspectSelection(ui);
        if (pick.kind == PICK_NPC && pick.npcIndex >= 0 && pick.npcIndex < (int)gs.npcs.size()) {
            ui.selectedNpcIndex = pick.npcIndex;
            ui.activePanel = PANEL_NPC;
            PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (pick.kind == PICK_MONSTER && pick.monsterId != -1) {
            ui.selectedMonsterId = pick.monsterId;
            ui.activePanel = PANEL_MONSTER;
            PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (pick.kind == PICK_DUNGEON && pick.dungeonId != -1) {
            ui.selectedDungeonId = pick.dungeonId;
            ui.activePanel = PANEL_DUNGEON;
            PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (pick.kind == PICK_TILE && pick.tileX >= 0 && pick.tileX < GRID_SIZE &&
                   pick.tileY >= 0 && pick.tileY < GRID_SIZE) {
            ui.selectedTileX = pick.tileX;
            ui.selectedTileY = pick.tileY;
            BuildingType bt = gs.grid[pick.tileY][pick.tileX].type;
            if (gs.grid[pick.tileY][pick.tileX].isRuined) {
                ui.activePanel = PANEL_TILE;
            } else if (bt == TOWN_HALL) {
                ui.activePanel = PANEL_TOWNHALL;
            } else if (bt == TOWN_SQUARE) {
                ui.activePanel = PANEL_PLAZA;
            } else if (bt == PEASANT_HUT) {
                ui.activePanel = PANEL_HOUSE;
            } else if (bt == FARMLAND || bt == WOODCUTTER || bt == BLACKSMITH) {
                ui.activePanel = PANEL_WORKPLACE;
            } else {
                ui.activePanel = PANEL_TILE;
            }
            PlayUiSfx(SFX_UI_CLICK, 0.75f);
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && ui.activePanel != PANEL_NONE) {
        ClearInspectSelection(ui);
        PlayUiSfx(SFX_UI_CLICK, 0.65f);
    }
}

int main(int argc, char** argv) {
    std::string captureDir;
    std::string art3dTestDir;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--smoke-test") == 0) {
            return RunSmokeTest();
        } else if (std::strcmp(argv[i], "--balance-sim") == 0) {
            return RunBalanceSim(100, 3);
        } else if (std::strcmp(argv[i], "--capture-screens") == 0 && (i + 1) < argc) {
            captureDir = argv[++i];
        } else if (std::strcmp(argv[i], "--test-art3d") == 0 && (i + 1) < argc) {
            art3dTestDir = argv[++i];
        }
    }

    if (!art3dTestDir.empty()) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        InitWindow(1280, 720, "Art3D Pilot Baker");
        int rc = RunArt3DPilotCapture(art3dTestDir);
        CloseWindow();
        return rc;
    }

    UserSettings bootSettings;
    if (captureDir.empty()) {
        LoadUserSettings(bootSettings);
    }
    int initW = SCREEN_WIDTH, initH = SCREEN_HEIGHT;
    const char* initLbl = nullptr;
    if (captureDir.empty()) {
        GetResolutionPreset(bootSettings.resIndex, initW, initH, initLbl);
    }

    InitWindow(initW, initH, "Medieval Keep - Frontier Builder & Tactical RPG");
    InitUIFonts();

    std::string cfgErr;
    LoadGameConfigWithMods("data", "mods", &cfgErr);
    LoadGameAssets();
    SetLanguage(bootSettings.language == 1 ? LANG_EN : LANG_KO);
    ApplyColorblindSettings(bootSettings);
    if (captureDir.empty()) {
        ApplyDisplaySettings(bootSettings);
        InitAudioSystem();
        ApplyAudioSettings(bootSettings);
    } else {
        ApplyUiScaleSettings(bootSettings);
    }
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    GameState gs;
    UIState ui;
    ui.settings = bootSettings;
    ui.draftSettings = bootSettings;
    InitFrontierMap(gs, 1);
    ui.screen = SCREEN_TITLE;
    ui.hasSaveFile = HasAnySaveSlot();

    Camera2D camera{};
    camera.zoom = 0.9f;
    camera.rotation = 0.0f;
    camera.offset = Vector2{ (float)GetViewW() * 0.5f, (float)GetViewH() * 0.5f };
    camera.target = GetIsometricPos(20.0f, 20.0f);

    Snowflake snowflakes[MAX_SNOWFLAKES];
    for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
        snowflakes[i].screenPos = Vector2{
            (float)GetRandomValue(0, GetViewW()),
            (float)GetRandomValue(-20, GetViewH())
        };
        snowflakes[i].speed = (float)GetRandomValue(40, 110);
        snowflakes[i].size = (float)GetRandomValue(2, 5);
        snowflakes[i].drift = (float)GetRandomValue(-15, 15) / 10.0f;
    }

    if (!captureDir.empty()) {
        RunCaptureScreens(captureDir, gs, ui, camera, snowflakes);
        UnloadGameAssets();
        UnloadUIFonts();
        CloseWindow();
        return 0;
    }

    SimulationTimers timers;

    while (!WindowShouldClose()) {
        if (ui.shouldExit) break;

        if (ui.pendingApplySettings) {
            ui.pendingApplySettings = false;
            SetLanguage(ui.settings.language == 1 ? LANG_EN : LANG_KO);
            ApplyDisplaySettings(ui.settings);
            ApplyColorblindSettings(ui.settings);
            ApplyAudioSettings(ui.settings);
            SaveUserSettings(ui.settings);
            int vw = GetViewW();
            int vh = GetViewH();
            camera.offset = Vector2{ (float)vw * 0.5f, (float)vh * 0.5f };
            for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
                snowflakes[i].screenPos = Vector2{
                    (float)GetRandomValue(0, vw),
                    (float)GetRandomValue(-20, vh)
                };
            }
        }
        Vector2 shake = GetCameraShakeOffset();
        camera.offset = Vector2{ (float)GetViewW() * 0.5f + shake.x, (float)GetViewH() * 0.5f + shake.y };
        if (IsWindowResized()) {
            ApplyUiScaleSettings(ui.settings);
        }

        float dt = GetFrameTime();
        float time = (float)GetTime();
        Vector2 mousePos = GetMousePosition();
        Vector2 uiMouse = GetUiMouse(mousePos);
        bool leftPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        UpdateSettingsModalDrag(ui, uiMouse);
        UpdateAudioSystem(gs, camera, dt, ui.screen == SCREEN_TITLE);

        // Hot-reload external data/*.json & mods/ overrides without recompiling
        if (IsKeyPressed(KEY_F10)) {
            std::string reloadErr;
            if (LoadGameConfigWithMods("data", "mods", &reloadErr)) {
                ReloadGameAssets();
                ReloadAudioSystem();
                for (int hy = 0; hy < GRID_SIZE; ++hy) {
                    for (int hx = 0; hx < GRID_SIZE; ++hx) {
                        if (gs.grid[hy][hx].type != NONE) {
                            gs.grid[hy][hx].height = GetBuildingHeightSafe(gs.grid[hy][hx].type);
                        }
                    }
                }
                int mc = GetActiveModCount();
                std::string msg = (GetLanguage() == LANG_KO)
                    ? ("데이터·모드 핫리로드 완료 (data/*.json · 모드 " + std::to_string(mc) + "개)")
                    : ("Hot-Reloaded Data & Mods (data/*.json · " + std::to_string(mc) + " mods)");
                ShowBanner(gs, msg, GetSemanticGoodColor(), 3.0f);
            } else {
                ShowBanner(gs, std::string(TR("데이터 리로드 실패: ", "Data Reload Failed: ")) + reloadErr,
                           GetSemanticBadColor(), 4.0f);
            }
        }

        // Main Title Screen Loop
        if (ui.screen == SCREEN_TITLE) {
            if (IsKeyPressed(KEY_ESCAPE) && ui.showSettingsModal) {
                ui.showSettingsModal = false;
            } else if (IsKeyPressed(KEY_ESCAPE) && ui.showSaveModal) {
                ui.showSaveModal = false;
            } else if (IsKeyPressed(KEY_ESCAPE) && ui.showControlsModal) {
                ui.showControlsModal = false;
            } else if (IsKeyPressed(KEY_ESCAPE) && ui.showRulesModal) {
                ui.showRulesModal = false;
            } else if (IsKeyPressed(KEY_ENTER) && !ui.showControlsModal && !ui.showRulesModal &&
                       !ui.showSettingsModal && !ui.showSaveModal) {
                InitFrontierMap(gs, 1, ui.selectedNewGameOrigin, ui.enableRuinsOnboarding, &ui.pendingRuleset);
                ui.screen = SCREEN_PLAYING;
                ResetSessionTransientUI(ui);
                ui.showPauseMenu = false;
                ui.isTimePaused = false;
                ResetTutorialForNewGame(ui, ui.enableRuinsOnboarding);
                camera.target = GetIsometricPos(20.0f, 20.0f);
                camera.zoom = 0.9f;
                ShowBanner(gs, TR("새로운 개척지에 오신 것을 환영합니다!",
                                  "Welcome to the New Frontier!"), COLOR_GOLD, 3.5f);
            } else {
                Vector2 centerIso = GetIsometricPos(20.0f, 20.0f);
                camera.target = Vector2{
                    centerIso.x + cosf(time * 0.25f) * 140.0f,
                    centerIso.y + sinf(time * 0.20f) * 70.0f
                };
                camera.zoom = 0.92f;
                StepWorldSimulation(gs, ui, dt, 0.6f, snowflakes, timers, false);
                HandleTitleScreen(gs, ui, uiMouse, leftPressed);
                if (ui.screen == SCREEN_PLAYING) {
                    camera.target = GetIsometricPos(20.0f, 20.0f);
                    camera.zoom = 0.9f;
                }
            }

            BeginDrawing();
            ClearBackground(COLOR_BG);
            RenderWorldScene(gs, ui, camera, snowflakes, -1, -1, true, mousePos, time);
            {
                float uSc = GetUiScale();
                rlPushMatrix();
                rlScalef(uSc, uSc, 1.0f);
                DrawTitleScreen(gs, ui, uiMouse, time);
                rlPopMatrix();
            }
            EndDrawing();
            continue;
        }

        // ESC hierarchy & Time Speed Shortcuts
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (ui.showSettingsModal) {
                ui.showSettingsModal = false;
            } else if (ui.showSaveModal) {
                ui.showSaveModal = false;
            } else if (ui.showControlsModal) {
                ui.showControlsModal = false;
            } else if (ui.showBuildMenu) {
                ui.showBuildMenu = false;
            } else if (ui.activePanel != PANEL_NONE) {
                ClearInspectSelection(ui);
            } else if (ui.commandMode) {
                ui.commandMode = false;
                ClearTroopSelection(gs);
            } else {
                ui.showPauseMenu = !ui.showPauseMenu;
            }
        }
        bool endingOverlay = (gs.achievedEnding != ENDING_NONE && !gs.endingDismissed);
        bool anyModalOpen = (ui.showPauseMenu || ui.showSettingsModal || ui.showControlsModal || ui.showSaveModal || endingOverlay);

        if (IsKeyPressed(KEY_SPACE) && !anyModalOpen) {
            ui.isTimePaused = !ui.isTimePaused;
        }
        if (!anyModalOpen && (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))) {
            ui.speedStep = std::min(5, ui.speedStep + 1);
            ui.isTimePaused = false;
        }
        if (!anyModalOpen && (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))) {
            ui.speedStep = std::max(1, ui.speedStep - 1);
        }
        if (anyModalOpen) dt = 0.0f;

        // Global Shortcuts (gated when any modal overlay is open)
        if (IsKeyPressed(KEY_GRAVE)) {
            ui.devMode = !ui.devMode;
            if (!ui.devMode) ui.timeScale = 1.0f;
        }
        if (IsKeyPressed(KEY_Q)) {
            if (ui.showPauseMenu && !ui.showSettingsModal && !ui.showControlsModal && !ui.showSaveModal) {
                ui.shouldExit = true;
            } else if (!anyModalOpen) {
                ui.activePanel = (ui.activePanel == PANEL_QUESTS) ? PANEL_NONE : PANEL_QUESTS;
                ui.showBuildMenu = false;
            }
        }
        if (!anyModalOpen) {
            if (IsKeyPressed(KEY_B)) {
                ui.showBuildMenu = !ui.showBuildMenu;
                if (ui.showBuildMenu) {
                    ClearInspectSelection(ui);
                    ui.commandMode = false;
                    ClearTroopSelection(gs);
                }
            }
            if (IsKeyPressed(KEY_M)) {
                ui.activePanel = (ui.activePanel == PANEL_MILITARY) ? PANEL_NONE : PANEL_MILITARY;
                ui.showBuildMenu = false;
            }
            if (IsKeyPressed(KEY_C)) {
                ui.commandMode = !ui.commandMode;
                if (ui.commandMode) ui.showBuildMenu = false;
                else ClearTroopSelection(gs);
            }
            if (IsKeyPressed(KEY_F)) {
                gs.formation = (FormationType)(((int)gs.formation + 1) % 5);
                ReFormTroopsInPlace(gs);
            }
            if (IsKeyPressed(KEY_R)) IssueRetreatOrder(gs);
            if (IsKeyPressed(KEY_V)) {
                TriggerLordCommandSkill(gs);
            }
            if (IsKeyPressed(KEY_L)) {
                ui.activePanel = (ui.activePanel == PANEL_CHRONICLE) ? PANEL_NONE : PANEL_CHRONICLE;
                ui.showBuildMenu = false;
            }
            if (IsKeyPressed(KEY_K)) {
                ui.activePanel = (ui.activePanel == PANEL_CAMPAIGN) ? PANEL_NONE : PANEL_CAMPAIGN;
                ui.showBuildMenu = false;
            }
            if (IsKeyPressed(KEY_P)) {
                ui.activePanel = (ui.activePanel == PANEL_POPULATION) ? PANEL_NONE : PANEL_POPULATION;
                ui.showBuildMenu = false;
            }
            if (IsKeyPressed(KEY_H)) {
                ui.activeLens = (HeatmapLens)(((int)ui.activeLens + 1) % (int)LENS_COUNT);
                std::string lMsg = std::string(TR("히트맵 렌즈: ", "Heatmap Lens: ")) + GetHeatmapLensName(ui.activeLens);
                ShowBanner(gs, lMsg, (ui.activeLens != LENS_NONE) ? COLOR_GOLD : COLOR_TEXT_MUTED, 2.0f);
            }
            if (IsKeyPressed(KEY_TAB)) {
                ui.activePanel = (ui.activePanel == PANEL_ECONOMY) ? PANEL_NONE : PANEL_ECONOMY;
                ui.showBuildMenu = false;
            }
            if (IsKeyPressed(KEY_F5)) {
                if (gs.ruleset.ironman) {
                    ShowBanner(gs, TR("철인 모드: 매일 자동저장 전용 (수동 저장 잠금)",
                                      "IRONMAN MODE: Daily AutoSave only (Manual save locked)"), GetSemanticBadColor(), 2.8f);
                } else if (SaveGame(gs, "savegame.dat")) {
                    ui.hasSaveFile = true;
                    PlayUiSfx(SFX_GOLD, 0.7f);
                    ShowBanner(gs, TR("저장 완료 (savegame.dat)", "GAME SAVED (savegame.dat)"), GetSemanticGoodColor(), 3.0f);
                }
            }
            if (IsKeyPressed(KEY_F9)) {
                if (gs.ruleset.ironman) {
                    ShowBanner(gs, TR("철인 모드: 수동 불러오기가 잠겨 있습니다 (자동저장 전용)",
                                      "IRONMAN MODE: Manual load is disabled (Auto-save only)"), GetSemanticBadColor(), 3.0f);
                } else if (LoadGame(gs, "savegame.dat")) {
                    ResetSessionTransientUI(ui);
                    PlayUiSfx(SFX_UI_PANEL, 0.85f);
                    ShowBanner(gs, TR("불러오기 완료 (savegame.dat)", "GAME LOADED (savegame.dat)"), COLOR_GOLD, 3.0f);
                }
            }
            if (IsKeyPressed(KEY_E)) {
                ExpandTerritory(gs);
            }
            if (IsKeyPressed(KEY_HOME)) {
                camera.target = GetIsometricPos(20.0f, 20.0f);
                PlayUiSfx(SFX_UI_CLICK, 0.7f);
            }

            // RTS Camera Bookmarks: Ctrl+F1..F4 save view, F1..F4 recall view
            bool ctrlHeld = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
            const int fKeys[4] = { KEY_F1, KEY_F2, KEY_F3, KEY_F4 };
            for (int b = 0; b < 4; ++b) {
                if (IsKeyPressed(fKeys[b])) {
                    if (ctrlHeld) {
                        ui.camBookmarks[b] = camera.target;
                        ui.hasCamBookmark[b] = true;
                        PlayUiSfx(SFX_UI_CLICK, 0.8f);
                        std::string bmMsg = (GetLanguage() == LANG_KO)
                            ? ("카메라 위치 북마크 F" + std::to_string(b + 1) + " 저장")
                            : ("Saved Camera Bookmark F" + std::to_string(b + 1));
                        ShowBanner(gs, bmMsg, COLOR_GOLD, 1.6f);
                    } else if (ui.hasCamBookmark[b]) {
                        camera.target = ui.camBookmarks[b];
                        PlayUiSfx(SFX_UI_CLICK, 0.7f);
                    }
                }
            }

            // Build category quick keys (1/2/3 when Build Menu open) OR RTS Control Groups (Ctrl+1..4 / 1..4)
            if (ui.showBuildMenu) {
                if (IsKeyPressed(KEY_ONE))   { ui.buildCategory = 1; ui.selectedType = TOWN_HALL; PlayUiSfx(SFX_UI_CLICK, 0.7f); }
                if (IsKeyPressed(KEY_TWO))   { ui.buildCategory = 2; ui.selectedType = WOODCUTTER; PlayUiSfx(SFX_UI_CLICK, 0.7f); }
                if (IsKeyPressed(KEY_THREE)) { ui.buildCategory = 3; ui.selectedType = PEASANT_HUT; PlayUiSfx(SFX_UI_CLICK, 0.7f); }
            } else {
                const int gKeys[4] = { KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR };
                for (int g = 0; g < 4; ++g) {
                    if (IsKeyPressed(gKeys[g])) {
                        if (ctrlHeld) {
                            ui.controlGroups[g].clear();
                            for (const auto& n : gs.npcs) {
                                if (n.isSelected && (n.isMilitia || n.isHiredMerc || n.isLord)) {
                                    ui.controlGroups[g].push_back(n.id);
                                }
                            }
                            if (!ui.controlGroups[g].empty()) {
                                PlayUiSfx(SFX_UI_CLICK, 0.85f);
                                std::string gMsg = (GetLanguage() == LANG_KO)
                                    ? ("부대 지정 [" + std::to_string(g + 1) + "번] (" + std::to_string(ui.controlGroups[g].size()) + "명)")
                                    : ("Assigned Squad [" + std::to_string(g + 1) + "] (" + std::to_string(ui.controlGroups[g].size()) + " units)");
                                ShowBanner(gs, gMsg, GetSemanticAllyColor(), 1.8f);
                            }
                        } else if (!ui.controlGroups[g].empty()) {
                            ClearTroopSelection(gs);
                            float cx = 0.0f, cy = 0.0f;
                            int matched = 0;
                            for (int uid : ui.controlGroups[g]) {
                                int idx = FindNpcById(gs, uid);
                                if (idx >= 0 && (gs.npcs[idx].isMilitia || gs.npcs[idx].isHiredMerc || gs.npcs[idx].isLord)) {
                                    gs.npcs[idx].isSelected = true;
                                    Vector2 wp = GetIsometricPos(gs.npcs[idx].gridPos.x, gs.npcs[idx].gridPos.y);
                                    cx += wp.x; cy += wp.y;
                                    matched++;
                                }
                            }
                            if (matched > 0) {
                                ui.commandMode = true;
                                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                                if (ui.lastGroupKey == g && (time - ui.lastGroupTapTime) < 0.42f) {
                                    camera.target = Vector2{ cx / (float)matched, cy / (float)matched };
                                }
                                ui.lastGroupKey = g;
                                ui.lastGroupTapTime = time;
                            }
                        }
                    }
                }
            }
        }

        if (ui.devMode) {
            if (IsKeyPressed(KEY_Y)) {
                gs.currentSeason = (Season)(((int)gs.currentSeason + 1) % 4);
                gs.currentDay = 1;
                gs.dayTimer = 0.0f;
            }
            if (IsKeyPressed(KEY_G)) {
                gs.gold += 1000;
                ShowBanner(gs, TR("개발자: +1000 골드 추가됨", "DEV: +1000 Gold Added"), COLOR_GOLD, 2.0f);
            }
            ui.timeScale = IsKeyDown(KEY_T) ? 15.0f : GetSpeedMultiplier(ui.speedStep);
        } else {
            ui.timeScale = GetSpeedMultiplier(ui.speedStep);
            if (!anyModalOpen && IsKeyPressed(KEY_T)) {
                if (!ui.showTutorialPanel || ui.tutorialMinimized) {
                    ui.showTutorialPanel = true;
                    ui.tutorialMinimized = false;
                } else {
                    ui.showTutorialPanel = false;
                }
                PlayUiSfx(SFX_UI_PANEL, 0.85f);
            }
        }

        // Camera Controls (paused when any modal overlay is open)
        if (!anyModalOpen) {
            float camSpeed = 520.0f * GetFrameTime();
            if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    camera.target.y -= camSpeed / camera.zoom;
            if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  camera.target.y += camSpeed / camera.zoom;
            if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  camera.target.x -= camSpeed / camera.zoom;
            if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) camera.target.x += camSpeed / camera.zoom;
            if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
                Vector2 md = GetMouseDelta();
                camera.target.x -= md.x / camera.zoom;
                camera.target.y -= md.y / camera.zoom;
            }
            float wheelMove = GetMouseWheelMove();
            if (wheelMove != 0.0f) {
                camera.zoom = std::max(0.35f, std::min(2.0f, camera.zoom + wheelMove * 0.08f));
            }
        }

        // Simulation Step
        if (!anyModalOpen && !ui.isTimePaused) {
            StepWorldSimulation(gs, ui, dt, ui.timeScale, snowflakes, timers, false);
        }
        SanitizeActivePanel(gs, ui);
        SyncTutorialState(gs, ui);

        // Mouse & World Interaction
        Vector2 worldMouse = GetScreenToWorld2D(mousePos, camera);
        Vector2 cartesian = GetCartesianCoords(worldMouse);
        int gridX = (int)floor(cartesian.x + 0.5f);
        int gridY = (int)floor(cartesian.y + 0.5f);
        ui.hoverGridX = gridX;
        ui.hoverGridY = gridY;
        ui.cameraZoom = camera.zoom;

        bool overUI = IsMouseOverUI(gs, ui, uiMouse);
        ui.hoverInspectNpc = -1;
        ui.hoverInspectTileX = -1;
        ui.hoverInspectTileY = -1;
        if (!overUI && !ui.commandMode && !ui.showBuildMenu && !anyModalOpen) {
            InspectPickResult hPick = ResolveInspectPick(gs, ui, worldMouse, gridX, gridY);
            if (hPick.kind == PICK_NPC) ui.hoverInspectNpc = hPick.npcIndex;
            else if (hPick.kind == PICK_TILE) {
                ui.hoverInspectTileX = hPick.tileX;
                ui.hoverInspectTileY = hPick.tileY;
            }
        }
        if (overUI || anyModalOpen) {
            HandleUIInteractions(gs, ui, uiMouse, leftPressed);
            // Smooth continuous dragging for Economy Tax Rate Slider (0..200%, 5% step)
            if (ui.isDraggingTaxSlider) {
                if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || anyModalOpen ||
                    ui.activePanel != PANEL_ECONOMY || ui.econTab != 0) {
                    ui.isDraggingTaxSlider = false;
                } else {
                    Vector2 dMouse = MapUiToDrawerLocal(uiMouse);
                    float trackX = (float)UI_PANEL_X + 52.0f;
                    float trackW = 304.0f;
                    float t = fmaxf(0.0f, fminf(1.0f, (dMouse.x - trackX) / trackW));
                    SetTaxRatePct(gs, ((int)roundf(t * 40.0f)) * 5);
                }
            }
            // Smooth drag-to-pan while holding left button inside minimap canvas
            Rectangle mmCanvasR = GetMinimapCanvasRect();
            if (!anyModalOpen && CheckCollisionPointRec(uiMouse, mmCanvasR)) {
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                    ui.minimapJumpTarget = MinimapPointToGrid(uiMouse);
                } else if (ui.commandMode && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                    ui.minimapCommandTarget = MinimapPointToGrid(uiMouse);
                }
            }
        } else if (ui.commandMode) {
            HandleCommandModeInput(gs, ui, camera, mousePos, worldMouse, gridX, gridY, leftPressed);
        } else if (ui.showBuildMenu) {
            HandleBuildModeInput(gs, ui, gridX, gridY, leftPressed, time);
        } else {
            HandleInspectModeInput(gs, ui, worldMouse, gridX, gridY, leftPressed);
        }

        if (ui.minimapJumpTarget.x >= 0.0f) {
            camera.target = GetIsometricPos(ui.minimapJumpTarget.x, ui.minimapJumpTarget.y);
            ui.minimapJumpTarget = Vector2{ -1.0f, -1.0f };
        }
        if (ui.minimapCommandTarget.x >= 0.0f) {
            IssueFormationMoveOrder(gs, ui.minimapCommandTarget);
            ShowBanner(gs, TR("미니맵 지휘 이동 명령 하달!", "Minimap RTS Move Order Issued!"), COLOR_SELECT, 1.8f);
            ui.minimapCommandTarget = Vector2{ -1.0f, -1.0f };
        }
        ui.cameraGridCenter = GetCartesianCoords(camera.target);

        SanitizeActivePanel(gs, ui);

        // Render Frame
        BeginDrawing();
        ClearBackground(COLOR_BG);
        RenderWorldScene(gs, ui, camera, snowflakes, gridX, gridY, overUI, mousePos, time);
        {
            float uSc = GetUiScale();
            rlPushMatrix();
            rlScalef(uSc, uSc, 1.0f);
            DrawHUDAndPanels(gs, ui, uiMouse);
            rlPopMatrix();
        }
        EndDrawing();
    }

    ShutdownAudioSystem();
    UnloadGameAssets();
    UnloadUIFonts();
    CloseWindow();
    return 0;
}
