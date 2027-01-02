#ifndef MEDIEVAL_CORE_EXPORTS
#define MEDIEVAL_CORE_EXPORTS
#endif
#include "core_api.h"
#include "core_internal.h"

#include "audio.h"
#include "config.h"
#include "constants.h"
#include "loc.h"
#include "military.h"
#include "save_system.h"
#include "settlement_systems.h"
#include "simulation.h"
#include "types.h"
#include "ui_panels.h"
#include "utils.h"
#include "vfx.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

// Implemented in core_audio_stub.cpp
int32_t CoreAudio_DrainQueue(CoreAudioEvent* outEvents, int32_t maxCount);
float CoreAudio_GetCombatIntensity();
void CoreAudio_DecayCombat(float dt);

namespace {
int32_t CopyStringToBuf(const std::string& src, char* outBuf, int32_t bufSize) {
    return CoreCopyStr(src, outBuf, bufSize);
}
std::string JsonEscape(const std::string& s) {
    return CoreJsonEsc(s);
}

void InitSnowflakes(Snowflake snowflakes[MAX_SNOWFLAKES]) {
    for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
        snowflakes[i].screenPos = Vector2{
            static_cast<float>(GetRandomValue(0, SCREEN_WIDTH)),
            static_cast<float>(GetRandomValue(-20, SCREEN_HEIGHT))
        };
        snowflakes[i].speed = static_cast<float>(GetRandomValue(40, 110));
        snowflakes[i].size = static_cast<float>(GetRandomValue(2, 5));
        snowflakes[i].drift = static_cast<float>(GetRandomValue(-15, 15)) / 10.0f;
    }
}

const char* GetMonsterTypeName(MonsterType mt) {
    switch (mt) {
        case SLIME:        return TR("슬라임", "Slime");
        case WOLF:         return TR("야생 늑대", "Dire Wolf");
        case ORC:          return TR("오크 약탈자", "Orc Raider");
        case DEMON_KNIGHT: return TR("마왕군 기사", "Demon Knight");
        default:           return TR("몬스터", "Monster");
    }
}
} // namespace

extern "C" {

CORE_API int32_t Core_GetAbiVersion(void) {
    return MEDIEVAL_CORE_ABI_VERSION;
}

CORE_API void* Core_Create(const char* workDirUtf8) {
    auto* c = new CoreContext();
    if (workDirUtf8 && workDirUtf8[0] != '\0') {
        c->workDir = workDirUtf8;
        std::error_code ec;
        std::filesystem::current_path(std::filesystem::u8path(c->workDir), ec);
    }

    std::string cfgErr;
    LoadGameConfigWithMods("data", "mods", &cfgErr);
    SetLanguage(LANG_KO);
    InitSnowflakes(c->snowflakes);
    InitFrontierMap(c->gs, 1, LORD_KNIGHT, false, nullptr);
    c->ui.screen = SCREEN_PLAYING;
    c->ui.hasSaveFile = HasAnySaveSlot();
    return static_cast<void*>(c);
}

CORE_API void Core_Destroy(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    delete c;
}

CORE_API int32_t Core_NewGame(void* ctx, int32_t lordOrigin, int32_t enableRuins,
                              int32_t challenge, uint32_t seed) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;

    CustomRuleset rules;
    rules.mapSeed = (seed != 0u) ? seed : 1042u;
    int ch = std::clamp(challenge, 0, static_cast<int>(CHALLENGE_COUNT) - 1);
    if (ch > 0) ApplyChallengePreset(rules, static_cast<ChallengeMode>(ch));

    int orig = std::clamp(lordOrigin, 0, static_cast<int>(LORD_SMITH));
    c->timers = SimulationTimers{};
    c->elapsedSimTime = 0.0f;
    InitFrontierMap(c->gs, 1, static_cast<LordOrigin>(orig), enableRuins != 0, &rules);
    c->ui.screen = SCREEN_PLAYING;
    return 1;
}

CORE_API int32_t Core_ReloadConfigs(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    std::string cfgErr;
    return LoadGameConfigWithMods("data", "mods", &cfgErr) ? 1 : 0;
}

CORE_API void Core_Step(void* ctx, float dt, float timeScale, int32_t paused) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return;
    float clampedDt = std::clamp(dt, 0.0f, 0.1f);
    CoreAudio_DecayCombat(clampedDt);
    if (paused != 0 || timeScale <= 0.0f) return;
    c->elapsedSimTime += clampedDt * timeScale;
    StepWorldSimulation(c->gs, c->ui, clampedDt, timeScale, c->snowflakes, c->timers, false);
}

CORE_API void Core_SetLanguage(void* ctx, int32_t lang) {
    (void)ctx;
    SetLanguage(lang == 1 ? LANG_EN : LANG_KO);
}

CORE_API int32_t Core_GetLanguage(void* ctx) {
    (void)ctx;
    return (GetLanguage() == LANG_EN) ? 1 : 0;
}

CORE_API void Core_SetColorblindMode(void* ctx, int32_t enabled) {
    (void)ctx;
    SetColorblindMode(enabled != 0);
}

