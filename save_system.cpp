#include "save_system.h"
#include "config.h"
#include "constants.h"
#include "settlement_systems.h"
#include "utils.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

static float SafeFloat(float v, float fallback = 0.0f) {
  return std::isfinite(v) ? v : fallback;
}

static void WriteSaveMetaSidecar(const GameState& gs, const std::string& path) {
  const std::string metaPath = path + ".meta";
  const std::string tmpMeta = metaPath + ".tmp";
  std::ofstream out(tmpMeta, std::ios::trunc);
  if (!out.is_open()) return;
  std::time_t nowT = std::time(nullptr);
  char tbuf[32] = {};
  std::tm localTm{};
#if defined(_WIN32)
  localtime_s(&localTm, &nowT);
#else
  localtime_r(&nowT, &localTm);
#endif
  std::snprintf(tbuf, sizeof(tbuf), "%04d-%02d-%02d %02d:%02d",
                localTm.tm_year + 1900, localTm.tm_mon + 1, localTm.tm_mday,
                localTm.tm_hour, localTm.tm_min);
  out << "version=20\n";
  out << "year=" << gs.currentYear << "\n";
  out << "season=" << (int)gs.currentSeason << "\n";
  out << "day=" << gs.currentDay << "\n";
  out << "sector=" << gs.frontierSector << "\n";
  out << "biome=" << (int)gs.currentBiome << "\n";
  out << "gold=" << gs.gold << "\n";
  out << "pop=" << gs.npcs.size() << "\n";
  out << "explored=" << GetFogExploredPct(gs) << "\n";
  out << "origin=" << (int)gs.lordOrigin << "\n";
  out << "ironman=" << (gs.ruleset.ironman ? 1 : 0) << "\n";
  out << "epoch=" << (long long)nowT << "\n";
  out << "timestamp=" << tbuf << "\n";
  out.flush();
  bool ok = out.good();
  out.close();
  if (!ok) {
    std::error_code ec;
    std::filesystem::remove(tmpMeta, ec);
    return;
  }
  std::error_code ec;
  std::filesystem::rename(tmpMeta, metaPath, ec);
  if (ec) {
    std::error_code ec2;
    std::filesystem::copy_file(tmpMeta, metaPath, std::filesystem::copy_options::overwrite_existing, ec2);
    std::filesystem::remove(tmpMeta, ec);
  }
}

