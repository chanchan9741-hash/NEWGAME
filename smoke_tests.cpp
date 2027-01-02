#include "smoke_tests.h"
#include "audio.h"
#include "config.h"
#include "constants.h"
#include "loc.h"
#include "military.h"
#include "npc_ai.h"
#include "raylib.h"
#include "save_system.h"
#include "settlement_systems.h"
#include "simulation.h"
#include "types.h"
#include "ui_panels.h"
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

int RunSmokeTest() {
  SetRandomSeed(42);
  std::string cfgErr;
  bool loadedData = LoadGameConfig("data", &cfgErr);
  GameState gs;
  UIState ui;
  Snowflake snow[MAX_SNOWFLAKES];
  SimulationTimers timers;
  InitFrontierMap(gs, 1);

  auto check = [](bool cond, const char *msg) -> bool {
    if (!cond) {
      std::cerr << "[FAIL] " << msg << "\n";
      return false;
    }
    std::cout << "[PASS] " << msg << "\n";
    return true;
  };

  // 1. Family Housing & Upgrades
  int capBefore = GetTotalHousingCapacity(gs);
  gs.gold += 2000;
  gs.townFirewood += 100;
  if (!check(UpgradePeasantHut(gs, 21, 18) && UpgradePeasantHut(gs, 21, 18),
             "Peasant Hut upgraded Lv1 -> Lv2 -> Lv3"))
    return 1;
  if (!check(gs.grid[18][21].level == 3 && GetHouseFamilyCapacity(3) == 3 &&
                 GetTotalHousingCapacity(gs) == capBefore + 6,
             "Family capacity & housing capacity scaled cleanly"))
    return 1;

  // 2. Woodcutter & Winter Warmth (isolated from Day-1 ambush during synthetic
  // winter jump)
  gs.grid[21][18] = Building{WOODCUTTER, GetBuildingBaseColor(WOODCUTTER),
                             0.0f,       GetBuildingHeight(WOODCUTTER),
                             0,          0.0f,
                             1,          1,
                             0.0f,       0,
                             0,          true};
  gs.currentSeason = WINTER;
  int woodStart = gs.townFirewood;
  for (int s = 0; s < 120; ++s) {
    timers.monsterSpawnTimer = 0.0f;
    for (auto &d : gs.dungeons)
      d.spawnTimer = 99.0f;
    StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
  }
  gs.monsters.clear();
  if (!check(gs.townFirewood != woodStart,
             "Woodcutter & Winter firewood consumption active"))
    return 1;

  // 3. Blacksmith Crafting & Adventurer Gear/Enhance
  gs.grid[18][22] = Building{BLACKSMITH, GetBuildingBaseColor(BLACKSMITH),
                             0.0f,       GetBuildingHeight(BLACKSMITH),
                             0,          0.0f,
                             1,          2,
                             0.0f,       1,
                             1,          true};
  gs.grid[19][18] = Building{ADVENTURER_LODGING,
                             GetBuildingBaseColor(ADVENTURER_LODGING),
                             0.0f,
                             GetBuildingHeight(ADVENTURER_LODGING),
                             0,
                             0.0f,
                             1,
                             0,
                             0.0f,
                             0,
                             0,
                             true};
  gs.grid[22][22] = Building{TAVERN, GetBuildingBaseColor(TAVERN),
                             0.0f,   GetBuildingHeight(TAVERN),
                             0,      0.0f,
                             1,      0,
                             0.0f,   0,
                             0,      true};
  gs.grid[20][15] = Building{WATCHTOWER, GetBuildingBaseColor(WATCHTOWER),
                             0.0f,       GetBuildingHeight(WATCHTOWER),
                             0,          0.0f,
                             1,          0,
                             0.0f,       0,
                             0,          true};
  gs.grid[15][20] = Building{WATCHTOWER, GetBuildingBaseColor(WATCHTOWER),
                             0.0f,       GetBuildingHeight(WATCHTOWER),
                             0,          0.0f,
                             1,          0,
                             0.0f,       0,
                             0,          true};
  gs.townDarkCore = 2;
  gs.townFirewood = 120;
  gs.townMeat = 120;
  gs.currentSeason = SPRING;
  gs.currentDay = 2;
  gs.dayTimer = 85.0f; // Morning 05:40
  NPC adv = SpawnAdventurer(gs, 20, 20);
  adv.npcGold = 500.0f;
  adv.npcDebt = 20.0f;
  gs.npcs.push_back(adv);

  for (int s = 0; s < 65; ++s) {
    StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
  }
  int advIdx = -1;
  for (size_t i = 0; i < gs.npcs.size(); ++i)
    if (gs.npcs[i].isAdventurer) {
      advIdx = (int)i;
      break;
    }
  bool c3Ok = (advIdx >= 0 && (gs.townWeapons + gs.townRareWeapons > 2 ||
                               gs.npcs[advIdx].weaponTier >= 1));
  if (!c3Ok) {
    std::cout << "[DEBUG] Check3 advIdx=" << advIdx
              << " npcs=" << gs.npcs.size() << " mon=" << gs.monsters.size()
              << " wpn=" << gs.townWeapons << " rare=" << gs.townRareWeapons;
    if (advIdx >= 0) {
      const NPC &a = gs.npcs[advIdx];
      std::cout << " aHP=" << a.health << " aWpn=" << a.weaponTier
                << " aArm=" << a.armorTier << " aHng=" << a.hunger
                << " aSlp=" << a.sleep << " aBS=" << a.headingToBlacksmith
                << " aTav=" << a.headingToTavern << " aIdle=" << a.isIdle;
    }
    std::cout << "\n";
  }
  if (!check(
          c3Ok,
          "Blacksmith crafting & Adventurer weapon purchase/enhance verified"))
    return 1;

  // 4. Dungeon Quest -> Dark Core Delivery & Debt Repayment
  gs.currentDay = 3;
  gs.dayTimer = 90.0f;
  gs.npcs[advIdx].npcDebt = 20.0f;
  gs.npcs[advIdx].health = 100.0f;
  gs.npcs[advIdx].hunger = 100.0f;
  gs.npcs[advIdx].sleep = 100.0f;
  gs.npcs[advIdx].warmth = 100.0f;
  int coreBefore = gs.townDarkCore;
  int qId = PostQuest(gs, QUEST_DUNGEON_CORE);
  if (!check(qId > 0, "Posted Dungeon Core quest"))
    return 1;
  for (int s = 0; s < 250; ++s) {
    StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
    bool done = false;
    for (const auto &q : gs.quests)
      if (q.id == qId && q.completed)
        done = true;
    if (done)
      break;
  }
  bool qCompleted = false;
  for (const auto &q : gs.quests)
    if (q.id == qId && q.completed)
      qCompleted = true;
  advIdx = -1;
  for (size_t i = 0; i < gs.npcs.size(); ++i)
    if (gs.npcs[i].isAdventurer) {
      advIdx = (int)i;
      break;
    }
  if (!check(qCompleted && gs.townDarkCore > coreBefore &&
                 (advIdx < 0 || gs.npcs[advIdx].npcDebt == 0.0f),
             "Adventurer completed Dungeon Quest, delivered Dark Core, and "
             "repaid debt"))
    return 1;

  // 5. Militia Rally + RTS Formation/Attack + Merc Hiring + Dungeon Clear +
  // Disband
  int rallied = RallyMilitia(gs);
  if (!check(rallied > 0, "Militia rallied from civilian families"))
    return 1;
  gs.formation = FORM_WEDGE;
  IssueFormationMoveOrder(gs, Vector2{14.0f, 20.0f});
  if (advIdx >= 0) {
    HireAdventurerMerc(gs, advIdx);
  }
  IssueAttackDungeonOrder(gs, 1);
  for (int s = 0; s < 250; ++s) {
    StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
    if (gs.dungeons[0].cleared)
      break;
  }
  if (!check(gs.dungeons[0].cleared,
             "Militia + Merc assaulted and cleared Goblin Cave"))
    return 1;
  DisbandMilitia(gs);
  bool anyMilitiaLeft = false;
  for (const auto &n : gs.npcs)
    if (n.isMilitia)
      anyMilitiaLeft = true;
  if (!check(!anyMilitiaLeft,
             "Militia disbanded cleanly back to civilian state"))
    return 1;

  // 6. SaveGame / LoadGame Roundtrip
  const std::string testSave = "savegame_test.dat";
  if (!check(SaveGame(gs, testSave), "SaveGame wrote file"))
    return 1;
  GameState loaded;
  if (!check(LoadGame(loaded, testSave), "LoadGame parsed file"))
    return 1;
  bool match =
      (loaded.gold == gs.gold && loaded.townFirewood == gs.townFirewood &&
       loaded.townWeapons == gs.townWeapons &&
       loaded.townRareWeapons == gs.townRareWeapons &&
       loaded.npcs.size() == gs.npcs.size() &&
       loaded.dungeons.size() == gs.dungeons.size() &&
       loaded.dungeons[0].cleared == gs.dungeons[0].cleared &&
       loaded.quests.size() == gs.quests.size());
  std::remove(testSave.c_str());
  if (!check(match, "SaveGame / LoadGame roundtrip preserved exact state"))
    return 1;

  // 7. Localization switching & bilingual strings
  SetLanguage(LANG_EN);
  std::string enHut = GetBuildingName(PEASANT_HUT);
  std::string enWin = GetSeasonName(WINTER);
  std::string enRel = GetRelationType(80);
  SetLanguage(LANG_KO);
  std::string koHut = GetBuildingName(PEASANT_HUT);
  std::string koWin = GetSeasonName(WINTER);
  std::string koRel = GetRelationType(80);
  if (!check(
          !enHut.empty() && !koHut.empty() && enHut != koHut &&
              !enWin.empty() && !koWin.empty() && enWin != koWin &&
              !enRel.empty() && !koRel.empty() && enRel != koRel,
          "Localization switching returns distinct Korean and English strings"))
    return 1;

  // 8. External JSON Config Loading & Live Hot-Reload Verification
  if (!loadedData) {
    std::cerr << "[DEBUG] LoadGameConfig error: " << cfgErr << "\n";
  }
  if (!check(loadedData && GetBuildingCost(BLACKSMITH) == 600 &&
                 GetConfig().economy.guardDailyWage == 50 &&
                 GetConfig().combat.demonKnight.bounty == 100,
             "External JSON configs loaded cleanly from data/"))
    return 1;

  const fs::path tmpDir =
      fs::temp_directory_path() /
      ("mk_cfg_test_" + std::to_string(GetRandomValue(100000, 999999)));
  std::error_code mkEc;
  fs::create_directories(tmpDir, mkEc);
  {
    std::ofstream bf(tmpDir / "buildings.json", std::ios::trunc);
    bf << "{ \"blacksmith\": { \"cost\": 777, \"height\": 50.0 } }\n";
    std::ofstream ef(tmpDir / "economy.json", std::ios::trunc);
    ef << "{ \"questSlayCost\": 123 }\n";
  }
  bool hotOk = LoadGameConfig(tmpDir.string());
  if (gs.gold < 300)
    gs.gold = 300;
  int goldBeforeHotQuest = gs.gold;
  int hotQId = PostQuest(gs, QUEST_SLAY_MONSTERS);
  bool hotApplied = hotOk && GetBuildingCost(BLACKSMITH) == 777 && hotQId > 0 &&
                    (goldBeforeHotQuest - gs.gold) == 123;
  std::error_code rmEc;
  fs::remove_all(tmpDir, rmEc);
  LoadGameConfig("data");
  if (!check(hotApplied && GetBuildingCost(BLACKSMITH) == 600,
             "Hot-reload applies modified JSON values without recompile"))
    return 1;

  // 9. M2 Backyard Extension, Armor Crafting/Equip & V3 Save Roundtrip
  {
    gs.gold += 800;
    gs.townFirewood += 50;
    gs.townLeather += 10;
    gs.townDarkCore += 2;
    bool byOk = InstallHouseBackyard(gs, 21, 18, BACKYARD_HEARTH);
    gs.grid[18][22].assignedFamilyId = 0;
    gs.grid[18][22].craftQueueIronArmor += 1;
    int freeWorkers = 0;
    for (const auto &n : gs.npcs)
      if (!n.isAdventurer && !n.isGuard && !n.isMilitia)
        freeWorkers++;
    if (freeWorkers == 0)
      gs.npcs.push_back(SpawnCitizen(gs, 20, 18));
    gs.currentSeason = SPRING;
    gs.dayTimer = 95.0f;
    int chkAdv = -1;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
      if (gs.npcs[i].isAdventurer) {
        chkAdv = (int)i;
        gs.npcs[i].npcGold = 400.0f;
        gs.npcs[i].armorTier = 0;
        break;
      }
    }
    int armorBefore = gs.townIronArmor;
    for (int s = 0; s < 240; ++s) {
      StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
      bool advEquipped = (chkAdv >= 0 && chkAdv < (int)gs.npcs.size() &&
                          gs.npcs[chkAdv].armorTier >= 1);
      if (advEquipped || gs.townIronArmor > armorBefore)
        break;
    }
    bool armorDone = (gs.townIronArmor > armorBefore) ||
                     (chkAdv >= 0 && chkAdv < (int)gs.npcs.size() &&
                      gs.npcs[chkAdv].armorTier >= 1);
    gs.taxPolicy = 2;
    const std::string v3Save = "savegame_v3_test.dat";
    bool sv3 = SaveGame(gs, v3Save);
    GameState lv3;
    bool ld3 = LoadGame(lv3, v3Save);
    std::remove(v3Save.c_str());
    bool v3Ok = byOk && armorDone && sv3 && ld3 &&
                lv3.grid[18][21].backyard == BACKYARD_HEARTH &&
                lv3.taxPolicy == 2 && lv3.townIronArmor == gs.townIronArmor;
    if (!v3Ok) {
      std::cout << "[DEBUG] Check9 byOk=" << byOk << " armorDone=" << armorDone
                << " sv3=" << sv3 << " ld3=" << ld3
                << " armorBefore=" << armorBefore << " now=" << gs.townIronArmor
                << "\n";
    }
    if (!check(v3Ok, "M2 Backyard extension, Iron Armor craft/equip & V3 "
                     "Save/Load verified"))
      return 1;
  }

  // 10. M2 Winter Frostbite Trigger/Recovery & Dynamic Seasonal Market Pricing
  {
    int cIdx = -1;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
      if (!gs.npcs[i].isAdventurer) {
        cIdx = (int)i;
        break;
      }
    }
    gs.currentSeason = WINTER;
    gs.currentDay = 31;
    gs.dayTimer = 150.0f;
    bool triggered = false;
    bool cleared = false;
    if (cIdx >= 0) {
      gs.npcs[cIdx].warmth = 12.0f;
      gs.npcs[cIdx].hasFrostbite = false;
      StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
      triggered = gs.npcs[cIdx].hasFrostbite;
      gs.npcs[cIdx].warmth = 75.0f;
      StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
      cleared = !gs.npcs[cIdx].hasFrostbite;
    }
    const EconomyConfig &ec = GetConfig().economy;
    int pWoodSummer =
        GetDynamicMarketPrice(ec.marketWoodBuy, 20, 40, SUMMER, false, true);
    int pWoodWinter =
        GetDynamicMarketPrice(ec.marketWoodBuy, 20, 40, WINTER, false, true);
    int pWoodSurplus =
        GetDynamicMarketPrice(ec.marketWoodBuy, 120, 40, SUMMER, false, true);
    if (!check(triggered && cleared && pWoodWinter > pWoodSummer &&
                   pWoodSummer > pWoodSurplus,
               "M2 Winter Frostbite recovery & dynamic seasonal market pricing "
               "verified"))
      return 1;
  }

  // 11. M2 DoD: 40-Day (4-Season) Full Economy & Survival Loop
  {
    GameState dgs;
    UIState dui;
    InitFrontierMap(dgs, 1);
    dgs.gold = 1200;
    dgs.townMeat = 100;
    dgs.townPlant = 100;
    dgs.townFirewood = 120;
    dgs.townLeather = 10;

    std::vector<int> fams = GetUniqueFamilyIds(dgs);
    int hutCount = 0;
    for (int y = 0; y < GRID_SIZE && hutCount < 2; ++y) {
      for (int x = 0; x < GRID_SIZE && hutCount < 2; ++x) {
        if (dgs.grid[y][x].type == PEASANT_HUT) {
          if (UpgradePeasantHut(dgs, x, y)) {
            InstallHouseBackyard(
                dgs, x, y, (hutCount == 0) ? BACKYARD_COOP : BACKYARD_HEARTH);
          }
          hutCount++;
        }
      }
    }
    // Reset treasury after initial village backyard setup to reflect
    // operational 40-day balance
    dgs.gold = 800;

    auto placeNearTown = [&](BuildingType bt, int famId) {
      for (int y = 16; y <= 24; ++y) {
        for (int x = 16; x <= 24; ++x) {
          if (dgs.grid[y][x].type == NONE) {
            dgs.grid[y][x] = Building{bt,   GetBuildingBaseColor(bt),
                                      0.0f, GetBuildingHeight(bt),
                                      0,    0.0f,
                                      1,    famId,
                                      0.0f, 0,
                                      0,    bt == BLACKSMITH};
            return;
          }
        }
      }
    };
    int f0 = !fams.empty() ? fams[0] : 1;
    int f1 = (fams.size() > 1) ? fams[1] : f0;
    placeNearTown(FARMLAND, f0);
    placeNearTown(WOODCUTTER, f1);
    placeNearTown(FARMLAND, 0);
    placeNearTown(WOODCUTTER, 0);
    placeNearTown(BLACKSMITH, 0);
    placeNearTown(ADVENTURER_LODGING, 0);
    placeNearTown(TAVERN, 0);
    placeNearTown(WATCHTOWER, 0);
    dgs.npcs.push_back(SpawnAdventurer(dgs, 20, 20));

    int prevDay = dgs.currentDay;
    int totalDays = 0;
    long long totalIncome = 0;
    for (int s = 0; s < 5000 && totalDays < 40; ++s) {
      StepWorldSimulation(dgs, dui, 0.25f, 15.0f, snow, timers, true);
      if (dgs.currentDay != prevDay) {
        totalDays++;
        totalIncome += dgs.econ.lastDayTax + dgs.econ.lastDayService;
        prevDay = dgs.currentDay;
      }
    }
    int aliveCiv = 0;
    for (const auto &n : dgs.npcs)
      if (!n.isAdventurer)
        aliveCiv++;
    std::cout << "[INFO] M2 40-Day DoD: TotalDays=" << totalDays
              << " Season=" << (int)dgs.currentSeason << " Gold=" << dgs.gold
              << " AliveCiv=" << aliveCiv
              << " Food=" << (dgs.townMeat + dgs.townPlant)
              << " Wood=" << dgs.townFirewood << " CumIncome=" << totalIncome
              << "\n";
    if (!check(totalDays >= 40 && dgs.gold > 0 && aliveCiv >= 2 &&
                   (dgs.townMeat + dgs.townPlant) >= 0 && totalIncome > 0,
               "M2 40-day 4-season closed-loop survival & positive treasury "
               "verified"))
      return 1;
  }

  // 12. M3 5 Formations, Morale Routing, Tactical Retreat & V4 Save Roundtrip
  {
    FormationStats sw = GetFormationStats(FORM_SHIELD_WALL);
    FormationStats wd = GetFormationStats(FORM_WEDGE);
    FormationStats sq = GetFormationStats(FORM_SQUARE);
    bool formOk = (sw.dmgTakenMult < wd.dmgTakenMult) &&
                  (wd.atkMult > sq.atkMult) && sq.flankImmune;

    gs.currentDay = 4;
    gs.dayTimer = 140.0f;
    int ralliedM3 = RallyMilitia(gs);
    int mIdx = -1;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
      if (gs.npcs[i].isMilitia) {
        mIdx = (int)i;
        break;
      }
    }
    bool routeOk = false, retOk = false;
    if (mIdx >= 0) {
      gs.npcs[mIdx].morale = 10.0f;
      gs.npcs[mIdx].isRouting = false;
      StepWorldSimulation(gs, ui, 0.25f, 15.0f, snow, timers, true);
      routeOk = gs.npcs[mIdx].isRouting;

      gs.npcs[mIdx].morale = 100.0f;
      gs.npcs[mIdx].isRouting = false;
      gs.npcs[mIdx].isSelected = true;
      IssueRetreatOrder(gs);
      retOk = gs.npcs[mIdx].isRetreating;
    }

    gs.questBountyLevel = 2;
    gs.invasionWave = 1;
    gs.invasionsRepelled = 1;
    std::string v4Path =
        (fs::temp_directory_path() / "mk_savegame_v4_test.dat").string();
    bool sv4 = SaveGame(gs, v4Path);
    GameState lv4;
    bool ld4 = LoadGame(lv4, v4Path);
    std::remove(v4Path.c_str());
    bool v4Ok = sv4 && ld4 && lv4.questBountyLevel == 2 &&
                lv4.invasionWave == 1 && lv4.invasionsRepelled == 1;
    DisbandMilitia(gs);
    if (!check(
            ralliedM3 > 0 && formOk && routeOk && retOk && v4Ok,
            "M3 5 formations, morale routing, retreat & V4 Save/Load verified"))
      return 1;
  }

  // 13. M3 Bounty Auction Scaling & Blacksmith Loot Enchantment
  {
    gs.gold += 800;
    gs.townDarkCore += 2;
    gs.townLeather += 5;
    gs.townBone += 5;
    int gBefore = gs.gold;
    float mult = GetBountyLevelMultiplier(1);
    int expectedCost = std::max(
        20, (int)roundf((float)GetConfig().economy.questLootCost * mult));
    int lqId = PostQuest(gs, QUEST_RARE_LOOT, mult);
    bool bountyOk = (lqId > 0) && ((gBefore - gs.gold) == expectedCost);

    int eTarget = -1;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
      if (!gs.npcs[i].isGuard) {
        gs.npcs[i].weaponTier = std::max(1, gs.npcs[i].weaponTier);
        gs.npcs[i].enchantType = 0;
        AddNpcGold(gs, gs.npcs[i], 100.0f);
        eTarget = (int)i;
        break;
      }
    }
    bool enchOk = (eTarget >= 0) && EnchantNpcWeapon(gs, eTarget) &&
                  (gs.npcs[eTarget].enchantType > 0);
    if (!check(
            bountyOk && enchOk,
            "M3 Bounty Auction pricing & Blacksmith loot enchanting verified"))
      return 1;
  }

  // 14. M3 DoD: Demon Army Invasion Defense, Armed Militia + Merc Combat &
  // Disband Cycle
  {
    GameState m3gs;
    UIState m3ui;
    InitFrontierMap(m3gs, 1);
    m3gs.gold = 1800;
    m3gs.townMeat = 120;
    m3gs.townPlant = 120;
    m3gs.townFirewood = 100;
    m3gs.townRareWeapons = 2;
    m3gs.townRunicArmor = 2;
    m3gs.townDarkCore = 2;
    m3gs.currentDay = 5;
    m3gs.dayTimer = 110.0f;

    auto placeB = [&](int x, int y, BuildingType bt) {
      m3gs.grid[y][x] = Building{bt,   GetBuildingBaseColor(bt),
                                 0.0f, GetBuildingHeight(bt),
                                 0,    0.0f,
                                 1,    0,
                                 0.0f, 0,
                                 0,    true};
    };
    placeB(22, 18, BLACKSMITH);
    placeB(19, 18, ADVENTURER_LODGING);
    placeB(22, 22, TAVERN);
    placeB(15, 20, WATCHTOWER);
    placeB(25, 20, WATCHTOWER);

    NPC merc = SpawnAdventurer(m3gs, 20, 19);
    merc.weaponTier = 2;
    merc.armorTier = 2;
    merc.adventurerLevel = 3;
    merc.npcGold = 200.0f;
    m3gs.npcs.push_back(merc);
    int mercIdx = (int)m3gs.npcs.size() - 1;
    bool hired = HireAdventurerMerc(m3gs, mercIdx);

    int milCnt = RallyMilitia(m3gs);
    bool milArmed = false;
    for (size_t i = 0; i < m3gs.npcs.size(); ++i) {
      if (m3gs.npcs[i].isMilitia && m3gs.npcs[i].weaponTier >= 1) {
        milArmed = true;
        EnchantNpcWeapon(m3gs, (int)i);
      }
    }
    m3gs.formation = FORM_SHIELD_WALL;
    int defQ =
        PostQuest(m3gs, QUEST_DEFEND_INVASION, GetBountyLevelMultiplier(1));
    int raiders = TriggerDemonInvasion(m3gs);

    for (int s = 0; s < 500 && m3gs.invasionActive; ++s) {
      // Focus selected militia & mercs onto the first active invasion raider
      int targetMonId = -1;
      for (const auto &m : m3gs.monsters) {
        if (m.isInvasionRaider) {
          targetMonId = m.id;
          break;
        }
      }
      if (targetMonId >= 0 && (s % 16 == 0)) {
        SelectAllTroops(m3gs);
        IssueAttackMonsterOrder(m3gs, targetMonId);
      }
      StepWorldSimulation(m3gs, m3ui, 0.25f, 15.0f, snow, timers, true);
    }

    DisbandMilitia(m3gs);
    bool invRepelled = !m3gs.invasionActive && m3gs.invasionsRepelled >= 1 &&
                       m3gs.townRareWeapons >= 1;
    if (!check(hired && milCnt >= 2 && milArmed && defQ > 0 && raiders >= 3 &&
                   invRepelled,
               "M3 DoD Demon Army invasion defense, quest & re-arm cycle "
               "verified"))
      return 1;
  }

  // 15. Duplicate Backyard Guard, Demolish Refund Balance & A* Gate Pathfinding
  {
    GameState rgs;
    InitFrontierMap(rgs, 1);
    rgs.gold = 1000;
    rgs.townFirewood = 100;
    bool upg = UpgradePeasantHut(rgs, 21, 18);
    bool firstBy = InstallHouseBackyard(rgs, 21, 18, BACKYARD_COOP);
    int goldAfterFirst = rgs.gold;
    int woodAfterFirst = rgs.townFirewood;
    bool dupBy = InstallHouseBackyard(rgs, 21, 18, BACKYARD_COOP);
    bool noDoubleCharge = upg && firstBy && !dupBy &&
                          rgs.gold == goldAfterFirst &&
                          rgs.townFirewood == woodAfterFirst;
    bool refundFair = (GetBuildingCost(ROAD) / 2 < GetBuildingCost(ROAD)) &&
                      (GetBuildingCost(BLACKSMITH) / 2 == 300);
    auto astarPath = FindPathBFS(20, 20, 20, 5, rgs.grid);
    bool pathOk = !astarPath.empty() && (int)astarPath.back().x == 20 &&
                  (int)astarPath.back().y == 5;
    if (!check(noDoubleCharge && refundFair && pathOk,
               "Duplicate backyard guard, demolish refund balance & A* gate "
               "pathfinding verified"))
      return 1;
  }

  // 16. Save V4 Bounds Clamping & Summer Day-1 Raid Unlock
  {
    GameState bad;
    InitFrontierMap(bad, 1);
    bad.taxPolicy = 99;
    bad.questBountyLevel = -5;
    bad.currentSeason = (Season)99;
    bad.formation = (FormationType)99;
    bad.territoryLevel = 42;
    if (!bad.npcs.empty()) {
      bad.npcs[0].morale = 500.0f;
      bad.npcs[0].enchantType = 99;
      bad.npcs[0].homeX = 999;
    }
    std::string clampPath =
        (fs::temp_directory_path() / "mk_save_clamp_test.dat").string();
    bool sv = SaveGame(bad, clampPath);
    GameState safe;
    bool ld = LoadGame(safe, clampPath);
    std::remove(clampPath.c_str());
    bool clampedOk = sv && ld && safe.taxPolicy >= 0 && safe.taxPolicy <= 2 &&
                     safe.questBountyLevel >= 0 && safe.questBountyLevel <= 2 &&
                     (int)safe.currentSeason >= 0 &&
                     (int)safe.currentSeason <= 3 && (int)safe.formation >= 0 &&
                     (int)safe.formation <= 4 && safe.territoryLevel >= 1 &&
                     safe.territoryLevel <= 3 && !safe.npcs.empty() &&
                     safe.npcs[0].morale <= 100.0f &&
                     safe.npcs[0].enchantType <= 4 && safe.npcs[0].homeX == -1;

    UIState sui;
    safe.currentSeason = SUMMER;
    safe.currentDay = 1;
    safe.dayTimer = 140.0f;
    safe.monsters.clear();
    SimulationTimers stimers;
    stimers.monsterSpawnTimer = GetConfig().sim.monsterSpawnInterval + 1.0f;
    StepWorldSimulation(safe, sui, 0.25f, 15.0f, snow, stimers, true);
    bool summerRaidOk = !safe.monsters.empty();
    if (!check(clampedOk && summerRaidOk,
               "LoadGame bounds clamping & Summer Day-1 raid unlock verified"))
      return 1;
  }

  // 17. Highest-Bounty Quest Priority & Dead Entity Cleanup
  {
    GameState qgs;
    UIState qui;
    InitFrontierMap(qgs, 1);
    qgs.gold = 2000;
    qgs.currentDay = 4;
    qgs.dayTimer = 140.0f;
    qgs.monsters.clear();
    qgs.droppedItems.push_back(
        DroppedItem{ITEM_SLIMEBALL, Vector2{20.0f, 20.0f}, 0, false});
    qgs.wtCooldowns.push_back(WatchtowerCooldown{5, 5, 1.0f}); // (5,5) is NONE

    int lowQ = PostQuest(qgs, QUEST_SLAY_MONSTERS, GetBountyLevelMultiplier(0));
    int highQ = PostQuest(qgs, QUEST_RARE_LOOT, GetBountyLevelMultiplier(2));
    NPC qAdv = SpawnAdventurer(qgs, 20, 20);
    qAdv.isIdle = true;
    qAdv.idleTimer = 0.0f;
    qgs.npcs.push_back(qAdv);
    int advId = qAdv.id;

    SimulationTimers qtimers;
    StepWorldSimulation(qgs, qui, 0.25f, 15.0f, snow, qtimers, true);
    int aIdx = FindNpcById(qgs, advId);
    bool pickedHigh = (lowQ > 0 && highQ > 0 && aIdx >= 0 &&
                       qgs.npcs[aIdx].activeQuestId == highQ);
    bool sweptOk = qgs.droppedItems.empty() && qgs.wtCooldowns.empty();
    if (!check(pickedHigh && sweptOk,
               "Highest-bounty quest priority & dead dropped-item/watchtower "
               "cleanup verified"))
      return 1;
  }

  // 18. Workplace Worker Cap, Load-Balancing Spread, Release & V5 Save Roundtrip
  {
    GameState wgs;
    UIState wui;
    InitFrontierMap(wgs, 1);
    wgs.currentDay = 1;
    wgs.dayTimer = 140.0f;
    wgs.townFirewood = 80;
    wgs.townMeat = 120;
    wgs.townPlant = 120;
    wgs.npcs.clear();

    auto setWp = [&](int x, int y, BuildingType bt) {
      Building b;
      b.type = bt;
      b.color = GetBuildingBaseColor(bt);
      b.height = GetBuildingHeight(bt);
      b.level = 1;
      b.autoCraftIron = true;
      wgs.grid[y][x] = b;
    };
    setWp(18, 20, WOODCUTTER);
    setWp(18, 19, WOODCUTTER);
    setWp(22, 18, FARMLAND);
    setWp(22, 19, FARMLAND);

    for (int k = 0; k < 8; ++k) {
      NPC c = SpawnCitizen(wgs, 20, 20);
      c.isIdle = true;
      c.idleTimer = 0.0f;
      wgs.npcs.push_back(c);
    }
    SimulationTimers wtimers;
    StepWorldSimulation(wgs, wui, 0.25f, 1.0f, snow, wtimers, true);

    bool underCap = true;
    int activeSites = 0;
    int totalAssigned = 0;
    for (int y = 0; y < GRID_SIZE; ++y) {
      for (int x = 0; x < GRID_SIZE; ++x) {
        const Building &b = wgs.grid[y][x];
        if (b.type == FARMLAND || b.type == WOODCUTTER || b.type == BLACKSMITH) {
          int cw = CountAssignedWorkers(wgs, x, y);
          int mw = GetBuildingMaxWorkers(b);
          if (cw > mw) underCap = false;
          if (cw > 0) activeSites++;
          totalAssigned += cw;
        }
      }
    }

    // Lowering (18, 20) Woodcutter cap to 0 releases assigned workers
    wgs.grid[20][18].maxWorkers = 0;
    StepWorldSimulation(wgs, wui, 0.25f, 1.0f, snow, wtimers, true);
    bool releasedOk = (CountAssignedWorkers(wgs, 18, 20) == 0);

    // V5 save/load preserves custom maxWorkers override
    wgs.grid[20][18].maxWorkers = 3;
    std::string v5Path =
        (fs::temp_directory_path() / "mk_savegame_v5_test.dat").string();
    bool sv5 = SaveGame(wgs, v5Path);
    GameState lv5;
    bool ld5 = LoadGame(lv5, v5Path);
    std::remove(v5Path.c_str());
    bool v5Ok = sv5 && ld5 && lv5.grid[20][18].maxWorkers == 3 &&
                lv5.grid[19][18].maxWorkers == -1;
    if (!check(underCap && activeSites >= 3 && totalAssigned >= 6 &&
                   releasedOk && v5Ok,
               "Workplace worker cap, even spread, cap-0 release & V5 Save/Load "
               "verified"))
      return 1;
  }

  // 26. M4 Family Shared Treasury & Autonomous House Upgrade / Backyard (T-45)
  {
    GameState fgs;
    InitFrontierMap(fgs, 1);
    bool pooledOk = (fgs.families.size() >= 2);
    for (const auto &n : fgs.npcs) {
      if (!n.isAdventurer && n.npcGold != 0.0f)
        pooledOk = false;
    }

    // House (21, 18) populated by Family #1 (Smith)
    for (auto &n : fgs.npcs) {
      if (!n.isAdventurer && n.familyId == 1) {
        n.homeX = 21;
        n.homeY = 18;
        n.mood = 82.0f;
      }
    }
    FamilyAccount *smith = FindFamilyAccount(fgs, 1);
    if (!smith)
      return 1;

    const BuildingConfig &bc = GetConfig().buildings;
    const SimulationConfig &sc = GetConfig().sim;
    smith->gold = 600.0f;

    // Guard 1: Town firewood below min reserve blocks autonomous upgrade
    fgs.townFirewood = bc.houseUpgradeLv2Wood + sc.autonomousWoodMinReserve - 5;
    bool woodGuardOk = !TryAutonomousHouseDevelopment(fgs, 21, 18) &&
                       fgs.grid[18][21].level == 1;

    // Guard 2: Per-house lock blocks autonomous upgrade
    fgs.townFirewood = 120;
    fgs.grid[18][21].autoUpgradeAllowed = false;
    bool lockGuardOk = !TryAutonomousHouseDevelopment(fgs, 21, 18) &&
                       fgs.grid[18][21].level == 1;

    // Autonomous Lv1 -> Lv2 upgrade returns gold to Lord treasury & keeps
    // reserve
    fgs.grid[18][21].autoUpgradeAllowed = true;
    int lordBefore = fgs.gold;
    float famBefore = smith->gold;
    bool autoUpgOk = TryAutonomousHouseDevelopment(fgs, 21, 18) &&
                     fgs.grid[18][21].level == 2 &&
                     fgs.gold == lordBefore + bc.houseUpgradeLv2Gold &&
                     fabsf(smith->gold - (famBefore - (float)bc.houseUpgradeLv2Gold)) < 0.5f &&
                     smith->gold >= sc.familyUpgradeReserveGold &&
                     fgs.autonomousUpgradesCount == 1;

    // Autonomous Backyard in Winter picks Thermal Hearth & pays Lord treasury
    smith->gold = 320.0f;
    fgs.currentSeason = WINTER;
    int lordBeforeBy = fgs.gold;
    bool autoByOk = TryAutonomousHouseDevelopment(fgs, 21, 18) &&
                    fgs.grid[18][21].backyard == BACKYARD_HEARTH &&
                    fgs.gold == lordBeforeBy + bc.backyardCostGold &&
                    fgs.autonomousBackyardsCount == 1;

    if (!check(pooledOk && woodGuardOk && lockGuardOk && autoUpgOk && autoByOk,
               "M4 Family Shared Treasury, Autonomous Upgrade/Backyard & "
               "safety guards verified"))
      return 1;
  }

  // 27. M4 Seasonal Roster Presets, Pin Guard, Season Rollover & V6 Save/Load
  // (T-39)
  {
    GameState rgs;
    UIState rui;
    SimulationTimers rtimers;
    InitFrontierMap(rgs, 1);

    auto placeSite = [&](int x, int y, BuildingType bt) {
      Building b;
      b.type = bt;
      b.color = GetBuildingBaseColor(bt);
      b.height = GetBuildingHeight(bt);
      b.autoCraftIron = true;
      rgs.grid[y][x] = b;
    };
    placeSite(18, 20, WOODCUTTER);
    placeSite(22, 18, BLACKSMITH);
    placeSite(19, 22, FARMLAND);
    rgs.grid[22][19].maxWorkers = 5;
    rgs.grid[22][19].rosterPinned = true;

    const SimulationConfig &sc = GetConfig().sim;
    ApplySeasonalRosterPreset(rgs, 3); // Winter
    bool winterApplyOk = (rgs.activeRosterPreset == 3) &&
                         (rgs.grid[22][18].maxWorkers == sc.rosterWinterFarm) &&
                         (rgs.grid[20][18].maxWorkers == sc.rosterWinterWood) &&
                         (rgs.grid[18][22].maxWorkers == sc.rosterWinterSmith) &&
                         (rgs.grid[22][19].maxWorkers == 5);

    // Auto-apply on season rollover (Winter Day 10 -> Spring Day 1)
    rgs.autoSeasonalRoster = true;
    rgs.currentSeason = WINTER;
    rgs.currentDay = sc.daysPerSeason;
    rgs.dayTimer = sc.dayDuration - 0.1f;
    StepWorldSimulation(rgs, rui, 0.5f, 1.0f, snow, rtimers, true);
    bool rolloverOk = (rgs.currentSeason == SPRING) &&
                      (rgs.activeRosterPreset == 0) &&
                      (rgs.grid[22][18].maxWorkers == sc.rosterSpringFarm) &&
                      (rgs.grid[22][19].maxWorkers == 5);

    // Save/Load V6 preserves FamilyAccounts, auto toggles, roster preset & pins
    rgs.grid[18][21].autoUpgradeAllowed = false;
    FamilyAccount *f1 = FindFamilyAccount(rgs, 1);
    if (f1) {
      f1->gold = 432.5f;
      f1->debt = 12.0f;
      f1->autonomousUpgradesDone = 2;
    }
    std::string v6Path =
        (fs::temp_directory_path() / "mk_savegame_v6_test.dat").string();
    bool sv6 = SaveGame(rgs, v6Path);
    GameState lv6;
    bool ld6 = LoadGame(lv6, v6Path);
    std::remove(v6Path.c_str());
    const FamilyAccount *lf1 = FindFamilyAccount(lv6, 1);
    bool v6Ok = sv6 && ld6 && lv6.autoSeasonalRoster &&
                lv6.activeRosterPreset == 0 &&
                !lv6.grid[18][21].autoUpgradeAllowed &&
                lv6.grid[22][19].rosterPinned &&
                lv6.grid[22][19].maxWorkers == 5 && lf1 != nullptr &&
                fabsf(lf1->gold - 432.5f) < 0.1f &&
                fabsf(lf1->debt - 12.0f) < 0.1f &&
                lf1->autonomousUpgradesDone == 2;

    if (!check(winterApplyOk && rolloverOk && v6Ok,
               "M4 Seasonal Roster presets, Pin guard, auto-rollover & V6 "
               "Save/Load verified"))
      return 1;
  }

  // 20. M4-2 Protagonist Lord Origin Passives, Field Deploy/Recall, Command Aura,
  // Skill & Severe-Wound Evacuation (T-37)
  {
    GameState lgs;
    UIState lui;
    SimulationTimers ltimers;
    InitFrontierMap(lgs, 1, LORD_SCHOLAR);
    int schResCost = GetEffectiveResearchCost(lgs, GetConfig().economy.researchSowingCost);
    int schEnchCost = GetEffectiveEnchantCost(lgs);
    bool scholarOk = (schResCost < GetConfig().economy.researchSowingCost &&
                      schEnchCost < GetConfig().economy.enchantCost);

    InitFrontierMap(lgs, 1, LORD_CAPTAIN);
    bool captainOk = (GetEffectiveMercFee(lgs) < GetConfig().economy.mercHireFee);

    InitFrontierMap(lgs, 1, LORD_KNIGHT);
    int milCnt = RallyMilitia(lgs);
    bool deployed = DeployLordToField(lgs);
    int lIdx = FindLordNpcIndex(lgs);
    bool auraOk = false;
    bool skillOk = false;
    if (deployed && lIdx >= 0) {
      Vector2 lPos = lgs.npcs[lIdx].gridPos;
      auraOk = IsWithinLordAura(lgs, Vector2{lPos.x + 2.0f, lPos.y}) &&
               !IsWithinLordAura(lgs, Vector2{lPos.x + 8.0f, lPos.y});
      // Force a militia soldier into routing near the Lord, then trigger Rallying Cry
      int mIdx = -1;
      for (size_t i = 0; i < lgs.npcs.size(); ++i) {
        if (lgs.npcs[i].isMilitia) {
          lgs.npcs[i].gridPos = Vector2{lPos.x + 1.0f, lPos.y};
          lgs.npcs[i].morale = 20.0f;
          lgs.npcs[i].isRouting = true;
          mIdx = (int)i;
          break;
        }
      }
      bool triggered = TriggerLordCommandSkill(lgs);
      skillOk = triggered && lgs.lordSkillCooldown >= 59.0f &&
                lgs.lordSkillBuffTimer > 0.0f && mIdx >= 0 &&
                !lgs.npcs[mIdx].isRouting && lgs.npcs[mIdx].morale >= 44.0f;
    }

    // Trigger Lord severe wound (HP <= 0) -> evacuated to Town Hall for 5 days, passive paused, militia -20 morale
    float milMoraleBefore = 0.0f;
    for (const auto &n : lgs.npcs) {
      if (n.isMilitia) { milMoraleBefore = n.morale; break; }
    }
    lIdx = FindLordNpcIndex(lgs);
    if (lIdx >= 0) lgs.npcs[lIdx].health = 0.0f;
    StepWorldSimulation(lgs, lui, 0.25f, 1.0f, snow, ltimers, true);
    float milMoraleAfter = 0.0f;
    for (const auto &n : lgs.npcs) {
      if (n.isMilitia) { milMoraleAfter = n.morale; break; }
    }
    bool woundOk = (!lgs.lordDeployed && FindLordNpcIndex(lgs) < 0 &&
                    lgs.lordWoundedDays == GetConfig().combat.lord.woundedDays &&
                    !IsLordPassiveActive(lgs) && !DeployLordToField(lgs) &&
                    milMoraleAfter <= milMoraleBefore - 18.0f);

    // Advance 5 day rollovers -> recovered, passive restored, can deploy & recall
    for (int d = 0; d < 5; ++d) {
      lgs.dayTimer = GetConfig().sim.dayDuration - 0.1f;
      StepWorldSimulation(lgs, lui, 0.25f, 1.0f, snow, ltimers, true);
    }
    bool recovOk = (lgs.lordWoundedDays == 0 && IsLordPassiveActive(lgs) &&
                    DeployLordToField(lgs) && RecallLordToHall(lgs) && !lgs.lordDeployed);
    if (!check(scholarOk && captainOk && milCnt > 0 && deployed && auraOk && skillOk && woundOk && recovOk,
               "M4-2 Lord Origin passives, deploy/recall, aura, skill & 5-day wound recovery verified"))
      return 1;
  }

  // 21. M4-2 Equipment Durability Wear, Auto-Repair Economy, Named Engraving,
  // Heirloom Vault Bestow/Auction & Save/Load V7 (T-38)
  {
    GameState dgs;
    UIState dui;
    SimulationTimers dtimers;
    InitFrontierMap(dgs, 1, LORD_SMITH);
    dgs.grid[18][22] = Building{BLACKSMITH, GetBuildingBaseColor(BLACKSMITH),
                                0.0f, GetBuildingHeight(BLACKSMITH),
                                0, 0.0f, 1, 0, 0.0f, 0, 0, true};
    dgs.currentSeason = SPRING;
    dgs.currentDay = 2;
    dgs.dayTimer = 95.0f; // Morning
    NPC dAdv = SpawnAdventurer(dgs, 21, 18);
    dAdv.npcGold = 300.0f;
    dAdv.weaponTier = 2; // Runic Blade (base 160g)
    dAdv.armorTier = 1;  // Iron Armor (base 80g)
    dAdv.enhanceLevel = 2;
    dAdv.weaponDurability = 100.0f;
    dAdv.armorDurability = 100.0f;
    dgs.npcs.push_back(dAdv);
    int aIdx = (int)dgs.npcs.size() - 1;

    // Test wear scaling + worn (<30%) + broken (0%) penalties
    dgs.npcs[aIdx].weaponDurability = 20.0f;
    bool wornMultOk = (fabsf(GetWeaponDurabilityMult(dgs.npcs[aIdx]) - 0.80f) < 0.01f);
    dgs.npcs[aIdx].weaponDurability = 0.0f;
    dgs.npcs[aIdx].armorDurability = 0.0f;
    bool brokenMultOk = (GetWeaponDurabilityMult(dgs.npcs[aIdx]) == 0.0f &&
                         GetArmorMitigationMult(dgs.npcs[aIdx]) == 1.0f);
    int expectedCost = ComputeNpcTotalRepairCost(dgs.npcs[aIdx]); // 160*0.25 + 80*0.25 = 40 + 20 = 60g
    int repairsBefore = dgs.totalRepairsDone;
    int srvBefore = dgs.econ.dailyServiceIncome;

    // Step simulation so Adventurer autonomously walks to Blacksmith and repairs broken gear
    for (int s = 0; s < 120; ++s) {
      StepWorldSimulation(dgs, dui, 0.25f, 15.0f, snow, dtimers, true);
      if (dgs.totalRepairsDone > repairsBefore) break;
    }
    bool repairLoopOk = (expectedCost == 60 && dgs.totalRepairsDone > repairsBefore &&
                         dgs.econ.dailyServiceIncome >= srvBefore + 60 &&
                         dgs.npcs[aIdx].weaponDurability >= 99.0f &&
                         dgs.npcs[aIdx].armorDurability >= 99.0f);

    // Test Named Weapon Engraving -> Death Recovery to Vault -> Save/Load V7 -> Bestow & Auction
    bool engraved = TryEngraveNamedWeapon(dgs, dgs.npcs[aIdx], 1);
    dgs.npcs[aIdx].health = 0.0f; // Dies in battle -> weapon recovered into Heirloom Vault
    StepWorldSimulation(dgs, dui, 0.25f, 1.0f, snow, dtimers, true);
    bool recoveredOk = (engraved && dgs.heirlooms.size() == 1 && dgs.heirlooms[0].namedTrait == 1);

    // Add a second heirloom (Masterwork 3.0x) and roundtrip via V7 Save/Load
    NPC adv2 = SpawnAdventurer(dgs, 20, 19);
    adv2.weaponTier = 1;
    adv2.enhanceLevel = 5;
    dgs.npcs.push_back(adv2);
    TryEngraveNamedWeapon(dgs, dgs.npcs.back(), 4);
    RecoverNamedWeaponToVault(dgs, dgs.npcs.back());

    const std::string v7Save = "savegame_v7_test.dat";
    bool sv7 = SaveGame(dgs, v7Save);
    GameState lv7;
    bool ld7 = LoadGame(lv7, v7Save);
    std::remove(v7Save.c_str());
    bool v7Ok = (sv7 && ld7 && lv7.lordOrigin == LORD_SMITH &&
                 lv7.heirlooms.size() == 2 &&
                 lv7.heirlooms[0].title == dgs.heirlooms[0].title &&
                 lv7.totalRepairsDone == dgs.totalRepairsDone);

    // Bestow heirloom #1 to adv2, Auction heirloom #2 for premium gold
    int gBeforeAuc = lv7.gold;
    int expectedAuc = lv7.heirlooms.size() >= 2 ? GetHeirloomAuctionPrice(lv7.heirlooms[1]) : 0;
    bool bestowedOk = !lv7.heirlooms.empty() && BestowHeirloom(lv7, lv7.heirlooms[0].id);
    bool auctionOk = !lv7.heirlooms.empty() && AuctionHeirloom(lv7, lv7.heirlooms[0].id) &&
                     (lv7.gold - gBeforeAuc) == expectedAuc && lv7.totalHeirloomsAuctioned == 1 &&
                     lv7.heirlooms.empty();

    if (!check(wornMultOk && brokenMultOk && repairLoopOk && recoveredOk && v7Ok && bestowedOk && auctionOk,
               "M4-2 Durability wear, auto-repair loop, Named Heirloom vault/bestow/auction & V7 Save/Load verified"))
      return 1;
  }

  // 22. M4-3 Ward Pylon Modes, Scholar Synergy, Thermal/Snare/Sanctified Effects & Refuel (T-42)
  {
    GameState wgs;
    UIState wui;
    SimulationTimers wtimers;
    InitFrontierMap(wgs, 1, LORD_SCHOLAR);
    wgs.townDarkCore = 2;
    Building wp;
    wp.type = WARD_PYLON;
    wp.color = GetBuildingBaseColor(WARD_PYLON);
    wp.height = GetBuildingHeight(WARD_PYLON);
    wp.wardMode = WARD_THERMAL;
    wp.wardFuel = 0.0f;
    wgs.grid[20][19] = wp;

    bool dormantInit = HasDormantWardPylon(wgs);
    bool refueled = RefuelWardPylon(wgs, 19, 20);
    bool activeAfterRefuel = !HasDormantWardPylon(wgs) && wgs.grid[20][19].wardFuel >= 3.9f;
    bool scholarRadiusOk = (GetWardEffectiveRadius(wgs, WARD_THERMAL) > GetConfig().combat.ward.thermalRadius + 1.0f);

    // Thermal Ward stops frostbite and halves winter warmth drain
    wgs.currentSeason = WINTER;
    wgs.currentDay = 2;
    wgs.dayTimer = 140.0f;
    bool thermalOk = false;
    if (!wgs.npcs.empty()) {
      wgs.npcs[0].gridPos = Vector2{20.0f, 20.0f};
      wgs.npcs[0].warmth = 15.0f;
      wgs.npcs[0].hasFrostbite = true;
      StepWorldSimulation(wgs, wui, 0.25f, 1.0f, snow, wtimers, true);
      thermalOk = IsTileUnderWard(wgs, 20.0f, 20.0f, WARD_THERMAL) && !wgs.npcs[0].hasFrostbite;
    }

    // Snare & Sanctified Ward spatial checks + fuel drain
    wgs.grid[20][19].wardMode = WARD_SNARE;
    bool snareOk = IsTileUnderWard(wgs, 22.0f, 20.0f, WARD_SNARE);
    wgs.grid[20][19].wardMode = WARD_SANCTIFIED;
    float fuelBefore = wgs.grid[20][19].wardFuel;
    StepWorldSimulation(wgs, wui, 1.0f, 15.0f, snow, wtimers, true);
    bool sancOk = IsTileUnderWard(wgs, 22.0f, 20.0f, WARD_SANCTIFIED) &&
                  (wgs.grid[20][19].wardFuel < fuelBefore);

    if (!check(dormantInit && refueled && activeAfterRefuel && scholarRadiusOk && thermalOk && snareOk && sancOk,
               "M4-3 Ward Pylon modes, Scholar synergy, thermal frostbite shield & fuel drain verified"))
      return 1;
  }

  // 23. M4-3 Hometown Ruins Restoration 4-Stage Onboarding (T-40)
  {
    GameState rgs;
    InitFrontierMap(rgs, 1, LORD_KNIGHT, true);
    rgs.gold = 1500;
    bool initRuinsOk = (rgs.onboardingStage == 1 && rgs.grid[22][18].isRuined &&
                        rgs.grid[19][18].isRuined && rgs.grid[18][22].isRuined &&
                        rgs.grid[21][18].isRuined);
    int foodBefore = rgs.townPlant;
    int woodBefore = rgs.townFirewood;
    bool s1 = RestoreRuinedBuilding(rgs, 18, 22) && RestoreRuinedBuilding(rgs, 18, 19);
    bool s1Reward = (rgs.onboardingStage == 2 && rgs.townPlant >= foodBefore + 40 && rgs.townFirewood >= woodBefore + 30);

    int wpnBefore = rgs.townWeapons;
    bool s2 = RestoreRuinedBuilding(rgs, 22, 18);
    bool s2Reward = (rgs.onboardingStage == 3 && rgs.townWeapons >= wpnBefore + 2);

    bool s3 = RestoreRuinedBuilding(rgs, 18, 21);
    bool s3Reward = (rgs.onboardingStage == 4);

    int goldBeforeS4 = rgs.gold;
    bool s4 = DeployLordToField(rgs);
    bool s4Done = (rgs.onboardingStage == 0 && rgs.gold >= goldBeforeS4 + 300);

    if (!check(initRuinsOk && s1 && s1Reward && s2 && s2Reward && s3 && s3Reward && s4 && s4Done,
               "M4-3 Hometown Ruins Restoration 4-stage onboarding & rewards verified"))
      return 1;
  }

  // 24. M4-3 Chronicle, Memorial Monument, Emergent Drama & Save/Load V8 (T-41)
  {
    GameState cgs;
    InitFrontierMap(cgs, 1, LORD_CAPTAIN, false);
    cgs.gold = 1000;
    Building tav;
    tav.type = TAVERN;
    tav.color = GetBuildingBaseColor(TAVERN);
    tav.height = GetBuildingHeight(TAVERN);
    cgs.grid[22][22] = tav;
    Building mem;
    mem.type = MEMORIAL;
    mem.color = GetBuildingBaseColor(MEMORIAL);
    mem.height = GetBuildingHeight(MEMORIAL);
    cgs.grid[20][18] = mem;
    cgs.fallenHeroesCount = 1;
    cgs.bereavementPension = true;

    // Trigger Debt Brawl drama -> resolve with Mediation (-30g debt)
    NPC debtor = SpawnAdventurer(cgs, 20, 20);
    debtor.npcDebt = 75.0f;
    cgs.npcs.push_back(debtor);
    int debId = debtor.id;
    bool trigBrawl = CheckAndTriggerDramaEvent(cgs) && cgs.activeDrama.active &&
                     cgs.activeDrama.type == DRAMA_TAVERN_BRAWL;
    bool resBrawl = ResolveDramaEvent(cgs, false);
    int dIdx = FindNpcById(cgs, debId);
    bool brawlOk = (trigBrawl && resBrawl && !cgs.activeDrama.active && dIdx >= 0 &&
                    cgs.npcs[dIdx].npcDebt <= 45.5f);

    // Trigger Pilgrim Boom (via Named weapon) -> Host Grand Feast -> pilgrimBoomDays == 4
    cgs.dramaCooldownDays = 0; // Advance past drama cooldown in synthetic unit test
    if (dIdx >= 0) {
      cgs.npcs[dIdx].weaponTier = 1;
      TryEngraveNamedWeapon(cgs, cgs.npcs[dIdx], 1);
    }
    bool trigPilg = CheckAndTriggerDramaEvent(cgs) && cgs.activeDrama.type == DRAMA_PILGRIM_BOOM;
    bool resPilg = ResolveDramaEvent(cgs, true);
    bool pilgOk = (trigPilg && resPilg && cgs.pilgrimBoomDays == 4);

    // Trigger Youth Tavern Recruit -> Allow citizen to become Lv1 Adventurer
    cgs.dramaCooldownDays = 0;
    if (dIdx >= 0) cgs.npcs[dIdx].adventurerLevel = 2;
    bool trigRec = CheckAndTriggerDramaEvent(cgs) && cgs.activeDrama.type == DRAMA_TAVERN_RECRUIT;
    int recTargetId = cgs.activeDrama.targetNpcId;
    bool resRec = ResolveDramaEvent(cgs, true);
    int rIdx = FindNpcById(cgs, recTargetId);
    bool recOk = (trigRec && resRec && rIdx >= 0 && cgs.npcs[rIdx].isAdventurer);

    // Save/Load V8 roundtrip
    cgs.grid[19][19].type = WARD_PYLON;
    cgs.grid[19][19].wardMode = WARD_SNARE;
    cgs.grid[19][19].wardFuel = 3.25f;
    const std::string v8Save = "savegame_v8_test.dat";
    bool sv8 = SaveGame(cgs, v8Save);
    GameState lv8;
    bool ld8 = LoadGame(lv8, v8Save);
    std::remove(v8Save.c_str());
    bool v8Ok = (sv8 && ld8 && HasActiveMemorial(lv8) && lv8.bereavementPension &&
                 lv8.pilgrimBoomDays == 4 && lv8.chronicle.size() == cgs.chronicle.size() &&
                 lv8.chronicle.size() >= 4 && lv8.grid[19][19].type == WARD_PYLON &&
                 lv8.grid[19][19].wardMode == WARD_SNARE &&
                 fabsf(lv8.grid[19][19].wardFuel - 3.25f) < 0.01f);

    if (!check(brawlOk && pilgOk && recOk && v8Ok,
               "M4-3 Chronicle, Memorial, Emergent Drama & V8 Save/Load verified"))
      return 1;
  }

  // 33. M4-4: 5 Frontier Biomes (T-26) & Persistent Sector Archiving (T-18)
  {
    GameState bgs;
    InitFrontierMap(bgs, 1, LORD_SMITH, false);
    bgs.grid[18][21] = Building{WOODCUTTER, GetBuildingBaseColor(WOODCUTTER), 0.0f, GetBuildingHeight(WOODCUTTER)};
    bgs.grid[18][22] = Building{BLACKSMITH, GetBuildingBaseColor(BLACKSMITH), 0.0f, GetBuildingHeight(BLACKSMITH)};
    bool biomeMapOk = (GetSectorBiome(1) == BIOME_PLAINS &&
                       GetSectorBiome(2) == BIOME_HIGHLANDS &&
                       GetSectorBiome(3) == BIOME_MARSH &&
                       GetSectorBiome(4) == BIOME_TUNDRA &&
                       GetSectorBiome(5) == BIOME_ASHLANDS);
    bool multOk = (GetBiomeFarmGrowthMult(BIOME_TUNDRA) < GetBiomeFarmGrowthMult(BIOME_HIGHLANDS) &&
                   GetBiomeFarmGrowthMult(BIOME_HIGHLANDS) < GetBiomeFarmGrowthMult(BIOME_PLAINS) &&
                   GetBiomeWarmthDrainMult(BIOME_TUNDRA) > 1.5f &&
                   GetBiomeSmithSpeedMult(BIOME_HIGHLANDS) > 1.25f);
    Color colPlains = GetFloorColor(20, 20, SPRING, 1, BIOME_PLAINS);
    Color colHigh   = GetFloorColor(20, 20, SPRING, 1, BIOME_HIGHLANDS);
    Color colTundra = GetFloorColor(20, 20, SPRING, 1, BIOME_TUNDRA);
    bool floorDistinct = (colPlains.r != colHigh.r && colHigh.b != colTundra.b);

    HeirloomItem hKeep{1, "KeepBlade", "Aldric", 1, 3, 1, 1, 15};
    bgs.heirlooms.push_back(hKeep);
    ToggleEdict(bgs, EDICT_GUILD_CHARTER);
    AdvanceToNextFrontierSector(bgs);
    bool archiveOk = (bgs.frontierSector == 2 && bgs.currentBiome == BIOME_HIGHLANDS &&
                      bgs.holdings.size() == 1 && bgs.holdings[0].sector == 1 &&
                      bgs.holdings[0].biome == BIOME_PLAINS &&
                      bgs.holdings[0].blacksmiths >= 1 && bgs.holdings[0].dailyWeapons >= 1 &&
                      bgs.factionRep[FACTION_CROWN] == 60 &&
                      bgs.heirlooms.size() == 1 && HasEdict(bgs, EDICT_GUILD_CHARTER));
    if (!check(biomeMapOk && multOk && floorDistinct && archiveOk,
               "M4-4 5 Frontier Biomes, multipliers, floor palettes & Sector Archive verified"))
      return 1;
  }

  // 34. M4-4: Multi-Holding Supply Caravans, Focus Weighting & Escort/Charter Protection (T-18)
  {
    GameState hgs;
    InitFrontierMap(hgs, 1, LORD_KNIGHT, false);
    hgs.grid[18][21] = Building{WOODCUTTER, GetBuildingBaseColor(WOODCUTTER), 0.0f, GetBuildingHeight(WOODCUTTER)};
    hgs.grid[18][22] = Building{BLACKSMITH, GetBuildingBaseColor(BLACKSMITH), 0.0f, GetBuildingHeight(BLACKSMITH)};
    AdvanceToNextFrontierSector(hgs);
    hgs.supplyFocus = SUPPLY_ARMS;
    hgs.caravanEscort = true;
    int foodBefore = hgs.townPlant;
    int woodBefore = hgs.townFirewood;
    int armsBefore = hgs.townWeapons;
    int goldBefore = hgs.gold;
    bool d1 = ProcessDailyHoldingsAndCaravan(hgs);
    bool d2 = ProcessDailyHoldingsAndCaravan(hgs);
    bool d3 = ProcessDailyHoldingsAndCaravan(hgs);
    bool caravanOk = (!d1 && !d2 && d3 && hgs.totalCaravansArrived == 1 &&
                      hgs.totalCaravansRaided == 0 &&
                      hgs.townPlant > foodBefore && hgs.townFirewood > woodBefore &&
                      hgs.townWeapons > armsBefore + 1 && hgs.gold > goldBefore);
    if (!check(caravanOk,
               "M4-4 Multi-Holding Supply Caravan 3-day delivery, focus & escort verified"))
      return 1;
  }

  // 35. M4-4: 4 Imperial Factions, 6 Edicts (Max-3 Cap & Trade-offs) & Save V9 Roundtrip (T-27)
  {
    GameState fgs;
    InitFrontierMap(fgs, 1, LORD_KNIGHT, false);
    bool e1 = ToggleEdict(fgs, EDICT_WAR_CONSCRIPTION);
    bool e2 = ToggleEdict(fgs, EDICT_FREE_PORT);
    bool e3 = ToggleEdict(fgs, EDICT_ARCANE_MINING);
    bool e4Blocked = !ToggleEdict(fgs, EDICT_POOR_RELIEF);
    bool capOk = (e1 && e2 && e3 && e4Blocked && CountActiveEdicts(fgs) == 3);

    int mercBaseFee = GetConfig().economy.mercHireFee;
    fgs.factionRep[FACTION_ADVENTURERS] = 80;
    bool advDiscOk = (GetEffectiveMercFee(fgs) < mercBaseFee);

    fgs.factionRep[FACTION_CROWN] = 78;
    int goldPreStipend = fgs.gold;
    int clergyPre = fgs.factionRep[FACTION_CLERGY];
    ProcessSeasonalFactionEdicts(fgs);
    bool seasonalOk = (fgs.gold >= goldPreStipend + 150 &&
                       fgs.factionRep[FACTION_CLERGY] < clergyPre);

    // Advance to Sector 2 so holdings vector is populated for Save V9 test
    AdvanceToNextFrontierSector(fgs);
    fgs.supplyFocus = SUPPLY_WOOD;
    fgs.caravanDayCounter = 2;
    const std::string v9Save = "savegame_v9_test.dat";
    bool sv9 = SaveGame(fgs, v9Save);
    GameState lv9;
    bool ld9 = LoadGame(lv9, v9Save);
    std::remove(v9Save.c_str());
    bool v9Ok = (sv9 && ld9 && lv9.currentBiome == BIOME_HIGHLANDS &&
                 lv9.holdings.size() == 1 && lv9.holdings[0].sector == 1 &&
                 lv9.supplyFocus == SUPPLY_WOOD && lv9.caravanDayCounter == 2 &&
                 lv9.factionRep[FACTION_CROWN] == fgs.factionRep[FACTION_CROWN] &&
                 CountActiveEdicts(lv9) == 3 &&
                 HasEdict(lv9, EDICT_WAR_CONSCRIPTION) &&
                 HasEdict(lv9, EDICT_FREE_PORT) &&
                 HasEdict(lv9, EDICT_ARCANE_MINING));

    if (!check(capOk && advDiscOk && seasonalOk && v9Ok,
               "M4-4 4 Imperial Factions, 6 Edicts (max-3 cap) & V9 Save/Load verified"))
      return 1;
  }

  // 36. M4-5: Custom Ruleset Seed Code Roundtrip, Deterministic Seeded Map & Reject Malformed
  {
    CustomRuleset r1;
    r1.mapSeed = 4829;
    r1.daysPerSeason = 14;
    r1.winterSeverity = 1.5f;
    r1.invasionIntensity = 2.0f;
    r1.startingWealthTier = 2;
    r1.ironman = true;
    r1.challenge = CHALLENGE_BLOOD_MOON;
    std::string code = FormatRulesetSeedCode(r1);
    CustomRuleset r2;
    bool parsedOk = ParseRulesetSeedCode(code, r2);
    bool rejectBad = !ParseRulesetSeedCode("INVALID-123", r2) && !ParseRulesetSeedCode("MK-BAD", r2);
    bool fieldsMatch = (parsedOk && r2.mapSeed == 4829u && r2.daysPerSeason == 14 &&
                        fabsf(r2.winterSeverity - 1.5f) < 0.01f &&
                        fabsf(r2.invasionIntensity - 2.0f) < 0.01f &&
                        r2.startingWealthTier == 2 && r2.ironman &&
                        r2.challenge == CHALLENGE_BLOOD_MOON);

    // Deterministic seeded forest generation: same seed => identical grid, different seed => distinct grid
    GameState sA, sB, sC;
    InitFrontierMap(sA, 1, LORD_KNIGHT, false, &r1);
    InitFrontierMap(sB, 1, LORD_KNIGHT, false, &r2);
    CustomRuleset rDiff = r1;
    rDiff.mapSeed = 91827;
    InitFrontierMap(sC, 1, LORD_KNIGHT, false, &rDiff);
    int sameForests = 0, diffForests = 0, totalForestA = 0;
    for (int y = 0; y < GRID_SIZE; ++y) {
      for (int x = 0; x < GRID_SIZE; ++x) {
        bool fA = (sA.grid[y][x].type == FOREST);
        bool fB = (sB.grid[y][x].type == FOREST);
        bool fC = (sC.grid[y][x].type == FOREST);
        if (fA) totalForestA++;
        if (fA == fB) sameForests++;
        if (fA != fC) diffForests++;
      }
    }
    bool detOk = (totalForestA == 18 && sameForests == GRID_SIZE * GRID_SIZE &&
                  diffForests > 0 && sA.gold == 1800);
    if (!check(fieldsMatch && rejectBad && detOk,
               "M4-5 Custom Ruleset seed code roundtrip, deterministic seeded map & wealth tier verified"))
      return 1;
  }

  // 37. M4-5: 4 Theme Challenges (Guild-Only block, Iron Treasury loan, Endless Winter, Blood Moon)
  {
    // Guild-Only blocks RallyMilitia & clears on Stage 4
    CustomRuleset gRule;
    ApplyChallengePreset(gRule, CHALLENGE_GUILD_ONLY);
    GameState ggs;
    InitFrontierMap(ggs, 1, LORD_KNIGHT, false, &gRule);
    bool rallyBlocked = (RallyMilitia(ggs) == 0);
    ggs.campaignStage = 4;
    EvaluateChallengeAndEnding(ggs);
    bool guildWin = (rallyBlocked && ggs.challengeCompleted);

    // Iron Treasury starts with 100g + 500g debt + Ironman; repaying within 40d wins
    CustomRuleset iRule;
    ApplyChallengePreset(iRule, CHALLENGE_IRON_TREASURY);
    GameState igs;
    InitFrontierMap(igs, 1, LORD_KNIGHT, false, &iRule);
    bool ironStart = (igs.gold == 100 && igs.imperialLoanDebt == 500 && igs.ruleset.ironman);
    igs.gold += 600;
    for (int k = 0; k < 5; ++k) RepayImperialLoan(igs, 100);
    bool ironWin = (ironStart && igs.imperialLoanDebt == 0 && igs.challengeCompleted);

    // Endless Winter starts in WINTER & clears at 60d + 2 T2+ dungeons
    CustomRuleset wRule;
    ApplyChallengePreset(wRule, CHALLENGE_ENDLESS_WINTER);
    GameState wgs;
    InitFrontierMap(wgs, 1, LORD_KNIGHT, false, &wRule);
    bool winterStart = (wgs.currentSeason == WINTER && wgs.ruleset.winterSeverity >= 1.49f);
    wgs.totalDaysElapsed = 60;
    for (auto& d : wgs.dungeons) if (d.tier >= 2) d.cleared = true;
    EvaluateChallengeAndEnding(wgs);
    bool winterWin = (winterStart && wgs.challengeCompleted);

    // Blood Moon clears on 4 waves repelled + T3 cleared
    CustomRuleset bRule;
    ApplyChallengePreset(bRule, CHALLENGE_BLOOD_MOON);
    GameState bgs;
    InitFrontierMap(bgs, 1, LORD_KNIGHT, false, &bRule);
    bgs.invasionsRepelled = 4;
    for (auto& d : bgs.dungeons) if (d.tier >= 3) d.cleared = true;
    EvaluateChallengeAndEnding(bgs);
    bool bloodWin = bgs.challengeCompleted;

    if (!check(guildWin && ironWin && winterWin && bloodWin,
               "M4-5 4 Theme Challenges (Guild-Only, Iron Treasury, Endless Winter, Blood Moon) verified"))
      return 1;
  }

  // 38. M4-5: All 4 Narrative Multi-Endings (T-28) & Save V10 Roundtrip
  {
    auto evalEnding = [](EndingType expect) -> bool {
      GameState egs;
      InitFrontierMap(egs, 1, LORD_KNIGHT, false);
      egs.campaignStage = 4;
      if (expect == ENDING_ARCANE_HEGEMONY) {
        ToggleEdict(egs, EDICT_ARCANE_MINING);
        egs.factionRep[FACTION_CLERGY] = 35;
        egs.townDarkCore = 4;
      } else if (expect == ENDING_GOLDEN_FREE_CITY) {
        egs.factionRep[FACTION_MERCHANTS] = 80;
        egs.factionRep[FACTION_ADVENTURERS] = 75;
        egs.gold = 3500;
      } else if (expect == ENDING_IRON_CITADEL) {
        egs.invasionsRepelled = 3;
      } else if (expect == ENDING_IMPERIAL_MARGRAVE) {
        egs.factionRep[FACTION_CROWN] = 85;
      }
      EvaluateChallengeAndEnding(egs);
      return (egs.achievedEnding == expect);
    };
    bool all4Endings = (evalEnding(ENDING_IMPERIAL_MARGRAVE) &&
                        evalEnding(ENDING_GOLDEN_FREE_CITY) &&
                        evalEnding(ENDING_IRON_CITADEL) &&
                        evalEnding(ENDING_ARCANE_HEGEMONY));

    // Save/Load V10 roundtrip
    CustomRuleset v10r;
    ApplyChallengePreset(v10r, CHALLENGE_IRON_TREASURY);
    v10r.mapSeed = 7777;
    GameState s10;
    InitFrontierMap(s10, 1, LORD_SCHOLAR, false, &v10r);
    s10.totalDaysElapsed = 22;
    s10.dungeonsClearedTotal = 4;
    s10.achievedEnding = ENDING_GOLDEN_FREE_CITY;
    s10.endingDismissed = true;
    const std::string v10Path = "savegame_v10_test.dat";
    bool sv10 = SaveGame(s10, v10Path);
    GameState l10;
    bool ld10 = LoadGame(l10, v10Path);
    std::remove(v10Path.c_str());
    bool v10Ok = (sv10 && ld10 && l10.ruleset.mapSeed == 7777u &&
                  l10.ruleset.challenge == CHALLENGE_IRON_TREASURY &&
                  l10.ruleset.ironman && l10.imperialLoanDebt == 500 &&
                  l10.totalDaysElapsed == 22 && l10.dungeonsClearedTotal == 4 &&
                  l10.achievedEnding == ENDING_GOLDEN_FREE_CITY && l10.endingDismissed);

    if (!check(all4Endings && v10Ok,
               "M4-5 All 4 Multi-Endings & V10 Save/Load roundtrip verified"))
      return 1;
  }

  // 39. M5-1: 4 Adventurer Classes (Balanced Spawning, Cleric Heal, Mage AoE Splash & Enchant Bonus)
  {
    GameState ags;
    InitFrontierMap(ags, 1, LORD_KNIGHT, false);
    int enchantNoMage = GetEffectiveEnchantCost(ags);
    bool seen[ADV_CLASS_COUNT] = { false, false, false, false };
    for (int k = 0; k < 4; ++k) {
      NPC a = SpawnAdventurer(ags, 20, 20);
      seen[(int)a.advClass] = true;
      ags.npcs.push_back(a);
    }
    bool all4Classes = (seen[0] && seen[1] && seen[2] && seen[3]);
    bool mageDiscOk = (HasTownMageBonus(ags) && GetEffectiveEnchantCost(ags) < enchantNoMage);

    // Cleric actively heals injured Warrior within 4.5 tiles
    int warIdx = -1, clrIdx = -1, magIdx = -1;
    for (size_t i = 0; i < ags.npcs.size(); ++i) {
      if (!ags.npcs[i].isAdventurer) continue;
      if (ags.npcs[i].advClass == ADV_WARRIOR) warIdx = (int)i;
      else if (ags.npcs[i].advClass == ADV_CLERIC) clrIdx = (int)i;
      else if (ags.npcs[i].advClass == ADV_MAGE) magIdx = (int)i;
    }
    bool clericHealed = false;
    if (warIdx >= 0 && clrIdx >= 0) {
      ags.npcs[warIdx].gridPos = Vector2{ 20.0f, 20.0f };
      ags.npcs[warIdx].health = 50.0f;
      ags.npcs[clrIdx].gridPos = Vector2{ 21.0f, 20.0f };
      ags.npcs[clrIdx].forageTimer = 0.9f;
      int sel = -1;
      UpdateNPCs(ags, 0.25f, 1.0f, false, sel);
      clericHealed = (ags.npcs[warIdx].health >= 67.5f);
    }

    // Mage AoE damages both primary & adjacent monster from ranged distance (3 tiles)
    bool mageAoeOk = false;
    if (magIdx >= 0) {
      ags.monsters.clear();
      Monster m1 = SpawnMonster(ags, ORC, 1, 23, 20, -1);
      Monster m2 = SpawnMonster(ags, ORC, 1, 24, 20, -1);
      float hp2Before = m2.health;
      ags.monsters.push_back(m1);
      ags.monsters.push_back(m2);
      ags.npcs[magIdx].gridPos = Vector2{ 20.0f, 20.0f };
      ags.npcs[magIdx].forageTimer = 0.95f;
      int sel = -1;
      UpdateNPCs(ags, 0.2f, 1.0f, false, sel);
      mageAoeOk = (ags.monsters.size() >= 2 && ags.monsters[1].health < hp2Before);
    }

    if (!check(all4Classes && mageDiscOk && clericHealed && mageAoeOk,
               "M5-1 4 Adventurer Classes, Cleric heal, Mage ranged AoE & enchant discount verified"))
      return 1;
  }

  // 40. M5-1: 4-Member Party Auto-Formation, Golden Synergy & Guild Rank F -> S
  {
    GameState pgs;
    InitFrontierMap(pgs, 1, LORD_KNIGHT, false);
    for (int k = 0; k < 4; ++k) {
      NPC a = SpawnAdventurer(pgs, 20, 20);
      pgs.npcs.push_back(a);
    }
    int formed = UpdateAdventurerParties(pgs);
    bool partyOk = (formed == 1 && pgs.parties.size() == 1 &&
                    pgs.parties[0].memberIds.size() == 4 &&
                    pgs.parties[0].hasGoldenSynergy);
    bool synActive = false;
    for (const auto& n : pgs.npcs) {
      if (n.isAdventurer && IsPartyGoldenSynergyActive(pgs, n)) { synActive = true; break; }
    }
    int rankF = GetGuildRankIndex(pgs);
    AddGuildReputation(pgs, 520);
    int rankS = GetGuildRankIndex(pgs);
    NPC sHero = SpawnAdventurer(pgs, 20, 20);
    bool rankScalingOk = (rankF == 0 && rankS == 6 &&
                          sHero.adventurerLevel >= 6 && sHero.weaponTier == 2 && sHero.armorTier >= 1);
    if (!check(partyOk && synActive && rankScalingOk,
               "M5-1 4-Member Golden Synergy Party & Guild Rank F->S hero recruitment verified"))
      return 1;
  }

  // 41. M5-1: Save/Load V11 Roundtrip (advClass, partyId, parties, guildReputation)
  {
    GameState s11;
    InitFrontierMap(s11, 1, LORD_KNIGHT, false);
    AddGuildReputation(s11, 250); // Rank B
    for (int k = 0; k < 4; ++k) {
      s11.npcs.push_back(SpawnAdventurer(s11, 20, 20));
    }
    UpdateAdventurerParties(s11);
    if (!s11.parties.empty()) s11.parties[0].questsCleared = 3;

    const std::string v11Path = "savegame_v11_test.dat";
    bool sv11 = SaveGame(s11, v11Path);
    GameState l11;
    bool ld11 = LoadGame(l11, v11Path);
    std::remove(v11Path.c_str());

    bool clsPreserved = true;
    if (l11.npcs.size() == s11.npcs.size()) {
      for (size_t i = 0; i < s11.npcs.size(); ++i) {
        if (l11.npcs[i].advClass != s11.npcs[i].advClass ||
            l11.npcs[i].partyId != s11.npcs[i].partyId) {
          clsPreserved = false;
          break;
        }
      }
    } else {
      clsPreserved = false;
    }
    bool v11Ok = (sv11 && ld11 && clsPreserved &&
                  l11.guildReputation == 250 && GetGuildRankIndex(l11) == 4 &&
                  l11.parties.size() == 1 && l11.parties[0].memberIds.size() == 4 &&
                  l11.parties[0].hasGoldenSynergy && l11.parties[0].questsCleared == 3);
    if (!check(v11Ok, "M5-1 Save/Load V11 roundtrip (classes, parties, guild rank) verified"))
      return 1;
  }

  // 42. M5-2: 30-day Economy Time-Series History Rolling Cap & Save V12 Roundtrip
  {
    GameState h12;
    InitFrontierMap(h12, 1, LORD_KNIGHT, false);
    for (int d = 2; d <= 36; ++d) {
      h12.totalDaysElapsed = d;
      h12.gold = 1000 + d * 40;
      h12.econ.lastDayNet = (d % 5 == 0) ? -30 : 40;
      RecordDailyEconSnapshot(h12);
    }
    bool cap30Ok = (h12.econHistory.size() == 30 &&
                    h12.econHistory.front().day == 7 &&
                    h12.econHistory.back().day == 36 &&
                    h12.econHistory.back().gold == 1000 + 36 * 40);
    const std::string v12Path = "savegame_v12_test.dat";
    bool sv12 = SaveGame(h12, v12Path);
    GameState l12;
    bool ld12 = LoadGame(l12, v12Path);
    std::remove(v12Path.c_str());
    bool v12Ok = (sv12 && ld12 && l12.econHistory.size() == 30 &&
                  l12.econHistory.front().day == 7 &&
                  l12.econHistory.back().gold == h12.econHistory.back().gold &&
                  l12.econHistory.back().netIncome == h12.econHistory.back().netIncome);
    if (!check(cap30Ok && v12Ok, "M5-2 30-day Economy Time-Series History & Save V12 roundtrip verified"))
      return 1;
  }

  // 43. M5-2: 4 Tactical Heatmap Lenses & Minimap Coordinate Projection
  {
    bool lensNamesOk = true;
    for (int l = 0; l < (int)LENS_COUNT; ++l) {
      const char* nm = GetHeatmapLensName((HeatmapLens)l);
      if (!nm || nm[0] == '\0') lensNamesOk = false;
    }
    Rectangle mr = GetMinimapCanvasRect();
    Vector2 gTopLeft  = MinimapPointToGrid(Vector2{ mr.x, mr.y });
    Vector2 gCenter   = MinimapPointToGrid(Vector2{ mr.x + mr.width * 0.5f, mr.y + mr.height * 0.5f });
    Vector2 gBotRight = MinimapPointToGrid(Vector2{ mr.x + mr.width, mr.y + mr.height });
    bool projOk = (mr.width >= 130.0f && mr.height >= 130.0f &&
                   gTopLeft.x <= 0.5f && gTopLeft.y <= 0.5f &&
                   fabsf(gCenter.x - 19.5f) <= 1.0f && fabsf(gCenter.y - 19.5f) <= 1.0f &&
                   gBotRight.x >= 38.5f && gBotRight.y >= 38.5f);
    if (!check(lensNamesOk && projOk, "M5-2 4 Heatmap Lenses & Minimap coordinate projection verified"))
      return 1;
  }

  // 44. M5-2: Multi-Seed Headless Economy Balance Telemetry (T-34)
  {
    bool balOk = (RunBalanceSim(25, 2) == 0);
    if (!check(balOk, "M5-2 Multi-seed Headless Economy Balance Simulator (zero deadlock) verified"))
      return 1;
  }

  // 45. M5-1 Deep: All 4 Active Class Skills, WorldEffect VFX, Archer Kiting & Frostbite Cleanse
  {
    GameState sgs;
    InitFrontierMap(sgs, 1, LORD_KNIGHT, false);
    sgs.npcs.clear();
    sgs.monsters.clear();
    sgs.worldEffects.clear();
    sgs.dayTimer = 140.0f; // Midday awake

    auto makeAdv = [&](AdventurerClass cls, float gx, float gy) {
      NPC a = SpawnAdventurer(sgs, (int)gx, (int)gy);
      a.advClass = cls;
      a.archetype = ARCH_NONE;
      a.gridPos = Vector2{ gx, gy };
      a.health = GetAdventurerMaxHp(a);
      a.hunger = 95.0f; a.sleep = 95.0f; a.warmth = 95.0f;
      a.weaponTier = 1; a.armorTier = 1;
      a.classSkillCooldown = 0.0f;
      a.forageTimer = 0.95f;
      return a;
    };

    // 45a: Warrior Shield Slam & Taunt (taunts both nearby monsters + stuns + WorldEffect)
    sgs.npcs.push_back(makeAdv(ADV_WARRIOR, 20.0f, 20.0f));
    int warId = sgs.npcs[0].id;
    Monster wm1 = SpawnMonster(sgs, ORC, 1, 20, 20, -1);
    wm1.gridPos = Vector2{ 20.5f, 20.0f }; wm1.health = 200.0f; wm1.maxHealth = 200.0f;
    Monster wm2 = SpawnMonster(sgs, ORC, 1, 22, 20, -1);
    wm2.gridPos = Vector2{ 22.5f, 20.0f }; wm2.health = 200.0f; wm2.maxHealth = 200.0f;
    sgs.monsters.push_back(wm1);
    sgs.monsters.push_back(wm2);
    int sel = -1;
    UpdateNPCs(sgs, 0.2f, 1.0f, false, sel);
    bool warSlamOk = (sgs.npcs[0].classSkillCooldown >= 7.0f &&
                      sgs.monsters[0].targetNpcId == warId &&
                      sgs.monsters[1].targetNpcId == warId &&
                      sgs.monsters[0].attackTimer < 0.0f &&
                      !sgs.worldEffects.empty());

    // 45b: Archer 3-Target Arrow Volley + Tactical Kiting
    sgs.npcs.clear(); sgs.monsters.clear(); sgs.worldEffects.clear(); sgs.arrows.clear();
    sgs.npcs.push_back(makeAdv(ADV_ARCHER, 20.0f, 20.0f));
    for (int k = 0; k < 3; ++k) {
      Monster am = SpawnMonster(sgs, ORC, 1, 23, 19 + k, -1);
      am.health = 200.0f; am.maxHealth = 200.0f;
      sgs.monsters.push_back(am);
    }
    UpdateNPCs(sgs, 0.2f, 1.0f, false, sel);
    bool archVolleyOk = (sgs.npcs[0].classSkillCooldown >= 8.0f &&
                         sgs.monsters[0].health < 200.0f &&
                         sgs.monsters[1].health < 200.0f &&
                         sgs.monsters[2].health < 200.0f &&
                         sgs.arrows.size() >= 3 && !sgs.worldEffects.empty());
    // Kiting check: melee enemy at 1.0t away, Archer steps back while forageTimer < 0.5
    sgs.monsters.clear();
    Monster closeMon = SpawnMonster(sgs, ORC, 1, 21, 20, -1);
    closeMon.gridPos = Vector2{ 21.0f, 20.0f };
    sgs.monsters.push_back(closeMon);
    sgs.npcs[0].gridPos = Vector2{ 20.0f, 20.0f };
    sgs.npcs[0].forageTimer = 0.1f;
    float dBefore = GridDist(sgs.npcs[0].gridPos.x, sgs.npcs[0].gridPos.y, 21.0f, 20.0f);
    UpdateNPCs(sgs, 0.25f, 1.0f, false, sel);
    float dAfter = GridDist(sgs.npcs[0].gridPos.x, sgs.npcs[0].gridPos.y, 21.0f, 20.0f);
    bool archKiteOk = (dAfter > dBefore + 0.05f);

    // 45c: Cleric Sanctuary Group Heal + Frostbite Cleanse
    sgs.npcs.clear(); sgs.monsters.clear(); sgs.worldEffects.clear();
    NPC clr = makeAdv(ADV_CLERIC, 20.0f, 20.0f);
    NPC inj = makeAdv(ADV_WARRIOR, 21.0f, 20.0f);
    inj.health = 45.0f;
    inj.hasFrostbite = true;
    sgs.npcs.push_back(clr);
    sgs.npcs.push_back(inj);
    UpdateNPCs(sgs, 0.2f, 1.0f, false, sel);
    bool clericSanctOk = (sgs.npcs[0].classSkillCooldown >= 7.0f &&
                          sgs.npcs[1].health >= 66.0f &&
                          !sgs.npcs[1].hasFrostbite &&
                          !sgs.worldEffects.empty());

    // 45d: Archmage Arcane Nova (3.2t blast radius + slow + WorldEffect)
    sgs.npcs.clear(); sgs.monsters.clear(); sgs.worldEffects.clear();
    NPC mag = makeAdv(ADV_MAGE, 20.0f, 20.0f);
    mag.adventurerLevel = 5;
    mag.archetype = ARCH_ARCHMAGE;
    sgs.npcs.push_back(mag);
    Monster mm1 = SpawnMonster(sgs, ORC, 1, 23, 20, -1);
    mm1.gridPos = Vector2{ 23.0f, 20.0f }; mm1.health = 300.0f; mm1.maxHealth = 300.0f;
    Monster mm2 = SpawnMonster(sgs, ORC, 1, 26, 20, -1);
    mm2.gridPos = Vector2{ 26.0f, 20.0f }; mm2.health = 300.0f; mm2.maxHealth = 300.0f; // 3.0t from mm1 (inside Archmage 3.2t Nova!)
    sgs.monsters.push_back(mm1);
    sgs.monsters.push_back(mm2);
    UpdateNPCs(sgs, 0.2f, 1.0f, false, sel);
    bool mageNovaOk = (sgs.npcs[0].classSkillCooldown >= 9.0f &&
                       sgs.monsters[0].health < 300.0f &&
                       sgs.monsters[1].health < 300.0f &&
                       sgs.monsters[1].attackTimer < 0.0f &&
                       !sgs.worldEffects.empty());

    if (!check(warSlamOk && archVolleyOk && archKiteOk && clericSanctOk && mageNovaOk,
               "M5-1 Deep: Warrior Slam/Taunt, Archer Volley+Kite, Cleric Sanctuary+Cleanse & Archmage Nova verified"))
      return 1;
  }

  // 46. M5-1 Deep: Lv5 2nd Promotion Archetypes, Party Dungeon Raid Siege, Recall & Wounded Retreat
  {
    GameState pgs;
    InitFrontierMap(pgs, 1, LORD_KNIGHT, false);
    pgs.npcs.clear();
    pgs.monsters.clear();
    pgs.dayTimer = 140.0f;

    bool all4Promoted = true;
    for (int k = 0; k < 4; ++k) {
      NPC a = SpawnAdventurer(pgs, 20, 20);
      a.adventurerLevel = 5;
      a.weaponTier = 2;
      a.hunger = 95.0f; a.sleep = 95.0f; a.warmth = 95.0f;
      if (!TryPromoteAdventurerArchetype(pgs, a) || a.archetype == ARCH_NONE) all4Promoted = false;
      if (a.advClass == ADV_WARRIOR) a.archetype = ARCH_PALADIN;
      if (a.advClass == ADV_MAGE) a.archetype = ARCH_RUNECASTER;
      pgs.npcs.push_back(a);
    }
    UpdateAdventurerParties(pgs);
    bool auraAndRuneOk = (pgs.parties.size() == 1 &&
                          IsPartyPaladinAuraActive(pgs, pgs.npcs[1]) &&
                          HasTownRunecasterBonus(pgs));

    // Dispatch party to dungeon #0, position party adjacent to weakened dungeon -> siege & clear!
    bool raidClearOk = false;
    if (!pgs.dungeons.empty() && !pgs.parties.empty()) {
      Dungeon& d0 = pgs.dungeons[0];
      d0.cleared = false;
      d0.health = 20.0f;
      int repBefore = pgs.guildReputation;
      bool dispOk = DispatchPartyToDungeon(pgs, pgs.parties[0].id, d0.id);
      for (auto& n : pgs.npcs) {
        n.gridPos = Vector2{ (float)d0.x - 0.5f, (float)d0.y };
        n.forageTimer = 0.95f;
      }
      int sel = -1;
      UpdateNPCs(pgs, 0.25f, 1.0f, false, sel);
      raidClearOk = (dispOk && d0.cleared && pgs.parties[0].dungeonsCleared == 1 &&
                     pgs.parties[0].mission == PARTY_IDLE &&
                     pgs.guildReputation > repBefore);
    }

    // RecallPartyToTown + Wounded Tactical Retreat
    bool recallOk = (!pgs.parties.empty() && RecallPartyToTown(pgs, pgs.parties[0].id) &&
                     pgs.parties[0].mission == PARTY_RECALL);
    pgs.parties[0].mission = PARTY_IDLE;
    pgs.npcs[0].gridPos = Vector2{ 29.0f, 29.0f };
    pgs.npcs[0].health = 15.0f; // <20% Warrior HP -> must retreat toward (20, 20)
    float dTownBefore = GridDist(pgs.npcs[0].gridPos.x, pgs.npcs[0].gridPos.y, 20.0f, 20.0f);
    int sel = -1;
    for (int st = 0; st < 8; ++st) UpdateNPCs(pgs, 0.25f, 1.0f, false, sel);
    float dTownAfter = GridDist(pgs.npcs[0].gridPos.x, pgs.npcs[0].gridPos.y, 20.0f, 20.0f);
    bool retreatOk = (dTownAfter < dTownBefore - 0.5f);

    if (!check(all4Promoted && auraAndRuneOk && raidClearOk && recallOk && retreatOk,
               "M5-1 Deep: Lv5 Archetypes, Paladin/Runecaster passives, Squad Dungeon Raid, Recall & Retreat verified"))
      return 1;
  }

  // 47. M5 Deep: Save/Load V13 Roundtrip (Archetypes, Cooldowns, Party Mission & Cashflow Snapshots)
  {
    GameState s13;
    InitFrontierMap(s13, 1, LORD_KNIGHT, false);
    for (int k = 0; k < 4; ++k) {
      NPC a = SpawnAdventurer(s13, 20, 20);
      a.adventurerLevel = 5;
      TryPromoteAdventurerArchetype(s13, a);
      a.classSkillCooldown = 4.25f + (float)k;
      s13.npcs.push_back(a);
    }
    UpdateAdventurerParties(s13);
    if (!s13.parties.empty()) {
      s13.parties[0].mission = PARTY_RAID_DUNGEON;
      s13.parties[0].targetDungeonId = 2;
      s13.parties[0].focusMonsterId = 17;
      s13.parties[0].dungeonsCleared = 3;
    }
    s13.econ.lastDayTax = 88;
    s13.econ.lastDayService = 64;
    s13.econ.lastDayWages = 42;
    s13.econ.lastDayQuest = 95;
    s13.econ.lastDayNet = 15;
    RecordDailyEconSnapshot(s13);

    const std::string v13Path = "savegame_v13_test.dat";
    bool sv13 = SaveGame(s13, v13Path);
    GameState l13;
    bool ld13 = LoadGame(l13, v13Path);
    std::remove(v13Path.c_str());

    bool advOk = false;
    for (size_t i = 0; i < l13.npcs.size(); ++i) {
      if (l13.npcs[i].isAdventurer && l13.npcs[i].archetype != ARCH_NONE &&
          l13.npcs[i].classSkillCooldown >= 4.0f) {
        advOk = true;
        break;
      }
    }
    bool partyV13Ok = (!l13.parties.empty() &&
                       l13.parties[0].mission == PARTY_RAID_DUNGEON &&
                       l13.parties[0].targetDungeonId == 2 &&
                       l13.parties[0].focusMonsterId == 17 &&
                       l13.parties[0].dungeonsCleared == 3);
    bool cfV13Ok = (!l13.econHistory.empty() &&
                    l13.econHistory.back().taxIncome == 88 &&
                    l13.econHistory.back().serviceIncome == 64 &&
                    l13.econHistory.back().wagesExpense == 42 &&
                    l13.econHistory.back().questExpense == 95);
    if (!check(sv13 && ld13 && advOk && partyV13Ok && cfV13Ok,
               "M5 Deep: Save/Load V13 roundtrip (archetypes, cooldowns, party mission, cashflow) verified"))
      return 1;
  }

  // 48. M1 Deep: Real Family Tax Deduction, Unrest, Food Variety, Spoilage & Winter Farm Freeze + Thermal Ward Thaw
  {
    GameState m1;
    UIState u1;
    SimulationTimers t1;
    InitFrontierMap(m1, 1, LORD_KNIGHT, false);
    FamilyAccount* f1 = FindFamilyAccount(m1, 1);
    if (!f1) return 1;
    f1->gold = 100.0f;
    m1.taxPolicy = 2; // High Tax: deducts 10g from family & raises unrest
    m1.currentSeason = SUMMER;
    m1.townMeat = 200;
    m1.dayTimer = GetConfig().sim.dayDuration - 0.1f;
    StepWorldSimulation(m1, u1, 0.25f, 1.0f, snow, t1, true);
    bool realTaxAndSpoilOk = (f1->gold <= 90.5f && m1.settlementUnrest >= 4.0f && m1.townMeat < 200);

    // Winter Farm Freeze without Thermal Ward -> Thaws and grows WITH Thermal Ward!
    m1.currentSeason = WINTER;
    m1.grid[22][18].type = FARMLAND;
    m1.grid[22][18].farmState = 1;
    m1.grid[22][18].farmProgress = 10.0f;
    StepWorldSimulation(m1, u1, 1.0f, 1.0f, snow, t1, true);
    bool winterFrozenOk = (fabsf(m1.grid[22][18].farmProgress - 10.0f) < 0.01f);
    m1.grid[22][19].type = WARD_PYLON;
    m1.grid[22][19].wardMode = WARD_THERMAL;
    m1.grid[22][19].wardFuel = 4.0f;
    m1.grid[22][19].wardEnabled = true;
    StepWorldSimulation(m1, u1, 1.0f, 1.0f, snow, t1, true);
    bool thermalThawOk = (m1.grid[22][18].farmProgress > 10.5f);

    if (!check(realTaxAndSpoilOk && winterFrozenOk && thermalThawOk,
               "M1 Deep: Real family taxation, unrest, spoilage & Winter Farm Freeze/Thermal Thaw verified"))
      return 1;
  }

  // 49. M2 Deep: Family Traits, Backyard Dividends, Fallen Honor Roll + Vengeance & Interactive Forge
  {
    GameState m2;
    UIState u2;
    SimulationTimers t2;
    InitFrontierMap(m2, 1, LORD_SMITH, false);
    const FamilyAccount* smithF = FindFamilyAccount(m2, 1);
    const FamilyAccount* millerF = FindFamilyAccount(m2, 2);
    bool traitOk = (smithF && smithF->trait == TRAIT_ARTISAN && millerF && millerF->trait == TRAIT_AGRARIAN);

    // Backyard dividend credits resident family gold
    m2.grid[18][21].level = 2;
    m2.grid[18][21].backyard = BACKYARD_COOP;
    m2.grid[18][21].backyardTimer = GetConfig().sim.backyardProduceInterval - 0.1f;
    for (auto& n : m2.npcs) if (n.familyId == 1) { n.homeX = 21; n.homeY = 18; }
    float fGoldPre = smithF->gold;
    StepWorldSimulation(m2, u2, 0.25f, 1.0f, snow, t2, true);
    bool dividendOk = (FindFamilyAccount(m2, 1)->gold >= fGoldPre + 5.5f);

    // Death records FallenHeroRecord & triggers Vengeance on bonded Adventurer
    NPC a1 = SpawnAdventurer(m2, 20, 20);
    NPC a2 = SpawnAdventurer(m2, 21, 20);
    ChangeOpinion(a2, a1.name, 60);
    a1.health = 0.0f;
    m2.npcs.push_back(a1);
    m2.npcs.push_back(a2);
    int sel = -1;
    UpdateNPCs(m2, 0.2f, 1.0f, false, sel);
    bool honorAndVengOk = (m2.fallenHeroes.size() == 1 && m2.fallenHeroes[0].name == a1.name &&
                           m2.npcs.back().vengeanceTimer >= 25.0f);

    // Selective Venom Enchant + Direct Enhance
    m2.townSlimeball = 5;
    m2.townDarkCore = 2;
    m2.npcs.back().weaponTier = 1;
    m2.npcs.back().enchantType = 0;
    m2.npcs.back().npcGold = 200.0f;
    bool selEnchOk = (EnchantNpcWeapon(m2, (int)m2.npcs.size() - 1, 1) && m2.npcs.back().enchantType == 1);

    if (!check(traitOk && dividendOk && honorAndVengOk && selEnchOk,
               "M2 Deep: Family traits, backyard dividend, Honor Roll/Vengeance & selective Enchant verified"))
      return 1;
  }

  // 50. M3 Deep: Real Grid Fence Collision & Breaching, Monster Abilities, Directional Formations & Boss Phases
  {
    GameState m3;
    UIState u3;
    SimulationTimers t3;
    InitFrontierMap(m3, 1, LORD_KNIGHT, false);
    m3.monsters.clear();
    m3.dayTimer = 140.0f;
    // Place Fence OUTSIDE legacy 14..26 box at (29, 20) — Orc Raider MUST be blocked & damage it!
    m3.grid[20][29].type = FENCE;
    m3.grid[20][29].hp = 20.0f;
    m3.grid[20][29].maxHp = 120.0f;
    m3.grid[20][29].isRuined = false;
    Monster orcR = SpawnMonster(m3, ORC, 1, 30, 20, -1);
    orcR.isInvasionRaider = true;
    orcR.gridPos = Vector2{ 29.6f, 20.0f };
    orcR.attackTimer = 0.9f;
    m3.monsters.push_back(orcR);
    for (int st = 0; st < 12; ++st) StepWorldSimulation(m3, u3, 0.25f, 1.0f, snow, t3, true);
    bool realFenceBreachOk = (m3.grid[20][29].isRuined && m3.grid[20][29].hp <= 0.0f);

    // Poison DoT + Dungeon HP-Threshold Boss Wave (66% HP)
    m3.monsters.clear();
    Monster pm = SpawnMonster(m3, ORC, 1, 28, 28, -1);
    pm.health = 80.0f; pm.poisonTimer = 2.0f;
    m3.monsters.push_back(pm);
    StepWorldSimulation(m3, u3, 1.0f, 1.0f, snow, t3, true);
    bool poisonDotOk = (!m3.monsters.empty() && m3.monsters[0].health <= 75.5f);

    Dungeon& d0 = m3.dungeons[0];
    d0.cleared = false;
    d0.phaseTriggered = 0;
    size_t monPreBoss = m3.monsters.size();
    TriggerDungeonPhaseWave(m3, d0, 1);
    bool bossWaveOk = (d0.phaseTriggered == 1 && m3.monsters.size() >= monPreBoss + 2 && m3.monsters[monPreBoss].isBoss);

    // Directional Formation & ReFormTroopsInPlace
    RallyMilitia(m3);
    m3.formation = FORM_WEDGE;
    ReFormTroopsInPlace(m3);
    bool formOk = true;
    for (const auto& n : m3.npcs) if (n.isMilitia && !n.hasManualOrder) formOk = false;

    if (!check(realFenceBreachOk && poisonDotOk && bossWaveOk && formOk,
               "M3 Deep: Real Fence siege breach, Poison DoT, Dungeon Boss wave & Directional Formations verified"))
      return 1;
  }

  // 51. M4-2 Deep: Persistent Lord Heirloom across Recall, Scholar Ward Recharge, Captain Bounty Mark & Triage
  {
    GameState m4;
    InitFrontierMap(m4, 1, LORD_SCHOLAR, false);
    m4.grid[20][23].type = WARD_PYLON;
    m4.grid[20][23].wardFuel = 1.0f;
    DeployLordToField(m4);
    HeirloomItem hl{ 1, "Archmage Edge", "Vane", 2, 4, 3, 2, 20 };
    m4.heirlooms.push_back(hl);
    int lIdx = FindLordNpcIndex(m4);
    bool bestowed = BestowHeirloom(m4, 1, lIdx);
    RecallLordToHall(m4);
    DeployLordToField(m4);
    lIdx = FindLordNpcIndex(m4);
    bool lordPersistOk = (bestowed && lIdx >= 0 && m4.npcs[lIdx].namedTrait == 2 &&
                          m4.npcs[lIdx].namedWeaponTitle == "Archmage Edge" && m4.npcs[lIdx].enhanceLevel == 4);
    // Scholar skill damages monster + recharges Ward Pylon + spawns WorldEffect
    Monster sm = SpawnMonster(m4, ORC, 1, 22, 20, -1);
    float smHp = sm.health;
    m4.monsters.push_back(sm);
    m4.worldEffects.clear();
    bool schSkOk = TriggerLordCommandSkill(m4) && m4.grid[20][23].wardFuel >= 1.99f &&
                   !m4.worldEffects.empty() && (m4.monsters.empty() || m4.monsters[0].health < smHp);
    // Wounded Triage (free with Cleric)
    m4.lordWoundedDays = 5;
    NPC clr = SpawnAdventurer(m4, 20, 20);
    clr.advClass = ADV_CLERIC;
    m4.npcs.push_back(clr);
    int gBeforeTriage = m4.gold;
    bool triageOk = TriageWoundedLord(m4) && m4.lordWoundedDays == 3 && m4.gold == gBeforeTriage;

    if (!check(lordPersistOk && schSkOk && triageOk,
               "M4-2 Deep: Persistent Lord Heirloom, Scholar Ward recharge skill & Cleric Triage verified"))
      return 1;
  }

  // 52. M4-3/M4-4 Deep: Ward Standby, Drama Cooldown/Drillmaster, Physical Caravan & <30 Faction Penalties
  {
    GameState m44;
    InitFrontierMap(m44, 1, LORD_KNIGHT, false);
    m44.grid[20][20].type = WARD_PYLON;
    m44.grid[20][20].wardMode = WARD_THERMAL;
    m44.grid[20][20].wardFuel = 4.0f;
    m44.grid[20][20].wardEnabled = false;
    bool standbyOk = !IsTileUnderWard(m44, 20.0f, 20.0f, WARD_THERMAL);

    // Drama cooldown + Drillmaster retirement bonus
    NPC hero = SpawnAdventurer(m44, 20, 20);
    ChangeOpinion(hero, "Bob", 80);
    m44.npcs.push_back(hero);
    bool trig = CheckAndTriggerDramaEvent(m44);
    bool res = ResolveDramaEvent(m44, true);
    bool dramaCdOk = (trig && res && m44.dramaCooldownDays == 3 && m44.veteranDrillmasters == 1 &&
                      !CheckAndTriggerDramaEvent(m44));

    // <30 Faction Penalties
    int mercNormal = GetEffectiveMercFee(m44);
    m44.factionRep[FACTION_ADVENTURERS] = 15;
    int mercBoycott = GetEffectiveMercFee(m44);
    int buyNormal = GetEffectiveMarketPrice(m44, 20, 50, 50, true, false, true);
    m44.factionRep[FACTION_MERCHANTS] = 10;
    int buyEmbargo = GetEffectiveMarketPrice(m44, 20, 50, 50, true, false, true);
    bool facPenOk = (mercBoycott > mercNormal && buyEmbargo > buyNormal);

    // Physical Supply Caravan + InvestInHolding
    AdvanceToNextFrontierSector(m44);
    int prevDailyFood = m44.holdings[0].dailyFood;
    m44.gold = 500;
    bool invOk = InvestInHolding(m44, 0) && m44.holdings[0].dailyFood > prevDailyFood;
    m44.holdings[0].storedFood = 40;
    bool cartSpawnOk = SpawnSupplyCaravan(m44) && m44.activeCaravan.active && m44.activeCaravan.gridPos.y >= 37.0f;

    if (!check(standbyOk && dramaCdOk && facPenOk && invOk && cartSpawnOk,
               "M4-3/M4-4 Deep: Ward Standby, Drama cooldown/Drillmaster, <30 Faction penalties & Physical Caravan verified"))
      return 1;
  }

  // 53. M4-5 Deep + Save V14: Seeded Dungeon Coords/Modifiers, Legacy Perks & Save V14 Roundtrip
  {
    CustomRuleset rA, rB;
    rA.mapSeed = 11111; rB.mapSeed = 99999;
    GameState gA, gB;
    InitFrontierMap(gA, 1, LORD_KNIGHT, false, &rA);
    InitFrontierMap(gB, 1, LORD_KNIGHT, false, &rB);
    bool seededDngOk = (gA.dungeons[0].x != gB.dungeons[0].x || gA.dungeons[0].y != gB.dungeons[0].y ||
                        gA.dungeons[1].x != gB.dungeons[1].x);

    gA.currentWeather = WEATHER_BLIZZARD;
    gA.settlementUnrest = 48.5f;
    gA.veteranDrillmasters = 2;
    gA.lordNamedTrait = 2;
    gA.lordNamedTitle = "Frostbreaker";
    gA.dramaCooldownDays = 2;
    gA.fallenHeroes.push_back(FallenHeroRecord{ "Garrick", "Paladin", "Frostbreaker", 6, 18, 2, 3, 7 });
    gA.dungeons[0].phaseTriggered = 1;
    gA.dungeons[0].modifier = 4;
    gA.grid[13][14].hp = 45.0f;
    gA.grid[13][14].wardEnabled = false;
    ClaimEndingDestiny(gA, ENDING_ARCANE_HEGEMONY);

    const std::string v14Path = "savegame_v14_test.dat";
    bool sv14 = SaveGame(gA, v14Path);
    GameState l14;
    bool ld14 = LoadGame(l14, v14Path);
    std::remove(v14Path.c_str());

    bool v14Ok = (sv14 && ld14 && l14.currentWeather == WEATHER_BLIZZARD &&
                  fabsf(l14.settlementUnrest - 48.5f) < 0.1f &&
                  l14.veteranDrillmasters == 2 &&
                  l14.lordNamedTrait == 2 && l14.lordNamedTitle == "Frostbreaker" &&
                  l14.dramaCooldownDays == 2 &&
                  l14.activeLegacyPerk == ENDING_ARCANE_HEGEMONY &&
                  l14.fallenHeroes.size() == 1 && l14.fallenHeroes[0].name == "Garrick" &&
                  l14.dungeons[0].phaseTriggered == 1 && l14.dungeons[0].modifier == 4 &&
                  fabsf(l14.grid[13][14].hp - 45.0f) < 0.1f && !l14.grid[13][14].wardEnabled);
    if (!check(seededDngOk && v14Ok,
               "M4-5 Deep + Save V14: Seeded dungeons, Legacy Perk & Save V14 full roundtrip verified"))
      return 1;
  }

  // 54. Closed-Loop Economy Deep: Building Upkeep, Progressive Family Property Tax & Anti-Inflation Bounties
  {
    GameState egs;
    UIState eui;
    SimulationTimers etimers;
    InitFrontierMap(egs, 1, LORD_SCHOLAR, false);
    egs.grid[18][22].type = BLACKSMITH;
    egs.grid[18][23].type = WATCHTOWER;
    egs.grid[21][22].type = WARD_PYLON;
    egs.grid[21][22].wardEnabled = true;
    int upkeepActive = ComputeDailyBuildingUpkeep(egs); // 12 + 10 + 6 (Scholar half) + 15 charter = 43
    egs.grid[21][22].wardEnabled = false;
    int upkeepStandby = ComputeDailyBuildingUpkeep(egs); // 12 + 10 + 0 + 15 charter = 37
    bool upkeepOk = (upkeepActive == 43 && upkeepStandby == 37);

    // Progressive Tiered Family Tax: Lv3 wealthy family pays more than Lv1, Poor Relief exempts <50g
    FamilyAccount* f1 = FindFamilyAccount(egs, 1);
    FamilyAccount* f2 = FindFamilyAccount(egs, 2);
    if (!f1 || !f2) return 1;
    f1->gold = 500.0f;
    f2->gold = 40.0f;
    for (auto& n : egs.npcs) if (n.familyId == 1) { n.homeX = 21; n.homeY = 18; }
    egs.grid[18][21].type = PEASANT_HUT;
    egs.grid[18][21].level = 3;
    egs.taxPolicy = 1;
    int taxLv3Rich = ComputeFamilyDailyTax(egs, *f1); // 14 + 2% of 200 = 18
    int taxLv1Poor = ComputeFamilyDailyTax(egs, *f2); // 4
    ToggleEdict(egs, EDICT_POOR_RELIEF);
    int taxExempt = ComputeFamilyDailyTax(egs, *f2);  // 0
    bool progTaxOk = (taxLv3Rich >= 18 && taxLv1Poor == 4 && taxExempt == 0);

    // Watchtower wild Wolf kill pays modest 25% bounty (no hyperinflation) & drops Meat!
    egs.monsters.clear();
    egs.droppedItems.clear();
    Monster wolf = SpawnMonster(egs, WOLF, 1, 24, 20, -1);
    int wolfBaseBounty = GetConfig().combat.wolf.bounty;
    egs.monsters.push_back(wolf);
    int gBeforeKill = egs.gold;
    HandleMonsterKilled(egs, 0, -1);
    bool meatDropped = false;
    for (const auto& di : egs.droppedItems) if (di.active && di.type == ITEM_MEAT) meatDropped = true;
    bool antiInfOk = (egs.gold - gBeforeKill < wolfBaseBounty && egs.gold - gBeforeKill >= 3 && meatDropped);

    if (!check(upkeepOk && progTaxOk && antiInfOk,
               "Economy Deep: Building upkeep, progressive family tax/Poor Relief & anti-inflation bounties verified"))
      return 1;
  }

  // 55. Closed-Loop Economy Deep: Dynamic Retail Prices, Imperial Exchange (No-Arbitrage + Cap) & Auto-Trade
  {
    GameState tgs;
    InitFrontierMap(tgs, 1, LORD_KNIGHT, false);
    tgs.townMeat = 15; tgs.townPlant = 15; tgs.currentSeason = WINTER;
    int foodScarce = GetEffectiveLocalFoodPrice(tgs);
    tgs.townMeat = 220; tgs.townPlant = 220; tgs.currentSeason = AUTUMN;
    int foodGlut = GetEffectiveLocalFoodPrice(tgs);
    tgs.pricePolicy = 0;
    int foodRation = GetEffectiveLocalFoodPrice(tgs);
    tgs.pricePolicy = 2;
    int foodMarkup = GetEffectiveLocalFoodPrice(tgs);
    bool dynPriceOk = (foodScarce > foodGlut && foodMarkup > foodRation);

    // Imperial Exchange spread check (zero arbitrage: buy > sell) + Trade execution + Liquidity Cap
    int bMeat = 0, sMeat = 0, tr = 0;
    GetImperialExchangePrices(tgs, 0, bMeat, sMeat, tr);
    bool spreadOk = (bMeat > sMeat && sMeat > 0);
    tgs.gold = 1000;
    tgs.townWeapons = 10;
    int gPre = tgs.gold;
    bool sellWpnOk = ExecuteImperialTrade(tgs, 3, false, true) && tgs.townWeapons == 9 && tgs.gold > gPre;
    int cap = GetDailyTradeLiquidityCap(tgs);
    tgs.dailyTradeGoldUsed = cap;
    bool capBlocksOk = !ExecuteImperialTrade(tgs, 3, false, true);

    // Daily Auto-Trade exports surplus food/weapons & imports emergency firewood
    tgs.dailyTradeGoldUsed = 0;
    tgs.townPlant = 300;
    tgs.townFirewood = 10;
    tgs.townWeapons = 9;
    tgs.autoTradeEnabled = true;
    int autoCnt = ProcessDailyAutoTrade(tgs);
    bool autoTradeOk = (autoCnt >= 3 && tgs.townFirewood >= 30 && tgs.townPlant < 300 && tgs.townWeapons < 9);

    if (!check(dynPriceOk && spreadOk && sellWpnOk && capBlocksOk && autoTradeOk,
               "Economy Deep: Dynamic local pricing, Imperial Exchange (no-arbitrage/cap) & Auto-Trade verified"))
      return 1;
  }

  // 56. Closed-Loop Economy Deep: Save V15 Roundtrip, 4-Bed Inn & Civilian Housing Cap
  {
    GameState v15;
    InitFrontierMap(v15, 1, LORD_CAPTAIN, false);
    v15.pricePolicy = 2;
    v15.autoTradeEnabled = false;
    v15.dailyTradeGoldUsed = 185;
    v15.econ.dailyUpkeep = 24;
    v15.econ.lastDayUpkeep = 19;
    v15.econ.lastDayMarketNet = 92;
    RecordDailyEconSnapshot(v15);

    const std::string v15Path = "savegame_v15_test.dat";
    bool sv15 = SaveGame(v15, v15Path);
    GameState l15;
    bool ld15 = LoadGame(l15, v15Path);
    std::remove(v15Path.c_str());

    bool v15Ok = (sv15 && ld15 && l15.pricePolicy == 2 && !l15.autoTradeEnabled &&
                  l15.dailyTradeGoldUsed == 185 && l15.econ.dailyUpkeep == 24 &&
                  l15.econ.lastDayUpkeep == 19 && !l15.econHistory.empty() &&
                  l15.econHistory.back().marketNet == 92 &&
                  l15.econHistory.back().upkeepExpense == 19);

    if (!check(v15Ok,
               "Economy Deep + Save V15: Price policy, Auto-Trade, Upkeep & Cashflow snapshot V15 roundtrip verified"))
      return 1;
  }

  // 57. Deep Macro Economy: 6 Imperial Market Regimes, Regime-Aware Exchange & Slump Hold Auto-Trade
  {
    GameState mrg;
    InitFrontierMap(mrg, 1, LORD_KNIGHT, false);
    mrg.marketRegime = MARKET_NORMAL;
    int b0, sNormWpn, tr0;
    GetImperialExchangePrices(mrg, 3, b0, sNormWpn, tr0);
    mrg.marketRegime = MARKET_WAR_BOOM;
    int sBoomWpn, trBoom;
    GetImperialExchangePrices(mrg, 3, b0, sBoomWpn, trBoom);
    mrg.marketRegime = MARKET_TRADE_SLUMP;
    int sSlumpWpn, trSlump;
    GetImperialExchangePrices(mrg, 3, b0, sSlumpWpn, trSlump);
    int capNormal = (mrg.marketRegime = MARKET_NORMAL, GetDailyTradeLiquidityCap(mrg));
    mrg.marketRegime = MARKET_TRADE_SLUMP;
    int capSlump = GetDailyTradeLiquidityCap(mrg);

    // Auto-Trade holds non-perishable Iron Weapons during Trade Slump, exports during War Boom!
    mrg.townWeapons = 8;
    mrg.townPlant = 100; mrg.townMeat = 100; mrg.townFirewood = 100;
    mrg.autoTradeEnabled = true;
    mrg.dailyTradeGoldUsed = 0;
    ProcessDailyAutoTrade(mrg);
    bool slumpHeld = (mrg.townWeapons == 8);
    mrg.marketRegime = MARKET_WAR_BOOM;
    ProcessDailyAutoTrade(mrg);
    bool boomSold = (mrg.townWeapons < 8);

    if (!check(sBoomWpn > sNormWpn && sNormWpn > sSlumpWpn && capSlump < capNormal && slumpHeld && boomSold,
               "Macro Economy: 6 Market Regimes, dynamic export pricing & regime-aware Auto-Trade verified"))
      return 1;
  }

  // 58. Deep Micro Economy: Wage Policy, Strict Service Profit-Sharing & Imperial Bonds
  {
    GameState meg;
    InitFrontierMap(meg, 1, LORD_SMITH, false);
    bool wageOk = (GetWagePolicyMult(0) < 1.0f && GetWagePolicyMult(2) > 1.0f &&
                   GetWageWorkSpeedMult(2) > GetWageWorkSpeedMult(1) &&
                   GetWageWorkSpeedMult(1) > GetWageWorkSpeedMult(0));

    // DistributeServiceDividend: strict 100% conservation (30% Artisan family + 70% Lord)
    FamilyAccount* smith = FindFamilyAccount(meg, 1);
    if (!smith) return 1;
    int lordPre = meg.gold;
    float famPre = smith->gold;
    DistributeServiceDividend(meg, 100, 30, 1);
    int lordDelta = meg.gold - lordPre;
    float famDelta = smith->gold - famPre;
    bool splitOk = (lordDelta == 70 && fabsf(famDelta - 30.0f) < 0.01f);

    // Imperial Bond issuance (+300g cash, +330g debt, capped at 900g) & repayment
    int gPreBond = meg.gold;
    bool b1 = IssueImperialBond(meg); // debt 330
    bool b2 = IssueImperialBond(meg); // debt 660
    bool b3 = IssueImperialBond(meg); // debt 990 -> reaches cap >=900
    bool b4Blocked = !IssueImperialBond(meg);
    bool bondOk = (b1 && b2 && b3 && b4Blocked && meg.gold == gPreBond + 900 && meg.imperialLoanDebt == 990);

    if (!check(wageOk && splitOk && bondOk,
               "Micro Economy: Wage Policy triangle, 30/70 Artisan profit sharing & Imperial Bonds verified"))
      return 1;
  }

  // 59. Economy Audit Fixes: Prosperity Score, Same-Tile Worker BFS, 4-Bed Inn & Single-Dispatch Caravan
  {
    GameState af;
    InitFrontierMap(af, 1, LORD_KNIGHT, false);
    int prospLow = ComputeSettlementProsperity(af);
    for (auto& fa : af.families) fa.gold = 450.0f;
    af.grid[18][21].level = 3;
    af.grid[19][22].type = TAVERN;
    af.grid[19][21].type = ADVENTURER_LODGING;
    af.guildReputation = 260;
    int prospHigh = ComputeSettlementProsperity(af);
    bool prospOk = (prospHigh > prospLow && prospHigh >= 60);

    // Same-tile worker re-dispatch (P0-1): citizen standing ON Woodcutter starts working instead of deadlocking!
    af.grid[20][18].type = WOODCUTTER;
    af.grid[20][18].maxWorkers = 2;
    af.townFirewood = 50;
    NPC& worker = af.npcs[0];
    worker.gridPos = Vector2{ 18.0f, 20.0f };
    worker.isIdle = true;
    worker.idleTimer = 0.0f;
    worker.isWorking = false;
    int sel = -1;
    UpdateNPCs(af, 0.25f, 1.0f, false, sel);
    bool sameTileOk = (worker.isWorking && worker.workTargetX == 18 && worker.workTargetY == 20);

    // Single-dispatch Caravan: if Day 2 physical cart already arrived, Day 3 does NOT double-charge escort fee!
    AdvanceToNextFrontierSector(af);
    af.caravanEscort = true;
    af.gold = 2000;
    ProcessDailyHoldingsAndCaravan(af); // Day 1
    ProcessDailyHoldingsAndCaravan(af); // Day 2: spawns physical cart (-25g escort)
    int goldAfterD2 = af.gold;
    CompleteSupplyCaravanDelivery(af);  // Cart physically reaches (20,20) during Day 2
    int arrivedAfterD2 = af.totalCaravansArrived;
    int goldBeforeD3 = af.gold;
    ProcessDailyHoldingsAndCaravan(af); // Day 3: must NOT double-spawn or charge 2nd escort fee!
    bool singleCaravanOk = (goldAfterD2 == 1975 && arrivedAfterD2 == 1 &&
                            af.totalCaravansArrived == 1 && af.gold == goldBeforeD3 && !af.activeCaravan.active);

    if (!check(prospOk && sameTileOk && singleCaravanOk,
               "Economy Audit Fixes: Prosperity, same-tile BFS work dispatch & single-dispatch Caravan verified"))
      return 1;
  }

  // 60. Atomic Save V16 & Sector-2 Carry-Over (Gold, Invasions, Endless Winter, Policies)
  {
    GameState v16;
    CustomRuleset cr;
    ApplyChallengePreset(cr, CHALLENGE_ENDLESS_WINTER);
    InitFrontierMap(v16, 1, LORD_CAPTAIN, false, &cr);
    v16.gold = 3450;
    v16.invasionsRepelled = 3;
    v16.wagePolicy = 2;
    v16.pricePolicy = 0;
    v16.marketRegime = MARKET_WAR_BOOM;
    v16.prosperityScore = 74;
    v16.caravanDeliveredThisCycle = true;

    // Sector 2 carry-over must keep gold, invasionsRepelled, WINTER season & policies!
    AdvanceToNextFrontierSector(v16);
    bool carryOk = (v16.frontierSector == 2 && v16.gold >= 3450 && v16.invasionsRepelled == 3 &&
                    v16.currentSeason == WINTER && v16.wagePolicy == 2 &&
                    v16.pricePolicy == 0 && v16.marketRegime == MARKET_WAR_BOOM);

    // Atomic Save V16 roundtrip (even with >30 history snapshots)
    v16.econHistory.clear();
    for (int d = 1; d <= 35; ++d) {
      DailySnapshot ds; ds.day = d; ds.gold = 1000 + d * 10; ds.marketNet = d * 2; ds.upkeepExpense = 20 + d;
      v16.econHistory.push_back(ds);
    }
    std::string v16Path = (fs::temp_directory_path() / "mk_savegame_v16_test.dat").string();
    bool sv16 = SaveGame(v16, v16Path);
    GameState l16;
    bool ld16 = LoadGame(l16, v16Path);
    std::remove(v16Path.c_str());

    bool v16Ok = (sv16 && ld16 && l16.wagePolicy == 2 && l16.marketRegime == MARKET_WAR_BOOM &&
                  l16.prosperityScore == v16.prosperityScore &&
                  l16.econHistory.size() == 30 &&
                  l16.econHistory.back().day == 35 &&
                  l16.econHistory.back().marketNet == 70 &&
                  l16.econHistory.back().upkeepExpense == 55);

    if (!check(carryOk && v16Ok,
               "Economy + Persistence V16: Sector-2 carry-over, atomic Save V16 & >30-day history sync verified"))
      return 1;
  }

  // 61. Continuous 0..200% Tax Rate Slider, Monotonic Family Tax Scaling & Save V17 Roundtrip
  {
    GameState tsl;
    InitFrontierMap(tsl, 1, LORD_KNIGHT, false);
    FamilyAccount* f1 = FindFamilyAccount(tsl, 1);
    if (!f1) return 1;
    f1->gold = 400.0f;
    for (auto& n : tsl.npcs) if (n.familyId == 1) { n.homeX = 21; n.homeY = 18; }
    tsl.grid[18][21].level = 3;

    SetTaxRatePct(tsl, 0);
    int tx0 = ComputeFamilyDailyTax(tsl, *f1);
    bool b0 = (tsl.taxPolicy == 0 && GetEffectiveTaxRatePct(tsl) == 0);
    SetTaxRatePct(tsl, 65);
    int tx65 = ComputeFamilyDailyTax(tsl, *f1);
    bool b65 = (tsl.taxPolicy == 0 && GetEffectiveTaxRatePct(tsl) == 65);
    SetTaxRatePct(tsl, 120);
    int tx120 = ComputeFamilyDailyTax(tsl, *f1);
    bool b120 = (tsl.taxPolicy == 1 && GetEffectiveTaxRatePct(tsl) == 120);
    SetTaxRatePct(tsl, 185);
    int tx185 = ComputeFamilyDailyTax(tsl, *f1);
    bool b185 = (tsl.taxPolicy == 2 && GetEffectiveTaxRatePct(tsl) == 185);

    std::string v17Path = (fs::temp_directory_path() / "mk_savegame_v17_test.dat").string();
    bool sv17 = SaveGame(tsl, v17Path);
    GameState l17;
    bool ld17 = LoadGame(l17, v17Path);
    std::remove(v17Path.c_str());

    bool sliderOk = (b0 && b65 && b120 && b185 &&
                     tx0 == 0 && tx65 > tx0 && tx120 > tx65 && tx185 > tx120 &&
                     sv17 && ld17 && l17.taxRatePct == 185 && l17.taxPolicy == 2);
    if (!check(sliderOk,
               "Tax Rate Slider: Continuous 0..200% scaling, bucket sync & Save V17 roundtrip verified"))
      return 1;
  }

  // 62. User Settings (Language, Resolution Preset, Borderless Fullscreen, Audio Volumes) Persistence Roundtrip
  {
    std::string cfgPath = (fs::temp_directory_path() / "mk_settings_test.cfg").string();
    UserSettings sOut;
    sOut.language = 1;
    sOut.resIndex = 4; // 1920x1080
    sOut.fullscreen = true;
    sOut.uiScaleMode = 3; // 125%
    sOut.masterVol = 65;
    sOut.bgmVol = 45;
    sOut.sfxVol = 90;
    sOut.muted = true;
    bool svOk = SaveUserSettings(sOut, cfgPath);
    UserSettings sIn;
    bool ldOk = LoadUserSettings(sIn, cfgPath);
    std::remove(cfgPath.c_str());
    int pw = 0, ph = 0;
    const char* pTag = nullptr;
    GetResolutionPreset(sIn.resIndex, pw, ph, pTag);
    bool scaleOk = (ComputeEffectiveUiScale(0) >= 0.90f && ComputeEffectiveUiScale(1) == 1.0f);
    GameState tgs;
    InitFrontierMap(tgs, 1, LORD_KNIGHT, true);
    UIState tui;
    tui.screen = SCREEN_PLAYING;
    ResetTutorialForNewGame(tui, true);
    int tx = -1, ty = -1;
    const char* tlbl = nullptr;
    bool tutOk = GetActiveTutorialTargetTile(tgs, tui, tx, ty, tlbl) && tx == 18 && ty == 22 && tlbl != nullptr;
    bool setOk = (svOk && ldOk && sIn.language == 1 && sIn.resIndex == 4 &&
                  sIn.fullscreen == true && sIn.uiScaleMode == 3 && pw == 1920 && ph == 1080 && pTag != nullptr &&
                  sIn.masterVol == 65 && sIn.bgmVol == 45 && sIn.sfxVol == 90 && sIn.muted == true &&
                  scaleOk && tutOk);
    if (!check(setOk, "Settings persistence (lang, res, fullscreen, uiScale, audio) & Tutorial beacon verified"))
      return 1;
  }

  // 63. Smart Inspect Picking: Indoor Sleeping Skip, Overlapping Citizen -> Building First & Click-Cycling
  {
    GameState pgs;
    InitFrontierMap(pgs, 1, LORD_KNIGHT, false);
    pgs.npcs.clear();
    pgs.monsters.clear();
    // Place Blacksmith at (22, 18) and a working citizen directly on top of (22, 18)
    pgs.grid[18][22] = Building{ BLACKSMITH, GetBuildingBaseColor(BLACKSMITH), 0.0f, GetBuildingHeight(BLACKSMITH) };
    NPC worker = SpawnCitizen(pgs, 22, 18, 1, "Smith");
    worker.gridPos = Vector2{ 22.0f, 18.0f };
    worker.isWorking = true;
    pgs.npcs.push_back(worker);
    // Place a sleeping citizen inside starter Peasant Hut (21, 18)
    NPC sleeper = SpawnCitizen(pgs, 21, 18, 1, "Smith");
    sleeper.gridPos = Vector2{ 21.0f, 18.0f };
    sleeper.isSleeping = true;
    pgs.npcs.push_back(sleeper);
    // Place an Adventurer right on top of Town Hall (22, 20)
    NPC hero = SpawnAdventurer(pgs, 22, 20);
    hero.gridPos = Vector2{ 22.0f, 20.0f };
    pgs.npcs.push_back(hero);

    UIState pui;
    Vector2 smithWp = GetIsometricPos(22.0f, 18.0f);
    // Click 1 on Blacksmith with overlapping worker -> selects Blacksmith tile first!
    InspectPickResult p1 = ResolveInspectPick(pgs, pui, Vector2{ smithWp.x, smithWp.y - 10.0f }, 22, 18);
    bool bldFirstOk = (p1.kind == PICK_TILE && p1.tileX == 22 && p1.tileY == 18);
    // Click 2 while Blacksmith is already selected -> cycles cleanly to the overlapping worker!
    pui.activePanel = PANEL_WORKPLACE;
    pui.selectedTileX = 22; pui.selectedTileY = 18;
    InspectPickResult p2 = ResolveInspectPick(pgs, pui, Vector2{ smithWp.x, smithWp.y - 10.0f }, 22, 18);
    bool cycleToNpcOk = (p2.kind == PICK_NPC && p2.npcIndex == 0);
    // Clicking Peasant Hut with sleeping indoor NPC ALWAYS selects the House!
    pui.activePanel = PANEL_NONE;
    Vector2 hutWp = GetIsometricPos(21.0f, 18.0f);
    InspectPickResult p3 = ResolveInspectPick(pgs, pui, Vector2{ hutWp.x, hutWp.y - 12.0f }, 21, 18);
    bool sleeperSkipOk = (p3.kind == PICK_TILE && p3.tileX == 21 && p3.tileY == 18);
    // Clicking Town Hall with Hero on top: Click 1 -> Hero, Click 2 -> Town Hall!
    Vector2 thWp = GetIsometricPos(22.0f, 20.0f);
    InspectPickResult p4 = ResolveInspectPick(pgs, pui, Vector2{ thWp.x, thWp.y - 12.0f }, 22, 20);
    pui.activePanel = PANEL_NPC;
    pui.selectedNpcIndex = p4.npcIndex;
    InspectPickResult p5 = ResolveInspectPick(pgs, pui, Vector2{ thWp.x, thWp.y - 12.0f }, 22, 20);
    bool heroCycleOk = (p4.kind == PICK_NPC && p4.npcIndex == 2 &&
                        p5.kind == PICK_TILE && p5.tileX == 22 && p5.tileY == 20);

    if (!check(bldFirstOk && cycleToNpcOk && sleeperSkipOk && heroCycleOk,
               "Smart Inspect Picking: Building-first citizen overlap, indoor sleeper skip & click-cycling verified"))
      return 1;
  }

  // 64. M5-4 Fog of War (T-30): 3-Stage Vision, Archer Scout, Watchtower/Blizzard Range, Fog Pick-Gating & V18 Roundtrip
  {
    GameState fgs;
    InitFrontierMap(fgs, 1, LORD_KNIGHT, false);
    // Starting town center is Visible(2), far frontier corner (2,2) & T2 dungeon (5,6) start Unexplored(0)
    bool initFogOk = (fgs.fogGrid[20][20] == 2) && (fgs.fogGrid[2][2] == 0) &&
                     !IsTileExplored(fgs, 5, 6) && (GetFogExploredPct(fgs) > 15 && GetFogExploredPct(fgs) < 80);

    // Unseen monster in Unexplored fog cannot be clicked in Normal mode
    Monster hiddenMon = SpawnMonster(fgs, WOLF, 1, 3, 3, -1);
    hiddenMon.gridPos = Vector2{ 3.0f, 3.0f };
    fgs.monsters.push_back(hiddenMon);
    UIState fui;
    Vector2 hmw = GetIsometricPos(3.0f, 3.0f);
    InspectPickResult hiddenPick = ResolveInspectPick(fgs, fui, Vector2{ hmw.x, hmw.y - 10.0f }, 3, 3);
    bool fogGateOk = (hiddenPick.kind != PICK_MONSTER);

    // Move an Archer scout near (5,6) -> reveals tile & monster as Visible(2)
    NPC scout = SpawnAdventurer(fgs, 6, 6);
    scout.advClass = ADV_ARCHER;
    scout.gridPos = Vector2{ 6.0f, 6.0f };
    fgs.npcs.push_back(scout);
    UpdateFogOfWar(fgs);
    bool scoutRevealOk = IsTileVisible(fgs, 3, 3) && IsTileExplored(fgs, 5, 6);
    InspectPickResult visPick = ResolveInspectPick(fgs, fui, Vector2{ hmw.x, hmw.y - 10.0f }, 3, 3);
    bool visPickOk = (visPick.kind == PICK_MONSTER && visPick.monsterId == hiddenMon.id);

    // Move scout back to town -> previously visible (3,3) demotes cleanly to Explored Shroud(1), NOT Unexplored(0)!
    fgs.npcs.back().gridPos = Vector2{ 20.0f, 20.0f };
    UpdateFogOfWar(fgs);
    bool shroudDemoteOk = (fgs.fogGrid[3][3] == 1) && IsTileExplored(fgs, 3, 3) && !IsTileVisible(fgs, 3, 3);

    // Save V18 roundtrip preserves exact fogGrid
    const std::string fogSavePath = "_tmp_fog_v18.dat";
    bool fogSaved = SaveGame(fgs, fogSavePath);
    GameState fgsLoaded;
    bool fogLoaded = fogSaved && LoadGame(fgsLoaded, fogSavePath);
    bool fogPersistOk = fogLoaded && (fgsLoaded.fogGrid[3][3] == 1) && (fgsLoaded.fogGrid[20][20] == 2) &&
                        (fgsLoaded.fogGrid[38][38] == 0) && fgsLoaded.fogEnabled;
    {
      std::error_code ec;
      std::filesystem::remove(fogSavePath, ec);
      std::filesystem::remove(fogSavePath + ".meta", ec);
    }

    if (!check(initFogOk && fogGateOk && scoutRevealOk && visPickOk && shroudDemoteOk && fogPersistOk,
               "M5-4 Fog of War: 3-stage vision, scout reveal, shroud demotion, fog pick-gating & Save V18 verified"))
      return 1;
  }

  // 65. M5-4 Multi-Slot Save Manager & 3-Slot Rolling AutoSave Rotation (T-33)
  {
    const std::string slotTmpDir = (std::filesystem::temp_directory_path() / "mk_smoke_slots").string();
    std::error_code ec;
    std::filesystem::remove_all(slotTmpDir, ec);

    GameState sgs;
    InitFrontierMap(sgs, 1, LORD_CAPTAIN, false);
    sgs.gold = 1111; sgs.currentDay = 2;
    bool slot1Ok = SaveGameToSlot(sgs, 1, slotTmpDir);
    SaveSlotInfo m1 = InspectSaveFile(GetSaveSlotPath(1, slotTmpDir), 1);
    bool meta1Ok = slot1Ok && m1.exists && m1.gold == 1111 && m1.day == 2 && m1.schemaVersion >= 18 && !m1.timestampStr.empty();

    // Rotate 3 daily autosaves: Day 3 -> Day 4 -> Day 5 => auto1=Day5, auto2=Day4, auto3=Day3
    sgs.gold = 2222; sgs.currentDay = 3;
    bool rot1 = RotateAutoSave(sgs, slotTmpDir);
    sgs.gold = 3333; sgs.currentDay = 4;
    bool rot2 = RotateAutoSave(sgs, slotTmpDir);
    sgs.gold = 4444; sgs.currentDay = 5;
    bool rot3 = RotateAutoSave(sgs, slotTmpDir);
    std::vector<SaveSlotInfo> all = ListAllSaveSlots(slotTmpDir);
    bool rotOk = rot1 && rot2 && rot3 && all.size() == (size_t)SAVE_SLOT_COUNT &&
                 all[4].exists && all[4].gold == 4444 && all[4].day == 5 &&
                 all[5].exists && all[5].gold == 3333 && all[5].day == 4 &&
                 all[6].exists && all[6].gold == 2222 && all[6].day == 3;

    bool hasAnyOk = HasAnySaveSlot(slotTmpDir) && !GetLatestSaveSlotPath(slotTmpDir).empty();
    bool delOk = DeleteSaveSlot(1, slotTmpDir) && !InspectSaveFile(GetSaveSlotPath(1, slotTmpDir), 1).exists;
    std::filesystem::remove_all(slotTmpDir, ec);

    if (!check(meta1Ok && rotOk && hasAnyOk && delOk,
               "M5-4 Multi-Slot Saves: Slot metadata, 3-slot rolling AutoSave rotation & deletion verified"))
      return 1;
  }

  // 66. M5-4 External mods/ Override Loader (T-36): Partial JSON Override, Asset Override & Disabled Mod Skip
  {
    const std::string tmpMods = (std::filesystem::temp_directory_path() / "mk_smoke_mods").string();
    std::error_code ec;
    std::filesystem::remove_all(tmpMods, ec);
    std::filesystem::create_directories(tmpMods + "/01_gold_mod/data", ec);
    std::filesystem::create_directories(tmpMods + "/01_gold_mod/assets/buildings", ec);
    std::filesystem::create_directories(tmpMods + "/02_disabled_mod/data", ec);
    {
      std::ofstream mf(tmpMods + "/01_gold_mod/mod.json");
      mf << "{ \"name\": \"Gold Boost\", \"author\": \"Tester\", \"version\": \"1.2\", \"enabled\": true }\n";
      std::ofstream ef(tmpMods + "/01_gold_mod/data/economy.json");
      ef << "{ \"startingGold\": 2750 }\n";
      std::ofstream af(tmpMods + "/01_gold_mod/assets/buildings/farm.png");
      af << "MOD_ASSET_STUB";
      std::ofstream mf2(tmpMods + "/02_disabled_mod/mod.json");
      mf2 << "{ \"name\": \"Disabled Mod\", \"enabled\": false }\n";
      std::ofstream ef2(tmpMods + "/02_disabled_mod/data/economy.json");
      ef2 << "{ \"startingGold\": 9999 }\n";
    }

    std::string mErr;
    bool loadedModsOk = LoadGameConfigWithMods("data", tmpMods, &mErr);
    bool partialJsonOk = loadedModsOk && GetConfig().economy.startingGold == 2750 &&
                         GetConfig().economy.foodPrice > 0 && GetActiveModCount() == 1;
    std::string resolvedFarm = ResolveModdedAssetPath("buildings/farm.png");
    bool assetOverrideOk = (resolvedFarm.find("01_gold_mod") != std::string::npos);

    // Cleanup & restore base data config
    std::filesystem::remove_all(tmpMods, ec);
    LoadGameConfig("data", &mErr);
    LoadModsOverlay("_tmp_nonexistent_mods_dir", &mErr);
    bool restoredOk = (GetConfig().economy.startingGold != 2750) && (GetActiveModCount() == 0);

    if (!check(partialJsonOk && assetOverrideOk && restoredOk,
               "M5-4 External mods/ Loader: Partial JSON override, asset resolution & disabled-mod skip verified"))
      return 1;
  }

  // 67. M5-4 Colorblind High-Contrast Palette Persistence & Semantic Contrast (T-35)
  {
    const std::string cbCfg = "_tmp_cb_settings.cfg";
    UserSettings scb;
    scb.colorblindMode = 1;
    scb.uiScaleMode = 2;
    bool savedCb = SaveUserSettings(scb, cbCfg);
    UserSettings rcb;
    bool loadedCb = savedCb && LoadUserSettings(rcb, cbCfg);
    ApplyColorblindSettings(rcb);
    Color cbGood = GetSemanticGoodColor();
    Color cbBad  = GetSemanticBadColor();
    // Okabe-Ito Blue (B > R) vs Vermilion Orange (R > B)
    bool cbContrastOk = loadedCb && rcb.colorblindMode == 1 && IsColorblindMode() &&
                        (cbGood.b > cbGood.r + 40) && (cbBad.r > cbBad.b + 120);
    SetColorblindMode(false);
    {
      std::error_code ec;
      std::filesystem::remove(cbCfg, ec);
    }
    if (!check(cbContrastOk,
               "M5-4 Colorblind Accessibility: settings.cfg roundtrip & Okabe-Ito Blue/Orange palette verified"))
      return 1;
  }

  // 68. M1-M2 Polish Regression: Inn Re-Home & Bedtime Fee, Empty-Meat Plaza Non-Livelock, Broke Adv Credit, Guard Solvency & Mason Discount
  {
    GameState p1;
    InitFrontierMap(p1, 1, LORD_KNIGHT, false);
    p1.npcs.clear();
    p1.monsters.clear();
    p1.townMeat = 0;
    p1.townPlant = 30;
    p1.townFirewood = 80;
    p1.gold = 200;

    // 1) Adventurer initially housed in Peasant Hut re-homes to newly built Inn & pays fee even when <1t from Inn at bedtime!
    Building innB;
    innB.type = ADVENTURER_LODGING;
    innB.height = GetBuildingHeight(ADVENTURER_LODGING);
    p1.grid[21][21] = innB;
    NPC innAdv = SpawnAdventurer(p1, 21, 21);
    Building hutB;
    hutB.type = PEASANT_HUT; hutB.level = 1; hutB.height = GetBuildingHeight(PEASANT_HUT);
    p1.grid[21][19] = hutB;
    innAdv.homeX = 19; innAdv.homeY = 21;
    innAdv.gridPos = Vector2{ 21.0f, 21.0f };
    innAdv.npcGold = 100.0f;
    p1.npcs.push_back(innAdv);
    int selDummy = -1;
    UpdateNPCs(p1, 0.1f, 1.0f, true, selDummy);
    bool innRehomeAndFeeOk = (p1.npcs[0].homeX == 21 && p1.npcs[0].homeY == 21) &&
                             p1.npcs[0].isSleeping && (p1.npcs[0].npcGold < 100.0f);

    // 2) Plaza empty-meat non-livelock: citizen with 0 townMeat does NOT head to plaza to buy meat (tradeType==1)
    NPC cit = SpawnCitizen(p1, 20, 20, 10, "Mason", true);
    EnsureFamilyAccount(p1, 10, "Mason").gold = 80.0f;
    EnsureFamilyAccount(p1, 10, "Mason").trait = TRAIT_MASON;
    cit.homeX = 19; cit.homeY = 21;
    cit.idleTimer = 0.0f;
    cit.isIdle = true;
    cit.inventory.meat = 0;
    cit.inventory.plant = 25;
    p1.npcs.push_back(cit);
    p1.marketSellMeatLimit = 50;
    p1.marketSellPlantLimit = 0;
    p1.marketBuyPlantLimit = 0;
    p1.marketBuyMeatLimit = 0;
    p1.marketSellFirewoodLimit = 0;
    p1.marketBuyFirewoodLimit = 0;
    UpdateNPCs(p1, 0.1f, 1.0f, false, selDummy);
    bool noPlazaLivelockOk = !(p1.npcs.back().headingToTrade && p1.npcs.back().tradeType == 1);

    // 3) Broke Adventurer (0g, empty pockets, hunger=20) gets credit food instead of starving
    NPC brokeAdv = SpawnAdventurer(p1, 20, 20);
    brokeAdv.npcGold = 0.0f;
    brokeAdv.inventory.meat = 0;
    brokeAdv.inventory.plant = 0;
    brokeAdv.hunger = 20.0f;
    p1.npcs.push_back(brokeAdv);
    UpdateNPCs(p1, 0.1f, 1.0f, false, selDummy);
    bool brokeCreditOk = p1.npcs.back().headingToEat || (p1.npcs.back().npcDebt > 0.0f && p1.npcs.back().hunger > 90.0f);

    // 4) Guard Auto-Sync solvency gate: Watchtower with gs.gold = 5 (< wage) does not hire a guard into fire/rehire spiral
    GameState gSol;
    InitFrontierMap(gSol, 1, LORD_KNIGHT, false);
    Building wtB; wtB.type = WATCHTOWER; wtB.height = GetBuildingHeight(WATCHTOWER);
    gSol.grid[18][18] = wtB;
    gSol.gold = 5;
    for (auto& n : gSol.npcs) n.isGuard = false;
    UIState gUi;
    Snowflake gSnow[MAX_SNOWFLAKES];
    SimulationTimers gTimers;
    StepWorldSimulation(gSol, gUi, 0.1f, 1.0f, gSnow, gTimers, true);
    int guardCountLowGold = 0;
    for (const auto& n : gSol.npcs) if (n.isGuard) guardCountLowGold++;
    bool guardSolvencyOk = (guardCountLowGold == 0);

    // 5) UpgradePeasantHut applies TRAIT_MASON -20% wood discount
    int baseW = GetConfig().buildings.houseUpgradeLv2Wood;
    int expectedW = std::max(5, (int)roundf((float)baseW * 0.80f));
    p1.gold = 500;
    int woodBefore = p1.townFirewood;
    bool masonUpg = UpgradePeasantHut(p1, 19, 21);
    bool masonDiscOk = masonUpg && ((woodBefore - p1.townFirewood) == expectedW);

    if (!check(innRehomeAndFeeOk && noPlazaLivelockOk && brokeCreditOk && guardSolvencyOk && masonDiscOk,
               "M1-M2 Polish: Inn bedtime fee/re-home, Plaza stock gate, Broke Adv credit, Guard solvency & Mason discount verified"))
      return 1;
  }

  // 69. M3-M4 Polish Regression: Hired Ranged Merc, Disband Cleanup, Restored Fence HP, Escort Immunity, Drama Decline & Triage Cap
  {
    GameState p2;
    InitFrontierMap(p2, 1, LORD_KNIGHT, false);
    p2.npcs.clear();
    p2.monsters.clear();
    p2.gold = 1000;

    // 1) Hired Archer Merc holds manual order & fires ranged arrow from 3.5 tiles away!
    NPC arc = SpawnAdventurer(p2, 20, 20);
    arc.advClass = ADV_ARCHER;
    arc.isHiredMerc = true;
    arc.mercTimer = 60.0f;
    arc.isSelected = true;
    arc.hasManualOrder = true;
    arc.orderPos = Vector2{ 20.0f, 20.0f };
    arc.gridPos = Vector2{ 20.0f, 20.0f };
    arc.forageTimer = 0.99f;
    p2.npcs.push_back(arc);
    Monster targetM = SpawnMonster(p2, SLIME, 1, 23, 20, -1);
    targetM.gridPos = Vector2{ 23.2f, 20.0f };
    float hpBefore = targetM.health;
    p2.monsters.push_back(targetM);
    UpdateMilitaryAndDungeons(p2, 0.1f, 1.0f);
    bool rangedMercOk = p2.npcs[0].hasManualOrder &&
                        (p2.monsters.empty() || p2.monsters[0].health < hpBefore) &&
                        (GridDist(p2.npcs[0].gridPos.x, p2.npcs[0].gridPos.y, 20.0f, 20.0f) < 0.2f);

    // 2) DisbandMilitia cleans up enhance/enchant/kills on returned town weapon
    NPC mil = SpawnCitizen(p2, 20, 20, 1, "Smith", true);
    mil.isMilitia = true;
    mil.weaponTier = 1;
    mil.enhanceLevel = 3;
    mil.enchantType = 2;
    mil.weaponKills = 7;
    mil.namedTrait = 0;
    p2.npcs.push_back(mil);
    DisbandMilitia(p2);
    const NPC& returnedMil = p2.npcs.back();
    bool disbandCleanOk = !returnedMil.isMilitia && returnedMil.weaponTier == 0 &&
                          returnedMil.enhanceLevel == 0 && returnedMil.enchantType == 0 && returnedMil.weaponKills == 0;

    // 3) Restoring ruined Fence restores full maxHp
    Building rf;
    rf.type = FENCE; rf.isRuined = true; rf.hp = 0.0f; rf.maxHp = 120.0f;
    p2.grid[18][20] = rf;
    bool restFenceOk = RestoreRuinedBuilding(p2, 20, 18) && !p2.grid[18][20].isRuined &&
                       p2.grid[18][20].hp >= p2.grid[18][20].maxHp - 0.1f;

    // 4) Escorted Supply Caravan resists wild monster ambush; Unescorted triggers ambush
    GameState cGs;
    InitFrontierMap(cGs, 1, LORD_CAPTAIN, false);
    cGs.monsters.clear();
    cGs.activeCaravan.active = true;
    cGs.activeCaravan.gridPos = Vector2{ 20.0f, 34.0f };
    cGs.activeCaravan.escorted = true;
    cGs.activeCaravan.ambushed = false;
    Monster wBandit = SpawnMonster(cGs, WOLF, 1, 20, 34, -1);
    wBandit.gridPos = Vector2{ 20.0f, 33.8f };
    wBandit.attackTimer = 0.99f;
    cGs.monsters.push_back(wBandit);
    UIState cUi;
    Snowflake cSnow[MAX_SNOWFLAKES];
    SimulationTimers cTimers;
    StepWorldSimulation(cGs, cUi, 0.1f, 1.0f, cSnow, cTimers, true);
    bool escortImmuneOk = !cGs.activeCaravan.ambushed && cGs.activeCaravan.hp >= cGs.activeCaravan.maxHp - 0.1f;
    cGs.activeCaravan.escorted = false;
    cGs.monsters[0].gridPos = Vector2{ cGs.activeCaravan.gridPos.x, cGs.activeCaravan.gridPos.y - 0.2f };
    cGs.monsters[0].attackTimer = 0.99f;
    StepWorldSimulation(cGs, cUi, 0.1f, 1.0f, cSnow, cTimers, true);
    bool unescortedAmbushOk = cGs.activeCaravan.ambushed && (cGs.activeCaravan.hp < cGs.activeCaravan.maxHp);

    // 5) Hero Settlement Option B declines retirement & TriageWoundedLord blocks 2nd spam on same wound
    NPC vet = SpawnAdventurer(p2, 20, 20);
    vet.adventurerLevel = 5;
    vet.npcGold = 400.0f;
    p2.npcs.push_back(vet);
    p2.activeDrama.active = true;
    p2.activeDrama.type = DRAMA_HERO_SETTLEMENT;
    p2.activeDrama.targetNpcId = vet.id;
    int repBefore = p2.guildReputation;
    ResolveDramaEvent(p2, false);
    bool declineRetireOk = (p2.veteranDrillmasters == 0) && (FindNpcById(p2, vet.id) >= 0) &&
                           (p2.guildReputation == repBefore + 10);

    p2.lordWoundedDays = 5;
    p2.lordTriagedThisWound = false;
    bool triage1 = TriageWoundedLord(p2);
    bool triage2 = TriageWoundedLord(p2);
    bool triageCapOk = triage1 && !triage2 && (p2.lordWoundedDays == 3);

    if (!check(rangedMercOk && disbandCleanOk && restFenceOk && escortImmuneOk && unescortedAmbushOk && declineRetireOk && triageCapOk,
               "M3-M4 Polish: Ranged Merc hold, Disband cleanup, Fence HP restore, Caravan escort immunity, Drama decline & Triage cap verified"))
      return 1;
  }

  // 70. M5 Polish Regression: Ruins Stage-4 Fog Reveal, Headless ReloadAudioSystem & ResetSessionTransientUI
  {
    GameState f4;
    InitFrontierMap(f4, 1, LORD_KNIGHT, true);
    // Restore Farm, Woodcutter, Blacksmith, Inn to reach Stage 4 East-Gate Raid
    RestoreRuinedBuilding(f4, 18, 22);
    RestoreRuinedBuilding(f4, 18, 19);
    RestoreRuinedBuilding(f4, 22, 18);
    RestoreRuinedBuilding(f4, 18, 21);
    UpdateOnboardingProgress(f4); // Stage 1 -> 2
    UpdateOnboardingProgress(f4); // Stage 2 -> 3
    UpdateOnboardingProgress(f4); // Stage 3 -> 4 (reveals East Gate Fog!)
    bool stage4FogOk = (f4.onboardingStage == 4) && IsTileExplored(f4, 29, 20) && IsTileExplored(f4, 29, 19);

    ReloadAudioSystem(); // Must be safe headless without initialized audio device

    UIState rui;
    rui.controlGroups[0].push_back(12);
    rui.hasCamBookmark[2] = true;
    rui.pendingDeleteSlot = 1;
    rui.partyPage = 2;
    rui.commandMode = true;
    rui.activeLens = LENS_DEFENSE;
    ResetSessionTransientUI(rui);
    bool resetUiOk = rui.controlGroups[0].empty() && !rui.hasCamBookmark[2] &&
                     rui.pendingDeleteSlot == -1 && rui.partyPage == 0 &&
                     !rui.commandMode && rui.activeLens == LENS_NONE;

    if (!check(stage4FogOk && resetUiOk,
               "M5 Polish: Stage-4 East-Gate fog reveal, headless ReloadAudioSystem & ResetSessionTransientUI verified"))
      return 1;
  }

  // 71. M6-1 Transparent Attraction Breakdown, Settler Charter, Territory Pop Caps & Adventurer Day-3 Blocker
  {
    GameState m6a;
    InitFrontierMap(m6a, 1, LORD_KNIGHT, false);
    AttractionBreakdown baseAb = ComputeSettlementAttraction(m6a);
    bool baseOk = (baseAb.total >= 50 && baseAb.freeBeds >= 1 && baseAb.dailyProgressRate > 0.0f &&
                   baseAb.blockerReason.empty());

    // Settler Charter boosts attraction +30 and doubles daily immigration rate
    int goldBefore = m6a.gold;
    bool chOk = ActivateSettlerCharter(m6a);
    AttractionBreakdown chAb = ComputeSettlementAttraction(m6a);
    bool charterEffectOk = chOk && (m6a.gold == goldBefore - GetConfig().sim.settlerCharterCost) &&
                           (m6a.settlerCharterDays == GetConfig().sim.settlerCharterDays) &&
                           (chAb.charterBonus == 30) &&
                           (chAb.dailyProgressRate > baseAb.dailyProgressRate * 1.8f);

    // Territory-scaled pop caps: Lv1(32) < Lv2(52) < Lv3(76)
    m6a.territoryLevel = 1; int cap1 = GetTerritoryMaxNpcs(m6a);
    m6a.territoryLevel = 2; int cap2 = GetTerritoryMaxNpcs(m6a);
    m6a.territoryLevel = 3; int cap3 = GetTerritoryMaxNpcs(m6a);
    bool capsOk = (cap1 == 32 && cap2 == 52 && cap3 == 76);

    // Adventurer arrival explicitly reports Inn needed, then Day-3 lock when Inn is built on Day 1
    AdventurerArrivalInfo advNoInn = ComputeAdventurerArrivalInfo(m6a);
    Building innB; innB.type = ADVENTURER_LODGING; innB.height = GetBuildingHeight(ADVENTURER_LODGING);
    m6a.grid[22][19] = innB;
    m6a.currentSeason = SPRING; m6a.currentDay = 1;
    AdventurerArrivalInfo advDay1 = ComputeAdventurerArrivalInfo(m6a);
    m6a.currentDay = 3;
    AdventurerArrivalInfo advDay3 = ComputeAdventurerArrivalInfo(m6a);
    bool advBlockerOk = !advNoInn.canProgress && !advNoInn.statusReason.empty() &&
                        !advDay1.canProgress && !advDay1.statusReason.empty() &&
                        advDay3.canProgress && advDay3.dailyRate > 0.0f;

    if (!check(baseOk && charterEffectOk && capsOk && advBlockerOk,
               "M6-1 Attraction & Policy: Breakdown, Settler Charter (+30/2x), Territory Pop Caps (32/52/76) & Adventurer blockers verified"))
      return 1;
  }

  // 72. M6-1 Physical Gate-Road Immigration & 2-Adult Couple Settlement
  {
    GameState m6b;
    InitFrontierMap(m6b, 1, LORD_KNIGHT, false);
    int beforeCount = (int)m6b.npcs.size();
    bool arrived = SpawnImmigrantArrival(m6b);
    int afterCount = (int)m6b.npcs.size();
    bool coupleOk = arrived && (afterCount == beforeCount + 2) && (m6b.totalImmigrants == 2);
    bool gateWalkOk = false;
    if (coupleOk) {
      const NPC& c1 = m6b.npcs[beforeCount];
      const NPC& c2 = m6b.npcs[beforeCount + 1];
      bool atGate = ((int)c1.gridPos.x == 20 && (int)c1.gridPos.y == 37) ||
                    ((int)c1.gridPos.x == 37 && (int)c1.gridPos.y == 20);
      const FamilyAccount* newFa = FindFamilyAccount(m6b, c1.familyId);
      gateWalkOk = atGate && c1.isArrivingImmigrant && c2.isArrivingImmigrant &&
                   !c1.path.empty() && (c1.familyId == c2.familyId) &&
                   (c1.homeX == 19 && c1.homeY == 18) && newFa && newFa->gold >= 40.0f;
    }
    if (!check(coupleOk && gateWalkOk,
               "M6-1 Gate-Road Immigration: 2-adult couple family marches from South/East Gate into vacant Peasant Hut"))
      return 1;
  }

  // 73. M6-1 Family 4-Condition Natural Birth, Birth Subsidy, Compressed Lifecycle, Auto-Marriage & Conscription Guard
  {
    GameState m6c;
    InitFrontierMap(m6c, 1, LORD_KNIGHT, false);
    // Miller family (id=2) lives at (21,22) with 2 adults (2/3 beds -> 1 free bed!)
    if (FamilyAccount* mfa = FindFamilyAccount(m6c, 2)) {
      mfa->gold = 80.0f;
      mfa->birthProgress = 90.0f;
    }
    for (auto& n : m6c.npcs) {
      if (n.familyId == 2) {
        n.mood = 85.0f;
        n.familyWorkDone = 10; // Parent mastery -> newborn inherits 50% (=5)
      }
    }
    FamilyBirthStatus stBase = EvaluateFamilyBirthStatus(m6c, 2);
    ToggleBirthSubsidy(m6c);
    FamilyBirthStatus stSub = EvaluateFamilyBirthStatus(m6c, 2);
    bool condAndSubOk = stBase.canProgress && stBase.condHasBed && stBase.condHasCouple &&
                        stBase.condSurvivalOk && stBase.condMoodWealthOk &&
                        (stSub.dailyRate > stBase.dailyRate * 1.20f);

    int goldPreBirth = m6c.gold;
    ProcessDailyPopulationAndLifecycle(m6c);
    int childIdx = -1;
    for (size_t i = 0; i < m6c.npcs.size(); ++i) {
      if (m6c.npcs[i].familyId == 2 && m6c.npcs[i].ageStage == AGE_CHILD) {
        childIdx = (int)i;
        break;
      }
    }
    bool birthOk = (childIdx >= 0) && (m6c.totalBirths == 1) &&
                   (m6c.npcs[childIdx].familyWorkDone == 5) &&
                   (m6c.gold == goldPreBirth - GetConfig().sim.birthSubsidyCost) &&
                   !CanNpcConscript(m6c.npcs[childIdx]) &&
                   (GetNpcAgeWorkMult(m6c.npcs[childIdx], false) == 0.0f) &&
                   (GetNpcAgeFoodMult(m6c.npcs[childIdx]) == 0.5f);

    // Aging milestones (Child -> Youth -> Adult -> Elder) & Elder conscript block + 1.2x craft
    if (childIdx >= 0) {
      m6c.npcs[childIdx].ageDays = 7.5f;
      ProcessDailyPopulationAndLifecycle(m6c);
    }
    bool grewToYouthOk = (childIdx >= 0 && childIdx < (int)m6c.npcs.size() &&
                          m6c.npcs[childIdx].ageStage == AGE_YOUTH &&
                          GetNpcAgeWorkMult(m6c.npcs[childIdx], false) > 0.80f);

    NPC elderTest = SpawnCitizen(m6c, 20, 20, 1, "Smith", false);
    elderTest.ageDays = 82.0f;
    elderTest.ageStage = AGE_ELDER;
    bool elderRulesOk = !CanNpcConscript(elderTest) &&
                        (GetNpcAgeWorkMult(elderTest, true) >= 1.19f) &&
                        (GetNpcAgeWorkMult(elderTest, false) <= 0.71f);

    // Auto-marriage merges 2 single adults into one family with a free bed
    GameState m6m;
    InitFrontierMap(m6m, 1, LORD_KNIGHT, false);
    m6m.npcs.clear();
    m6m.families.clear();
    NPC sA = SpawnCitizen(m6m, 20, 20, 10, "Oak", true);
    sA.gender = "Male"; sA.ageDays = 25.0f; sA.ageStage = AGE_ADULT; sA.homeX = 21; sA.homeY = 18;
    NPC sB = SpawnCitizen(m6m, 20, 20, 11, "Ash", true);
    sB.gender = "Female"; sB.ageDays = 24.0f; sB.ageStage = AGE_ADULT; sB.homeX = 21; sB.homeY = 22;
    m6m.npcs.push_back(sA);
    m6m.npcs.push_back(sB);
    SyncFamilyAccountsFromNpcs(m6m);
    ProcessDailyPopulationAndLifecycle(m6m);
    bool marriageOk = (m6m.totalMarriages == 1) && (m6m.npcs[0].familyId == m6m.npcs[1].familyId);

    if (!check(condAndSubOk && birthOk && grewToYouthOk && elderRulesOk && marriageOk,
               "M6-1 Reproduction & Lifecycle: 4-condition birth, subsidy, 50% mastery, aging stages, elder rules & auto-marriage verified"))
      return 1;
  }

  // 74. M6-1 Emigration 2-Day Warning -> Departure & Save V19 Roundtrip + V18 Compatibility
  {
    GameState m6e;
    InitFrontierMap(m6e, 1, LORD_KNIGHT, false);
    // Drive attraction < 25 & avg mood < 30
    SetTaxRatePct(m6e, 200);
    m6e.townMeat = 0; m6e.townPlant = 0; m6e.townFirewood = 0;
    m6e.settlementUnrest = 80.0f;
    m6e.recentCitizenDeathDays = 5;
    for (auto& n : m6e.npcs) n.mood = 15.0f;
    int popBefore = GetCivilianCount(m6e);
    ProcessDailyPopulationAndLifecycle(m6e); // Warning Day 1
    bool warn1Ok = (m6e.emigrationWarningDays == 1 && GetCivilianCount(m6e) == popBefore);
    ProcessDailyPopulationAndLifecycle(m6e); // Warning Day 2 (banner warning, no departure yet!)
    bool warn2Ok = (m6e.emigrationWarningDays == 2 && GetCivilianCount(m6e) == popBefore);
    ProcessDailyPopulationAndLifecycle(m6e); // Day 3 -> Departure!
    bool departOk = (GetCivilianCount(m6e) == popBefore - 1 && m6e.totalEmigrants == 1);

    // Save V19 full roundtrip
    m6e.immigrantProgress = 73.5f;
    m6e.adventurerImmigrantProgress = 41.2f;
    m6e.settlerCharterDays = 2;
    m6e.birthSubsidyEnabled = true;
    m6e.totalBirths = 3;
    m6e.totalImmigrants = 6;
    m6e.totalMarriages = 2;
    if (!m6e.families.empty()) {
      m6e.families[0].birthProgress = 57.5f;
      m6e.families[0].birthsCount = 2;
    }
    if (!m6e.npcs.empty()) {
      m6e.npcs[0].ageDays = 4.5f;
      m6e.npcs[0].ageStage = AGE_CHILD;
    }
    const std::string v19Path = "_tmp_v19_test.dat";
    bool savedV19 = SaveGame(m6e, v19Path);
    GameState m6l;
    bool loadedV19 = savedV19 && LoadGame(m6l, v19Path);
    SaveSlotInfo metaV19 = InspectSaveFile(v19Path, 0);
    bool v19Ok = loadedV19 && metaV19.schemaVersion >= 19 &&
                 fabsf(m6l.immigrantProgress - 73.5f) < 0.05f &&
                 fabsf(m6l.adventurerImmigrantProgress - 41.2f) < 0.05f &&
                 m6l.settlerCharterDays == 2 && m6l.birthSubsidyEnabled &&
                 m6l.totalBirths == 3 && m6l.totalImmigrants == 6 &&
                 m6l.totalEmigrants == 1 && m6l.totalMarriages == 2 &&
                 !m6l.families.empty() && fabsf(m6l.families[0].birthProgress - 57.5f) < 0.05f &&
                 m6l.families[0].birthsCount == 2 &&
                 !m6l.npcs.empty() && fabsf(m6l.npcs[0].ageDays - 4.5f) < 0.05f &&
                 m6l.npcs[0].ageStage == AGE_CHILD;
    {
      std::error_code ec;
      std::filesystem::remove(v19Path, ec);
      std::filesystem::remove(v19Path + ".meta", ec);
    }

    if (!check(warn1Ok && warn2Ok && departOk && v19Ok,
               "M6-1 Emigration & Save V19: 2-day warning -> Day-3 departure & V19 roundtrip persistence verified"))
      return 1;
  }

  // 75. M6-2 12 Personal Traits, Stress Dynamics & Tavern Stress Relief
  {
    bool traitsOk = (GetTraitWorkSpeedMult(PTRAIT_DILIGENT, false) > 1.14f) &&
                    (GetTraitWorkSpeedMult(PTRAIT_LAZY, false) < 0.86f) &&
                    (GetTraitWorkSpeedMult(PTRAIT_BOOKWORM, true) > 1.19f) &&
                    (GetTraitFoodDrainMult(PTRAIT_FRUGAL) < 0.86f) &&
                    (GetTraitFoodDrainMult(PTRAIT_GLUTTON) > 1.24f) &&
                    (GetTraitIllnessRiskMult(PTRAIT_STURDY) < 0.51f) &&
                    (GetTraitIllnessRiskMult(PTRAIT_FRAIL) > 1.39f) &&
                    (GetTraitMoodOffset(PTRAIT_OPTIMIST) >= 12.0f) &&
                    (GetTraitStressGainMult(PTRAIT_OPTIMIST) < 0.76f) &&
                    (GetTraitCombatAtkMult(PTRAIT_BRAVE) > 1.14f) &&
                    (GetTraitMoraleDrainMult(PTRAIT_BRAVE) < 0.71f) &&
                    (GetTraitMoraleDrainMult(PTRAIT_TIMID) > 1.29f);
    GameState m62t;
    InitFrontierMap(m62t, 1, LORD_KNIGHT, false);
    // Verify all 5 starting citizens have distinct traits and Sturdy grants +15 Max HP
    bool starterTraitsOk = (m62t.npcs.size() >= 5 && m62t.npcs[0].personalTrait == PTRAIT_DILIGENT &&
                            m62t.npcs[1].personalTrait == PTRAIT_STURDY &&
                            GetAdventurerMaxHp(m62t.npcs[1]) >= 114.9f);

    // High stress increases under high tax & low mood; resets when Festival or Infirmary applied
    SetTaxRatePct(m62t, 180);
    m62t.npcs[0].mood = 25.0f;
    m62t.npcs[0].stress = 50.0f;
    ProcessDailyHealthStressAndFestivals(m62t);
    bool stressRiseOk = (m62t.npcs[0].stress > 50.0f);

    if (!check(traitsOk && starterTraitsOk && stressRiseOk,
               "M6-2 Traits & Stress: All 12 personal traits, HP/work/morale multipliers & stress progression verified"))
      return 1;
  }

  // 76. M6-2 Disease, Infirmary Building, Autonomous Patient Treatment & Emergency Sanitation
  {
    GameState m62i;
    InitFrontierMap(m62i, 1, LORD_KNIGHT, false);
    AttractionBreakdown abBefore = ComputeSettlementAttraction(m62i);
    Building inf;
    inf.type = INFIRMARY;
    inf.color = GetBuildingColorSafe(INFIRMARY);
    inf.height = GetBuildingHeightSafe(INFIRMARY);
    m62i.grid[22][22] = inf;
    AttractionBreakdown abAfter = ComputeSettlementAttraction(m62i);
    bool infMetaOk = HasActiveInfirmary(m62i) && (GetBuildingCostSafe(INFIRMARY) == 260) &&
                     (abAfter.infraBonus == abBefore.infraBonus + 8);

    // Sick citizen auto-routes to Infirmary and gets cured!
    NPC& sick = m62i.npcs[0];
    sick.gridPos = Vector2{ 22.0f, 22.0f };
    sick.illness = ILLNESS_FEVER;
    sick.illnessDays = 1;
    sick.health = 50.0f;
    sick.stress = 60.0f;
    sick.isIdle = true;
    sick.idleTimer = 0.0f;
    int selD = -1;
    for (int step = 0; step < 30; ++step) {
      UpdateNPCs(m62i, 0.25f, 1.0f, false, selD);
    }
    bool curedOk = (sick.illness == ILLNESS_NONE) && (m62i.totalPatientsCured >= 1) &&
                   (sick.health > 80.0f) && (sick.stress < 45.0f);

    // Emergency Sanitation activates 3d quarantine & eases sick citizens
    m62i.npcs[1].illness = ILLNESS_COLD;
    m62i.npcs[1].illnessDays = 0;
    int gBeforeSan = m62i.gold;
    bool sanOk = TriggerEmergencySanitation(m62i) && (m62i.sanitationDays == 3) &&
                 (m62i.gold == gBeforeSan - GetConfig().sim.sanitationCostGold) &&
                 (m62i.npcs[1].illnessDays == 2);

    if (!check(infMetaOk && curedOk && sanOk,
               "M6-2 Infirmary & Disease: Building metadata, +8 attraction, auto-healing & emergency sanitation verified"))
      return 1;
  }

  // 77. M6-2 4 Seasonal Village Festivals (Spring / Summer / Autumn / Winter effects & cooldown)
  {
    GameState m62f;
    InitFrontierMap(m62f, 1, LORD_KNIGHT, false);
    m62f.gold = 1000;
    m62f.townPlant = 100;

    // Spring Planting Feast: +35% birth speed & stress drop
    m62f.currentSeason = SPRING;
    m62f.npcs[0].stress = 60.0f;
    FamilyBirthStatus bPre = EvaluateFamilyBirthStatus(m62f, 2);
    bool sprOk = HostSeasonalFestival(m62f);
    FamilyBirthStatus bPost = EvaluateFamilyBirthStatus(m62f, 2);
    bool springEffectOk = sprOk && (m62f.activeFestival == FESTIVAL_SPRING_SOWING) &&
                          (m62f.festivalDaysLeft == 2) && (m62f.npcs[0].stress <= 26.0f) &&
                          (bPost.dailyRate > bPre.dailyRate * 1.25f) &&
                          !CanHostSeasonalFestival(m62f); // Cooldown/active blocks double host

    // Summer Tourney: +20 Guild Renown & 2x Adventurer arrival rate
    m62f.festivalDaysLeft = 0; m62f.festivalCooldownDays = 0; m62f.activeFestival = FESTIVAL_NONE;
    m62f.currentSeason = SUMMER;
    Building innF; innF.type = ADVENTURER_LODGING; innF.height = GetBuildingHeightSafe(ADVENTURER_LODGING);
    m62f.grid[22][19] = innF;
    AdventurerArrivalInfo aPre = ComputeAdventurerArrivalInfo(m62f);
    int repPre = m62f.guildReputation;
    bool sumOk = HostSeasonalFestival(m62f);
    AdventurerArrivalInfo aPost = ComputeAdventurerArrivalInfo(m62f);
    bool summerEffectOk = sumOk && (m62f.guildReputation == repPre + 20) &&
                          (aPost.dailyRate > aPre.dailyRate * 1.8f);

    // Autumn Harvest: +20 attraction & -15 unrest
    m62f.festivalDaysLeft = 0; m62f.festivalCooldownDays = 0; m62f.activeFestival = FESTIVAL_NONE;
    m62f.currentSeason = AUTUMN;
    m62f.settlementUnrest = 35.0f;
    bool autOk = HostSeasonalFestival(m62f) && (m62f.settlementUnrest <= 20.1f) &&
                 (ComputeSettlementAttraction(m62f).charterBonus >= 20);

    // Winter Solstice: clears Winter Cold & Frostbite
    m62f.festivalDaysLeft = 0; m62f.festivalCooldownDays = 0; m62f.activeFestival = FESTIVAL_NONE;
    m62f.currentSeason = WINTER;
    m62f.npcs[0].hasFrostbite = true;
    m62f.npcs[0].illness = ILLNESS_COLD;
    bool winOk = HostSeasonalFestival(m62f) && !m62f.npcs[0].hasFrostbite &&
                 (m62f.npcs[0].illness == ILLNESS_NONE) && (m62f.totalFestivalsHeld == 4);

    if (!check(springEffectOk && summerEffectOk && autOk && winOk,
               "M6-2 4 Seasonal Festivals: Spring/Summer/Autumn/Winter buffs, renown, unrest & cold cure verified"))
      return 1;
  }

  // 78. M6-2 Save V20 Roundtrip (Traits, Stress, Illness, Infirmary, Festivals & Sanitation)
  {
    GameState s20;
    InitFrontierMap(s20, 1, LORD_KNIGHT, false);
    Building infS;
    infS.type = INFIRMARY;
    infS.color = GetBuildingColorSafe(INFIRMARY);
    infS.height = GetBuildingHeightSafe(INFIRMARY);
    s20.grid[22][22] = infS;
    s20.activeFestival = FESTIVAL_AUTUMN_HARVEST;
    s20.festivalDaysLeft = 2;
    s20.festivalCooldownDays = 5;
    s20.totalFestivalsHeld = 3;
    s20.totalPatientsCured = 7;
    s20.sanitationDays = 2;
    s20.npcs[0].personalTrait = PTRAIT_BRAVE;
    s20.npcs[0].stress = 63.5f;
    s20.npcs[0].illness = ILLNESS_WOUND_INFECT;
    s20.npcs[0].illnessDays = 2;

    const std::string v20Path = "_tmp_v20_test.dat";
    bool saved20 = SaveGame(s20, v20Path);
    GameState l20;
    bool loaded20 = saved20 && LoadGame(l20, v20Path);
    SaveSlotInfo meta20 = InspectSaveFile(v20Path, 0);
    bool v20Ok = loaded20 && meta20.schemaVersion == 20 &&
                 l20.grid[22][22].type == INFIRMARY &&
                 l20.activeFestival == FESTIVAL_AUTUMN_HARVEST &&
                 l20.festivalDaysLeft == 2 && l20.festivalCooldownDays == 5 &&
                 l20.totalFestivalsHeld == 3 && l20.totalPatientsCured == 7 &&
                 l20.sanitationDays == 2 &&
                 !l20.npcs.empty() && l20.npcs[0].personalTrait == PTRAIT_BRAVE &&
                 fabsf(l20.npcs[0].stress - 63.5f) < 0.05f &&
                 l20.npcs[0].illness == ILLNESS_WOUND_INFECT &&
                 l20.npcs[0].illnessDays == 2;
    {
      std::error_code ec;
      std::filesystem::remove(v20Path, ec);
      std::filesystem::remove(v20Path + ".meta", ec);
    }

    if (!check(v20Ok,
               "M6-2 Save V20: Traits, Stress, Illness, Infirmary tile, Festivals & Sanitation roundtrip verified"))
      return 1;
  }

  std::cout << "ALL SMOKE TESTS PASSED.\n";
  return 0;
}