CORE_API int32_t Core_GetHudSnap(void* ctx, CoreHudSnap* outSnap) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outSnap) return 0;

    const GameState& gs = c->gs;
    CoreHudSnap s{};
    s.gold = gs.gold;
    s.townMeat = gs.townMeat;
    s.townPlant = gs.townPlant;
    s.townFirewood = gs.townFirewood;
    s.townWeapons = gs.townWeapons;
    s.townRareWeapons = gs.townRareWeapons;
    s.townIronArmor = gs.townIronArmor;
    s.townRunicArmor = gs.townRunicArmor;
    s.townDarkCore = gs.townDarkCore;

    s.currentYear = gs.currentYear;
    s.currentSeason = static_cast<int32_t>(gs.currentSeason);
    s.currentDay = gs.currentDay;
    s.totalDaysElapsed = gs.totalDaysElapsed;
    s.currentWeather = static_cast<int32_t>(gs.currentWeather);
    s.dayTimer = gs.dayTimer;
    s.dayDuration = DAY_DURATION;

    s.territoryLevel = gs.territoryLevel;
    s.campaignStage = gs.campaignStage;
    s.frontierSector = gs.frontierSector;
    s.currentBiome = static_cast<int32_t>(gs.currentBiome);

    s.citizenCount = GetCivilianCount(gs);
    s.citizenCap = GetTerritoryMaxNpcs(gs);
    s.housingCap = GetTotalHousingCapacity(gs);
    s.adventurerCount = GetAdventurerCount(gs);
    s.adventurerCap = GetInnCapacity(gs);

    int guards = 0;
    int militia = 0;
    int selectedTroops = 0;
    for (const auto& n : gs.npcs) {
        if (n.isGuard) guards++;
        if (n.isMilitia) militia++;
        if (n.isSelected && (n.isMilitia || n.isHiredMerc || n.isLord)) selectedTroops++;
    }
    int activeDng = 0;
    for (const auto& d : gs.dungeons) {
        if (!d.cleared) activeDng++;
    }
    s.guardCount = guards;
    s.militiaCount = militia;
    s.monsterCount = static_cast<int32_t>(gs.monsters.size());
    s.activeDungeonCount = activeDng;
    s.sickCount = CountSickCitizens(gs);
    s.familyCount = static_cast<int32_t>(GetUniqueFamilyIds(gs).size());

    s.prosperityScore = gs.prosperityScore;
    s.settlementUnrest = gs.settlementUnrest;
    s.taxRatePct = GetEffectiveTaxRatePct(gs);
    s.lastDayNet = gs.econ.lastDayNet;
    s.projectedDailyTax = ComputeProjectedDailyTax(gs);
    s.marketRegime = static_cast<int32_t>(gs.marketRegime);

    AttractionBreakdown attr = ComputeSettlementAttraction(gs);
    s.attractionTotal = attr.total;
    s.immigrantProgress = gs.immigrantProgress;
    s.adventurerImmigrantProgress = gs.adventurerImmigrantProgress;
    s.settlerCharterDays = gs.settlerCharterDays;
    s.birthSubsidyEnabled = gs.birthSubsidyEnabled ? 1 : 0;
    s.emigrationWarningDays = gs.emigrationWarningDays;

    s.activeFestival = static_cast<int32_t>(gs.activeFestival);
    s.festivalDaysLeft = gs.festivalDaysLeft;
    s.sanitationDays = gs.sanitationDays;
    s.hasInfirmary = HasActiveInfirmary(gs) ? 1 : 0;

    s.invasionActive = gs.invasionActive ? 1 : 0;
    s.invasionWave = gs.invasionWave;
    s.invasionTelegraphDays = gs.invasionTelegraphDays;
    s.fogEnabled = gs.fogEnabled ? 1 : 0;
    s.fogExploredPct = GetFogExploredPct(gs);
    s.guildRankIndex = GetGuildRankIndex(gs);
    s.guildReputation = gs.guildReputation;
    s.lordOrigin = static_cast<int32_t>(gs.lordOrigin);
    s.lordDeployed = gs.lordDeployed ? 1 : 0;
    s.lordWoundedDays = gs.lordWoundedDays;
    s.lordSkillCooldown = gs.lordSkillCooldown;
    s.lordSkillBuffTimer = gs.lordSkillBuffTimer;
    s.formation = static_cast<int32_t>(gs.formation);
    s.selectedTroopCount = selectedTroops;
    s.caravanActive = gs.activeCaravan.active ? 1 : 0;
    s.caravanX = gs.activeCaravan.gridPos.x;
    s.caravanY = gs.activeCaravan.gridPos.y;
    s.colorblindMode = IsColorblindMode() ? 1 : 0;
    s.language = (GetLanguage() == LANG_EN) ? 1 : 0;
    s.combatAudioIntensity = CoreAudio_GetCombatIntensity();
    s.bannerTimer = gs.bannerTimer;
    s.bannerR = gs.bannerColor.r;
    s.bannerG = gs.bannerColor.g;
    s.bannerB = gs.bannerColor.b;

    *outSnap = s;
    return 1;
}

CORE_API int32_t Core_GetBannerText(void* ctx, char* outBuf, int32_t bufSize) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    return CopyStringToBuf(c->gs.bannerMsg, outBuf, bufSize);
}

CORE_API int32_t Core_GetGridTiles(void* ctx, CoreTileSnap* outTiles, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outTiles || maxCount < GRID_SIZE * GRID_SIZE) return 0;
    const GameState& gs = c->gs;

    int32_t idx = 0;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            Color floorCol = GetFloorColor(x, y, gs.currentSeason, gs.territoryLevel, gs.currentBiome);
            Color bldCol = (b.type != NONE) ? GetBuildingColorSafe(b.type) : Color{ 0, 0, 0, 0 };

            CoreTileSnap t{};
            t.buildingType = static_cast<int32_t>(b.type);
            t.level = b.level;
            t.backyard = static_cast<int32_t>(b.backyard);
            t.farmState = b.farmState;
            t.farmProgress = b.farmProgress;
            t.hp = b.hp;
            t.maxHp = b.maxHp;
            t.height = b.height;
            t.assignedFamilyId = b.assignedFamilyId;
            t.maxWorkers = GetBuildingMaxWorkers(b);
            t.wardMode = static_cast<int32_t>(b.wardMode);
            t.wardEnabled = b.wardEnabled ? 1 : 0;
            t.isRuined = b.isRuined ? 1 : 0;
            t.fogState = gs.fogEnabled ? gs.fogGrid[y][x] : 2;
            t.inTerritory = IsWithinSafeTerritory(x, y, gs.territoryLevel) ? 1 : 0;
            t.floorR = floorCol.r;
            t.floorG = floorCol.g;
            t.floorB = floorCol.b;
            t.bldR = bldCol.r;
            t.bldG = bldCol.g;
            t.bldB = bldCol.b;
            outTiles[idx++] = t;
        }
    }
    return idx;
}