bool SaveGame(const GameState &gs, const std::string &path) {
  {
    std::error_code ecDir;
    std::filesystem::path p(path);
    if (p.has_parent_path()) {
      std::filesystem::create_directories(p.parent_path(), ecDir);
    }
  }
  const std::string tmpPath = path + ".tmp";
  std::ofstream out(tmpPath, std::ios::trunc);
  if (!out.is_open()) return false;

  out << "MEDIEVAL_KEEP_SAVE_V20\n";
    out << gs.gold << " " << gs.townMeat << " " << gs.townPlant << " " << gs.townFirewood << " "
        << gs.townSlimeball << " " << gs.townBone << " " << gs.townLeather << " " << gs.townDarkCore << " "
        << gs.townWeapons << " " << gs.townRareWeapons << " " << gs.townIronArmor << " " << gs.townRunicArmor << " "
        << gs.taxPolicy << " " << gs.questBountyLevel << " "
        << (gs.globalAutoHouseUpgrade ? 1 : 0) << " " << (gs.autoSeasonalRoster ? 1 : 0) << " "
        << gs.activeRosterPreset << " " << gs.autonomousUpgradesCount << " " << gs.autonomousBackyardsCount << " "
        << gs.dailyFarmlandRevenue << "\n";
    out << (int)gs.lordOrigin << " " << (gs.lordDeployed ? 1 : 0) << " " << gs.lordWoundedDays << " "
        << gs.lordSkillCooldown << " " << gs.lordSkillBuffTimer << " " << gs.lordActiveBuffOrigin << " "
        << gs.lordSavedHp << " " << gs.lordSavedWeaponDur << " " << gs.lordSavedArmorDur << " "
        << gs.nextHeirloomId << " " << gs.totalRepairsDone << " " << gs.totalHeirloomsAuctioned << "\n";
    out << gs.onboardingStage << " " << gs.currentYear << " " << gs.nextChronicleId << " "
        << gs.fallenHeroesCount << " " << (gs.bereavementPension ? 1 : 0) << " "
        << gs.pilgrimBoomDays << " " << gs.totalMonstersKilled << " "
        << (gs.winterSurvivedRecorded ? 1 : 0) << "\n";
    out << gs.marketBuyMeatLimit << " " << gs.marketSellMeatLimit << " "
        << gs.marketBuyPlantLimit << " " << gs.marketSellPlantLimit << " "
        << gs.marketBuySlimeballLimit << " " << gs.marketBuyBoneLimit << " " << gs.marketBuyLeatherLimit << " "
        << gs.marketBuyFirewoodLimit << " " << gs.marketSellFirewoodLimit << " " << gs.marketBuyDarkCoreLimit << "\n";
    out << gs.dayTimer << " " << gs.currentDay << " " << (int)gs.currentSeason << " "
        << gs.territoryLevel << " " << gs.campaignStage << " " << gs.frontierSector << " "
        << gs.researchSowing << " " << gs.researchTax << " " << gs.researchPlow << " " << gs.researchInsulation << " "
        << (int)gs.formation << " " << gs.invasionWave << " " << (gs.invasionActive ? 1 : 0) << " "
        << gs.invasionDaysCounter << " " << gs.invasionsRepelled << " "
        << gs.nextNpcId << " " << gs.nextMonsterId << " " << gs.nextQuestId << "\n";
    out << gs.econ.dailyTax << " " << gs.econ.dailyServiceIncome << " " << gs.econ.dailyWagesPaid << " "
        << gs.econ.dailyQuestSpent << " " << gs.econ.dailyMarketNet << " "
        << gs.econ.lastDayTax << " " << gs.econ.lastDayService << " " << gs.econ.lastDayWages << " "
        << gs.econ.lastDayQuest << " " << gs.econ.lastDayMarketNet << " " << gs.econ.lastDayNet << " "
        << gs.econ.unpaidWageEvents << "\n";

    // Grid
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            out << (int)b.type << " " << b.farmState << " " << b.farmProgress << " "
                << b.level << " " << b.assignedFamilyId << " " << b.workProgress << " "
                << b.craftQueueIron << " " << b.craftQueueRunic << " " << (b.autoCraftIron ? 1 : 0) << " "
                << (int)b.backyard << " " << b.backyardTimer << " "
                << b.craftQueueIronArmor << " " << b.craftQueueRunicArmor << " " << b.maxWorkers << " "
                << (b.autoUpgradeAllowed ? 1 : 0) << " " << (b.rosterPinned ? 1 : 0) << " "
                << (int)b.wardMode << " " << b.wardFuel << " " << (b.isRuined ? 1 : 0) << "\n";
        }
    }

  // Dungeons
  out << gs.dungeons.size() << "\n";
  for (const auto &d : gs.dungeons) {
    out << d.id << " " << d.tier << " " << d.x << " " << d.y << " " << d.health
        << " " << d.maxHealth << " " << (d.cleared ? 1 : 0) << " "
        << d.spawnTimer << "\n";
    out << d.name << "\n";
  }

  // Quests
  out << gs.quests.size() << "\n";
  for (const auto &q : gs.quests) {
    out << q.id << " " << (int)q.type << " " << q.rewardGold << " "
        << q.targetCount << " " << q.progress << " " << q.assignedNpcId << " "
        << q.targetDungeonId << " " << (q.completed ? 1 : 0) << " "
        << (q.active ? 1 : 0) << "\n";
    out << q.title << "\n";
  }

  // Monsters
  out << gs.monsters.size() << "\n";
  for (const auto &m : gs.monsters) {
    out << m.id << " " << (int)m.type << " " << m.gridPos.x << " "
        << m.gridPos.y << " " << m.health << " " << m.maxHealth << " "
        << m.moveSpeed << " " << m.attackTimer << " " << (m.hasTarget ? 1 : 0)
        << " " << m.targetNpcId << " " << m.sourceDungeonId << " "
        << m.roamTimer << " " << m.roamTarget.x << " " << m.roamTarget.y << " "
        << (m.isInvasionRaider ? 1 : 0) << "\n";
  }

  // NPCs
  out << gs.npcs.size() << "\n";
  for (const auto &n : gs.npcs) {
    out << n.id << " " << n.familyId << " " << n.homeX << " " << n.homeY << " "
        << n.health << " " << n.hunger << " " << n.mood << " " << n.sleep << " "
        << n.warmth << " " << (n.isSleeping ? 1 : 0) << " " << n.gridPos.x
        << " " << n.gridPos.y << " " << n.moveSpeed << " " << n.npcGold << " "
        << n.npcDebt << " " << n.inventory.meat << " " << n.inventory.plant
        << " " << n.inventory.slimeball << " " << n.inventory.bone << " "
        << n.inventory.leather << " " << n.inventory.firewood << " "
        << n.inventory.darkCore << " " << n.weaponTier << " " << n.armorTier
        << " " << n.enhanceLevel << " " << n.enchantType << " " << n.morale
        << " " << n.stamina << " " << (n.isRouting ? 1 : 0) << " "
        << (n.isRetreating ? 1 : 0) << " " << (n.hasFrostbite ? 1 : 0) << " "
        << n.familyWorkDone << " " << (n.isGuard ? 1 : 0) << " "
        << (n.isMilitia ? 1 : 0) << " " << (n.isHiredMerc ? 1 : 0) << " "
        << n.mercTimer << " " << (n.isAdventurer ? 1 : 0) << " "
        << n.adventurerLevel << " " << n.adventurerExp << " " << n.activeQuestId
        << " " << (n.isLord ? 1 : 0) << " " << n.weaponDurability << " "
        << n.armorDurability << " " << n.weaponKills << " " << n.namedTrait
        << " " << (int)n.advClass << " " << n.partyId
        << " " << (int)n.archetype << " " << n.classSkillCooldown
        << "\n";
    out << n.name << "\n";
    out << n.gender << "\n";
    out << n.familyName << "\n";
    out << n.namedWeaponTitle << "\n";
    out << n.relations.size() << "\n";
    for (const auto &r : n.relations) {
      out << r.opinion << "\n";
      out << r.targetName << "\n";
    }
  }

  // M4: Family Treasury Accounts
  out << gs.families.size() << "\n";
  for (const auto &fa : gs.families) {
    out << fa.familyId << " " << fa.gold << " " << fa.debt << " "
        << (fa.autoUpgradeAllowed ? 1 : 0) << " " << fa.autonomousUpgradesDone
        << "\n";
    out << fa.surname << "\n";
  }

  // M4-2: Named Heirloom Vault
  out << gs.heirlooms.size() << "\n";
  for (const auto &h : gs.heirlooms) {
    out << h.id << " " << h.weaponTier << " " << h.enhanceLevel << " "
        << h.enchantType << " " << h.namedTrait << " " << h.kills << "\n";
    out << h.title << "\n";
    out << h.originalOwner << "\n";
  }

    // M4-3: Settlement Chronicle & Active Drama
    out << gs.chronicle.size() << "\n";
    for (const auto& ce : gs.chronicle) {
        out << ce.id << " " << ce.year << " " << ce.season << " " << ce.day << " "
            << ce.category << " " << ce.focusX << " " << ce.focusY << "\n";
        out << ce.text << "\n";
    }
    out << (int)gs.activeDrama.type << " " << gs.activeDrama.targetNpcId << " "
        << (gs.activeDrama.active ? 1 : 0) << "\n";
    out << gs.activeDrama.title << "\n";
    out << gs.activeDrama.desc << "\n";
    out << gs.activeDrama.optALabel << "\n";
    out << gs.activeDrama.optBLabel << "\n";

    // M4-4: Biome, Multi-Holdings, Supply Caravans, 4 Factions & 6 Edicts
    out << (int)gs.currentBiome << " " << (int)gs.supplyFocus << " "
        << (gs.caravanEscort ? 1 : 0) << " " << gs.caravanDayCounter << " "
        << gs.totalCaravansArrived << " " << gs.totalCaravansRaided << "\n";
    for (int i = 0; i < (int)FACTION_COUNT; ++i) {
        out << gs.factionRep[i] << (i + 1 < (int)FACTION_COUNT ? " " : "\n");
    }
    for (int i = 0; i < (int)EDICT_COUNT; ++i) {
        out << (gs.activeEdicts[i] ? 1 : 0) << (i + 1 < (int)EDICT_COUNT ? " " : "\n");
    }
    out << gs.holdings.size() << "\n";
    for (const auto& h : gs.holdings) {
        out << h.sector << " " << (int)h.biome << " " << h.population << " "
            << h.farms << " " << h.woodcutters << " " << h.blacksmiths << " "
            << h.dailyFood << " " << h.dailyWood << " " << h.dailyGold << " " << h.dailyWeapons << " "
            << h.storedFood << " " << h.storedWood << " " << h.storedWeapons << " " << h.storedGold << "\n";
    }

    // M4-5: Custom Ruleset, Seed, Challenges & 4 Multi-Endings
    out << gs.ruleset.mapSeed << " " << gs.ruleset.daysPerSeason << " "
        << gs.ruleset.winterSeverity << " " << gs.ruleset.invasionIntensity << " "
        << gs.ruleset.startingWealthTier << " " << (gs.ruleset.ironman ? 1 : 0) << " "
        << (int)gs.ruleset.challenge << " " << gs.totalDaysElapsed << " "
        << gs.imperialLoanDebt << " " << gs.dungeonsClearedTotal << " "
        << (gs.challengeCompleted ? 1 : 0) << " " << (gs.challengeFailed ? 1 : 0) << " "
        << (int)gs.achievedEnding << " " << (gs.endingDismissed ? 1 : 0) << "\n";

    // M5-1: Adventurer Guild Reputation & 4-Member Parties
    out << gs.guildReputation << " " << gs.nextPartyId << " " << gs.parties.size() << "\n";
    for (const auto& p : gs.parties) {
        out << p.id << " " << p.questsCleared << " " << (p.hasGoldenSynergy ? 1 : 0)
            << " " << (int)p.mission << " " << p.targetDungeonId << " " << p.focusMonsterId
            << " " << p.dungeonsCleared << " " << p.memberIds.size();
        for (int mid : p.memberIds) out << " " << mid;
        out << "\n";
        out << p.name << "\n";
    }

    // M5-2: Rolling 30-day Economy Time-Series History
    out << gs.econHistory.size() << "\n";
    for (const auto& s : gs.econHistory) {
        out << s.day << " " << s.gold << " " << s.food << " "
            << s.firewood << " " << s.population << " " << s.netIncome << " "
            << s.taxIncome << " " << s.serviceIncome << " "
            << s.wagesExpense << " " << s.questExpense << "\n";
    }

    // V14 Deepening Block: Weather, Unrest, Persistent Lord Loadout, Honor Roll, Supply Caravan, Modifiers & Traits
    out << (int)gs.currentWeather << " " << gs.settlementUnrest << " " << gs.veteranDrillmasters << " "
        << gs.invasionTelegraphDays << " " << gs.invasionGateDir << " "
        << gs.invasionSubWave << " " << gs.invasionSubWaveTimer << " "
        << gs.dramaCooldownDays << " " << (int)gs.activeLegacyPerk << " " << gs.bountyMarkedMonsterId << "\n";
    out << gs.lordWeaponTier << " " << gs.lordArmorTier << " " << gs.lordEnhanceLevel << " "
        << gs.lordEnchantType << " " << gs.lordNamedTrait << " " << gs.lordWeaponKills << "\n";
    out << gs.lordNamedTitle << "\n";
    out << (gs.activeCaravan.active ? 1 : 0) << " " << gs.activeCaravan.gridPos.x << " " << gs.activeCaravan.gridPos.y << " "
        << gs.activeCaravan.hp << " " << gs.activeCaravan.maxHp << " "
        << gs.activeCaravan.food << " " << gs.activeCaravan.wood << " "
        << gs.activeCaravan.weapons << " " << gs.activeCaravan.gold << " "
        << (gs.activeCaravan.escorted ? 1 : 0) << " " << (gs.activeCaravan.ambushed ? 1 : 0) << "\n";
    out << gs.fallenHeroes.size() << "\n";
    for (const auto& fr : gs.fallenHeroes) {
        out << fr.level << " " << fr.kills << " " << fr.year << " " << fr.season << " " << fr.day << "\n";
        out << fr.name << "\n" << fr.roleLabel << "\n" << fr.namedWeapon << "\n";
    }
    out << gs.families.size() << "\n";
    for (const auto& fa : gs.families) out << (int)fa.trait << "\n";
    out << gs.dungeons.size() << "\n";
    for (const auto& d : gs.dungeons) out << d.phaseTriggered << " " << d.modifier << "\n";
    out << gs.monsters.size() << "\n";
    for (const auto& m : gs.monsters) out << m.abilityTimer << " " << m.poisonTimer << " " << (m.isBoss ? 1 : 0) << " " << m.hitCounter << "\n";
    out << gs.npcs.size() << "\n";
    for (const auto& n : gs.npcs) out << n.lastFoodType << " " << n.balancedDietTimer << " " << n.vengeanceTimer << "\n";
    // Sparse non-default building extensions (wardEnabled, structural hp, wtPriority)
    std::vector<std::pair<int, int>> extTiles;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (!b.wardEnabled || fabsf(b.hp - b.maxHp) > 0.1f || b.wtPriority != 0) {
                extTiles.push_back({ x, y });
            }
        }
    }
    out << extTiles.size() << "\n";
    for (const auto& xy : extTiles) {
        const Building& b = gs.grid[xy.second][xy.first];
        out << xy.first << " " << xy.second << " " << (b.wardEnabled ? 1 : 0) << " "
            << b.hp << " " << b.maxHp << " " << b.wtPriority << "\n";
    }

    // V15 Closed-Loop Economy: pricePolicy, autoTradeEnabled, dailyTradeGoldUsed, upkeep & snapshot market/upkeep
    out << gs.pricePolicy << " " << (gs.autoTradeEnabled ? 1 : 0) << " " << gs.dailyTradeGoldUsed << " "
        << gs.econ.dailyUpkeep << " " << gs.econ.lastDayUpkeep << "\n";
    out << gs.econHistory.size() << "\n";
    for (const auto& s : gs.econHistory) {
        out << s.marketNet << " " << s.upkeepExpense << "\n";
    }

    // V16 Deep Economy: wagePolicy, marketRegime, prosperityScore, caravanDeliveredThisCycle
    out << gs.wagePolicy << " " << (int)gs.marketRegime << " "
        << gs.prosperityScore << " " << (gs.caravanDeliveredThisCycle ? 1 : 0) << "\n";

    // V17 Continuous Tax Rate Slider (0..200%, -1 = legacy policy)
    out << gs.taxRatePct << "\n";

    // V18 3-Stage Frontier Fog of War (T-30)
    out << (gs.fogEnabled ? 1 : 0) << "\n";
    std::string fogStr;
    fogStr.reserve(GRID_SIZE * GRID_SIZE);
    for (int fy = 0; fy < GRID_SIZE; ++fy) {
        for (int fx = 0; fx < GRID_SIZE; ++fx) {
            uint8_t v = gs.fogGrid[fy][fx];
            fogStr.push_back((v >= 2) ? '2' : (v == 1 ? '1' : '0'));
        }
    }
    out << fogStr << "\n";

    // V19 M6-1 Transparent Immigration, Lifecycle & Family Natural Birth State
    out << gs.immigrantProgress << " " << gs.adventurerImmigrantProgress << " "
        << gs.settlerCharterDays << " " << (gs.birthSubsidyEnabled ? 1 : 0) << " "
        << gs.emigrationWarningDays << " " << gs.recentCitizenDeathDays << " "
        << gs.totalBirths << " " << gs.totalImmigrants << " "
        << gs.totalEmigrants << " " << gs.totalMarriages << "\n";
    out << gs.families.size() << "\n";
    for (const auto& fa : gs.families) {
        out << fa.birthProgress << " " << fa.birthsCount << "\n";
    }
    out << gs.npcs.size() << "\n";
    for (const auto& n : gs.npcs) {
        out << n.ageDays << " " << (int)n.ageStage << "\n";
    }

    // V20 M6-2 Personal Traits (12), Stress, Illness/Infirmary & Seasonal Festivals
    out << (int)gs.activeFestival << " " << gs.festivalDaysLeft << " "
        << gs.festivalCooldownDays << " " << gs.totalFestivalsHeld << " "
        << gs.totalPatientsCured << " " << gs.sanitationDays << "\n";
    out << gs.npcs.size() << "\n";
    for (const auto& n : gs.npcs) {
        out << (int)n.personalTrait << " " << n.stress << " "
            << (int)n.illness << " " << n.illnessDays << "\n";
    }

  out.flush();
  bool ok = out.good();
  out.close();
  if (!ok) {
      std::error_code ec;
      std::filesystem::remove(tmpPath, ec);
      return false;
  }
  std::error_code ec;
  std::filesystem::rename(tmpPath, path, ec);
  if (ec) {
      // Fallback on Windows when destination exists and rename refuses overwrite
      std::error_code ec2;
      std::filesystem::copy_file(tmpPath, path, std::filesystem::copy_options::overwrite_existing, ec2);
      std::filesystem::remove(tmpPath, ec);
      if (ec2) return false;
  }
  WriteSaveMetaSidecar(gs, path);
  return true;
}

