#include "npc_ai.h"
#include "audio.h"
#include "config.h"
#include "loc.h"
#include "military.h"
#include "settlement_systems.h"
#include "utils.h"
#include "vfx.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

static bool HasHearthBackyard(const GameState& gs, const NPC& npc) {
    if (npc.homeX < 0 || npc.homeX >= GRID_SIZE || npc.homeY < 0 || npc.homeY >= GRID_SIZE) return false;
    const Building& hb = gs.grid[npc.homeY][npc.homeX];
    return (hb.type == PEASANT_HUT && hb.level >= 2 && hb.backyard == BACKYARD_HEARTH);
}

static void ClearActions(NPC& npc) {
    npc.path.clear();
    npc.isWorking = false;
    npc.workplaceType = 0;
    npc.headingToEat = false;
    npc.headingToWarm = false;
    npc.isForaging = false;
    npc.headingToTrade = false;
    npc.isRunningAway = false;
    npc.headingToPickItem = false;
    npc.isGuarding = false;
    npc.headingToTavern = false;
    npc.headingToLodging = false;
    npc.headingToBlacksmith = false;
    npc.headingToInfirmary = false;
    npc.infirmaryTreatTimer = 0.0f;
}

static void MoveAlongPath(GameState& gs, NPC& npc, float dt, float timeScale, float speedMult = 1.0f) {
    float rem = npc.moveSpeed * speedMult * dt * timeScale;
    npc.walkTimer += dt;
    while (rem > 0.0001f && npc.targetNodeIndex < (int)npc.path.size()) {
        Vector2 nd = npc.path[npc.targetNodeIndex];
        float dx = nd.x - npc.gridPos.x;
        float dy = nd.y - npc.gridPos.y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d > 0.002f) {
            npc.facingDir = ComputeIsoFacing4(dx, dy, npc.facingDir);
        }
        if (d <= rem || d < 0.05f) {
            npc.gridPos = nd;
            npc.targetNodeIndex++;
            rem -= d;
        } else {
            npc.gridPos.x += (dx / d) * rem;
            npc.gridPos.y += (dy / d) * rem;
            rem = 0.0f;
        }
    }
    if (npc.dustTimer <= 0.0f) {
        npc.dustTimer = 0.38f;
        SpawnFootstepDust(gs, npc.gridPos);
    }
}

// P0-1 Fix: Same-tile path dispatch helper — succeeds immediately when NPC is already standing on (tx, ty)!
static bool StartPathTo(NPC& npc, int tx, int ty, const Building grid[GRID_SIZE][GRID_SIZE]) {
    int sx = ClampGridCoord((int)floor(npc.gridPos.x + 0.5f));
    int sy = ClampGridCoord((int)floor(npc.gridPos.y + 0.5f));
    if (sx == tx && sy == ty) {
        npc.path.clear();
        npc.targetNodeIndex = 0;
        return true;
    }
    std::vector<Vector2> p = FindPathBFS(sx, sy, tx, ty, grid);
    if (p.empty()) return false;
    npc.path = std::move(p);
    npc.targetNodeIndex = 0;
    return true;
}

static void PayCitizenWage(GameState& gs, NPC& npc, float baseWage) {
    float wage = fmaxf(1.0f, roundf(baseWage * GetWagePolicyMult(gs.wagePolicy)));
    if (gs.gold >= (int)wage) {
        gs.gold -= (int)wage;
        float share = wage;
        float curDebt = GetNpcDebt(gs, npc);
        if (curDebt > 0.0f) {
            float repay = fminf(share, curDebt);
            AddNpcDebt(gs, npc, -repay);
            gs.gold += (int)repay;
            gs.econ.dailyServiceIncome += (int)repay;
            share -= repay;
        }
        AddNpcGold(gs, npc, share);
        gs.econ.dailyWagesPaid += (int)wage;
        TriggerNpcEmote(npc, 5, 2.2f);
        PlayWorldSfx(SFX_GOLD, npc.gridPos, 0.55f);
        std::string msg = std::string(TR("가문 임금 (+", "Family Wage (+")) + std::to_string((int)wage) + "g)";
        gs.floatTexts.push_back(FloatingText{
            msg,
            GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_MOOD
        });
    } else {
        npc.mood = fmaxf(0.0f, npc.mood - 30.0f);
        gs.econ.unpaidWageEvents++;
        gs.floatTexts.push_back(FloatingText{
            TR("임금 체불! (금고 부족)", "UNPAID WAGE! (Treasury Empty)"),
            GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.5f, COLOR_HEALTH
        });
    }
}

static void CountHouseOccupancy(const GameState& gs, int hx, int hy, int& outOccupants, std::vector<int>& outFamilies) {
    outOccupants = 0;
    outFamilies.clear();
    for (const auto& occupant : gs.npcs) {
        if (occupant.homeX == hx && occupant.homeY == hy) {
            outOccupants++;
            if (occupant.familyId > 0 &&
                std::find(outFamilies.begin(), outFamilies.end(), occupant.familyId) == outFamilies.end()) {
                outFamilies.push_back(occupant.familyId);
            }
        }
    }
}

static void SettleInnLodging(GameState& gs, NPC& npc, int tx, int ty) {
    const EconomyConfig& ec = GetConfig().economy;
    npc.gridPos = Vector2{ (float)tx, (float)ty };
    BuildingType bType = gs.grid[ty][tx].type;
    if (bType == ADVENTURER_LODGING && !gs.grid[ty][tx].isRuined && npc.isAdventurer) {
        if (gs.townFirewood >= 2) gs.townFirewood -= 2; // Inn hearth firewood upkeep
        float fee = (float)ec.innLodgingFee * (HasEdict(gs, EDICT_FREE_PORT) ? 0.75f : 1.0f);
        if (npc.npcGold >= fee) {
            int iFee = (int)fee;
            npc.npcGold -= (float)iFee;
            // 25% Innkeeper share circulates to a local citizen family; 75% to Lord treasury!
            DistributeServiceDividend(gs, iFee, 25);
            if (gs.pilgrimBoomDays > 0 || gs.marketRegime == MARKET_GUILD_FESTIVAL) {
                int bonus = std::max(1, (int)roundf((float)iFee * (gs.pilgrimBoomDays > 0 ? 0.50f : 0.35f)));
                gs.gold += bonus; gs.econ.dailyServiceIncome += bonus;
            }
            gs.floatTexts.push_back(FloatingText{ std::string(TR("여관 숙박 (-", "Inn Lodging (-")) + std::to_string(iFee) + "g)", GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_INN });
        } else {
            npc.npcDebt += fee;
            gs.floatTexts.push_back(FloatingText{ std::string(TR("여관 외상 +", "Inn Debt +")) + std::to_string((int)fee) + "g", GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_HEALTH });
        }
    } else {
        gs.floatTexts.push_back(FloatingText{ TR("취침 중", "Home Sleeping"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 1.8f, COLOR_SLEEP });
    }
    ClearActions(npc);
    npc.isArrivingImmigrant = false;
    npc.isSleeping = true;
    npc.isIdle = false;
    npc.walkTimer = 0.0f;
}

static void AssignNPCHome(NPC& npc, const GameState& gs) {
    if (npc.homeX != -1 && npc.homeY != -1) {
        const Building& curB = gs.grid[npc.homeY][npc.homeX];
        if (!curB.isRuined && (curB.type == PEASANT_HUT || curB.type == ADVENTURER_LODGING)) {
            if (!npc.isAdventurer || curB.type == ADVENTURER_LODGING) {
                return;
            }
            // Adventurer currently in a Peasant Hut: check if an Adventurer Lodging now has an open bed!
            int innX = -1, innY = -1;
            float bestInnD = 9999.0f;
            for (int y = 0; y < GRID_SIZE; ++y) {
                for (int x = 0; x < GRID_SIZE; ++x) {
                    const Building& b = gs.grid[y][x];
                    if (b.isRuined || b.type != ADVENTURER_LODGING) continue;
                    int occ = 0;
                    std::vector<int> fams;
                    CountHouseOccupancy(gs, x, y, occ, fams);
                    if (occ < 4) {
                        float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y);
                        if (d < bestInnD) { bestInnD = d; innX = x; innY = y; }
                    }
                }
            }
            if (innX != -1) {
                npc.homeX = innX;
                npc.homeY = innY;
            }
            return;
        }
        npc.homeX = -1;
        npc.homeY = -1;
    }

    if (!npc.isAdventurer && npc.familyId > 0) {
        for (const auto& other : gs.npcs) {
            if (&other != &npc && other.familyId == npc.familyId && other.homeX != -1 && other.homeY != -1) {
                const Building& b = gs.grid[other.homeY][other.homeX];
                if (b.type == PEASANT_HUT && !b.isRuined) {
                    int occ = 0;
                    std::vector<int> fams;
                    CountHouseOccupancy(gs, other.homeX, other.homeY, occ, fams);
                    if (occ < GetHousePopCapacity(b.level)) {
                        npc.homeX = other.homeX;
                        npc.homeY = other.homeY;
                        return;
                    }
                }
            }
        }
    }

    int bestX = -1, bestY = -1;
    float closestDist = 9999.0f;

    if (npc.isAdventurer) {
        // 2-pass home search: Adventurer Lodging first, fallback Peasant Hut only if no Inn vacancy
        for (int pass = 0; pass < 2 && bestX == -1; ++pass) {
            BuildingType wantType = (pass == 0) ? ADVENTURER_LODGING : PEASANT_HUT;
            for (int y = 0; y < GRID_SIZE; ++y) {
                for (int x = 0; x < GRID_SIZE; ++x) {
                    const Building& b = gs.grid[y][x];
                    if (b.isRuined || b.type != wantType) continue;
                    int cap = (b.type == ADVENTURER_LODGING) ? 4 : GetHousePopCapacity(b.level);
                    int occ = 0;
                    std::vector<int> fams;
                    CountHouseOccupancy(gs, x, y, occ, fams);
                    if (occ < cap) {
                        float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y);
                        if (d < closestDist) { closestDist = d; bestX = x; bestY = y; }
                    }
                }
            }
        }
    } else {
        for (int y = 0; y < GRID_SIZE; ++y) {
            for (int x = 0; x < GRID_SIZE; ++x) {
                const Building& b = gs.grid[y][x];
                if (b.isRuined || b.type != PEASANT_HUT) continue;
                int occ = 0;
                std::vector<int> fams;
                CountHouseOccupancy(gs, x, y, occ, fams);
                bool famAlreadyHere = (std::find(fams.begin(), fams.end(), npc.familyId) != fams.end());
                int maxFams = GetHouseFamilyCapacity(b.level);
                if (occ < GetHousePopCapacity(b.level) && (famAlreadyHere || (int)fams.size() < maxFams)) {
                    float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y);
                    if (d < closestDist) { closestDist = d; bestX = x; bestY = y; }
                }
            }
        }
    }

    if (bestX != -1) {
        npc.homeX = bestX;
        npc.homeY = bestY;
    }
}