CORE_API int32_t Core_GetHeatmapOverlay(void* ctx, int32_t lens, CoreColorRgba* outColors, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outColors || maxCount < GRID_SIZE * GRID_SIZE) return 0;
    const GameState& gs = c->gs;

    std::memset(outColors, 0, static_cast<size_t>(GRID_SIZE * GRID_SIZE) * sizeof(CoreColorRgba));
    if (lens <= LENS_NONE || lens >= LENS_COUNT) return GRID_SIZE * GRID_SIZE;

    struct WardEntry { float x, y, r; WardMode mode; };
    struct TowerEntry { float x, y; };
    std::vector<WardEntry> wardCache;
    std::vector<TowerEntry> wtCache;
    float effWtRange = GetConfig().combat.watchtower.range;
    if (gs.currentWeather == WEATHER_BLIZZARD) effWtRange = std::max(2.0f, effWtRange - 1.5f);

    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.isRuined) continue;
            if (b.type == WARD_PYLON && b.wardEnabled && b.wardFuel > 0.0f) {
                wardCache.push_back(WardEntry{ static_cast<float>(x), static_cast<float>(y),
                                               GetWardEffectiveRadius(gs, b.wardMode), b.wardMode });
            } else if (b.type == WATCHTOWER) {
                wtCache.push_back(TowerEntry{ static_cast<float>(x), static_cast<float>(y) });
            }
        }
    }

    Color goodCol = GetSemanticGoodColor();
    Color badCol = GetSemanticBadColor();
    Color enemyCol = GetSemanticEnemyColor();

    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (gs.fogEnabled && gs.fogGrid[y][x] == 0) continue;
            const Building& hb = gs.grid[y][x];
            Color ov{ 0, 0, 0, 0 };

            if (lens == LENS_WARMTH) {
                bool inThermal = false;
                for (const auto& wc : wardCache) {
                    if (wc.mode == WARD_THERMAL && GridDist(static_cast<float>(x), static_cast<float>(y), wc.x, wc.y) <= wc.r) {
                        inThermal = true; break;
                    }
                }
                if (inThermal) {
                    ov = Color{ 236, 174, 76, 92 };
                } else if (hb.type == PEASANT_HUT && !hb.isRuined) {
                    ov = (hb.level >= 2 && hb.backyard == BACKYARD_HEARTH)
                        ? Color{ 238, 198, 86, 118 } : Color{ 196, 130, 72, 80 };
                } else if (IsWithinSafeTerritory(x, y, gs.territoryLevel)) {
                    ov = (gs.currentSeason == WINTER || gs.currentBiome == BIOME_TUNDRA)
                        ? Color{ 76, 146, 206, 72 } : Color{ 84, 152, 124, 38 };
                }
            } else if (lens == LENS_DEFENSE) {
                bool inTower = false;
                for (const auto& wt : wtCache) {
                    if (GridDist(static_cast<float>(x), static_cast<float>(y), wt.x, wt.y) <= effWtRange) {
                        inTower = true; break;
                    }
                }
                bool inWard = false;
                for (const auto& wc : wardCache) {
                    if ((wc.mode == WARD_SNARE || wc.mode == WARD_SANCTIFIED) &&
                        GridDist(static_cast<float>(x), static_cast<float>(y), wc.x, wc.y) <= wc.r) {
                        inWard = true; break;
                    }
                }
                bool nearThreat = false;
                for (const auto& mon : gs.monsters) {
                    int mgx = ClampGridCoord(static_cast<int>(std::floor(mon.gridPos.x + 0.5f)));
                    int mgy = ClampGridCoord(static_cast<int>(std::floor(mon.gridPos.y + 0.5f)));
                    if (gs.fogEnabled && !IsTileVisible(gs, mgx, mgy)) continue;
                    if (GridDist(static_cast<float>(x), static_cast<float>(y), mon.gridPos.x, mon.gridPos.y) <= 2.8f) {
                        nearThreat = true; break;
                    }
                }
                if (!nearThreat) {
                    for (const auto& dng : gs.dungeons) {
                        if (gs.fogEnabled && !IsTileExplored(gs, dng.x, dng.y)) continue;
                        if (!dng.cleared && GridDist(static_cast<float>(x), static_cast<float>(y),
                                                     static_cast<float>(dng.x), static_cast<float>(dng.y)) <= 3.0f) {
                            nearThreat = true; break;
                        }
                    }
                }
                if (nearThreat) {
                    ov = Color{ enemyCol.r, enemyCol.g, enemyCol.b, 108 };
                } else if (inWard) {
                    ov = Color{ 156, 98, 214, 84 };
                } else if (inTower) {
                    ov = Color{ 78, 148, 214, 72 };
                } else if (gs.lordDeployed && IsWithinLordAura(gs, Vector2{ static_cast<float>(x), static_cast<float>(y) })) {
                    ov = Color{ 214, 184, 122, 68 };
                }
            } else if (lens == LENS_WEALTH) {
                if (hb.type == PEASANT_HUT && !hb.isRuined) {
                    float fg = GetHouseFamiliesGold(gs, x, y);
                    ov = (fg >= 200.0f) ? Color{ 214, 184, 122, 122 }
                       : (fg >= 80.0f ? Color{ goodCol.r, goodCol.g, goodCol.b, 112 }
                                      : Color{ badCol.r, badCol.g, badCol.b, 112 });
                } else if (hb.type == TOWN_SQUARE || hb.type == TOWN_HALL) {
                    ov = Color{ 214, 184, 122, 58 };
                }
            } else if (lens == LENS_WORK) {
                if ((hb.type == FARMLAND || hb.type == WOODCUTTER || hb.type == BLACKSMITH) && !hb.isRuined) {
                    int cw = CountAssignedWorkers(gs, x, y);
                    int mw = GetBuildingMaxWorkers(hb);
                    if (hb.type == FARMLAND && hb.farmState == 1) ov = Color{ goodCol.r, goodCol.g, goodCol.b, 108 };
                    else if (mw == 0 || cw == 0) ov = Color{ badCol.r, badCol.g, badCol.b, 118 };
                    else if (cw >= mw) ov = Color{ 214, 184, 122, 118 };
                    else ov = Color{ goodCol.r, goodCol.g, goodCol.b, 118 };
                }
            }
            outColors[y * GRID_SIZE + x] = CoreColorRgba{ ov.r, ov.g, ov.b, ov.a };
        }
    }
    return GRID_SIZE * GRID_SIZE;
}

CORE_API int32_t Core_GetNpcs(void* ctx, CoreNpcSnap* outNpcs, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    const auto& npcs = c->gs.npcs;
    if (!outNpcs || maxCount <= 0) return static_cast<int32_t>(npcs.size());

    int32_t count = std::min<int32_t>(static_cast<int32_t>(npcs.size()), maxCount);
    for (int32_t i = 0; i < count; ++i) {
        const NPC& n = npcs[static_cast<size_t>(i)];
        CoreNpcSnap s{};
        s.id = n.id;
        s.familyId = n.familyId;
        s.gridX = n.gridPos.x;
        s.gridY = n.gridPos.y;
        s.health = n.health;
        s.maxHealth = n.isLord ? GetConfig().combat.lord.maxHp
                    : (n.isAdventurer ? GetAdventurerMaxHp(n)
                    : ((n.personalTrait == PTRAIT_STURDY || n.personalTrait == PTRAIT_GLUTTON) ? 115.0f : 100.0f));
        s.hunger = n.hunger;
        s.mood = n.mood;
        s.warmth = n.warmth;
        s.stress = n.stress;
        s.morale = n.morale;
        s.stamina = n.stamina;
        s.orderX = n.orderPos.x;
        s.orderY = n.orderPos.y;
        s.walkTimer = n.walkTimer;
        s.attackAnimTimer = n.attackAnimTimer;
        s.hitFlashTimer = n.hitFlashTimer;
        s.emoteTimer = n.emoteTimer;
        s.facingDir = n.facingDir;
        s.ageStage = static_cast<int32_t>(n.ageStage);
        s.personalTrait = static_cast<int32_t>(n.personalTrait);
        s.illness = static_cast<int32_t>(n.illness);
        s.advClass = static_cast<int32_t>(n.advClass);
        s.archetype = static_cast<int32_t>(n.archetype);
        s.adventurerLevel = n.adventurerLevel;
        s.weaponTier = n.weaponTier;
        s.armorTier = n.armorTier;
        s.enhanceLevel = n.enhanceLevel;
        s.namedTrait = n.namedTrait;
        s.workplaceType = n.workplaceType;
        s.attackAnimKind = n.attackAnimKind;
        s.emoteKind = n.emoteKind;
        s.isAdventurer = n.isAdventurer ? 1 : 0;
        s.isGuard = n.isGuard ? 1 : 0;
        s.isMilitia = n.isMilitia ? 1 : 0;
        s.isHiredMerc = n.isHiredMerc ? 1 : 0;
        s.isLord = n.isLord ? 1 : 0;
        s.isSelected = n.isSelected ? 1 : 0;
        s.isSleeping = n.isSleeping ? 1 : 0;
        s.isWorking = n.isWorking ? 1 : 0;
        s.isRouting = n.isRouting ? 1 : 0;
        s.isArrivingImmigrant = n.isArrivingImmigrant ? 1 : 0;
        s.isFemale = (n.gender == "Female" || n.gender == "F" || n.gender == "여성") ? 1 : 0;
        s.isMoving = (!n.path.empty() && n.targetNodeIndex < static_cast<int>(n.path.size())) ? 1 : 0;
        s.hasManualOrder = n.hasManualOrder ? 1 : 0;
        outNpcs[i] = s;
    }
    return count;
}