bool LoadGame(GameState &gs, const std::string &path) {
  std::ifstream in(path);
  if (!in.is_open()) return false;

  std::string header;
    std::getline(in, header);
    if (header != "MEDIEVAL_KEEP_SAVE_V2" && header != "MEDIEVAL_KEEP_SAVE_V3" &&
        header != "MEDIEVAL_KEEP_SAVE_V4" && header != "MEDIEVAL_KEEP_SAVE_V5" &&
        header != "MEDIEVAL_KEEP_SAVE_V6" && header != "MEDIEVAL_KEEP_SAVE_V7" &&
        header != "MEDIEVAL_KEEP_SAVE_V8" && header != "MEDIEVAL_KEEP_SAVE_V9" &&
        header != "MEDIEVAL_KEEP_SAVE_V10" && header != "MEDIEVAL_KEEP_SAVE_V11" &&
        header != "MEDIEVAL_KEEP_SAVE_V12" && header != "MEDIEVAL_KEEP_SAVE_V13" &&
        header != "MEDIEVAL_KEEP_SAVE_V14" && header != "MEDIEVAL_KEEP_SAVE_V15" &&
        header != "MEDIEVAL_KEEP_SAVE_V16" && header != "MEDIEVAL_KEEP_SAVE_V17" &&
        header != "MEDIEVAL_KEEP_SAVE_V18" && header != "MEDIEVAL_KEEP_SAVE_V19" &&
        header != "MEDIEVAL_KEEP_SAVE_V20") return false;
    bool isV20 = (header == "MEDIEVAL_KEEP_SAVE_V20");
    bool isV19 = (header == "MEDIEVAL_KEEP_SAVE_V19" || isV20);
    bool isV18 = (header == "MEDIEVAL_KEEP_SAVE_V18" || isV19);
    bool isV17 = (header == "MEDIEVAL_KEEP_SAVE_V17" || isV18);
    bool isV16 = (header == "MEDIEVAL_KEEP_SAVE_V16" || isV17);
    bool isV15 = (header == "MEDIEVAL_KEEP_SAVE_V15" || isV16);
    bool isV14 = (header == "MEDIEVAL_KEEP_SAVE_V14" || isV15);
    bool isV13 = (header == "MEDIEVAL_KEEP_SAVE_V13" || isV14);
    bool isV12 = (header == "MEDIEVAL_KEEP_SAVE_V12" || isV13);
    bool isV11 = (header == "MEDIEVAL_KEEP_SAVE_V11" || isV12);
    bool isV10 = (header == "MEDIEVAL_KEEP_SAVE_V10" || isV11);
    bool isV9 = (header == "MEDIEVAL_KEEP_SAVE_V9" || isV10);
    bool isV8 = (header == "MEDIEVAL_KEEP_SAVE_V8" || isV9);
    bool isV7 = (header == "MEDIEVAL_KEEP_SAVE_V7" || isV8);
    bool isV6 = (header == "MEDIEVAL_KEEP_SAVE_V6" || isV7);
    bool isV5 = (header == "MEDIEVAL_KEEP_SAVE_V5" || isV6);
    bool isV4 = (header == "MEDIEVAL_KEEP_SAVE_V4" || isV5);
    bool isV3 = (header == "MEDIEVAL_KEEP_SAVE_V3" || isV4);

  GameState tmp;
  int seasonInt = 0, formInt = 0, invAct = 0;
  int rSow = 0, rTax = 0, rPlow = 0, rIns = 0;

    if (isV6) {
        int gAuto = 1, aRos = 0;
        if (!(in >> tmp.gold >> tmp.townMeat >> tmp.townPlant >> tmp.townFirewood
                 >> tmp.townSlimeball >> tmp.townBone >> tmp.townLeather >> tmp.townDarkCore
                 >> tmp.townWeapons >> tmp.townRareWeapons >> tmp.townIronArmor >> tmp.townRunicArmor
                 >> tmp.taxPolicy >> tmp.questBountyLevel
                 >> gAuto >> aRos >> tmp.activeRosterPreset
                 >> tmp.autonomousUpgradesCount >> tmp.autonomousBackyardsCount
                 >> tmp.dailyFarmlandRevenue)) return false;
        tmp.globalAutoHouseUpgrade = (gAuto != 0);
        tmp.autoSeasonalRoster = (aRos != 0);
        tmp.activeRosterPreset = std::max(-1, std::min(3, tmp.activeRosterPreset));
        tmp.autonomousUpgradesCount = std::max(0, tmp.autonomousUpgradesCount);
        tmp.autonomousBackyardsCount = std::max(0, tmp.autonomousBackyardsCount);
    } else if (isV4) {
        if (!(in >> tmp.gold >> tmp.townMeat >> tmp.townPlant >> tmp.townFirewood
                 >> tmp.townSlimeball >> tmp.townBone >> tmp.townLeather >> tmp.townDarkCore
                 >> tmp.townWeapons >> tmp.townRareWeapons >> tmp.townIronArmor >> tmp.townRunicArmor
                 >> tmp.taxPolicy >> tmp.questBountyLevel >> tmp.dailyFarmlandRevenue)) return false;
    } else if (isV3) {
        if (!(in >> tmp.gold >> tmp.townMeat >> tmp.townPlant >> tmp.townFirewood
                 >> tmp.townSlimeball >> tmp.townBone >> tmp.townLeather >> tmp.townDarkCore
                 >> tmp.townWeapons >> tmp.townRareWeapons >> tmp.townIronArmor >> tmp.townRunicArmor
                 >> tmp.taxPolicy >> tmp.dailyFarmlandRevenue)) return false;
    } else {
        if (!(in >> tmp.gold >> tmp.townMeat >> tmp.townPlant >> tmp.townFirewood
                 >> tmp.townSlimeball >> tmp.townBone >> tmp.townLeather >> tmp.townDarkCore
                 >> tmp.townWeapons >> tmp.townRareWeapons >> tmp.dailyFarmlandRevenue)) return false;
    }
    if (isV7) {
        int origInt = 0, lDep = 0;
        if (!(in >> origInt >> lDep >> tmp.lordWoundedDays
                 >> tmp.lordSkillCooldown >> tmp.lordSkillBuffTimer >> tmp.lordActiveBuffOrigin
                 >> tmp.lordSavedHp >> tmp.lordSavedWeaponDur >> tmp.lordSavedArmorDur
                 >> tmp.nextHeirloomId >> tmp.totalRepairsDone >> tmp.totalHeirloomsAuctioned)) return false;
        tmp.lordOrigin = (LordOrigin)std::max(0, std::min(3, origInt));
        tmp.lordDeployed = (lDep != 0);
        tmp.lordWoundedDays = std::max(0, tmp.lordWoundedDays);
        tmp.lordSkillCooldown = fmaxf(0.0f, tmp.lordSkillCooldown);
        tmp.lordSkillBuffTimer = fmaxf(0.0f, tmp.lordSkillBuffTimer);
        tmp.lordActiveBuffOrigin = std::max(-1, std::min(3, tmp.lordActiveBuffOrigin));
        tmp.lordSavedHp = fmaxf(10.0f, fminf(500.0f, tmp.lordSavedHp));
        tmp.lordSavedWeaponDur = fmaxf(0.0f, fminf(100.0f, tmp.lordSavedWeaponDur));
        tmp.lordSavedArmorDur = fmaxf(0.0f, fminf(100.0f, tmp.lordSavedArmorDur));
        tmp.nextHeirloomId = std::max(1, tmp.nextHeirloomId);
        tmp.totalRepairsDone = std::max(0, tmp.totalRepairsDone);
        tmp.totalHeirloomsAuctioned = std::max(0, tmp.totalHeirloomsAuctioned);
    }
    if (isV8) {
        int bPen = 0, wRec = 0;
        if (!(in >> tmp.onboardingStage >> tmp.currentYear >> tmp.nextChronicleId
                 >> tmp.fallenHeroesCount >> bPen >> tmp.pilgrimBoomDays
                 >> tmp.totalMonstersKilled >> wRec)) return false;
        tmp.onboardingStage = std::max(0, std::min(4, tmp.onboardingStage));
        tmp.currentYear = std::max(1, tmp.currentYear);
        tmp.nextChronicleId = std::max(1, tmp.nextChronicleId);
        tmp.fallenHeroesCount = std::max(0, tmp.fallenHeroesCount);
        tmp.bereavementPension = (bPen != 0);
        tmp.pilgrimBoomDays = std::max(0, tmp.pilgrimBoomDays);
        tmp.totalMonstersKilled = std::max(0, tmp.totalMonstersKilled);
        tmp.winterSurvivedRecorded = (wRec != 0);
    }
    if (!(in >> tmp.marketBuyMeatLimit >> tmp.marketSellMeatLimit
             >> tmp.marketBuyPlantLimit >> tmp.marketSellPlantLimit
             >> tmp.marketBuySlimeballLimit >> tmp.marketBuyBoneLimit >> tmp.marketBuyLeatherLimit
             >> tmp.marketBuyFirewoodLimit >> tmp.marketSellFirewoodLimit >> tmp.marketBuyDarkCoreLimit)) return false;
    if (isV4) {
        if (!(in >> tmp.dayTimer >> tmp.currentDay >> seasonInt
                 >> tmp.territoryLevel >> tmp.campaignStage >> tmp.frontierSector
                 >> rSow >> rTax >> rPlow >> rIns
                 >> formInt >> tmp.invasionWave >> invAct
                 >> tmp.invasionDaysCounter >> tmp.invasionsRepelled
                 >> tmp.nextNpcId >> tmp.nextMonsterId >> tmp.nextQuestId)) return false;
        tmp.invasionActive = (invAct != 0);
    } else {
        if (!(in >> tmp.dayTimer >> tmp.currentDay >> seasonInt
                 >> tmp.territoryLevel >> tmp.campaignStage >> tmp.frontierSector
                 >> rSow >> rTax >> rPlow >> rIns
                 >> formInt >> tmp.nextNpcId >> tmp.nextMonsterId >> tmp.nextQuestId)) return false;
    }
    tmp.taxPolicy = std::max(0, std::min(2, tmp.taxPolicy));
    tmp.questBountyLevel = std::max(0, std::min(2, tmp.questBountyLevel));
    tmp.territoryLevel = std::max(1, std::min(3, tmp.territoryLevel));
    tmp.campaignStage = std::max(1, std::min(4, tmp.campaignStage));
    tmp.frontierSector = std::max(1, tmp.frontierSector);
    tmp.currentDay = std::max(1, tmp.currentDay);
    tmp.currentSeason = (Season)std::max(0, std::min(3, seasonInt));
    tmp.researchSowing = (rSow != 0);
    tmp.researchTax = (rTax != 0);
    tmp.researchPlow = (rPlow != 0);
    tmp.researchInsulation = (rIns != 0);
    tmp.formation = (FormationType)std::max(0, std::min(4, formInt));

  if (!(in >> tmp.econ.dailyTax >> tmp.econ.dailyServiceIncome >>
        tmp.econ.dailyWagesPaid >> tmp.econ.dailyQuestSpent >>
        tmp.econ.dailyMarketNet >> tmp.econ.lastDayTax >>
        tmp.econ.lastDayService >> tmp.econ.lastDayWages >>
        tmp.econ.lastDayQuest >> tmp.econ.lastDayMarketNet >>
        tmp.econ.lastDayNet >> tmp.econ.unpaidWageEvents)) {
    return false;
  }

  for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            int bt = 0, ac = 1, by = 0;
            Building& b = tmp.grid[y][x];
            if (isV8) {
                int au = 1, rp = 0, wm = 0, ruin = 0;
                if (!(in >> bt >> b.farmState >> b.farmProgress >> b.level >> b.assignedFamilyId
                         >> b.workProgress >> b.craftQueueIron >> b.craftQueueRunic >> ac
                         >> by >> b.backyardTimer >> b.craftQueueIronArmor >> b.craftQueueRunicArmor
                         >> b.maxWorkers >> au >> rp >> wm >> b.wardFuel >> ruin)) return false;
                if (b.maxWorkers < -1) b.maxWorkers = -1;
                if (b.maxWorkers > 6) b.maxWorkers = 6;
                b.autoUpgradeAllowed = (au != 0);
                b.rosterPinned = (rp != 0);
                b.wardMode = (WardMode)std::max(0, std::min(2, wm));
                b.wardFuel = fmaxf(0.0f, b.wardFuel);
                b.isRuined = (ruin != 0);
            } else if (isV6) {
                int au = 1, rp = 0;
                if (!(in >> bt >> b.farmState >> b.farmProgress >> b.level >> b.assignedFamilyId
                         >> b.workProgress >> b.craftQueueIron >> b.craftQueueRunic >> ac
                         >> by >> b.backyardTimer >> b.craftQueueIronArmor >> b.craftQueueRunicArmor
                         >> b.maxWorkers >> au >> rp)) return false;
                if (b.maxWorkers < -1) b.maxWorkers = -1;
                if (b.maxWorkers > 6) b.maxWorkers = 6;
                b.autoUpgradeAllowed = (au != 0);
                b.rosterPinned = (rp != 0);
            } else if (isV5) {
                if (!(in >> bt >> b.farmState >> b.farmProgress >> b.level >> b.assignedFamilyId
                         >> b.workProgress >> b.craftQueueIron >> b.craftQueueRunic >> ac
                         >> by >> b.backyardTimer >> b.craftQueueIronArmor >> b.craftQueueRunicArmor
                         >> b.maxWorkers)) return false;
                if (b.maxWorkers < -1) b.maxWorkers = -1;
                if (b.maxWorkers > 6) b.maxWorkers = 6;
            } else if (isV3) {
                if (!(in >> bt >> b.farmState >> b.farmProgress >> b.level >> b.assignedFamilyId
                         >> b.workProgress >> b.craftQueueIron >> b.craftQueueRunic >> ac
                         >> by >> b.backyardTimer >> b.craftQueueIronArmor >> b.craftQueueRunicArmor)) return false;
            } else {
                if (!(in >> bt >> b.farmState >> b.farmProgress >> b.level >> b.assignedFamilyId
                         >> b.workProgress >> b.craftQueueIron >> b.craftQueueRunic >> ac)) return false;
            }
            b.type = (BuildingType)std::max(0, std::min((int)INFIRMARY, bt));
            b.backyard = (BackyardType)std::max(0, std::min((int)BACKYARD_HEARTH, by));
            b.level = std::max(1, std::min(3, b.level));
            b.color = GetBuildingColorSafe(b.type);
            b.height = GetBuildingHeightSafe(b.type);
            b.autoCraftIron = (ac != 0);
        }
    }

  size_t numD = 0;
  if (!(in >> numD))
    return false;
  in.ignore(1024, '\n');
  for (size_t i = 0; i < numD; ++i) {
    Dungeon d;
    int clr = 0;
    if (!(in >> d.id >> d.tier >> d.x >> d.y >> d.health >> d.maxHealth >>
          clr >> d.spawnTimer))
      return false;
    d.cleared = (clr != 0);
    in.ignore(1024, '\n');
    std::getline(in, d.name);
    tmp.dungeons.push_back(d);
  }

  size_t numQ = 0;
  if (!(in >> numQ))
    return false;
  in.ignore(1024, '\n');
  for (size_t i = 0; i < numQ; ++i) {
    Quest q;
    int qt = 0, comp = 0, act = 0;
    if (!(in >> q.id >> qt >> q.rewardGold >> q.targetCount >> q.progress >>
          q.assignedNpcId >> q.targetDungeonId >> comp >> act))
      return false;
    q.type = (QuestType)std::max(0, std::min((int)QUEST_DEFEND_INVASION, qt));
    q.completed = (comp != 0);
    q.active = (act != 0);
    in.ignore(1024, '\n');
    std::getline(in, q.title);
    tmp.quests.push_back(q);
  }

  size_t numM = 0;
  if (!(in >> numM))
    return false;
  for (size_t i = 0; i < numM; ++i) {
    Monster m;
    int mt = 0, ht = 0, raider = 0;
    if (isV4) {
      if (!(in >> m.id >> mt >> m.gridPos.x >> m.gridPos.y >> m.health >>
            m.maxHealth >> m.moveSpeed >> m.attackTimer >> ht >>
            m.targetNpcId >> m.sourceDungeonId >> m.roamTimer >>
            m.roamTarget.x >> m.roamTarget.y >> raider))
        return false;
    } else {
      if (!(in >> m.id >> mt >> m.gridPos.x >> m.gridPos.y >> m.health >>
            m.maxHealth >> m.moveSpeed >> m.attackTimer >> ht >>
            m.targetNpcId >> m.sourceDungeonId >> m.roamTimer >>
            m.roamTarget.x >> m.roamTarget.y))
        return false;
    }
    m.type = (MonsterType)std::max(0, std::min((int)DEMON_KNIGHT, mt));
    m.hasTarget = (ht != 0);
    m.isInvasionRaider = (raider != 0);
    tmp.monsters.push_back(m);
  }

  size_t numN = 0;
  if (!(in >> numN))
    return false;
  in.ignore(1024, '\n');
  for (size_t i = 0; i < numN; ++i) {
    NPC n;
    int slp = 0, fb = 0, grd = 0, mil = 0, mrc = 0, adv = 0, rt = 0, ret = 0,
        lrd = 0;
    if (isV13) {
      int clsInt = 0, archInt = 0;
      if (!(in >> n.id >> n.familyId >> n.homeX >> n.homeY >> n.health >>
            n.hunger >> n.mood >> n.sleep >> n.warmth >> slp >> n.gridPos.x >>
            n.gridPos.y >> n.moveSpeed >> n.npcGold >> n.npcDebt >>
            n.inventory.meat >> n.inventory.plant >> n.inventory.slimeball >>
            n.inventory.bone >> n.inventory.leather >> n.inventory.firewood >>
            n.inventory.darkCore >> n.weaponTier >> n.armorTier >>
            n.enhanceLevel >> n.enchantType >> n.morale >> n.stamina >> rt >>
            ret >> fb >> n.familyWorkDone >> grd >> mil >> mrc >> n.mercTimer >>
            adv >> n.adventurerLevel >> n.adventurerExp >> n.activeQuestId >>
            lrd >> n.weaponDurability >> n.armorDurability >> n.weaponKills >>
            n.namedTrait >> clsInt >> n.partyId >> archInt >> n.classSkillCooldown))
        return false;
      n.advClass = (AdventurerClass)std::max(0, std::min((int)(ADV_CLASS_COUNT - 1), clsInt));
      n.partyId = std::max(0, n.partyId);
      n.archetype = (AdventurerArchetype)std::max(0, std::min((int)(ARCH_COUNT - 1), archInt));
      n.classSkillCooldown = fmaxf(0.0f, n.classSkillCooldown);
    } else if (isV11) {
      int clsInt = 0;
      if (!(in >> n.id >> n.familyId >> n.homeX >> n.homeY >> n.health >>
            n.hunger >> n.mood >> n.sleep >> n.warmth >> slp >> n.gridPos.x >>
            n.gridPos.y >> n.moveSpeed >> n.npcGold >> n.npcDebt >>
            n.inventory.meat >> n.inventory.plant >> n.inventory.slimeball >>
            n.inventory.bone >> n.inventory.leather >> n.inventory.firewood >>
            n.inventory.darkCore >> n.weaponTier >> n.armorTier >>
            n.enhanceLevel >> n.enchantType >> n.morale >> n.stamina >> rt >>
            ret >> fb >> n.familyWorkDone >> grd >> mil >> mrc >> n.mercTimer >>
            adv >> n.adventurerLevel >> n.adventurerExp >> n.activeQuestId >>
            lrd >> n.weaponDurability >> n.armorDurability >> n.weaponKills >>
            n.namedTrait >> clsInt >> n.partyId))
        return false;
      n.advClass = (AdventurerClass)std::max(0, std::min((int)(ADV_CLASS_COUNT - 1), clsInt));
      n.partyId = std::max(0, n.partyId);
    } else if (isV7) {
      if (!(in >> n.id >> n.familyId >> n.homeX >> n.homeY >> n.health >>
            n.hunger >> n.mood >> n.sleep >> n.warmth >> slp >> n.gridPos.x >>
            n.gridPos.y >> n.moveSpeed >> n.npcGold >> n.npcDebt >>
            n.inventory.meat >> n.inventory.plant >> n.inventory.slimeball >>
            n.inventory.bone >> n.inventory.leather >> n.inventory.firewood >>
            n.inventory.darkCore >> n.weaponTier >> n.armorTier >>
            n.enhanceLevel >> n.enchantType >> n.morale >> n.stamina >> rt >>
            ret >> fb >> n.familyWorkDone >> grd >> mil >> mrc >> n.mercTimer >>
            adv >> n.adventurerLevel >> n.adventurerExp >> n.activeQuestId >>
            lrd >> n.weaponDurability >> n.armorDurability >> n.weaponKills >>
            n.namedTrait))
        return false;
    } else if (isV4) {
      if (!(in >> n.id >> n.familyId >> n.homeX >> n.homeY >> n.health >>
            n.hunger >> n.mood >> n.sleep >> n.warmth >> slp >> n.gridPos.x >>
            n.gridPos.y >> n.moveSpeed >> n.npcGold >> n.npcDebt >>
            n.inventory.meat >> n.inventory.plant >> n.inventory.slimeball >>
            n.inventory.bone >> n.inventory.leather >> n.inventory.firewood >>
            n.inventory.darkCore >> n.weaponTier >> n.armorTier >>
            n.enhanceLevel >> n.enchantType >> n.morale >> n.stamina >> rt >>
            ret >> fb >> n.familyWorkDone >> grd >> mil >> mrc >> n.mercTimer >>
            adv >> n.adventurerLevel >> n.adventurerExp >> n.activeQuestId))
        return false;
    } else if (isV3) {
      if (!(in >> n.id >> n.familyId >> n.homeX >> n.homeY >> n.health >>
            n.hunger >> n.mood >> n.sleep >> n.warmth >> slp >> n.gridPos.x >>
            n.gridPos.y >> n.moveSpeed >> n.npcGold >> n.npcDebt >>
            n.inventory.meat >> n.inventory.plant >> n.inventory.slimeball >>
            n.inventory.bone >> n.inventory.leather >> n.inventory.firewood >>
            n.inventory.darkCore >> n.weaponTier >> n.armorTier >>
            n.enhanceLevel >> fb >> n.familyWorkDone >> grd >> mil >> mrc >>
            n.mercTimer >> adv >> n.adventurerLevel >> n.adventurerExp >>
            n.activeQuestId))
        return false;
    } else {
      if (!(in >> n.id >> n.familyId >> n.homeX >> n.homeY >> n.health >>
            n.hunger >> n.mood >> n.sleep >> n.warmth >> slp >> n.gridPos.x >>
            n.gridPos.y >> n.moveSpeed >> n.npcGold >> n.npcDebt >>
            n.inventory.meat >> n.inventory.plant >> n.inventory.slimeball >>
            n.inventory.bone >> n.inventory.leather >> n.inventory.firewood >>
            n.inventory.darkCore >> n.weaponTier >> n.enhanceLevel >> grd >>
            mil >> mrc >> n.mercTimer >> adv >> n.adventurerLevel >>
            n.adventurerExp >> n.activeQuestId))
        return false;
    }
    if (n.homeX < 0 || n.homeX >= GRID_SIZE || n.homeY < 0 ||
        n.homeY >= GRID_SIZE) {
      n.homeX = -1;
      n.homeY = -1;
    }
    n.gridPos.x = fmaxf(0.0f, fminf((float)(GRID_SIZE - 1), n.gridPos.x));
    n.gridPos.y = fmaxf(0.0f, fminf((float)(GRID_SIZE - 1), n.gridPos.y));
    n.weaponTier = std::max(0, std::min(2, n.weaponTier));
    n.armorTier = std::max(0, std::min(2, n.armorTier));
    n.enhanceLevel = std::max(0, std::min(5, n.enhanceLevel));
    n.enchantType = std::max(0, std::min(4, n.enchantType));
    n.weaponDurability = fmaxf(0.0f, fminf(100.0f, n.weaponDurability));
    n.armorDurability = fmaxf(0.0f, fminf(100.0f, n.armorDurability));
    n.weaponKills = std::max(0, n.weaponKills);
    n.namedTrait = std::max(0, std::min(4, n.namedTrait));
    n.isSleeping = (slp != 0);
    n.isRouting = (rt != 0);
    n.isRetreating = (ret != 0);
    n.hasFrostbite = (fb != 0);
    n.isGuard = (grd != 0);
    n.isMilitia = (mil != 0);
    n.isHiredMerc = (mrc != 0);
    n.isAdventurer = (adv != 0);
    n.isLord = (lrd != 0);
    float maxMor = (tmp.lordOrigin == LORD_KNIGHT && tmp.lordWoundedDays <= 0 &&
                    (n.isMilitia || n.isGuard || n.isLord))
                       ? 115.0f
                       : 100.0f;
    n.morale = fmaxf(0.0f, fminf(maxMor, n.morale));
    n.stamina = fmaxf(0.0f, fminf(100.0f, n.stamina));
    in.ignore(1024, '\n');
    std::getline(in, n.name);
    std::getline(in, n.gender);
    std::getline(in, n.familyName);
    if (isV7) {
      std::getline(in, n.namedWeaponTitle);
    }
    size_t numRel = 0;
    if (!(in >> numRel))
      return false;
    in.ignore(1024, '\n');
    for (size_t r = 0; r < numRel; ++r) {
      SocialRelation sr;
      if (!(in >> sr.opinion))
        return false;
      in.ignore(1024, '\n');
      std::getline(in, sr.targetName);
      n.relations.push_back(sr);
    }
    tmp.npcs.push_back(n);
  }

  if (isV6) {
    size_t numF = 0;
    if (!(in >> numF))
      return false;
    in.ignore(1024, '\n');
    for (size_t i = 0; i < numF; ++i) {
      FamilyAccount fa;
      int au = 1;
      if (!(in >> fa.familyId >> fa.gold >> fa.debt >> au >>
            fa.autonomousUpgradesDone))
        return false;
      in.ignore(1024, '\n');
      std::getline(in, fa.surname);
      fa.gold = fmaxf(0.0f, fa.gold);
      fa.debt = fmaxf(0.0f, fa.debt);
      fa.autoUpgradeAllowed = (au != 0);
      fa.autonomousUpgradesDone = std::max(0, fa.autonomousUpgradesDone);
      tmp.families.push_back(fa);
    }
  }
  if (isV7) {
    size_t numH = 0;
    if (!(in >> numH))
      return false;
    in.ignore(1024, '\n');
    for (size_t i = 0; i < numH; ++i) {
      HeirloomItem h;
      if (!(in >> h.id >> h.weaponTier >> h.enhanceLevel >> h.enchantType >>
            h.namedTrait >> h.kills))
        return false;
      in.ignore(1024, '\n');
      std::getline(in, h.title);
      std::getline(in, h.originalOwner);
      h.weaponTier = std::max(1, std::min(2, h.weaponTier));
      h.enhanceLevel = std::max(0, std::min(5, h.enhanceLevel));
      h.enchantType = std::max(0, std::min(4, h.enchantType));
      h.namedTrait = std::max(1, std::min(4, h.namedTrait));
      h.kills = std::max(0, h.kills);
      tmp.heirlooms.push_back(h);
    }
  }
  if (isV8) {
        size_t numC = 0;
        if (!(in >> numC)) return false;
        in.ignore(1024, '\n');
        for (size_t i = 0; i < numC; ++i) {
            ChronicleEntry ce;
            if (!(in >> ce.id >> ce.year >> ce.season >> ce.day >> ce.category >> ce.focusX >> ce.focusY)) return false;
            in.ignore(1024, '\n');
            std::getline(in, ce.text);
            ce.season = std::max(0, std::min(3, ce.season));
            ce.category = std::max(0, std::min(4, ce.category));
            tmp.chronicle.push_back(ce);
        }
        int dType = 0, dAct = 0;
        if (!(in >> dType >> tmp.activeDrama.targetNpcId >> dAct)) return false;
        in.ignore(1024, '\n');
        std::getline(in, tmp.activeDrama.title);
        std::getline(in, tmp.activeDrama.desc);
        std::getline(in, tmp.activeDrama.optALabel);
        std::getline(in, tmp.activeDrama.optBLabel);
        tmp.activeDrama.type = (DramaType)std::max(0, std::min((int)DRAMA_HERO_DUEL, dType));
        tmp.activeDrama.active = (dAct != 0);
  }
  if (isV9) {
        int bInt = 0, fInt = 0, escInt = 1;
        if (!(in >> bInt >> fInt >> escInt >> tmp.caravanDayCounter
                 >> tmp.totalCaravansArrived >> tmp.totalCaravansRaided)) return false;
        tmp.currentBiome = (BiomeType)std::max(0, std::min((int)BIOME_ASHLANDS, bInt));
        tmp.supplyFocus = (SupplyFocus)std::max(0, std::min((int)SUPPLY_GOLD, fInt));
        tmp.caravanEscort = (escInt != 0);
        tmp.caravanDayCounter = std::max(0, std::min(3, tmp.caravanDayCounter));
        tmp.totalCaravansArrived = std::max(0, tmp.totalCaravansArrived);
        tmp.totalCaravansRaided = std::max(0, tmp.totalCaravansRaided);
        for (int i = 0; i < (int)FACTION_COUNT; ++i) {
            int rep = 50;
            if (!(in >> rep)) return false;
            tmp.factionRep[i] = std::max(0, std::min(100, rep));
        }
        int activeCount = 0;
        for (int i = 0; i < (int)EDICT_COUNT; ++i) {
            int ed = 0;
            if (!(in >> ed)) return false;
            if (ed != 0 && activeCount < 3) {
                tmp.activeEdicts[i] = true;
                activeCount++;
            } else {
                tmp.activeEdicts[i] = false;
            }
        }
        size_t numHold = 0;
        if (!(in >> numHold)) return false;
        for (size_t i = 0; i < numHold; ++i) {
            SectorHolding h;
            int hb = 0;
            if (!(in >> h.sector >> hb >> h.population >> h.farms >> h.woodcutters >> h.blacksmiths
                     >> h.dailyFood >> h.dailyWood >> h.dailyGold >> h.dailyWeapons
                     >> h.storedFood >> h.storedWood >> h.storedWeapons >> h.storedGold)) return false;
            h.sector = std::max(1, h.sector);
            h.biome = (BiomeType)std::max(0, std::min((int)BIOME_ASHLANDS, hb));
            h.population = std::max(1, h.population);
            h.farms = std::max(0, h.farms);
            h.woodcutters = std::max(0, h.woodcutters);
            h.blacksmiths = std::max(0, h.blacksmiths);
            h.dailyFood = std::max(0, h.dailyFood);
            h.dailyWood = std::max(0, h.dailyWood);
            h.dailyGold = std::max(0, h.dailyGold);
            h.dailyWeapons = std::max(0, h.dailyWeapons);
            h.storedFood = std::max(0, h.storedFood);
            h.storedWood = std::max(0, h.storedWood);
            h.storedWeapons = std::max(0, h.storedWeapons);
            h.storedGold = std::max(0, h.storedGold);
            tmp.holdings.push_back(h);
        }
  } else {
        tmp.currentBiome = GetSectorBiome(tmp.frontierSector);
  }
  if (isV10) {
        int ironInt = 0, chalInt = 0, cDone = 0, cFail = 0, endInt = 0, endDism = 0;
        if (!(in >> tmp.ruleset.mapSeed >> tmp.ruleset.daysPerSeason
                 >> tmp.ruleset.winterSeverity >> tmp.ruleset.invasionIntensity
                 >> tmp.ruleset.startingWealthTier >> ironInt >> chalInt
                 >> tmp.totalDaysElapsed >> tmp.imperialLoanDebt >> tmp.dungeonsClearedTotal
                 >> cDone >> cFail >> endInt >> endDism)) return false;
        tmp.ruleset.mapSeed = std::max<unsigned int>(1u, std::min<unsigned int>(999999u, tmp.ruleset.mapSeed));
        tmp.ruleset.daysPerSeason = std::max(4, std::min(30, tmp.ruleset.daysPerSeason));
        tmp.ruleset.winterSeverity = fmaxf(0.5f, fminf(2.5f, tmp.ruleset.winterSeverity));
        tmp.ruleset.invasionIntensity = fmaxf(0.5f, fminf(2.5f, tmp.ruleset.invasionIntensity));
        tmp.ruleset.startingWealthTier = std::max(0, std::min(2, tmp.ruleset.startingWealthTier));
        tmp.ruleset.ironman = (ironInt != 0);
        tmp.ruleset.challenge = (ChallengeMode)std::max(0, std::min((int)(CHALLENGE_COUNT - 1), chalInt));
        tmp.totalDaysElapsed = std::max(1, tmp.totalDaysElapsed);
        tmp.imperialLoanDebt = std::max(0, tmp.imperialLoanDebt);
        tmp.dungeonsClearedTotal = std::max(0, tmp.dungeonsClearedTotal);
        tmp.challengeCompleted = (cDone != 0);
        tmp.challengeFailed = (cFail != 0);
        tmp.achievedEnding = (EndingType)std::max(0, std::min((int)ENDING_ARCANE_HEGEMONY, endInt));
        tmp.endingDismissed = (endDism != 0);
  }
  if (isV11) {
        size_t numP = 0;
        if (!(in >> tmp.guildReputation >> tmp.nextPartyId >> numP)) return false;
        tmp.guildReputation = std::max(0, tmp.guildReputation);
        tmp.nextPartyId = std::max(1, tmp.nextPartyId);
        in.ignore(1024, '\n');
        for (size_t i = 0; i < numP; ++i) {
            AdventurerParty p;
            int synInt = 0;
            size_t mCnt = 0;
            if (isV13) {
                int missInt = 0;
                if (!(in >> p.id >> p.questsCleared >> synInt >> missInt
                         >> p.targetDungeonId >> p.focusMonsterId >> p.dungeonsCleared >> mCnt)) return false;
                p.mission = (PartyMission)std::max(0, std::min((int)PARTY_RECALL, missInt));
                p.dungeonsCleared = std::max(0, p.dungeonsCleared);
            } else {
                if (!(in >> p.id >> p.questsCleared >> synInt >> mCnt)) return false;
            }
            p.id = std::max(1, p.id);
            p.questsCleared = std::max(0, p.questsCleared);
            p.hasGoldenSynergy = (synInt != 0);
            for (size_t m = 0; m < mCnt; ++m) {
                int mid = 0;
                if (!(in >> mid)) return false;
                p.memberIds.push_back(mid);
            }
            in.ignore(1024, '\n');
            std::getline(in, p.name);
            tmp.parties.push_back(p);
        }
  }
  if (isV12) {
        long long numHistRaw = 0;
        if (!(in >> numHistRaw) || numHistRaw < 0 || numHistRaw > 512) return false;
        size_t numHist = (size_t)numHistRaw;
        for (size_t i = 0; i < numHist; ++i) {
            DailySnapshot s;
            if (isV13) {
                if (!(in >> s.day >> s.gold >> s.food >> s.firewood >> s.population >> s.netIncome
                         >> s.taxIncome >> s.serviceIncome >> s.wagesExpense >> s.questExpense)) return false;
            } else {
                if (!(in >> s.day >> s.gold >> s.food >> s.firewood >> s.population >> s.netIncome)) return false;
            }
            s.day = std::max(1, s.day);
            s.food = std::max(0, s.food);
            s.firewood = std::max(0, s.firewood);
            s.population = std::max(0, s.population);
            tmp.econHistory.push_back(s);
        }
  }
  if (isV14) {
        int wInt = 0, legInt = 0;
        if (!(in >> wInt >> tmp.settlementUnrest >> tmp.veteranDrillmasters
                 >> tmp.invasionTelegraphDays >> tmp.invasionGateDir
                 >> tmp.invasionSubWave >> tmp.invasionSubWaveTimer
                 >> tmp.dramaCooldownDays >> legInt >> tmp.bountyMarkedMonsterId)) return false;
        tmp.currentWeather = (WeatherType)std::max(0, std::min((int)WEATHER_MIASMA, wInt));
        tmp.settlementUnrest = fmaxf(0.0f, fminf(100.0f, tmp.settlementUnrest));
        tmp.veteranDrillmasters = std::max(0, std::min(3, tmp.veteranDrillmasters));
        tmp.invasionTelegraphDays = std::max(0, tmp.invasionTelegraphDays);
        tmp.invasionGateDir = std::max(0, std::min(3, tmp.invasionGateDir));
        tmp.invasionSubWave = std::max(0, tmp.invasionSubWave);
        tmp.dramaCooldownDays = std::max(0, tmp.dramaCooldownDays);
        tmp.activeLegacyPerk = (EndingType)std::max(0, std::min((int)ENDING_ARCANE_HEGEMONY, legInt));

        if (!(in >> tmp.lordWeaponTier >> tmp.lordArmorTier >> tmp.lordEnhanceLevel
                 >> tmp.lordEnchantType >> tmp.lordNamedTrait >> tmp.lordWeaponKills)) return false;
        in.ignore(1024, '\n');
        std::getline(in, tmp.lordNamedTitle);

        int cAct = 0, cEsc = 1, cAmb = 0;
        if (!(in >> cAct >> tmp.activeCaravan.gridPos.x >> tmp.activeCaravan.gridPos.y
                 >> tmp.activeCaravan.hp >> tmp.activeCaravan.maxHp
                 >> tmp.activeCaravan.food >> tmp.activeCaravan.wood
                 >> tmp.activeCaravan.weapons >> tmp.activeCaravan.gold >> cEsc >> cAmb)) return false;
        tmp.activeCaravan.active = (cAct != 0);
        tmp.activeCaravan.escorted = (cEsc != 0);
        tmp.activeCaravan.ambushed = (cAmb != 0);

        size_t numFall = 0;
        if (!(in >> numFall)) return false;
        in.ignore(1024, '\n');
        for (size_t i = 0; i < numFall; ++i) {
            FallenHeroRecord fr;
            if (!(in >> fr.level >> fr.kills >> fr.year >> fr.season >> fr.day)) return false;
            in.ignore(1024, '\n');
            std::getline(in, fr.name);
            std::getline(in, fr.roleLabel);
            std::getline(in, fr.namedWeapon);
            tmp.fallenHeroes.push_back(fr);
        }

        size_t numFT = 0;
        if (!(in >> numFT)) return false;
        for (size_t i = 0; i < numFT; ++i) {
            int tInt = 0;
            if (!(in >> tInt)) return false;
            if (i < tmp.families.size()) tmp.families[i].trait = (FamilyTrait)std::max(0, std::min((int)TRAIT_MASON, tInt));
        }
        size_t numDM = 0;
        if (!(in >> numDM)) return false;
        for (size_t i = 0; i < numDM; ++i) {
            int ph = 0, md = 0;
            if (!(in >> ph >> md)) return false;
            if (i < tmp.dungeons.size()) { tmp.dungeons[i].phaseTriggered = std::max(0, ph); tmp.dungeons[i].modifier = std::max(0, std::min(4, md)); }
        }
        size_t numME = 0;
        if (!(in >> numME)) return false;
        for (size_t i = 0; i < numME; ++i) {
            float at = 0.0f, pt = 0.0f;
            int bs = 0, hc = 0;
            if (!(in >> at >> pt >> bs >> hc)) return false;
            if (i < tmp.monsters.size()) {
                tmp.monsters[i].abilityTimer = fmaxf(0.0f, at);
                tmp.monsters[i].poisonTimer = fmaxf(0.0f, pt);
                tmp.monsters[i].isBoss = (bs != 0);
                tmp.monsters[i].hitCounter = std::max(0, hc);
            }
        }
        size_t numNE = 0;
        if (!(in >> numNE)) return false;
        for (size_t i = 0; i < numNE; ++i) {
            int lft = 0;
            float bdt = 0.0f, vt = 0.0f;
            if (!(in >> lft >> bdt >> vt)) return false;
            if (i < tmp.npcs.size()) {
                tmp.npcs[i].lastFoodType = std::max(0, std::min(2, lft));
                tmp.npcs[i].balancedDietTimer = fmaxf(0.0f, bdt);
                tmp.npcs[i].vengeanceTimer = fmaxf(0.0f, vt);
            }
        }
        size_t numExt = 0;
        if (!(in >> numExt)) return false;
        for (size_t i = 0; i < numExt; ++i) {
            int ex = 0, ey = 0, we = 1, wtp = 0;
            float bhp = 120.0f, bmhp = 120.0f;
            if (!(in >> ex >> ey >> we >> bhp >> bmhp >> wtp)) return false;
            if (ex >= 0 && ex < GRID_SIZE && ey >= 0 && ey < GRID_SIZE) {
                tmp.grid[ey][ex].wardEnabled = (we != 0);
                tmp.grid[ey][ex].hp = fmaxf(0.0f, bhp);
                tmp.grid[ey][ex].maxHp = fmaxf(1.0f, bmhp);
                tmp.grid[ey][ex].wtPriority = std::max(0, std::min(2, wtp));
            }
        }
  }
  if (isV15) {
      int atEn = 1;
      if (!(in >> tmp.pricePolicy >> atEn >> tmp.dailyTradeGoldUsed
               >> tmp.econ.dailyUpkeep >> tmp.econ.lastDayUpkeep)) return false;
      tmp.pricePolicy = std::max(0, std::min(2, tmp.pricePolicy));
      tmp.autoTradeEnabled = (atEn != 0);
      tmp.dailyTradeGoldUsed = std::max(0, tmp.dailyTradeGoldUsed);
      tmp.econ.dailyUpkeep = std::max(0, tmp.econ.dailyUpkeep);
      tmp.econ.lastDayUpkeep = std::max(0, tmp.econ.lastDayUpkeep);
      long long numH15Raw = 0;
      if (!(in >> numH15Raw) || numH15Raw < 0 || numH15Raw > 512) return false;
      size_t numH15 = (size_t)numH15Raw;
      size_t keepOffset = (numH15 > tmp.econHistory.size()) ? (numH15 - tmp.econHistory.size()) : 0;
      for (size_t i = 0; i < numH15; ++i) {
          int mNet = 0, upk = 0;
          if (!(in >> mNet >> upk)) return false;
          if (i >= keepOffset && (i - keepOffset) < tmp.econHistory.size()) {
              tmp.econHistory[i - keepOffset].marketNet = mNet;
              tmp.econHistory[i - keepOffset].upkeepExpense = std::max(0, upk);
          }
      }
  }
  if (isV16) {
      int mrInt = 0, carDel = 0;
      if (!(in >> tmp.wagePolicy >> mrInt >> tmp.prosperityScore >> carDel)) return false;
      tmp.wagePolicy = std::max(0, std::min(2, tmp.wagePolicy));
      tmp.marketRegime = (MarketRegime)std::max(0, std::min((int)(MARKET_REGIME_COUNT - 1), mrInt));
      tmp.prosperityScore = std::max(0, std::min(100, tmp.prosperityScore));
      tmp.caravanDeliveredThisCycle = (carDel != 0);
  }
  if (isV17) {
      int tPct = -1;
      if (!(in >> tPct)) return false;
      if (tPct >= 0) SetTaxRatePct(tmp, tPct);
      else tmp.taxRatePct = -1;
  }
  if (isV18) {
      int fogEn = 1;
      std::string fogStr;
      if (!(in >> fogEn >> fogStr)) return false;
      tmp.fogEnabled = (fogEn != 0);
      if ((int)fogStr.size() == GRID_SIZE * GRID_SIZE) {
          for (int fy = 0; fy < GRID_SIZE; ++fy) {
              for (int fx = 0; fx < GRID_SIZE; ++fx) {
                  char c = fogStr[(size_t)(fy * GRID_SIZE + fx)];
                  tmp.fogGrid[fy][fx] = (c == '2') ? 2 : (c == '1' ? 1 : 0);
              }
          }
      } else {
          UpdateFogOfWar(tmp);
      }
  } else {
      tmp.fogEnabled = true;
      UpdateFogOfWar(tmp);
  }
  if (isV19) {
      int bSub = 0;
      if (!(in >> tmp.immigrantProgress >> tmp.adventurerImmigrantProgress
               >> tmp.settlerCharterDays >> bSub >> tmp.emigrationWarningDays
               >> tmp.recentCitizenDeathDays >> tmp.totalBirths >> tmp.totalImmigrants
               >> tmp.totalEmigrants >> tmp.totalMarriages)) return false;
      tmp.immigrantProgress = fmaxf(0.0f, fminf(100.0f, SafeFloat(tmp.immigrantProgress, 0.0f)));
      tmp.adventurerImmigrantProgress = fmaxf(0.0f, fminf(100.0f, SafeFloat(tmp.adventurerImmigrantProgress, 0.0f)));
      tmp.settlerCharterDays = std::max(0, tmp.settlerCharterDays);
      tmp.birthSubsidyEnabled = (bSub != 0);
      tmp.emigrationWarningDays = std::max(0, tmp.emigrationWarningDays);
      tmp.recentCitizenDeathDays = std::max(0, tmp.recentCitizenDeathDays);
      tmp.totalBirths = std::max(0, tmp.totalBirths);
      tmp.totalImmigrants = std::max(0, tmp.totalImmigrants);
      tmp.totalEmigrants = std::max(0, tmp.totalEmigrants);
      tmp.totalMarriages = std::max(0, tmp.totalMarriages);

      size_t numFam19 = 0;
      if (!(in >> numFam19)) return false;
      for (size_t i = 0; i < numFam19; ++i) {
          float bp = 0.0f;
          int bc = 0;
          if (!(in >> bp >> bc)) return false;
          if (i < tmp.families.size()) {
              tmp.families[i].birthProgress = fmaxf(0.0f, fminf(100.0f, SafeFloat(bp, 0.0f)));
              tmp.families[i].birthsCount = std::max(0, bc);
          }
      }
      size_t numNpc19 = 0;
      if (!(in >> numNpc19)) return false;
      for (size_t i = 0; i < numNpc19; ++i) {
          float ad = 26.0f;
          int asInt = (int)AGE_ADULT;
          if (!(in >> ad >> asInt)) return false;
          if (i < tmp.npcs.size()) {
              tmp.npcs[i].ageDays = fmaxf(0.0f, SafeFloat(ad, 26.0f));
              tmp.npcs[i].ageStage = (AgeStage)std::max(0, std::min((int)AGE_ELDER, asInt));
          }
      }
  } else {
      for (auto& n : tmp.npcs) {
          n.ageDays = 26.0f;
          n.ageStage = AGE_ADULT;
      }
  }
  if (isV20) {
      int festInt = 0;
      if (!(in >> festInt >> tmp.festivalDaysLeft >> tmp.festivalCooldownDays
               >> tmp.totalFestivalsHeld >> tmp.totalPatientsCured >> tmp.sanitationDays)) return false;
      tmp.activeFestival = (FestivalType)std::max(0, std::min((int)FESTIVAL_WINTER_SOLSTICE, festInt));
      tmp.festivalDaysLeft = std::max(0, tmp.festivalDaysLeft);
      tmp.festivalCooldownDays = std::max(0, tmp.festivalCooldownDays);
      tmp.totalFestivalsHeld = std::max(0, tmp.totalFestivalsHeld);
      tmp.totalPatientsCured = std::max(0, tmp.totalPatientsCured);
      tmp.sanitationDays = std::max(0, tmp.sanitationDays);

      size_t numNpc20 = 0;
      if (!(in >> numNpc20)) return false;
      for (size_t i = 0; i < numNpc20; ++i) {
          int ptInt = 0, ilInt = 0, ilD = 0;
          float strV = 10.0f;
          if (!(in >> ptInt >> strV >> ilInt >> ilD)) return false;
          if (i < tmp.npcs.size()) {
              tmp.npcs[i].personalTrait = (PersonalTrait)std::max(0, std::min((int)PTRAIT_COUNT - 1, ptInt));
              tmp.npcs[i].stress = fmaxf(0.0f, fminf(100.0f, SafeFloat(strV, 10.0f)));
              tmp.npcs[i].illness = (IllnessType)std::max(0, std::min((int)ILLNESS_WOUND_INFECT, ilInt));
              tmp.npcs[i].illnessDays = std::max(0, ilD);
          }
      }
  } else {
      for (auto& n : tmp.npcs) {
          EnsureNpcPersonalTrait(n);
          n.stress = 10.0f;
          n.illness = ILLNESS_NONE;
          n.illnessDays = 0;
      }
  }
  if (tmp.econHistory.size() > 30) {
      tmp.econHistory.erase(tmp.econHistory.begin(),
                            tmp.econHistory.begin() + (tmp.econHistory.size() - 30));
  }
  // Ensure float values remain finite
  tmp.dayTimer = SafeFloat(tmp.dayTimer, 135.0f);
  tmp.settlementUnrest = fmaxf(0.0f, fminf(100.0f, SafeFloat(tmp.settlementUnrest, 0.0f)));
  SyncFamilyAccountsFromNpcs(tmp);

  gs = tmp;
  return true;
}