void UpdateNPCs(GameState& gs, float dt, float timeScale, bool isSleepHour, int& selectedNpcIndex) {
    int tavernsCount = 0;
    int lodgingsCount = 0;
    int blacksmithsCount = 0;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (gs.grid[y][x].isRuined) continue;
            if (gs.grid[y][x].type == TAVERN) tavernsCount++;
            if (gs.grid[y][x].type == ADVENTURER_LODGING) lodgingsCount++;
            if (gs.grid[y][x].type == BLACKSMITH) blacksmithsCount++;
        }
    }

    const GameConfig& cfg = GetConfig();
    const EconomyConfig& ec = cfg.economy;
    const SimulationConfig& sc = cfg.sim;

    float hungerModifier = 1.0f;
    if (gs.currentSeason == WINTER) hungerModifier = sc.winterHungerMult;
    else if (gs.currentSeason == AUTUMN) hungerModifier = sc.autumnHungerMult;

    float warmthDrain = sc.warmthDrainBase;
    if (gs.currentSeason == SUMMER) warmthDrain = sc.warmthDrainSummer;
    else if (gs.currentSeason == WINTER) warmthDrain = sc.warmthDrainWinter * fmaxf(0.5f, gs.ruleset.winterSeverity);
    if (gs.currentWeather == WEATHER_BLIZZARD) warmthDrain *= 1.45f;
    if (gs.researchInsulation) warmthDrain *= sc.insulationMult;
    warmthDrain *= GetBiomeWarmthDrainMult(gs.currentBiome);

    auto applyMealNutrition = [&](NPC& eater, bool isMeat) {
        int newType = isMeat ? 1 : 2;
        if (isMeat) {
            eater.warmth = fminf(100.0f, eater.warmth + 12.0f);
            eater.health = fminf(GetAdventurerMaxHp(eater), eater.health + 6.0f);
            eater.stamina = fminf(100.0f, eater.stamina + 12.0f);
        } else {
            eater.mood = fminf(100.0f, eater.mood + 8.0f);
        }
        if (eater.lastFoodType != 0 && eater.lastFoodType != newType) {
            eater.balancedDietTimer = 480.0f; // 2 days of Balanced Diet (+10% work speed, +8 mood)
            gs.floatTexts.push_back(FloatingText{ TR("균형 식단! (+10% 효율)", "Balanced Diet! (+10%)"),
                                                  GetIsometricPos(eater.gridPos.x, eater.gridPos.y), 1.8f, COLOR_SURPLUS });
        }
        eater.lastFoodType = newType;
    };

    for (int i = (int)gs.npcs.size() - 1; i >= 0; --i) {
        NPC& npc = gs.npcs[i];
        if (npc.balancedDietTimer > 0.0f) npc.balancedDietTimer = fmaxf(0.0f, npc.balancedDietTimer - dt * timeScale);
        if (npc.vengeanceTimer > 0.0f) npc.vengeanceTimer = fmaxf(0.0f, npc.vengeanceTimer - dt * timeScale);

        // M4-2: Deployed Protagonist Lord — persist full loadout on severe wound evacuation!
        if (npc.isLord) {
            npc.hunger = 100.0f;
            npc.warmth = 100.0f;
            npc.sleep = 100.0f;
            npc.isSleeping = false;
            if (npc.health <= 0.0f) {
                gs.lordDeployed = false;
                gs.lordWoundedDays = cfg.combat.lord.woundedDays;
                gs.lordSavedHp = cfg.combat.lord.maxHp * 0.5f;
                gs.lordSavedWeaponDur = npc.weaponDurability;
                gs.lordSavedArmorDur = npc.armorDurability;
                gs.lordWeaponTier = npc.weaponTier;
                gs.lordArmorTier = npc.armorTier;
                gs.lordEnhanceLevel = npc.enhanceLevel;
                gs.lordEnchantType = npc.enchantType;
                gs.lordNamedTrait = npc.namedTrait;
                gs.lordNamedTitle = npc.namedWeaponTitle;
                gs.lordWeaponKills = npc.weaponKills;
                gs.lordSkillBuffTimer = 0.0f;
                gs.lordActiveBuffOrigin = -1;
                for (auto& ally : gs.npcs) {
                    if (ally.isMilitia || ally.isHiredMerc) {
                        ally.morale = fmaxf(0.0f, ally.morale - 20.0f);
                    }
                }
                if (selectedNpcIndex == i) selectedNpcIndex = -1;
                else if (selectedNpcIndex > i) selectedNpcIndex--;
                gs.npcs.erase(gs.npcs.begin() + i);
                ShowBanner(gs, TR("영주 중상! 시청으로 긴급 후송 (5일간 집무 불가 · 전군 사기 -20)",
                                  "LORD SEVERELY WOUNDED! Evacuated to Hall (5d inactive · -20 Morale)"), COLOR_HEALTH, 5.0f);
            }
            continue;
        }

        // A. Sleep / Wake & Survival Drain (Hearth neighbor warmth + Inn 2x recovery + Weather hazards)
        bool hearthWarmth = HasHearthBackyard(gs, npc);
        if (!hearthWarmth && npc.homeX >= 0 && npc.homeY >= 0) {
            for (int hy = std::max(0, npc.homeY - 1); hy <= std::min(GRID_SIZE - 1, npc.homeY + 1) && !hearthWarmth; ++hy)
                for (int hx = std::max(0, npc.homeX - 1); hx <= std::min(GRID_SIZE - 1, npc.homeX + 1) && !hearthWarmth; ++hx)
                    if (gs.grid[hy][hx].type == PEASANT_HUT && gs.grid[hy][hx].backyard == BACKYARD_HEARTH) hearthWarmth = true;
        }
        int curGx = ClampGridCoord((int)floor(npc.gridPos.x + 0.5f));
        int curGy = ClampGridCoord((int)floor(npc.gridPos.y + 0.5f));
        bool inInn = (gs.grid[curGy][curGx].type == ADVENTURER_LODGING && !gs.grid[curGy][curGx].isRuined);
        if (npc.isSleeping) {
            npc.sleep = fminf(100.0f, npc.sleep + dt * (inInn ? 2.2f : 1.5f) * timeScale);
            npc.warmth = fminf(100.0f, npc.warmth + dt * (hearthWarmth ? 1.8f : 0.8f) * timeScale);
            if (npc.hunger > 35.0f && npc.warmth > 35.0f && gs.currentBiome != BIOME_ASHLANDS) {
                npc.health = fminf(GetAdventurerMaxHp(npc), npc.health + dt * (inInn ? 5.0f : 2.5f) * timeScale);
            }
            if (inInn) npc.stamina = fminf(100.0f, npc.stamina + dt * 5.0f * timeScale);
            npc.walkTimer = 0.0f;
            if (!isSleepHour) {
                npc.sleep = 100.0f;
                if (inInn) npc.morale = fminf(100.0f, npc.morale + 10.0f);
                npc.isSleeping = false;
                npc.idleTimer = 1.0f;
                ClearActions(npc);
            }
        } else {
            npc.sleep = fmaxf(0.0f, npc.sleep - dt * 0.39f * timeScale);
            float dietHungerMult = (npc.lastFoodType == 2) ? 0.85f : 1.0f;
            float ageFoodMult = GetNpcAgeFoodMult(npc);
            float traitFoodMult = GetTraitFoodDrainMult(npc.personalTrait);
            npc.hunger -= dt * sc.hungerDrainRate * hungerModifier * dietHungerMult * ageFoodMult * traitFoodMult * timeScale;
            bool underThermalWard = IsTileUnderWard(gs, npc.gridPos.x, npc.gridPos.y, WARD_THERMAL);
            float elderChillMult = (!npc.isAdventurer && !npc.isLord && npc.ageStage == AGE_ELDER) ? 1.20f : 1.0f;
            float traitChillMult = (npc.personalTrait == PTRAIT_FRUGAL) ? 0.85f : (npc.personalTrait == PTRAIT_GLUTTON ? 0.90f : 1.0f);
            float festChillMult = (gs.festivalDaysLeft > 0 && gs.activeFestival == FESTIVAL_WINTER_SOLSTICE) ? 0.60f : 1.0f;
            float npcWarmthDrain = warmthDrain * elderChillMult * traitChillMult * festChillMult * (hearthWarmth ? 0.60f : 1.0f) *
                                   (underThermalWard ? cfg.combat.ward.thermalWarmthMult : 1.0f);
            npc.warmth -= dt * npcWarmthDrain * timeScale;
            if (underThermalWard) npc.hasFrostbite = false;

            // Ashlands Ember Storm environmental scorch outside safe territory
            if (gs.currentWeather == WEATHER_EMBER_STORM &&
                !IsWithinSafeTerritory(curGx, curGy, gs.territoryLevel) && npc.armorTier < 2) {
                npc.health = fmaxf(1.0f, npc.health - 0.55f * dt * timeScale);
            }

            // Social Interactions
            if (!isSleepHour && !npc.isMilitia) {
                npc.socialTimer -= dt * timeScale;
                if (npc.socialTimer <= 0.0f) {
                    npc.socialTimer = (float)GetRandomValue(6, 14);
                    int targetNpcIdx = -1;
                    float nearestDist = 999.0f;
                    for (int k = 0; k < (int)gs.npcs.size(); ++k) {
                        if (k != i && !gs.npcs[k].isSleeping) {
                            float d = GridDist(npc.gridPos.x, npc.gridPos.y, gs.npcs[k].gridPos.x, gs.npcs[k].gridPos.y);
                            if (d <= 2.0f && d < nearestDist) {
                                nearestDist = d;
                                targetNpcIdx = k;
                            }
                        }
                    }
                    if (targetNpcIdx != -1) {
                        NPC& other = gs.npcs[targetNpcIdx];
                        int curOp = GetOpinion(npc, other.name);
                        int positiveChance = 50 + (curOp / 4) + (int)((npc.mood - 50.0f) / 5.0f);
                        if (npc.familyId > 0 && npc.familyId == other.familyId) positiveChance += 15;

                        int roll = GetRandomValue(0, 100);
                        Vector2 textPos = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);

                        if (roll > positiveChance + 25) {
                            int delta = -GetRandomValue(8, 16);
                            ChangeOpinion(npc, other.name, delta);
                            ChangeOpinion(other, npc.name, delta);
                            gs.floatTexts.push_back(FloatingText{ "Insulted " + other.name, textPos, 2.0f, COLOR_HEALTH });
                            npc.mood = fmaxf(0.0f, npc.mood - 5.0f);
                        } else if (roll < positiveChance - 20) {
                            int delta = GetRandomValue(12, 20);
                            ChangeOpinion(npc, other.name, delta);
                            ChangeOpinion(other, npc.name, delta);
                            gs.floatTexts.push_back(FloatingText{ "Deep Talk (+" + std::to_string(delta) + ")", textPos, 2.0f, COLOR_GOLD });
                            npc.mood = fminf(100.0f, npc.mood + 5.0f);
                        } else if (roll < positiveChance) {
                            int delta = GetRandomValue(7, 13);
                            ChangeOpinion(npc, other.name, delta);
                            ChangeOpinion(other, npc.name, delta);
                            gs.floatTexts.push_back(FloatingText{ "Complimented (+" + std::to_string(delta) + ")", textPos, 1.8f, COLOR_MOOD });
                        } else {
                            int delta = GetRandomValue(2, 5);
                            ChangeOpinion(npc, other.name, delta);
                            ChangeOpinion(other, npc.name, delta);
                        }
                    }
                }
            }

            // Clear stale nighttime headingToLodging after sunrise if not exhausted
            if (!isSleepHour && npc.headingToLodging && npc.sleep > 45.0f) {
                npc.headingToLodging = false;
                npc.path.clear();
                npc.isIdle = true;
            }

            // Bedtime (skip for mobilized Militia or Hired Mercs on manual orders)
            if (isSleepHour && !npc.isMilitia && !(npc.isHiredMerc && npc.hasManualOrder)) {
                AssignNPCHome(npc, gs);
                if (npc.homeX != -1 && npc.homeY != -1) {
                    float atHut = GridDist(npc.gridPos.x, npc.gridPos.y, (float)npc.homeX, (float)npc.homeY);
                    if (atHut < 1.0f) {
                        SettleInnLodging(gs, npc, npc.homeX, npc.homeY);
                    } else if (!npc.headingToLodging) {
                        std::vector<Vector2> homePath = FindPathBFS(
                            (int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f),
                            npc.homeX, npc.homeY, gs.grid);
                        if (!homePath.empty()) {
                            ClearActions(npc);
                            npc.headingToLodging = true;
                            npc.lodgingTargetX = npc.homeX;
                            npc.lodgingTargetY = npc.homeY;
                            npc.path = homePath;
                            npc.targetNodeIndex = 0;
                            npc.isIdle = false;
                        } else {
                            npc.isSleeping = true;
                            ClearActions(npc);
                            npc.isIdle = false;
                        }
                    }
                } else {
                    npc.isSleeping = true;
                    ClearActions(npc);
                    npc.isIdle = false;
                }
            }
        }

        // Starvation & Frostbite (M4-4: Poor Relief Law grants emergency free food ration)
        if (npc.hunger <= 0.0f) {
            if (!npc.isAdventurer && HasEdict(gs, EDICT_POOR_RELIEF) && (gs.townPlant + gs.townMeat) >= 5) {
                if (gs.townPlant >= 5) gs.townPlant -= 5;
                else gs.townMeat = std::max(0, gs.townMeat - 5);
                npc.hunger = 45.0f;
                npc.mood = fminf(100.0f, npc.mood + 5.0f);
            } else {
                npc.hunger = 0.0f;
                npc.health -= dt * 1.2f * timeScale;
            }
        }
        if (npc.warmth <= 0.0f) {
            npc.warmth = 0.0f;
            npc.health -= dt * 0.8f * timeScale;
        }
        float fbThresh = (npc.personalTrait == PTRAIT_STURDY) ? (sc.frostbiteWarmthThreshold * 0.65f) : sc.frostbiteWarmthThreshold;
        if (npc.warmth < fbThresh && !IsTileUnderWard(gs, npc.gridPos.x, npc.gridPos.y, WARD_THERMAL)) {
            npc.hasFrostbite = true;
        } else if (npc.warmth >= 65.0f) {
            npc.hasFrostbite = false;
        }

        // Death cleanup -> Fallen Honor Roll + Bereavement Grief & Vengeance Buff
        if (npc.health <= 0.0f) {
            std::string deadWpn = npc.namedWeaponTitle;
            if (npc.weaponTier >= 1 && npc.namedTrait > 0) {
                RecoverNamedWeaponToVault(gs, npc);
            }
            FallenHeroRecord rec;
            rec.name = npc.name;
            rec.roleLabel = npc.isAdventurer
                ? ((npc.archetype != ARCH_NONE) ? GetArchetypeName(npc.archetype) : GetAdventurerClassShortName(npc.advClass))
                : (npc.isMilitia ? TR("민병대", "Militia") : (npc.isGuard ? TR("경비병", "Guard") : npc.familyName));
            rec.namedWeapon = deadWpn;
            rec.level = npc.isAdventurer ? npc.adventurerLevel : 1;
            rec.kills = npc.weaponKills;
            rec.year = gs.currentYear;
            rec.season = (int)gs.currentSeason;
            rec.day = gs.currentDay;
            gs.fallenHeroes.push_back(rec);
            if (gs.fallenHeroes.size() > 30) gs.fallenHeroes.erase(gs.fallenHeroes.begin());
            gs.fallenHeroesCount++;
            if (!npc.isAdventurer && !npc.isLord) {
                gs.recentCitizenDeathDays = 5; // Transparent -20 Attraction tragedy penalty
            }

            // Bereavement grief & Vengeful combat surge for family & close friends!
            float griefPenalty = HasActiveMemorial(gs) ? (gs.bereavementPension ? 8.0f : 12.0f) : 20.0f;
            for (int bIdx = 0; bIdx < (int)gs.npcs.size(); ++bIdx) {
                if (bIdx == i) continue;
                NPC& other = gs.npcs[bIdx];
                bool kin = (npc.familyId > 0 && other.familyId == npc.familyId);
                bool closeBond = (GetOpinion(other, npc.name) >= 40) || (npc.partyId > 0 && other.partyId == npc.partyId);
                if (kin || closeBond) {
                    other.mood = fmaxf(0.0f, other.mood - griefPenalty);
                    if (other.isAdventurer || other.isMilitia || other.isGuard) {
                        other.vengeanceTimer = 30.0f;
                        gs.floatTexts.push_back(FloatingText{ TR("복수심! (+25% 공)", "Vengeful! (+25% ATK)"),
                                                              GetIsometricPos(other.gridPos.x, other.gridPos.y), 2.2f, COLOR_HEALTH });
                    }
                }
            }

            std::string deadLog = (GetLanguage() == LANG_KO)
                ? (npc.name + " 사망 — 영지 위령비 명단에 각인됨")
                : (npc.name + " perished on the frontier (inscribed at Memorial)");
            AddChronicleEntry(gs, 3, deadLog, (int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f));
            gs.lastDeceasedName = npc.name;
            gs.deceasedNotifyTimer = 4.5f;
            // Release any quest held by this adventurer
            if (npc.activeQuestId != -1) {
                for (auto& q : gs.quests) {
                    if (q.id == npc.activeQuestId && q.active && !q.completed) {
                        q.assignedNpcId = -1;
                    }
                }
            }
            if (selectedNpcIndex == i) selectedNpcIndex = -1;
            else if (selectedNpcIndex > i) selectedNpcIndex--;
            gs.npcs.erase(gs.npcs.begin() + i);
            continue;
        }

        // Skip civilian AI if mobilized as Militia or executing manual Mercenary RTS order
        if (npc.isMilitia || (npc.isHiredMerc && npc.hasManualOrder)) {
            continue;
        }

        // B. Guard & Adventurer AI (yield during bedtime commute to lodging!)
        if ((npc.isGuard || npc.isAdventurer) && !npc.isSleeping && npc.hunger > 15.0f &&
            !(isSleepHour && npc.headingToLodging)) {
            if (npc.isAdventurer) {
                if (npc.classSkillCooldown > 0.0f) {
                    npc.classSkillCooldown = fmaxf(0.0f, npc.classSkillCooldown - dt * timeScale);
                }

                // Arm up or urgently repair broken gear at Blacksmith before hunting monsters
                bool hasBrokenGear = (npc.weaponTier >= 1 && npc.weaponDurability <= 0.0f) ||
                                     (npc.armorTier >= 1 && npc.armorDurability <= 0.0f);
                bool needsStarterWeapon = (blacksmithsCount > 0 &&
                                           (hasBrokenGear ||
                                            (npc.weaponTier == 0 && ((gs.townRareWeapons > 0 && npc.npcGold >= (float)ec.runicWeaponPrice) ||
                                                                     (gs.townWeapons > 0 && npc.npcGold >= (float)ec.ironWeaponPrice))) ||
                                            (npc.armorTier == 0 && ((gs.townRunicArmor > 0 && npc.npcGold >= (float)ec.runicArmorPrice) ||
                                                                    (gs.townIronArmor > 0 && npc.npcGold >= (float)ec.ironArmorPrice)))));
                if (npc.headingToBlacksmith) goto regular_subroutines;
                if (needsStarterWeapon) {
                    if (!npc.headingToTavern && !npc.headingToLodging) {
                        npc.isIdle = true;
                        npc.idleTimer = 0.0f;
                    }
                    goto regular_subroutines;
                }

                AdventurerParty* myParty = FindPartyById(gs, npc.partyId);
                int leaderIdx = myParty ? GetPartyLeaderIndex(gs, *myParty) : -1;
                bool isPartyLeader = (leaderIdx == i);

                // 0) Wounded Tactical Retreat (<20% Warrior, <25% others) back to Town Square
                float maxHpSelf = fmaxf(1.0f, GetAdventurerMaxHp(npc));
                float retreatThresh = (npc.advClass == ADV_WARRIOR) ? 0.20f : 0.25f;
                if (npc.health < maxHpSelf * retreatThresh) {
                    float dTown = GridDist(npc.gridPos.x, npc.gridPos.y, 20.0f, 20.0f);
                    if (dTown > 2.5f) {
                        if (!npc.isRetreating) {
                            npc.isRetreating = true;
                            gs.floatTexts.push_back(FloatingText{ TR("전술 후퇴!", "Retreating!"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 1.6f, COLOR_HEALTH });
                        }
                        if (npc.path.empty() || npc.targetNodeIndex >= (int)npc.path.size() || (int)npc.path.back().x != 20 || (int)npc.path.back().y != 20) {
                            npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), 20, 20, gs.grid);
                            npc.targetNodeIndex = 0;
                        }
                        if (npc.targetNodeIndex < (int)npc.path.size()) {
                            MoveAlongPath(gs, npc, dt, timeScale, 1.55f);
                        } else {
                            float rdx = 20.0f - npc.gridPos.x, rdy = 20.0f - npc.gridPos.y;
                            float rd = sqrtf(rdx * rdx + rdy * rdy);
                            if (rd > 0.01f) {
                                float step = fminf(rd, npc.moveSpeed * 1.25f * dt * timeScale);
                                npc.facingDir = ComputeIsoFacing4(rdx, rdy, npc.facingDir);
                                npc.gridPos.x += (rdx / rd) * step;
                                npc.gridPos.y += (rdy / rd) * step;
                                npc.walkTimer += dt;
                            }
                        }
                        continue;
                    }
                    npc.isRetreating = false;
                    goto regular_subroutines;
                } else {
                    npc.isRetreating = false;
                }

                // 0.5) Party Recall order: rally squad back to Town Square
                if (myParty && myParty->mission == PARTY_RECALL) {
                    float dTown = GridDist(npc.gridPos.x, npc.gridPos.y, 20.0f, 20.0f);
                    if (dTown > 2.8f) {
                        if (npc.path.empty() || npc.targetNodeIndex >= (int)npc.path.size() || (int)npc.path.back().x != 20 || (int)npc.path.back().y != 20) {
                            npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), 20, 20, gs.grid);
                            npc.targetNodeIndex = 0;
                        }
                        if (npc.targetNodeIndex < (int)npc.path.size()) {
                            MoveAlongPath(gs, npc, dt, timeScale, 1.50f);
                        } else {
                            float rdx = 20.0f - npc.gridPos.x, rdy = 20.0f - npc.gridPos.y;
                            float rd = sqrtf(rdx * rdx + rdy * rdy);
                            if (rd > 0.01f) {
                                float step = fminf(rd, npc.moveSpeed * 1.20f * dt * timeScale);
                                npc.facingDir = ComputeIsoFacing4(rdx, rdy, npc.facingDir);
                                npc.gridPos.x += (rdx / rd) * step;
                                npc.gridPos.y += (rdy / rd) * step;
                                npc.walkTimer += dt;
                            }
                        }
                        continue;
                    } else if (isPartyLeader) {
                        myParty->mission = PARTY_IDLE;
                        myParty->focusMonsterId = -1;
                    }
                }

                // Claim highest-bounty open Guild Quest (M3 Bounty Auction priority + Party sync)
                if (npc.activeQuestId == -1) {
                    int bestQi = -1;
                    int bestReward = -1;
                    for (size_t qi = 0; qi < gs.quests.size(); ++qi) {
                        const auto& q = gs.quests[qi];
                        if (q.active && !q.completed && q.assignedNpcId == -1 && q.rewardGold > bestReward) {
                            bestReward = q.rewardGold;
                            bestQi = (int)qi;
                        }
                    }
                    if (bestQi >= 0) {
                        gs.quests[bestQi].assignedNpcId = npc.id;
                        npc.activeQuestId = gs.quests[bestQi].id;
                        if (npc.partyId > 0) {
                            SyncPartyQuestToMembers(gs, npc.partyId, gs.quests[bestQi].id, gs.quests[bestQi].targetDungeonId);
                        }
                        gs.floatTexts.push_back(FloatingText{ TR("퀘스트 수락!", "Accepted Quest!"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_GOLD });
                    }
                }

                // Check active quest status
                Quest* myQuest = nullptr;
                if (npc.activeQuestId != -1) {
                    for (auto& q : gs.quests) {
                        if (q.id == npc.activeQuestId && q.active && !q.completed) {
                            myQuest = &q;
                            break;
                        }
                    }
                    if (!myQuest) npc.activeQuestId = -1;
                }

                // 1) If carrying a Dark Core for a dungeon quest, deliver to Town Hall / Square!
                if (myQuest && myQuest->type == QUEST_DUNGEON_CORE && npc.inventory.darkCore > 0) {
                    int tx = 22, ty = 20;
                    if (gs.grid[ty][tx].type != TOWN_HALL) {
                        tx = 20; ty = 20;
                    }
                    float dist = GridDist(npc.gridPos.x, npc.gridPos.y, (float)tx, (float)ty);
                    if (dist > 0.9f) {
                        if (npc.path.empty() || (int)npc.path.back().x != tx || (int)npc.path.back().y != ty) {
                            npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), tx, ty, gs.grid);
                            npc.targetNodeIndex = 0;
                        }
                        MoveAlongPath(gs, npc, dt, timeScale, 1.4f);
                    } else {
                        gs.townDarkCore += npc.inventory.darkCore;
                        npc.inventory.darkCore = 0;
                        myQuest->progress = myQuest->targetCount;
                        myQuest->completed = true;
                        myQuest->active = false;
                        int reward = myQuest->rewardGold;
                        if (npc.npcDebt > 0.0f) {
                            int pay = (int)fminf((float)reward, npc.npcDebt);
                            npc.npcDebt -= (float)pay;
                            gs.gold += pay;
                            gs.econ.dailyServiceIncome += pay;
                            reward -= pay;
                        }
                        npc.npcGold += (float)reward;
                        npc.adventurerExp += 60.0f;
                        if (npc.adventurerExp >= 100.0f) {
                            npc.adventurerLevel++;
                            npc.adventurerExp -= 100.0f;
                            TryPromoteAdventurerArchetype(gs, npc);
                            TriggerNpcAttackAnim(npc, Vector2{ npc.gridPos.x + 1.0f, npc.gridPos.y + 1.0f }, 4, 0.90f);
                            TriggerNpcEmote(npc, 7, 3.2f);
                            SpawnLevelUpBurst(gs, npc.gridPos);
                            PlayWorldSfx(SFX_LEVELUP, npc.gridPos, 0.85f);
                        }
                        AddGuildReputation(gs, 20);
                        npc.activeQuestId = -1;
                        npc.questWorkTimer = 0.0f;
                        npc.path.clear();
                        npc.isIdle = true;
                        gs.floatTexts.push_back(FloatingText{
                            "Delivered Dark Core! +" + std::to_string(myQuest->rewardGold) + "g",
                            GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 3.0f, COLOR_DARK_CORE
                        });
                    }
                    continue;
                }

                // 1.5) M5-1 Cleric Active Skill: Sanctuary Group Heal & Frostbite Cleanse (8s CD) + Single Heal
                if (npc.advClass == ADV_CLERIC) {
                    int injuredCount = 0;
                    bool hasCriticalOrFrost = (npc.health < maxHpSelf * 0.65f || npc.hasFrostbite);
                    for (size_t a = 0; a < gs.npcs.size(); ++a) {
                        const NPC& ally = gs.npcs[a];
                        if (ally.health <= 0.0f) continue;
                        float ad = GridDist(npc.gridPos.x, npc.gridPos.y, ally.gridPos.x, ally.gridPos.y);
                        if (ad <= 4.5f) {
                            float ratio = ally.health / fmaxf(1.0f, GetAdventurerMaxHp(ally));
                            if (ratio < 0.85f || ally.hasFrostbite) injuredCount++;
                            if (ratio < 0.65f || ally.hasFrostbite) hasCriticalOrFrost = true;
                        }
                    }
                    if (npc.classSkillCooldown <= 0.0f && (injuredCount >= 2 || (injuredCount >= 1 && hasCriticalOrFrost))) {
                        npc.classSkillCooldown = 8.0f;
                        float sanctHeal = (npc.archetype == ARCH_HIGH_PRIEST) ? 31.0f : 22.0f;
                        for (auto& ally : gs.npcs) {
                            if (ally.health <= 0.0f) continue;
                            if (GridDist(npc.gridPos.x, npc.gridPos.y, ally.gridPos.x, ally.gridPos.y) <= 4.5f) {
                                ally.health = fminf(GetAdventurerMaxHp(ally), ally.health + sanctHeal);
                                ally.hasFrostbite = false;
                                if (ally.illness == ILLNESS_WOUND_INFECT) { ally.illness = ILLNESS_NONE; ally.illnessDays = 0; }
                                TriggerNpcEmote(ally, 9, 1.9f);
                                if (npc.archetype == ARCH_HIGH_PRIEST) {
                                    ally.morale = fminf(100.0f, ally.morale + 10.0f);
                                    ally.mood = fminf(100.0f, ally.mood + 6.0f);
                                }
                            }
                        }
                        TriggerNpcAttackAnim(npc, Vector2{ npc.gridPos.x + 1.0f, npc.gridPos.y + 1.0f }, 2, 0.58f);
                        TriggerNpcEmote(npc, 9, 2.2f);
                        SpawnImpactSparks(gs, npc.gridPos, COLOR_SURPLUS, 10, 2);
                        PlayWorldSfx(SFX_HEAL, npc.gridPos, 0.90f);
                        SpawnWorldEffect(gs, npc.gridPos, 4.5f, COLOR_SURPLUS, 1, 0.85f);
                        gs.floatTexts.push_back(FloatingText{
                            TR("성역 치유!", "Sanctuary!"),
                            GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 1.8f, COLOR_SURPLUS
                        });
                        continue;
                    }

                    int healTarget = -1;
                    float bestRatio = 0.80f;
                    for (size_t a = 0; a < gs.npcs.size(); ++a) {
                        const NPC& ally = gs.npcs[a];
                        if (ally.id == npc.id || ally.health <= 0.0f) continue;
                        float maxA = GetAdventurerMaxHp(ally);
                        float ratio = ally.health / fmaxf(1.0f, maxA);
                        bool sameParty = (npc.partyId > 0 && ally.partyId == npc.partyId);
                        float effRatio = sameParty ? (ratio - 0.15f) : ratio;
                        float ad = GridDist(npc.gridPos.x, npc.gridPos.y, ally.gridPos.x, ally.gridPos.y);
                        if (ad <= 4.5f && ratio < 0.80f && effRatio < bestRatio) {
                            bestRatio = effRatio;
                            healTarget = (int)a;
                        }
                    }
                    if (healTarget >= 0) {
                        npc.walkTimer += dt;
                        npc.forageTimer += dt * timeScale;
                        if (npc.forageTimer >= 1.0f) {
                            npc.forageTimer = 0.0f;
                            NPC& ally = gs.npcs[healTarget];
                            float maxA = GetAdventurerMaxHp(ally);
                            float healAmt = (npc.archetype == ARCH_HIGH_PRIEST) ? 25.0f : 18.0f;
                            ally.health = fminf(maxA, ally.health + healAmt);
                            ally.hasFrostbite = false;
                            if (ally.illness == ILLNESS_WOUND_INFECT) { ally.illness = ILLNESS_NONE; ally.illnessDays = 0; }
                            TriggerNpcAttackAnim(npc, ally.gridPos, 2, 0.48f);
                            TriggerNpcEmote(ally, 9, 2.0f);
                            SpawnImpactSparks(gs, ally.gridPos, COLOR_SURPLUS, 7, 2);
                            PlayWorldSfx(SFX_HEAL, ally.gridPos, 0.72f);
                            gs.floatTexts.push_back(FloatingText{
                                "+" + std::to_string((int)healAmt) + TR(" HP (치유)", " HP (Heal)"),
                                GetIsometricPos(ally.gridPos.x, ally.gridPos.y), 1.4f, COLOR_SURPLUS
                            });
                        }
                        continue;
                    }
                }

                // 2) Hunt monsters (Captain Bounty Mark -> Squad Focus-Fire -> Civilian Defense -> Raid Guards -> Quest / Patrol)
                int targetMonIdx = -1;
                {
                    if (gs.bountyMarkedMonsterId != -1) {
                        int bm = FindMonsterById(gs, gs.bountyMarkedMonsterId);
                        if (bm >= 0) targetMonIdx = bm;
                        else gs.bountyMarkedMonsterId = -1;
                    }
                    if (targetMonIdx == -1 && myParty && myParty->focusMonsterId != -1) {
                        int fm = FindMonsterById(gs, myParty->focusMonsterId);
                        if (fm >= 0) {
                            float dFocus = GridDist(npc.gridPos.x, npc.gridPos.y,
                                                    gs.monsters[fm].gridPos.x, gs.monsters[fm].gridPos.y);
                            if (dFocus <= 12.0f || myParty->mission == PARTY_RAID_DUNGEON || myParty->mission == PARTY_HUNT) {
                                targetMonIdx = fm;
                            }
                        } else {
                            myParty->focusMonsterId = -1;
                        }
                    }

                    if (targetMonIdx == -1 && (!myParty || myParty->mission != PARTY_RAID_DUNGEON)) {
                        int victimIdx = -1;
                        for (size_t k = 0; k < gs.npcs.size(); ++k) {
                            if (gs.npcs[k].isRunningAway) { victimIdx = (int)k; break; }
                        }
                        if (victimIdx != -1) {
                            float bestD = 999.0f;
                            for (size_t m = 0; m < gs.monsters.size(); ++m) {
                                float d = GridDist(gs.npcs[victimIdx].gridPos.x, gs.npcs[victimIdx].gridPos.y,
                                                gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                                if (d < bestD) { bestD = d; targetMonIdx = (int)m; }
                            }
                        }
                    }
                    if (targetMonIdx == -1 && myParty && myParty->mission == PARTY_RAID_DUNGEON) {
                        int dIdxRaid = FindDungeonById(gs, myParty->targetDungeonId);
                        if (dIdxRaid >= 0 && !gs.dungeons[dIdxRaid].cleared) {
                            float bestD = 6.5f;
                            for (size_t m = 0; m < gs.monsters.size(); ++m) {
                                float dSelf = GridDist(npc.gridPos.x, npc.gridPos.y, gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                                float dDng  = GridDist((float)gs.dungeons[dIdxRaid].x, (float)gs.dungeons[dIdxRaid].y,
                                                       gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                                if (dSelf < bestD && (dSelf < 4.0f || dDng < 6.0f)) {
                                    bestD = dSelf;
                                    targetMonIdx = (int)m;
                                }
                            }
                        }
                    }
                    if (targetMonIdx == -1 && (!myParty || myParty->mission != PARTY_RAID_DUNGEON)) {
                        float bestD = (npc.isHiredMerc || (myQuest && myQuest->type != QUEST_DUNGEON_CORE)) ? 999.0f
                                    : ((myQuest && myQuest->type == QUEST_DUNGEON_CORE) ? 2.5f : 8.5f);
                        bool preferRaiders = (myQuest && myQuest->type == QUEST_DEFEND_INVASION && gs.invasionActive);
                        for (size_t m = 0; m < gs.monsters.size(); ++m) {
                            if (preferRaiders && !gs.monsters[m].isInvasionRaider) continue;
                            float d = GridDist(npc.gridPos.x, npc.gridPos.y, gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                            if (d < bestD) { bestD = d; targetMonIdx = (int)m; }
                        }
                        if (preferRaiders && targetMonIdx == -1) {
                            for (size_t m = 0; m < gs.monsters.size(); ++m) {
                                float d = GridDist(npc.gridPos.x, npc.gridPos.y, gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                                if (d < bestD) { bestD = d; targetMonIdx = (int)m; }
                            }
                        }
                    }
                    if (targetMonIdx >= 0 && myParty && (isPartyLeader || myParty->focusMonsterId == -1)) {
                        myParty->focusMonsterId = gs.monsters[targetMonIdx].id;
                    }
                }

                if (targetMonIdx != -1) {
                    Monster& enemy = gs.monsters[targetMonIdx];
                    float dist = GridDist(npc.gridPos.x, npc.gridPos.y, enemy.gridPos.x, enemy.gridPos.y);
                    float advSpd = (npc.enchantType == 2) ? 1.12f : 1.0f;
                    if (npc.advClass == ADV_ARCHER) advSpd *= 1.12f;
                    if (npc.archetype == ARCH_SHADOW) advSpd *= 1.20f;
                    float attackRange = (npc.advClass == ADV_ARCHER)
                                      ? ((npc.archetype == ARCH_MARKSMAN) ? 6.0f : 4.5f)
                                      : (npc.advClass == ADV_MAGE ? 4.0f
                                                                  : (npc.advClass == ADV_CLERIC ? 3.5f : 0.85f));
                    // Archer Tactical Kiting when melee monster closes inside 1.6 tiles
                    if (npc.advClass == ADV_ARCHER && dist < 1.6f && dist > 0.05f && npc.forageTimer < 0.85f) {
                        float kdx = npc.gridPos.x - enemy.gridPos.x;
                        float kdy = npc.gridPos.y - enemy.gridPos.y;
                        float klen = sqrtf(kdx * kdx + kdy * kdy);
                        if (klen > 0.01f) {
                            float step = npc.moveSpeed * 1.15f * advSpd * dt * timeScale;
                            float nx = fmaxf(1.0f, fminf((float)(GRID_SIZE - 2), npc.gridPos.x + (kdx / klen) * step));
                            float ny = fmaxf(1.0f, fminf((float)(GRID_SIZE - 2), npc.gridPos.y + (kdy / klen) * step));
                            int gx = (int)floor(nx + 0.5f), gy = (int)floor(ny + 0.5f);
                            if (gx >= 0 && gx < GRID_SIZE && gy >= 0 && gy < GRID_SIZE && gs.grid[gy][gx].type != FENCE) {
                                npc.facingDir = ComputeIsoFacing4(nx - npc.gridPos.x, ny - npc.gridPos.y, npc.facingDir);
                                npc.gridPos.x = nx;
                                npc.gridPos.y = ny;
                                npc.walkTimer += dt;
                            }
                        }
                    }

                    if (dist > attackRange) {
                        int tx = (int)floor(enemy.gridPos.x + 0.5f);
                        int ty = (int)floor(enemy.gridPos.y + 0.5f);
                        if (npc.path.empty() || (int)npc.path.back().x != tx || (int)npc.path.back().y != ty) {
                            npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), tx, ty, gs.grid);
                            npc.targetNodeIndex = 0;
                        }
                        if (npc.targetNodeIndex < (int)npc.path.size()) {
                            MoveAlongPath(gs, npc, dt, timeScale, 1.5f * advSpd);
                        } else {
                            float mdx = enemy.gridPos.x - npc.gridPos.x, mdy = enemy.gridPos.y - npc.gridPos.y;
                            float md = sqrtf(mdx * mdx + mdy * mdy);
                            float step = fminf(md, npc.moveSpeed * 1.2f * advSpd * dt * timeScale);
                            if (md > 0.01f) {
                                npc.facingDir = ComputeIsoFacing4(mdx, mdy, npc.facingDir);
                                npc.gridPos.x += (mdx / md) * step;
                                npc.gridPos.y += (mdy / md) * step;
                            }
                        }
                    } else {
                        npc.walkTimer += dt;
                        npc.forageTimer += dt * timeScale;
                        if (npc.forageTimer >= 1.0f) {
                            npc.forageTimer = (npc.namedTrait == 4) ? 0.12f : 0.0f;
                            float wDurMult = GetWeaponDurabilityMult(npc);
                            float dmg = 12.0f + 3.0f * (npc.adventurerLevel - 1) +
                                        (npc.weaponTier * 8.0f + npc.enhanceLevel * 5.0f) * wDurMult;
                            if (npc.advClass == ADV_MAGE) dmg *= 1.20f;
                            else if (npc.advClass == ADV_CLERIC && (enemy.type == ORC || enemy.type == DEMON_KNIGHT)) {
                                dmg *= (npc.archetype == ARCH_INQUISITOR) ? 1.50f : 1.25f;
                            }
                            if (npc.archetype == ARCH_BERSERKER && npc.health < maxHpSelf * 0.60f) dmg *= 1.35f;
                            bool isCrit = (npc.archetype == ARCH_MARKSMAN && GetRandomValue(1, 100) <= 25);
                            if (isCrit) dmg *= 1.80f;
                            if (IsPartyGoldenSynergyActive(gs, npc)) dmg *= 1.20f;
                            if (npc.enchantType == 1) { dmg *= 1.15f; enemy.poisonTimer = 3.0f; enemy.lastPoisonerNpcId = npc.id; }
                            else if (npc.enchantType == 2) { dmg *= (enemy.type == SLIME || enemy.type == WOLF) ? 1.25f : 1.10f; }
                            else if (npc.enchantType == 3) {
                                dmg *= (enemy.type == ORC || enemy.type == DEMON_KNIGHT) ? 1.35f : 1.25f;
                                if (GetRandomValue(1, 100) <= 25) enemy.attackTimer -= 0.7f;
                            }
                            else if (npc.enchantType == 4) { dmg *= 1.20f; npc.health = fminf(maxHpSelf, npc.health + 8.0f); }
                            if (npc.vengeanceTimer > 0.0f) dmg *= 1.25f;
                            if (npc.namedTrait == 1) {
                                dmg *= 1.10f;
                                if (GetRandomValue(1, 100) <= 15) { dmg *= 1.50f; isCrit = true; }
                            } else if (npc.namedTrait == 2 && enemy.type == DEMON_KNIGHT) {
                                dmg *= 1.25f;
                            }
                            if (gs.lordSkillBuffTimer > 0.0f && gs.lordActiveBuffOrigin == (int)LORD_SMITH && IsWithinLordAura(gs, npc.gridPos)) {
                                dmg *= 1.15f;
                            }
                            if (IsTileUnderWard(gs, enemy.gridPos.x, enemy.gridPos.y, WARD_SANCTIFIED)) {
                                dmg *= cfg.combat.ward.sanctifiedDmgMult;
                            }
                            if (gs.factionRep[FACTION_CLERGY] >= 75) {
                                dmg *= 1.15f;
                            }
                            dmg *= GetTraitCombatAtkMult(npc.personalTrait);

                            Vector2 hw = GetIsometricPos(enemy.gridPos.x, enemy.gridPos.y);
                            Color clsCol = GetAdventurerClassColor(npc.advClass);

                            // Active Class Skills when off cooldown!
                            if (npc.advClass == ADV_WARRIOR && npc.classSkillCooldown <= 0.0f) {
                                // SHIELD SLAM & TAUNT (8s CD): 1.5x dmg, stuns target, taunts all monsters in 3.2t
                                npc.classSkillCooldown = 8.0f;
                                float slamDmg = dmg * 1.50f;
                                TriggerNpcAttackAnim(npc, enemy.gridPos, 0, 0.48f);
                                TriggerMonsterHitReaction(enemy, npc.gridPos);
                                SpawnCombatSlash(gs, npc.gridPos, enemy.gridPos, clsCol, 24.0f);
                                SpawnImpactSparks(gs, enemy.gridPos, clsCol, 10, 1);
                                TriggerNpcEmote(npc, 6, 1.8f);
                                PlayWorldSfx(SFX_SWORD, npc.gridPos, 0.95f);
                                TriggerCameraShake(3.2f);
                                NotifyCombatAudioActivity(0.95f);
                                enemy.health -= slamDmg;
                                enemy.attackTimer = -1.2f;
                                for (auto& mOther : gs.monsters) {
                                    if (GridDist(npc.gridPos.x, npc.gridPos.y, mOther.gridPos.x, mOther.gridPos.y) <= 3.2f) {
                                        mOther.hasTarget = true;
                                        mOther.targetNpcId = npc.id;
                                        mOther.roamTarget = npc.gridPos;
                                        mOther.attackTimer = fminf(mOther.attackTimer, -0.8f);
                                    }
                                }
                                SpawnWorldEffect(gs, npc.gridPos, 3.2f, clsCol, 0, 0.70f);
                                gs.floatTexts.push_back(FloatingText{
                                    "-" + std::to_string((int)slamDmg) + TR(" 방패 강타!", " Shield Slam!"),
                                    hw, 1.6f, clsCol
                                });
                                if (enemy.health <= 0.0f) HandleMonsterKilled(gs, targetMonIdx, npc.id);
                            } else if (npc.advClass == ADV_ARCHER && npc.classSkillCooldown <= 0.0f) {
                                // 3-TARGET ARROW VOLLEY (9s CD): hits primary + up to 2 other monsters in range
                                npc.classSkillCooldown = 9.0f;
                                TriggerNpcAttackAnim(npc, enemy.gridPos, 1, 0.46f);
                                TriggerNpcEmote(npc, 6, 1.8f);
                                PlayWorldSfx(SFX_BOW, npc.gridPos, 0.90f);
                                NotifyCombatAudioActivity(0.80f);
                                float volleyRange = attackRange + 1.2f;
                                float volleyDmg = dmg * 0.85f;
                                Vector2 centerPos = enemy.gridPos;
                                SpawnWorldEffect(gs, centerPos, 2.2f, clsCol, 2, 0.60f);
                                std::vector<int> targets;
                                targets.push_back(targetMonIdx);
                                for (int vm = 0; vm < (int)gs.monsters.size() && (int)targets.size() < 3; ++vm) {
                                    if (vm == targetMonIdx) continue;
                                    if (GridDist(npc.gridPos.x, npc.gridPos.y, gs.monsters[vm].gridPos.x, gs.monsters[vm].gridPos.y) <= volleyRange) {
                                        targets.push_back(vm);
                                    }
                                }
                                // Sort descending so erasing on kill doesn't invalidate remaining indices
                                std::sort(targets.begin(), targets.end(), std::greater<int>());
                                for (int idxHit : targets) {
                                    if (idxHit < 0 || idxHit >= (int)gs.monsters.size()) continue;
                                    Monster& tMon = gs.monsters[idxHit];
                                    Vector2 tw = GetIsometricPos(tMon.gridPos.x, tMon.gridPos.y);
                                    Arrow visualArr;
                                    visualArr.currentPos = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
                                    visualArr.currentPos.y -= 18.0f;
                                    visualArr.targetWorldPos = tw;
                                    visualArr.speed = cfg.combat.watchtower.arrowSpeed;
                                    visualArr.damage = 0.0f;
                                    visualArr.active = true;
                                    gs.arrows.push_back(visualArr);
                                    TriggerMonsterHitReaction(tMon, npc.gridPos);
                                    SpawnImpactSparks(gs, tMon.gridPos, clsCol, 6, 1);
                                    tMon.health -= volleyDmg;
                                    tMon.hasTarget = true;
                                    tMon.targetNpcId = npc.id;
                                    tMon.roamTarget = npc.gridPos;
                                    gs.floatTexts.push_back(FloatingText{
                                        "-" + std::to_string((int)volleyDmg) + TR(" 일제사격!", " Volley!"),
                                        tw, 1.4f, clsCol
                                    });
                                    if (tMon.health <= 0.0f) HandleMonsterKilled(gs, idxHit, npc.id);
                                }
                            } else if (npc.advClass == ADV_MAGE && npc.classSkillCooldown <= 0.0f) {
                                // ARCANE NOVA (10s CD): high-damage AoE blast + slow in 2.4t (3.2t Archmage)
                                npc.classSkillCooldown = 10.0f;
                                TriggerNpcAttackAnim(npc, enemy.gridPos, 2, 0.54f);
                                TriggerNpcEmote(npc, 6, 1.8f);
                                PlayWorldSfx(SFX_MAGIC, enemy.gridPos, 0.95f);
                                TriggerCameraShake(3.6f);
                                NotifyCombatAudioActivity(0.95f);
                                float novaRadius = (npc.archetype == ARCH_ARCHMAGE) ? 3.2f : 2.4f;
                                float novaDmg = dmg * ((npc.archetype == ARCH_ARCHMAGE) ? 2.15f : 1.60f);
                                Vector2 blastCenter = enemy.gridPos;
                                SpawnWorldEffect(gs, blastCenter, novaRadius, clsCol, 0, 0.80f);
                                for (int nm = (int)gs.monsters.size() - 1; nm >= 0; --nm) {
                                    if (GridDist(blastCenter.x, blastCenter.y,
                                                 gs.monsters[nm].gridPos.x, gs.monsters[nm].gridPos.y) <= novaRadius) {
                                        Monster& tMon = gs.monsters[nm];
                                        TriggerMonsterHitReaction(tMon, npc.gridPos);
                                        SpawnImpactSparks(gs, tMon.gridPos, clsCol, 8, 2);
                                        tMon.health -= novaDmg;
                                        tMon.attackTimer = fminf(tMon.attackTimer, -1.0f);
                                        tMon.hasTarget = true;
                                        tMon.targetNpcId = npc.id;
                                        tMon.roamTarget = npc.gridPos;
                                        gs.floatTexts.push_back(FloatingText{
                                            "-" + std::to_string((int)novaDmg) + TR(" 비전폭발!", " Nova!"),
                                            GetIsometricPos(tMon.gridPos.x, tMon.gridPos.y), 1.5f, clsCol
                                        });
                                        if (tMon.health <= 0.0f) HandleMonsterKilled(gs, nm, npc.id);
                                    }
                                }
                            } else {
                                // Standard class attack
                                int atkKind = (npc.advClass == ADV_ARCHER) ? 1
                                            : ((npc.advClass == ADV_MAGE || npc.advClass == ADV_CLERIC) ? 2 : 0);
                                TriggerNpcAttackAnim(npc, enemy.gridPos, atkKind, 0.42f);
                                TriggerMonsterHitReaction(enemy, npc.gridPos);
                                if (npc.advClass == ADV_ARCHER || npc.advClass == ADV_MAGE || npc.advClass == ADV_CLERIC) {
                                    Arrow visualArr;
                                    visualArr.currentPos = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
                                    visualArr.currentPos.y -= 18.0f;
                                    visualArr.targetWorldPos = hw;
                                    visualArr.speed = cfg.combat.watchtower.arrowSpeed;
                                    visualArr.damage = 0.0f;
                                    visualArr.active = true;
                                    visualArr.isMagic = (npc.advClass != ADV_ARCHER);
                                    visualArr.tint = clsCol;
                                    gs.arrows.push_back(visualArr);
                                    SpawnImpactSparks(gs, enemy.gridPos, clsCol, 6, visualArr.isMagic ? 2 : 1);
                                    PlayWorldSfx(visualArr.isMagic ? SFX_MAGIC : SFX_BOW, npc.gridPos, 0.72f);
                                    NotifyCombatAudioActivity(0.65f);
                                } else {
                                    Color slashC = (npc.weaponTier >= 2) ? COLOR_DARK_CORE : (isCrit ? COLOR_GOLD : clsCol);
                                    SpawnCombatSlash(gs, npc.gridPos, enemy.gridPos, slashC, isCrit ? 24.0f : 19.0f);
                                    SpawnImpactSparks(gs, enemy.gridPos, slashC, isCrit ? 10 : 6, 1);
                                    PlayWorldSfx(SFX_SWORD, npc.gridPos, isCrit ? 0.90f : 0.72f);
                                    if (isCrit) TriggerCameraShake(2.4f);
                                    NotifyCombatAudioActivity(0.75f);
                                }
                                std::string lbl = std::string(GetAdventurerClassShortName(npc.advClass));
                                if (isCrit) lbl += TR(" 치명!", " CRIT!");
                                enemy.health -= dmg;
                                gs.floatTexts.push_back(FloatingText{ "-" + std::to_string((int)dmg) + " (" + lbl + ")", hw, 1.2f, clsCol });
                                enemy.hasTarget = true;
                                enemy.targetNpcId = npc.id;
                                enemy.roamTarget = npc.gridPos;

                                // Mage passive Arcane splash (50% dmg to up to 2 nearby monsters)
                                if (npc.advClass == ADV_MAGE) {
                                    Vector2 splashCenter = enemy.gridPos;
                                    int splashed = 0;
                                    for (int sm = (int)gs.monsters.size() - 1; sm >= 0 && splashed < 2; --sm) {
                                        if (sm == targetMonIdx) continue;
                                        if (GridDist(splashCenter.x, splashCenter.y,
                                                     gs.monsters[sm].gridPos.x, gs.monsters[sm].gridPos.y) <= 1.8f) {
                                            float spDmg = dmg * 0.50f;
                                            gs.monsters[sm].health -= spDmg;
                                            gs.floatTexts.push_back(FloatingText{
                                                "-" + std::to_string((int)spDmg) + TR(" 광역", " AoE"),
                                                GetIsometricPos(gs.monsters[sm].gridPos.x, gs.monsters[sm].gridPos.y),
                                                1.1f, clsCol
                                            });
                                            splashed++;
                                            if (gs.monsters[sm].health <= 0.0f) {
                                                if (sm < targetMonIdx) targetMonIdx--;
                                                HandleMonsterKilled(gs, sm, npc.id);
                                            }
                                        }
                                    }
                                }

                                if (targetMonIdx >= 0 && targetMonIdx < (int)gs.monsters.size() &&
                                    gs.monsters[targetMonIdx].health <= 0.0f) {
                                    HandleMonsterKilled(gs, targetMonIdx, npc.id);
                                }
                            }
                        }
                    }
                    continue;
                }

                // 2.5) Coordinated 4-Member Party Dungeon Raid Siege!
                if (myParty && myParty->mission == PARTY_RAID_DUNGEON) {
                    int dIdx = FindDungeonById(gs, myParty->targetDungeonId);
                    if (dIdx >= 0 && !gs.dungeons[dIdx].cleared) {
                        Dungeon& dng = gs.dungeons[dIdx];
                        float dist = GridDist(npc.gridPos.x, npc.gridPos.y, (float)dng.x, (float)dng.y);
                        float siegeRange = (npc.advClass == ADV_ARCHER || npc.advClass == ADV_MAGE) ? 3.5f : 1.2f;
                        if (dist > siegeRange) {
                            if (npc.path.empty() || (int)npc.path.back().x != dng.x || (int)npc.path.back().y != dng.y) {
                                npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), dng.x, dng.y, gs.grid);
                                npc.targetNodeIndex = 0;
                            }
                            MoveAlongPath(gs, npc, dt, timeScale, 1.45f);
                        } else {
                            npc.walkTimer += dt;
                            npc.forageTimer += dt * timeScale;
                            if (npc.forageTimer >= 1.0f) {
                                npc.forageTimer = (npc.namedTrait == 4) ? 0.12f : 0.0f;
                                float wDurMult = GetWeaponDurabilityMult(npc);
                                float sDmg = 11.0f + 3.0f * (npc.adventurerLevel - 1) +
                                             (npc.weaponTier * 7.0f + npc.enhanceLevel * 4.0f) * wDurMult;
                                if (npc.archetype == ARCH_INQUISITOR) sDmg *= 1.40f;
                                if (IsPartyGoldenSynergyActive(gs, npc)) sDmg *= 1.20f;
                                if (npc.namedTrait == 2) sDmg *= 1.25f;
                                if (dng.modifier == 1 && npc.namedTrait != 2) sDmg *= 0.75f;
                                dng.health -= sDmg;
                                ApplyEquipmentWear(gs, npc, 1.2f, 0.0f);
                                Vector2 dGrid = Vector2{ (float)dng.x, (float)dng.y };
                                int sKind = (npc.advClass == ADV_ARCHER) ? 1 : ((npc.advClass == ADV_MAGE || npc.advClass == ADV_CLERIC) ? 2 : 0);
                                TriggerNpcAttackAnim(npc, dGrid, sKind, 0.42f);
                                if (sKind == 0) SpawnCombatSlash(gs, npc.gridPos, dGrid, GetAdventurerClassColor(npc.advClass), 20.0f);
                                SpawnImpactSparks(gs, dGrid, COLOR_DARK_CORE, 7, 2);
                                Vector2 dw = GetIsometricPos((float)dng.x, (float)dng.y);
                                if (npc.advClass == ADV_MAGE || npc.advClass == ADV_WARRIOR) {
                                    SpawnWorldEffect(gs, Vector2{ (float)dng.x, (float)dng.y }, 1.6f, GetAdventurerClassColor(npc.advClass), 2, 0.45f);
                                }
                                gs.floatTexts.push_back(FloatingText{
                                    "-" + std::to_string((int)sDmg) + TR(" 공성", " Siege"),
                                    dw, 1.1f, COLOR_DARK_CORE
                                });
                                if (dng.health > 0.0f) {
                                    if (dng.phaseTriggered < 1 && dng.health <= dng.maxHealth * 0.66f) TriggerDungeonPhaseWave(gs, dng, 1);
                                    else if (dng.phaseTriggered < 2 && dng.health <= dng.maxHealth * 0.33f) TriggerDungeonPhaseWave(gs, dng, 2);
                                }
                                if (dng.health <= 0.0f) {
                                    dng.health = 0.0f;
                                    dng.cleared = true;
                                    TryEngraveNamedWeapon(gs, npc, 2);
                                    int bonus = cfg.combat.dungeons.clearBountyPerTier * dng.tier;
                                    int coreDrops = 2;
                                    if (dng.modifier == 4) { bonus = (int)roundf((float)bonus * 1.50f); coreDrops += 1; }
                                    // Split clear bounty cleanly (50% Town Crown Grant, 50% divided among party — no 2x minting!)
                                    int townHalf = bonus / 2;
                                    int partyPool = bonus - townHalf;
                                    gs.gold += townHalf;
                                    gs.econ.dailyTax += townHalf;
                                    gs.droppedItems.push_back(DroppedItem{ ITEM_DARK_CORE, Vector2{ (float)dng.x, (float)dng.y }, coreDrops, true });
                                    std::string clrMsg = (GetLanguage() == LANG_KO)
                                        ? (myParty->name + " 던전 정복: " + GetDungeonDisplayName(dng) + "! (영지 +" + std::to_string(townHalf) + "g · 파티 +" + std::to_string(partyPool) + "g)")
                                        : (myParty->name + " CLEARED " + dng.name + "! (Keep +" + std::to_string(townHalf) + "g · Party +" + std::to_string(partyPool) + "g)");
                                    ShowBanner(gs, clrMsg, COLOR_DARK_CORE, 4.5f);
                                    AddChronicleEntry(gs, 1, clrMsg, dng.x, dng.y);
                                    gs.dungeonsClearedTotal++;
                                    AddGuildReputation(gs, 40 * dng.tier);
                                    AdjustFactionRep(gs, FACTION_CROWN, 6);
                                    AdjustFactionRep(gs, FACTION_ADVENTURERS, 8);
                                    myParty->dungeonsCleared++;
                                    myParty->mission = PARTY_IDLE;
                                    myParty->targetDungeonId = -1;
                                    myParty->focusMonsterId = -1;
                                    int mCount = std::max(1, (int)myParty->memberIds.size());
                                    int perHero = partyPool / mCount;
                                    for (int mid : myParty->memberIds) {
                                        int mIdx2 = FindNpcById(gs, mid);
                                        if (mIdx2 >= 0) {
                                            NPC& mate = gs.npcs[mIdx2];
                                            mate.npcGold += (float)perHero;
                                            mate.adventurerExp += 65.0f;
                                            if (mate.adventurerExp >= 100.0f) {
                                                mate.adventurerLevel++;
                                                mate.adventurerExp -= 100.0f;
                                                TryPromoteAdventurerArchetype(gs, mate);
                                                TriggerNpcAttackAnim(mate, Vector2{ mate.gridPos.x + 1.0f, mate.gridPos.y + 1.0f }, 4, 0.90f);
                                                TriggerNpcEmote(mate, 7, 3.2f);
                                                SpawnLevelUpBurst(gs, mate.gridPos);
                                            }
                                        }
                                    }
                                    // Complete & pay out any party member's active QUEST_DUNGEON_CORE for this dungeon!
                                    for (auto& q : gs.quests) {
                                        if (!q.active || q.completed || q.type != QUEST_DUNGEON_CORE || q.targetDungeonId != dng.id) continue;
                                        int holderIdx = -1;
                                        for (int mid : myParty->memberIds) {
                                            int mIdx2 = FindNpcById(gs, mid);
                                            if (mIdx2 >= 0 && (gs.npcs[mIdx2].activeQuestId == q.id || q.assignedNpcId == mid)) {
                                                holderIdx = mIdx2;
                                                break;
                                            }
                                        }
                                        if (holderIdx >= 0) {
                                            gs.townDarkCore += 1;
                                            q.progress = q.targetCount;
                                            q.completed = true;
                                            q.active = false;
                                            NPC& holder = gs.npcs[holderIdx];
                                            int reward = q.rewardGold;
                                            if (holder.npcDebt > 0.0f) {
                                                int pay = (int)fminf((float)reward, holder.npcDebt);
                                                holder.npcDebt -= (float)pay;
                                                gs.gold += pay;
                                                gs.econ.dailyServiceIncome += pay;
                                                reward -= pay;
                                            }
                                            holder.npcGold += (float)reward;
                                            for (int mid : myParty->memberIds) {
                                                int mIdx2 = FindNpcById(gs, mid);
                                                if (mIdx2 >= 0 && gs.npcs[mIdx2].activeQuestId == q.id) gs.npcs[mIdx2].activeQuestId = -1;
                                            }
                                            myParty->questsCleared++;
                                            AddGuildReputation(gs, 20);
                                        }
                                    }
                                    EvaluateChallengeAndEnding(gs);
                                }
                            }
                        }
                        continue;
                    } else {
                        myParty->mission = PARTY_IDLE;
                        myParty->targetDungeonId = -1;
                    }
                }

                // 3) If on QUEST_DUNGEON_CORE, march to Dungeon and extract Dark Core
                if (myQuest && myQuest->type == QUEST_DUNGEON_CORE) {
                    int dIdx = FindDungeonById(gs, myQuest->targetDungeonId);
                    if (dIdx >= 0 && !gs.dungeons[dIdx].cleared) {
                        Dungeon& dng = gs.dungeons[dIdx];
                        float dist = GridDist(npc.gridPos.x, npc.gridPos.y, (float)dng.x, (float)dng.y);
                        if (dist > 1.0f) {
                            if (npc.path.empty() || (int)npc.path.back().x != dng.x || (int)npc.path.back().y != dng.y) {
                                npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), dng.x, dng.y, gs.grid);
                                npc.targetNodeIndex = 0;
                            }
                            MoveAlongPath(gs, npc, dt, timeScale, 1.4f);
                        } else {
                            npc.walkTimer += dt;
                            npc.questWorkTimer += dt * timeScale;
                            if (npc.questWorkTimer >= 4.0f) {
                                npc.questWorkTimer = 0.0f;
                                npc.inventory.darkCore += 1;
                                dng.health = fmaxf(20.0f, dng.health - 45.0f);
                                npc.path.clear();
                                gs.floatTexts.push_back(FloatingText{ TR("어둠의 핵 획득!", "Looted Dark Core!"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_DARK_CORE });
                            }
                        }
                        continue;
                    } else {
                        // Target dungeon already cleared: refund quest escrow to treasury instead of destroying it!
                        if (myQuest->rewardGold > 0) {
                            gs.gold += myQuest->rewardGold;
                            gs.econ.dailyQuestSpent = std::max(0, gs.econ.dailyQuestSpent - myQuest->rewardGold);
                        }
                        myQuest->completed = true;
                        myQuest->active = false;
                        npc.activeQuestId = -1;
                    }
                }

                // 4) Squad Formation Follow: stay grouped near Party Leader when marching outside town
                if (myParty && !isPartyLeader && leaderIdx >= 0) {
                    const NPC& leader = gs.npcs[leaderIdx];
                    if (!leader.isSleeping && !leader.headingToLodging && !leader.headingToTavern &&
                        !leader.headingToBlacksmith &&
                        GridDist(npc.gridPos.x, npc.gridPos.y, leader.gridPos.x, leader.gridPos.y) > 2.8f) {
                        int lx = ClampGridCoord((int)floor(leader.gridPos.x + 0.5f));
                        int ly = ClampGridCoord((int)floor(leader.gridPos.y + 0.5f));
                        if (npc.path.empty() || (int)npc.path.back().x != lx || (int)npc.path.back().y != ly) {
                            npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), lx, ly, gs.grid);
                            npc.targetNodeIndex = 0;
                        }
                        if (npc.targetNodeIndex < (int)npc.path.size()) {
                            MoveAlongPath(gs, npc, dt, timeScale, 1.45f);
                            continue;
                        }
                    }
                }
            }

            // Guard interception outside watchtower range
            if (npc.isGuard) {
                int victimIdx = -1;
                for (size_t k = 0; k < gs.npcs.size(); ++k) {
                    if (gs.npcs[k].isRunningAway && !gs.npcs[k].isGuard && !gs.npcs[k].isAdventurer) {
                        victimIdx = (int)k; break;
                    }
                }
                if (victimIdx != -1) {
                    int tMonIdx = -1; float bestD = 999.0f;
                    for (size_t m = 0; m < gs.monsters.size(); ++m) {
                        float d = GridDist(gs.npcs[victimIdx].gridPos.x, gs.npcs[victimIdx].gridPos.y,
                                        gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                        if (d < bestD) { bestD = d; tMonIdx = (int)m; }
                    }
                    if (tMonIdx != -1) {
                        Monster& threat = gs.monsters[tMonIdx];
                        const float WT_RANGE = cfg.combat.watchtower.range;
                        bool inRange = false;
                        for (int wy = 0; wy < GRID_SIZE && !inRange; ++wy)
                            for (int wx = 0; wx < GRID_SIZE && !inRange; ++wx)
                                if (gs.grid[wy][wx].type == WATCHTOWER && !gs.grid[wy][wx].isRuined &&
                                    GridDist(threat.gridPos.x, threat.gridPos.y, (float)wx, (float)wy) <= WT_RANGE)
                                    inRange = true;

                        if (!inRange) {
                            npc.isGuarding = false;
                            float dist = GridDist(npc.gridPos.x, npc.gridPos.y, threat.gridPos.x, threat.gridPos.y);
                            if (dist > 0.8f) {
                                int tx = (int)floor(threat.gridPos.x + 0.5f), ty = (int)floor(threat.gridPos.y + 0.5f);
                                if (npc.path.empty() || (int)npc.path.back().x != tx || (int)npc.path.back().y != ty) {
                                    npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), tx, ty, gs.grid);
                                    npc.targetNodeIndex = 0;
                                }
                                MoveAlongPath(gs, npc, dt, timeScale, 1.5f);
                            } else {
                                npc.walkTimer += dt;
                                npc.forageTimer += dt * timeScale;
                                if (npc.forageTimer >= 1.0f) {
                                    npc.forageTimer = 0.0f;
                                    float gDmg = 15.0f + npc.weaponTier * 6.0f;
                                    if (HasEdict(gs, EDICT_WAR_CONSCRIPTION)) gDmg *= 1.20f;
                                    if (gs.veteranDrillmasters > 0) gDmg *= (1.0f + 0.10f * (float)gs.veteranDrillmasters);
                                    if (gs.activeLegacyPerk == ENDING_IRON_CITADEL) gDmg *= 1.20f;
                                    if (IsTileUnderWard(gs, threat.gridPos.x, threat.gridPos.y, WARD_SANCTIFIED)) gDmg *= cfg.combat.ward.sanctifiedDmgMult;
                                    if (gs.factionRep[FACTION_CLERGY] >= 75) gDmg *= 1.15f;
                                    TriggerNpcAttackAnim(npc, threat.gridPos, 0, 0.42f);
                                    TriggerMonsterHitReaction(threat, npc.gridPos);
                                    SpawnCombatSlash(gs, npc.gridPos, threat.gridPos, COLOR_BORDER, 18.0f);
                                    SpawnImpactSparks(gs, threat.gridPos, COLOR_GOLD, 6, 1);
                                    PlayWorldSfx(SFX_SWORD, npc.gridPos, 0.72f);
                                    NotifyCombatAudioActivity(0.70f);
                                    threat.health -= gDmg;
                                    Vector2 hw = GetIsometricPos(threat.gridPos.x, threat.gridPos.y);
                                    gs.floatTexts.push_back(FloatingText{ "-" + std::to_string((int)gDmg) + " HP (Guard)", hw, 1.2f, COLOR_BORDER });
                                    threat.hasTarget = true;
                                    threat.targetNpcId = npc.id;
                                    threat.roamTarget = npc.gridPos;
                                    if (threat.health <= 0.0f) {
                                        HandleMonsterKilled(gs, tMonIdx, npc.id);
                                    }
                                }
                            }
                            continue;
                        }
                    }
                }
            }
        }

        // Runaway panic (non-guard, non-militia civilians)
        {
            int nearestMonIdx = -1; float nearestDist = 999.0f;
            for (size_t m = 0; m < gs.monsters.size(); ++m) {
                float d = GridDist(npc.gridPos.x, npc.gridPos.y, gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                if (d < nearestDist) { nearestDist = d; nearestMonIdx = (int)m; }
            }
            if (!npc.isGuard && !npc.isAdventurer && nearestMonIdx != -1 && nearestDist <= 3.5f) {
                ClearActions(npc);
                npc.isRunningAway = true;
                int sx = (int)floor(npc.gridPos.x + 0.5f), sy = (int)floor(npc.gridPos.y + 0.5f);
                std::vector<Vector2> ep = FindPathBFS(sx, sy, 20, 20, gs.grid);
                if (!ep.empty()) { npc.path = ep; npc.targetNodeIndex = 0; }
                else npc.gridPos.x += (npc.gridPos.x > 20) ? -dt * 2.5f : dt * 2.5f;
                npc.runawayTimer += dt;
                if (npc.runawayTimer >= 1.5f) {
                    npc.runawayTimer = 0.0f;
                    gs.floatTexts.push_back(FloatingText{ TR("도망!", "RUNAWAY!"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 1.2f, COLOR_HEALTH });
                }
                MoveAlongPath(gs, npc, dt, timeScale, (npc.personalTrait == PTRAIT_TIMID) ? 1.84f : 1.6f);
                continue;
            } else {
                npc.isRunningAway = false;
            }
        }

        // C. Eating schedule (hunger <= 35) with Meat vs Plant variety buffs
        if (!npc.isSleeping && npc.hunger <= 35.0f && !npc.headingToEat) {
            bool wantPlant = (npc.lastFoodType == 1 && npc.inventory.plant >= 10);
            if (!wantPlant && npc.inventory.meat >= 10) {
                npc.inventory.meat -= 10; npc.hunger = 100.0f;
                applyMealNutrition(npc, true);
                gs.floatTexts.push_back(FloatingText{ TR("휴대 고기 섭취!", "Ate Own Meat!"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_MOOD });
            } else if (npc.inventory.plant >= 10) {
                npc.inventory.plant -= 10; npc.hunger = 100.0f;
                applyMealNutrition(npc, false);
                gs.floatTexts.push_back(FloatingText{ TR("휴대 작물 섭취!", "Ate Own Plant!"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_MOOD });
            } else if ((gs.townMeat >= 10 || gs.townPlant >= 10) &&
                       (GetNpcAvailableGold(gs, npc) >= (float)GetEffectiveLocalFoodPrice(gs) || npc.hunger <= 25.0f)) {
                struct Cand { float d; int x; int y; };
                std::vector<Cand> huts;
                for (int y = 0; y < GRID_SIZE; ++y)
                    for (int x = 0; x < GRID_SIZE; ++x)
                        if (gs.grid[y][x].type == PEASANT_HUT && !gs.grid[y][x].isRuined) {
                            huts.push_back({ GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y), x, y });
                        }
                std::sort(huts.begin(), huts.end(), [](const Cand& a, const Cand& b) { return a.d < b.d; });
                for (const auto& c : huts) {
                    ClearActions(npc);
                    if (StartPathTo(npc, c.x, c.y, gs.grid)) {
                        npc.headingToEat = true; npc.eatTargetX = c.x; npc.eatTargetY = c.y;
                        break;
                    }
                }
            }
        }

        if (npc.headingToEat) {
            int localFoodP = GetEffectiveLocalFoodPrice(gs);
            if (gs.grid[npc.eatTargetY][npc.eatTargetX].type != PEASANT_HUT ||
                (gs.townMeat < 10 && gs.townPlant < 10) ||
                (GetNpcAvailableGold(gs, npc) < (float)localFoodP && npc.hunger > 25.0f)) {
                npc.headingToEat = false; npc.path.clear(); npc.isIdle = true;
            } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                MoveAlongPath(gs, npc, dt, timeScale);
            } else {
                bool paidCash = (GetNpcAvailableGold(gs, npc) >= (float)localFoodP);
                if (paidCash) {
                    AddNpcGold(gs, npc, -(float)localFoodP); gs.gold += localFoodP; gs.econ.dailyServiceIncome += localFoodP;
                } else {
                    AddNpcDebt(gs, npc, (float)localFoodP);
                }
                bool preferPlant = (npc.lastFoodType == 1 && gs.townPlant >= 10);
                bool eatMeat = (!preferPlant && gs.townMeat >= 10);
                std::string eaten = eatMeat ? "Meat" : "Plant";
                if (eatMeat) gs.townMeat -= 10;
                else gs.townPlant -= 10;
                applyMealNutrition(npc, eatMeat);
                npc.hunger = 100.0f; npc.headingToEat = false; npc.path.clear();
                npc.isIdle = true; npc.idleTimer = 1.5f; npc.walkTimer = 0.0f;
                gs.floatTexts.push_back(FloatingText{
                    paidCash ? ("Bought " + eaten + " (-" + std::to_string(localFoodP) + "g)") : TR("식량 외상 배급", "Food Ration (Debt)"),
                    GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_HUNGER
                });
            }
            continue;
        }

        // D. Warmth / Firewood schedule (warmth <= 35)
        if (!npc.isSleeping && npc.warmth <= 35.0f && !npc.headingToWarm) {
            int localWoodP = GetEffectiveLocalWoodPrice(gs);
            if (npc.inventory.firewood >= 5) {
                npc.inventory.firewood -= 5;
                npc.warmth = 100.0f;
                gs.floatTexts.push_back(FloatingText{ TR("땔감 소모! (체온 회복)", "Burned Firewood! (+100 Warmth)"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_FIREWOOD });
            } else if (gs.townFirewood >= 5 &&
                       (GetNpcAvailableGold(gs, npc) >= (float)localWoodP || npc.warmth <= 25.0f)) {
                struct Cand { float d; int x; int y; };
                std::vector<Cand> warmSites;
                for (int y = 0; y < GRID_SIZE; ++y)
                    for (int x = 0; x < GRID_SIZE; ++x)
                        if (!gs.grid[y][x].isRuined && (gs.grid[y][x].type == PEASANT_HUT || gs.grid[y][x].type == TOWN_SQUARE)) {
                            warmSites.push_back({ GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y), x, y });
                        }
                std::sort(warmSites.begin(), warmSites.end(), [](const Cand& a, const Cand& b) { return a.d < b.d; });
                for (const auto& c : warmSites) {
                    ClearActions(npc);
                    if (StartPathTo(npc, c.x, c.y, gs.grid)) {
                        npc.headingToWarm = true; npc.warmTargetX = c.x; npc.warmTargetY = c.y;
                        break;
                    }
                }
            }
        }

        if (npc.headingToWarm) {
            int localWoodP = GetEffectiveLocalWoodPrice(gs);
            BuildingType wt = gs.grid[npc.warmTargetY][npc.warmTargetX].type;
            if ((wt != PEASANT_HUT && wt != TOWN_SQUARE) || gs.townFirewood < 5 ||
                (GetNpcAvailableGold(gs, npc) < (float)localWoodP && npc.warmth > 25.0f)) {
                npc.headingToWarm = false; npc.path.clear(); npc.isIdle = true;
            } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                MoveAlongPath(gs, npc, dt, timeScale);
            } else {
                bool paidCash = (GetNpcAvailableGold(gs, npc) >= (float)localWoodP);
                if (paidCash) {
                    AddNpcGold(gs, npc, -(float)localWoodP); gs.gold += localWoodP; gs.econ.dailyServiceIncome += localWoodP;
                } else {
                    AddNpcDebt(gs, npc, (float)localWoodP);
                }
                gs.townFirewood -= 5;
                npc.warmth = 100.0f; npc.headingToWarm = false; npc.path.clear();
                npc.isIdle = true; npc.idleTimer = 1.0f; npc.walkTimer = 0.0f;
                std::string fMsg = paidCash ? (std::string(TR("땔감 구입 (-", "Bought Firewood (-")) + std::to_string(localWoodP) + "g)")
                                            : std::string(TR("땔감 외상 배급", "Wood Ration (Debt)"));
                gs.floatTexts.push_back(FloatingText{ fMsg, GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_FIREWOOD });
            }
            continue;
        }

        // E. Guard manning tower
        if (npc.isGuard && npc.isGuarding) {
            if (gs.grid[npc.guardTargetY][npc.guardTargetX].type != WATCHTOWER) {
                npc.isGuarding = false; npc.guardTargetX = -1; npc.guardTargetY = -1; npc.isIdle = true;
            } else {
                float dx = npc.guardTargetX - npc.gridPos.x, dy = npc.guardTargetY - npc.gridPos.y;
                float dist = sqrtf(dx * dx + dy * dy);
                if (dist > 0.1f) {
                    if (npc.targetNodeIndex < (int)npc.path.size()) MoveAlongPath(gs, npc, dt, timeScale);
                    else npc.gridPos = Vector2{ (float)npc.guardTargetX, (float)npc.guardTargetY };
                } else {
                    npc.walkTimer += dt; npc.isIdle = false;
                    if (npc.hunger <= 35.0f || npc.sleep <= 35.0f || npc.warmth <= 35.0f) {
                        npc.isGuarding = false; npc.guardTargetX = -1; npc.guardTargetY = -1;
                        npc.isIdle = true; npc.idleTimer = 1.0f; npc.walkTimer = 0.0f;
                    }
                }
            }
            continue;
        }

        // F. Regular Subroutines
        regular_subroutines:
        if (!npc.isSleeping && !npc.headingToEat && !npc.headingToWarm) {

            // Lodging
            if (npc.headingToLodging) {
                BuildingType bType = gs.grid[npc.lodgingTargetY][npc.lodgingTargetX].type;
                if (bType != PEASANT_HUT && bType != ADVENTURER_LODGING) {
                    npc.headingToLodging = false; npc.path.clear(); npc.isIdle = true;
                } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    SettleInnLodging(gs, npc, npc.lodgingTargetX, npc.lodgingTargetY);
                }
                continue;
            }

            // Living Tavern Social Dwell (Civilians & Adventurers socialize, boost mood & forge bonds!)
            if (npc.headingToTavern) {
                if (gs.grid[npc.tavernTargetY][npc.tavernTargetX].type != TAVERN) {
                    npc.headingToTavern = false; npc.tavernDwellTimer = 0.0f; npc.path.clear(); npc.isIdle = true;
                } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    if (npc.tavernDwellTimer <= 0.0f) {
                        int tFee = std::max(1, (int)roundf((float)ec.tavernFee * (HasEdict(gs, EDICT_FREE_PORT) ? 0.75f : 1.0f)));
                        // Strict gold conservation: only credit cash actually held by NPC/Family; remainder is debt
                        int availCash = (int)floorf(GetNpcAvailableGold(gs, npc));
                        int cashPaid = std::min(tFee, std::max(0, availCash));
                        if (cashPaid > 0) {
                            AddNpcGold(gs, npc, -(float)cashPaid);
                            // 25% Tavernkeeper dividend circulates to a local citizen family; 75% to Lord treasury!
                            DistributeServiceDividend(gs, cashPaid, 25);
                        }
                        if (cashPaid < tFee) {
                            AddNpcDebt(gs, npc, (float)(tFee - cashPaid));
                        }
                        if ((gs.pilgrimBoomDays > 0 || gs.marketRegime == MARKET_GUILD_FESTIVAL) && cashPaid > 0) {
                            int bonus = std::max(1, (int)roundf((float)cashPaid * (gs.pilgrimBoomDays > 0 ? 0.50f : 0.35f)));
                            gs.gold += bonus; gs.econ.dailyServiceIncome += bonus;
                        }
                        // Wealthy Adventurer buys Healing Tonic (25g -> +35 HP) & Wealthy Family buys a Round (+5g)!
                        if (npc.isAdventurer && npc.npcGold >= 90.0f && npc.health < GetAdventurerMaxHp(npc) * 0.88f) {
                            npc.npcGold -= 25.0f;
                            gs.gold += 25;
                            gs.econ.dailyServiceIncome += 25;
                            npc.health = fminf(GetAdventurerMaxHp(npc), npc.health + 35.0f);
                            gs.floatTexts.push_back(FloatingText{ TR("치유 영약 (-25g)", "Healing Tonic (-25g)"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.2f, COLOR_SURPLUS });
                        } else if (!npc.isAdventurer && GetNpcAvailableGold(gs, npc) >= 300.0f) {
                            AddNpcGold(gs, npc, -5.0f);
                            gs.gold += 5;
                            gs.econ.dailyServiceIncome += 5;
                            for (auto& pat : gs.npcs) {
                                if (GridDist(npc.gridPos.x, npc.gridPos.y, pat.gridPos.x, pat.gridPos.y) <= 4.0f) {
                                    pat.mood = fminf(100.0f, pat.mood + 8.0f);
                                }
                            }
                        }
                        if (gs.townPlant >= 5) gs.townPlant -= 5;
                        else if (gs.townMeat >= 5) gs.townMeat -= 5;
                        npc.hunger = 100.0f;
                        npc.sleep = fminf(100.0f, npc.sleep + 25.0f);
                        npc.warmth = fminf(100.0f, npc.warmth + 20.0f);
                        npc.mood = fminf(100.0f, npc.mood + 22.0f);
                        npc.stress = fmaxf(0.0f, npc.stress - 28.0f);
                        npc.tavernDwellTimer = 4.5f;
                        TriggerNpcAttackAnim(npc, Vector2{ npc.gridPos.x + 1.0f, npc.gridPos.y + 1.0f }, 4, 0.72f);
                        TriggerNpcEmote(npc, 1, 4.2f);
                        PlayWorldSfx(SFX_CHEER, npc.gridPos, 0.65f);
                        gs.floatTexts.push_back(FloatingText{ std::string(TR("주점 교류 (-", "Tavern Social (-")) + std::to_string(tFee) + "g)", GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_GOLD });
                    } else {
                        npc.tavernDwellTimer -= dt * timeScale;
                        if (npc.attackAnimTimer <= 0.0f && fmodf(npc.tavernDwellTimer, 1.9f) < dt * timeScale + 0.05f) {
                            TriggerNpcAttackAnim(npc, Vector2{ npc.gridPos.x + 1.0f, npc.gridPos.y + 1.0f }, 4, 0.65f);
                        }
                        if (npc.tavernDwellTimer <= 0.0f) {
                            // Bond with all other patrons currently socializing near the Tavern!
                            for (int pIdx = 0; pIdx < (int)gs.npcs.size(); ++pIdx) {
                                if (pIdx == i) continue;
                                if (GridDist(npc.gridPos.x, npc.gridPos.y, gs.npcs[pIdx].gridPos.x, gs.npcs[pIdx].gridPos.y) <= 2.5f) {
                                    ChangeOpinion(npc, gs.npcs[pIdx].name, 8);
                                    ChangeOpinion(gs.npcs[pIdx], npc.name, 8);
                                }
                            }
                            npc.tavernDwellTimer = 0.0f;
                            npc.headingToTavern = false; npc.path.clear(); npc.isIdle = true;
                            npc.idleTimer = 2.0f; npc.walkTimer = 0.0f;
                        }
                    }
                }
                continue;
            }

            // Blacksmith (Adventurer Gear Purchase & Enhancement)
            if (npc.headingToBlacksmith) {
                if (gs.grid[npc.smithTargetY][npc.smithTargetX].type != BLACKSMITH) {
                    npc.headingToBlacksmith = false; npc.path.clear(); npc.isIdle = true;
                } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    Vector2 sp = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
                    bool boughtSomething = false;
                    // M4-2: Priority 1 — Repair worn/broken gear at Blacksmith
                    if (ComputeNpcTotalRepairCost(npc) > 0 &&
                        ((npc.weaponTier >= 1 && npc.weaponDurability <= ec.repairTriggerThreshold) ||
                         (npc.armorTier >= 1 && npc.armorDurability <= ec.repairTriggerThreshold))) {
                        boughtSomething = RepairNpcEquipment(gs, i, false);
                    }
                    int smithFamId = gs.grid[npc.smithTargetY][npc.smithTargetX].assignedFamilyId;
                    if (!boughtSomething && npc.weaponTier < 2 && gs.townRareWeapons > 0 && npc.npcGold >= (float)ec.runicWeaponPrice) {
                        npc.npcGold -= (float)ec.runicWeaponPrice; gs.townRareWeapons--;
                        DistributeServiceDividend(gs, ec.runicWeaponPrice, 30, smithFamId);
                        npc.weaponTier = 2; npc.weaponDurability = 100.0f;
                        if (npc.namedTrait == 0) npc.weaponKills = 0;
                        boughtSomething = true;
                        gs.floatTexts.push_back(FloatingText{ std::string(TR("룬 블레이드 구매! (-", "Bought Runic Blade! (-")) + std::to_string(ec.runicWeaponPrice) + "g)", sp, 2.5f, COLOR_DARK_CORE });
                    } else if (!boughtSomething && npc.weaponTier < 1 && gs.townWeapons > 0 && npc.npcGold >= (float)ec.ironWeaponPrice) {
                        npc.npcGold -= (float)ec.ironWeaponPrice; gs.townWeapons--;
                        DistributeServiceDividend(gs, ec.ironWeaponPrice, 30, smithFamId);
                        npc.weaponTier = 1; npc.weaponDurability = 100.0f;
                        if (npc.namedTrait == 0) npc.weaponKills = 0;
                        boughtSomething = true;
                        gs.floatTexts.push_back(FloatingText{ std::string(TR("철제 무기 구매! (-", "Bought Iron Weapon! (-")) + std::to_string(ec.ironWeaponPrice) + "g)", sp, 2.5f, COLOR_GOLD });
                    }
                    if (npc.armorTier < 2 && gs.townRunicArmor > 0 && npc.npcGold >= (float)ec.runicArmorPrice) {
                        npc.npcGold -= (float)ec.runicArmorPrice; gs.townRunicArmor--;
                        DistributeServiceDividend(gs, ec.runicArmorPrice, 30, smithFamId);
                        npc.armorTier = 2; npc.armorDurability = 100.0f;
                        boughtSomething = true;
                        gs.floatTexts.push_back(FloatingText{ std::string(TR("룬 갑옷 구매! (-", "Bought Runic Armor! (-")) + std::to_string(ec.runicArmorPrice) + "g)", sp, 2.5f, COLOR_DARK_CORE });
                    } else if (npc.armorTier < 1 && gs.townIronArmor > 0 && npc.npcGold >= (float)ec.ironArmorPrice) {
                        npc.npcGold -= (float)ec.ironArmorPrice; gs.townIronArmor--;
                        DistributeServiceDividend(gs, ec.ironArmorPrice, 30, smithFamId);
                        npc.armorTier = 1; npc.armorDurability = 100.0f;
                        boughtSomething = true;
                        gs.floatTexts.push_back(FloatingText{ std::string(TR("철제 갑옷 구매! (-", "Bought Iron Armor! (-")) + std::to_string(ec.ironArmorPrice) + "g)", sp, 2.5f, COLOR_WARMTH });
                    }
                    if (!boughtSomething && npc.weaponTier >= 1 && npc.enchantType == 0) {
                        boughtSomething = EnchantNpcWeapon(gs, i);
                    }
                    if (!boughtSomething && npc.weaponTier >= 1 && npc.enhanceLevel < 5) {
                        int enhCost = ec.enhanceBaseCost + npc.enhanceLevel * ec.enhanceStepCost;
                        if (npc.npcGold >= (float)enhCost) {
                            npc.npcGold -= (float)enhCost;
                            DistributeServiceDividend(gs, enhCost, 30, smithFamId);
                            if (gs.townFirewood >= 3) gs.townFirewood -= 3; // Forge tempering coal/wood sink
                            int chance = ec.enhanceBaseChance - npc.enhanceLevel * ec.enhanceStepPenalty;
                            if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SMITH) chance += 5;
                            if (GetRandomValue(1, 100) <= chance) {
                                npc.enhanceLevel++;
                                TriggerNpcAttackAnim(npc, Vector2{ npc.gridPos.x + 1.0f, npc.gridPos.y + 1.0f }, 4, 0.80f);
                                TriggerNpcEmote(npc, 7, 2.5f);
                                SpawnLevelUpBurst(gs, npc.gridPos);
                                gs.floatTexts.push_back(FloatingText{ std::string(TR("강화 성공 +", "Enhanced +")) + std::to_string(npc.enhanceLevel) + "!", sp, 2.5f, COLOR_GOLD });
                                if (npc.enhanceLevel >= 5) {
                                    TryEngraveNamedWeapon(gs, npc, 4);
                                }
                            } else {
                                gs.floatTexts.push_back(FloatingText{ std::string(TR("강화 실패 (-", "Enhance Failed (-")) + std::to_string(enhCost) + "g)", sp, 2.0f, COLOR_HEALTH });
                            }
                        }
                    }
                    if (boughtSomething) {
                        TriggerNpcEmote(npc, 5, 2.2f);
                        PlayWorldSfx(SFX_GOLD, npc.gridPos, 0.70f);
                    }
                    npc.headingToBlacksmith = false; npc.path.clear(); npc.isIdle = true;
                    npc.idleTimer = 1.5f; npc.walkTimer = 0.0f;
                }
                continue;
            }

            // Foraging
            if (npc.isForaging) {
                if (gs.grid[npc.forageTargetY][npc.forageTargetX].type != FOREST) {
                    npc.isForaging = false; npc.path.clear(); npc.isIdle = true;
                } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    npc.walkTimer += dt; npc.forageTimer += dt * timeScale;
                    if (npc.attackAnimTimer <= 0.0f && fmodf(npc.forageTimer, 1.0f) < dt * timeScale + 0.05f) {
                        TriggerNpcAttackAnim(npc, Vector2{ (float)npc.forageTargetX, (float)npc.forageTargetY }, 3, 0.42f);
                        SpawnWorkParticles(gs, npc.gridPos, 2);
                    }
                    if (npc.forageTimer >= 3.0f) {
                        npc.isForaging = false;
                        std::string name;
                        int r = GetRandomValue(0, 2);
                        if (r == 0) { npc.inventory.meat += 10; name = "+10 Meat"; }
                        else if (r == 1) { npc.inventory.plant += 10; name = "+10 Plant"; }
                        else { npc.inventory.firewood += 5; name = "+5 Firewood"; }
                        npc.isIdle = true; npc.idleTimer = 1.0f; npc.walkTimer = 0.0f;
                        gs.floatTexts.push_back(FloatingText{ "Foraged: " + name, GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_MOOD });
                    }
                }
                continue;
            }

            // Pick up dropped item
            if (npc.headingToPickItem) {
                bool exists = false;
                for (const auto& di : gs.droppedItems)
                    if (di.active && (int)di.gridPos.x == npc.itemTargetX && (int)di.gridPos.y == npc.itemTargetY && (int)di.type == npc.itemTargetType)
                        { exists = true; break; }
                if (!exists) { npc.headingToPickItem = false; npc.path.clear(); npc.isIdle = true; }
                else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    std::string lbl = "Item";
                    for (auto& di : gs.droppedItems) {
                        if (di.active && (int)di.gridPos.x == npc.itemTargetX && (int)di.gridPos.y == npc.itemTargetY && (int)di.type == npc.itemTargetType) {
                            if (di.type == ITEM_MEAT) { npc.inventory.meat += di.count; lbl = "+" + std::to_string(di.count) + " Meat"; di.count = 0; di.active = false; }
                            else if (di.type == ITEM_FIREWOOD) { npc.inventory.firewood += di.count; lbl = "+" + std::to_string(di.count) + " Wood"; di.count = 0; di.active = false; }
                            else {
                                di.count--;
                                if (di.type == ITEM_SLIMEBALL) { npc.inventory.slimeball++; lbl = "Slimeball"; }
                                else if (di.type == ITEM_BONE) { npc.inventory.bone++; lbl = "Bone"; }
                                else if (di.type == ITEM_LEATHER) { npc.inventory.leather++; lbl = "Leather"; }
                                else if (di.type == ITEM_DARK_CORE) { npc.inventory.darkCore++; lbl = "Dark Core"; }
                                if (di.count <= 0) di.active = false;
                            }
                            break;
                        }
                    }
                    npc.headingToPickItem = false; npc.path.clear(); npc.isIdle = true;
                    npc.idleTimer = 1.0f; npc.walkTimer = 0.0f;
                    gs.floatTexts.push_back(FloatingText{ "Looted: " + lbl, GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_MOOD });
                }
                continue;
            }

            // Plaza trade execution
            if (npc.headingToTrade) {
                if (gs.grid[npc.tradeTargetY][npc.tradeTargetX].type != TOWN_SQUARE) {
                    npc.headingToTrade = false; npc.path.clear(); npc.isIdle = true;
                } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    Vector2 tp = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
                    int dynTarget  = std::max(20, (int)gs.npcs.size() * 8);
                    int pMeatBuy   = GetEffectiveMarketPrice(gs, ec.marketMeatBuy, gs.townMeat, dynTarget, true, false, true);
                    int pMeatSell  = GetEffectiveMarketPrice(gs, ec.marketMeatSell, gs.townMeat, dynTarget, true, false, false);
                    int pPlantBuy  = GetEffectiveMarketPrice(gs, ec.marketPlantBuy, gs.townPlant, dynTarget, true, false, true);
                    int pPlantSell = GetEffectiveMarketPrice(gs, ec.marketPlantSell, gs.townPlant, dynTarget, true, false, false);
                    int pWoodBuy   = GetEffectiveMarketPrice(gs, ec.marketWoodBuy, gs.townFirewood, dynTarget, false, true, true);
                    int pWoodSell  = GetEffectiveMarketPrice(gs, ec.marketWoodSell, gs.townFirewood, dynTarget, false, true, false);
                    int pSlimeBuy  = GetEffectiveMarketPrice(gs, ec.marketSlimeBuy, gs.townSlimeball, 8, false, false, true);
                    int pBoneBuy   = GetEffectiveMarketPrice(gs, ec.marketBoneBuy, gs.townBone, 8, false, false, true);
                    int pLeatherBuy= GetEffectiveMarketPrice(gs, ec.marketLeatherBuy, gs.townLeather, 8, false, false, true);
                    int pCoreBuy   = GetEffectiveMarketPrice(gs, ec.marketDarkCoreBuy, gs.townDarkCore, 4, false, false, true);
                    bool traded = false;

                    if (npc.tradeType == 0 && gs.marketBuyMeatLimit > 0 && gs.gold >= pMeatBuy && npc.inventory.meat >= 10) {
                        AddNpcGold(gs, npc, (float)pMeatBuy); gs.gold -= pMeatBuy; gs.townMeat += 10; npc.inventory.meat -= 10; gs.marketBuyMeatLimit--; gs.econ.dailyMarketNet -= pMeatBuy;
                        gs.floatTexts.push_back(FloatingText{ "Sold Meat (+" + std::to_string(pMeatBuy) + "g)", tp, 2.f, COLOR_GOLD });
                        traded = true;
                    } else if (npc.tradeType == 1 && gs.marketSellMeatLimit > 0 && gs.townMeat >= 10 && GetNpcAvailableGold(gs, npc) >= (float)pMeatSell) {
                        AddNpcGold(gs, npc, -(float)pMeatSell); gs.gold += pMeatSell; gs.townMeat -= 10; npc.inventory.meat += 10; gs.marketSellMeatLimit--; gs.econ.dailyMarketNet += pMeatSell;
                        gs.floatTexts.push_back(FloatingText{ "Bought Meat (-" + std::to_string(pMeatSell) + "g)", tp, 2.f, COLOR_HUNGER });
                        traded = true;
                    } else if (npc.tradeType == 2 && gs.marketBuyPlantLimit > 0 && gs.gold >= pPlantBuy && npc.inventory.plant >= 10) {
                        AddNpcGold(gs, npc, (float)pPlantBuy); gs.gold -= pPlantBuy; gs.townPlant += 10; npc.inventory.plant -= 10; gs.marketBuyPlantLimit--; gs.econ.dailyMarketNet -= pPlantBuy;
                        gs.floatTexts.push_back(FloatingText{ "Sold Plant (+" + std::to_string(pPlantBuy) + "g)", tp, 2.f, COLOR_GOLD });
                        traded = true;
                    } else if (npc.tradeType == 3 && gs.marketSellPlantLimit > 0 && gs.townPlant >= 10 && GetNpcAvailableGold(gs, npc) >= (float)pPlantSell) {
                        AddNpcGold(gs, npc, -(float)pPlantSell); gs.gold += pPlantSell; gs.townPlant -= 10; npc.inventory.plant += 10; gs.marketSellPlantLimit--; gs.econ.dailyMarketNet += pPlantSell;
                        gs.floatTexts.push_back(FloatingText{ "Bought Plant (-" + std::to_string(pPlantSell) + "g)", tp, 2.f, COLOR_HUNGER });
                        traded = true;
                    } else if (npc.tradeType == 4 && gs.marketBuySlimeballLimit > 0 && gs.gold >= pSlimeBuy && npc.inventory.slimeball > 0) {
                        AddNpcGold(gs, npc, (float)pSlimeBuy); gs.gold -= pSlimeBuy; npc.inventory.slimeball--; gs.townSlimeball++; gs.marketBuySlimeballLimit--; gs.econ.dailyMarketNet -= pSlimeBuy;
                        gs.floatTexts.push_back(FloatingText{ "Sold Slimeball (+" + std::to_string(pSlimeBuy) + "g)", tp, 2.f, COLOR_GOLD });
                        traded = true;
                    } else if (npc.tradeType == 5 && gs.marketBuyBoneLimit > 0 && gs.gold >= pBoneBuy && npc.inventory.bone > 0) {
                        AddNpcGold(gs, npc, (float)pBoneBuy); gs.gold -= pBoneBuy; npc.inventory.bone--; gs.townBone++; gs.marketBuyBoneLimit--; gs.econ.dailyMarketNet -= pBoneBuy;
                        gs.floatTexts.push_back(FloatingText{ "Sold Bone (+" + std::to_string(pBoneBuy) + "g)", tp, 2.f, COLOR_GOLD });
                        traded = true;
                    } else if (npc.tradeType == 6 && gs.marketBuyLeatherLimit > 0 && gs.gold >= pLeatherBuy && npc.inventory.leather > 0) {
                        AddNpcGold(gs, npc, (float)pLeatherBuy); gs.gold -= pLeatherBuy; npc.inventory.leather--; gs.townLeather++; gs.marketBuyLeatherLimit--; gs.econ.dailyMarketNet -= pLeatherBuy;
                        gs.floatTexts.push_back(FloatingText{ "Sold Leather (+" + std::to_string(pLeatherBuy) + "g)", tp, 2.f, COLOR_GOLD });
                        traded = true;
                    } else if (npc.tradeType == 7 && gs.marketBuyFirewoodLimit > 0 && gs.gold >= pWoodBuy && npc.inventory.firewood >= 5) {
                        AddNpcGold(gs, npc, (float)pWoodBuy); gs.gold -= pWoodBuy; npc.inventory.firewood -= 5; gs.townFirewood += 5; gs.marketBuyFirewoodLimit--; gs.econ.dailyMarketNet -= pWoodBuy;
                        gs.floatTexts.push_back(FloatingText{ "Sold Wood (+" + std::to_string(pWoodBuy) + "g)", tp, 2.f, COLOR_FIREWOOD });
                        traded = true;
                    } else if (npc.tradeType == 8 && gs.marketSellFirewoodLimit > 0 && gs.townFirewood >= 5 && GetNpcAvailableGold(gs, npc) >= (float)pWoodSell) {
                        AddNpcGold(gs, npc, -(float)pWoodSell); gs.gold += pWoodSell; gs.townFirewood -= 5; npc.inventory.firewood += 5; gs.marketSellFirewoodLimit--; gs.econ.dailyMarketNet += pWoodSell;
                        gs.floatTexts.push_back(FloatingText{ "Bought Wood (-" + std::to_string(pWoodSell) + "g)", tp, 2.f, COLOR_FIREWOOD });
                        traded = true;
                    } else if (npc.tradeType == 9 && gs.marketBuyDarkCoreLimit > 0 && gs.gold >= pCoreBuy && npc.inventory.darkCore > 0) {
                        AddNpcGold(gs, npc, (float)pCoreBuy); gs.gold -= pCoreBuy; npc.inventory.darkCore--; gs.townDarkCore++; gs.marketBuyDarkCoreLimit--; gs.econ.dailyMarketNet -= pCoreBuy;
                        gs.floatTexts.push_back(FloatingText{ "Sold Dark Core (+" + std::to_string(pCoreBuy) + "g)", tp, 2.f, COLOR_DARK_CORE });
                        traded = true;
                    }
                    if (traded) {
                        TriggerNpcEmote(npc, 5, 2.0f);
                        PlayWorldSfx(SFX_GOLD, npc.gridPos, 0.55f);
                    }
                    npc.headingToTrade = false; npc.path.clear(); npc.isIdle = true; npc.idleTimer = 1.0f; npc.walkTimer = 0.0f;
                }
                continue;
            }

            // M6-2: Infirmary Treatment Subroutine (cures illness, wounds & relieves stress)
            if (npc.headingToInfirmary) {
                if (npc.infirmaryTargetX < 0 || npc.infirmaryTargetX >= GRID_SIZE ||
                    npc.infirmaryTargetY < 0 || npc.infirmaryTargetY >= GRID_SIZE ||
                    gs.grid[npc.infirmaryTargetY][npc.infirmaryTargetX].type != INFIRMARY ||
                    gs.grid[npc.infirmaryTargetY][npc.infirmaryTargetX].isRuined) {
                    npc.headingToInfirmary = false;
                    npc.infirmaryTreatTimer = 0.0f;
                    npc.path.clear();
                    npc.isIdle = true;
                } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    float treatSpd = (npc.personalTrait == PTRAIT_BOOKWORM) ? 1.25f : 1.0f;
                    npc.infirmaryTreatTimer += dt * timeScale * treatSpd;
                    npc.health = fminf(GetAdventurerMaxHp(npc), npc.health + 12.0f * dt * timeScale);
                    if (npc.infirmaryTreatTimer >= 3.2f) {
                        int healFee = HasEdict(gs, EDICT_POOR_RELIEF) ? 0 : sc.infirmaryHealFee;
                        if (healFee > 0) {
                            int cash = std::min(healFee, std::max(0, (int)floorf(GetNpcAvailableGold(gs, npc))));
                            if (cash > 0) {
                                AddNpcGold(gs, npc, -(float)cash);
                                DistributeServiceDividend(gs, cash, 25);
                            }
                        }
                        if (gs.townPlant >= 1) gs.townPlant -= 1; // Herbal poultice
                        CureNpcIllness(gs, npc, true);
                        npc.headingToInfirmary = false;
                        npc.infirmaryTreatTimer = 0.0f;
                        npc.path.clear();
                        npc.isIdle = true;
                        npc.idleTimer = 1.5f;
                        npc.walkTimer = 0.0f;
                    }
                }
                continue;
            }

            // Idle decision tree
            if (npc.isIdle) {
                if (isSleepHour) {
                    npc.idleTimer = 1.0f;
                    goto next_npc;
                }
                npc.idleTimer -= dt * timeScale;
                if (npc.idleTimer <= 0.0f) {

                    // M6-2 Priority 0: Seek Infirmary if sick or badly injured (<65% HP)
                    if (!npc.isMilitia && !npc.isLord &&
                        (npc.illness != ILLNESS_NONE || npc.health < GetAdventurerMaxHp(npc) * 0.65f)) {
                        int ix = -1, iy = -1;
                        float bestId = 9999.0f;
                        for (int y = 0; y < GRID_SIZE; ++y) {
                            for (int x = 0; x < GRID_SIZE; ++x) {
                                if (!gs.grid[y][x].isRuined && gs.grid[y][x].type == INFIRMARY &&
                                    CountInfirmaryPatients(gs, x, y) < 4) {
                                    float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y);
                                    if (d < bestId) { bestId = d; ix = x; iy = y; }
                                }
                            }
                        }
                        if (ix != -1 && StartPathTo(npc, ix, iy, gs.grid)) {
                            npc.headingToInfirmary = true;
                            npc.infirmaryTargetX = ix;
                            npc.infirmaryTargetY = iy;
                            npc.infirmaryTreatTimer = 0.0f;
                            npc.isIdle = false;
                            continue;
                        }
                    }

                    // 0-1. Adventurer AI
                    if (npc.isAdventurer) {
                        if ((npc.hunger <= 45.0f || npc.sleep <= 45.0f || npc.warmth <= 45.0f) && GetNpcAvailableGold(gs, npc) >= (float)ec.tavernFee && tavernsCount > 0) {
                            int bx = -1, by = -1; float bd = 9999.f;
                            for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x)
                                if (gs.grid[y][x].type == TAVERN && !gs.grid[y][x].isRuined) { float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y); if (d < bd) { bd = d; bx = x; by = y; } }
                            if (bx != -1) {
                                if (StartPathTo(npc, bx, by, gs.grid)) { npc.headingToTavern = true; npc.tavernTargetX = bx; npc.tavernTargetY = by; npc.isIdle = false; continue; }
                            }
                        }
                        if (npc.sleep <= 30.0f && lodgingsCount > 0) {
                            int bx = -1, by = -1; float bd = 9999.f;
                            for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x)
                                if (gs.grid[y][x].type == ADVENTURER_LODGING && !gs.grid[y][x].isRuined) { float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y); if (d < bd) { bd = d; bx = x; by = y; } }
                            if (bx != -1) {
                                if (StartPathTo(npc, bx, by, gs.grid)) { npc.headingToLodging = true; npc.lodgingTargetX = bx; npc.lodgingTargetY = by; npc.isIdle = false; continue; }
                            }
                        }
                        // Visit Blacksmith for Repair, Weapon/Armor Purchase, Loot Enchanting, or Enhancement
                        if (blacksmithsCount > 0) {
                            bool hasLootForEnchant = (gs.townDarkCore >= 1 || gs.townBone >= 3 || gs.townLeather >= 3 || gs.townSlimeball >= 3);
                            int repCost = ComputeNpcTotalRepairCost(npc);
                            bool brokenGear = (npc.weaponTier >= 1 && npc.weaponDurability <= 0.0f) ||
                                              (npc.armorTier >= 1 && npc.armorDurability <= 0.0f);
                            bool wantsRepair = (repCost > 0) &&
                                               ((npc.weaponTier >= 1 && npc.weaponDurability <= ec.repairTriggerThreshold) ||
                                                (npc.armorTier >= 1 && npc.armorDurability <= ec.repairTriggerThreshold)) &&
                                               (brokenGear || npc.npcGold >= (float)repCost);
                            bool wantsGear = wantsRepair ||
                                             (npc.weaponTier < 2 && gs.townRareWeapons > 0 && npc.npcGold >= (float)ec.runicWeaponPrice) ||
                                             (npc.weaponTier < 1 && gs.townWeapons > 0 && npc.npcGold >= (float)ec.ironWeaponPrice) ||
                                             (npc.armorTier < 2 && gs.townRunicArmor > 0 && npc.npcGold >= (float)ec.runicArmorPrice) ||
                                             (npc.armorTier < 1 && gs.townIronArmor > 0 && npc.npcGold >= (float)ec.ironArmorPrice) ||
                                             (npc.weaponTier >= 1 && npc.enchantType == 0 && hasLootForEnchant && npc.npcGold >= (float)GetEffectiveEnchantCost(gs)) ||
                                             (npc.weaponTier >= 1 && npc.enhanceLevel < 5 && npc.npcGold >= (float)(ec.enhanceBaseCost + npc.enhanceLevel * ec.enhanceStepCost));
                            if (wantsGear) {
                                int bx = -1, by = -1; float bd = 9999.f;
                                for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x)
                                    if (gs.grid[y][x].type == BLACKSMITH && !gs.grid[y][x].isRuined) { float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y); if (d < bd) { bd = d; bx = x; by = y; } }
                                if (bx != -1) {
                                    if (StartPathTo(npc, bx, by, gs.grid)) { npc.headingToBlacksmith = true; npc.smithTargetX = bx; npc.smithTargetY = by; npc.isIdle = false; continue; }
                                }
                            }
                        }
                        // Claim highest-bounty open Guild Quest (Bounty Auction priority)
                        if (npc.activeQuestId == -1) {
                            int bestQi = -1;
                            int bestReward = -1;
                            for (size_t qi = 0; qi < gs.quests.size(); ++qi) {
                                const auto& q = gs.quests[qi];
                                if (q.active && !q.completed && q.assignedNpcId == -1 && q.rewardGold > bestReward) {
                                    bestReward = q.rewardGold;
                                    bestQi = (int)qi;
                                }
                            }
                            if (bestQi >= 0) {
                                gs.quests[bestQi].assignedNpcId = npc.id;
                                npc.activeQuestId = gs.quests[bestQi].id;
                                if (npc.partyId > 0) {
                                    SyncPartyQuestToMembers(gs, npc.partyId, gs.quests[bestQi].id, gs.quests[bestQi].targetDungeonId);
                                }
                                gs.floatTexts.push_back(FloatingText{ TR("퀘스트 수락!", "Accepted Quest!"), GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_GOLD });
                            }
                        }
                    }

                    // 0. Guard -> watchtower
                    if (npc.isGuard) {
                        int bx = -1, by = -1; float bd = 999.f;
                        for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x)
                            if (gs.grid[y][x].type == WATCHTOWER) {
                                bool already = false;
                                for (const auto& o : gs.npcs) if (o.isGuard && o.isGuarding && o.guardTargetX == x && o.guardTargetY == y) { already = true; break; }
                                if (!already) { float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y); if (d < bd) { bd = d; bx = x; by = y; } }
                            }
                        if (bx != -1 && npc.hunger > 40.f && npc.sleep > 40.f && npc.warmth > 40.f) {
                            if (StartPathTo(npc, bx, by, gs.grid)) { npc.isGuarding = true; npc.guardTargetX = bx; npc.guardTargetY = by; npc.isIdle = false; continue; }
                        }
                        npc.idleTimer = 3.0f; continue;
                    }

                    // 0.5. M6-1 Child AI: Children (0..8d) do not work, trade, or forage; they play near Home or Town Square!
                    if (!npc.isAdventurer && !npc.isGuard && !npc.isLord && npc.ageStage == AGE_CHILD) {
                        int tx = (npc.homeX >= 0 && GetRandomValue(0, 1) == 0) ? npc.homeX : 20;
                        int ty = (npc.homeY >= 0 && tx == npc.homeX) ? npc.homeY : 20;
                        if (tx == 20 && ty == 20) {
                            tx = ClampGridCoord(20 + GetRandomValue(-1, 1));
                            ty = ClampGridCoord(20 + GetRandomValue(-1, 1));
                        }
                        if (StartPathTo(npc, tx, ty, gs.grid)) {
                            npc.isIdle = false;
                        } else {
                            npc.idleTimer = (float)GetRandomValue(20, 40) / 10.f;
                        }
                        goto next_npc;
                    }

                    // 1. Pick nearby drops (civilians stay within safe territory)
                    {
                        int bx = -1, by = -1, bt = -1; float bd = 999.f;
                        for (const auto& di : gs.droppedItems) if (di.active) {
                            if (!npc.isAdventurer && !npc.isGuard &&
                                !IsWithinSafeTerritory((int)di.gridPos.x, (int)di.gridPos.y, gs.territoryLevel)) {
                                continue;
                            }
                            float d = GridDist(npc.gridPos.x, npc.gridPos.y, di.gridPos.x, di.gridPos.y);
                            if (d < bd) { bd = d; bx = (int)di.gridPos.x; by = (int)di.gridPos.y; bt = (int)di.type; }
                        }
                        if (bx != -1 && bd < 12.f) {
                            if (StartPathTo(npc, bx, by, gs.grid)) { npc.headingToPickItem = true; npc.itemTargetX = bx; npc.itemTargetY = by; npc.itemTargetType = bt; npc.isIdle = false; continue; }
                        }
                    }

                    // 2. Workplace Labor (Farmland, Woodcutter, Blacksmith) with Family Priority & Winter Freeze
                    if (!npc.isGuard && !npc.isAdventurer) {
                        // Civilians with low mood OR wealthy families visit the Tavern to socialize & spend!
                        float availG = GetNpcAvailableGold(gs, npc);
                        bool wantTavern = (npc.mood < 72.0f) || (availG >= 220.0f && npc.mood < 86.0f);
                        if (tavernsCount > 0 && wantTavern && availG >= (float)ec.tavernFee && GetRandomValue(1, 100) <= 35) {
                            int bx = -1, by = -1; float bd = 9999.f;
                            for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x)
                                if (gs.grid[y][x].type == TAVERN && !gs.grid[y][x].isRuined) { float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y); if (d < bd) { bd = d; bx = x; by = y; } }
                            if (bx != -1) {
                                if (StartPathTo(npc, bx, by, gs.grid)) { npc.headingToTavern = true; npc.tavernTargetX = bx; npc.tavernTargetY = by; npc.isIdle = false; goto next_npc; }
                            }
                        }

                        bool wealthyAdvWantsRunic = false;
                        for (const auto& advCheck : gs.npcs) {
                            if (advCheck.isAdventurer && advCheck.npcGold >= 150.0f &&
                                (advCheck.weaponTier < 2 || advCheck.armorTier < 2)) {
                                wealthyAdvWantsRunic = true;
                                break;
                            }
                        }

                        struct WorkCand { float score; int x; int y; int wtype; };
                        std::vector<WorkCand> workCands;

                        for (int y = 0; y < GRID_SIZE; ++y) {
                            for (int x = 0; x < GRID_SIZE; ++x) {
                                const Building& b = gs.grid[y][x];
                                if (b.isRuined) continue;
                                int wtype = 0;
                                if (b.type == FARMLAND && (b.farmState == 0 || b.farmState == 2)) {
                                    // Winter Freeze: cannot sow in Winter unless heated by Thermal Ward (ripe crops still harvestable!)
                                    if (b.farmState == 0 && gs.currentSeason == WINTER && !IsTileUnderWard(gs, (float)x, (float)y, WARD_THERMAL)) continue;
                                    wtype = 1;
                                } else if (b.type == WOODCUTTER && gs.townFirewood < 400) wtype = 2;
                                else if (b.type == BLACKSMITH) {
                                    bool autoRunicWpn = (b.autoCraftIron && wealthyAdvWantsRunic && gs.townRareWeapons < 2 && gs.townDarkCore >= 2);
                                    bool autoRunicArm = (b.autoCraftIron && wealthyAdvWantsRunic && gs.townRunicArmor < 2 && gs.townDarkCore >= 2);
                                    bool canRunic = ((b.craftQueueRunic > 0 || autoRunicWpn) && gs.townFirewood >= sc.craftWoodCost &&
                                                     (gs.townDarkCore >= 1 || (gs.townSlimeball >= 2 && gs.townBone >= 2 && gs.townLeather >= 2)));
                                    bool canIron = ((b.craftQueueIron > 0 || (b.autoCraftIron && gs.townWeapons < sc.autoCraftWeaponCap)) && gs.townFirewood >= sc.craftWoodCost);
                                    bool canRunicArmor = ((b.craftQueueRunicArmor > 0 || autoRunicArm) && gs.townFirewood >= sc.craftWoodCost &&
                                                          (gs.townDarkCore >= 1 || (gs.townLeather >= 2 && gs.townBone >= 2)));
                                    bool canIronArmor = ((b.craftQueueIronArmor > 0 || (b.autoCraftIron && gs.townWeapons >= 2 && gs.townIronArmor < 4)) &&
                                                         gs.townFirewood >= sc.craftWoodCost + (gs.townLeather >= 1 ? 0 : 5));
                                    if (canRunic || canIron || canRunicArmor || canIronArmor) wtype = 3;
                                }
                                if (wtype == 0) continue;

                                // Respect explicit family assignment & workplace worker cap
                                if (b.assignedFamilyId > 0 && b.assignedFamilyId != npc.familyId) continue;
                                int maxW = GetBuildingMaxWorkers(b);
                                int curW = CountAssignedWorkers(gs, x, y, npc.id);
                                if (maxW <= 0 || curW >= maxW) continue;

                                float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y) + (float)curW * 8.0f;
                                if (b.assignedFamilyId == npc.familyId) d -= 500.0f; // Strong family affinity priority
                                workCands.push_back({ d, x, y, wtype });
                            }
                        }

                        if (!workCands.empty()) {
                            std::sort(workCands.begin(), workCands.end(), [](const WorkCand& a, const WorkCand& b) { return a.score < b.score; });
                            bool dispatched = false;
                            for (const auto& wc : workCands) {
                                if (StartPathTo(npc, wc.x, wc.y, gs.grid)) {
                                    npc.isWorking = true;
                                    npc.workTargetX = wc.x; npc.workTargetY = wc.y;
                                    npc.workplaceTargetX = wc.x; npc.workplaceTargetY = wc.y;
                                    npc.workplaceType = wc.wtype;
                                    npc.isIdle = false;
                                    dispatched = true;
                                    break;
                                }
                            }
                            if (!dispatched) npc.idleTimer = (float)GetRandomValue(10, 30) / 10.f;
                            goto next_npc;
                        }
                    }

                    // 3. Plaza trades (gated on real stock & solvency to eliminate empty-stock livelock!)
                    {
                        int pX = -1, pY = -1;
                        for (int y = 0; y < GRID_SIZE && pX == -1; ++y)
                            for (int x = 0; x < GRID_SIZE && pX == -1; ++x)
                                if (gs.grid[y][x].type == TOWN_SQUARE) { pX = x; pY = y; }
                        auto tryTrade = [&](int type) -> bool {
                            if (pX == -1) return false;
                            if (StartPathTo(npc, pX, pY, gs.grid)) { npc.headingToTrade = true; npc.tradeType = type; npc.tradeTargetX = pX; npc.tradeTargetY = pY; npc.isIdle = false; return true; }
                            return false;
                        };
                        int dynTarget   = std::max(20, (int)gs.npcs.size() * 8);
                        int pMeatBuy    = GetEffectiveMarketPrice(gs, ec.marketMeatBuy, gs.townMeat, dynTarget, true, false, true);
                        int pMeatSell   = GetEffectiveMarketPrice(gs, ec.marketMeatSell, gs.townMeat, dynTarget, true, false, false);
                        int pPlantBuy   = GetEffectiveMarketPrice(gs, ec.marketPlantBuy, gs.townPlant, dynTarget, true, false, true);
                        int pPlantSell  = GetEffectiveMarketPrice(gs, ec.marketPlantSell, gs.townPlant, dynTarget, true, false, false);
                        int pWoodBuy    = GetEffectiveMarketPrice(gs, ec.marketWoodBuy, gs.townFirewood, dynTarget, false, true, true);
                        int pWoodSell   = GetEffectiveMarketPrice(gs, ec.marketWoodSell, gs.townFirewood, dynTarget, false, true, false);
                        int pSlimeBuy   = GetEffectiveMarketPrice(gs, ec.marketSlimeBuy, gs.townSlimeball, 8, false, false, true);
                        int pBoneBuy    = GetEffectiveMarketPrice(gs, ec.marketBoneBuy, gs.townBone, 8, false, false, true);
                        int pLeatherBuy = GetEffectiveMarketPrice(gs, ec.marketLeatherBuy, gs.townLeather, 8, false, false, true);
                        int pCoreBuy    = GetEffectiveMarketPrice(gs, ec.marketDarkCoreBuy, gs.townDarkCore, 4, false, false, true);
                        float availG = GetNpcAvailableGold(gs, npc);

                        if (gs.marketBuyDarkCoreLimit > 0 && gs.gold >= pCoreBuy && npc.inventory.darkCore > 0 && (!npc.isAdventurer || npc.activeQuestId == -1) && tryTrade(9)) goto next_npc;
                        else if (gs.marketBuyMeatLimit > 0 && gs.gold >= pMeatBuy && (npc.inventory.meat >= 20 || (npc.inventory.meat >= 10 && availG < 20.f)) && tryTrade(0)) goto next_npc;
                        else if (gs.marketSellMeatLimit > 0 && gs.townMeat >= 10 && npc.inventory.meat < 20 && availG >= (float)std::max(25, pMeatSell) && tryTrade(1)) goto next_npc;
                        else if (gs.marketBuyPlantLimit > 0 && gs.gold >= pPlantBuy && (npc.inventory.plant >= 20 || (npc.inventory.plant >= 10 && availG < 20.f)) && tryTrade(2)) goto next_npc;
                        else if (gs.marketSellPlantLimit > 0 && gs.townPlant >= 10 && npc.inventory.plant < 20 && availG >= (float)std::max(25, pPlantSell) && tryTrade(3)) goto next_npc;
                        else if (gs.marketBuySlimeballLimit > 0 && gs.gold >= pSlimeBuy && npc.inventory.slimeball > 0 && tryTrade(4)) goto next_npc;
                        else if (gs.marketBuyBoneLimit > 0 && gs.gold >= pBoneBuy && npc.inventory.bone > 0 && tryTrade(5)) goto next_npc;
                        else if (gs.marketBuyLeatherLimit > 0 && gs.gold >= pLeatherBuy && npc.inventory.leather > 0 && tryTrade(6)) goto next_npc;
                        else if (gs.marketBuyFirewoodLimit > 0 && gs.gold >= pWoodBuy && npc.inventory.firewood >= 10 && tryTrade(7)) goto next_npc;
                        else if (gs.marketSellFirewoodLimit > 0 && gs.townFirewood >= 5 && npc.inventory.firewood < 5 && availG >= (float)std::max(15, pWoodSell) && tryTrade(8)) goto next_npc;
                    }

                    // 4. Forage (only when desperate for food or gold, not when town has firewood)
                    if (!npc.isGuard && !npc.isAdventurer &&
                        ((npc.inventory.meat < 10 && npc.inventory.plant < 10 && gs.townMeat < 10 && gs.townPlant < 10) ||
                         GetNpcAvailableGold(gs, npc) < 10.f)) {
                        int fx = -1, fy = -1; float fd = 9999.f;
                        for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x)
                            if (gs.grid[y][x].type == FOREST) { float d = GridDist(npc.gridPos.x, npc.gridPos.y, (float)x, (float)y); if (d < fd) { fd = d; fx = x; fy = y; } }
                        if (fx != -1) {
                            if (StartPathTo(npc, fx, fy, gs.grid)) { npc.isForaging = true; npc.forageTargetX = fx; npc.forageTargetY = fy; npc.forageTimer = 0.f; npc.isIdle = false; }
                            else npc.idleTimer = (float)GetRandomValue(10, 30) / 10.f;
                        } else npc.idleTimer = (float)GetRandomValue(10, 30) / 10.f;
                        goto next_npc;
                    }

                    // 5. Stroll
                    {
                        std::vector<std::pair<int, int>> tiles;
                        for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x) if (gs.grid[y][x].type == TOWN_SQUARE) tiles.push_back({ x, y });
                        if (tiles.empty()) for (int y = 0; y < GRID_SIZE; ++y) for (int x = 0; x < GRID_SIZE; ++x) if (gs.grid[y][x].type == ROAD) tiles.push_back({ x, y });
                        if (!tiles.empty()) {
                            auto dest = tiles[GetRandomValue(0, (int)tiles.size() - 1)];
                            std::vector<Vector2> p = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f), dest.first, dest.second, gs.grid);
                            if (!p.empty()) { npc.path = p; npc.targetNodeIndex = 0; npc.isIdle = false; }
                            else npc.idleTimer = (float)GetRandomValue(10, 30) / 10.f;
                        } else npc.idleTimer = 1.5f;
                    }
                }
            } else if (npc.isWorking) {
                Building& wp = gs.grid[npc.workTargetY][npc.workTargetX];
                bool validWork = (npc.workplaceType == 1 && wp.type == FARMLAND && wp.farmState != 1) ||
                                 (npc.workplaceType == 2 && wp.type == WOODCUTTER) ||
                                 (npc.workplaceType == 3 && wp.type == BLACKSMITH);
                int maxW = GetBuildingMaxWorkers(wp);
                int otherW = CountAssignedWorkers(gs, npc.workTargetX, npc.workTargetY, npc.id);
                if (!validWork || maxW <= 0 || otherW >= maxW) {
                    npc.isWorking = false; npc.workplaceType = 0; npc.path.clear(); npc.isIdle = true; npc.idleTimer = 0.2f;
                } else if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale);
                } else {
                    npc.walkTimer += dt;
                    if (npc.attackAnimTimer <= 0.0f && fmodf(npc.walkTimer, 1.15f) < dt + 0.02f) {
                        TriggerNpcAttackAnim(npc, Vector2{ (float)npc.workTargetX, (float)npc.workTargetY }, 3, 0.44f);
                        SpawnWorkParticles(gs, npc.gridPos, npc.workplaceType);
                        if (npc.workplaceType == 3) PlayWorldSfx(SFX_WORK_SMITH, npc.gridPos, 0.55f);
                        else if (npc.workplaceType == 2) PlayWorldSfx(SFX_WORK_CHOP, npc.gridPos, 0.52f);
                        if (npc.emoteTimer <= 0.0f && ((int)(npc.walkTimer * 10.0f) + npc.id) % 4 == 0) {
                            TriggerNpcEmote(npc, 8, 1.8f);
                        }
                    }
                    float famMult = (wp.assignedFamilyId > 0 && wp.assignedFamilyId == npc.familyId) ? sc.familyWorkplaceBonus : 1.0f;
                    float traitMult = 1.0f;
                    if (const FamilyAccount* fa = FindFamilyAccount(gs, npc.familyId)) {
                        if ((npc.workplaceType == 1 && fa->trait == TRAIT_AGRARIAN) ||
                            (npc.workplaceType == 2 && fa->trait == TRAIT_FORESTER) ||
                            (npc.workplaceType == 3 && fa->trait == TRAIT_ARTISAN)) {
                            traitMult = 1.15f;
                        }
                    }
                    float friendMult = 1.0f;
                    for (int fIdx = 0; fIdx < (int)gs.npcs.size(); ++fIdx) {
                        if (fIdx == i || gs.npcs[fIdx].isSleeping) continue;
                        if (GridDist(npc.gridPos.x, npc.gridPos.y, gs.npcs[fIdx].gridPos.x, gs.npcs[fIdx].gridPos.y) <= 4.0f) {
                            int op = GetOpinion(npc, gs.npcs[fIdx].name);
                            if (op >= 60) { friendMult = 1.16f; break; }
                            else if (op >= 25 && friendMult < 1.10f) friendMult = 1.10f;
                        }
                    }
                    float dietMult = (npc.balancedDietTimer > 0.0f) ? 1.10f : 1.0f;
                    float unrestMult = (gs.settlementUnrest >= 40.0f) ? 0.80f : 1.0f;
                    float masteryMult = 1.0f + fminf(0.25f, npc.familyWorkDone * 0.02f);
                    float ageWorkMult = GetNpcAgeWorkMult(npc, npc.workplaceType == 3);
                    float pTraitWorkMult = GetTraitWorkSpeedMult(npc.personalTrait, npc.workplaceType == 3);
                    float stressWorkMult = (npc.stress >= 70.0f) ? 0.80f : 1.0f;
                    float illnessWorkMult = (npc.illness == ILLNESS_FEVER) ? 0.65f
                                          : (npc.illness == ILLNESS_WOUND_INFECT ? 0.70f
                                                                                 : (npc.illness == ILLNESS_COLD ? 0.75f : 1.0f));
                    float frostMult = npc.hasFrostbite ? sc.frostbiteSpeedMult : 1.0f;
                    float edictWorkMult = HasEdict(gs, EDICT_WAR_CONSCRIPTION) ? 0.85f : 1.0f;
                    float wageSpdMult = GetWageWorkSpeedMult(gs.wagePolicy);
                    float workMult = famMult * traitMult * friendMult * dietMult * unrestMult * masteryMult * ageWorkMult *
                                     pTraitWorkMult * stressWorkMult * illnessWorkMult * frostMult * edictWorkMult * wageSpdMult;

                    auto computeMasteryGain = [&]() -> int {
                        int gain = 1;
                        if (npc.ageStage == AGE_YOUTH && wp.assignedFamilyId > 0 && wp.assignedFamilyId == npc.familyId) {
                            gain += (GetRandomValue(0, 1) == 0 ? 1 : 0); // 1.5x parent workplace mastery
                        }
                        if (npc.personalTrait == PTRAIT_BOOKWORM || (npc.personalTrait == PTRAIT_FRAIL && npc.workplaceType == 3)) {
                            gain += (GetRandomValue(0, 1) == 0 ? 1 : 0); // Scholarly / Frail craft mastery bonus
                        }
                        for (int mIdx = 0; mIdx < (int)gs.npcs.size(); ++mIdx) {
                            if (mIdx == i) continue;
                            const NPC& mentor = gs.npcs[mIdx];
                            if (!mentor.isAdventurer && !mentor.isLord && mentor.ageStage == AGE_ELDER && mentor.isWorking &&
                                GridDist(npc.gridPos.x, npc.gridPos.y, mentor.gridPos.x, mentor.gridPos.y) <= 4.0f) {
                                gain = std::max(gain, 2); // Elder 2x mentor mastery transfer
                                break;
                            }
                        }
                        return gain;
                    };

                    if (npc.workplaceType == 1) { // Farmland
                        float sow = (wp.farmState == 0 && gs.researchSowing) ? 1.5f : 1.0f;
                        wp.farmProgress += (100.f / 300.f) * dt * timeScale * sow * workMult;
                        if (wp.farmProgress >= 50.0f) {
                            float wage = (wp.farmState == 0) ? ec.farmSowWage : ec.farmHarvestWage;
                            if (wp.farmState == 0) { wp.farmState = 1; wp.farmProgress = 0.f; }
                            else { wp.farmState = 0; wp.farmProgress = 0.f; gs.townPlant += sc.farmHarvestPlant; gs.dailyFarmlandRevenue += sc.farmHarvestRevenue; }
                            npc.familyWorkDone += computeMasteryGain();
                            PayCitizenWage(gs, npc, wage);
                            npc.isWorking = false; npc.workplaceType = 0; npc.path.clear(); npc.isIdle = true; npc.idleTimer = 1.f; npc.walkTimer = 0.f;
                        }
                    } else if (npc.workplaceType == 2) { // Woodcutter
                        wp.workProgress += (100.f / 220.f) * dt * timeScale * workMult;
                        if (wp.workProgress >= 50.0f) {
                            wp.workProgress = 0.0f;
                            gs.townFirewood += sc.woodcutterYield;
                            npc.familyWorkDone += computeMasteryGain();
                            std::string wMsg = std::string(TR("땔감 +", "+")) + std::to_string(sc.woodcutterYield) + TR(" 생산", " Firewood");
                            gs.floatTexts.push_back(FloatingText{ wMsg, GetIsometricPos((float)npc.workTargetX, (float)npc.workTargetY), 2.0f, COLOR_FIREWOOD });
                            PayCitizenWage(gs, npc, ec.woodcutterWage);
                            npc.isWorking = false; npc.workplaceType = 0; npc.path.clear(); npc.isIdle = true; npc.idleTimer = 1.f; npc.walkTimer = 0.f;
                        }
                    } else if (npc.workplaceType == 3) { // Blacksmith (Weapons & Armor + Smart Auto-Runic)
                        bool wealthyAdvWantsRunic = false;
                        for (const auto& advCheck : gs.npcs) {
                            if (advCheck.isAdventurer && advCheck.npcGold >= 150.0f &&
                                (advCheck.weaponTier < 2 || advCheck.armorTier < 2)) {
                                wealthyAdvWantsRunic = true;
                                break;
                            }
                        }
                        bool autoRunicWpn = (wp.autoCraftIron && wealthyAdvWantsRunic && gs.townRareWeapons < 2 && gs.townDarkCore >= 2);
                        bool autoRunicArm = (wp.autoCraftIron && wealthyAdvWantsRunic && gs.townRunicArmor < 2 && gs.townDarkCore >= 2);
                        bool canRunic = ((wp.craftQueueRunic > 0 || autoRunicWpn) && gs.townFirewood >= sc.craftWoodCost &&
                                         (gs.townDarkCore >= 1 || (gs.townSlimeball >= 2 && gs.townBone >= 2 && gs.townLeather >= 2)));
                        bool canRunicArmor = ((wp.craftQueueRunicArmor > 0 || autoRunicArm) && gs.townFirewood >= sc.craftWoodCost &&
                                              (gs.townDarkCore >= 1 || (gs.townLeather >= 2 && gs.townBone >= 2)));
                        bool canIron = ((wp.craftQueueIron > 0 || (wp.autoCraftIron && gs.townWeapons < sc.autoCraftWeaponCap)) && gs.townFirewood >= sc.craftWoodCost);
                        bool canIronArmor = ((wp.craftQueueIronArmor > 0 || (wp.autoCraftIron && gs.townWeapons >= 2 && gs.townIronArmor < 4)) &&
                                             gs.townFirewood >= sc.craftWoodCost + (gs.townLeather >= 1 ? 0 : 5));
                        if (!canRunic && !canRunicArmor && !canIron && !canIronArmor) {
                            npc.isWorking = false; npc.workplaceType = 0; npc.path.clear(); npc.isIdle = true; npc.idleTimer = 1.f;
                        } else {
                            float smithMult = workMult * GetBiomeSmithSpeedMult(gs.currentBiome);
                            if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SMITH) smithMult *= 1.20f;
                            if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SCHOLAR && (canRunic || canRunicArmor)) smithMult *= 1.25f;
                            if (HasEdict(gs, EDICT_ARCANE_MINING) && (canRunic || canRunicArmor)) smithMult *= 1.35f;
                            if (HasTownRunecasterBonus(gs) && (canRunic || canRunicArmor)) smithMult *= 1.20f;
                            wp.workProgress += (100.f / 140.f) * dt * timeScale * smithMult;
                            if (wp.workProgress >= 50.0f) {
                                wp.workProgress = 0.0f;
                                Vector2 bp = GetIsometricPos((float)npc.workTargetX, (float)npc.workTargetY);
                                if (canRunic) {
                                    gs.townFirewood -= sc.craftWoodCost;
                                    if (gs.townDarkCore >= 1) gs.townDarkCore -= 1;
                                    else { gs.townSlimeball -= 2; gs.townBone -= 2; gs.townLeather -= 2; }
                                    if (wp.craftQueueRunic > 0) wp.craftQueueRunic--;
                                    gs.townRareWeapons++;
                                    gs.floatTexts.push_back(FloatingText{ TR("룬 블레이드 제작!", "Forged Runic Blade!"), bp, 2.5f, COLOR_DARK_CORE });
                                    PayCitizenWage(gs, npc, ec.runicCraftWage);
                                } else if (canRunicArmor) {
                                    gs.townFirewood -= sc.craftWoodCost;
                                    if (gs.townDarkCore >= 1) gs.townDarkCore -= 1;
                                    else { gs.townLeather -= 2; gs.townBone -= 2; }
                                    if (wp.craftQueueRunicArmor > 0) wp.craftQueueRunicArmor--;
                                    gs.townRunicArmor++;
                                    gs.floatTexts.push_back(FloatingText{ TR("룬 갑옷 제작!", "Forged Runic Armor!"), bp, 2.5f, COLOR_DARK_CORE });
                                    PayCitizenWage(gs, npc, ec.runicArmorWage);
                                } else if (canIron && (wp.craftQueueIron > 0 || !canIronArmor)) {
                                    gs.townFirewood -= sc.craftWoodCost;
                                    if (wp.craftQueueIron > 0) wp.craftQueueIron--;
                                    gs.townWeapons++;
                                    gs.floatTexts.push_back(FloatingText{ TR("철제 무기 제작!", "Forged Iron Weapon!"), bp, 2.5f, COLOR_GOLD });
                                    PayCitizenWage(gs, npc, ec.ironCraftWage);
                                } else if (canIronArmor) {
                                    gs.townFirewood -= sc.craftWoodCost;
                                    if (gs.townLeather >= 1) gs.townLeather -= 1;
                                    else gs.townFirewood = std::max(0, gs.townFirewood - 5);
                                    if (wp.craftQueueIronArmor > 0) wp.craftQueueIronArmor--;
                                    gs.townIronArmor++;
                                    gs.floatTexts.push_back(FloatingText{ TR("철제 갑옷 제작!", "Forged Iron Armor!"), bp, 2.5f, COLOR_WARMTH });
                                    PayCitizenWage(gs, npc, ec.ironArmorWage);
                                }
                                npc.familyWorkDone += computeMasteryGain();
                                npc.isWorking = false; npc.workplaceType = 0; npc.path.clear(); npc.isIdle = true; npc.idleTimer = 1.f; npc.walkTimer = 0.f;
                            }
                        }
                    }
                }
            } else {
                if (npc.targetNodeIndex < (int)npc.path.size()) {
                    MoveAlongPath(gs, npc, dt, timeScale, npc.isArrivingImmigrant ? 1.25f : 1.0f);
                    if (npc.isArrivingImmigrant && GridDist(npc.gridPos.x, npc.gridPos.y, 20.0f, 20.0f) <= 7.0f) {
                        npc.isArrivingImmigrant = false;
                        gs.floatTexts.push_back(FloatingText{
                            npc.isAdventurer ? TR("여관 합류 완료", "Hero Settled") : TR("영지 정착 완료", "Settler Arrived"),
                            GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.0f, COLOR_SURPLUS
                        });
                    }
                } else {
                    if (npc.isArrivingImmigrant) npc.isArrivingImmigrant = false;
                    npc.path.clear(); npc.isIdle = true;
                    int cx = (int)floor(npc.gridPos.x + 0.5f), cy = (int)floor(npc.gridPos.y + 0.5f);
                    cx = std::max(0, std::min(GRID_SIZE - 1, cx));
                    cy = std::max(0, std::min(GRID_SIZE - 1, cy));
                    npc.idleTimer = (gs.grid[cy][cx].type == TOWN_SQUARE) ? (float)GetRandomValue(30, 80) / 10.f : (float)GetRandomValue(10, 30) / 10.f;
                    npc.walkTimer = 0.0f;
                }
            }
        }

        next_npc:;
        float targetMood = 100.f;
        if (npc.hunger < 30.f) targetMood -= 35.f;
        if (npc.sleep < 30.f) targetMood -= 25.f;
        if (npc.warmth < 25.f) targetMood -= 25.f;
        if (npc.health < 40.f) targetMood -= 30.f;
        if (gs.currentSeason == WINTER) targetMood -= 10.f;
        if (GetNpcAvailableGold(gs, npc) < 10.f) targetMood -= 15.f;
        if (npc.hasFrostbite) targetMood -= 15.f;
        if (!npc.isAdventurer && !npc.isLord) {
            float tNorm = ((float)GetEffectiveTaxRatePct(gs) - 100.0f) / 50.0f;
            if (tNorm < 0.0f) targetMood += 6.f * (-tNorm);
            else if (tNorm > 0.0f) targetMood -= 12.f * tNorm;
            if (HasEdict(gs, EDICT_MARTIAL_LAW)) targetMood -= 10.f;
            if (gs.factionRep[FACTION_CLERGY] < 30) targetMood -= 10.f; // Clergy Interdict!
        }
        if (npc.balancedDietTimer > 0.0f) targetMood += 8.f;
        targetMood += GetTraitMoodOffset(npc.personalTrait);
        if (npc.stress >= 70.0f) targetMood -= 12.0f;
        if (npc.illness != ILLNESS_NONE) targetMood -= 15.0f;
        if (!npc.isAdventurer && !npc.isLord && npc.familyId > 0 && npc.ageStage != AGE_CHILD) {
            for (const auto& kin : gs.npcs) {
                if (!kin.isAdventurer && !kin.isLord && kin.familyId == npc.familyId &&
                    kin.ageStage == AGE_CHILD &&
                    GridDist(npc.gridPos.x, npc.gridPos.y, kin.gridPos.x, kin.gridPos.y) <= 5.0f) {
                    targetMood += 5.0f; // M6-1 Child family mood aura (+5)
                    break;
                }
            }
        }
        for (int sIdx = 0; sIdx < (int)gs.npcs.size(); ++sIdx) {
            if (sIdx == i) continue;
            if (gs.npcs[sIdx].personalTrait == PTRAIT_SOCIABLE && !gs.npcs[sIdx].isSleeping &&
                GridDist(npc.gridPos.x, npc.gridPos.y, gs.npcs[sIdx].gridPos.x, gs.npcs[sIdx].gridPos.y) <= 4.0f) {
                targetMood += 4.0f; // M6-2 Sociable nearby mood aura (+4)
                break;
            }
        }
        targetMood = fmaxf(0.f, fminf(100.f, targetMood));
        npc.mood += (targetMood - npc.mood) * fminf(1.0f, dt * timeScale * 0.04f);
        npc.mood = fmaxf(0.f, fminf(100.f, npc.mood));

        // Preserve class base speed (fix silent overwrite) + Weather/Miasma/Road/Illness modifiers
        float baseSpd = 1.40f;
        if (npc.isAdventurer) {
            baseSpd = (npc.advClass == ADV_ARCHER) ? 1.78f
                    : (npc.advClass == ADV_WARRIOR ? 1.55f
                                                   : (npc.advClass == ADV_MAGE ? 1.60f : 1.58f));
        }
        int mgx = ClampGridCoord((int)floor(npc.gridPos.x + 0.5f));
        int mgy = ClampGridCoord((int)floor(npc.gridPos.y + 0.5f));
        float weatherSpdMult = 1.0f;
        if (gs.currentWeather == WEATHER_RAIN && gs.grid[mgy][mgx].type != ROAD && gs.grid[mgy][mgx].type != TOWN_SQUARE) {
            weatherSpdMult *= 0.88f; // Muddy off-road slow in rain -> Roads matter!
        }
        if (gs.currentWeather == WEATHER_MIASMA && !IsWithinSafeTerritory(mgx, mgy, gs.territoryLevel) &&
            !(npc.isAdventurer && npc.advClass == ADV_CLERIC) &&
            !IsTileUnderWard(gs, npc.gridPos.x, npc.gridPos.y, WARD_SANCTIFIED)) {
            weatherSpdMult *= 0.85f; // Marsh Spore Miasma slow!
        }
        if (npc.illness == ILLNESS_COLD || npc.illness == ILLNESS_FEVER) {
            weatherSpdMult *= 0.85f;
        }
        npc.moveSpeed = baseSpd * (0.4f + 0.6f * (npc.mood / 100.f)) *
                        (npc.hasFrostbite ? sc.frostbiteSpeedMult : 1.0f) * weatherSpdMult;
    }
}