CORE_API int32_t Core_GetMonsters(void* ctx, CoreMonsterSnap* outMonsters, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    const auto& mons = c->gs.monsters;
    if (!outMonsters || maxCount <= 0) return static_cast<int32_t>(mons.size());

    int32_t count = std::min<int32_t>(static_cast<int32_t>(mons.size()), maxCount);
    for (int32_t i = 0; i < count; ++i) {
        const Monster& m = mons[static_cast<size_t>(i)];
        CoreMonsterSnap s{};
        s.id = m.id;
        s.type = static_cast<int32_t>(m.type);
        s.gridX = m.gridPos.x;
        s.gridY = m.gridPos.y;
        s.health = m.health;
        s.maxHealth = m.maxHealth;
        s.walkTimer = m.walkTimer;
        s.attackAnimTimer = m.attackAnimTimer;
        s.hitFlashTimer = m.hitFlashTimer;
        s.facingDir = m.facingDir;
        s.isBoss = m.isBoss ? 1 : 0;
        s.isInvasionRaider = m.isInvasionRaider ? 1 : 0;
        outMonsters[i] = s;
    }
    return count;
}

CORE_API int32_t Core_GetDungeons(void* ctx, CoreDungeonSnap* outDungeons, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    const auto& dngs = c->gs.dungeons;
    if (!outDungeons || maxCount <= 0) return static_cast<int32_t>(dngs.size());

    int32_t count = std::min<int32_t>(static_cast<int32_t>(dngs.size()), maxCount);
    for (int32_t i = 0; i < count; ++i) {
        const Dungeon& d = dngs[static_cast<size_t>(i)];
        CoreDungeonSnap s{};
        s.id = d.id;
        s.tier = d.tier;
        s.x = d.x;
        s.y = d.y;
        s.health = d.health;
        s.maxHealth = d.maxHealth;
        s.modifier = d.modifier;
        s.cleared = d.cleared ? 1 : 0;
        outDungeons[i] = s;
    }
    return count;
}

CORE_API int32_t Core_GetArrows(void* ctx, CoreArrowSnap* outArrows, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outArrows || maxCount <= 0) return 0;
    int32_t outIdx = 0;
    for (const auto& a : c->gs.arrows) {
        if (!a.active) continue;
        if (outIdx >= maxCount) break;
        outArrows[outIdx++] = CoreArrowSnap{
            a.currentPos.x, a.currentPos.y, a.targetWorldPos.x, a.targetWorldPos.y,
            static_cast<uint8_t>(a.isMagic ? 1 : 0), a.tint.r, a.tint.g, a.tint.b
        };
    }
    return outIdx;
}

CORE_API int32_t Core_GetDroppedItems(void* ctx, CoreDroppedItemSnap* outItems, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outItems || maxCount <= 0) return 0;
    int32_t outIdx = 0;
    for (const auto& it : c->gs.droppedItems) {
        if (!it.active) continue;
        if (outIdx >= maxCount) break;
        outItems[outIdx++] = CoreDroppedItemSnap{
            static_cast<int32_t>(it.type), it.count, it.gridPos.x, it.gridPos.y
        };
    }
    return outIdx;
}

CORE_API int32_t Core_GetWorldEffects(void* ctx, CoreWorldEffectSnap* outFx, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outFx || maxCount <= 0) return 0;
    int32_t n = std::min<int32_t>(static_cast<int32_t>(c->gs.worldEffects.size()), maxCount);
    for (int32_t i = 0; i < n; ++i) {
        const auto& fx = c->gs.worldEffects[static_cast<size_t>(i)];
        outFx[i] = CoreWorldEffectSnap{
            fx.gridPos.x, fx.gridPos.y, fx.timer, fx.duration, fx.maxRadius,
            fx.style, fx.color.r, fx.color.g, fx.color.b, 0
        };
    }
    return n;
}

CORE_API int32_t Core_GetParticles(void* ctx, CoreParticleSnap* outParticles, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outParticles || maxCount <= 0) return 0;
    int32_t n = std::min<int32_t>(static_cast<int32_t>(c->gs.particles.size()), maxCount);
    for (int32_t i = 0; i < n; ++i) {
        const auto& pt = c->gs.particles[static_cast<size_t>(i)];
        outParticles[i] = CoreParticleSnap{
            pt.worldPos.x, pt.worldPos.y, pt.timer, pt.maxTimer, pt.size,
            pt.kind, pt.color.r, pt.color.g, pt.color.b, 0
        };
    }
    return n;
}

CORE_API int32_t Core_GetSlashes(void* ctx, CoreSlashSnap* outSlashes, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outSlashes || maxCount <= 0) return 0;
    int32_t n = std::min<int32_t>(static_cast<int32_t>(c->gs.slashes.size()), maxCount);
    for (int32_t i = 0; i < n; ++i) {
        const auto& sl = c->gs.slashes[static_cast<size_t>(i)];
        outSlashes[i] = CoreSlashSnap{
            sl.worldPos.x, sl.worldPos.y, sl.angleDeg, sl.timer, sl.duration, sl.radius,
            static_cast<uint8_t>(sl.flipX ? 1 : 0), sl.color.r, sl.color.g, sl.color.b
        };
    }
    return n;
}

CORE_API int32_t Core_GetFloatTexts(void* ctx, CoreFloatTextSnap* outTexts, int32_t maxCount) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outTexts || maxCount <= 0) return 0;
    int32_t n = std::min<int32_t>(static_cast<int32_t>(c->gs.floatTexts.size()), maxCount);
    for (int32_t i = 0; i < n; ++i) {
        const auto& ft = c->gs.floatTexts[static_cast<size_t>(i)];
        CoreFloatTextSnap s{};
        s.worldX = ft.worldPos.x;
        s.worldY = ft.worldPos.y;
        s.timer = ft.timer;
        s.r = ft.color.r;
        s.g = ft.color.g;
        s.b = ft.color.b;
        CopyStringToBuf(ft.text, s.text, static_cast<int32_t>(sizeof(s.text)));
        outTexts[i] = s;
    }
    return n;
}

CORE_API int32_t Core_DrainAudioEvents(void* ctx, CoreAudioEvent* outEvents, int32_t maxCount) {
    (void)ctx;
    return CoreAudio_DrainQueue(outEvents, maxCount);
}