// ============================================================================
// M5-4: MULTI-SLOT SAVE MANAGER & 3-SLOT ROLLING AUTOSAVE (T-33)
// ============================================================================
std::string GetSaveSlotPath(int slotId, const std::string& baseDir) {
  std::string prefix = baseDir;
  if (!prefix.empty() && prefix.back() != '/' && prefix.back() != '\\') prefix.push_back('/');
  if (slotId == 0) return prefix + "savegame.dat";
  if (slotId >= 1 && slotId <= 3) return prefix + "saves/slot" + std::to_string(slotId) + ".dat";
  if (slotId >= 4 && slotId <= 6) return prefix + "saves/auto" + std::to_string(slotId - 3) + ".dat";
  return prefix + "savegame.dat";
}

bool SaveGameToSlot(const GameState& gs, int slotId, const std::string& baseDir) {
  return SaveGame(gs, GetSaveSlotPath(slotId, baseDir));
}

static void MoveFileOverwrite(const std::string& src, const std::string& dst) {
  std::error_code ec;
  if (!std::filesystem::exists(src, ec)) return;
  std::filesystem::remove(dst, ec);
  ec.clear();
  std::filesystem::rename(src, dst, ec);
  if (ec) {
    std::error_code ec2;
    std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec2);
    std::filesystem::remove(src, ec2);
  }
}

