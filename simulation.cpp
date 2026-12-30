#include "simulation.h"
#include "audio.h"
#include "config.h"
#include "loc.h"
#include "military.h"
#include "npc_ai.h"
#include "save_system.h"
#include "settlement_systems.h"
#include "utils.h"
#include "vfx.h"
#include <algorithm>
#include <cmath>
#include <string>

void StepWorldSimulation(GameState& gs, UIState& ui, float dt, float timeScale,
                         Snowflake snowflakes[MAX_SNOWFLAKES],
                         SimulationTimers& timers, bool headless) {
    const GameConfig& cfg = GetConfig();
    float dayDuration = fmaxf(1.0f, cfg.sim.dayDuration);

    // 1. Day / Night & Seasons Update
    gs.dayTimer += dt * timeScale;
    float gameHour = (gs.dayTimer / dayDuration) * 24.0f;
    bool isSleepHour = (gameHour >= 22.0f || gameHour < 5.0f);

    if (gs.dayTimer >= dayDuration) {
        gs.dayTimer -= dayDuration;
        gs.currentDay++;
        gs.totalDaysElapsed++;
        RollDailyWeather(gs);
        if (gs.currentSeason == SPRING && gs.currentDay == 3) {
            ShowBanner(gs, TR("경고: 야생과 던전의 몬스터들이 침공을 시작했습니다!",
                              "ALERT: Wilderness & Dungeon monsters have started raiding!"), COLOR_HEALTH, 4.5f);
        }

        // Daily Tax Billing (Strict-Conservation Progressive Household Tax + Imperial Civic Excise)
        float famTaxCollected = 0.0f;
        for (auto& fa : gs.families) {
            int fTax = ComputeFamilyDailyTax(gs, fa);
            if (fTax > 0) {
                fa.gold = fmaxf(0.0f, fa.gold - (float)fTax);
                famTaxCollected += (float)fTax;
            }
        }
        int effTaxPct = GetEffectiveTaxRatePct(gs);
        float civicTax = ((float)gs.npcs.size() * cfg.economy.taxPerCitizen * 0.75f) +
                         (gs.dailyFarmlandRevenue * cfg.economy.farmlandTaxRate);
        float civicMult = (float)effTaxPct / 100.0f;
        if (gs.researchTax) civicMult *= cfg.economy.taxResearchMult;
        if (gs.factionRep[FACTION_CROWN] >= 75) civicMult *= 1.15f;
        else if (gs.factionRep[FACTION_CROWN] < 30) civicMult *= 0.80f; // Crown Audit penalty
        if (gs.activeLegacyPerk == ENDING_IMPERIAL_MARGRAVE) civicMult *= 1.25f;
        if (gs.challengeFailed && gs.ruleset.challenge == CHALLENGE_IRON_TREASURY) civicMult *= 0.70f;
        if (gs.settlementUnrest >= 75.0f) {
            civicMult *= 0.50f;
            ShowBanner(gs, TR("세금 파업 발발! 소요도가 높아 세수가 절반으로 급감했습니다!",
                              "TAX STRIKE! High Settlement Unrest cut tax collection by 50%!"), COLOR_HEALTH, 4.0f);
        }
        int taxInt = (int)roundf(famTaxCollected + civicTax * civicMult);
        gs.gold += taxInt;
        gs.econ.dailyTax += taxInt;
        gs.lastCollectedTax = taxInt;
        gs.taxNotifyTimer = 4.0f;
        gs.dailyFarmlandRevenue = 0.0f;
        if (!headless && taxInt > 0) PlayUiSfx(SFX_GOLD, 0.72f);

        // Perishable Food Spoilage (reduced -60% by Insulation/Cold Storage research & Winter cold)
        float spoilMult = gs.researchInsulation ? 0.40f : 1.0f;
        float meatSpoilRate  = (gs.currentSeason == SUMMER) ? 0.05f : (gs.currentSeason == WINTER ? 0.01f : 0.02f);
        float plantSpoilRate = (gs.currentSeason == SUMMER) ? 0.025f : (gs.currentSeason == WINTER ? 0.005f : 0.01f);
        if (gs.townMeat > 30) {
            int lostM = (int)floorf((float)(gs.townMeat - 30) * meatSpoilRate * spoilMult);
            gs.townMeat = std::max(30, gs.townMeat - lostM);
        }
        if (gs.townPlant > 30) {
            int lostP = (int)floorf((float)(gs.townPlant - 30) * plantSpoilRate * spoilMult);
            gs.townPlant = std::max(30, gs.townPlant - lostP);
        }

        // Settlement Unrest Update (0..100) including Continuous Tax Rate, Wage & Price Policy Triangle
        float taxDeltaNorm = ((float)effTaxPct - 100.0f) / 50.0f; // -2.0 (0%) .. 0.0 (100%) .. +2.0 (200%)
        float civMoodSum = 0.0f;
        int civMoodCnt = 0;
        for (auto& c : gs.npcs) {
            if (!c.isAdventurer && !c.isLord) {
                if (taxDeltaNorm < 0.0f) c.mood = fminf(100.0f, c.mood + 5.0f * (-taxDeltaNorm));
                else if (taxDeltaNorm > 0.0f) c.mood = fmaxf(0.0f, c.mood - 8.0f * taxDeltaNorm);
                if (gs.wagePolicy == 2) c.mood = fminf(100.0f, c.mood + 5.0f);
                else if (gs.wagePolicy == 0) c.mood = fmaxf(0.0f, c.mood - 4.0f);
                if (gs.pricePolicy == 0) c.mood = fminf(100.0f, c.mood + 4.0f);
                else if (gs.pricePolicy == 2) c.mood = fmaxf(0.0f, c.mood - 5.0f);
                civMoodSum += c.mood;
                civMoodCnt++;
            }
        }
        float avgCivMood = (civMoodCnt > 0) ? (civMoodSum / (float)civMoodCnt) : 75.0f;
        float unrestDelta = 0.0f;
        if (avgCivMood < 45.0f) unrestDelta += 8.0f;
        else if (avgCivMood >= 68.0f && effTaxPct <= 115 && gs.pricePolicy < 2 && gs.wagePolicy > 0) unrestDelta -= 6.0f;
        if (taxDeltaNorm > 0.0f) unrestDelta += 6.0f * taxDeltaNorm;
        else if (taxDeltaNorm < 0.0f) unrestDelta -= 5.0f * (-taxDeltaNorm);
        if (gs.wagePolicy == 0) unrestDelta += 3.0f;
        else if (gs.wagePolicy == 2) unrestDelta -= 4.0f;
        if (gs.pricePolicy == 2) unrestDelta += 4.0f;
        else if (gs.pricePolicy == 0) unrestDelta -= 3.0f;
        if (gs.prosperityScore < 25) unrestDelta += 2.0f;
        if (HasEdict(gs, EDICT_MARTIAL_LAW)) unrestDelta += 4.0f;
        if (HasEdict(gs, EDICT_POOR_RELIEF)) unrestDelta -= 5.0f;
        if (HasActiveMemorial(gs) && gs.bereavementPension) unrestDelta -= 4.0f;
        gs.settlementUnrest = fmaxf(0.0f, fminf(100.0f, gs.settlementUnrest + unrestDelta));

        // Daily Building & Infrastructure Upkeep (real economic sink!)
        int bUpkeep = ComputeDailyBuildingUpkeep(gs);
        if (bUpkeep > 0) {
            if (gs.gold >= bUpkeep) {
                gs.gold -= bUpkeep;
                gs.econ.dailyUpkeep += bUpkeep;
            } else {
                int paid = std::max(0, gs.gold);
                gs.gold = 0;
                gs.econ.dailyUpkeep += paid;
                gs.econ.unpaidWageEvents++;
                gs.settlementUnrest = fminf(100.0f, gs.settlementUnrest + 3.0f);
            }
        }

        // Daily Imperial Auto-Trade Governor (export surplus before spoilage & import emergency fuel/food)
        gs.dailyTradeGoldUsed = 0;
        ProcessDailyAutoTrade(gs);

        int guardWage = std::max(10, (int)roundf((float)cfg.economy.guardDailyWage * GetWagePolicyMult(gs.wagePolicy)));
        for (auto& npc : gs.npcs) {
            if (npc.isGuard && npc.health > 0.0f) {
                if (gs.gold >= guardWage) {
                    gs.gold -= guardWage;
                    float share = (float)guardWage;
                    float curDebt = GetNpcDebt(gs, npc);
                    if (curDebt > 0.0f) {
                        float repay = fminf(share, curDebt);
                        AddNpcDebt(gs, npc, -repay);
                        gs.gold += (int)repay;
                        gs.econ.dailyServiceIncome += (int)repay;
                        share -= repay;
                    }
                    AddNpcGold(gs, npc, share);
                    gs.econ.dailyWagesPaid += guardWage;
                    npc.mood = fminf(100.0f, npc.mood + 12.0f);
                } else {
                    npc.isGuard = false;
                    npc.isGuarding = false;
                    npc.guardTargetX = -1;
                    npc.guardTargetY = -1;
                    npc.path.clear();
                    npc.isIdle = true;
                    npc.mood = fmaxf(0.0f, npc.mood - 45.0f);
                    gs.econ.unpaidWageEvents++;
                    gs.floatTexts.push_back(FloatingText{
                        TR("경비병 해고(금화 부족)", "Guard Fired (No Gold!)"),
                        GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 3.0f, COLOR_HEALTH
                    });
                }
            }
        }

        int effDaysPerSeason = (gs.ruleset.daysPerSeason != 10) ? std::max(4, gs.ruleset.daysPerSeason) : std::max(1, cfg.sim.daysPerSeason);
        if (gs.currentDay > effDaysPerSeason) {
            gs.currentDay = 1;
            Season prevSeason = gs.currentSeason;
            if (gs.ruleset.challenge == CHALLENGE_ENDLESS_WINTER) {
                int seasonsElapsed = gs.totalDaysElapsed / std::max(1, effDaysPerSeason);
                gs.currentSeason = (seasonsElapsed % 5 == 0) ? SPRING : WINTER;
            } else {
                gs.currentSeason = (Season)(((int)gs.currentSeason + 1) % 4);
            }
            if (prevSeason == WINTER && gs.currentSeason == SPRING) {
                gs.currentYear++;
                if (!gs.winterSurvivedRecorded) {
                    gs.winterSurvivedRecorded = true;
                    AddChronicleEntry(gs, 0, TR("첫 겨울 혹한 무사 생존!", "Survived First Frontier Winter!"), 20, 20);
                }
            }
            if (gs.autoSeasonalRoster) {
                ApplySeasonalRosterPreset(gs, (int)gs.currentSeason);
            }
            if (gs.imperialLoanDebt > 0) {
                int interest = std::max(10, (int)roundf((float)gs.imperialLoanDebt * 0.05f));
                gs.imperialLoanDebt += interest;
                ShowBanner(gs, (GetLanguage() == LANG_KO)
                    ? ("제국 공채·차관 계절 이자 +" + std::to_string(interest) + "g 누적 (잔여 " + std::to_string(gs.imperialLoanDebt) + "g)")
                    : ("Imperial Bond/Loan seasonal interest +" + std::to_string(interest) + "g (" + std::to_string(gs.imperialLoanDebt) + "g owed)"),
                    COLOR_HUNGER, 3.5f);
            }
            RollSeasonalMarketRegime(gs);
            ProcessSeasonalFactionEdicts(gs);
        }

        // Daily autonomous family house upgrade & backyard check
        ProcessAutonomousFamilyDevelopment(gs);

        // M4-4: Multi-Holding Abstract Production, Supply Caravans & Daily Edict/Pension Upkeep
        ProcessDailyHoldingsAndCaravan(gs);
        if (HasEdict(gs, EDICT_POOR_RELIEF) && gs.gold >= 12) {
            gs.gold -= 12;
            gs.econ.dailyUpkeep += 12;
            for (auto& c : gs.npcs) {
                if (!c.isAdventurer && !c.isLord) c.mood = fminf(100.0f, c.mood + 4.0f);
            }
        }
        if (HasEdict(gs, EDICT_GUILD_CHARTER) && gs.gold >= 10) {
            gs.gold -= 10;
            gs.econ.dailyUpkeep += 10;
        }
        if (HasEdict(gs, EDICT_MARTIAL_LAW)) {
            for (auto& c : gs.npcs) {
                if (!c.isAdventurer && !c.isLord) c.mood = fmaxf(0.0f, c.mood - 3.0f);
            }
        }
        if (gs.factionRep[FACTION_CLERGY] >= 75) {
            for (auto& c : gs.npcs) {
                if (!c.isAdventurer && !c.isLord && c.mood < 45.0f) c.mood = 45.0f;
            }
        }

        // M4-3: Pilgrim Boom countdown, Bereavement Pension, Drama cooldown & Emergent Drama check
        if (gs.pilgrimBoomDays > 0) gs.pilgrimBoomDays--;
        if (gs.dramaCooldownDays > 0) gs.dramaCooldownDays--;
        if (gs.bereavementPension && HasActiveMemorial(gs) && gs.fallenHeroesCount > 0 && gs.gold >= 5) {
            gs.gold -= 5;
            gs.econ.dailyUpkeep += 5;
            for (auto& c : gs.npcs) {
                if (!c.isAdventurer && !c.isLord) c.mood = fminf(100.0f, c.mood + 4.0f);
            }
        }

        // Roll daily economy stats & Prosperity AFTER all daily fiscal events (accurate Day N snapshot!)
        gs.prosperityScore = ComputeSettlementProsperity(gs);
        gs.econ.lastDayTax = gs.econ.dailyTax;
        gs.econ.lastDayService = gs.econ.dailyServiceIncome;
        gs.econ.lastDayWages = gs.econ.dailyWagesPaid;
        gs.econ.lastDayQuest = gs.econ.dailyQuestSpent;
        gs.econ.lastDayMarketNet = gs.econ.dailyMarketNet;
        gs.econ.lastDayUpkeep = gs.econ.dailyUpkeep;
        gs.econ.lastDayNet = gs.econ.dailyTax + gs.econ.dailyServiceIncome + gs.econ.dailyMarketNet -
                             gs.econ.dailyWagesPaid - gs.econ.dailyQuestSpent - gs.econ.dailyUpkeep;
        gs.econ.dailyTax = 0;
        gs.econ.dailyServiceIncome = 0;
        gs.econ.dailyWagesPaid = 0;
        gs.econ.dailyQuestSpent = 0;
        gs.econ.dailyMarketNet = 0;
        gs.econ.dailyUpkeep = 0;
        RecordDailyEconSnapshot(gs);

        CheckAndTriggerDramaEvent(gs);

        // M4-2: Lord Severe Wound daily recovery
        if (gs.lordWoundedDays > 0) {
            gs.lordWoundedDays--;
            float maxL = cfg.combat.lord.maxHp;
            gs.lordSavedHp = fminf(maxL, gs.lordSavedHp + maxL * 0.25f);
            if (gs.lordWoundedDays == 0) {
                gs.lordSavedHp = maxL;
                gs.lordTriagedThisWound = false;
                ShowBanner(gs, TR("영주 부상 완치: 집무 복귀 및 전장 출정 가능!",
                                  "Lord recovered from wounds: Passives active & ready to deploy!"), COLOR_SURPLUS, 3.5f);
            }
        }

        // Scheduled Demon Army Invasions with 24h Cardinal Gate Telegraph
        bool invEligible = (gs.territoryLevel >= 2 || gs.frontierSector >= 2 ||
                            gs.ruleset.challenge == CHALLENGE_BLOOD_MOON);
        if (invEligible && !gs.invasionActive) {
            gs.invasionDaysCounter++;
            int invInterval = (gs.ruleset.challenge == CHALLENGE_BLOOD_MOON)
                ? 5
                : std::max(1, (int)roundf((float)cfg.combat.invasion.intervalDays / fmaxf(0.5f, gs.ruleset.invasionIntensity)));
            if (gs.currentBiome == BIOME_ASHLANDS) {
                invInterval = std::max(1, (int)roundf((float)invInterval * 0.75f));
            }
            if (gs.invasionDaysCounter == invInterval - 1 && invInterval >= 2) {
                gs.invasionTelegraphDays = 1;
                gs.invasionGateDir = GetRandomValue(0, 3);
                const char* dirName = (gs.invasionGateDir == 0) ? TR("북문", "North Gate")
                                    : (gs.invasionGateDir == 1 ? TR("동문", "East Gate")
                                                               : (gs.invasionGateDir == 2 ? TR("남문", "South Gate") : TR("서문", "West Gate")));
                std::string tMsg = (GetLanguage() == LANG_KO)
                    ? (std::string("정찰 경보: 내일 마왕군 침공군이 [") + dirName + "] 방향으로 접근합니다!")
                    : (std::string("SCOUT WARNING: Demon Vanguard approaching [") + dirName + "] tomorrow!");
                ShowBanner(gs, tMsg, COLOR_HEALTH, 4.5f);
            }
            if (gs.invasionDaysCounter >= invInterval) {
                gs.invasionDaysCounter = 0;
                gs.invasionTelegraphDays = 0;
                TriggerDemonInvasion(gs, gs.invasionGateDir);
            }
        }

        // M4-5: Evaluate Challenge & 4 Multi-Endings + M5-1 Party sync + M5-4 Rolling Daily Auto-Save
        UpdateAdventurerParties(gs);
        EvaluateChallengeAndEnding(gs);
        if (!headless) {
            if (gs.ruleset.ironman) {
                SaveGame(gs, "savegame.dat");
                ui.hasSaveFile = true;
            } else {
                RotateAutoSave(gs);
                ui.hasSaveFile = true;
            }
        }
    }

    // M5-4: Update 3-Stage Frontier Fog of War scouting vision (T-30)
    UpdateFogOfWar(gs);

    // 1.5 Multi-Phase Invasion 2nd Wave Spawner
    if (gs.invasionActive && gs.invasionSubWave > 0) {
        gs.invasionSubWaveTimer -= dt * timeScale;
        if (gs.invasionSubWaveTimer <= 0.0f) {
            gs.invasionSubWave = 0;
            int flankDir = (gs.invasionGateDir + 1) % 4;
            int sx = (flankDir == 1) ? 35 : (flankDir == 3 ? 4 : 20);
            int sy = (flankDir == 0) ? 4  : (flankDir == 2 ? 35 : 20);
            Monster dk = SpawnMonster(gs, DEMON_KNIGHT, 3, sx, sy, -1);
            dk.isInvasionRaider = true;
            Monster o1 = SpawnMonster(gs, ORC, 2, std::min(GRID_SIZE - 2, sx + 1), sy, -1);
            o1.isInvasionRaider = true;
            gs.monsters.push_back(dk);
            gs.monsters.push_back(o1);
            ShowBanner(gs, TR("경보: 마왕군 제2진(마왕기사 측면 기습)이 전장에 합류했습니다!",
                              "ALERT: Demon Wave Phase 2 (Flank Demon Knight) arrived!"), COLOR_HEALTH, 4.5f);
        }
    }

    // 2. Dynamic Seasonal & Biome Weather Particle Update (resolution-aware)
    int viewW = GetViewW();
    int viewH = GetViewH();
    bool hasWeatherParticles = (gs.currentSeason == WINTER || gs.currentWeather == WEATHER_BLIZZARD ||
                                gs.currentWeather == WEATHER_RAIN || gs.currentWeather == WEATHER_EMBER_STORM ||
                                gs.currentWeather == WEATHER_MIASMA);
    if (!headless && hasWeatherParticles) {
        for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
            if (gs.currentWeather == WEATHER_EMBER_STORM) {
                snowflakes[i].screenPos.y -= snowflakes[i].speed * 0.7f * dt;
                snowflakes[i].screenPos.x += snowflakes[i].drift * 14.0f * dt;
                if (snowflakes[i].screenPos.y < -10.0f) {
                    snowflakes[i].screenPos.y = (float)viewH + 10.0f;
                    snowflakes[i].screenPos.x = (float)GetRandomValue(0, viewW);
                }
            } else if (gs.currentWeather == WEATHER_RAIN) {
                snowflakes[i].screenPos.y += snowflakes[i].speed * 4.5f * dt;
                snowflakes[i].screenPos.x -= 95.0f * dt;
                if (snowflakes[i].screenPos.y > viewH) {
                    snowflakes[i].screenPos.y = -15.0f;
                    snowflakes[i].screenPos.x = (float)GetRandomValue(0, viewW + 120);
                }
            } else if (gs.currentWeather == WEATHER_MIASMA) {
                snowflakes[i].screenPos.x += (18.0f + snowflakes[i].drift * 8.0f) * dt;
                snowflakes[i].screenPos.y += sinf((float)i + gs.dayTimer) * 8.0f * dt;
                if (snowflakes[i].screenPos.x > viewW + 10.0f) {
                    snowflakes[i].screenPos.x = -10.0f;
                    snowflakes[i].screenPos.y = (float)GetRandomValue(0, viewH);
                }
            } else {
                float blizBoost = (gs.currentWeather == WEATHER_BLIZZARD) ? 2.0f : 1.0f;
                snowflakes[i].screenPos.y += snowflakes[i].speed * blizBoost * dt;
                snowflakes[i].screenPos.x += (snowflakes[i].drift * 8.0f - (gs.currentWeather == WEATHER_BLIZZARD ? 65.0f : 0.0f)) * dt;
                if (snowflakes[i].screenPos.y > viewH || snowflakes[i].screenPos.x < -15.0f) {
                    snowflakes[i].screenPos.y = -10.0f;
                    snowflakes[i].screenPos.x = (float)GetRandomValue(0, viewW + 80);
                }
            }
        }
    }

    // 3. Farmland (Winter Freeze unless Thermal Ward + Weather Mult), Backyards (Family Dividends) & Living Ward Pylons
    float growthThreshold = gs.researchPlow ? cfg.sim.cropGrowthPlow : cfg.sim.cropGrowthBase;
    float biomeFarmMult = GetBiomeFarmGrowthMult(gs.currentBiome);
    if (gs.currentWeather == WEATHER_RAIN) biomeFarmMult *= 1.35f;
    else if (gs.currentWeather == WEATHER_DROUGHT) biomeFarmMult *= 0.70f;
    float backyardInterval = fmaxf(5.0f, cfg.sim.backyardProduceInterval);
    float wardFuelMult = (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SCHOLAR) ? 0.80f : 1.0f;
    if (HasEdict(gs, EDICT_ARCANE_MINING)) wardFuelMult *= 0.65f;
    if (gs.factionRep[FACTION_CLERGY] < 30) wardFuelMult *= 1.30f; // Clergy Interdict penalty (independent of Edict!)
    if (gs.activeLegacyPerk == ENDING_ARCANE_HEGEMONY) wardFuelMult = 0.0f;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            Building& b = gs.grid[y][x];
            if (b.isRuined) continue;
            if (b.type == FARMLAND && b.farmState == 1) {
                bool thermalWarmed = IsTileUnderWard(gs, (float)x, (float)y, WARD_THERMAL);
                if (gs.currentSeason == WINTER && !thermalWarmed) continue; // Frozen in Winter unless heated by Thermal Ward!
                float fMult = biomeFarmMult * (thermalWarmed ? 1.35f : 1.0f);
                b.farmProgress += dt * timeScale * fMult;
                if (b.farmProgress >= growthThreshold) {
                    b.farmState = 2;
                    b.farmProgress = 0.0f;
                }
            } else if (b.type == PEASANT_HUT && b.level >= 2 &&
                       (b.backyard == BACKYARD_VEGETABLE || b.backyard == BACKYARD_COOP)) {
                bool thermalWarmed = IsTileUnderWard(gs, (float)x, (float)y, WARD_THERMAL);
                if (b.backyard == BACKYARD_VEGETABLE && gs.currentSeason == WINTER && !thermalWarmed) continue;
                std::vector<int> resFams;
                for (const auto& res : gs.npcs) {
                    if (!res.isAdventurer && res.homeX == x && res.homeY == y && res.familyId > 0) {
                        if (std::find(resFams.begin(), resFams.end(), res.familyId) == resFams.end()) {
                            resFams.push_back(res.familyId);
                        }
                    }
                }
                if (resFams.empty()) continue; // Empty houses with 0 residents cannot harvest backyard plots!
                b.backyardTimer += dt * timeScale;
                if (b.backyardTimer >= backyardInterval) {
                    b.backyardTimer -= backyardInterval;
                    if (b.backyard == BACKYARD_VEGETABLE) gs.townPlant += cfg.sim.backyardPlantYield;
                    else gs.townMeat += cfg.sim.backyardMeatYield;
                    // Closed-loop wholesale purchase (+6g from town treasury split across all resident families)
                    if (gs.gold >= 6) {
                        gs.gold -= 6;
                        gs.econ.dailyWagesPaid += 6;
                        float share = 6.0f / (float)resFams.size();
                        for (int fid : resFams) {
                            if (FamilyAccount* fa = FindFamilyAccount(gs, fid)) {
                                fa->gold += share;
                            }
                        }
                    }
                }
            } else if (b.type == WARD_PYLON && b.wardEnabled) {
                if (b.wardFuel <= 0.0f && gs.townDarkCore >= 1) {
                    gs.townDarkCore -= 1;
                    b.wardFuel += cfg.combat.ward.fuelPerCore;
                }
                if (b.wardFuel > 0.0f) {
                    float dailyBurn = (b.wardMode == WARD_THERMAL) ? cfg.combat.ward.thermalFuelPerDay
                                    : (b.wardMode == WARD_SNARE ? cfg.combat.ward.snareFuelPerDay
                                                                : cfg.combat.ward.sanctifiedFuelPerDay);
                    b.wardFuel = fmaxf(0.0f, b.wardFuel - (dailyBurn / dayDuration) * dt * timeScale * wardFuelMult);

                    // Active Ward Pylon Pulse every 3.5s (Snare stagger / Sanctified holy burn + ally heal)
                    b.workProgress += dt * timeScale;
                    if (b.workProgress >= 3.5f) {
                        b.workProgress = 0.0f;
                        float effR = GetWardEffectiveRadius(gs, b.wardMode);
                        if (b.wardMode == WARD_SNARE) {
                            bool hitAny = false;
                            for (auto& mon : gs.monsters) {
                                if (GridDist((float)x, (float)y, mon.gridPos.x, mon.gridPos.y) <= effR) {
                                    mon.attackTimer = fminf(mon.attackTimer, -0.5f);
                                    hitAny = true;
                                }
                            }
                            if (hitAny) SpawnWorldEffect(gs, Vector2{ (float)x, (float)y }, effR, Color{ 90, 195, 245, 255 }, 0, 0.55f);
                        } else if (b.wardMode == WARD_SANCTIFIED) {
                            bool pulsed = false;
                            for (int mIdx = (int)gs.monsters.size() - 1; mIdx >= 0; --mIdx) {
                                Monster& mon = gs.monsters[mIdx];
                                if (GridDist((float)x, (float)y, mon.gridPos.x, mon.gridPos.y) <= effR) {
                                    float burn = (mon.type == DEMON_KNIGHT || mon.isInvasionRaider) ? 8.0f : 4.0f;
                                    mon.health -= burn;
                                    pulsed = true;
                                    if (mon.health <= 0.0f) HandleMonsterKilled(gs, mIdx, -1);
                                }
                            }
                            for (auto& ally : gs.npcs) {
                                if (ally.health > 0.0f && (ally.isGuard || ally.isMilitia || ally.isAdventurer || ally.isLord) &&
                                    GridDist((float)x, (float)y, ally.gridPos.x, ally.gridPos.y) <= effR) {
                                    float maxA = GetAdventurerMaxHp(ally);
                                    if (ally.health < maxA) {
                                        ally.health = fminf(maxA, ally.health + 3.0f);
                                        pulsed = true;
                                    }
                                }
                            }
                            if (pulsed) SpawnWorldEffect(gs, Vector2{ (float)x, (float)y }, effR, COLOR_GOLD, 1, 0.65f);
                        }
                    }
                }
            }
        }
    }

    // 3.5 Physical On-Map Supply Caravan Movement
    if (gs.activeCaravan.active) {
        bool blockedByBandit = false;
        for (const auto& mon : gs.monsters) {
            if (GridDist(mon.gridPos.x, mon.gridPos.y, gs.activeCaravan.gridPos.x, gs.activeCaravan.gridPos.y) <= 2.2f) {
                blockedByBandit = true;
                break;
            }
        }
        if (!blockedByBandit) {
            gs.activeCaravan.gridPos.y = fmaxf(20.0f, gs.activeCaravan.gridPos.y - 0.85f * dt * timeScale);
            if (gs.activeCaravan.gridPos.y <= 21.0f) {
                CompleteSupplyCaravanDelivery(gs);
            }
        }
    }

    // 4. Timers & Floating Texts
    if (gs.globalAutoHouseUpgrade) {
        timers.autonomousUpgradeTimer += dt * timeScale;
        float checkInt = fmaxf(5.0f, cfg.sim.autonomousCheckInterval);
        if (timers.autonomousUpgradeTimer >= checkInt) {
            timers.autonomousUpgradeTimer -= checkInt;
            ProcessAutonomousFamilyDevelopment(gs);
        }
    }
    if (gs.bannerTimer > 0.0f) gs.bannerTimer -= dt;
    if (gs.deceasedNotifyTimer > 0.0f) gs.deceasedNotifyTimer -= dt;
    if (gs.taxNotifyTimer > 0.0f) gs.taxNotifyTimer -= dt;

    for (int ft = (int)gs.floatTexts.size() - 1; ft >= 0; --ft) {
        gs.floatTexts[ft].timer -= dt;
        gs.floatTexts[ft].worldPos.y -= 12.0f * dt;
        if (gs.floatTexts[ft].timer <= 0.0f) {
            gs.floatTexts.erase(gs.floatTexts.begin() + ft);
        }
    }
    for (int ef = (int)gs.worldEffects.size() - 1; ef >= 0; --ef) {
        gs.worldEffects[ef].timer += dt;
        if (gs.worldEffects[ef].timer >= gs.worldEffects[ef].duration) {
            gs.worldEffects.erase(gs.worldEffects.begin() + ef);
        }
    }

    // 5. Wild Monster Spawn (Spring Day 3+ / any later season or sector)
    bool raidsUnlocked = (gs.currentSeason != SPRING || gs.currentDay >= 3 || gs.frontierSector > 1);
    if (raidsUnlocked) {
        timers.monsterSpawnTimer += dt * timeScale;
        if (timers.monsterSpawnTimer >= cfg.sim.monsterSpawnInterval) {
            timers.monsterSpawnTimer = 0.0f;
            if ((int)gs.monsters.size() < cfg.sim.wildMonsterCapBase + gs.frontierSector) {
                MonsterType t = (GetRandomValue(0, 1) == 0) ? SLIME : WOLF;
                gs.monsters.push_back(SpawnMonster(gs, t, gs.territoryLevel));
            }
        }
    }

    // 6. Housing & Guard Auto-Sync
    int lodgingsCount = 0;
    int watchtowerCount = 0;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (gs.grid[y][x].isRuined) continue;
            if (gs.grid[y][x].type == ADVENTURER_LODGING) lodgingsCount++;
            if (gs.grid[y][x].type == WATCHTOWER) watchtowerCount++;
        }
    }
    int housingCapacity = GetTotalHousingCapacity(gs);
    int housingAdventurerCapacity = lodgingsCount * 4; // 1 Inn houses a full 4-member party!
    int maxNpcs = cfg.sim.maxNpcs;

    {
        int currentGuards = 0;
        for (const auto& npc : gs.npcs) if (npc.isGuard) currentGuards++;
        int effGuardWage = std::max(10, (int)roundf((float)cfg.economy.guardDailyWage * GetWagePolicyMult(gs.wagePolicy)));

        if (currentGuards < watchtowerCount && gs.gold >= effGuardWage) {
            for (auto& npc : gs.npcs) {
                if (!npc.isLord && !npc.isGuard && !npc.isAdventurer && !npc.isMilitia && !npc.isSleeping) {
                    npc.isGuard = true;
                    npc.isWorking = false;
                    npc.isForaging = false;
                    npc.headingToTrade = false;
                    npc.headingToPickItem = false;
                    npc.path.clear();
                    npc.isIdle = true;
                    npc.idleTimer = 0.1f;
                    gs.floatTexts.push_back(FloatingText{
                        TR("경비병 자동 배치!", "Guard Auto-Assigned!"),
                        GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.5f, COLOR_GOLD
                    });
                    break;
                }
            }
        } else if (currentGuards > watchtowerCount) {
            for (int gi = (int)gs.npcs.size() - 1; gi >= 0; --gi) {
                if (gs.npcs[gi].isGuard) {
                    gs.npcs[gi].isGuard = false;
                    gs.npcs[gi].isGuarding = false;
                    gs.npcs[gi].guardTargetX = -1;
                    gs.npcs[gi].guardTargetY = -1;
                    gs.npcs[gi].path.clear();
                    gs.npcs[gi].isIdle = true;
                    break;
                }
            }
        }
    }

    // 7. Immigrant & Adventurer Spawners (Civilian housing counts civilians only; scaled by Prosperity & Festival!)
    float prospImmMult = (gs.prosperityScore >= 60) ? 0.80f : (gs.prosperityScore < 25 ? 1.30f : 1.0f);
    int currentCivilians = 0;
    for (const auto& person : gs.npcs) if (!person.isAdventurer && !person.isLord) currentCivilians++;
    if (currentCivilians < housingCapacity && (int)gs.npcs.size() < maxNpcs) {
        timers.immigrantTimer += dt * timeScale;
        if (timers.immigrantTimer >= cfg.sim.immigrantInterval * prospImmMult) {
            timers.immigrantTimer = 0.0f;
            // Match actual Peasant Hut vacancy so new citizens never strand homeless when huts are family-full!
            bool hasFreeFamSlot = false;
            int joinableFamId = 0;
            std::string joinableFamName;
            for (int hy = 0; hy < GRID_SIZE; ++hy) {
                for (int hx = 0; hx < GRID_SIZE; ++hx) {
                    const Building& hb = gs.grid[hy][hx];
                    if (hb.isRuined || hb.type != PEASANT_HUT) continue;
                    int occ = 0;
                    std::vector<int> hfams;
                    for (const auto& p : gs.npcs) {
                        if (!p.isLord && p.homeX == hx && p.homeY == hy) {
                            occ++;
                            if (!p.isAdventurer && p.familyId > 0 &&
                                std::find(hfams.begin(), hfams.end(), p.familyId) == hfams.end()) {
                                hfams.push_back(p.familyId);
                            }
                        }
                    }
                    if (occ >= GetHousePopCapacity(hb.level)) continue;
                    if ((int)hfams.size() < GetHouseFamilyCapacity(hb.level)) hasFreeFamSlot = true;
                    if (joinableFamId == 0 && !hfams.empty()) {
                        joinableFamId = hfams[0];
                        joinableFamName = GetFamilyNameById(gs, joinableFamId);
                    }
                }
            }
            int targetFamId = 0;
            std::string targetFamName;
            if (!hasFreeFamSlot || (joinableFamId > 0 && GetRandomValue(0, 1) == 0)) {
                targetFamId = joinableFamId;
                targetFamName = joinableFamName;
            }
            gs.npcs.push_back(SpawnCitizen(gs, 20, 18, targetFamId, targetFamName));
            ShowBanner(gs, TR("환영: 새로운 가족 주민이 영지에 합류했습니다!",
                              "WELCOME: A new family member arrived in your keep!"), COLOR_MOOD, 3.0f);
        }
    } else {
        timers.immigrantTimer = 0.0f;
    }

    int currentAdventurers = 0;
    for (const auto& person : gs.npcs) if (person.isAdventurer) currentAdventurers++;
    if (currentAdventurers < housingAdventurerCapacity && (int)gs.npcs.size() < maxNpcs && raidsUnlocked) {
        float advInt = cfg.sim.adventurerImmigrantInterval * prospImmMult * (HasEdict(gs, EDICT_FREE_PORT) ? 0.50f : 1.0f);
        if (gs.marketRegime == MARKET_GUILD_FESTIVAL) advInt *= 0.70f;
        if (gs.factionRep[FACTION_ADVENTURERS] < 30) advInt *= 2.0f; // Guild Boycott slows arrivals!
        timers.adventurerImmigrantTimer += dt * timeScale;
        if (timers.adventurerImmigrantTimer >= advInt) {
            timers.adventurerImmigrantTimer = 0.0f;
            NPC adv = SpawnAdventurer(gs, 20, 18);
            if (gs.factionRep[FACTION_CLERGY] < 30 && adv.advClass == ADV_CLERIC) {
                adv.advClass = ADV_WARRIOR; // Clergy Interdict: Clerics refuse to join!
                adv.health = GetAdventurerMaxHp(adv);
            }
            if (gs.factionRep[FACTION_ADVENTURERS] >= 75) adv.adventurerLevel = std::max(adv.adventurerLevel, 2);
            gs.npcs.push_back(adv);
            UpdateAdventurerParties(gs);
            ShowBanner(gs, TR("환영: 새로운 모험가가 여관에 도착했습니다!",
                              "WELCOME: A new Adventurer arrived at the Inn!"), COLOR_INN, 3.0f);
        }
    } else {
        timers.adventurerImmigrantTimer = 0.0f;
    }

    // 8. NPC AI & Military/Dungeons/Campaign Update + Ambient & Combat VFX
    UpdateNPCs(gs, dt, timeScale, isSleepHour, ui.selectedNpcIndex);
    UpdateMilitaryAndDungeons(gs, dt, timeScale);
    UpdateWorldVfxAndAmbient(gs, dt, timeScale, headless);
    if (gs.onboardingStage > 0) UpdateOnboardingProgress(gs);

    // 9. Hostile Monster AI (Real Fence Collision & Breaching, 4 Unique Monster Abilities, Poison DoT, Caravan Ambush)
    FormationStats formStats = GetFormationStats(gs.formation);
    // Wake defenders during active night invasions when raiders approach Town Square
    if (gs.invasionActive) {
        bool raiderNear = false;
        for (const auto& mon : gs.monsters) {
            if (mon.isInvasionRaider && GridDist(mon.gridPos.x, mon.gridPos.y, 20.0f, 20.0f) <= 9.0f) {
                raiderNear = true;
                break;
            }
        }
        if (raiderNear) {
            for (auto& n : gs.npcs) {
                if (n.isSleeping && (n.isGuard || n.isAdventurer || n.isMilitia)) {
                    n.isSleeping = false;
                }
            }
        }
    }

    for (int m = (int)gs.monsters.size() - 1; m >= 0; --m) {
        Monster& mon = gs.monsters[m];
        mon.walkTimer += dt;
        if (mon.abilityTimer > 0.0f) mon.abilityTimer = fmaxf(0.0f, mon.abilityTimer - dt * timeScale);

        // Venom Enchant Poison DoT (-5 HP/s)
        if (mon.poisonTimer > 0.0f) {
            mon.poisonTimer = fmaxf(0.0f, mon.poisonTimer - dt * timeScale);
            mon.health -= 5.0f * dt * timeScale;
            if (mon.health <= 0.0f) {
                HandleMonsterKilled(gs, m, mon.lastPoisonerNpcId);
                continue;
            }
        }

        // Wolf Pack Tactics check (another wolf within 3.5t => +25% speed & +30% dmg)
        bool wolfPackActive = false;
        if (mon.type == WOLF) {
            for (size_t om = 0; om < gs.monsters.size(); ++om) {
                if ((int)om == m || gs.monsters[om].type != WOLF) continue;
                if (GridDist(mon.gridPos.x, mon.gridPos.y, gs.monsters[om].gridPos.x, gs.monsters[om].gridPos.y) <= 3.5f) {
                    wolfPackActive = true;
                    break;
                }
            }
        }

        int closestNpcIdx = -1;
        float closestNpcDist = 999.0f;
        for (size_t i = 0; i < gs.npcs.size(); ++i) {
            if (gs.npcs[i].isSleeping) continue;
            float dx = mon.gridPos.x - gs.npcs[i].gridPos.x;
            float dy = mon.gridPos.y - gs.npcs[i].gridPos.y;
            float d = sqrtf(dx * dx + dy * dy);
            if ((gs.npcs[i].isGuard || gs.npcs[i].isMilitia) && d < 2.2f) d -= 1.5f;
            if (gs.npcs[i].isAdventurer && gs.npcs[i].advClass == ADV_WARRIOR && d < 4.0f) d -= 1.5f;
            // Wolves hunt unarmored backline / civilians preferentially
            if (mon.type == WOLF && (gs.npcs[i].advClass == ADV_ARCHER || gs.npcs[i].advClass == ADV_MAGE ||
                                     (!gs.npcs[i].isGuard && !gs.npcs[i].isMilitia && !gs.npcs[i].isAdventurer))) {
                d -= 1.2f;
            }
            if (d < closestNpcDist) { closestNpcDist = d; closestNpcIdx = (int)i; }
        }

        float aggroRange = mon.isInvasionRaider ? 8.5f : 5.5f;
        if (closestNpcIdx != -1 && closestNpcDist <= aggroRange) {
            mon.hasTarget = true;
            mon.targetNpcId = gs.npcs[closestNpcIdx].id;
            mon.roamTarget = gs.npcs[closestNpcIdx].gridPos;
        } else {
            mon.hasTarget = false;
            mon.targetNpcId = -1;
        }

        // REAL Grid-based Fence Collision (respects placed & demolished fences everywhere on map!)
        auto blockingFenceAt = [&](float nx, float ny, int& outFx, int& outFy) -> bool {
            int gx = (int)floor(nx + 0.5f);
            int gy = (int)floor(ny + 0.5f);
            if (gx < 0 || gx >= GRID_SIZE || gy < 0 || gy >= GRID_SIZE) return true;
            if (gs.grid[gy][gx].type == FENCE && !gs.grid[gy][gx].isRuined) {
                outFx = gx; outFy = gy;
                return true;
            }
            return false;
        };

        auto tryBreachFence = [&](int fx, int fy) {
            if (fx < 0 || fx >= GRID_SIZE || fy < 0 || fy >= GRID_SIZE) return;
            Building& fb = gs.grid[fy][fx];
            if (fb.type != FENCE || fb.isRuined) return;
            if (!(mon.type == ORC || mon.type == DEMON_KNIGHT || mon.isInvasionRaider || mon.isBoss)) return;
            mon.attackTimer += dt * timeScale;
            if (mon.attackTimer >= 1.0f) {
                mon.attackTimer = 0.0f;
                float bDmg = (mon.type == DEMON_KNIGHT || mon.isBoss) ? 28.0f : 16.0f;
                fb.hp = fmaxf(0.0f, fb.hp - bDmg);
                TriggerMonsterAttackAnim(mon, Vector2{ (float)fx, (float)fy }, 0.44f);
                SpawnCombatSlash(gs, mon.gridPos, Vector2{ (float)fx, (float)fy }, COLOR_HEALTH, 20.0f);
                SpawnImpactSparks(gs, Vector2{ (float)fx, (float)fy }, COLOR_FIREWOOD, 7, 1);
                PlayWorldSfx(SFX_HIT, Vector2{ (float)fx, (float)fy }, 0.85f);
                TriggerCameraShake(2.8f);
                NotifyCombatAudioActivity(0.85f);
                SpawnWorldEffect(gs, Vector2{ (float)fx, (float)fy }, 0.9f, COLOR_HEALTH, 2, 0.35f);
                gs.floatTexts.push_back(FloatingText{ "-" + std::to_string((int)bDmg) + TR(" 성벽", " Wall"),
                                                      GetIsometricPos((float)fx, (float)fy), 1.0f, COLOR_HEALTH });
                if (fb.hp <= 0.0f) {
                    fb.isRuined = true;
                    ShowBanner(gs, TR("경고: 성벽 울타리가 마왕군에게 돌파당했습니다!",
                                      "BREACH: Raiders shattered a perimeter Fence!"), COLOR_HEALTH, 3.5f);
                    AddChronicleEntry(gs, 3, TR("접경 성벽 일부 돌파됨", "Perimeter fence breached by raiders"), fx, fy);
                }
            }
        };

        int tgtIdx = FindNpcById(gs, mon.targetNpcId);
        float mSpeedMult = mon.isInvasionRaider ? cfg.combat.invasion.raiderSpeedMult : 1.0f;
        if (wolfPackActive) mSpeedMult *= 1.25f;
        if (IsTileUnderWard(gs, mon.gridPos.x, mon.gridPos.y, WARD_SNARE)) {
            mSpeedMult *= cfg.combat.ward.snareSpeedMult;
        }

        // Ambush unescorted Supply Caravan (escorted / Guild-Charter caravans are protected from wild mob stalling!)
        if (gs.activeCaravan.active && !gs.activeCaravan.escorted && !mon.hasTarget &&
            GridDist(mon.gridPos.x, mon.gridPos.y, gs.activeCaravan.gridPos.x, gs.activeCaravan.gridPos.y) <= 7.0f) {
            float dx = gs.activeCaravan.gridPos.x - mon.gridPos.x;
            float dy = gs.activeCaravan.gridPos.y - mon.gridPos.y;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist > 0.6f) {
                float step = fminf(dist, mon.moveSpeed * mSpeedMult * dt * timeScale);
                mon.facingDir = ComputeIsoFacing4(dx, dy, mon.facingDir);
                mon.gridPos.x += (dx / dist) * step;
                mon.gridPos.y += (dy / dist) * step;
            } else {
                mon.attackTimer += dt * timeScale;
                if (mon.attackTimer >= 1.0f) {
                    mon.attackTimer = 0.0f;
                    gs.activeCaravan.hp = fmaxf(20.0f, gs.activeCaravan.hp - 12.0f);
                    gs.activeCaravan.ambushed = true;
                    TriggerMonsterAttackAnim(mon, gs.activeCaravan.gridPos, 0.42f);
                    SpawnImpactSparks(gs, gs.activeCaravan.gridPos, COLOR_HEALTH, 6, 1);
                    gs.floatTexts.push_back(FloatingText{ TR("-12 마차 피격!", "-12 Cart Hit!"),
                                                          GetIsometricPos(gs.activeCaravan.gridPos.x, gs.activeCaravan.gridPos.y), 1.1f, COLOR_HEALTH });
                }
            }
            continue;
        }

        if (mon.hasTarget && tgtIdx >= 0) {
            float dx = mon.roamTarget.x - mon.gridPos.x;
            float dy = mon.roamTarget.y - mon.gridPos.y;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist > 0.25f) {
                float step = fminf(dist, mon.moveSpeed * mSpeedMult * dt * timeScale);
                mon.facingDir = ComputeIsoFacing4(dx, dy, mon.facingDir);
                float nx = mon.gridPos.x + (dx / dist) * step;
                float ny = mon.gridPos.y + (dy / dist) * step;
                int bfx = -1, bfy = -1;
                if (!blockingFenceAt(nx, ny, bfx, bfy)) {
                    mon.gridPos.x = nx; mon.gridPos.y = ny;
                } else {
                    tryBreachFence(bfx, bfy);
                }
            } else {
                // Orc Bloodlust (<50% HP => +35% attack speed)
                float atkRate = (mon.type == ORC && mon.health < mon.maxHealth * 0.50f) ? 1.35f : 1.0f;
                mon.attackTimer += dt * timeScale * atkRate;
                if (mon.attackTimer >= 1.0f) {
                    mon.attackTimer = 0.0f;
                    auto applyHitToVictim = [&](NPC& victim, float baseDmg, bool isAoe, float extraMoraleShock) {
                        float dmg = baseDmg;
                        if (victim.isGuard || victim.isAdventurer || victim.isMilitia || victim.isLord) dmg *= 0.65f;
                        if (victim.isAdventurer && victim.advClass == ADV_WARRIOR) dmg *= 0.78f;
                        if (IsPartyGoldenSynergyActive(gs, victim)) dmg *= 0.85f;
                        if (IsPartyPaladinAuraActive(gs, victim)) dmg *= 0.90f;
                        if (victim.namedTrait == 3) dmg *= 0.85f; // Bastion Warden real -15% DMG taken!
                        dmg *= GetArmorMitigationMult(victim);
                        if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_KNIGHT &&
                            (victim.isGuard || victim.isMilitia || victim.isLord)) {
                            dmg *= 0.90f;
                        }
                        if (gs.lordSkillBuffTimer > 0.0f && IsWithinLordAura(gs, victim.gridPos)) {
                            if (gs.lordActiveBuffOrigin == (int)LORD_KNIGHT) dmg *= 0.75f;
                            else if (gs.lordActiveBuffOrigin == (int)LORD_SCHOLAR) dmg *= 0.50f;
                        }
                        if (isAoe && gs.formation == FORM_SKIRMISH && (victim.isMilitia || victim.isHiredMerc || victim.isLord)) {
                            dmg *= 0.50f; // Skirmish formation halves AoE blast damage!
                        }
                        float aWear = (mon.type == ORC || mon.type == DEMON_KNIGHT || mon.isInvasionRaider) ? 4.0f : 2.0f;
                        ApplyEquipmentWear(gs, victim, 0.0f, aWear);

                        bool isTroop = (victim.isMilitia || victim.isHiredMerc || victim.isLord);
                        if (isTroop) {
                            dmg *= formStats.dmgTakenMult;
                            float moraleMult = formStats.moraleDrainMult;
                            if (IsWithinLordAura(gs, victim.gridPos)) {
                                moraleMult *= (1.0f - cfg.combat.lord.auraMoraleSave);
                            }
                            if (victim.namedTrait == 3) moraleMult *= 0.85f;
                            if (HasActiveMemorial(gs)) {
                                moraleMult *= gs.bereavementPension ? 0.85f : 0.90f;
                            }
                            if (HasEdict(gs, EDICT_MARTIAL_LAW)) moraleMult *= 0.80f;

                            int nearbyHostiles = 0;
                            for (const auto& om : gs.monsters) {
                                if (GridDist(om.gridPos.x, om.gridPos.y, victim.gridPos.x, victim.gridPos.y) <= 1.8f) nearbyHostiles++;
                            }
                            if (nearbyHostiles >= 2 && !formStats.flankImmune) {
                                dmg *= 1.20f;
                                victim.morale = fmaxf(0.0f, victim.morale - 6.0f * moraleMult);
                            }
                            victim.morale = fmaxf(0.0f, victim.morale - (fmaxf(2.0f, dmg * 0.45f) + extraMoraleShock) * moraleMult);
                        }
                        victim.health = fmaxf(0.0f, victim.health - dmg);
                        victim.mood = fmaxf(0.0f, victim.mood - 15.0f);
                        TriggerMonsterAttackAnim(mon, victim.gridPos, 0.44f);
                        TriggerNpcHitReaction(victim, mon.gridPos);
                        SpawnCombatSlash(gs, mon.gridPos, victim.gridPos, COLOR_HEALTH, isAoe ? 24.0f : 17.0f);
                        SpawnImpactSparks(gs, victim.gridPos, COLOR_HEALTH, isAoe ? 8 : 5, 1);
                        PlayWorldSfx(SFX_HIT, victim.gridPos, isAoe ? 0.90f : 0.72f);
                        if (isAoe) TriggerCameraShake(3.2f);
                        NotifyCombatAudioActivity(0.85f);
                        gs.floatTexts.push_back(FloatingText{ "-" + std::to_string((int)dmg) + " HP",
                                                              GetIsometricPos(victim.gridPos.x, victim.gridPos.y), 1.4f, COLOR_HEALTH });
                    };

                    float baseDmg = (mon.type == SLIME) ? cfg.combat.slime.damage
                                  : (mon.type == WOLF ? cfg.combat.wolf.damage
                                                      : (mon.type == ORC ? cfg.combat.orc.damage : cfg.combat.demonKnight.damage));
                    if (mon.isBoss) baseDmg *= 1.35f;
                    if (wolfPackActive) baseDmg *= 1.30f;

                    // Demon Knight Dread Cleave (6s CD): 1.8t AoE sweep + -15 morale shock!
                    if (mon.type == DEMON_KNIGHT && mon.abilityTimer <= 0.0f) {
                        mon.abilityTimer = 6.0f;
                        SpawnWorldEffect(gs, mon.gridPos, 1.9f, COLOR_HEALTH, 0, 0.70f);
                        gs.floatTexts.push_back(FloatingText{ TR("공포의 일격!", "Dread Cleave!"),
                                                              GetIsometricPos(mon.gridPos.x, mon.gridPos.y), 1.6f, COLOR_HEALTH });
                        for (auto& ally : gs.npcs) {
                            if (ally.health > 0.0f && !ally.isSleeping &&
                                GridDist(mon.gridPos.x, mon.gridPos.y, ally.gridPos.x, ally.gridPos.y) <= 1.9f) {
                                applyHitToVictim(ally, baseDmg * 1.15f, true, 15.0f);
                            }
                        }
                    } else {
                        applyHitToVictim(gs.npcs[tgtIdx], baseDmg, false, 0.0f);
                        // Orc 3rd-Hit Cleave (hits a second nearby ally within 1.5t for 70% dmg)
                        if (mon.type == ORC && (++mon.hitCounter % 3 == 0)) {
                            SpawnWorldEffect(gs, mon.gridPos, 1.4f, COLOR_HUNGER, 2, 0.45f);
                            for (size_t oi = 0; oi < gs.npcs.size(); ++oi) {
                                if ((int)oi == tgtIdx || gs.npcs[oi].health <= 0.0f || gs.npcs[oi].isSleeping) continue;
                                if (GridDist(mon.gridPos.x, mon.gridPos.y, gs.npcs[oi].gridPos.x, gs.npcs[oi].gridPos.y) <= 1.5f) {
                                    applyHitToVictim(gs.npcs[oi], baseDmg * 0.70f, true, 0.0f);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
        } else if (mon.isInvasionRaider) {
            float tx = 20.0f, ty = 20.0f;
            float dToGateAxisX = fabsf(mon.gridPos.x - 20.0f);
            float dToGateAxisY = fabsf(mon.gridPos.y - 20.0f);
            const float FI_MIN = 14.0f, FI_MAX = 26.0f;
            bool outside = !(mon.gridPos.x >= FI_MIN && mon.gridPos.x <= FI_MAX && mon.gridPos.y >= FI_MIN && mon.gridPos.y <= FI_MAX);
            if (outside && dToGateAxisX > 0.65f && dToGateAxisY > 0.65f) {
                if (dToGateAxisX <= dToGateAxisY) { tx = 20.0f; ty = mon.gridPos.y; }
                else { tx = mon.gridPos.x; ty = 20.0f; }
            }
            float dx = tx - mon.gridPos.x;
            float dy = ty - mon.gridPos.y;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist > 0.25f) {
                float step = fminf(dist, mon.moveSpeed * mSpeedMult * dt * timeScale);
                mon.facingDir = ComputeIsoFacing4(dx, dy, mon.facingDir);
                float nx = mon.gridPos.x + (dx / dist) * step;
                float ny = mon.gridPos.y + (dy / dist) * step;
                int bfx = -1, bfy = -1;
                if (!blockingFenceAt(nx, ny, bfx, bfy)) {
                    mon.gridPos.x = nx; mon.gridPos.y = ny;
                } else {
                    tryBreachFence(bfx, bfy);
                }
            }
        } else {
            mon.roamTimer -= dt * timeScale;
            if (mon.roamTimer <= 0.0f) {
                mon.roamTimer = (float)GetRandomValue(40, 100) / 10.0f;
                int rx = GetRandomValue(0, GRID_SIZE - 1);
                int ry = GetRandomValue(0, GRID_SIZE - 1);
                for (int tries = 0; tries < 8 && (rx >= 13 && rx <= 27 && ry >= 13 && ry <= 27); ++tries) {
                    rx = GetRandomValue(0, GRID_SIZE - 1);
                    ry = GetRandomValue(0, GRID_SIZE - 1);
                }
                mon.roamTarget = Vector2{ (float)rx, (float)ry };
            }
            float dx = mon.roamTarget.x - mon.gridPos.x;
            float dy = mon.roamTarget.y - mon.gridPos.y;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist > 0.2f) {
                float step = fminf(dist, mon.moveSpeed * dt * timeScale);
                mon.facingDir = ComputeIsoFacing4(dx, dy, mon.facingDir);
                float nx = mon.gridPos.x + (dx / dist) * step;
                float ny = mon.gridPos.y + (dy / dist) * step;
                int bfx = -1, bfy = -1;
                if (!blockingFenceAt(nx, ny, bfx, bfy)) {
                    mon.gridPos.x = nx; mon.gridPos.y = ny;
                }
            }
        }
    }

    // Prune inactive dropped items and stale watchtower cooldowns
    gs.droppedItems.erase(
        std::remove_if(gs.droppedItems.begin(), gs.droppedItems.end(),
                       [](const DroppedItem& di) { return !di.active || di.count <= 0; }),
        gs.droppedItems.end());
    gs.wtCooldowns.erase(
        std::remove_if(gs.wtCooldowns.begin(), gs.wtCooldowns.end(),
                       [&](const WatchtowerCooldown& wtc) {
                           return wtc.x < 0 || wtc.x >= GRID_SIZE || wtc.y < 0 || wtc.y >= GRID_SIZE ||
                                  gs.grid[wtc.y][wtc.x].type != WATCHTOWER;
                       }),
        gs.wtCooldowns.end());

    // 10. Watchtower Defense Archery
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (gs.grid[y][x].type == WATCHTOWER) {
                bool found = false;
                for (auto& wtc : gs.wtCooldowns) {
                    if (wtc.x == x && wtc.y == y) { wtc.timer -= dt * timeScale; found = true; break; }
                }
                if (!found) gs.wtCooldowns.push_back(WatchtowerCooldown{ x, y, 0.0f });
            }
        }
    }

    for (auto& wtc : gs.wtCooldowns) {
        if (gs.grid[wtc.y][wtc.x].type != WATCHTOWER) continue;
        bool isManned = false;
        for (const auto& worker : gs.npcs) {
            if (worker.isGuard && worker.isGuarding && worker.guardTargetX == wtc.x && worker.guardTargetY == wtc.y) {
                float d = sqrtf((worker.gridPos.x - wtc.x) * (worker.gridPos.x - wtc.x) +
                                (worker.gridPos.y - wtc.y) * (worker.gridPos.y - wtc.y));
                if (d < 0.25f) { isManned = true; break; }
            }
        }
        if (isManned && wtc.timer <= 0.0f) {
            float wtRange = cfg.combat.watchtower.range - ((gs.currentWeather == WEATHER_BLIZZARD) ? 1.5f : 0.0f);
            int prio = gs.grid[wtc.y][wtc.x].wtPriority;
            int targetMonIdx = -1;
            float bestScore = 99999.0f;
            for (size_t m = 0; m < gs.monsters.size(); ++m) {
                float d = sqrtf((wtc.x - gs.monsters[m].gridPos.x) * (wtc.x - gs.monsters[m].gridPos.x) +
                                (wtc.y - gs.monsters[m].gridPos.y) * (wtc.y - gs.monsters[m].gridPos.y));
                if (d > wtRange) continue;
                float score = d;
                if (prio == 1) { // Boss / Raider Priority
                    if (gs.monsters[m].isBoss) score -= 100.0f;
                    else if (gs.monsters[m].isInvasionRaider || gs.monsters[m].type == DEMON_KNIGHT) score -= 50.0f;
                } else if (prio == 2) { // Low HP Finisher
                    score = gs.monsters[m].health;
                }
                if (score < bestScore) { bestScore = score; targetMonIdx = (int)m; }
            }
            if (targetMonIdx != -1) {
                wtc.timer = cfg.combat.watchtower.arrowCooldown;
                Arrow arrow;
                arrow.currentPos = GetIsometricPos((float)wtc.x, (float)wtc.y);
                arrow.currentPos.y -= 40.0f;
                arrow.targetWorldPos = GetIsometricPos(gs.monsters[targetMonIdx].gridPos.x, gs.monsters[targetMonIdx].gridPos.y);
                arrow.speed = cfg.combat.watchtower.arrowSpeed;
                arrow.damage = cfg.combat.watchtower.arrowDamage * (HasEdict(gs, EDICT_MARTIAL_LAW) ? 1.20f : 1.0f);
                arrow.active = true;
                gs.arrows.push_back(arrow);
                PlayWorldSfx(SFX_BOW, Vector2{ (float)wtc.x, (float)wtc.y }, 0.58f);
            }
        }
    }

    for (int a = (int)gs.arrows.size() - 1; a >= 0; --a) {
        Arrow& arr = gs.arrows[a];
        float dx = arr.targetWorldPos.x - arr.currentPos.x;
        float dy = arr.targetWorldPos.y - arr.currentPos.y;
        float d = sqrtf(dx * dx + dy * dy);
        float step = arr.speed * dt * timeScale;
        if (d > fmaxf(8.0f, step)) {
            arr.currentPos.x += (dx / d) * step;
            arr.currentPos.y += (dy / d) * step;
        } else {
            int hitMonIdx = -1;
            float bestHitD = 1.8f;
            Vector2 targetCart = GetCartesianCoords(arr.targetWorldPos);
            for (size_t m = 0; m < gs.monsters.size(); ++m) {
                float dist = sqrtf((targetCart.x - gs.monsters[m].gridPos.x) * (targetCart.x - gs.monsters[m].gridPos.x) +
                                   (targetCart.y - gs.monsters[m].gridPos.y) * (targetCart.y - gs.monsters[m].gridPos.y));
                if (dist < bestHitD) { bestHitD = dist; hitMonIdx = (int)m; }
            }
            if (hitMonIdx != -1 && arr.damage > 0.0f) {
                float arrDmg = arr.damage;
                if (gs.monsters[hitMonIdx].type == DEMON_KNIGHT) arrDmg *= 0.65f; // Heavy Demon Plate resists arrows!
                if (IsTileUnderWard(gs, gs.monsters[hitMonIdx].gridPos.x, gs.monsters[hitMonIdx].gridPos.y, WARD_SANCTIFIED)) {
                    arrDmg *= cfg.combat.ward.sanctifiedDmgMult;
                }
                if (gs.factionRep[FACTION_CLERGY] >= 75) {
                    arrDmg *= 1.15f;
                }
                gs.monsters[hitMonIdx].health -= arrDmg;
                TriggerMonsterHitReaction(gs.monsters[hitMonIdx], GetCartesianCoords(arr.currentPos));
                SpawnImpactSparks(gs, gs.monsters[hitMonIdx].gridPos, arr.isMagic ? arr.tint : COLOR_GOLD, 6, arr.isMagic ? 2 : 1);
                gs.floatTexts.push_back(FloatingText{ "-" + std::to_string((int)arrDmg) + " HP",
                                                      GetIsometricPos(gs.monsters[hitMonIdx].gridPos.x, gs.monsters[hitMonIdx].gridPos.y), 1.0f, COLOR_BORDER });
                if (gs.monsters[hitMonIdx].health <= 0.0f) {
                    HandleMonsterKilled(gs, hitMonIdx, -1);
                }
            }
            gs.arrows.erase(gs.arrows.begin() + a);
        }
    }
}