CORE_API int32_t Core_PickWorld(void* ctx, float worldX, float worldY, int32_t gridX, int32_t gridY,
                                int32_t prevKind, int32_t prevIdOrX, int32_t prevTileY, CorePickResult* outPick) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !outPick) return 0;
    const GameState& gs = c->gs;
    *outPick = CorePickResult{ 0, -1, -1, 0 };

    std::vector<CorePickResult> cands;
    bool inBounds = (gridX >= 0 && gridX < GRID_SIZE && gridY >= 0 && gridY < GRID_SIZE);
    bool tileClickable = inBounds && (!gs.fogEnabled || IsTileExplored(gs, gridX, gridY));
    BuildingType tileBt = tileClickable ? gs.grid[gridY][gridX].type : NONE;
    bool isStructure = (tileBt != NONE && tileBt != ROAD && tileBt != FOREST);

    // 1. Building-first when clicking a constructed structure or ruin
    if (isStructure) {
        cands.push_back(CorePickResult{ 4, gridX, gridY, 0 });
    }

    // 2. Visible Dungeons near cursor
    for (const auto& d : gs.dungeons) {
        if (gs.fogEnabled && !IsTileExplored(gs, d.x, d.y)) continue;
        Vector2 dw = GetIsometricPos(static_cast<float>(d.x), static_cast<float>(d.y));
        if (GridDist(worldX, worldY, dw.x, dw.y - 12.0f) <= 32.0f || (d.x == gridX && d.y == gridY)) {
            cands.push_back(CorePickResult{ 3, d.id, -1, 0 });
        }
    }

    // 3. Visible Monsters near cursor
    int bestMonId = -1;
    float bestMonD = 26.0f;
    for (const auto& m : gs.monsters) {
        int mgx = ClampGridCoord(static_cast<int>(std::floor(m.gridPos.x + 0.5f)));
        int mgy = ClampGridCoord(static_cast<int>(std::floor(m.gridPos.y + 0.5f)));
        if (gs.fogEnabled && !IsTileVisible(gs, mgx, mgy)) continue;
        Vector2 mw = GetIsometricPos(m.gridPos.x, m.gridPos.y);
        float d = GridDist(worldX, worldY, mw.x, mw.y - 12.0f);
        if (d < bestMonD) {
            bestMonD = d;
            bestMonId = m.id;
        }
    }
    if (bestMonId != -1) cands.push_back(CorePickResult{ 2, bestMonId, -1, 0 });

    // 4. Awake, visible NPCs near cursor (sorted closest first)
    struct NpcCand { int id; float dist; };
    std::vector<NpcCand> npcCands;
    for (const auto& n : gs.npcs) {
        if (n.isSleeping) continue;
        int ngx = ClampGridCoord(static_cast<int>(std::floor(n.gridPos.x + 0.5f)));
        int ngy = ClampGridCoord(static_cast<int>(std::floor(n.gridPos.y + 0.5f)));
        if (gs.fogEnabled && !IsTileVisible(gs, ngx, ngy)) continue;
        Vector2 nw = GetIsometricPos(n.gridPos.x, n.gridPos.y);
        float d = GridDist(worldX, worldY, nw.x, nw.y - 14.0f);
        if (d <= 26.0f) npcCands.push_back(NpcCand{ n.id, d });
    }
    std::sort(npcCands.begin(), npcCands.end(), [](const NpcCand& a, const NpcCand& b) { return a.dist < b.dist; });
    for (const auto& nc : npcCands) {
        cands.push_back(CorePickResult{ 1, nc.id, -1, 0 });
    }

    // 5. Fallback plain terrain / road / forest tile
    if (!isStructure && tileClickable) {
        cands.push_back(CorePickResult{ 4, gridX, gridY, 0 });
    }

    if (cands.empty()) return 0;

    // Click-cycle if previous selection is among current candidates
    int chosen = 0;
    for (size_t i = 0; i < cands.size(); ++i) {
        if (cands[i].kind == prevKind && cands[i].idOrX == prevIdOrX && cands[i].tileY == prevTileY) {
            chosen = static_cast<int>((i + 1) % cands.size());
            break;
        }
    }
    *outPick = cands[static_cast<size_t>(chosen)];
    return 1;
}