bool RotateAutoSave(const GameState& gs, const std::string& baseDir) {
  std::string a1 = GetSaveSlotPath(4, baseDir);
  std::string a2 = GetSaveSlotPath(5, baseDir);
  std::string a3 = GetSaveSlotPath(6, baseDir);
  MoveFileOverwrite(a2, a3);
  MoveFileOverwrite(a2 + ".meta", a3 + ".meta");
  MoveFileOverwrite(a1, a2);
  MoveFileOverwrite(a1 + ".meta", a2 + ".meta");
  return SaveGame(gs, a1);
}

SaveSlotInfo InspectSaveFile(const std::string& path, int slotId) {
  SaveSlotInfo info;
  info.slotId = slotId;
  info.isAuto = (slotId >= 4 && slotId <= 6);
  info.path = path;

  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) return info;
  info.exists = true;

  // Fallback filesystem modification timestamp
  auto ftime = std::filesystem::last_write_time(path, ec);
  if (!ec) {
    auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        ftime - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now());
    std::time_t tt = std::chrono::system_clock::to_time_t(sctp);
    info.savedEpoch = (long long)tt;
    char tbuf[32] = {};
    std::tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &tt);
#else
    localtime_r(&tt, &localTm);
#endif
    std::snprintf(tbuf, sizeof(tbuf), "%04d-%02d-%02d %02d:%02d",
                  localTm.tm_year + 1900, localTm.tm_mon + 1, localTm.tm_mday,
                  localTm.tm_hour, localTm.tm_min);
    info.timestampStr = tbuf;
  }

  // Fast path: read sidecar .meta if present
  std::ifstream metaIn(path + ".meta");
  if (metaIn.is_open()) {
    std::string line;
    while (std::getline(metaIn, line)) {
      size_t eq = line.find('=');
      if (eq == std::string::npos) continue;
      std::string k = line.substr(0, eq);
      std::string v = line.substr(eq + 1);
      while (!v.empty() && (v.back() == '\r' || v.back() == '\n')) v.pop_back();
      try {
        if (k == "version") info.schemaVersion = std::stoi(v);
        else if (k == "year") info.year = std::max(1, std::stoi(v));
        else if (k == "season") info.season = std::max(0, std::min(3, std::stoi(v)));
        else if (k == "day") info.day = std::max(1, std::stoi(v));
        else if (k == "sector") info.sector = std::max(1, std::stoi(v));
        else if (k == "biome") info.biome = std::max(0, std::min(4, std::stoi(v)));
        else if (k == "gold") info.gold = std::stoi(v);
        else if (k == "pop") info.population = std::max(0, std::stoi(v));
        else if (k == "explored") info.exploredPct = std::max(0, std::min(100, std::stoi(v)));
        else if (k == "origin") info.lordOrigin = std::max(0, std::min(3, std::stoi(v)));
        else if (k == "ironman") info.ironman = (v == "1");
        else if (k == "epoch") {
          long long ep = std::stoll(v);
          if (ep > 0) info.savedEpoch = ep;
        } else if (k == "timestamp" && !v.empty()) {
          info.timestampStr = v;
        }
      } catch (...) {}
    }
    return info;
  }

  // Fallback for legacy saves without .meta: parse first 6 header lines cleanly
  std::ifstream in(path);
  if (in.is_open()) {
    std::string header;
    if (std::getline(in, header)) {
      if (header.rfind("MEDIEVAL_KEEP_SAVE_V", 0) == 0) {
        try { info.schemaVersion = std::stoi(header.substr(20)); } catch (...) {}
      }
      std::string line1, line2, line3, line4, line5;
      std::getline(in, line1);
      {
        std::istringstream ss1(line1);
        ss1 >> info.gold;
      }
      if (info.schemaVersion >= 7) {
        std::getline(in, line2);
        std::istringstream ss2(line2);
        ss2 >> info.lordOrigin;
      }
      if (info.schemaVersion >= 8) {
        std::getline(in, line3);
        std::istringstream ss3(line3);
        int onb = 0;
        ss3 >> onb >> info.year;
      }
      std::getline(in, line4); // market limits
      std::getline(in, line5); // clock/sector
      {
        std::istringstream ss5(line5);
        float dtTmp = 0.0f;
        int tLv = 1, cSt = 1;
        ss5 >> dtTmp >> info.day >> info.season >> tLv >> cSt >> info.sector;
        info.day = std::max(1, info.day);
        info.season = std::max(0, std::min(3, info.season));
        info.sector = std::max(1, info.sector);
      }
    }
  }
  return info;
}