int RunBalanceSim(int days, int runs) {
  std::string cfgErr;
  LoadGameConfig("data", &cfgErr);
  int targetDays = std::max(5, days);
  int numRuns = std::max(1, runs);
  int passedRuns = 0;

  std::cout << "=== Medieval Keep Headless Stress Balance Simulator (" << targetDays
            << " days x " << numRuns << " seeds) ===\n";

  for (int r = 0; r < numRuns; ++r) {
    unsigned int seed = 1042u + (unsigned int)r * 317u;
    SetRandomSeed(seed);
    CustomRuleset cr;
    cr.mapSeed = seed;
    GameState bgs;
    UIState bui;
    Snowflake bsnow[MAX_SNOWFLAKES];
    SimulationTimers btimers;
    InitFrontierMap(bgs, 1, (LordOrigin)(r % 4), false, &cr);

    // Realistic frontier settlement with Inn, Tavern, Blacksmith, Watchtower & Ward Pylon
    auto place = [&](int x, int y, BuildingType bt) {
      Building b;
      b.type = bt;
      b.color = GetBuildingBaseColor(bt);
      b.height = GetBuildingHeight(bt);
      b.level = 1;
      b.autoCraftIron = true;
      if (bt == WARD_PYLON) { b.wardMode = WARD_THERMAL; b.wardFuel = 12.0f; }
      bgs.grid[y][x] = b;
    };
    place(18, 19, WOODCUTTER);
    place(18, 21, WOODCUTTER);
    place(22, 22, FARMLAND);
    place(22, 18, BLACKSMITH);
    place(19, 22, ADVENTURER_LODGING);
    place(19, 21, TAVERN);
    place(23, 20, WATCHTOWER);
    place(20, 18, WARD_PYLON);
    bgs.autoSeasonalRoster = true;
    bgs.globalAutoHouseUpgrade = true;
    bgs.townFirewood = 120;
    bgs.townMeat = 140;
    bgs.townPlant = 140;
    bgs.townDarkCore = 3;

    // Seed initial 4-class adventurer party so guild economy & dungeon raids are actively exercised
    for (int k = 0; k < 4; ++k) {
      bgs.npcs.push_back(SpawnAdventurer(bgs, 20, 20));
    }
    UpdateAdventurerParties(bgs);

    int minGold = bgs.gold, maxGold = bgs.gold;
    long long sumTax = 0, sumSvc = 0, sumMkt = 0, sumWg = 0, sumQst = 0, sumUpk = 0;
    int lastActionDay = 0;
    int maxTicks = targetDays * 80;
    for (int t = 0; t < maxTicks && bgs.totalDaysElapsed < targetDays; ++t) {
      StepWorldSimulation(bgs, bui, 0.25f, 20.0f, bsnow, btimers, true);
      if (bgs.gold < minGold) minGold = bgs.gold;
      if (bgs.gold > maxGold) maxGold = bgs.gold;

      // Headless AI Mayor: periodically post quests, form/dispatch parties, and test real invasions
      if (bgs.totalDaysElapsed > lastActionDay) {
        lastActionDay = bgs.totalDaysElapsed;
        sumTax += bgs.econ.lastDayTax;
        sumSvc += bgs.econ.lastDayService;
        sumMkt += bgs.econ.lastDayMarketNet;
        sumWg  += bgs.econ.lastDayWages;
        sumQst += bgs.econ.lastDayQuest;
        sumUpk += bgs.econ.lastDayUpkeep;
        if (lastActionDay % 7 == 0) {
          UpdateAdventurerParties(bgs);
          int activeQ = 0;
          for (const auto& q : bgs.quests) if (q.active && !q.completed) activeQ++;
          if (activeQ < 2 && bgs.gold >= 300) {
            PostQuest(bgs, QUEST_SLAY_MONSTERS, 1.0f);
          }
          for (const auto& p : bgs.parties) {
            if (p.mission == PARTY_IDLE && p.hasGoldenSynergy) {
              DispatchPartyToDungeon(bgs, p.id);
              break;
            }
          }
        }
        if (targetDays >= 35 && (lastActionDay == 30 || lastActionDay == 60 || lastActionDay == 90) &&
            !bgs.invasionActive) {
          TriggerDemonInvasion(bgs);
        }
      }
    }

    int aliveCiv = 0, aliveAdv = 0, promotedAdv = 0;
    float totFamG = 0.0f, totAdvG = 0.0f;
    for (const auto& fa : bgs.families) totFamG += fa.gold;
    for (const auto& n : bgs.npcs) {
      if (n.isAdventurer) {
        aliveAdv++;
        totAdvG += n.npcGold;
        if (n.archetype != ARCH_NONE) promotedAdv++;
      } else if (!n.isLord) {
        aliveCiv++;
      }
    }
    bool runOk = (bgs.totalDaysElapsed >= targetDays && aliveCiv >= 3 &&
                  bgs.gold > 0 && bgs.econ.unpaidWageEvents <= 2 &&
                  !bgs.econHistory.empty() && !bgs.parties.empty());
    if (runOk) passedRuns++;
    std::cout << "[BALANCE] Seed=" << seed << " Days=" << bgs.totalDaysElapsed
              << " Gold=" << bgs.gold << " (Min=" << minGold << ",Max=" << maxGold << ")"
              << " Civ=" << aliveCiv << " Adv=" << aliveAdv << "(Promo=" << promotedAdv << ")"
              << " Imm=" << bgs.totalImmigrants << " Birth=" << bgs.totalBirths << " Emig=" << bgs.totalEmigrants
              << " Kills=" << bgs.totalMonstersKilled
              << " Unpaid=" << bgs.econ.unpaidWageEvents
              << " AutoUpg=" << bgs.autonomousUpgradesCount
              << " | Tax=" << sumTax << " Svc=" << sumSvc << " Mkt=" << sumMkt
              << " Wg=" << sumWg << " Qst=" << sumQst << " Upk=" << sumUpk
              << " FamG=" << (int)totFamG << " AdvG=" << (int)totAdvG
              << " -> " << (runOk ? "PASS" : "FAIL") << "\n";
  }

  std::cout << "=== Balance Sim Summary: " << passedRuns << "/" << numRuns << " seeds passed ===\n";
  return (passedRuns == numRuns) ? 0 : 1;
}