CORE_API int32_t Core_GetInspectJson(void* ctx, int32_t pickKind, int32_t idOrX, int32_t tileY,
                                     char* outBuf, int32_t bufSize) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    const GameState& gs = c->gs;
    std::ostringstream oss;

    if (pickKind == 1) {
        int idx = FindNpcById(gs, idOrX);
        if (idx < 0) return CopyStringToBuf("{}", outBuf, bufSize);
        const NPC& n = gs.npcs[static_cast<size_t>(idx)];
        float maxHp = n.isLord ? GetConfig().combat.lord.maxHp
                    : (n.isAdventurer ? GetAdventurerMaxHp(n)
                    : ((n.personalTrait == PTRAIT_STURDY || n.personalTrait == PTRAIT_GLUTTON) ? 115.0f : 100.0f));
        std::string role = n.isLord ? TR("영주 (지휘관)", "Lord (Commander)")
            : (n.isAdventurer ? std::string(GetAdventurerClassName(n.advClass)) + " Lv." + std::to_string(n.adventurerLevel)
            : (n.isMilitia ? TR("징집 민병대", "Levied Militia")
            : (n.isGuard ? TR("영지 경비병", "Town Guard") : TR("영지 주민", "Citizen"))));
        float availGold = GetNpcAvailableGold(gs, n);
        oss << "{"
            << "\"kind\":\"npc\","
            << "\"id\":" << n.id << ","
            << "\"title\":\"" << JsonEscape(n.name) << "\","
            << "\"subtitle\":\"" << JsonEscape(role) << "\","
            << "\"family\":\"" << JsonEscape(n.familyName) << "\","
            << "\"ageStage\":\"" << JsonEscape(GetAgeStageName(n.ageStage)) << "\","
            << "\"ageDays\":" << static_cast<int>(n.ageDays) << ","
            << "\"trait\":\"" << JsonEscape(GetPersonalTraitName(n.personalTrait)) << "\","
            << "\"traitDesc\":\"" << JsonEscape(GetPersonalTraitDesc(n.personalTrait)) << "\","
            << "\"illness\":\"" << JsonEscape(GetIllnessName(n.illness)) << "\","
            << "\"hp\":" << static_cast<int>(n.health) << ",\"maxHp\":" << static_cast<int>(maxHp) << ","
            << "\"hunger\":" << static_cast<int>(n.hunger) << ",\"mood\":" << static_cast<int>(n.mood) << ","
            << "\"warmth\":" << static_cast<int>(n.warmth) << ",\"stress\":" << static_cast<int>(n.stress) << ","
            << "\"morale\":" << static_cast<int>(n.morale) << ",\"gold\":" << static_cast<int>(availGold) << ","
            << "\"weaponTier\":" << n.weaponTier << ",\"armorTier\":" << n.armorTier << ",\"enhance\":" << n.enhanceLevel << ","
            << "\"enchantName\":\"" << JsonEscape(GetEnchantName(n.enchantType)) << "\","
            << "\"namedTitle\":\"" << JsonEscape(n.namedWeaponTitle) << "\","
            << "\"weaponDur\":" << static_cast<int>(n.weaponDurability) << ",\"armorDur\":" << static_cast<int>(n.armorDurability) << ","
            << "\"repairCost\":" << ComputeNpcTotalRepairCost(n) << ","
            << "\"enchantCost\":" << GetEffectiveEnchantCost(gs) << ","
            << "\"mercFee\":" << GetEffectiveMercFee(gs) << ","
            << "\"isAdventurer\":" << (n.isAdventurer ? "true" : "false") << ","
            << "\"isHiredMerc\":" << (n.isHiredMerc ? "true" : "false") << ","
            << "\"isLord\":" << (n.isLord ? "true" : "false") << ","
            << "\"lordOrigin\":" << static_cast<int>(gs.lordOrigin) << ","
            << "\"advClass\":" << static_cast<int>(n.advClass) << ","
            << "\"isMilitia\":" << (n.isMilitia ? "true" : "false") << ","
            << "\"isGuard\":" << (n.isGuard ? "true" : "false")
            << "}";
    } else if (pickKind == 2) {
        int idx = FindMonsterById(gs, idOrX);
        if (idx < 0) return CopyStringToBuf("{}", outBuf, bufSize);
        const Monster& m = gs.monsters[static_cast<size_t>(idx)];
        std::string sub = m.isBoss ? TR("던전 수호 보스", "Dungeon Warden Boss")
                        : (m.isInvasionRaider ? TR("마왕군 침공 병력", "Demon Invasion Raider")
                                              : TR("변방 배회 몬스터", "Wilderness Monster"));
        oss << "{"
            << "\"kind\":\"monster\","
            << "\"id\":" << m.id << ","
            << "\"title\":\"" << JsonEscape(GetMonsterTypeName(m.type)) << "\","
            << "\"subtitle\":\"" << JsonEscape(sub) << "\","
            << "\"hp\":" << static_cast<int>(m.health) << ",\"maxHp\":" << static_cast<int>(m.maxHealth) << ","
            << "\"isBoss\":" << (m.isBoss ? "true" : "false")
            << "}";
    } else if (pickKind == 3) {
        int idx = FindDungeonById(gs, idOrX);
        if (idx < 0) return CopyStringToBuf("{}", outBuf, bufSize);
        const Dungeon& d = gs.dungeons[static_cast<size_t>(idx)];
        oss << "{"
            << "\"kind\":\"dungeon\","
            << "\"id\":" << d.id << ","
            << "\"title\":\"" << JsonEscape(GetDungeonDisplayName(d)) << "\","
            << "\"subtitle\":\"Tier " << d.tier << " · " << JsonEscape(GetDungeonModifierName(d.modifier)) << "\","
            << "\"hp\":" << static_cast<int>(d.health) << ",\"maxHp\":" << static_cast<int>(d.maxHealth) << ","
            << "\"cleared\":" << (d.cleared ? "true" : "false")
            << "}";
    } else if (pickKind == 4 && idOrX >= 0 && idOrX < GRID_SIZE && tileY >= 0 && tileY < GRID_SIZE) {
        const Building& b = gs.grid[tileY][idOrX];
        std::string title = (b.type == NONE) ? TR("개척지 평원", "Frontier Ground")
                          : (b.isRuined ? std::string(GetRuinsDisplayName(b.type)) : std::string(GetBuildingNameSafe(b.type)));
        int workers = CountAssignedWorkers(gs, idOrX, tileY);
        int maxW = GetBuildingMaxWorkers(b);
        float houseGold = (b.type == PEASANT_HUT) ? GetHouseFamiliesGold(gs, idOrX, tileY) : 0.0f;
        int patients = (b.type == INFIRMARY) ? CountInfirmaryPatients(gs, idOrX, tileY) : 0;
        const BuildingConfig& bc = GetConfig().buildings;
        int upgGold = (b.type == PEASANT_HUT && b.level < 3) ? ((b.level == 1) ? bc.houseUpgradeLv2Gold : bc.houseUpgradeLv3Gold) : 0;
        int upgWood = (b.type == PEASANT_HUT && b.level < 3) ? ((b.level == 1) ? bc.houseUpgradeLv2Wood : bc.houseUpgradeLv3Wood) : 0;
        std::string famName = (b.assignedFamilyId > 0) ? GetFamilyNameById(gs, b.assignedFamilyId) : TR("자동 배정", "Auto");
        oss << "{"
            << "\"kind\":\"tile\","
            << "\"gx\":" << idOrX << ",\"gy\":" << tileY << ","
            << "\"buildingType\":" << static_cast<int>(b.type) << ","
            << "\"title\":\"" << JsonEscape(title) << "\","
            << "\"level\":" << b.level << ","
            << "\"backyardId\":" << static_cast<int>(b.backyard) << ","
            << "\"backyard\":\"" << JsonEscape(GetBackyardName(b.backyard)) << "\","
            << "\"upgGold\":" << upgGold << ",\"upgWood\":" << upgWood << ","
            << "\"autoUpgradeAllowed\":" << (b.autoUpgradeAllowed ? "true" : "false") << ","
            << "\"hp\":" << static_cast<int>(b.hp) << ",\"maxHp\":" << static_cast<int>(b.maxHp) << ","
            << "\"workers\":" << workers << ",\"maxWorkers\":" << maxW << ","
            << "\"rosterPinned\":" << (b.rosterPinned ? "true" : "false") << ","
            << "\"assignedFamily\":\"" << JsonEscape(famName) << "\","
            << "\"craftIron\":" << b.craftQueueIron << ",\"craftRunic\":" << b.craftQueueRunic << ","
            << "\"craftIronArmor\":" << b.craftQueueIronArmor << ",\"craftRunicArmor\":" << b.craftQueueRunicArmor << ","
            << "\"autoCraftIron\":" << (b.autoCraftIron ? "true" : "false") << ","
            << "\"wtPriority\":\"" << JsonEscape(GetWatchtowerPriorityName(b.wtPriority)) << "\","
            << "\"houseGold\":" << static_cast<int>(houseGold) << ","
            << "\"patients\":" << patients << ","
            << "\"wardMode\":\"" << JsonEscape(GetWardModeName(b.wardMode)) << "\","
            << "\"wardFuel\":" << static_cast<int>(b.wardFuel * 10.0f) << ","
            << "\"wardEnabled\":" << (b.wardEnabled ? "true" : "false") << ","
            << "\"isRuined\":" << (b.isRuined ? "true" : "false") << ","
            << "\"restoreCost\":" << (b.isRuined ? GetRestoreRuinsCost(b.type) : 0) << ","
            << "\"inTerritory\":" << (IsWithinSafeTerritory(idOrX, tileY, gs.territoryLevel) ? "true" : "false")
            << "}";
    } else {
        return CopyStringToBuf("{}", outBuf, bufSize);
    }
    return CopyStringToBuf(oss.str(), outBuf, bufSize);
}