std::vector<SaveSlotInfo> ListAllSaveSlots(const std::string& baseDir) {
  std::vector<SaveSlotInfo> out;
  out.reserve(SAVE_SLOT_COUNT);
  for (int i = 0; i < SAVE_SLOT_COUNT; ++i) {
    out.push_back(InspectSaveFile(GetSaveSlotPath(i, baseDir), i));
  }
  return out;
}

bool HasAnySaveSlot(const std::string& baseDir) {
  std::error_code ec;
  for (int i = 0; i < SAVE_SLOT_COUNT; ++i) {
    if (std::filesystem::exists(GetSaveSlotPath(i, baseDir), ec)) return true;
  }
  return false;
}

std::string GetLatestSaveSlotPath(const std::string& baseDir) {
  std::vector<SaveSlotInfo> slots = ListAllSaveSlots(baseDir);
  long long bestEpoch = -1;
  std::string bestPath;
  for (const auto& s : slots) {
    if (!s.exists) continue;
    if (bestPath.empty() || s.savedEpoch > bestEpoch) {
      bestEpoch = s.savedEpoch;
      bestPath = s.path;
    }
  }
  return bestPath;
}

bool DeleteSaveSlot(int slotId, const std::string& baseDir) {
  std::string p = GetSaveSlotPath(slotId, baseDir);
  std::error_code ec1, ec2;
  bool removed = std::filesystem::remove(p, ec1);
  std::filesystem::remove(p + ".meta", ec2);
  return removed;
}

