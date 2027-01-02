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
#include "utils.h"
#include "vfx.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace {

bool UpgradeHouseCore(GameState& gs, int x, int y) {
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE) return false;
    Building& b = gs.grid[y][x];
    if (b.type != PEASANT_HUT || b.level >= 3 || b.isRuined) return false;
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
    if (hasMason) woodCost = std::max(5, static_cast<int>(std::round(static_cast<float>(woodCost) * 0.80f)));
    if (gs.gold < goldCost || gs.townFirewood < woodCost) {
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("증축에 골드 " + std::to_string(goldCost) + "g 및 땔감 " + std::to_string(woodCost) + "개가 필요합니다!")
            : ("Requires " + std::to_string(goldCost) + "g and " + std::to_string(woodCost) + " firewood!");
        ShowBanner(gs, msg, GetSemanticBadColor(), 2.5f);
        return false;
    }
    gs.gold -= goldCost;
    gs.townFirewood -= woodCost;
    b.level++;
    b.maxHp += 40.0f;
    b.hp = b.maxHp;
    PlayWorldSfx(SFX_BUILD, Vector2{ static_cast<float>(x), static_cast<float>(y) }, 0.92f);
    SpawnConstructionBurst(gs, Vector2{ static_cast<float>(x), static_cast<float>(y) });
    return true;
}