CORE_API void Core_ClearTroopSelection(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (c) ClearTroopSelection(c->gs);
}

CORE_API int32_t Core_SelectAllTroops(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    return c ? SelectAllTroops(c->gs) : 0;
}

CORE_API int32_t Core_SelectTroopAtWorld(void* ctx, float worldX, float worldY) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    ClearTroopSelection(c->gs);
    float bestD = 30.0f;
    int bestIdx = -1;
    for (size_t i = 0; i < c->gs.npcs.size(); ++i) {
        const NPC& n = c->gs.npcs[i];
        if (n.isMilitia || n.isHiredMerc || n.isLord) {
            Vector2 wp = GetIsometricPos(n.gridPos.x, n.gridPos.y);
            float d = GridDist(worldX, worldY, wp.x, wp.y - 10.0f);
            if (d < bestD) {
                bestD = d;
                bestIdx = static_cast<int>(i);
            }
        }
    }
    if (bestIdx >= 0) {
        c->gs.npcs[static_cast<size_t>(bestIdx)].isSelected = true;
        return 1;
    }
    return 0;
}

CORE_API int32_t Core_SelectTroopsInWorldRect(void* ctx, float minX, float minY, float maxX, float maxY) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    ClearTroopSelection(c->gs);
    int selected = 0;
    for (auto& n : c->gs.npcs) {
        if (n.isMilitia || n.isHiredMerc || n.isLord) {
            Vector2 wp = GetIsometricPos(n.gridPos.x, n.gridPos.y);
            if (wp.x >= minX && wp.x <= maxX && wp.y >= minY && wp.y <= maxY) {
                n.isSelected = true;
                selected++;
            }
        }
    }
    return selected;
}

CORE_API int32_t Core_IssueAttackOrMoveAtWorld(void* ctx, float worldX, float worldY, int32_t gridX, int32_t gridY) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    GameState& gs = c->gs;
    int hitMonId = -1;
    float bestM = 30.0f;
    for (const auto& m : gs.monsters) {
        int mgx = ClampGridCoord(static_cast<int>(std::floor(m.gridPos.x + 0.5f)));
        int mgy = ClampGridCoord(static_cast<int>(std::floor(m.gridPos.y + 0.5f)));
        if (gs.fogEnabled && !IsTileVisible(gs, mgx, mgy)) continue;
        Vector2 mw = GetIsometricPos(m.gridPos.x, m.gridPos.y);
        float d = GridDist(worldX, worldY, mw.x, mw.y - 10.0f);
        if (d < bestM) {
            bestM = d;
            hitMonId = m.id;
        }
    }
    if (hitMonId != -1) {
        IssueAttackMonsterOrder(gs, hitMonId);
        return 2;
    }

    for (const auto& dng : gs.dungeons) {
        if (!dng.cleared && (!gs.fogEnabled || IsTileExplored(gs, dng.x, dng.y)) &&
            std::abs(dng.x - gridX) <= 1 && std::abs(dng.y - gridY) <= 1) {
            IssueAttackDungeonOrder(gs, dng.id);
            return 3;
        }
    }

    if (gridX >= 0 && gridX < GRID_SIZE && gridY >= 0 && gridY < GRID_SIZE) {
        IssueFormationMoveOrder(gs, Vector2{ static_cast<float>(gridX), static_cast<float>(gridY) });
        return 1;
    }
    return 0;
}

CORE_API void Core_IssueRetreatOrder(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (c) IssueRetreatOrder(c->gs);
}

CORE_API int32_t Core_SetFormation(void* ctx, int32_t formationType) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    int f = std::clamp(formationType, 0, static_cast<int>(FORM_SHIELD_WALL));
    c->gs.formation = static_cast<FormationType>(f);
    ReFormTroopsInPlace(c->gs);
    return f;
}

CORE_API int32_t Core_ToggleMilitiaRally(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    int militiaCount = 0;
    for (const auto& n : c->gs.npcs) {
        if (n.isMilitia) militiaCount++;
    }
    if (militiaCount > 0) {
        DisbandMilitia(c->gs);
        return 0;
    }
    int rallied = RallyMilitia(c->gs);
    if (rallied > 0) SelectAllTroops(c->gs);
    return rallied;
}

CORE_API int32_t Core_ToggleLordDeploy(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    if (c->gs.lordDeployed) {
        RecallLordToHall(c->gs);
        return 0;
    }
    if (DeployLordToField(c->gs)) {
        int lIdx = FindLordNpcIndex(c->gs);
        if (lIdx >= 0) c->gs.npcs[static_cast<size_t>(lIdx)].isSelected = true;
        return 1;
    }
    return 0;
}

CORE_API int32_t Core_TriggerLordSkill(void* ctx) {
    auto* c = static_cast<CoreContext*>(ctx);
    return (c && TriggerLordCommandSkill(c->gs)) ? 1 : 0;
}

CORE_API int32_t Core_PlaceBuilding(void* ctx, int32_t gx, int32_t gy, int32_t buildingType) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    if (gx < 0 || gx >= GRID_SIZE || gy < 0 || gy >= GRID_SIZE) return 0;
    if (buildingType <= NONE || buildingType > INFIRMARY) return 0;

    GameState& gs = c->gs;
    Building& cell = gs.grid[gy][gx];
    if (cell.isRuined && cell.type != NONE) {
        if (RestoreRuinedBuilding(gs, gx, gy)) {
            PlayWorldSfx(SFX_BUILD, Vector2{ static_cast<float>(gx), static_cast<float>(gy) }, 0.95f);
            SpawnConstructionBurst(gs, Vector2{ static_cast<float>(gx), static_cast<float>(gy) });
            return 1;
        }
        return 0;
    }

    if (cell.type != NONE) return 0;
    if (!IsWithinSafeTerritory(gx, gy, gs.territoryLevel)) {
        ShowBanner(gs, TR("경고: 위험한 황무지 밖에는 건설할 수 없습니다!",
                          "WARNING: Cannot build outside safe territory!"), COLOR_HEALTH, 2.5f);
        return 0;
    }
    for (const auto& d : gs.dungeons) {
        if (d.x == gx && d.y == gy) {
            ShowBanner(gs, TR("던전 유적 위에는 건설할 수 없습니다!",
                              "Cannot build on a Dungeon site!"), COLOR_HEALTH, 2.0f);
            return 0;
        }
    }

    BuildingType bt = static_cast<BuildingType>(buildingType);
    if (bt == TOWN_HALL) {
        for (int y = 0; y < GRID_SIZE; ++y) {
            for (int x = 0; x < GRID_SIZE; ++x) {
                if (gs.grid[y][x].type == TOWN_HALL) {
                    ShowBanner(gs, TR("제한: 시청은 구역당 1채만 건설할 수 있습니다!",
                                      "LIMIT: Only one Town Hall per sector!"), COLOR_HEALTH, 2.5f);
                    return 0;
                }
            }
        }
    }

    int cost = GetBuildingCostSafe(bt);
    if (gs.gold < cost) {
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("골드 부족: 건설에 " + std::to_string(cost) + "g가 필요합니다!")
            : ("NOT ENOUGH GOLD: Requires " + std::to_string(cost) + "g!");
        ShowBanner(gs, msg, COLOR_HEALTH, 2.5f);
        return 0;
    }

    gs.gold -= cost;
    Building nb;
    nb.type = bt;
    nb.color = GetBuildingColorSafe(bt);
    nb.spawnTime = c->elapsedSimTime;
    nb.height = GetBuildingHeightSafe(bt);
    nb.level = 1;
    nb.autoCraftIron = true;
    if (nb.type == WARD_PYLON && gs.townDarkCore >= 1) {
        gs.townDarkCore -= 1;
        nb.wardFuel = GetConfig().combat.ward.fuelPerCore;
    }
    gs.grid[gy][gx] = nb;
    UpdateFogOfWar(gs);
    PlayWorldSfx(SFX_BUILD, Vector2{ static_cast<float>(gx), static_cast<float>(gy) }, 0.90f);
    SpawnConstructionBurst(gs, Vector2{ static_cast<float>(gx), static_cast<float>(gy) });
    if (gs.onboardingStage > 0) UpdateOnboardingProgress(gs);
    return 1;
}

CORE_API int32_t Core_DemolishBuilding(void* ctx, int32_t gx, int32_t gy) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    if (gx < 0 || gx >= GRID_SIZE || gy < 0 || gy >= GRID_SIZE) return 0;

    GameState& gs = c->gs;
    BuildingType delType = gs.grid[gy][gx].type;
    bool wasRuined = gs.grid[gy][gx].isRuined;
    if (delType == NONE) return 0;
    if (delType == TOWN_HALL) {
        ShowBanner(gs, TR("제한: 시청은 철거할 수 없습니다!",
                          "LIMIT: Cannot demolish the Town Hall!"), COLOR_HEALTH, 2.0f);
        return 0;
    }
    if (!IsWithinSafeTerritory(gx, gy, gs.territoryLevel)) return 0;

    if (delType == FOREST) {
        gs.townFirewood += 15;
    } else if (!wasRuined) {
        int refund = GetBuildingCostSafe(delType) / 2;
        gs.gold += refund;
    }
    gs.grid[gy][gx] = Building{};
    UpdateFogOfWar(gs);
    PlayWorldSfx(SFX_DEMOLISH, Vector2{ static_cast<float>(gx), static_cast<float>(gy) }, 0.85f);
    return 1;
}

CORE_API int32_t Core_SetTaxRatePct(void* ctx, int32_t pct) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    SetTaxRatePct(c->gs, pct);
    return GetEffectiveTaxRatePct(c->gs);
}

CORE_API int32_t Core_TriggerPolicy(void* ctx, int32_t policyCode, int32_t arg) {
    (void)arg;
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    GameState& gs = c->gs;
    switch (policyCode) {
        case CORE_POLICY_SETTLER_CHARTER:
            return ActivateSettlerCharter(gs) ? 1 : 0;
        case CORE_POLICY_TOGGLE_BIRTH_SUBSIDY:
            ToggleBirthSubsidy(gs);
            return gs.birthSubsidyEnabled ? 1 : 0;
        case CORE_POLICY_EMERGENCY_SANITATION:
            return TriggerEmergencySanitation(gs) ? 1 : 0;
        case CORE_POLICY_HOST_FESTIVAL:
            return HostSeasonalFestival(gs) ? 1 : 0;
        case CORE_POLICY_EXPAND_TERRITORY:
            return ExpandTerritory(gs) ? 1 : 0;
        case CORE_POLICY_TOGGLE_FOG:
            gs.fogEnabled = !gs.fogEnabled;
            return gs.fogEnabled ? 1 : 0;
        default:
            return 0;
    }
}

CORE_API int32_t Core_SaveSlot(void* ctx, int32_t slot) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    bool ok = SaveGameToSlot(c->gs, slot);
    if (ok) c->ui.hasSaveFile = true;
    return ok ? 1 : 0;
}

CORE_API int32_t Core_LoadSlot(void* ctx, int32_t slot) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    return LoadGame(c->gs, GetSaveSlotPath(slot)) ? 1 : 0;
}

CORE_API int32_t Core_GetBuildingCost(int32_t buildingType) {
    if (buildingType < NONE || buildingType > INFIRMARY) return 0;
    return GetBuildingCostSafe(static_cast<BuildingType>(buildingType));
}

CORE_API int32_t Core_GetBuildingName(int32_t buildingType, char* outBuf, int32_t bufSize) {
    if (buildingType < NONE || buildingType > INFIRMARY) return 0;
    const char* name = GetBuildingNameSafe(static_cast<BuildingType>(buildingType));
    return CopyStringToBuf(name ? name : "", outBuf, bufSize);
}

CORE_API int32_t Core_GetSeasonName(int32_t season, char* outBuf, int32_t bufSize) {
    int s = std::clamp(season, 0, static_cast<int>(WINTER));
    const char* name = GetSeasonName(static_cast<Season>(s));
    return CopyStringToBuf(name ? name : "", outBuf, bufSize);
}

CORE_API int32_t Core_GetFormationName(int32_t formation, char* outBuf, int32_t bufSize) {
    int f = std::clamp(formation, 0, static_cast<int>(FORM_SHIELD_WALL));
    const char* name = GetFormationName(static_cast<FormationType>(f));
    return CopyStringToBuf(name ? name : "", outBuf, bufSize);
}

CORE_API int32_t Core_GetStatusJson(void* ctx, char* outBuf, int32_t bufSize) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c) return 0;
    const GameState& gs = c->gs;
    AttractionBreakdown attr = ComputeSettlementAttraction(gs);
    std::ostringstream oss;
    oss << "{"
        << "\"season\":\"" << JsonEscape(GetSeasonName(gs.currentSeason)) << "\","
        << "\"weather\":\"" << JsonEscape(GetWeatherName(gs.currentWeather)) << "\","
        << "\"biome\":\"" << JsonEscape(GetBiomeName(gs.currentBiome)) << "\","
        << "\"marketRegime\":\"" << JsonEscape(GetMarketRegimeName(gs.marketRegime)) << "\","
        << "\"prosperityTier\":\"" << JsonEscape(GetProsperityTierName(gs.prosperityScore)) << "\","
        << "\"guildRank\":\"" << JsonEscape(GetGuildRankLabel(GetGuildRankIndex(gs))) << "\","
        << "\"attraction\":" << attr.total << ","
        << "\"attractionBlocker\":\"" << JsonEscape(attr.blockerReason) << "\","
        << "\"festival\":\"" << JsonEscape(GetFestivalName(gs.activeFestival)) << "\","
        << "\"banner\":\"" << JsonEscape(gs.bannerMsg) << "\""
        << "}";
    return CopyStringToBuf(oss.str(), outBuf, bufSize);
}

} // extern "C"