std::string BuildOutlinerJson(const GameState& gs) {
    int activeQ = 0;
    for (const auto& q : gs.quests) if (q.active && !q.completed) activeQ++;
    int activeDng = 0;
    for (const auto& d : gs.dungeons) if (!d.cleared) activeDng++;
    int guards = 0, militia = 0, mercs = 0;
    for (const auto& n : gs.npcs) {
        if (n.isGuard) guards++;
        if (n.isMilitia) militia++;
        if (n.isHiredMerc) mercs++;
    }
    const char* goalStr = (gs.campaignStage <= 1)
        ? TR("1단계 · 벌목·밭·여관·인구7", "Stage 1 · Wood, Farm, Inn, Pop 7")
        : (gs.campaignStage == 2)
            ? TR("2단계 · 영토Lv2·대장간·던전1", "Stage 2 · Terr Lv2, Smith, 1 Dungeon")
            : (gs.campaignStage == 3)
                ? TR("3단계 · 영토Lv3·모든 던전 정복", "Stage 3 · Terr Lv3, Clear All Dungeons")
                : TR("구역 정복 완료 · 다음 개척지 진출", "Sector Cleared · Advance Frontier");

    std::ostringstream oss;
    oss << "{"
        << "\"citizens\":" << GetCivilianCount(gs) << ",\"citizenCap\":" << GetTerritoryMaxNpcs(gs) << ","
        << "\"housingCap\":" << GetTotalHousingCapacity(gs) << ","
        << "\"adventurers\":" << GetAdventurerCount(gs) << ",\"advCap\":" << GetInnCapacity(gs) << ","
        << "\"families\":" << GetUniqueFamilyIds(gs).size() << ","
        << "\"sick\":" << CountSickCitizens(gs) << ","
        << "\"guards\":" << guards << ",\"militia\":" << militia << ",\"mercs\":" << mercs << ","
        << "\"weather\":\"" << CoreJsonEsc(GetWeatherName(gs.currentWeather)) << "\","
        << "\"biomeShort\":\"" << CoreJsonEsc(GetBiomeShortName(gs.currentBiome)) << "\","
        << "\"campaignStage\":" << gs.campaignStage << ","
        << "\"campaignGoal\":\"" << CoreJsonEsc(goalStr) << "\","
        << "\"activeQuests\":" << activeQ << ",\"parties\":" << gs.parties.size() << ","
        << "\"guildRank\":\"" << CoreJsonEsc(GetGuildRankLabel(GetGuildRankIndex(gs))) << "\","
        << "\"activeDungeons\":" << activeDng << ",\"monsters\":" << gs.monsters.size() << ","
        << "\"holdings\":" << gs.holdings.size() << ",\"caravanActive\":" << (gs.activeCaravan.active ? "true" : "false") << ","
        << "\"festival\":\"" << CoreJsonEsc(GetFestivalName(gs.activeFestival)) << "\","
        << "\"festivalDays\":" << gs.festivalDaysLeft << ","
        << "\"invasionActive\":" << (gs.invasionActive ? "true" : "false") << ","
        << "\"invasionTelegraph\":" << gs.invasionTelegraphDays << ","
        << "\"dramaActive\":" << (gs.activeDrama.active ? "true" : "false") << ","
        << "\"dramaTitle\":\"" << CoreJsonEsc(gs.activeDrama.title) << "\","
        << "\"onboardingStage\":" << gs.onboardingStage << ","
        << "\"onboardingText\":\"" << CoreJsonEsc(gs.onboardingStage > 0 ? GetOnboardingStageText(gs.onboardingStage) : "") << "\","
        << "\"dungeons\":[";
    bool firstD = true;
    for (const auto& d : gs.dungeons) {
        if (!firstD) oss << ",";
        firstD = false;
        bool explored = !gs.fogEnabled || IsTileExplored(gs, d.x, d.y);
        oss << "{\"id\":" << d.id << ",\"name\":\"" << CoreJsonEsc(GetDungeonDisplayName(d))
            << "\",\"tier\":" << d.tier << ",\"x\":" << d.x << ",\"y\":" << d.y
            << ",\"hp\":" << static_cast<int>(d.health)
            << ",\"maxHp\":" << std::max(1, static_cast<int>(d.maxHealth))
            << ",\"explored\":" << (explored ? "true" : "false")
            << ",\"cleared\":" << (d.cleared ? "true" : "false") << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildPopulationJson(const GameState& gs) {
    AttractionBreakdown attr = ComputeSettlementAttraction(gs);
    AdventurerArrivalInfo adv = ComputeAdventurerArrivalInfo(gs);
    std::string festReason;
    bool canFest = CanHostSeasonalFestival(gs, &festReason);
    FestivalType seasonFest = GetCurrentSeasonFestival(gs.currentSeason);

    std::ostringstream oss;
    oss << "{"
        << "\"citizens\":" << GetCivilianCount(gs) << ",\"citizenCap\":" << GetTerritoryMaxNpcs(gs) << ","
        << "\"housingCap\":" << GetTotalHousingCapacity(gs) << ",\"freeBeds\":" << attr.freeBeds << ","
        << "\"avgMood\":" << static_cast<int>(attr.avgCivMood) << ","
        << "\"attraction\":{"
        << "\"base\":" << attr.baseScore << ",\"housing\":" << attr.housingBonus
        << ",\"supply\":" << attr.supplyBonus << ",\"tax\":" << attr.taxEffect
        << ",\"wage\":" << attr.wageEffect << ",\"infra\":" << attr.infraBonus
        << ",\"prosperity\":" << attr.prosperityBonus << ",\"charter\":" << attr.charterBonus
        << ",\"unrest\":" << attr.unrestPenalty << ",\"hazard\":" << attr.hazardPenalty
        << ",\"tragedy\":" << attr.tragedyPenalty << ",\"total\":" << attr.total
        << ",\"dailyRate\":" << static_cast<int>(std::round(attr.dailyProgressRate))
        << ",\"blocker\":\"" << CoreJsonEsc(attr.blockerReason) << "\"},"
        << "\"immProgress\":" << static_cast<int>(gs.immigrantProgress) << ","
        << "\"emigWarning\":" << gs.emigrationWarningDays << ","
        << "\"adv\":{"
        << "\"count\":" << adv.currentCount << ",\"cap\":" << adv.capacity
        << ",\"progress\":" << static_cast<int>(adv.progress)
        << ",\"dailyRate\":" << static_cast<int>(std::round(adv.dailyRate))
        << ",\"status\":\"" << CoreJsonEsc(adv.statusReason) << "\"},"
        << "\"charterDays\":" << gs.settlerCharterDays << ","
        << "\"birthSubsidy\":" << (gs.birthSubsidyEnabled ? "true" : "false") << ","
        << "\"sanitationDays\":" << gs.sanitationDays << ","
        << "\"hasInfirmary\":" << (HasActiveInfirmary(gs) ? "true" : "false") << ","
        << "\"sickCount\":" << CountSickCitizens(gs) << ","
        << "\"activeFestival\":\"" << CoreJsonEsc(GetFestivalName(gs.activeFestival)) << "\","
        << "\"festivalDaysLeft\":" << gs.festivalDaysLeft << ","
        << "\"seasonFestivalName\":\"" << CoreJsonEsc(GetFestivalName(seasonFest)) << "\","
        << "\"seasonFestivalDesc\":\"" << CoreJsonEsc(GetFestivalDesc(seasonFest)) << "\","
        << "\"canHostFestival\":" << (canFest ? "true" : "false") << ","
        << "\"festivalReason\":\"" << CoreJsonEsc(festReason) << "\","
        << "\"totals\":{\"immigrants\":" << gs.totalImmigrants << ",\"births\":" << gs.totalBirths
        << ",\"emigrants\":" << gs.totalEmigrants << ",\"marriages\":" << gs.totalMarriages
        << ",\"cured\":" << gs.totalPatientsCured << ",\"festivals\":" << gs.totalFestivalsHeld << "},"
        << "\"families\":[";

    std::vector<int> fams = GetUniqueFamilyIds(gs);
    bool firstF = true;
    for (int fid : fams) {
        FamilyBirthStatus st = EvaluateFamilyBirthStatus(gs, fid);
        const FamilyAccount* fa = FindFamilyAccount(gs, fid);
        if (!firstF) oss << ",";
        firstF = false;
        oss << "{"
            << "\"id\":" << fid << ",\"surname\":\"" << CoreJsonEsc(st.surname) << "\","
            << "\"trait\":\"" << CoreJsonEsc(fa ? GetFamilyTraitName(fa->trait) : "-") << "\","
            << "\"homeX\":" << st.homeX << ",\"homeY\":" << st.homeY << ","
            << "\"children\":" << st.children << ",\"youths\":" << st.youths
            << ",\"adults\":" << st.adults << ",\"elders\":" << st.elders
            << ",\"total\":" << st.totalMembers << ",\"freeBeds\":" << st.freeBedsInHome << ","
            << "\"mood\":" << static_cast<int>(st.avgMood) << ",\"gold\":" << static_cast<int>(st.treasuryGold) << ","
            << "\"birthProg\":" << static_cast<int>(st.birthProgress) << ","
            << "\"dailyRate\":" << static_cast<int>(std::round(st.dailyRate)) << ","
            << "\"cBed\":" << (st.condHasBed ? "true" : "false") << ","
            << "\"cCouple\":" << (st.condHasCouple ? "true" : "false") << ","
            << "\"cSurv\":" << (st.condSurvivalOk ? "true" : "false") << ","
            << "\"cMood\":" << (st.condMoodWealthOk ? "true" : "false") << ","
            << "\"missing\":\"" << CoreJsonEsc(st.missingReason) << "\","
            << "\"autoUpg\":" << ((fa && fa->autoUpgradeAllowed) ? "true" : "false")
            << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildEconomyJson(const GameState& gs) {
    std::ostringstream oss;
    oss << "{"
        << "\"gold\":" << gs.gold << ",\"prosperity\":" << gs.prosperityScore << ","
        << "\"prosperityTier\":\"" << CoreJsonEsc(GetProsperityTierName(gs.prosperityScore)) << "\","
        << "\"unrest\":" << static_cast<int>(gs.settlementUnrest) << ","
        << "\"taxRatePct\":" << GetEffectiveTaxRatePct(gs) << ","
        << "\"wagePolicy\":" << gs.wagePolicy << ",\"pricePolicy\":" << gs.pricePolicy << ","
        << "\"autoTrade\":" << (gs.autoTradeEnabled ? "true" : "false") << ","
        << "\"globalAutoHouse\":" << (gs.globalAutoHouseUpgrade ? "true" : "false") << ","
        << "\"autoRoster\":" << (gs.autoSeasonalRoster ? "true" : "false") << ","
        << "\"rosterPreset\":" << gs.activeRosterPreset << ","
        << "\"loanDebt\":" << gs.imperialLoanDebt << ","
        << "\"marketRegime\":\"" << CoreJsonEsc(GetMarketRegimeName(gs.marketRegime)) << "\","
        << "\"marketRegimeDesc\":\"" << CoreJsonEsc(GetMarketRegimeDesc(gs.marketRegime)) << "\","
        << "\"dailyTradeUsed\":" << gs.dailyTradeGoldUsed << ","
        << "\"dailyTradeCap\":" << GetDailyTradeLiquidityCap(gs) << ","
        << "\"projectedTax\":" << ComputeProjectedDailyTax(gs) << ","
        << "\"fixedExpenses\":" << ComputeDailyFixedExpenses(gs) << ","
        << "\"localFoodPrice\":" << GetEffectiveLocalFoodPrice(gs) << ","
        << "\"localWoodPrice\":" << GetEffectiveLocalWoodPrice(gs) << ","
        << "\"lastDay\":{"
        << "\"tax\":" << gs.econ.lastDayTax << ",\"service\":" << gs.econ.lastDayService
        << ",\"wages\":" << gs.econ.lastDayWages << ",\"quest\":" << gs.econ.lastDayQuest
        << ",\"marketNet\":" << gs.econ.lastDayMarketNet << ",\"upkeep\":" << gs.econ.lastDayUpkeep
        << ",\"net\":" << gs.econ.lastDayNet << ",\"unpaid\":" << gs.econ.unpaidWageEvents << "},"
        << "\"exchange\":[";

    const char* cNames[4] = {
        TR("식량 (10단위)", "Food (x10)"),
        TR("땔감 (10단위)", "Firewood (x10)"),
        TR("철 무기 (1자루)", "Iron Weapon (x1)"),
        TR("어둠의 핵 (1개)", "Dark Core (x1)")
    };
    int stocks[4] = { gs.townMeat + gs.townPlant, gs.townFirewood, gs.townWeapons, gs.townDarkCore };
    for (int i = 0; i < 4; ++i) {
        int buyP = 0, sellP = 0, trend = 0;
        GetImperialExchangePrices(gs, i, buyP, sellP, trend);
        if (i > 0) oss << ",";
        oss << "{\"id\":" << i << ",\"name\":\"" << CoreJsonEsc(cNames[i])
            << "\",\"stock\":" << stocks[i] << ",\"buy\":" << buyP
            << ",\"sell\":" << sellP << ",\"trend\":" << trend << "}";
    }

    oss << "],\"quotas\":["
        << "{\"id\":0,\"name\":\"" << CoreJsonEsc(TR("고기 수매 한도", "Buy Meat")) << "\",\"val\":" << gs.marketBuyMeatLimit << "},"
        << "{\"id\":1,\"name\":\"" << CoreJsonEsc(TR("고기 판매 한도", "Sell Meat")) << "\",\"val\":" << gs.marketSellMeatLimit << "},"
        << "{\"id\":2,\"name\":\"" << CoreJsonEsc(TR("채소 수매 한도", "Buy Plant")) << "\",\"val\":" << gs.marketBuyPlantLimit << "},"
        << "{\"id\":3,\"name\":\"" << CoreJsonEsc(TR("채소 판매 한도", "Sell Plant")) << "\",\"val\":" << gs.marketSellPlantLimit << "},"
        << "{\"id\":4,\"name\":\"" << CoreJsonEsc(TR("땔감 수매 한도", "Buy Wood")) << "\",\"val\":" << gs.marketBuyFirewoodLimit << "},"
        << "{\"id\":5,\"name\":\"" << CoreJsonEsc(TR("땔감 판매 한도", "Sell Wood")) << "\",\"val\":" << gs.marketSellFirewoodLimit << "},"
        << "{\"id\":6,\"name\":\"" << CoreJsonEsc(TR("어둠의 핵 수매", "Buy Dark Core")) << "\",\"val\":" << gs.marketBuyDarkCoreLimit << "}"
        << "],\"history\":[";

    bool firstH = true;
    for (const auto& sn : gs.econHistory) {
        if (!firstH) oss << ",";
        firstH = false;
        oss << "{\"day\":" << sn.day << ",\"gold\":" << sn.gold
            << ",\"food\":" << sn.food << ",\"wood\":" << sn.firewood
            << ",\"pop\":" << sn.population << ",\"net\":" << sn.netIncome << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildQuestsJson(const GameState& gs) {
    int rankIdx = GetGuildRankIndex(gs);
    std::ostringstream oss;
    oss << "{"
        << "\"bountyLevel\":" << gs.questBountyLevel << ","
        << "\"bountyMult\":" << static_cast<int>(std::round(GetBountyLevelMultiplier(gs.questBountyLevel) * 100.0f)) << ","
        << "\"guildRank\":\"" << CoreJsonEsc(GetGuildRankLabel(rankIdx)) << "\","
        << "\"guildRep\":" << gs.guildReputation << ","
        << "\"guildNext\":" << GetGuildNextRankThreshold(rankIdx) << ","
        << "\"guildPerk\":\"" << CoreJsonEsc(GetGuildRankPerkDesc(rankIdx)) << "\","
        << "\"quests\":[";
    bool firstQ = true;
    for (const auto& q : gs.quests) {
        if (!q.active) continue;
        if (!firstQ) oss << ",";
        firstQ = false;
        std::string assignee = TR("미배정 (모집 중)", "Open");
        if (q.assignedNpcId > 0) {
            int idx = FindNpcById(gs, q.assignedNpcId);
            if (idx >= 0) assignee = gs.npcs[static_cast<size_t>(idx)].name;
        }
        oss << "{\"id\":" << q.id << ",\"title\":\"" << CoreJsonEsc(q.title)
            << "\",\"reward\":" << q.rewardGold << ",\"progress\":" << q.progress
            << ",\"target\":" << q.targetCount << ",\"assignee\":\"" << CoreJsonEsc(assignee)
            << "\",\"completed\":" << (q.completed ? "true" : "false") << "}";
    }
    oss << "],\"parties\":[";
    bool firstP = true;
    for (const auto& p : gs.parties) {
        if (!firstP) oss << ",";
        firstP = false;
        oss << "{\"id\":" << p.id << ",\"name\":\"" << CoreJsonEsc(p.name)
            << "\",\"mission\":\"" << CoreJsonEsc(GetPartyMissionLabel(gs, p))
            << "\",\"golden\":" << (p.hasGoldenSynergy ? "true" : "false")
            << ",\"questsCleared\":" << p.questsCleared << ",\"dungeonsCleared\":" << p.dungeonsCleared
            << ",\"members\":[";
        bool firstM = true;
        for (int mid : p.memberIds) {
            int idx = FindNpcById(gs, mid);
            if (idx < 0) continue;
            const NPC& m = gs.npcs[static_cast<size_t>(idx)];
            if (!firstM) oss << ",";
            firstM = false;
            oss << "{\"id\":" << m.id << ",\"name\":\"" << CoreJsonEsc(m.name)
                << "\",\"cls\":\"" << CoreJsonEsc(GetAdventurerClassShortName(m.advClass))
                << "\",\"lv\":" << m.adventurerLevel << ",\"hp\":" << static_cast<int>(m.health)
                << ",\"maxHp\":" << static_cast<int>(GetAdventurerMaxHp(m)) << "}";
        }
        oss << "]}";
    }
    oss << "],\"dungeons\":[";
    bool firstD = true;
    for (const auto& d : gs.dungeons) {
        if (d.cleared) continue;
        if (!firstD) oss << ",";
        firstD = false;
        oss << "{\"id\":" << d.id << ",\"name\":\"" << CoreJsonEsc(GetDungeonDisplayName(d))
            << "\",\"tier\":" << d.tier << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildMilitaryJson(const GameState& gs) {
    FormationStats fs = GetFormationStats(gs.formation);
    int guards = 0, militia = 0, mercs = 0;
    int totalRepairCost = 0;
    for (const auto& n : gs.npcs) {
        if (n.isGuard) guards++;
        if (n.isMilitia) militia++;
        if (n.isHiredMerc) mercs++;
        if (n.isGuard || n.isMilitia || n.isLord) totalRepairCost += ComputeNpcTotalRepairCost(n);
    }

    std::ostringstream oss;
    oss << "{"
        << "\"militia\":" << militia << ",\"guards\":" << guards << ",\"mercs\":" << mercs << ","
        << "\"formation\":" << static_cast<int>(gs.formation) << ","
        << "\"formationName\":\"" << CoreJsonEsc(GetFormationName(gs.formation)) << "\","
        << "\"atkMult\":" << static_cast<int>(std::round(fs.atkMult * 100.0f)) << ","
        << "\"dmgMult\":" << static_cast<int>(std::round(fs.dmgTakenMult * 100.0f)) << ","
        << "\"spdMult\":" << static_cast<int>(std::round(fs.speedMult * 100.0f)) << ","
        << "\"flankImmune\":" << (fs.flankImmune ? "true" : "false") << ","
        << "\"lordOrigin\":\"" << CoreJsonEsc(GetLordOriginName(gs.lordOrigin)) << "\","
        << "\"lordPassive\":\"" << CoreJsonEsc(GetLordOriginPassiveDesc(gs.lordOrigin)) << "\","
        << "\"lordSkill\":\"" << CoreJsonEsc(GetLordOriginSkillName(gs.lordOrigin)) << "\","
        << "\"lordDeployed\":" << (gs.lordDeployed ? "true" : "false") << ","
        << "\"lordWounded\":" << gs.lordWoundedDays << ","
        << "\"lordCooldown\":" << static_cast<int>(gs.lordSkillCooldown) << ","
        << "\"invasionActive\":" << (gs.invasionActive ? "true" : "false") << ","
        << "\"invasionWave\":" << gs.invasionWave << ",\"invasionsRepelled\":" << gs.invasionsRepelled << ","
        << "\"garrisonRepairCost\":" << totalRepairCost << ","
        << "\"mercFee\":" << GetEffectiveMercFee(gs) << ","
        << "\"pension\":" << (gs.bereavementPension ? "true" : "false") << ","
        << "\"drillmasters\":" << gs.veteranDrillmasters << ","
        << "\"hireable\":[";

    bool firstA = true;
    for (const auto& n : gs.npcs) {
        if (!n.isAdventurer || n.isHiredMerc) continue;
        if (!firstA) oss << ",";
        firstA = false;
        oss << "{\"id\":" << n.id << ",\"name\":\"" << CoreJsonEsc(n.name)
            << "\",\"cls\":\"" << CoreJsonEsc(GetAdventurerClassShortName(n.advClass))
            << "\",\"lv\":" << n.adventurerLevel << "}";
    }
    oss << "],\"heirlooms\":[";
    bool firstH = true;
    for (const auto& h : gs.heirlooms) {
        if (!firstH) oss << ",";
        firstH = false;
        oss << "{\"id\":" << h.id << ",\"title\":\"" << CoreJsonEsc(h.title)
            << "\",\"owner\":\"" << CoreJsonEsc(h.originalOwner)
            << "\",\"trait\":\"" << CoreJsonEsc(GetNamedTraitName(h.namedTrait))
            << "\",\"tier\":" << h.weaponTier << ",\"enhance\":" << h.enhanceLevel
            << ",\"kills\":" << h.kills << ",\"price\":" << GetHeirloomAuctionPrice(h) << "}";
    }
    oss << "],\"fallen\":[";
    bool firstF = true;
    for (const auto& f : gs.fallenHeroes) {
        if (!firstF) oss << ",";
        firstF = false;
        oss << "{\"name\":\"" << CoreJsonEsc(f.name) << "\",\"role\":\"" << CoreJsonEsc(f.roleLabel)
            << "\",\"lv\":" << f.level << ",\"kills\":" << f.kills << ",\"year\":" << f.year << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildCampaignJson(const GameState& gs) {
    bool canAdvance = (gs.campaignStage >= 4);
    std::ostringstream oss;
    oss << "{"
        << "\"sector\":" << gs.frontierSector << ",\"stage\":" << gs.campaignStage << ","
        << "\"territoryLevel\":" << gs.territoryLevel << ","
        << "\"biome\":\"" << CoreJsonEsc(GetBiomeName(gs.currentBiome)) << "\","
        << "\"biomeDesc\":\"" << CoreJsonEsc(GetBiomeEffectDesc(gs.currentBiome)) << "\","
        << "\"exploredPct\":" << GetFogExploredPct(gs) << ","
        << "\"canAdvance\":" << (canAdvance ? "true" : "false") << ","
        << "\"supplyFocus\":" << static_cast<int>(gs.supplyFocus) << ","
        << "\"supplyFocusName\":\"" << CoreJsonEsc(GetSupplyFocusName(gs.supplyFocus)) << "\","
        << "\"caravanEscort\":" << (gs.caravanEscort ? "true" : "false") << ","
        << "\"caravansArrived\":" << gs.totalCaravansArrived << ","
        << "\"caravansRaided\":" << gs.totalCaravansRaided << ","
        << "\"activeEdictsCount\":" << CountActiveEdicts(gs) << ","
        << "\"holdings\":[";
    for (size_t i = 0; i < gs.holdings.size(); ++i) {
        const auto& h = gs.holdings[i];
        if (i > 0) oss << ",";
        oss << "{\"idx\":" << i << ",\"sector\":" << h.sector
            << ",\"biome\":\"" << CoreJsonEsc(GetBiomeShortName(h.biome))
            << "\",\"pop\":" << h.population << ",\"food\":" << h.dailyFood
            << ",\"wood\":" << h.dailyWood << ",\"gold\":" << h.dailyGold << "}";
    }
    oss << "],\"factions\":[";
    for (int f = 0; f < FACTION_COUNT; ++f) {
        if (f > 0) oss << ",";
        oss << "{\"id\":" << f << ",\"name\":\"" << CoreJsonEsc(GetFactionName(static_cast<FactionId>(f)))
            << "\",\"rep\":" << gs.factionRep[f]
            << ",\"bonus\":\"" << CoreJsonEsc(GetFactionBonusDesc(static_cast<FactionId>(f))) << "\"}";
    }
    oss << "],\"edicts\":[";
    for (int e = 0; e < EDICT_COUNT; ++e) {
        if (e > 0) oss << ",";
        oss << "{\"id\":" << e << ",\"name\":\"" << CoreJsonEsc(GetEdictName(static_cast<EdictType>(e)))
            << "\",\"desc\":\"" << CoreJsonEsc(GetEdictDesc(static_cast<EdictType>(e)))
            << "\",\"active\":" << (gs.activeEdicts[e] ? "true" : "false") << "}";
    }
    oss << "],\"endings\":[";
    for (int e = 1; e <= 4; ++e) {
        EndingType et = static_cast<EndingType>(e);
        if (e > 1) oss << ",";
        oss << "{\"id\":" << e << ",\"title\":\"" << CoreJsonEsc(GetEndingTitle(et))
            << "\",\"desc\":\"" << CoreJsonEsc(GetEndingDesc(et))
            << "\",\"qualified\":" << (IsEndingQualified(gs, et) ? "true" : "false")
            << ",\"achieved\":" << (gs.achievedEnding == et ? "true" : "false") << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildChronicleJson(const GameState& gs) {
    std::ostringstream oss;
    oss << "{\"fallenCount\":" << gs.fallenHeroesCount
        << ",\"monstersKilled\":" << gs.totalMonstersKilled
        << ",\"entries\":[";
    bool first = true;
    for (int i = static_cast<int>(gs.chronicle.size()) - 1; i >= 0; --i) {
        const auto& e = gs.chronicle[static_cast<size_t>(i)];
        if (!first) oss << ",";
        first = false;
        oss << "{\"id\":" << e.id << ",\"year\":" << e.year
            << ",\"season\":\"" << CoreJsonEsc(GetSeasonName(static_cast<Season>(std::clamp(e.season, 0, 3))))
            << "\",\"day\":" << e.day << ",\"cat\":" << e.category
            << ",\"text\":\"" << CoreJsonEsc(e.text)
            << "\",\"fx\":" << e.focusX << ",\"fy\":" << e.focusY << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildTownHallJson(const GameState& gs) {
    const EconomyConfig& ec = GetConfig().economy;
    bool flags[4] = { gs.researchSowing, gs.researchTax, gs.researchPlow, gs.researchInsulation };
    int costs[4] = {
        GetEffectiveResearchCost(gs, ec.researchSowingCost),
        GetEffectiveResearchCost(gs, ec.researchTaxCost),
        GetEffectiveResearchCost(gs, ec.researchPlowCost),
        GetEffectiveResearchCost(gs, ec.researchInsulationCost)
    };
    const char* names[4] = {
        TR("파종 도구 개량", "Sowing Tools"),
        TR("왕실 세법 공포", "Royal Tax Decrees"),
        TR("비옥한 쟁기질", "Rich Plowing"),
        TR("동계 방한 단열", "Winter Insulation")
    };
    const char* descs[4] = {
        TR("밭 파종 속도 1.5배 가속", "Farmers sow 1.5x faster"),
        TR("일일 징수 세수 1.2배 증가", "Daily tax yields 1.2x"),
        TR("작물 자가 성장 시간 20% 단축", "Crops grow 20% faster"),
        TR("겨울 체온 감소 -30% · 부패 -60%", "Winter chill -30% · Spoilage -60%")
    };
    int expandCost = (gs.territoryLevel == 1) ? 500 : ((gs.territoryLevel == 2) ? 1000 : 0);

    std::ostringstream oss;
    oss << "{"
        << "\"territoryLevel\":" << gs.territoryLevel << ",\"expandCost\":" << expandCost << ","
        << "\"lordWounded\":" << gs.lordWoundedDays << ",\"lordTriaged\":" << (gs.lordTriagedThisWound ? "true" : "false") << ","
        << "\"loanDebt\":" << gs.imperialLoanDebt << ","
        << "\"research\":[";
    for (int i = 0; i < 4; ++i) {
        if (i > 0) oss << ",";
        oss << "{\"id\":" << i << ",\"name\":\"" << CoreJsonEsc(names[i])
            << "\",\"desc\":\"" << CoreJsonEsc(descs[i])
            << "\",\"cost\":" << costs[i] << ",\"done\":" << (flags[i] ? "true" : "false") << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string BuildDramaJson(const GameState& gs) {
    std::ostringstream oss;
    oss << "{"
        << "\"active\":" << (gs.activeDrama.active ? "true" : "false") << ","
        << "\"title\":\"" << CoreJsonEsc(gs.activeDrama.title) << "\","
        << "\"desc\":\"" << CoreJsonEsc(gs.activeDrama.desc) << "\","
        << "\"optA\":\"" << CoreJsonEsc(gs.activeDrama.optALabel) << "\","
        << "\"optB\":\"" << CoreJsonEsc(gs.activeDrama.optBLabel) << "\""
        << "}";
    return oss.str();
}

std::string BuildSavesJson() {
    std::vector<SaveSlotInfo> slots = ListAllSaveSlots("");
    bool hasAny = HasAnySaveSlot("");
    std::string latestPath = GetLatestSaveSlotPath("");
    std::ostringstream oss;
    oss << "{"
        << "\"hasAny\":" << (hasAny ? "true" : "false") << ","
        << "\"activeMods\":" << GetActiveModCount() << ","
        << "\"latestPath\":\"" << CoreJsonEsc(latestPath) << "\","
        << "\"slots\":[";
    for (size_t i = 0; i < slots.size(); ++i) {
        const auto& s = slots[i];
        if (i > 0) oss << ",";
        oss << "{"
            << "\"slotId\":" << s.slotId << ","
            << "\"isAuto\":" << (s.isAuto ? "true" : "false") << ","
            << "\"exists\":" << (s.exists ? "true" : "false") << ","
            << "\"ironman\":" << (s.ironman ? "true" : "false") << ","
            << "\"schema\":" << s.schemaVersion << ","
            << "\"year\":" << s.year << ","
            << "\"season\":\"" << CoreJsonEsc(GetSeasonName(static_cast<Season>(std::clamp(s.season, 0, 3)))) << "\","
            << "\"day\":" << s.day << ","
            << "\"sector\":" << s.sector << ","
            << "\"biome\":\"" << CoreJsonEsc(GetBiomeShortName(static_cast<BiomeType>(std::clamp(s.biome, 0, 4)))) << "\","
            << "\"gold\":" << s.gold << ","
            << "\"pop\":" << s.population << ","
            << "\"exploredPct\":" << s.exploredPct << ","
            << "\"origin\":\"" << CoreJsonEsc(GetLordOriginShortName(static_cast<LordOrigin>(std::clamp(s.lordOrigin, 0, 3)))) << "\","
            << "\"timestamp\":\"" << CoreJsonEsc(s.timestampStr) << "\""
            << "}";
    }
    oss << "]}";
    return oss.str();
}

} // namespace

extern "C" {

CORE_API int32_t Core_GetPanelJson(void* ctx, const char* panelNameUtf8, int32_t a1, int32_t a2,
                                   char* outBuf, int32_t bufSize) {
    (void)a1; (void)a2;
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !panelNameUtf8) return 0;

    std::string name(panelNameUtf8);
    std::string json = "{}";
    if (name == "outliner")        json = BuildOutlinerJson(c->gs);
    else if (name == "population") json = BuildPopulationJson(c->gs);
    else if (name == "economy")    json = BuildEconomyJson(c->gs);
    else if (name == "plaza")      json = BuildEconomyJson(c->gs);
    else if (name == "quests")     json = BuildQuestsJson(c->gs);
    else if (name == "military")   json = BuildMilitaryJson(c->gs);
    else if (name == "campaign")   json = BuildCampaignJson(c->gs);
    else if (name == "chronicle")  json = BuildChronicleJson(c->gs);
    else if (name == "townhall")   json = BuildTownHallJson(c->gs);
    else if (name == "drama")      json = BuildDramaJson(c->gs);
    else if (name == "saves")      json = BuildSavesJson();

    return CoreCopyStr(json, outBuf, bufSize);
}

CORE_API int32_t Core_ExecAction(void* ctx, const char* actionUtf8, int32_t a1, int32_t a2, int32_t a3) {
    auto* c = static_cast<CoreContext*>(ctx);
    if (!c || !actionUtf8) return 0;
    GameState& gs = c->gs;
    std::string act(actionUtf8);

    // --- Population & M6 ---
    if (act == "settler_charter")       return ActivateSettlerCharter(gs) ? 1 : 0;
    if (act == "toggle_birth_subsidy")  { ToggleBirthSubsidy(gs); return gs.birthSubsidyEnabled ? 1 : 0; }
    if (act == "emergency_sanitation")  return TriggerEmergencySanitation(gs) ? 1 : 0;
    if (act == "host_festival")         return HostSeasonalFestival(gs) ? 1 : 0;
    if (act == "toggle_family_auto")    {
        if (FamilyAccount* fa = FindFamilyAccount(gs, a1)) {
            fa->autoUpgradeAllowed = !fa->autoUpgradeAllowed;
            PlayUiSfx(SFX_UI_CLICK);
            return fa->autoUpgradeAllowed ? 1 : 0;
        }
        return 0;
    }

    // --- Economy & Plaza ---
    if (act == "set_tax")               { SetTaxRatePct(gs, a1); return GetEffectiveTaxRatePct(gs); }
    if (act == "set_wage")              { gs.wagePolicy = std::clamp(a1, 0, 2); PlayUiSfx(SFX_UI_CLICK); return 1; }
    if (act == "set_price")             { gs.pricePolicy = std::clamp(a1, 0, 2); PlayUiSfx(SFX_UI_CLICK); return 1; }
    if (act == "toggle_autotrade")      { gs.autoTradeEnabled = !gs.autoTradeEnabled; PlayUiSfx(SFX_UI_CLICK); return gs.autoTradeEnabled ? 1 : 0; }
    if (act == "toggle_auto_house")     { gs.globalAutoHouseUpgrade = !gs.globalAutoHouseUpgrade; PlayUiSfx(SFX_UI_CLICK); return gs.globalAutoHouseUpgrade ? 1 : 0; }
    if (act == "toggle_auto_roster")    { gs.autoSeasonalRoster = !gs.autoSeasonalRoster; PlayUiSfx(SFX_UI_CLICK); return gs.autoSeasonalRoster ? 1 : 0; }
    if (act == "apply_roster_preset")   return ApplySeasonalRosterPreset(gs, a1);
    if (act == "imperial_trade")        return ExecuteImperialTrade(gs, a1, a2 != 0, false) ? 1 : 0;
    if (act == "issue_bond")            return IssueImperialBond(gs) ? 1 : 0;
    if (act == "repay_loan")            return RepayImperialLoan(gs, a1 > 0 ? a1 : 100) ? 1 : 0;
    if (act == "adjust_quota") {
        int* targets[7] = {
            &gs.marketBuyMeatLimit, &gs.marketSellMeatLimit,
            &gs.marketBuyPlantLimit, &gs.marketSellPlantLimit,
            &gs.marketBuyFirewoodLimit, &gs.marketSellFirewoodLimit,
            &gs.marketBuyDarkCoreLimit
        };
        if (a1 >= 0 && a1 < 7) {
            *targets[a1] = std::clamp(*targets[a1] + a2, 0, 50);
            PlayUiSfx(SFX_UI_CLICK, 0.7f);
            return *targets[a1];
        }
        return 0;
    }

    // --- Town Hall ---
    if (act == "buy_research") {
        const EconomyConfig& ec = GetConfig().economy;
        int costs[4] = {
            GetEffectiveResearchCost(gs, ec.researchSowingCost),
            GetEffectiveResearchCost(gs, ec.researchTaxCost),
            GetEffectiveResearchCost(gs, ec.researchPlowCost),
            GetEffectiveResearchCost(gs, ec.researchInsulationCost)
        };
        bool* flags[4] = { &gs.researchSowing, &gs.researchTax, &gs.researchPlow, &gs.researchInsulation };
        if (a1 < 0 || a1 >= 4 || *flags[a1]) return 0;
        if (gs.gold < costs[a1]) {
            ShowBanner(gs, TR("연구를 위한 골드가 부족합니다!", "Not enough gold for research!"), GetSemanticBadColor(), 2.5f);
            return 0;
        }
        gs.gold -= costs[a1];
        *flags[a1] = true;
        PlayUiSfx(SFX_LEVELUP, 0.85f);
        return 1;
    }
    if (act == "expand_territory")      return ExpandTerritory(gs) ? 1 : 0;
    if (act == "triage_lord")           return TriageWoundedLord(gs) ? 1 : 0;

    // --- Quests & Guild ---
    if (act == "post_quest") {
        int qt = std::clamp(a1, 0, static_cast<int>(QUEST_DEFEND_INVASION));
        return PostQuest(gs, static_cast<QuestType>(qt), GetBountyLevelMultiplier(gs.questBountyLevel)) > 0 ? 1 : 0;
    }
    if (act == "cycle_bounty")          { gs.questBountyLevel = (gs.questBountyLevel + 1) % 3; PlayUiSfx(SFX_UI_CLICK); return gs.questBountyLevel; }
    if (act == "dispatch_party")        return DispatchPartyToDungeon(gs, a1, a2) ? 1 : 0;
    if (act == "recall_party")          return RecallPartyToTown(gs, a1) ? 1 : 0;

    // --- Military & Heirlooms ---
    if (act == "hire_merc") {
        int idx = FindNpcById(gs, a1);
        return (idx >= 0 && HireAdventurerMerc(gs, idx)) ? 1 : 0;
    }
    if (act == "repair_garrison")       return RepairAllGarrisonGear(gs);
    if (act == "auction_heirloom")      return AuctionHeirloom(gs, a1) ? 1 : 0;
    if (act == "bestow_heirloom")       return BestowHeirloom(gs, a1, -1) ? 1 : 0;
    if (act == "toggle_pension")        { gs.bereavementPension = !gs.bereavementPension; PlayUiSfx(SFX_UI_CLICK); return gs.bereavementPension ? 1 : 0; }

    // --- Campaign & Diplomacy ---
    if (act == "advance_sector")        { if (gs.campaignStage >= 4) { AdvanceToNextFrontierSector(gs); return 1; } return 0; }
    if (act == "invest_holding")        return InvestInHolding(gs, a1) ? 1 : 0;
    if (act == "set_supply_focus")      { gs.supplyFocus = static_cast<SupplyFocus>(std::clamp(a1, 0, 3)); PlayUiSfx(SFX_UI_CLICK); return 1; }
    if (act == "toggle_caravan_escort") { gs.caravanEscort = !gs.caravanEscort; PlayUiSfx(SFX_UI_CLICK); return gs.caravanEscort ? 1 : 0; }
    if (act == "toggle_edict")          return ToggleEdict(gs, static_cast<EdictType>(std::clamp(a1, 0, EDICT_COUNT - 1))) ? 1 : 0;
    if (act == "claim_ending")          return ClaimEndingDestiny(gs, static_cast<EndingType>(std::clamp(a1, 1, 4))) ? 1 : 0;

    // --- Inspect Building / Tile / NPC Actions ---
    if (act == "upgrade_house")         return UpgradeHouseCore(gs, a1, a2) ? 1 : 0;
    if (act == "install_backyard")      return InstallHouseBackyard(gs, a1, a2, static_cast<BackyardType>(std::clamp(a3, 1, 3))) ? 1 : 0;
    if (act == "toggle_house_auto") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE) {
            gs.grid[a2][a1].autoUpgradeAllowed = !gs.grid[a2][a1].autoUpgradeAllowed;
            PlayUiSfx(SFX_UI_CLICK);
            return gs.grid[a2][a1].autoUpgradeAllowed ? 1 : 0;
        }
        return 0;
    }
    if (act == "set_workplace_workers") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE) {
            gs.grid[a2][a1].maxWorkers = std::clamp(a3, 0, 6);
            PlayUiSfx(SFX_UI_CLICK, 0.75f);
            return gs.grid[a2][a1].maxWorkers;
        }
        return 0;
    }
    if (act == "cycle_workplace_family") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE) {
            Building& wp = gs.grid[a2][a1];
            std::vector<int> fams = GetUniqueFamilyIds(gs);
            if (fams.empty()) wp.assignedFamilyId = 0;
            else {
                auto it = std::find(fams.begin(), fams.end(), wp.assignedFamilyId);
                if (it == fams.end()) wp.assignedFamilyId = fams[0];
                else if (it + 1 == fams.end()) wp.assignedFamilyId = 0;
                else wp.assignedFamilyId = *(it + 1);
            }
            PlayUiSfx(SFX_UI_CLICK);
            return wp.assignedFamilyId;
        }
        return 0;
    }
    if (act == "toggle_workplace_pin") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE) {
            gs.grid[a2][a1].rosterPinned = !gs.grid[a2][a1].rosterPinned;
            PlayUiSfx(SFX_UI_CLICK);
            return gs.grid[a2][a1].rosterPinned ? 1 : 0;
        }
        return 0;
    }
    if (act == "queue_smith") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE && gs.grid[a2][a1].type == BLACKSMITH) {
            Building& wp = gs.grid[a2][a1];
            if (a3 == 0) wp.craftQueueIron++;
            else if (a3 == 1) wp.craftQueueRunic++;
            else if (a3 == 2) wp.craftQueueIronArmor++;
            else if (a3 == 3) wp.craftQueueRunicArmor++;
            else if (a3 == 10 && wp.craftQueueIron > 0) wp.craftQueueIron--;
            else if (a3 == 11 && wp.craftQueueRunic > 0) wp.craftQueueRunic--;
            else if (a3 == 12 && wp.craftQueueIronArmor > 0) wp.craftQueueIronArmor--;
            else if (a3 == 13 && wp.craftQueueRunicArmor > 0) wp.craftQueueRunicArmor--;
            PlayUiSfx(SFX_UI_CLICK, 0.8f);
            return 1;
        }
        return 0;
    }
    if (act == "toggle_smith_auto") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE && gs.grid[a2][a1].type == BLACKSMITH) {
            gs.grid[a2][a1].autoCraftIron = !gs.grid[a2][a1].autoCraftIron;
            PlayUiSfx(SFX_UI_CLICK);
            return gs.grid[a2][a1].autoCraftIron ? 1 : 0;
        }
        return 0;
    }
    if (act == "cycle_wt_prio") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE && gs.grid[a2][a1].type == WATCHTOWER) {
            gs.grid[a2][a1].wtPriority = (gs.grid[a2][a1].wtPriority + 1) % 3;
            PlayUiSfx(SFX_UI_CLICK);
            return gs.grid[a2][a1].wtPriority;
        }
        return 0;
    }
    if (act == "cycle_ward_mode") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE && gs.grid[a2][a1].type == WARD_PYLON) {
            gs.grid[a2][a1].wardMode = static_cast<WardMode>((static_cast<int>(gs.grid[a2][a1].wardMode) + 1) % 3);
            PlayUiSfx(SFX_UI_CLICK);
            return static_cast<int>(gs.grid[a2][a1].wardMode);
        }
        return 0;
    }
    if (act == "toggle_ward_enabled") {
        if (a1 >= 0 && a1 < GRID_SIZE && a2 >= 0 && a2 < GRID_SIZE && gs.grid[a2][a1].type == WARD_PYLON) {
            gs.grid[a2][a1].wardEnabled = !gs.grid[a2][a1].wardEnabled;
            PlayUiSfx(SFX_UI_CLICK);
            return gs.grid[a2][a1].wardEnabled ? 1 : 0;
        }
        return 0;
    }
    if (act == "refuel_ward")           return RefuelWardPylon(gs, a1, a2) ? 1 : 0;
    if (act == "restore_ruin")          return RestoreRuinedBuilding(gs, a1, a2) ? 1 : 0;
    if (act == "repair_npc")            { int idx = FindNpcById(gs, a1); return (idx >= 0 && RepairNpcEquipment(gs, idx, true)) ? 1 : 0; }
    if (act == "enhance_npc")           { int idx = FindNpcById(gs, a1); return (idx >= 0 && EnhanceNpcWeaponDirect(gs, idx, true)) ? 1 : 0; }
    if (act == "enchant_npc")           { int idx = FindNpcById(gs, a1); return (idx >= 0 && EnchantNpcWeapon(gs, idx, a2)) ? 1 : 0; }
    if (act == "resolve_drama")         return ResolveDramaEvent(gs, a1 != 0) ? 1 : 0;

    // --- Save / Load 7-Slot Manager & Mods ---
    if (act == "save_slot") {
        bool ok = SaveGameToSlot(gs, a1, "");
        if (ok) {
            c->ui.hasSaveFile = true;
            PlayUiSfx(SFX_GOLD, 0.8f);
            ShowBanner(gs, TR("저장 완료 (Save V20)", "Game Saved (Save V20)"), COLOR_SURPLUS, 2.2f);
        }
        return ok ? 1 : 0;
    }
    if (act == "load_slot") {
        bool ok = LoadGame(gs, GetSaveSlotPath(a1, ""));
        if (ok) {
            c->timers = SimulationTimers{};
            PlayUiSfx(SFX_LEVELUP, 0.85f);
            ShowBanner(gs, TR("세이브 불러오기 완료!", "Save Loaded!"), COLOR_GOLD, 2.2f);
        }
        return ok ? 1 : 0;
    }
    if (act == "load_latest") {
        std::string p = GetLatestSaveSlotPath("");
        if (p.empty()) return 0;
        bool ok = LoadGame(gs, p);
        if (ok) {
            c->timers = SimulationTimers{};
            PlayUiSfx(SFX_LEVELUP, 0.85f);
        }
        return ok ? 1 : 0;
    }
    if (act == "delete_slot") {
        bool ok = DeleteSaveSlot(a1, "");
        if (ok) PlayUiSfx(SFX_UI_CLICK, 0.8f);
        return ok ? 1 : 0;
    }
    if (act == "rotate_autosave")       return RotateAutoSave(gs, "") ? 1 : 0;

    return 0;
}

} // extern "C"
