#include "settlement_systems.h"
#include "audio.h"
#include "config.h"
#include "constants.h"
#include "loc.h"
#include "military.h"
#include "utils.h"
#include "vfx.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

bool InstallHouseBackyard(GameState &gs, int x, int y, BackyardType bt) {
  if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE || bt == BACKYARD_NONE)
    return false;
  Building &b = gs.grid[y][x];
  if (b.type != PEASANT_HUT || b.level < 2)
    return false;
  if (b.backyard == bt) {
    ShowBanner(gs,
               TR("이미 동일한 뒤뜰 확장이 설치되어 있습니다.",
                  "That backyard extension is already installed."),
               COLOR_GOLD, 2.0f);
    return false;
  }
  const BuildingConfig &bc = GetConfig().buildings;
  if (gs.gold < bc.backyardCostGold || gs.townFirewood < bc.backyardCostWood) {
    std::string msg =
        (GetLanguage() == LANG_KO)
            ? ("부업 설치에 " + std::to_string(bc.backyardCostGold) +
               "g 및 땔감 " + std::to_string(bc.backyardCostWood) +
               "개가 필요합니다!")
            : ("Need " + std::to_string(bc.backyardCostGold) + "g & " +
               std::to_string(bc.backyardCostWood) + " Wood for Backyard!");
    ShowBanner(gs, msg, COLOR_HEALTH, 2.5f);
    return false;
  }
  gs.gold -= bc.backyardCostGold;
  gs.townFirewood -= bc.backyardCostWood;
  b.backyard = bt;
  b.backyardTimer = 0.0f;
  std::string msg =
      (GetLanguage() == LANG_KO)
          ? (std::string("민가 뒷마당 부업 설치 완료: ") + GetBackyardName(bt))
          : (std::string("Backyard extension built: ") + GetBackyardName(bt));
  ShowBanner(gs, msg, COLOR_MOOD, 3.0f);
  return true;
}


bool ExpandTerritory(GameState &gs) {
  const EconomyConfig &ec = GetConfig().economy;
  float crownPen = (gs.factionRep[FACTION_CROWN] < 30) ? 1.25f : 1.0f;
  int costLv2 = (int)roundf((float)ec.expandLv2Cost * crownPen);
  int costLv3 = (int)roundf((float)ec.expandLv3Cost * crownPen);
  if (gs.territoryLevel == 1) {
    if (gs.gold >= costLv2) {
      gs.gold -= costLv2;
      gs.territoryLevel = 2;
      AdjustFactionRep(gs, FACTION_CROWN, 4);
      UpdateFogOfWar(gs);
      PlayUiSfx(SFX_LEVELUP, 0.85f);
      TriggerCameraShake(3.2f);
      ShowBanner(gs,
                 TR("영토 확장: 안전 지대가 Lv 2로 넓어졌습니다!",
                    "Territory expanded to Lv 2!"),
                 COLOR_WARMTH, 3.5f);
      return true;
    }
    std::string msg =
        (GetLanguage() == LANG_KO)
            ? ("금고 부족: 영토 확장에 " + std::to_string(costLv2) +
               "g가 필요합니다!")
            : ("Expansion requires " + std::to_string(costLv2) + "g!");
    ShowBanner(gs, msg, COLOR_HEALTH, 2.5f);
    return false;
  }
  if (gs.territoryLevel == 2) {
    if (gs.gold >= costLv3) {
      gs.gold -= costLv3;
      gs.territoryLevel = 3;
      AdjustFactionRep(gs, FACTION_CROWN, 6);
      UpdateFogOfWar(gs);
      PlayUiSfx(SFX_LEVELUP, 0.85f);
      TriggerCameraShake(3.2f);
      ShowBanner(gs,
                 TR("영토 확장: 모든 접경 구역(Lv 3)이 해방되었습니다!",
                    "All frontier lands unlocked (Lv 3)!"),
                 COLOR_WARMTH, 3.5f);
      return true;
    }
    std::string msg =
        (GetLanguage() == LANG_KO)
            ? ("금고 부족: 영토 확장에 " + std::to_string(costLv3) +
               "g가 필요합니다!")
            : ("Expansion requires " + std::to_string(costLv3) + "g!");
    ShowBanner(gs, msg, COLOR_HEALTH, 2.5f);
    return false;
  }
  ShowBanner(gs,
             TR("이미 영토가 최대 단계(Lv 3)입니다.",
                "Territory is already at max Lv 3."),
             COLOR_GOLD, 2.0f);
  return false;
}

int GetEffectiveMarketPrice(const GameState &gs, int basePrice,
                            int currentStock, int targetStock, bool isFood,
                            bool isFirewood, bool isTownBuying) {
  int price = GetDynamicMarketPrice(basePrice, currentStock, targetStock,
                                    gs.currentSeason, isFood, isFirewood);
  float mult = 1.0f;
  if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_CAPTAIN) {
    mult *= (isTownBuying ? 0.90f : 1.10f);
  }
  if (gs.factionRep[FACTION_MERCHANTS] >= 75) {
    mult *= (isTownBuying ? 0.90f : 1.12f);
  } else if (gs.factionRep[FACTION_MERCHANTS] < 30) {
    mult *= (isTownBuying ? 1.20f : 0.80f); // Merchant Guild Embargo!
  }
  if (HasEdict(gs, EDICT_GUILD_CHARTER)) {
    mult *= (isTownBuying ? 0.90f : 1.10f);
  }
  if (mult != 1.0f) {
    price = std::max(1, (int)roundf((float)price * mult));
  }
  return price;
}

// ============================================================================
// CLOSED-LOOP ECONOMY: UPKEEP, PROGRESSIVE FAMILY TAX, DYNAMIC RETAIL & EXCHANGE
// ============================================================================
int GetBuildingDailyUpkeep(const GameState &gs, const Building &b) {
  if (b.isRuined) return 0;
  switch (b.type) {
  case WATCHTOWER:        return 10;
  case BLACKSMITH:        return 12;
  case TAVERN:            return 8;
  case ADVENTURER_LODGING:return 8;
  case INFIRMARY:         return 8;
  case WARD_PYLON:
    if (!b.wardEnabled) return 0;
    return (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SCHOLAR) ? 6 : 12;
  default:                return 0;
  }
}

int ComputeDailyBuildingUpkeep(const GameState &gs) {
  int total = 0;
  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      total += GetBuildingDailyUpkeep(gs, gs.grid[y][x]);
    }
  }
  // Imperial Frontier Charter Fee scaled by Territory Level (-30% at Crown Rep >= 75)
  int charter = (gs.territoryLevel >= 3) ? 60 : (gs.territoryLevel == 2 ? 35 : 15);
  if (gs.factionRep[FACTION_CROWN] >= 75) charter = (int)roundf((float)charter * 0.70f);
  return total + charter;
}

int ComputeDailyFixedExpenses(const GameState &gs) {
  const EconomyConfig &ec = GetConfig().economy;
  int fixed = ComputeDailyBuildingUpkeep(gs);
  int guards = 0;
  for (const auto &n : gs.npcs) if (n.isGuard) guards++;
  int effGuardWage = std::max(10, (int)roundf((float)ec.guardDailyWage * GetWagePolicyMult(gs.wagePolicy)));
  fixed += guards * effGuardWage;
  if (HasEdict(gs, EDICT_POOR_RELIEF)) fixed += 12;
  if (HasEdict(gs, EDICT_GUILD_CHARTER)) fixed += 10;
  if (gs.bereavementPension && HasActiveMemorial(gs) && gs.fallenHeroesCount > 0) fixed += 5;
  return fixed;
}

static int CountLivingFamilyMembers(const GameState &gs, int familyId) {
  int cnt = 0;
  for (const auto &n : gs.npcs) {
    if (!n.isAdventurer && !n.isLord && n.health > 0.0f && n.familyId == familyId) cnt++;
  }
  return cnt;
}

static int GetFamilyHomeLevel(const GameState &gs, int familyId) {
  int bestLv = 1;
  for (const auto &n : gs.npcs) {
    if (!n.isAdventurer && !n.isLord && n.familyId == familyId &&
        n.homeX >= 0 && n.homeX < GRID_SIZE && n.homeY >= 0 && n.homeY < GRID_SIZE) {
      const Building &hb = gs.grid[n.homeY][n.homeX];
      if (hb.type == PEASANT_HUT && !hb.isRuined && hb.level > bestLv) {
        bestLv = hb.level;
      }
    }
  }
  return bestLv;
}

int GetEffectiveTaxRatePct(const GameState &gs) {
  auto legacyPct = [&](int pol) -> int {
    return (pol <= 0) ? 50 : (pol >= 2 ? 150 : 100);
  };
  if (gs.taxRatePct < 0) return legacyPct(gs.taxPolicy);
  int clamped = std::max(0, std::min(200, gs.taxRatePct));
  int expectedBucket = (clamped <= 70) ? 0 : (clamped <= 125 ? 1 : 2);
  if (gs.taxPolicy != expectedBucket) {
    // Respect direct legacy taxPolicy mutations (e.g. unit tests or scripts)
    return legacyPct(gs.taxPolicy);
  }
  return clamped;
}

void SetTaxRatePct(GameState &gs, int pct) {
  int clamped = std::max(0, std::min(200, pct));
  gs.taxRatePct = clamped;
  gs.taxPolicy = (clamped <= 70) ? 0 : (clamped <= 125 ? 1 : 2);
}

int ComputeFamilyDailyTax(const GameState &gs, const FamilyAccount &fa) {
  if (fa.gold <= 0.0f) return 0;
  // Do not tax extinct families with 0 living civilian members
  if (!gs.npcs.empty() && CountLivingFamilyMembers(gs, fa.familyId) == 0) return 0;
  if (HasEdict(gs, EDICT_POOR_RELIEF) && fa.gold < 50.0f) return 0;

  int rate = GetEffectiveTaxRatePct(gs);
  if (rate <= 0) return 0;
  int lv = GetFamilyHomeLevel(gs, fa.familyId);
  float baseF = 0.0f;
  if (rate <= 50) {
    float t = (float)rate / 50.0f;
    baseF = (lv == 1) ? 0.0f : (lv == 2 ? 2.0f * t : 5.0f * t);
  } else if (rate <= 100) {
    float t = (float)(rate - 50) / 50.0f;
    baseF = (lv == 1) ? (4.0f * t)
          : (lv == 2 ? (2.0f + 6.0f * t) : (5.0f + 9.0f * t));
    if (fa.gold > 300.0f) baseF += (fa.gold - 300.0f) * (0.02f * t);
  } else {
    float t = (float)(rate - 100) / 50.0f; // 0..2 (100% -> 200%)
    baseF = (lv == 1) ? (4.0f + 6.0f * t)
          : (lv == 2 ? (8.0f + 8.0f * t) : (14.0f + 10.0f * t));
    float wealthThr = fmaxf(200.0f, 300.0f - 50.0f * t);
    float wealthPct = 0.02f + 0.02f * t;
    if (fa.gold > wealthThr) baseF += (fa.gold - wealthThr) * wealthPct;
  }
  int base = (int)floorf(baseF + 0.001f);
  if (gs.settlementUnrest >= 75.0f) {
    base = (int)floorf((float)base * 0.50f); // Tax strike: families withhold half their tax!
  }
  return std::min((int)floorf(fa.gold), std::max(0, base));
}

int ComputeProjectedDailyTax(const GameState &gs) {
  const EconomyConfig &ec = GetConfig().economy;
  float famTax = 0.0f;
  for (const auto &fa : gs.families) {
    famTax += (float)ComputeFamilyDailyTax(gs, fa);
  }
  // Civic crown rebate / farmland excise scales continuously with slider tax rate;
  // family tax transfers 1:1 (strict conservation) without phantom multiplier minting!
  float civicBase = ((float)gs.npcs.size() * ec.taxPerCitizen * 0.75f) +
                    (gs.dailyFarmlandRevenue * ec.farmlandTaxRate);
  float civicMult = (float)GetEffectiveTaxRatePct(gs) / 100.0f;
  if (gs.researchTax) civicMult *= ec.taxResearchMult;
  if (gs.factionRep[FACTION_CROWN] >= 75) civicMult *= 1.15f;
  else if (gs.factionRep[FACTION_CROWN] < 30) civicMult *= 0.80f;
  if (gs.activeLegacyPerk == ENDING_IMPERIAL_MARGRAVE) civicMult *= 1.25f;
  if (gs.challengeFailed && gs.ruleset.challenge == CHALLENGE_IRON_TREASURY) civicMult *= 0.70f;
  if (gs.settlementUnrest >= 75.0f) civicMult *= 0.50f;
  float total = famTax + civicBase * civicMult;
  return std::max(0, (int)roundf(total));
}

float GetWagePolicyMult(int wagePolicy) {
  if (wagePolicy <= 0) return 0.80f;
  if (wagePolicy >= 2) return 1.25f;
  return 1.00f;
}

float GetWageWorkSpeedMult(int wagePolicy) {
  if (wagePolicy <= 0) return 0.90f;
  if (wagePolicy >= 2) return 1.18f;
  return 1.00f;
}

static float GetPricePolicyMult(int pricePolicy) {
  if (pricePolicy <= 0) return 0.80f;
  if (pricePolicy >= 2) return 1.25f;
  return 1.00f;
}

int GetEffectiveLocalFoodPrice(const GameState &gs) {
  const EconomyConfig &ec = GetConfig().economy;
  int totalFood = gs.townMeat + gs.townPlant;
  int target = std::max(40, (int)gs.npcs.size() * 14);
  int dyn = GetDynamicMarketPrice(ec.foodPrice, totalFood, target, gs.currentSeason, true, false);
  float regMult = (gs.marketRegime == MARKET_FAMINE_DEMAND) ? 1.15f : 1.0f;
  return std::max(5, std::min(18, (int)roundf((float)dyn * GetPricePolicyMult(gs.pricePolicy) * regMult)));
}

int GetEffectiveLocalWoodPrice(const GameState &gs) {
  const EconomyConfig &ec = GetConfig().economy;
  int target = std::max(30, (int)gs.npcs.size() * 8);
  int dyn = GetDynamicMarketPrice(ec.firewoodPrice, gs.townFirewood, target, gs.currentSeason, false, true);
  float regMult = (gs.marketRegime == MARKET_TIMBER_SHORTAGE) ? 1.15f : 1.0f;
  return std::max(4, std::min(14, (int)roundf((float)dyn * GetPricePolicyMult(gs.pricePolicy) * regMult)));
}

const char *GetMarketRegimeName(MarketRegime r) {
  switch (r) {
  case MARKET_WAR_BOOM:        return TR("군수 호황", "War Boom");
  case MARKET_FAMINE_DEMAND:   return TR("인접 흉년", "Famine Demand");
  case MARKET_TIMBER_SHORTAGE: return TR("제국 목재난", "Timber Shortage");
  case MARKET_GUILD_FESTIVAL:  return TR("길드 대축제", "Guild Festival");
  case MARKET_TRADE_SLUMP:     return TR("교역 침체", "Trade Slump");
  default:                     return TR("평시 교역", "Stable Market");
  }
}

const char *GetMarketRegimeDesc(MarketRegime r) {
  switch (r) {
  case MARKET_WAR_BOOM:        return TR("철무기 수출 +40% · 땔감 +20%", "Iron Wpn +40% · Wood +20%");
  case MARKET_FAMINE_DEMAND:   return TR("식량 수출 +45% · 수입 +35%", "Food Export +45% · Imp +35%");
  case MARKET_TIMBER_SHORTAGE: return TR("땔감 수출 +45% · 수입 +30%", "Wood Export +45% · Imp +30%");
  case MARKET_GUILD_FESTIVAL:  return TR("주점·여관 매출 +35% · 모험가 유입↑", "Inn/Tavern +35% · More Heroes");
  case MARKET_TRADE_SLUMP:     return TR("수출 단가 -25% · 교역 한도 -150g", "Exports -25% · Cap -150g");
  default:                     return TR("표준 제국 시세 및 정상 유동성", "Standard Imperial trade rates");
  }
}

void RollSeasonalMarketRegime(GameState &gs) {
  int r = GetRandomValue(1, 100);
  MarketRegime next = MARKET_NORMAL;
  if (gs.invasionActive || gs.currentBiome == BIOME_ASHLANDS || gs.currentBiome == BIOME_HIGHLANDS) {
    if (r <= 34) next = MARKET_WAR_BOOM;
    else if (r <= 52) next = MARKET_TIMBER_SHORTAGE;
    else if (r <= 68) next = MARKET_FAMINE_DEMAND;
    else if (r <= 82) next = MARKET_GUILD_FESTIVAL;
    else if (r <= 92) next = MARKET_TRADE_SLUMP;
  } else if (gs.currentSeason == WINTER || gs.currentBiome == BIOME_TUNDRA) {
    if (r <= 32) next = MARKET_TIMBER_SHORTAGE;
    else if (r <= 58) next = MARKET_FAMINE_DEMAND;
    else if (r <= 74) next = MARKET_WAR_BOOM;
    else if (r <= 86) next = MARKET_TRADE_SLUMP;
  } else {
    if (r <= 24) next = MARKET_NORMAL;
    else if (r <= 44) next = MARKET_WAR_BOOM;
    else if (r <= 62) next = MARKET_FAMINE_DEMAND;
    else if (r <= 78) next = MARKET_GUILD_FESTIVAL;
    else if (r <= 90) next = MARKET_TIMBER_SHORTAGE;
    else next = MARKET_TRADE_SLUMP;
  }
  gs.marketRegime = next;
  std::string msg = std::string(TR("제국 시황 변동: [", "Imperial Market Shift: [")) +
                    GetMarketRegimeName(next) + "] — " + GetMarketRegimeDesc(next);
  ShowBanner(gs, msg, (next == MARKET_TRADE_SLUMP) ? COLOR_HEALTH : COLOR_GOLD, 3.8f);
}

int ComputeSettlementProsperity(const GameState &gs) {
  // 1. Average living family wealth (0..25)
  float famGoldSum = 0.0f;
  int liveFams = 0;
  for (const auto &fa : gs.families) {
    if (gs.npcs.empty() || CountLivingFamilyMembers(gs, fa.familyId) > 0) {
      famGoldSum += fa.gold;
      liveFams++;
    }
  }
  float avgFamG = (liveFams > 0) ? (famGoldSum / (float)liveFams) : 0.0f;
  int wealthPts = std::min(25, (int)roundf(avgFamG / 12.0f));

  // 2. Upgraded housing & civic infrastructure (0..20)
  int huts = 0, upgHuts = 0;
  bool hasTav = false, hasInn = false, hasSmith = false;
  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      const Building &b = gs.grid[y][x];
      if (b.isRuined) continue;
      if (b.type == PEASANT_HUT) { huts++; if (b.level >= 2) upgHuts += (b.level - 1); }
      else if (b.type == TAVERN) hasTav = true;
      else if (b.type == ADVENTURER_LODGING) hasInn = true;
      else if (b.type == BLACKSMITH) hasSmith = true;
    }
  }
  int infraPts = std::min(12, (huts > 0) ? (upgHuts * 6 / std::max(1, huts)) : 0) +
                 (hasTav ? 3 : 0) + (hasInn ? 3 : 0) + (hasSmith ? 2 : 0);
  infraPts = std::min(20, infraPts);

  // 3. Food & Firewood reserve health (0..20)
  int pop = std::max(1, (int)gs.npcs.size());
  int foodPts = std::min(12, ((gs.townMeat + gs.townPlant) * 12) / std::max(40, pop * 12));
  int woodPts = std::min(8, (gs.townFirewood * 8) / std::max(30, pop * 6));

  // 4. Civilian mood & stability (0..20)
  float moodSum = 0.0f;
  int civs = 0;
  for (const auto &n : gs.npcs) {
    if (!n.isAdventurer && !n.isLord) { moodSum += n.mood; civs++; }
  }
  float avgMood = (civs > 0) ? (moodSum / (float)civs) : 70.0f;
  int stabPts = std::max(0, std::min(20, (int)roundf(avgMood * 0.20f - gs.settlementUnrest * 0.15f)));

  // 5. Guild renown & trade/treasury solvency (0..15)
  int guildPts = std::min(8, gs.guildReputation / 35);
  int solvPts = (gs.gold >= 600 && gs.imperialLoanDebt == 0) ? 7 : (gs.gold >= 200 ? 4 : 1);

  return std::max(0, std::min(100, wealthPts + infraPts + foodPts + woodPts + stabPts + guildPts + solvPts));
}

const char *GetProsperityTierName(int score) {
  if (score >= 80) return TR("황금 번영 영지", "Golden Metropolis");
  if (score >= 55) return TR("번영 교역로", "Prosperous Hub");
  if (score >= 25) return TR("자급 정착지", "Self-Reliant Keep");
  return TR("빈곤 개척촌", "Struggling Outpost");
}

bool IssueImperialBond(GameState &gs) {
  if (gs.imperialLoanDebt >= 900) {
    ShowBanner(gs, TR("제국 공채 한도(900g)에 도달해 추가 발행이 불가합니다.",
                      "Imperial Bond limit (900g debt) reached."), COLOR_HEALTH, 2.5f);
    return false;
  }
  gs.gold += 300;
  gs.imperialLoanDebt += 330; // 10% bond issuance interest
  if (gs.imperialLoanDebt > 600) AdjustFactionRep(gs, FACTION_CROWN, -2);
  std::string msg = (GetLanguage() == LANG_KO)
      ? ("제국 공채 발행: +300g 조달 (부채 +330g · 총 " + std::to_string(gs.imperialLoanDebt) + "g)")
      : ("Imperial Bond Issued: +300g (+330g debt · Total " + std::to_string(gs.imperialLoanDebt) + "g)");
  ShowBanner(gs, msg, COLOR_GOLD, 3.0f);
  return true;
}

void DistributeServiceDividend(GameState &gs, int totalFee, int familySharePct, int preferredFamilyId) {
  if (totalFee <= 0) return;
  int clampedPct = std::max(0, std::min(50, familySharePct));
  int famCut = (totalFee * clampedPct) / 100;
  FamilyAccount *recipient = nullptr;
  if (famCut > 0 && preferredFamilyId > 0 && CountLivingFamilyMembers(gs, preferredFamilyId) > 0) {
    recipient = FindFamilyAccount(gs, preferredFamilyId);
  }
  if (famCut > 0 && !recipient) {
    // Pick a living citizen family (preferring Artisan or poorest living family to circulate wealth!)
    for (auto &fa : gs.families) {
      if (CountLivingFamilyMembers(gs, fa.familyId) == 0) continue;
      if (!recipient || fa.gold < recipient->gold) recipient = &fa;
    }
  }
  if (recipient && famCut > 0) {
    recipient->gold += (float)famCut;
    int lordCut = totalFee - famCut;
    gs.gold += lordCut;
    gs.econ.dailyServiceIncome += lordCut;
  } else {
    gs.gold += totalFee;
    gs.econ.dailyServiceIncome += totalFee;
  }
}

int GetDailyTradeLiquidityCap(const GameState &gs) {
  int cap = 500;
  if (HasEdict(gs, EDICT_FREE_PORT)) cap += 250;
  if (gs.factionRep[FACTION_MERCHANTS] >= 75) cap += 150;
  else if (gs.factionRep[FACTION_MERCHANTS] < 30) cap -= 150;
  if (gs.prosperityScore >= 60) cap = (int)roundf((float)cap * 1.15f);
  if (gs.marketRegime == MARKET_TRADE_SLUMP) cap -= 150;
  return std::max(200, cap);
}

void GetImperialExchangePrices(const GameState &gs, int commodity,
                               int &outBuyBatch, int &outSellBatch, int &outTrend) {
  const EconomyConfig &ec = GetConfig().economy;
  int dynTarget = std::max(30, (int)gs.npcs.size() * 10);
  outBuyBatch = 0;
  outSellBatch = 0;
  outTrend = 0;

  float expRegimeMult = 1.0f;
  float impRegimeMult = 1.0f;
  if (gs.marketRegime == MARKET_TRADE_SLUMP) expRegimeMult *= 0.75f;

  if (commodity == 0 || commodity == 1 || commodity == 2) {
    // Batch = 20 units (2x 10-unit market quote)
    int baseSell = (commodity == 0) ? ec.marketMeatBuy : (commodity == 1 ? ec.marketPlantBuy : ec.marketWoodBuy);
    int baseBuy  = (commodity == 0) ? ec.marketMeatSell : (commodity == 1 ? ec.marketPlantSell : ec.marketWoodSell);
    int stock    = (commodity == 0) ? gs.townMeat : (commodity == 1 ? gs.townPlant : gs.townFirewood);
    bool isFood  = (commodity == 0 || commodity == 1);
    bool isWood  = (commodity == 2);
    if (isFood && gs.marketRegime == MARKET_FAMINE_DEMAND) { expRegimeMult *= 1.45f; impRegimeMult *= 1.35f; }
    if (isWood && gs.marketRegime == MARKET_TIMBER_SHORTAGE) { expRegimeMult *= 1.45f; impRegimeMult *= 1.30f; }
    if (isWood && gs.marketRegime == MARKET_WAR_BOOM) { expRegimeMult *= 1.20f; }

    int unitSell = std::max(2, (int)roundf((float)GetEffectiveMarketPrice(gs, baseSell, stock, dynTarget, isFood, isWood, false) * expRegimeMult));
    int unitBuy  = std::max(4, (int)roundf((float)GetEffectiveMarketPrice(gs, baseBuy, stock, dynTarget, isFood, isWood, true) * impRegimeMult));
    // Guarantee non-zero spread so buy->sell arbitrage is strictly unprofitable
    if (unitBuy < unitSell + 2) unitBuy = unitSell + 2;
    outSellBatch = unitSell * 2;
    outBuyBatch  = unitBuy * 2;
    if (unitSell > baseSell) outTrend = 1;
    else if (unitSell < baseSell) outTrend = -1;
  } else if (commodity == 3) {
    // Export 1 Iron Weapon (craft cost = 10 wood + 18g wage -> healthy manufacturing profit)
    float mult = expRegimeMult;
    if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_CAPTAIN) mult *= 1.10f;
    if (gs.factionRep[FACTION_MERCHANTS] >= 75) mult *= 1.12f;
    else if (gs.factionRep[FACTION_MERCHANTS] < 30) mult *= 0.80f;
    if (HasEdict(gs, EDICT_FREE_PORT)) mult *= 1.08f;
    if (gs.marketRegime == MARKET_WAR_BOOM) { mult *= 1.40f; outTrend = 1; }
    else if (gs.invasionActive || gs.currentBiome == BIOME_ASHLANDS) { mult *= 1.15f; outTrend = 1; }
    else if (gs.marketRegime == MARKET_TRADE_SLUMP) outTrend = -1;
    outSellBatch = std::max(24, (int)roundf(48.0f * mult));
    outBuyBatch = 0;
  } else if (commodity == 4) {
    // Export 5 Monster Loot (combined Slimeball / Bone / Leather)
    float mult = expRegimeMult;
    if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_CAPTAIN) mult *= 1.10f;
    if (gs.factionRep[FACTION_MERCHANTS] >= 75) mult *= 1.12f;
    else if (gs.factionRep[FACTION_MERCHANTS] < 30) mult *= 0.80f;
    if (HasEdict(gs, EDICT_GUILD_CHARTER)) mult *= 1.10f;
    if (gs.marketRegime == MARKET_TRADE_SLUMP) outTrend = -1;
    outSellBatch = std::max(18, (int)roundf(38.0f * mult));
    outBuyBatch = 0;
  }
}

bool ExecuteImperialTrade(GameState &gs, int commodity, bool isBuy, bool silent) {
  int buyP = 0, sellP = 0, trend = 0;
  GetImperialExchangePrices(gs, commodity, buyP, sellP, trend);
  int tradeVal = isBuy ? buyP : sellP;
  if (tradeVal <= 0) return false;

  int cap = GetDailyTradeLiquidityCap(gs);
  if (gs.dailyTradeGoldUsed + tradeVal > cap) {
    if (!silent) {
      ShowBanner(gs, TR("오늘 제국 상단 교역 한도를 모두 소진했습니다.",
                        "Daily Imperial Merchant trade liquidity reached."), COLOR_WARMTH, 2.5f);
    }
    return false;
  }

  if (isBuy) {
    if (gs.gold < buyP) {
      if (!silent) ShowBanner(gs, TR("금고 골드가 부족합니다.", "Insufficient treasury gold."), COLOR_HEALTH, 2.0f);
      return false;
    }
    if (commodity == 0) gs.townMeat += 20;
    else if (commodity == 1) gs.townPlant += 20;
    else if (commodity == 2) gs.townFirewood += 20;
    else return false;
    gs.gold -= buyP;
    gs.dailyTradeGoldUsed += buyP;
    gs.econ.dailyMarketNet -= buyP;
    if (!silent) {
      PlayUiSfx(SFX_GOLD, 0.72f);
      const char *nm = (commodity == 0) ? TR("고기 20", "20 Meat")
                     : (commodity == 1 ? TR("작물 20", "20 Plant") : TR("땔감 20", "20 Wood"));
      ShowBanner(gs, std::string(TR("제국 수입 완료: ", "Imported: ")) + nm + " (-" + std::to_string(buyP) + "g)",
                 COLOR_WARMTH, 2.2f);
    }
    return true;
  } else {
    if (commodity == 0) {
      if (gs.townMeat < 20) return false;
      gs.townMeat -= 20;
    } else if (commodity == 1) {
      if (gs.townPlant < 20) return false;
      gs.townPlant -= 20;
    } else if (commodity == 2) {
      if (gs.townFirewood < 20) return false;
      gs.townFirewood -= 20;
    } else if (commodity == 3) {
      if (gs.townWeapons < 1) return false;
      gs.townWeapons -= 1;
    } else if (commodity == 4) {
      int totalLoot = gs.townSlimeball + gs.townBone + gs.townLeather;
      if (totalLoot < 5) return false;
      int rem = 5;
      int takeS = std::min(rem, gs.townSlimeball); gs.townSlimeball -= takeS; rem -= takeS;
      int takeB = std::min(rem, gs.townBone);      gs.townBone -= takeB;      rem -= takeB;
      int takeL = std::min(rem, gs.townLeather);   gs.townLeather -= takeL;   rem -= takeL;
    } else {
      return false;
    }
    gs.gold += sellP;
    gs.dailyTradeGoldUsed += sellP;
    gs.econ.dailyMarketNet += sellP;
    if (!silent) {
      PlayUiSfx(SFX_GOLD, 0.72f);
      const char *nm = (commodity == 0) ? TR("고기 20", "20 Meat")
                     : (commodity == 1 ? TR("작물 20", "20 Plant")
                     : (commodity == 2 ? TR("땔감 20", "20 Wood")
                     : (commodity == 3 ? TR("철무기 1", "1 Iron Wpn") : TR("전리품 5", "5 Loot"))));
      ShowBanner(gs, std::string(TR("제국 수출 완료: ", "Exported: ")) + nm + " (+" + std::to_string(sellP) + "g)",
                 COLOR_SURPLUS, 2.2f);
    }
    return true;
  }
}

int ProcessDailyAutoTrade(GameState &gs) {
  if (!gs.autoTradeEnabled) return 0;
  int trades = 0;

  // 1. Emergency Imports (prevent winter freeze-outs & starvation when treasury has gold)
  int woodMin = (gs.currentSeason == WINTER) ? 45 : 25;
  if (gs.townFirewood < woodMin && gs.gold >= 120) {
    if (ExecuteImperialTrade(gs, 2, true, true)) trades++;
  }
  if ((gs.townMeat + gs.townPlant) < 45 && gs.gold >= 120) {
    int c = (gs.townMeat <= gs.townPlant) ? 0 : 1;
    if (ExecuteImperialTrade(gs, c, true, true)) trades++;
  } else if (gs.townMeat < 20 && gs.townPlant >= 80 && gs.gold >= 220) {
    if (ExecuteImperialTrade(gs, 0, true, true)) trades++; // Sustain Balanced Diet!
  }

  // 2. Strategic Regime-Aware Surplus Exports (sell high in booms, hold non-perishables in slumps!)
  int plantThr = (gs.marketRegime == MARKET_FAMINE_DEMAND) ? 160 : 220;
  int meatThr  = (gs.marketRegime == MARKET_FAMINE_DEMAND) ? 140 : 200;
  int woodThr  = (gs.marketRegime == MARKET_TIMBER_SHORTAGE) ? 190 : 260;
  int wpnThr   = (gs.marketRegime == MARKET_WAR_BOOM) ? 4 : 6;
  bool holdNonPerishable = (gs.marketRegime == MARKET_TRADE_SLUMP);

  for (int k = 0; k < 2 && gs.townPlant > plantThr; ++k) {
    if (ExecuteImperialTrade(gs, 1, false, true)) trades++;
    else break;
  }
  for (int k = 0; k < 2 && gs.townMeat > meatThr; ++k) {
    if (ExecuteImperialTrade(gs, 0, false, true)) trades++;
    else break;
  }
  if (!holdNonPerishable) {
    for (int k = 0; k < 2 && gs.townFirewood > woodThr; ++k) {
      if (ExecuteImperialTrade(gs, 2, false, true)) trades++;
      else break;
    }
    for (int k = 0; k < 2 && gs.townWeapons > wpnThr; ++k) {
      if (ExecuteImperialTrade(gs, 3, false, true)) trades++;
      else break;
    }
    for (int k = 0; k < 2 && (gs.townSlimeball + gs.townBone + gs.townLeather) >= 15; ++k) {
      if (ExecuteImperialTrade(gs, 4, false, true)) trades++;
      else break;
    }
  }
  return trades;
}

const char *GetWeatherName(WeatherType w) {
  switch (w) {
  case WEATHER_RAIN:        return TR("장맛비", "Rain");
  case WEATHER_DROUGHT:     return TR("가뭄", "Drought");
  case WEATHER_BLIZZARD:    return TR("눈보라", "Blizzard");
  case WEATHER_EMBER_STORM: return TR("화산재 폭풍", "Ember Storm");
  case WEATHER_MIASMA:      return TR("독안개", "Spore Miasma");
  default:                  return TR("맑음", "Clear");
  }
}

const char *GetFamilyTraitName(FamilyTrait t) {
  switch (t) {
  case TRAIT_AGRARIAN: return TR("농경 가문 (+15% 밭)", "Agrarian (+15% Farm)");
  case TRAIT_FORESTER: return TR("벌목 가문 (+15% 벌목)", "Forester (+15% Wood)");
  case TRAIT_ARTISAN:  return TR("장인 가문 (+15% 대장간)", "Artisan (+15% Smith)");
  case TRAIT_MASON:    return TR("석공 가문 (증축 목재-20%)", "Mason (-20% Upg Wood)");
  default:             return TR("개척 가문", "Frontier");
  }
}

const char *GetDungeonModifierName(int mod) {
  switch (mod) {
  case 1: return TR("요새화된 성문 (비공성 -25%)", "Fortified Gate (-25% non-siege)");
  case 2: return TR("광란의 소굴 (소환 가속)", "Frenzied Lair (Faster Spawns)");
  case 3: return TR("저주받은 독기 (기력 소모)", "Cursed Miasma (Stamina Drain)");
  case 4: return TR("고대 보물고 (포상 +50% · 핵 +1)", "Treasure Vault (+50% Gold · +1 Core)");
  default: return TR("표준 던전", "Standard Lair");
  }
}

const char *GetWatchtowerPriorityName(int prio) {
  switch (prio) {
  case 1: return TR("침공·보스 우선", "Boss/Raider");
  case 2: return TR("빈사 마무리", "Low HP");
  default: return TR("최근접 표적", "Nearest");
  }
}

const char *GetLegacyPerkDesc(EndingType e) {
  switch (e) {
  case ENDING_IMPERIAL_MARGRAVE: return TR("변경백 특권: 일일 세수 영구 +25%", "Margrave Legacy: +25% Daily Tax");
  case ENDING_GOLDEN_FREE_CITY:  return TR("자유도시 특권: 보급 마차 화물 +25%", "Free City Legacy: +25% Caravan Cargo");
  case ENDING_IRON_CITADEL:      return TR("성채 수호 특권: 영지 병력 공격력 +20%", "Citadel Legacy: +20% Garrison ATK");
  case ENDING_ARCANE_HEGEMONY:   return TR("아케인 패권 특권: 결계석 연료 소모 0", "Arcane Legacy: Zero Ward Fuel Drain");
  default:                       return TR("없음", "None");
  }
}

void RollDailyWeather(GameState &gs) {
  int r = GetRandomValue(1, 100);
  if (gs.currentBiome == BIOME_TUNDRA) {
    gs.currentWeather = (r <= 40) ? WEATHER_BLIZZARD : WEATHER_CLEAR;
    return;
  }
  if (gs.currentBiome == BIOME_ASHLANDS) {
    gs.currentWeather = (r <= 35) ? WEATHER_EMBER_STORM : WEATHER_CLEAR;
    return;
  }
  if (gs.currentBiome == BIOME_MARSH) {
    gs.currentWeather = (r <= 35) ? WEATHER_MIASMA : (r <= 60 ? WEATHER_RAIN : WEATHER_CLEAR);
    return;
  }
  if (gs.currentSeason == WINTER) {
    int blizChance = (gs.ruleset.challenge == CHALLENGE_ENDLESS_WINTER) ? 60 : 40;
    gs.currentWeather = (r <= blizChance) ? WEATHER_BLIZZARD : WEATHER_CLEAR;
  } else if (gs.currentSeason == SPRING) {
    gs.currentWeather = (r <= 38) ? WEATHER_RAIN : WEATHER_CLEAR;
  } else if (gs.currentSeason == SUMMER) {
    gs.currentWeather = (r <= 28) ? WEATHER_DROUGHT : (r <= 42 ? WEATHER_RAIN : WEATHER_CLEAR);
  } else {
    gs.currentWeather = (r <= 25) ? WEATHER_RAIN : WEATHER_CLEAR;
  }
}

FamilyAccount *FindFamilyAccount(GameState &gs, int familyId) {
  if (familyId <= 0)
    return nullptr;
  for (auto &fa : gs.families) {
    if (fa.familyId == familyId)
      return &fa;
  }
  return nullptr;
}

const FamilyAccount *FindFamilyAccount(const GameState &gs, int familyId) {
  if (familyId <= 0)
    return nullptr;
  for (const auto &fa : gs.families) {
    if (fa.familyId == familyId)
      return &fa;
  }
  return nullptr;
}

FamilyAccount &EnsureFamilyAccount(GameState &gs, int familyId,
                                   const std::string &surname) {
  for (auto &fa : gs.families) {
    if (fa.familyId == familyId) {
      if (fa.surname.empty() && !surname.empty())
        fa.surname = surname;
      return fa;
    }
  }
  FamilyAccount acc;
  acc.familyId = familyId;
  acc.surname =
      surname.empty() ? ("Family#" + std::to_string(familyId)) : surname;
  acc.gold = 0.0f;
  acc.debt = 0.0f;
  acc.autoUpgradeAllowed = true;
  acc.autonomousUpgradesDone = 0;
  if (acc.surname == "Smith" || acc.surname == "Fletcher") acc.trait = TRAIT_ARTISAN;
  else if (acc.surname == "Miller") acc.trait = TRAIT_AGRARIAN;
  else if (acc.surname == "Wood") acc.trait = TRAIT_FORESTER;
  else if (acc.surname == "Mason") acc.trait = TRAIT_MASON;
  else acc.trait = (FamilyTrait)(1 + (std::max(0, familyId) % 4));
  gs.families.push_back(acc);
  return gs.families.back();
}

void SyncFamilyAccountsFromNpcs(GameState &gs) {
  for (auto &n : gs.npcs) {
    if (!n.isAdventurer && n.familyId > 0) {
      FamilyAccount &fa = EnsureFamilyAccount(gs, n.familyId, n.familyName);
      if (n.npcGold > 0.0f) {
        fa.gold += n.npcGold;
        n.npcGold = 0.0f;
      }
      if (n.npcDebt > 0.0f) {
        fa.debt += n.npcDebt;
        n.npcDebt = 0.0f;
      }
    }
  }
}

float GetNpcAvailableGold(const GameState &gs, const NPC &npc) {
  if (npc.isAdventurer || npc.familyId <= 0)
    return npc.npcGold;
  const FamilyAccount *fa = FindFamilyAccount(gs, npc.familyId);
  return fa ? fa->gold : npc.npcGold;
}

float GetNpcDebt(const GameState &gs, const NPC &npc) {
  if (npc.isAdventurer || npc.familyId <= 0)
    return npc.npcDebt;
  const FamilyAccount *fa = FindFamilyAccount(gs, npc.familyId);
  return fa ? fa->debt : npc.npcDebt;
}

void AddNpcGold(GameState &gs, NPC &npc, float delta) {
  if (npc.isAdventurer || npc.familyId <= 0) {
    npc.npcGold = fmaxf(0.0f, npc.npcGold + delta);
  } else {
    FamilyAccount &fa = EnsureFamilyAccount(gs, npc.familyId, npc.familyName);
    fa.gold = fmaxf(0.0f, fa.gold + delta);
  }
}

void AddNpcDebt(GameState &gs, NPC &npc, float delta) {
  if (npc.isAdventurer || npc.familyId <= 0) {
    npc.npcDebt = fmaxf(0.0f, npc.npcDebt + delta);
  } else {
    FamilyAccount &fa = EnsureFamilyAccount(gs, npc.familyId, npc.familyName);
    fa.debt = fmaxf(0.0f, fa.debt + delta);
  }
}

float GetHouseFamiliesGold(const GameState &gs, int x, int y,
                           float *outSurplus) {
  if (outSurplus)
    *outSurplus = 0.0f;
  if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE)
    return 0.0f;
  std::vector<int> famIds;
  for (const auto &n : gs.npcs) {
    if (!n.isAdventurer && n.homeX == x && n.homeY == y && n.familyId > 0) {
      if (std::find(famIds.begin(), famIds.end(), n.familyId) == famIds.end()) {
        famIds.push_back(n.familyId);
      }
    }
  }
  float total = 0.0f;
  float surplus = 0.0f;
  float reserve = GetConfig().sim.familyUpgradeReserveGold;
  for (int fid : famIds) {
    const FamilyAccount *fa = FindFamilyAccount(gs, fid);
    if (fa) {
      total += fa->gold;
      if (fa->autoUpgradeAllowed) {
        surplus += fmaxf(0.0f, fa->gold - reserve);
      }
    }
  }
  if (outSurplus)
    *outSurplus = surplus;
  return total;
}

bool TryAutonomousHouseDevelopment(GameState &gs, int x, int y) {
  if (!gs.globalAutoHouseUpgrade)
    return false;
  if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE)
    return false;
  Building &b = gs.grid[y][x];
  if (b.type != PEASANT_HUT || !b.autoUpgradeAllowed)
    return false;

  std::vector<int> famIds;
  float moodSum = 0.0f;
  int residentCnt = 0;
  bool experiencedCold = false;
  for (const auto &n : gs.npcs) {
    if (!n.isAdventurer && n.homeX == x && n.homeY == y) {
      residentCnt++;
      moodSum += n.mood;
      if (n.hasFrostbite || n.warmth < 50.0f)
        experiencedCold = true;
      if (n.familyId > 0 &&
          std::find(famIds.begin(), famIds.end(), n.familyId) == famIds.end()) {
        famIds.push_back(n.familyId);
      }
    }
  }
  if (residentCnt == 0 || famIds.empty())
    return false;

  const SimulationConfig &sc = GetConfig().sim;
  const BuildingConfig &bc = GetConfig().buildings;
  if ((moodSum / (float)residentCnt) < sc.autonomousMinMood)
    return false;

  std::vector<FamilyAccount *> eligible;
  float totalSurplus = 0.0f;
  float reserve = fmaxf(0.0f, sc.familyUpgradeReserveGold);
  for (int fid : famIds) {
    FamilyAccount *fa = FindFamilyAccount(gs, fid);
    if (fa && fa->autoUpgradeAllowed && fa->gold > reserve) {
      eligible.push_back(fa);
      totalSurplus += (fa->gold - reserve);
    }
  }
  if (eligible.empty() || totalSurplus <= 0.0f)
    return false;

  auto deductProportional = [&](int goldCost) {
    float rem = (float)goldCost;
    for (size_t i = 0; i < eligible.size(); ++i) {
      float avail = fmaxf(0.0f, eligible[i]->gold - reserve);
      float take =
          (i + 1 == eligible.size())
              ? fminf(avail, rem)
              : fminf(avail, floorf(((float)goldCost * (avail / totalSurplus)) +
                                    0.5f));
      if (take > rem)
        take = rem;
      eligible[i]->gold = fmaxf(0.0f, eligible[i]->gold - take);
      rem -= take;
    }
    for (size_t i = 0; i < eligible.size() && rem > 0.01f; ++i) {
      float avail = fmaxf(0.0f, eligible[i]->gold - reserve);
      float take = fminf(avail, rem);
      eligible[i]->gold = fmaxf(0.0f, eligible[i]->gold - take);
      rem -= take;
    }
  };

  const std::string leadName = eligible[0]->surname;

  // Priority A: Autonomous House Level Upgrade (Lv 1 -> 2 -> 3)
  if (b.level < 3) {
    int goldCost =
        (b.level == 1) ? bc.houseUpgradeLv2Gold : bc.houseUpgradeLv3Gold;
    int woodCost =
        (b.level == 1) ? bc.houseUpgradeLv2Wood : bc.houseUpgradeLv3Wood;
    bool hasMason = false;
    for (const FamilyAccount *efa : eligible) {
      if (efa->trait == TRAIT_MASON) { hasMason = true; break; }
    }
    if (hasMason) woodCost = std::max(5, (int)roundf((float)woodCost * 0.80f));
    if (totalSurplus >= (float)goldCost &&
        gs.townFirewood >= woodCost + sc.autonomousWoodMinReserve) {
      deductProportional(goldCost);
      gs.townFirewood -= woodCost;
      gs.gold += goldCost;
      gs.econ.dailyServiceIncome += goldCost;
      b.level++;
      b.spawnTime = (float)GetTime();
      gs.autonomousUpgradesCount++;
      eligible[0]->autonomousUpgradesDone++;
      SpawnWorldEffect(gs, Vector2{(float)x, (float)y}, 1.8f, COLOR_GOLD, 2, 0.70f);

      Vector2 wp = GetIsometricPos((float)x, (float)y);
      std::string ft =
          (GetLanguage() == LANG_KO)
              ? (leadName + " 가문 자율 증축 Lv" + std::to_string(b.level) +
                 " (+" + std::to_string(goldCost) + "g)")
              : (leadName + " Self-Upgraded Lv" + std::to_string(b.level) +
                 " (+" + std::to_string(goldCost) + "g)");
      gs.floatTexts.push_back(FloatingText{ft, wp, 3.0f, COLOR_GOLD});
      ShowBanner(gs, ft, COLOR_SURPLUS, 3.5f);
      if (b.level == 3) AddChronicleEntry(gs, 0, ft, x, y);
      return true;
    }
  }

  // Priority B: Autonomous Backyard Investment (Lv 2+ without backyard)
  if (b.level >= 2 && b.backyard == BACKYARD_NONE) {
    int goldCost = bc.backyardCostGold;
    int woodCost = bc.backyardCostWood;
    if (totalSurplus >= (float)goldCost &&
        gs.townFirewood >= woodCost + sc.autonomousWoodMinReserve) {
      BackyardType chosen = BACKYARD_VEGETABLE;
      if (experiencedCold || gs.currentSeason == WINTER ||
          gs.townFirewood < 60) {
        chosen = BACKYARD_HEARTH;
      } else if (gs.townMeat < gs.townPlant) {
        chosen = BACKYARD_COOP;
      }
      deductProportional(goldCost);
      gs.townFirewood -= woodCost;
      gs.gold += goldCost;
      gs.econ.dailyServiceIncome += goldCost;
      b.backyard = chosen;
      b.backyardTimer = 0.0f;
      b.spawnTime = (float)GetTime();
      gs.autonomousBackyardsCount++;
      eligible[0]->autonomousUpgradesDone++;
      SpawnWorldEffect(gs, Vector2{(float)x, (float)y}, 1.6f, COLOR_SURPLUS, 2, 0.65f);

      Vector2 wp = GetIsometricPos((float)x, (float)y);
      std::string ft =
          (GetLanguage() == LANG_KO)
              ? (leadName + " 가문 자율 뒤뜰: " + GetBackyardName(chosen) +
                 " (+" + std::to_string(goldCost) + "g)")
              : (leadName + " Self-Built " + GetBackyardName(chosen) + " (+" +
                 std::to_string(goldCost) + "g)");
      gs.floatTexts.push_back(FloatingText{ft, wp, 3.0f, COLOR_SURPLUS});
      ShowBanner(gs, ft, COLOR_SURPLUS, 3.5f);
      return true;
    }
  }

  return false;
}

int ProcessAutonomousFamilyDevelopment(GameState &gs) {
  if (!gs.globalAutoHouseUpgrade)
    return 0;
  int done = 0;
  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      if (gs.grid[y][x].type == PEASANT_HUT) {
        if (TryAutonomousHouseDevelopment(gs, x, y)) {
          done++;
        }
      }
    }
  }
  return done;
}

const char *GetRosterPresetName(int presetIdx) {
  switch (presetIdx) {
  case 0:
    return TR("봄 파종", "Spring Sow");
  case 1:
    return TR("여름 균형", "Summer Bal");
  case 2:
    return TR("가을 수확", "Autumn Harv");
  case 3:
    return TR("겨울 방한", "Winter Warm");
  default:
    return TR("수동", "Manual");
  }
}

int ApplySeasonalRosterPreset(GameState &gs, int presetIdx) {
  if (presetIdx < 0 || presetIdx > 3)
    return 0;
  const SimulationConfig &sc = GetConfig().sim;
  int farmCap = sc.rosterSpringFarm, woodCap = sc.rosterSpringWood,
      smithCap = sc.rosterSpringSmith;
  if (presetIdx == 1) {
    farmCap = sc.rosterSummerFarm;
    woodCap = sc.rosterSummerWood;
    smithCap = sc.rosterSummerSmith;
  } else if (presetIdx == 2) {
    farmCap = sc.rosterAutumnFarm;
    woodCap = sc.rosterAutumnWood;
    smithCap = sc.rosterAutumnSmith;
  } else if (presetIdx == 3) {
    farmCap = sc.rosterWinterFarm;
    woodCap = sc.rosterWinterWood;
    smithCap = sc.rosterWinterSmith;
  }

  int updated = 0;
  int pinned = 0;
  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      Building &b = gs.grid[y][x];
      if (b.type == FARMLAND || b.type == WOODCUTTER || b.type == BLACKSMITH) {
        if (b.rosterPinned) {
          pinned++;
          continue;
        }
        if (b.type == FARMLAND) {
          int effFarm = std::max(0, std::min(6, farmCap));
          if (presetIdx == 3 && effFarm == 0 &&
              (b.farmState == 2 || IsTileUnderWard(gs, (float)x, (float)y, WARD_THERMAL))) {
            effFarm = 1; // Keep harvesting ripe grain or Thermal-Ward-heated Winter farms!
          }
          b.maxWorkers = effFarm;
        } else if (b.type == WOODCUTTER)
          b.maxWorkers = std::max(0, std::min(6, woodCap));
        else if (b.type == BLACKSMITH)
          b.maxWorkers = std::max(0, std::min(6, smithCap));
        updated++;
      }
    }
  }
  gs.activeRosterPreset = presetIdx;
  std::string msg =
      (GetLanguage() == LANG_KO)
          ? (std::string("계절 근무표 적용 [") +
             GetRosterPresetName(presetIdx) + "]: 작업장 " +
             std::to_string(updated) + "곳 갱신" +
             (pinned > 0 ? (" (고정 " + std::to_string(pinned) + "곳 유지)")
                         : ""))
          : (std::string("Seasonal Roster [") + GetRosterPresetName(presetIdx) +
             "]: Updated " + std::to_string(updated) + " sites" +
             (pinned > 0 ? (" (" + std::to_string(pinned) + " pinned)") : ""));
  ShowBanner(gs, msg, COLOR_GOLD, 3.0f);
  return updated;
}

// ============================================================================
// M4-2: PROTAGONIST LORD ORIGIN (T-37) & DURABILITY / REPAIR / HEIRLOOMS (T-38)
// ============================================================================
const char *GetLordOriginName(LordOrigin o) {
  switch (o) {
  case LORD_KNIGHT:
    return TR("전직 제국 기사", "Veteran Knight");
  case LORD_SCHOLAR:
    return TR("전직 궁정 마도사", "Arcane Scholar");
  case LORD_CAPTAIN:
    return TR("전직 대상단 호위대장", "Caravan Captain");
  case LORD_SMITH:
    return TR("전직 길드 수석 대장장이", "Master Smith");
  default:
    return TR("전직 제국 기사", "Veteran Knight");
  }
}

const char *GetLordOriginShortName(LordOrigin o) {
  switch (o) {
  case LORD_KNIGHT:
    return TR("기사", "Knight");
  case LORD_SCHOLAR:
    return TR("마도사", "Scholar");
  case LORD_CAPTAIN:
    return TR("호위대장", "Captain");
  case LORD_SMITH:
    return TR("대장장이", "Smith");
  default:
    return TR("기사", "Knight");
  }
}

const char *GetLordOriginPassiveDesc(LordOrigin o) {
  switch (o) {
  case LORD_KNIGHT:
    return TR("징집·경비 최대 사기 +15 · 방어 피해 -10%",
              "Militia/Guard Morale +15 · Def -10% dmg");
  case LORD_SCHOLAR:
    return TR("연구·마법부여 비용 -15% · 룬 제작 속도 +25%",
              "Research/Enchant -15% · Runic Craft +25%");
  case LORD_CAPTAIN:
    return TR("광장 거래 마진 +10% · 용병 고용비 -15%",
              "Plaza Margin +10% · Merc Hire Fee -15%");
  case LORD_SMITH:
    return TR("대장간 속도 +20% · 강화 +5% · 마모 -15%",
              "Smith Speed +20% · Enhance +5% · Wear -15%");
  default:
    return "";
  }
}

const char *GetLordOriginSkillName(LordOrigin o) {
  switch (o) {
  case LORD_KNIGHT:
    return TR("고향 수호의 함성", "Rallying Cry");
  case LORD_SCHOLAR:
    return TR("룬 방벽 전개", "Runic Barrier");
  case LORD_CAPTAIN:
    return TR("긴급 전리품 현상금", "Emergency Bounty");
  case LORD_SMITH:
    return TR("전장 긴급 벼림", "Field Temper");
  default:
    return TR("지휘 스킬", "Command Skill");
  }
}

bool IsLordPassiveActive(const GameState &gs) {
  return gs.lordWoundedDays <= 0;
}

int GetEffectiveResearchCost(const GameState &gs, int baseCost) {
  if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SCHOLAR) {
    return std::max(50, (int)roundf((float)baseCost * 0.85f));
  }
  return baseCost;
}

int GetEffectiveEnchantCost(const GameState &gs) {
  int base = GetConfig().economy.enchantCost;
  float mult = 1.0f;
  if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SCHOLAR) {
    mult *= 0.85f;
  }
  if (HasTownMageBonus(gs)) {
    mult *= 0.85f;
  }
  return std::max(10, (int)roundf((float)base * mult));
}

int GetEffectiveMercFee(const GameState &gs) {
  int base = GetConfig().economy.mercHireFee;
  float mult = 1.0f;
  if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_CAPTAIN) {
    mult *= 0.85f;
  }
  if (HasEdict(gs, EDICT_FREE_PORT)) {
    mult *= 0.85f;
  }
  if (gs.factionRep[FACTION_ADVENTURERS] >= 75) {
    mult *= 0.85f;
  } else if (gs.factionRep[FACTION_ADVENTURERS] < 30) {
    mult *= 1.30f; // Adventurer Guild Boycott!
  }
  return std::max(25, (int)roundf((float)base * mult));
}

int GetEquipmentBasePrice(int tier, bool isArmor) {
  const EconomyConfig &ec = GetConfig().economy;
  if (isArmor) {
    if (tier >= 2)
      return ec.runicArmorPrice;
    if (tier == 1)
      return ec.ironArmorPrice;
    return 0;
  }
  if (tier >= 2)
    return ec.runicWeaponPrice;
  if (tier == 1)
    return ec.ironWeaponPrice;
  return 0;
}

int ComputeRepairCost(int tier, bool isArmor, float curDur) {
  if (tier <= 0 || curDur >= 99.5f)
    return 0;
  const EconomyConfig &ec = GetConfig().economy;
  int basePrice = GetEquipmentBasePrice(tier, isArmor);
  float missingPct = fmaxf(0.0f, fminf(100.0f, 100.0f - curDur));
  int raw = (int)roundf((float)basePrice * (missingPct / 100.0f) *
                        ec.repairCostFactor);
  return std::max(ec.repairMinCost, raw);
}

int ComputeNpcTotalRepairCost(const NPC &npc) {
  return ComputeRepairCost(npc.weaponTier, false, npc.weaponDurability) +
         ComputeRepairCost(npc.armorTier, true, npc.armorDurability);
}

float GetWeaponDurabilityMult(const NPC &npc) {
  if (npc.weaponTier <= 0)
    return 1.0f;
  const DurabilitySpec &ds = GetConfig().combat.durability;
  if (npc.weaponDurability <= 0.0f)
    return 0.0f;
  if (npc.weaponDurability < ds.wornThreshold)
    return ds.wornPenalty;
  return 1.0f;
}

float GetArmorMitigationMult(const NPC &npc) {
  if (npc.armorTier <= 0)
    return 1.0f;
  const DurabilitySpec &ds = GetConfig().combat.durability;
  if (npc.armorDurability <= 0.0f)
    return 1.0f; // Broken armor provides no protection
  float baseReduction = (npc.armorTier >= 2) ? 0.45f : 0.25f;
  if (npc.armorDurability < ds.wornThreshold) {
    baseReduction *= ds.wornPenalty; // 20% less protection when worn
  }
  return 1.0f - baseReduction;
}

void ApplyEquipmentWear(GameState &gs, NPC &npc, float weaponWear,
                        float armorWear) {
  float mult = 1.0f;
  if (npc.namedTrait == 4)
    mult *= 0.65f; // Masterwork -35% wear
  if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SMITH)
    mult *= 0.85f; // Master Smith passive

  if (npc.weaponTier >= 1 && weaponWear > 0.0f) {
    float prev = npc.weaponDurability;
    npc.weaponDurability =
        fmaxf(0.0f, npc.weaponDurability - weaponWear * mult);
    if (prev > 0.0f && npc.weaponDurability <= 0.0f) {
      gs.floatTexts.push_back(FloatingText{
          TR("무기 파손!", "Weapon Broken!"),
          GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.2f, COLOR_HEALTH});
    }
  }
  if (npc.armorTier >= 1 && armorWear > 0.0f) {
    float prev = npc.armorDurability;
    npc.armorDurability = fmaxf(0.0f, npc.armorDurability - armorWear * mult);
    if (prev > 0.0f && npc.armorDurability <= 0.0f) {
      gs.floatTexts.push_back(FloatingText{
          TR("갑옷 파손!", "Armor Broken!"),
          GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.2f, COLOR_HEALTH});
    }
  }
}

bool RepairNpcEquipment(GameState &gs, int npcIdx, bool payFromTreasury) {
  if (npcIdx < 0 || npcIdx >= (int)gs.npcs.size())
    return false;
  NPC &npc = gs.npcs[npcIdx];
  int cost = ComputeNpcTotalRepairCost(npc);
  if (cost <= 0)
    return false;

  const EconomyConfig &ec = GetConfig().economy;
  if (payFromTreasury || npc.isLord || npc.isMilitia) {
    if (gs.gold < cost)
      return false;
    gs.gold -= cost;
    gs.econ.dailyWagesPaid += cost;
  } else {
    float avail = GetNpcAvailableGold(gs, npc);
    bool urgentBroken = (npc.weaponTier >= 1 && npc.weaponDurability <= 0.0f) ||
                        (npc.armorTier >= 1 && npc.armorDurability <= 0.0f);
    if (avail >= (float)cost) {
      AddNpcGold(gs, npc, -(float)cost);
      gs.gold += cost;
      gs.econ.dailyServiceIncome += cost;
    } else if (urgentBroken) {
      AddNpcDebt(gs, npc, (float)cost);
    } else {
      return false;
    }
  }

  if (npc.weaponTier >= 1)
    npc.weaponDurability = 100.0f;
  if (npc.armorTier >= 1)
    npc.armorDurability = 100.0f;
  gs.totalRepairsDone++;

  // Closed-loop Blacksmith worker repair wage (6..12g -> citizen family
  // treasury)
  int wage = std::max(0, ec.repairWorkerWage);
  if (wage > 0 && gs.gold >= wage) {
    int workerIdx = -1;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
      const NPC &c = gs.npcs[i];
      if (!c.isAdventurer && !c.isLord && !c.isMilitia && !c.isGuard) {
        workerIdx = (int)i;
        if (c.isWorking && c.workplaceType == 3)
          break;
      }
    }
    if (workerIdx >= 0) {
      gs.gold -= wage;
      AddNpcGold(gs, gs.npcs[workerIdx], (float)wage);
      gs.econ.dailyWagesPaid += wage;
    }
  }

  Vector2 sp = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
  gs.floatTexts.push_back(
      FloatingText{std::string(TR("장비 수리 완료 (-", "Gear Repaired (-")) +
                       std::to_string(cost) + "g)",
                   sp, 2.2f, COLOR_SURPLUS});
  return true;
}

int RepairAllGarrisonGear(GameState &gs) {
  int count = 0;
  for (size_t i = 0; i < gs.npcs.size(); ++i) {
    const NPC &n = gs.npcs[i];
    if ((n.isMilitia || n.isLord) && ComputeNpcTotalRepairCost(n) > 0) {
      if (RepairNpcEquipment(gs, (int)i, true))
        count++;
    }
  }
  if (count > 0) {
    std::string msg =
        (GetLanguage() == LANG_KO)
            ? ("군비 일괄 수리 완료: " + std::to_string(count) + "명 장비 정비")
            : ("Garrison Gear Repaired: " + std::to_string(count) + " unit(s)");
    ShowBanner(gs, msg, COLOR_SURPLUS, 2.8f);
  }
  return count;
}

bool EnhanceNpcWeaponDirect(GameState &gs, int npcIdx, bool payFromTreasury) {
  if (npcIdx < 0 || npcIdx >= (int)gs.npcs.size()) return false;
  NPC &npc = gs.npcs[npcIdx];
  if (npc.weaponTier < 1 || npc.enhanceLevel >= 5) return false;
  const EconomyConfig &ec = GetConfig().economy;
  int cost = ec.enhanceBaseCost + npc.enhanceLevel * ec.enhanceStepCost;
  if (payFromTreasury || npc.isLord || npc.isMilitia) {
    if (gs.gold < cost) {
      ShowBanner(gs, TR("강화에 필요한 골드가 부족합니다!", "Not enough gold to enhance weapon!"), COLOR_HEALTH, 2.2f);
      return false;
    }
    gs.gold -= cost;
    gs.econ.dailyWagesPaid += cost;
  } else {
    if (GetNpcAvailableGold(gs, npc) < (float)cost) return false;
    AddNpcGold(gs, npc, -(float)cost);
    gs.gold += cost;
    gs.econ.dailyServiceIncome += cost;
  }
  int chance = ec.enhanceBaseChance - npc.enhanceLevel * ec.enhanceStepPenalty;
  if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SMITH) chance += 10;
  Vector2 sp = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
  if (GetRandomValue(1, 100) <= chance) {
    npc.enhanceLevel++;
    if (npc.isLord) gs.lordEnhanceLevel = npc.enhanceLevel;
    SpawnWorldEffect(gs, npc.gridPos, 1.5f, COLOR_GOLD, 2, 0.6f);
    gs.floatTexts.push_back(FloatingText{std::string(TR("무기 강화 +", "Enhanced +")) + std::to_string(npc.enhanceLevel) + "!", sp, 2.5f, COLOR_GOLD});
    if (npc.enhanceLevel >= 5) {
      TryEngraveNamedWeapon(gs, npc, 4);
      if (npc.isLord) {
        gs.lordNamedTrait = npc.namedTrait;
        gs.lordNamedTitle = npc.namedWeaponTitle;
      }
    }
    return true;
  }
  gs.floatTexts.push_back(FloatingText{std::string(TR("강화 실패 (-", "Enhance Failed (-")) + std::to_string(cost) + "g)", sp, 2.2f, COLOR_HEALTH});
  return false;
}

bool TriageWoundedLord(GameState &gs) {
  if (gs.lordWoundedDays <= 0) return false;
  if (gs.lordTriagedThisWound) {
    ShowBanner(gs, TR("이미 이번 부상에 대한 긴급 치료를 완료했습니다.",
                      "Emergency triage already applied for this wound."), COLOR_TEXT_MUTED, 2.2f);
    return false;
  }
  bool hasCleric = false;
  for (const auto &n : gs.npcs) {
    if (n.isAdventurer && n.advClass == ADV_CLERIC && n.health > 0.0f) { hasCleric = true; break; }
  }
  int cost = hasCleric ? 0 : 100;
  if (gs.gold < cost) {
    ShowBanner(gs, TR("왕실 의원 치료비(100g)가 부족합니다.", "Need 100g for Royal Healer triage."), COLOR_HEALTH, 2.2f);
    return false;
  }
  gs.gold -= cost;
  gs.econ.dailyWagesPaid += cost;
  gs.lordWoundedDays = std::max(0, gs.lordWoundedDays - 2);
  gs.lordTriagedThisWound = (gs.lordWoundedDays > 0);
  PlayUiSfx(SFX_HEAL, 0.90f);
  std::string msg = hasCleric
      ? TR("성직자 긴급 치유 완료! 영주 회복 기간 -2일 (무료)", "Cleric Triage complete! Lord recovery -2d (Free)")
      : TR("왕실 의원 치료 (-100g)! 영주 회복 기간 -2일", "Royal Healer Triage (-100g)! Lord recovery -2d");
  ShowBanner(gs, msg, COLOR_SURPLUS, 3.0f);
  return true;
}

const char *GetNamedTraitName(int namedTrait) {
  switch (namedTrait) {
  case 1:
    return TR("혈전 (+10% 공 · 15% 치명 · 처치+5HP)",
              "Bloodforged (+10% ATK · 15% Crit · +5HP/kill)");
  case 2:
    return TR("심연 돌파 (던전·마왕기사 +25% · 폭발)", "Abyss Breaker (+25% Dng/Demon · Burst)");
  case 3:
    return TR("수호자 (피감 -15% · 사기저항 +15%)", "Bastion Warden (-15% DMG · +15% Morale)");
  case 4:
    return TR("걸작 (마모 -35% · 공속 +12%)", "Masterwork (-35% Wear · +12% ASPD)");
  default:
    return TR("일반", "Standard");
  }
}

float GetHeirloomAuctionMultiplier(int namedTrait) {
  switch (namedTrait) {
  case 1:
    return 1.8f;
  case 2:
    return 2.5f;
  case 3:
    return 2.2f;
  case 4:
    return 3.0f;
  default:
    return 1.5f;
  }
}

int GetHeirloomAuctionPrice(const HeirloomItem &h) {
  int base = GetEquipmentBasePrice(h.weaponTier, false) + h.enhanceLevel * 25 +
             (h.enchantType > 0 ? 40 : 0);
  if (base < 60)
    base = 60;
  return std::max(80, (int)roundf((float)base *
                                  GetHeirloomAuctionMultiplier(h.namedTrait)));
}

bool TryEngraveNamedWeapon(GameState& gs, NPC& npc, int triggerTrait) {
    if (npc.weaponTier < 1 || npc.namedTrait != 0 || triggerTrait < 1 || triggerTrait > 4) return false;
    npc.namedTrait = triggerTrait;
    std::string wpnBase = (npc.weaponTier >= 2) ? TR("룬검", "Runic Blade") : TR("철검", "Iron Blade");
    if (triggerTrait == 1) {
        npc.namedWeaponTitle = std::string(TR("혈전의 ", "Bloodforged ")) + wpnBase;
    } else if (triggerTrait == 2) {
        npc.namedWeaponTitle = std::string(TR("심연 돌파자 ", "Abyss Breaker ")) + wpnBase;
    } else if (triggerTrait == 3) {
        npc.namedWeaponTitle = std::string(TR("성채의 수호자 ", "Bastion Warden ")) + wpnBase;
    } else {
        std::string fam = (!npc.familyName.empty() && npc.familyName != "Guild") ? npc.familyName : TR("영지", "Keep");
        npc.namedWeaponTitle = fam + std::string(TR(" 가문의 걸작", " Masterwork"));
    }
    Vector2 pos = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
    gs.floatTexts.push_back(FloatingText{ std::string("★ ") + npc.namedWeaponTitle, pos, 3.2f, COLOR_GOLD });
    std::string bMsg = (GetLanguage() == LANG_KO)
        ? ("명명 장비 탄생: " + npc.name + "의 [" + npc.namedWeaponTitle + "] 각인!")
        : ("NAMED WEAPON FORGED: " + npc.name + "'s [" + npc.namedWeaponTitle + "]!");
    ShowBanner(gs, bMsg, COLOR_GOLD, 4.0f);
    AddChronicleEntry(gs, 2, bMsg, (int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f));
    return true;
}

void RecoverNamedWeaponToVault(GameState &gs, NPC &npc) {
  if (npc.weaponTier < 1 || npc.namedTrait <= 0)
    return;
  HeirloomItem h;
  h.id = gs.nextHeirloomId++;
  h.title = npc.namedWeaponTitle.empty()
                ? TR("전설의 유품 검", "Named Heirloom Blade")
                : npc.namedWeaponTitle;
  h.originalOwner = npc.name;
  h.weaponTier = npc.weaponTier;
  h.enhanceLevel = npc.enhanceLevel;
  h.enchantType = npc.enchantType;
  h.namedTrait = npc.namedTrait;
  h.kills = npc.weaponKills;
  gs.heirlooms.push_back(h);

  npc.namedTrait = 0;
  npc.namedWeaponTitle.clear();
  npc.weaponKills = 0;
  npc.weaponTier = 0;
  npc.enhanceLevel = 0;
  npc.enchantType = 0;
  npc.weaponDurability = 100.0f;

  std::string msg =
      (GetLanguage() == LANG_KO)
          ? ("유품 회수: [" + h.title + "] — 대장간에서 전승 또는 경매 가능")
          : ("HEIRLOOM RECOVERED: [" + h.title +
             "] — Bestow or Auction at Blacksmith");
  ShowBanner(gs, msg, COLOR_GOLD, 4.2f);
}

bool AuctionHeirloom(GameState &gs, int heirloomId) {
  int idx = -1;
  for (size_t i = 0; i < gs.heirlooms.size(); ++i) {
    if (gs.heirlooms[i].id == heirloomId) {
      idx = (int)i;
      break;
    }
  }
  if (idx < 0)
    return false;
  HeirloomItem h = gs.heirlooms[idx];
  int price = GetHeirloomAuctionPrice(h);
  gs.gold += price;
  AdjustFactionRep(gs, FACTION_MERCHANTS, 3);
  gs.econ.dailyServiceIncome += price;
  gs.totalHeirloomsAuctioned++;
  for (auto &n : gs.npcs) {
    if (n.isAdventurer)
      n.mood = fminf(100.0f, n.mood + 6.0f);
  }
  gs.heirlooms.erase(gs.heirlooms.begin() + idx);
  PlayUiSfx(SFX_GOLD, 0.85f);
  std::string msg = (GetLanguage() == LANG_KO)
                        ? ("유품 경매 낙찰: [" + h.title + "] +" +
                           std::to_string(price) + "g")
                        : ("HEIRLOOM AUCTIONED: [" + h.title + "] +" +
                           std::to_string(price) + "g");
  ShowBanner(gs, msg, COLOR_GOLD, 3.8f);
  return true;
}

bool BestowHeirloom(GameState &gs, int heirloomId, int targetNpcIdx) {
  int idx = -1;
  for (size_t i = 0; i < gs.heirlooms.size(); ++i) {
    if (gs.heirlooms[i].id == heirloomId) {
      idx = (int)i;
      break;
    }
  }
  if (idx < 0)
    return false;

  if (targetNpcIdx < 0 || targetNpcIdx >= (int)gs.npcs.size()) {
    // Pick strongest Adventurer, deployed Lord, or Militia without an existing
    // Named Weapon
    int bestScore = -1;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
      const NPC &n = gs.npcs[i];
      if (n.namedTrait > 0)
        continue;
      int score = -1;
      if (n.isLord)
        score = 200;
      else if (n.isAdventurer)
        score = 100 + n.adventurerLevel * 10;
      else if (n.isMilitia)
        score = 50;
      if (score > bestScore) {
        bestScore = score;
        targetNpcIdx = (int)i;
      }
    }
  }
  if (targetNpcIdx < 0 || targetNpcIdx >= (int)gs.npcs.size()) {
    ShowBanner(gs,
               TR("유품을 계승할 영주·모험가·징집병이 없습니다.",
                  "No Lord, Adventurer, or Militia to bestow heirloom to."),
               COLOR_HEALTH, 2.5f);
    return false;
  }

  HeirloomItem h = gs.heirlooms[idx];
  NPC &dst = gs.npcs[targetNpcIdx];
  dst.weaponTier = std::max(dst.weaponTier, h.weaponTier);
  dst.enhanceLevel = std::max(dst.enhanceLevel, h.enhanceLevel);
  if (h.enchantType > 0)
    dst.enchantType = h.enchantType;
  dst.namedTrait = h.namedTrait;
  dst.namedWeaponTitle = h.title;
  dst.weaponKills = h.kills;
  dst.weaponDurability = 100.0f;
  dst.mood = fminf(100.0f, dst.mood + 12.0f);
  if (dst.isLord) {
    gs.lordWeaponTier = dst.weaponTier;
    gs.lordEnhanceLevel = dst.enhanceLevel;
    gs.lordEnchantType = dst.enchantType;
    gs.lordNamedTrait = dst.namedTrait;
    gs.lordNamedTitle = dst.namedWeaponTitle;
    gs.lordWeaponKills = dst.weaponKills;
  }
  gs.heirlooms.erase(gs.heirlooms.begin() + idx);

  std::string msg =
      (GetLanguage() == LANG_KO)
          ? ("유품 전승: " + dst.name + "에게 [" + h.title + "] 계승!")
          : ("HEIRLOOM BESTOWED: " + dst.name + " inherited [" + h.title +
             "]!");
  ShowBanner(gs, msg, COLOR_SURPLUS, 3.8f);
  return true;
}

// ============================================================================
// M4-3: WARD PYLON (T-42), RUINS ONBOARDING (T-40), CHRONICLE & DRAMA (T-41)
// ============================================================================
const char* GetWardModeName(WardMode mode) {
    switch (mode) {
        case WARD_THERMAL:    return TR("서리 방벽", "Thermal Ward");
        case WARD_SNARE:      return TR("둔화 결계", "Snare Ward");
        case WARD_SANCTIFIED: return TR("성화 결계", "Sanctified Ward");
        default:              return TR("서리 방벽", "Thermal Ward");
    }
}

const char* GetWardModeDesc(WardMode mode) {
    switch (mode) {
        case WARD_THERMAL:    return TR("반경 내 체온 감소 -50% · 동상 예방 (핵 0.25/일)", "Warmth drain -50%, stops frostbite (0.25 Core/d)");
        case WARD_SNARE:      return TR("반경 내 적 이동속도 -30% 둔화 (핵 0.25/일)", "Slows enemies in radius by -30% (0.25 Core/d)");
        case WARD_SANCTIFIED: return TR("반경 내 적 받는 피해 +25% (핵 0.35/일)", "Enemies in radius take +25% dmg (0.35 Core/d)");
        default:              return "";
    }
}

float GetWardEffectiveRadius(const GameState& gs, WardMode mode) {
    const WardSpec& ws = GetConfig().combat.ward;
    float base = (mode == WARD_THERMAL) ? ws.thermalRadius
               : (mode == WARD_SNARE ? ws.snareRadius : ws.sanctifiedRadius);
    if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SCHOLAR) {
        base *= 1.20f; // Scholar +20% Ward Pylon efficiency
    }
    return base;
}

bool IsTileUnderWard(const GameState& gs, float gx, float gy, WardMode mode) {
    float effR = GetWardEffectiveRadius(gs, mode);
    float rSq = effR * effR;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.type == WARD_PYLON && !b.isRuined && b.wardEnabled && b.wardMode == mode && b.wardFuel > 0.0f) {
                float dx = gx - (float)x;
                float dy = gy - (float)y;
                if (dx * dx + dy * dy <= rSq) return true;
            }
        }
    }
    return false;
}

bool RefuelWardPylon(GameState& gs, int x, int y) {
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE) return false;
    Building& b = gs.grid[y][x];
    if (b.type != WARD_PYLON || b.isRuined) return false;
    if (gs.townDarkCore < 1) {
        ShowBanner(gs, TR("연료 부족: 창고에 어둠의 핵이 없습니다.", "No Dark Core in stockpile to refuel Ward Pylon."), COLOR_HEALTH, 2.4f);
        return false;
    }
    gs.townDarkCore -= 1;
    b.wardFuel += GetConfig().combat.ward.fuelPerCore;
    gs.floatTexts.push_back(FloatingText{
        TR("결계 연료 충전 (+4.0)", "Ward Charged (+4.0)"),
        GetIsometricPos((float)x, (float)y), 2.2f, COLOR_DARK_CORE
    });
    return true;
}

bool HasDormantWardPylon(const GameState& gs) {
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.type == WARD_PYLON && !b.isRuined && b.wardEnabled && b.wardFuel <= 0.0f) return true;
        }
    }
    return false;
}

bool HasActiveMemorial(const GameState& gs) {
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (gs.grid[y][x].type == MEMORIAL && !gs.grid[y][x].isRuined) return true;
        }
    }
    return false;
}

const char* GetRuinsDisplayName(BuildingType bt) {
    switch (bt) {
        case FARMLAND:           return TR("잡초 덮인 옛 밭 (폐허)", "Overgrown Old Field (Ruins)");
        case WOODCUTTER:         return TR("반파된 벌목 오두막 (폐허)", "Ruined Logging Hut (Ruins)");
        case BLACKSMITH:         return TR("옛 대장간 폐허", "Old Blacksmith Ruins");
        case ADVENTURER_LODGING: return TR("불탄 모험가 여관 (폐허)", "Burned Adventurer Inn (Ruins)");
        default:                 return TR("고향 마을 폐허", "Hometown Ruins");
    }
}

int GetRestoreRuinsCost(BuildingType bt) {
    return std::max(10, GetBuildingCost(bt) / 2);
}

bool RestoreRuinedBuilding(GameState& gs, int x, int y) {
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE) return false;
    Building& b = gs.grid[y][x];
    if (!b.isRuined || b.type == NONE) return false;
    int cost = GetRestoreRuinsCost(b.type);
    if (gs.gold < cost) {
        std::string err = (GetLanguage() == LANG_KO)
            ? ("금고 부족: 폐허 복구에 " + std::to_string(cost) + "g가 필요합니다.")
            : ("Not enough gold: Restoring ruins requires " + std::to_string(cost) + "g.");
        ShowBanner(gs, err, COLOR_HEALTH, 2.5f);
        return false;
    }
    gs.gold -= cost;
    b.isRuined = false;
    b.hp = b.maxHp;
    b.color = GetBuildingBaseColor(b.type);
    b.height = GetBuildingHeight(b.type);
    b.level = 1;
    b.autoCraftIron = true;

    std::string msg = (GetLanguage() == LANG_KO)
        ? (std::string("폐허 복구 완료: ") + GetBuildingName(b.type) + " (-" + std::to_string(cost) + "g)")
        : (std::string("RUINS RESTORED: ") + GetBuildingName(b.type) + " (-" + std::to_string(cost) + "g)");
    ShowBanner(gs, msg, COLOR_SURPLUS, 3.0f);
    gs.floatTexts.push_back(FloatingText{ TR("복구 완료!", "Restored!"), GetIsometricPos((float)x, (float)y), 2.5f, COLOR_SURPLUS });
    SpawnConstructionBurst(gs, Vector2{ (float)x, (float)y });
    PlayWorldSfx(SFX_BUILD, Vector2{ (float)x, (float)y }, 0.90f);
    AddChronicleEntry(gs, 0, msg, x, y);
    UpdateFogOfWar(gs);
    UpdateOnboardingProgress(gs);
    return true;
}

const char* GetOnboardingStageText(int stage) {
    switch (stage) {
        case 1: return TR("폐허 1/4 · 옛 밭·벌목 오두막 복구", "Ruins 1/4 · Restore Field & Wood");
        case 2: return TR("폐허 2/4 · 옛 대장간 복구·인원 배정", "Ruins 2/4 · Restore Blacksmith");
        case 3: return TR("폐허 3/4 · 불탄 여관 복구·길드 재개", "Ruins 3/4 · Restore Inn & Guild");
        case 4: return TR("폐허 4/4 · [M] 징집·영주 출정 체험", "Ruins 4/4 · Rally Militia or Lord");
        default: return "";
    }
}

void UpdateOnboardingProgress(GameState& gs) {
    if (gs.onboardingStage <= 0 || gs.onboardingStage > 4) return;
    bool hasFarm = false, hasWood = false, hasSmith = false, hasInn = false;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.isRuined) continue;
            if (b.type == FARMLAND) hasFarm = true;
            else if (b.type == WOODCUTTER) hasWood = true;
            else if (b.type == BLACKSMITH) hasSmith = true;
            else if (b.type == ADVENTURER_LODGING) hasInn = true;
        }
    }

    if (gs.onboardingStage == 1 && hasFarm && hasWood) {
        gs.townPlant += 40;
        gs.townFirewood += 30;
        gs.onboardingStage = 2;
        std::string msg = TR("폐허 재건 1단계 완료! (식량 +40 · 땔감 +30) — 옛 대장간을 복구하세요.",
                             "Ruins Step 1 Done! (+40 Food, +30 Wood) — Restore the Blacksmith.");
        ShowBanner(gs, msg, COLOR_GOLD, 4.0f);
        AddChronicleEntry(gs, 0, TR("고향 기초 생산(밭·벌목장) 재건 완료", "Restored hometown farmland & woodcutter"));
    } else if (gs.onboardingStage == 2 && hasSmith) {
        gs.townWeapons += 2;
        gs.onboardingStage = 3;
        std::string msg = TR("폐허 재건 2단계 완료! (철제 무기 +2) — 불탄 모험가 여관을 복구하세요.",
                             "Ruins Step 2 Done! (+2 Iron Weapons) — Restore the Burned Inn.");
        ShowBanner(gs, msg, COLOR_GOLD, 4.0f);
        AddChronicleEntry(gs, 0, TR("옛 대장간 불꽃 재점화 — 무기 생산 재개", "Rekindled hometown blacksmith"));
    } else if (gs.onboardingStage == 3 && hasInn) {
        gs.gold += 100;
        gs.econ.dailyTax += 100;
        gs.onboardingStage = 4;
        // Spawn a scripted 2-Wolf / 1-Orc skirmish outside the East gate & reveal East Gate so FoW doesn't hide them!
        Monster w1 = SpawnMonster(gs, WOLF, 1, 29, 20, -1);
        Monster w2 = SpawnMonster(gs, WOLF, 1, 29, 21, -1);
        Monster o1 = SpawnMonster(gs, ORC,  1, 29, 19, -1);
        gs.monsters.push_back(w1);
        gs.monsters.push_back(w2);
        gs.monsters.push_back(o1);
        RevealFogCircle(gs, 29.0f, 20.0f, 4.0f);
        std::string msg = TR("폐허 재건 3단계 완료! (+100g) — 동문 밖 습격 선봉대를 [M] 징집·영주 출정으로 격퇴하세요!",
                             "Ruins Step 3 Done! (+100g) — Repel the East Gate skirmish via [M] Rally/Lord!");
        ShowBanner(gs, msg, COLOR_GOLD, 4.5f);
        AddChronicleEntry(gs, 0, TR("모험가 여관 재개장 — 동문 밖 습격대 출현", "Reopened Inn — East Gate skirmish spotted"), 29, 20);
    } else if (gs.onboardingStage == 4) {
        bool defended = gs.lordDeployed || gs.totalMonstersKilled >= 1;
        for (const auto& n : gs.npcs) {
            if (n.isMilitia || n.isHiredMerc) { defended = true; break; }
        }
        if (defended) {
            gs.gold += 300;
            gs.econ.dailyTax += 300;
            gs.onboardingStage = 0;
            std::string msg = TR("고향 마을 재건 완료! 제국 지원금 +300g — 자유 개척 캠페인에 돌입합니다.",
                                 "Hometown Restored! Empire Grant +300g — Free Frontier Campaign begins.");
            ShowBanner(gs, msg, COLOR_SURPLUS, 5.0f);
            PlayUiSfx(SFX_LEVELUP, 0.90f);
            AddChronicleEntry(gs, 0, TR("고향 마을 재건 완료 및 방위 태세 확립", "Hometown fully restored & defended"));
        }
    }
}

void AddChronicleEntry(GameState& gs, int category, const std::string& text, int focusX, int focusY) {
    ChronicleEntry e;
    e.id = gs.nextChronicleId++;
    e.year = gs.currentYear;
    e.season = (int)gs.currentSeason;
    e.day = gs.currentDay;
    e.category = std::max(0, std::min(4, category));
    e.text = text;
    e.focusX = focusX;
    e.focusY = focusY;
    gs.chronicle.push_back(e);
    if (gs.chronicle.size() > 40) {
        gs.chronicle.erase(gs.chronicle.begin());
    }
}

bool CheckAndTriggerDramaEvent(GameState& gs) {
    if (gs.activeDrama.active || gs.dramaCooldownDays > 0) return false;

    bool hasTavern = false, hasInn = false, hasSmith = false;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (gs.grid[y][x].isRuined) continue;
            if (gs.grid[y][x].type == TAVERN) hasTavern = true;
            if (gs.grid[y][x].type == ADVENTURER_LODGING) hasInn = true;
            if (gs.grid[y][x].type == BLACKSMITH) hasSmith = true;
        }
    }

    // 1. Urgent Crisis Priority: Tavern Brawl from high adventurer debt (> 60g)
    if (hasTavern) {
        for (const auto& n : gs.npcs) {
            if (n.isAdventurer && n.npcDebt > 60.0f) {
                DramaEvent ev;
                ev.type = DRAMA_TAVERN_BRAWL;
                ev.targetNpcId = n.id;
                ev.active = true;
                ev.title = TR("외상 누적 · 주점 난동", "Debt Dispute at Tavern");
                ev.desc = (GetLanguage() == LANG_KO)
                    ? (n.name + "의 외상(" + std::to_string((int)n.npcDebt) + "g)으로 주점에서 소란이 벌어졌습니다.")
                    : (n.name + "'s arrears (" + std::to_string((int)n.npcDebt) + "g) sparked a tavern brawl.");
                ev.optALabel = TR("경비 진압 (황실+3 · 소요+5)", "Crackdown (Crown+3 · Unrest+5)");
                ev.optBLabel = TR("외상 30g 유예 (민심+8 · 길드+4)", "Forgive 30g (Mood+8 · Adv+4)");
                gs.activeDrama = ev;
                gs.lastDramaType = ev.type;
                ShowBanner(gs, TR("영지 사건 발생: [L] 연대기에서 중재하세요.", "Settlement Event: Resolve in Chronicle [L]."), COLOR_HUNGER, 3.5f);
                return true;
            }
        }
    }

    // Collect all eligible Drama events (2..8) and rotate cleanly so later events are never starved!
    struct DramaCand { DramaEvent ev; std::string banner; Color col; };
    std::vector<DramaCand> cands;

    // 2. Pilgrim Boom from Named Weapon or Lv3+ Hero
    if ((hasTavern || hasInn) && gs.pilgrimBoomDays <= 0) {
        for (const auto& n : gs.npcs) {
            if (n.isAdventurer && (n.namedTrait > 0 || n.adventurerLevel >= 3)) {
                DramaEvent ev;
                ev.type = DRAMA_PILGRIM_BOOM;
                ev.targetNpcId = n.id;
                ev.active = true;
                ev.title = TR("유명 영웅 순례자 유입", "Pilgrims Flock to Hero");
                ev.desc = (GetLanguage() == LANG_KO)
                    ? (n.name + "의 명성을 듣고 외부 상인과 여행객이 영지로 몰려듭니다.")
                    : ("Travelers and merchants arrive to witness " + n.name + "'s renown.");
                ev.optALabel = TR("특별 연회 (80g · 4일 +50% · 상인+4)", "Host Feast (80g · 4d · Mer+4)");
                ev.optBLabel = TR("평상시 운영 (2일 +50%)", "Standard (2d +50%)");
                cands.push_back(DramaCand{ ev, TR("영지 사건: 순례자 유입 — [L]에서 선택하세요.", "Event: Pilgrim Boom — Choose in Chronicle [L]."), COLOR_GOLD });
                break;
            }
        }
    }

    // 3. Hero Bonding & Retirement Settlement -> Becomes Veteran Drillmaster!
    for (const auto& n : gs.npcs) {
        if (!n.isAdventurer || n.isHiredMerc) continue;
        bool bonded = false;
        for (const auto& rel : n.relations) {
            if (rel.opinion >= 60) { bonded = true; break; }
        }
        if (bonded) {
            DramaEvent ev;
            ev.type = DRAMA_HERO_SETTLEMENT;
            ev.targetNpcId = n.id;
            ev.active = true;
            ev.title = TR("모험가의 영지 정착·교관 청원", "Hero Retires as Keep Drillmaster");
            ev.desc = (GetLanguage() == LANG_KO)
                ? ("모험가 " + n.name + "이(가) 주민과 깊은 유대를 맺고 민병대 교관 정착을 청원했습니다.")
                : ("Adventurer " + n.name + " bonded with citizens and offers to settle as Drillmaster.");
            ev.optALabel = TR("은퇴·교관 승인 (50g · 병력공+10%)", "Approve Drillmaster (50g · +10% ATK)");
            ev.optBLabel = TR("길드 현역 유지 (명성+10 · 기분+10)", "Keep Active Hero (Renown+10)");
            cands.push_back(DramaCand{ ev, TR("영지 사건: 모험가 정착 청원 — [L] 확인", "Event: Adventurer Settlement — Check [L]"), COLOR_SURPLUS });
            break;
        }
    }

    // 4. Youth Inspired by Hero at Tavern -> Recruit as Lv1 Adventurer
    if (hasTavern) {
        bool hasVeteranHero = false;
        int civCount = 0;
        int youthIdx = -1;
        int adultFallbackIdx = -1;
        for (size_t i = 0; i < gs.npcs.size(); ++i) {
            const NPC& n = gs.npcs[i];
            if (n.isAdventurer && (n.adventurerLevel >= 2 || n.weaponKills >= 1)) hasVeteranHero = true;
            if (!n.isAdventurer && !n.isLord) {
                civCount++;
                if (!n.isGuard && !n.isMilitia && n.ageStage != AGE_CHILD && n.ageStage != AGE_ELDER) {
                    if (n.ageStage == AGE_YOUTH && youthIdx < 0) youthIdx = (int)i;
                    else if (adultFallbackIdx < 0) adultFallbackIdx = (int)i;
                }
            }
        }
        int recruitIdx = (youthIdx >= 0) ? youthIdx : adultFallbackIdx;
        if (hasVeteranHero && civCount >= 4 && recruitIdx >= 0) {
            const NPC& y = gs.npcs[recruitIdx];
            DramaEvent ev;
            ev.type = DRAMA_TAVERN_RECRUIT;
            ev.targetNpcId = y.id;
            ev.active = true;
            ev.title = TR("주점 무용담 · 모험가 지원", "Tavern Tale · Youth Aspires");
            ev.desc = (GetLanguage() == LANG_KO)
                ? ("주민 " + y.name + "이(가) 주점 무용담에 감화되어 모험가 길드 입단을 원합니다.")
                : ("Citizen " + y.name + " was inspired at the tavern and asks to join the Guild.");
            ev.optALabel = TR("지원 허가 (모험가 전직 · 길드+4)", "Allow (Become Adv · Guild+4)");
            ev.optBLabel = TR("만류 (노동력 유지 · 기분-5)", "Decline (Keep Worker)");
            cands.push_back(DramaCand{ ev, TR("영지 사건: 청년 모험가 지원 — [L] 확인", "Event: Youth Aspires to Guild — Check [L]"), COLOR_GOLD });
        }
    }

    // 5. Master Forge Commission (if Blacksmith + Runic Weapon in stock)
    if (hasSmith && gs.townRareWeapons >= 1) {
        DramaEvent ev;
        ev.type = DRAMA_FORGE_COMMISSION;
        ev.targetNpcId = -1;
        ev.active = true;
        ev.title = TR("방랑 명사의 룬 블레이드 특별 의뢰", "Champion's Runic Blade Commission");
        ev.desc = TR("제국 순회 기사가 영지 대장간의 명성을 듣고 룬 블레이드 1정을 고가에 매입하려 합니다.",
                     "A traveling Imperial Champion offers top gold for one of your Runic Blades.");
        ev.optALabel = TR("룬 무기 납품 (+320g · 황실+6 · 길드+4)", "Sell 1 Runic (+320g · Crown+6)");
        ev.optBLabel = TR("거절 (영지 무기고 보존)", "Decline (Keep Armory)");
        cands.push_back(DramaCand{ ev, TR("영지 사건: 룬 무기 특별 의뢰 — [L] 확인", "Event: Runic Commission — Check [L]"), COLOR_GOLD });
    }

    // 6. Black-Market Smuggler Ring (Dark Core offer vs Crown Rep)
    if (gs.gold >= 140 && gs.totalDaysElapsed >= 6) {
        DramaEvent ev;
        ev.type = DRAMA_SMUGGLER_RING;
        ev.targetNpcId = -1;
        ev.active = true;
        ev.title = TR("암시장 밀수단의 어둠의 핵 거래", "Smugglers Offer Dark Cores");
        ev.desc = TR("야밤의 밀수단이 어둠의 핵 2개를 140g에 넘기겠다고 제안합니다. 황실이 알면 문책할 것입니다.",
                     "Night smugglers offer 2 Dark Cores for 140g. The Crown will not approve.");
        ev.optALabel = TR("비밀 매입 (-140g · 핵+2 · 황실-8)", "Buy (-140g · +2 Core · Crown-8)");
        ev.optBLabel = TR("밀수단 체포 (황실+6 · +40g 몰수)", "Arrest (Crown+6 · +40g)");
        cands.push_back(DramaCand{ ev, TR("영지 사건: 암시장 밀수 제안 — [L] 확인", "Event: Smuggler Offer — Check [L]"), COLOR_DARK_CORE });
    }

    // 7. Winter Grain Hoarding by wealthiest family
    if (gs.currentSeason == WINTER && (gs.townMeat + gs.townPlant) < 90 && !gs.families.empty()) {
        int richIdx = -1;
        for (size_t i = 0; i < gs.families.size(); ++i) {
            if (gs.families[i].gold >= 180.0f) { richIdx = (int)i; break; }
        }
        if (richIdx >= 0) {
            DramaEvent ev;
            ev.type = DRAMA_GRAIN_HOARDING;
            ev.targetNpcId = gs.families[richIdx].familyId;
            ev.active = true;
            ev.title = TR("혹한기 유력 가문의 식량 매점매석", "Winter Grain Hoarding");
            ev.desc = (GetLanguage() == LANG_KO)
                ? (gs.families[richIdx].surname + " 가문이 겨울 비상 곡물을 비축해 주민 불만이 고조됩니다.")
                : (gs.families[richIdx].surname + " family is hoarding winter rations, sparking unrest.");
            ev.optALabel = TR("강제 배급 징발 (식량+45 · 소요-15 · 상인-6)", "Seize (+45 Food · Unrest-15)");
            ev.optBLabel = TR("사유재산 보호 (상인+6 · 소요+12)", "Protect Property (Mer+6 · Unrest+12)");
            cands.push_back(DramaCand{ ev, TR("영지 사건: 동계 식량 매점 — [L] 확인", "Event: Winter Grain Hoarding — Check [L]"), COLOR_HUNGER });
        }
    }

    // 8. Hero Rivalry Duel (2+ adventurers in town)
    int advA = -1, advB = -1;
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer) {
            if (advA < 0) advA = n.id;
            else { advB = n.id; break; }
        }
    }
    if (advA >= 0 && advB >= 0 && gs.totalDaysElapsed >= 8) {
        DramaEvent ev;
        ev.type = DRAMA_HERO_DUEL;
        ev.targetNpcId = advA;
        ev.active = true;
        ev.title = TR("모험가 라이벌 비무 결투", "Rival Heroes Challenge to Duel");
        ev.desc = TR("영지 모험가들이 최강의 자리를 놓고 광장 비무 시합을 청원했습니다.",
                     "Two proud adventurers request an official plaza duel for glory.");
        ev.optALabel = TR("비무 대회 후원 (-50g · 명성+25 · 사기+15)", "Sponsor (-50g · Renown+25)");
        ev.optBLabel = TR("화해 중재 (파티 결속 · 전원 경험치+40)", "Mediate (Bonds · +40 XP)");
        cands.push_back(DramaCand{ ev, TR("영지 사건: 영웅 비무 결투 — [L] 확인", "Event: Hero Duel — Check [L]"), COLOR_GOLD });
    }

    if (cands.empty()) return false;
    std::vector<int> pool;
    for (int ci = 0; ci < (int)cands.size(); ++ci) {
        if (cands[ci].ev.type != gs.lastDramaType) pool.push_back(ci);
    }
    int pickIdx = pool.empty() ? 0 : pool[(size_t)GetRandomValue(0, (int)pool.size() - 1)];
    gs.activeDrama = cands[pickIdx].ev;
    gs.lastDramaType = cands[pickIdx].ev.type;
    ShowBanner(gs, cands[pickIdx].banner, cands[pickIdx].col, 3.5f);
    return true;
}

bool ResolveDramaEvent(GameState& gs, bool chooseOptionA) {
    if (!gs.activeDrama.active) return false;
    DramaEvent ev = gs.activeDrama;
    gs.activeDrama = DramaEvent{};
    gs.dramaCooldownDays = 3; // Cooldown guard eliminates daily drama spam

    int idx = FindNpcById(gs, ev.targetNpcId);
    std::string logMsg;

    if (ev.type == DRAMA_TAVERN_RECRUIT) {
        if (chooseOptionA && idx >= 0 && !gs.npcs[idx].isAdventurer) {
            NPC& n = gs.npcs[idx];
            int clsCounts[ADV_CLASS_COUNT] = { 0, 0, 0, 0 };
            for (const auto& other : gs.npcs) if (other.isAdventurer) clsCounts[(int)other.advClass]++;
            int bestCls = 0;
            for (int c = 1; c < ADV_CLASS_COUNT; ++c) if (clsCounts[c] < clsCounts[bestCls]) bestCls = c;
            n.isAdventurer = true;
            n.advClass = (AdventurerClass)bestCls;
            n.health = GetAdventurerMaxHp(n);
            n.adventurerLevel = 1;
            n.adventurerExp = 0.0f;
            n.npcGold = 50.0f;
            n.npcDebt = 0.0f;
            n.mood = 100.0f;
            n.isWorking = false;
            n.workplaceType = 0;
            n.homeX = -1; n.homeY = -1;
            n.path.clear();
            n.isIdle = true;
            UpdateAdventurerParties(gs);
            AdjustFactionRep(gs, FACTION_ADVENTURERS, 4);
            logMsg = (GetLanguage() == LANG_KO)
                ? ("주민 " + n.name + "이(가) 모험가 길드에 입단했습니다.")
                : ("Citizen " + n.name + " joined the Adventurer Guild.");
        } else {
            if (idx >= 0) gs.npcs[idx].mood = fmaxf(0.0f, gs.npcs[idx].mood - 5.0f);
            logMsg = TR("청년의 모험가 지원을 만류해 가문 노동을 유지했습니다.", "Kept aspiring youth with their family.");
        }
    } else if (ev.type == DRAMA_PILGRIM_BOOM) {
        if (chooseOptionA && gs.gold >= 80) {
            gs.gold -= 80;
            gs.econ.dailyWagesPaid += 80;
            gs.pilgrimBoomDays = 4;
            AdjustFactionRep(gs, FACTION_MERCHANTS, 4);
            gs.settlementUnrest = fmaxf(0.0f, gs.settlementUnrest - 8.0f);
            for (auto& n : gs.npcs) n.mood = fminf(100.0f, n.mood + 12.0f);
            logMsg = TR("특별 연회 개최 (-80g) — 4일간 숙박·주점 호황 (+50%)", "Hosted Grand Feast (-80g) — 4d +50% service boom");
        } else {
            gs.pilgrimBoomDays = 2;
            logMsg = TR("순례자 유입 — 2일간 숙박·주점 매출 +50%", "Pilgrim influx — 2d +50% service boom");
        }
    } else if (ev.type == DRAMA_TAVERN_BRAWL) {
        if (chooseOptionA) {
            if (idx >= 0) gs.npcs[idx].mood = fmaxf(0.0f, gs.npcs[idx].mood - 10.0f);
            AdjustFactionRep(gs, FACTION_CROWN, 3);
            gs.settlementUnrest = fminf(100.0f, gs.settlementUnrest + 5.0f);
            logMsg = TR("경비대가 주점 소란을 진압해 치안을 유지했습니다.", "Guards quelled the tavern brawl.");
        } else {
            if (idx >= 0) {
                gs.npcs[idx].npcDebt = fmaxf(0.0f, gs.npcs[idx].npcDebt - 30.0f);
                gs.npcs[idx].mood = fminf(100.0f, gs.npcs[idx].mood + 15.0f);
            }
            AdjustFactionRep(gs, FACTION_ADVENTURERS, 4);
            gs.settlementUnrest = fmaxf(0.0f, gs.settlementUnrest - 6.0f);
            for (auto& n : gs.npcs) if (!n.isAdventurer) n.mood = fminf(100.0f, n.mood + 8.0f);
            logMsg = TR("영주의 중재로 외상 30g을 유예하고 갈등을 해소했습니다.", "Lord mediated tavern dispute (-30g debt, +8 mood).");
        }
    } else if (ev.type == DRAMA_HERO_SETTLEMENT) {
        if (idx >= 0 && chooseOptionA) {
            NPC& n = gs.npcs[idx];
            bool gifted = (gs.gold >= 50);
            if (gifted) { gs.gold -= 50; gs.econ.dailyWagesPaid += 50; }
            if (n.weaponTier >= 1 && n.namedTrait > 0) RecoverNamedWeaponToVault(gs, n);
            float personalSavings = n.npcGold;
            n.npcGold = 0.0f;
            n.isAdventurer = false;
            n.isHiredMerc = false;
            n.partyId = 0;
            n.activeQuestId = -1;
            n.homeX = -1; n.homeY = -1;
            if (n.familyId <= 0) {
                n.familyId = 1;
                n.familyName = GetFamilyNameById(gs, 1);
            }
            if (FamilyAccount* fa = FindFamilyAccount(gs, n.familyId)) {
                fa->gold += personalSavings; // Preserve retiring hero's savings inside Family Treasury!
            }
            SyncFamilyAccountsFromNpcs(gs);
            UpdateAdventurerParties(gs);
            n.familyWorkDone += gifted ? 10 : 5;
            n.mood = 100.0f;
            gs.veteranDrillmasters = std::min(3, gs.veteranDrillmasters + 1);
            logMsg = (GetLanguage() == LANG_KO)
                ? ("영웅 " + n.name + " 은퇴 정착! 영지 교관 취임 (병력 공격력 +" + std::to_string(gs.veteranDrillmasters * 10) + "%)")
                : ("Veteran " + n.name + " retired as Drillmaster (Garrison ATK +" + std::to_string(gs.veteranDrillmasters * 10) + "%)!");
        } else if (idx >= 0) {
            gs.npcs[idx].mood = fminf(100.0f, gs.npcs[idx].mood + 10.0f);
            AddGuildReputation(gs, 10);
            logMsg = (GetLanguage() == LANG_KO)
                ? ("영웅 " + gs.npcs[idx].name + "이(가) 길드 현역으로 남아 계속 싸웁니다 (명성 +10).")
                : ("Hero " + gs.npcs[idx].name + " stays active in the Guild (Renown +10).");
        } else {
            logMsg = TR("모험가 정착 청원이 처리되었습니다.", "Adventurer settlement concluded.");
        }
    } else if (ev.type == DRAMA_FORGE_COMMISSION) {
        if (chooseOptionA && gs.townRareWeapons >= 1) {
            gs.townRareWeapons--;
            gs.gold += 320;
            gs.econ.dailyServiceIncome += 320;
            AdjustFactionRep(gs, FACTION_CROWN, 6);
            AdjustFactionRep(gs, FACTION_ADVENTURERS, 4);
            logMsg = TR("룬 블레이드 특별 납품 완료 (+320g · 황실+6 · 길드+4)", "Runic Blade delivered to Champion (+320g · Crown+6)");
        } else {
            logMsg = TR("특별 납품을 정중히 거절하고 영지 무기고를 지켰습니다.", "Declined commission to preserve keep armory.");
        }
    } else if (ev.type == DRAMA_SMUGGLER_RING) {
        if (chooseOptionA && gs.gold >= 140) {
            gs.gold -= 140;
            gs.econ.dailyMarketNet -= 140;
            gs.townDarkCore += 2;
            AdjustFactionRep(gs, FACTION_CROWN, -8);
            AdjustFactionRep(gs, FACTION_CLERGY, -4);
            logMsg = TR("암시장에서 어둠의 핵 2개를 비밀 매입했습니다 (-140g · 황실-8)", "Bought 2 Dark Cores from smugglers (-140g · Crown-8)");
        } else {
            gs.gold += 40;
            gs.econ.dailyTax += 40;
            AdjustFactionRep(gs, FACTION_CROWN, 6);
            logMsg = TR("밀수단을 체포해 압수금 +40g을 국고에 환수했습니다 (황실+6)", "Arrested smugglers (+40g seized · Crown+6)");
        }
    } else if (ev.type == DRAMA_GRAIN_HOARDING) {
        if (chooseOptionA) {
            gs.townPlant += 45;
            gs.settlementUnrest = fmaxf(0.0f, gs.settlementUnrest - 15.0f);
            AdjustFactionRep(gs, FACTION_MERCHANTS, -6);
            AdjustFactionRep(gs, FACTION_CLERGY, 4);
            logMsg = TR("비축 곡물을 강제 배급해 소요를 진정시켰습니다 (식량+45)", "Seized hoarded grain for public rations (+45 Food)");
        } else {
            AdjustFactionRep(gs, FACTION_MERCHANTS, 6);
            gs.settlementUnrest = fminf(100.0f, gs.settlementUnrest + 12.0f);
            logMsg = TR("가문 사유재산을 보호했습니다 (상인+6 · 소요+12)", "Protected family grain property (Merchants+6 · Unrest+12)");
        }
    } else if (ev.type == DRAMA_HERO_DUEL) {
        if (chooseOptionA && gs.gold >= 50) {
            gs.gold -= 50;
            gs.econ.dailyQuestSpent += 50;
            AddGuildReputation(gs, 25);
            for (auto& n : gs.npcs) {
                n.morale = fminf(100.0f, n.morale + 15.0f);
                n.mood = fminf(100.0f, n.mood + 8.0f);
            }
            logMsg = TR("광장 영웅 비무 대회가 성황리에 열렸습니다 (명성+25 · 사기+15)", "Sponsored Hero Tournament (Renown+25 · Morale+15)");
        } else {
            for (auto& n : gs.npcs) {
                if (n.isAdventurer) {
                    n.adventurerExp += 40.0f;
                    if (n.adventurerExp >= 100.0f) {
                        n.adventurerLevel++;
                        n.adventurerExp -= 100.0f;
                        TryPromoteAdventurerArchetype(gs, n);
                    }
                }
            }
            logMsg = TR("영주의 중재로 영웅들이 합동 훈련으로 결속을 다졌습니다 (+40 XP)", "Mediated rival duel into joint training (+40 XP)");
        }
    }

    if (!logMsg.empty()) {
        ShowBanner(gs, logMsg, COLOR_GOLD, 3.5f);
        AddChronicleEntry(gs, 4, logMsg);
    }
    return true;
}

// ============================================================================
// M4-4: 5 FRONTIER BIOMES (T-26), MULTI-HOLDING SUPPLY (T-18), 4 FACTIONS & 6 EDICTS (T-27)
// ============================================================================
BiomeType GetSectorBiome(int sector) {
    if (sector <= 1) return BIOME_PLAINS;
    if (sector == 2) return BIOME_HIGHLANDS;
    if (sector == 3) return BIOME_MARSH;
    if (sector == 4) return BIOME_TUNDRA;
    return BIOME_ASHLANDS;
}

const char* GetBiomeName(BiomeType biome) {
    switch (biome) {
        case BIOME_PLAINS:    return TR("제국 변방 평원", "Heartland Plains");
        case BIOME_HIGHLANDS: return TR("철혈 고산 협곡", "Iron Highlands");
        case BIOME_MARSH:     return TR("역병 안개 늪지", "Blighted Marsh");
        case BIOME_TUNDRA:    return TR("혹한 백설 툰드라", "Frozen Tundra");
        case BIOME_ASHLANDS:  return TR("마계 잿빛 황무지", "Demon Ashlands");
        default:              return TR("제국 변방 평원", "Heartland Plains");
    }
}

const char* GetBiomeShortName(BiomeType biome) {
    switch (biome) {
        case BIOME_PLAINS:    return TR("평원", "Plains");
        case BIOME_HIGHLANDS: return TR("고산", "Highland");
        case BIOME_MARSH:     return TR("늪지", "Marsh");
        case BIOME_TUNDRA:    return TR("설원", "Tundra");
        case BIOME_ASHLANDS:  return TR("황무지", "Ashland");
        default:              return TR("평원", "Plains");
    }
}

const char* GetBiomeEffectDesc(BiomeType biome) {
    switch (biome) {
        case BIOME_PLAINS:    return TR("균형 4계절 · 표준 농사 및 벌목", "Balanced 4 seasons · Standard yields");
        case BIOME_HIGHLANDS: return TR("대장간 속도 +30% · 농작물 성장 -40%", "Smith +30% speed · Crops -40% growth");
        case BIOME_MARSH:     return TR("슬라임·가죽 2배 드랍 · 농작물 -15%", "2x Slime/Leather drops · Crops -15%");
        case BIOME_TUNDRA:    return TR("혹한 체온소모 1.6x · 농사 25% · 포상 +40%", "Cold 1.6x · Crops 25% · Bounty +40%");
        case BIOME_ASHLANDS:  return TR("어둠의 핵 2배 · 자연회복 0 · 침공 25% 빠름", "2x Dark Core · No regen · Faster raids");
        default:              return "";
    }
}

float GetBiomeFarmGrowthMult(BiomeType biome) {
    switch (biome) {
        case BIOME_HIGHLANDS: return 0.60f;
        case BIOME_MARSH:     return 0.85f;
        case BIOME_TUNDRA:    return 0.25f;
        case BIOME_ASHLANDS:  return 0.50f;
        default:              return 1.00f;
    }
}

float GetBiomeWarmthDrainMult(BiomeType biome) {
    switch (biome) {
        case BIOME_HIGHLANDS: return 1.15f;
        case BIOME_TUNDRA:    return 1.60f;
        case BIOME_ASHLANDS:  return 0.85f;
        default:              return 1.00f;
    }
}

float GetBiomeSmithSpeedMult(BiomeType biome) {
    switch (biome) {
        case BIOME_HIGHLANDS: return 1.30f;
        case BIOME_ASHLANDS:  return 1.15f;
        default:              return 1.00f;
    }
}

const char* GetSupplyFocusName(SupplyFocus focus) {
    switch (focus) {
        case SUPPLY_FOOD: return TR("식량 보급", "Food");
        case SUPPLY_WOOD: return TR("땔감 보급", "Wood");
        case SUPPLY_ARMS: return TR("무기 보급", "Arms");
        case SUPPLY_GOLD: return TR("세금 상납", "Gold");
        default:          return TR("식량 보급", "Food");
    }
}

SectorHolding BuildHoldingSnapshot(const GameState& gs) {
    SectorHolding h;
    h.sector = gs.frontierSector;
    h.biome = gs.currentBiome;
    int civCount = 0;
    for (const auto& n : gs.npcs) {
        if (!n.isLord) civCount++;
    }
    h.population = std::max(5, civCount);
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.isRuined) continue;
            if (b.type == FARMLAND) h.farms++;
            else if (b.type == WOODCUTTER) h.woodcutters++;
            else if (b.type == BLACKSMITH) h.blacksmiths++;
        }
    }
    // Abstract daily net output (~0.85 efficiency, biome-weighted)
    float farmBiome = GetBiomeFarmGrowthMult(h.biome);
    float smithBiome = GetBiomeSmithSpeedMult(h.biome);
    h.dailyFood    = std::max(6, (int)roundf((float)std::max(1, h.farms) * 14.0f * farmBiome * 0.85f));
    h.dailyWood    = std::max(5, (int)roundf((float)std::max(1, h.woodcutters) * 10.0f * 0.85f));
    h.dailyWeapons = (h.blacksmiths > 0) ? std::max(1, (int)roundf((float)h.blacksmiths * 0.55f * smithBiome)) : 0;
    h.dailyGold    = std::max(15, (int)roundf((float)h.population * 5.0f * 0.85f));
    return h;
}

void AdvanceToNextFrontierSector(GameState& gs) {
    if (gs.lordDeployed) RecallLordToHall(gs);
    if (gs.activeCaravan.active) CompleteSupplyCaravanDelivery(gs);

    SectorHolding snap = BuildHoldingSnapshot(gs);
    bool updated = false;
    for (auto& existing : gs.holdings) {
        if (existing.sector == snap.sector) {
            existing = snap;
            updated = true;
            break;
        }
    }
    if (!updated) gs.holdings.push_back(snap);

    AdjustFactionRep(gs, FACTION_CROWN, 10);
    AdjustFactionRep(gs, FACTION_MERCHANTS, 5);

    int nextSec = gs.frontierSector + 1;
    std::string archLog = (GetLanguage() == LANG_KO)
        ? (std::to_string(snap.sector) + "구역(" + GetBiomeShortName(snap.biome) + ") 본진 편입 · 보급선 가동")
        : ("Sector " + std::to_string(snap.sector) + " (" + GetBiomeShortName(snap.biome) + ") archived as supply holding");
    AddChronicleEntry(gs, 0, archLog, 20, 20);
    InitFrontierMap(gs, nextSec, gs.lordOrigin, false);
}

bool InvestInHolding(GameState& gs, int holdingIdx) {
    if (holdingIdx < 0 || holdingIdx >= (int)gs.holdings.size()) return false;
    if (gs.gold < 200) {
        ShowBanner(gs, TR("본진 확충 투자에 200g가 필요합니다.", "Need 200g to invest in rear holding."), COLOR_HEALTH, 2.2f);
        return false;
    }
    gs.gold -= 200;
    gs.econ.dailyWagesPaid += 200;
    SectorHolding& h = gs.holdings[holdingIdx];
    h.dailyFood = std::max(h.dailyFood + 3, (int)roundf((float)h.dailyFood * 1.25f));
    h.dailyWood = std::max(h.dailyWood + 2, (int)roundf((float)h.dailyWood * 1.25f));
    h.dailyGold = std::max(h.dailyGold + 5, (int)roundf((float)h.dailyGold * 1.25f));
    if (h.blacksmiths > 0) h.dailyWeapons += 1;
    AdjustFactionRep(gs, FACTION_MERCHANTS, 3);
    std::string msg = (GetLanguage() == LANG_KO)
        ? (std::to_string(h.sector) + "구역 본진 설비 확충 (-200g · 일일 보급 +25%)")
        : ("Expanded Sector " + std::to_string(h.sector) + " holding (-200g · +25% output)");
    ShowBanner(gs, msg, COLOR_SURPLUS, 3.2f);
    return true;
}

bool SpawnSupplyCaravan(GameState& gs) {
    if (gs.holdings.empty() || gs.activeCaravan.active) return false;
    int sumFood = 0, sumWood = 0, sumWeapons = 0, sumGold = 0;
    bool anySmith = false;
    for (auto& h : gs.holdings) {
        if (h.blacksmiths > 0) anySmith = true;
        sumFood    += h.storedFood;    h.storedFood = 0;
        sumWood    += h.storedWood;    h.storedWood = 0;
        sumWeapons += h.storedWeapons; h.storedWeapons = 0;
        sumGold    += h.storedGold;    h.storedGold = 0;
    }
    if (sumFood <= 0 && sumWood <= 0 && sumWeapons <= 0 && sumGold <= 0) return false;

    // Apply real Supply Focus trade-off (+50% focused cargo, -15% non-focused)
    sumFood    = (int)roundf((float)sumFood    * ((gs.supplyFocus == SUPPLY_FOOD) ? 1.50f : 0.85f));
    sumWood    = (int)roundf((float)sumWood    * ((gs.supplyFocus == SUPPLY_WOOD) ? 1.50f : 0.85f));
    sumGold    = (int)roundf((float)sumGold    * ((gs.supplyFocus == SUPPLY_GOLD) ? 1.50f : 0.85f));
    if (gs.supplyFocus == SUPPLY_ARMS && (anySmith || sumWeapons > 0)) sumWeapons = std::max(1, (int)roundf((float)sumWeapons * 1.50f) + 1);
    else sumWeapons = (int)roundf((float)sumWeapons * 0.85f);

    if (gs.activeLegacyPerk == ENDING_GOLDEN_FREE_CITY) {
        sumFood    = (int)roundf((float)sumFood * 1.25f);
        sumWood    = (int)roundf((float)sumWood * 1.25f);
        sumGold    = (int)roundf((float)sumGold * 1.25f);
    }

    int escortFee = (gs.factionRep[FACTION_MERCHANTS] < 30) ? 50 : 25;
    bool protectedByCharter = HasEdict(gs, EDICT_GUILD_CHARTER);
    bool escorted = protectedByCharter;
    if (!protectedByCharter && gs.caravanEscort && gs.gold >= escortFee) {
        gs.gold -= escortFee;
        gs.econ.dailyWagesPaid += escortFee;
        escorted = true;
    }

    int raidChance = escorted ? 0 : (gs.currentBiome == BIOME_ASHLANDS ? 40 : 25);
    bool ambushed = (raidChance > 0 && GetRandomValue(1, 100) <= raidChance);

    SupplyCaravan sc;
    sc.active = true;
    sc.gridPos = Vector2{ 20.0f, 38.0f };
    sc.hp = 140.0f;
    sc.maxHp = 140.0f;
    sc.food = sumFood;
    sc.wood = sumWood;
    sc.weapons = sumWeapons;
    sc.gold = sumGold;
    sc.escorted = escorted;
    sc.ambushed = ambushed;
    gs.activeCaravan = sc;

    if (ambushed) {
        // Spawn road bandits right beside the South Road cart (within 7t ambush aggro!) heading straight at the cart!
        Monster b1 = SpawnMonster(gs, WOLF, 1, 19, 35, -1);
        b1.roamTarget = Vector2{ 20.0f, 36.0f };
        b1.roamTimer = 25.0f;
        Monster b2 = SpawnMonster(gs, ORC,  1, 21, 35, -1);
        b2.roamTarget = Vector2{ 20.0f, 36.0f };
        b2.roamTimer = 25.0f;
        gs.monsters.push_back(b1);
        gs.monsters.push_back(b2);
        ShowBanner(gs, TR("경고: 남부 가도 보급 마차에 약탈자 매복! 병력으로 호위하세요!",
                          "ALERT: Raiders ambushed the South Road Supply Caravan!"), COLOR_HEALTH, 4.0f);
    } else {
        ShowBanner(gs, TR("본진 보급 마차가 남부 가도로 진입했습니다.",
                          "Supply Caravan entered the South Road toward Town Square."), COLOR_GOLD, 2.8f);
    }
    return true;
}

void CompleteSupplyCaravanDelivery(GameState& gs) {
    if (!gs.activeCaravan.active) return;
    SupplyCaravan sc = gs.activeCaravan;
    gs.activeCaravan = SupplyCaravan{};

    float hpRatio = fmaxf(0.35f, fminf(1.0f, sc.hp / fmaxf(1.0f, sc.maxHp)));
    bool damaged = (sc.ambushed && hpRatio < 0.95f);
    int dFood = (int)roundf((float)sc.food * hpRatio);
    int dWood = (int)roundf((float)sc.wood * hpRatio);
    int dArms = (hpRatio < 0.65f) ? std::max(0, sc.weapons / 2) : sc.weapons;
    int dGold = (int)roundf((float)sc.gold * hpRatio);

    if (damaged) {
        gs.totalCaravansRaided++;
        AdjustFactionRep(gs, FACTION_CROWN, -3);
        AdjustFactionRep(gs, FACTION_MERCHANTS, -3);
    } else {
        AdjustFactionRep(gs, FACTION_MERCHANTS, sc.ambushed ? 5 : 2);
    }

    gs.townPlant    += dFood;
    gs.townFirewood += dWood;
    gs.townWeapons  += dArms;
    gs.gold         += dGold;
    gs.econ.dailyServiceIncome += dGold;
    gs.totalCaravansArrived++;
    gs.caravanDeliveredThisCycle = true;

    std::string cMsg = (GetLanguage() == LANG_KO)
        ? (std::string(damaged ? "보급 마차 피습! 잔여 도착: 식량+" : "본진 보급 마차 도착: 식량+") +
           std::to_string(dFood) + " · 땔감+" + std::to_string(dWood) +
           " · 무기+" + std::to_string(dArms) + " · +" + std::to_string(dGold) + "g")
        : (std::string(damaged ? "Supply Caravan Raided! Salvaged: Food+" : "Supply Caravan Arrived: Food+") +
           std::to_string(dFood) + " · Wood+" + std::to_string(dWood) +
           " · Arms+" + std::to_string(dArms) + " · +" + std::to_string(dGold) + "g");
    ShowBanner(gs, cMsg, damaged ? COLOR_HEALTH : COLOR_SURPLUS, 4.0f);
    SpawnWorldEffect(gs, Vector2{ 20.0f, 20.0f }, 2.0f, COLOR_SURPLUS, 2, 0.7f);
    if (gs.totalCaravansArrived == 1 || damaged) {
        AddChronicleEntry(gs, damaged ? 3 : 0, cMsg, 20, 20);
    }
}

bool ProcessDailyHoldingsAndCaravan(GameState& gs) {
    if (gs.holdings.empty()) return false;

    for (auto& h : gs.holdings) {
        float seasonFoodMult = (gs.currentSeason == WINTER && h.biome == BIOME_PLAINS) ? 0.80f : 1.0f;
        h.storedFood    += std::max(1, (int)roundf((float)h.dailyFood * seasonFoodMult));
        h.storedWood    += h.dailyWood;
        h.storedWeapons += h.dailyWeapons;
        h.storedGold    += h.dailyGold;
    }

    gs.caravanDayCounter++;
    if (gs.caravanDayCounter == 2 && !gs.activeCaravan.active && !gs.caravanDeliveredThisCycle) {
        // Dispatch visible physical caravan along South Road on Day 2 so player watches/escorts it!
        SpawnSupplyCaravan(gs);
        return false;
    }
    if (gs.caravanDayCounter < 3) return false;
    gs.caravanDayCounter = 0;

    if (gs.caravanDeliveredThisCycle) {
        // Already physically arrived & paid escort fee during this 3-day cycle; roll surplus into next cycle!
        gs.caravanDeliveredThisCycle = false;
        return true;
    }
    if (!gs.activeCaravan.active) {
        SpawnSupplyCaravan(gs);
    }
    if (gs.activeCaravan.active) {
        // Add final 3rd day's accrued holding yield (with supplyFocus & Free City Legacy Perk!) into arriving caravan
        int addF = 0, addW = 0, addA = 0, addG = 0;
        for (auto& h : gs.holdings) {
            addF += h.storedFood;    h.storedFood = 0;
            addW += h.storedWood;    h.storedWood = 0;
            addA += h.storedWeapons; h.storedWeapons = 0;
            addG += h.storedGold;    h.storedGold = 0;
        }
        if (gs.supplyFocus == SUPPLY_FOOD) addF = (int)roundf((float)addF * 1.40f);
        else if (gs.supplyFocus == SUPPLY_ARMS) addA += std::max(1, (int)gs.holdings.size());
        else if (gs.supplyFocus == SUPPLY_GOLD) addG = (int)roundf((float)addG * 1.40f);
        if (gs.activeLegacyPerk == ENDING_GOLDEN_FREE_CITY) {
            addF = (int)roundf((float)addF * 1.25f);
            addW = (int)roundf((float)addW * 1.25f);
            addG = (int)roundf((float)addG * 1.25f);
        }
        gs.activeCaravan.food    += addF;
        gs.activeCaravan.wood    += addW;
        gs.activeCaravan.weapons += addA;
        gs.activeCaravan.gold    += addG;
        CompleteSupplyCaravanDelivery(gs);
        gs.caravanDeliveredThisCycle = false;
        return true;
    }
    return false;
}

const char* GetFactionName(FactionId f) {
    switch (f) {
        case FACTION_CROWN:       return TR("제국 황실", "Imperial Crown");
        case FACTION_MERCHANTS:   return TR("상인 길드", "Merchant Guild");
        case FACTION_ADVENTURERS: return TR("모험가 길드", "Adventurer Guild");
        case FACTION_CLERGY:      return TR("태양 성당 교단", "Solar Clergy");
        default:                  return "";
    }
}

const char* GetFactionBonusDesc(FactionId f) {
    switch (f) {
        case FACTION_CROWN:       return TR("75+: 세수 +15% · 계절 지원금 +150g", "75+: Tax +15% · +150g/season");
        case FACTION_MERCHANTS:   return TR("75+: 광장 시세 마진 +12% / 매입 -10%", "75+: Plaza +12% sell / -10% buy");
        case FACTION_ADVENTURERS: return TR("75+: 용병 고용 -15% · 신규 모험가 Lv2", "75+: Merc -15% · Lv2 Adventurers");
        case FACTION_CLERGY:      return TR("75+: 몬스터 피해 +15% · 민심 보호", "75+: +15% Monster DMG · Mood floor");
        default:                  return "";
    }
}

void AdjustFactionRep(GameState& gs, FactionId f, int delta) {
    int idx = (int)f;
    if (idx < 0 || idx >= (int)FACTION_COUNT) return;
    gs.factionRep[idx] = std::max(0, std::min(100, gs.factionRep[idx] + delta));
}

const char* GetEdictName(EdictType e) {
    switch (e) {
        case EDICT_WAR_CONSCRIPTION: return TR("전시 비상 징발령", "War Conscription");
        case EDICT_FREE_PORT:        return TR("모험가 면세 특구", "Adventurer Free Port");
        case EDICT_ARCANE_MINING:    return TR("이단 마력 채굴", "Arcane Mining");
        case EDICT_POOR_RELIEF:      return TR("구빈 무료 배급법", "Poor Relief Law");
        case EDICT_GUILD_CHARTER:    return TR("상단 보호 특허장", "Guild Charter");
        case EDICT_MARTIAL_LAW:      return TR("접경 계엄령", "Frontier Martial Law");
        default:                     return "";
    }
}

const char* GetEdictDesc(EdictType e) {
    switch (e) {
        case EDICT_WAR_CONSCRIPTION: return TR("민병·경비 공+20% / 작업 -15% · 상인-3", "Mil/Grd +20% ATK / Work -15%");
        case EDICT_FREE_PORT:        return TR("모험가 2x·용병-15% / 여관세 -25% · 황실-2", "Adv 2x·Merc-15% / Inn-25%");
        case EDICT_ARCANE_MINING:    return TR("룬·결계 효율 +35% / 교단 -6/계절", "Runic/Ward +35% / Clergy -6");
        case EDICT_POOR_RELIEF:      return TR("기아 긴급 배급·기분+4 / 매일 -12g", "No starvation·Mood+4 / -12g/d");
        case EDICT_GUILD_CHARTER:    return TR("마차 약탈 0%·광장+10% / 매일 -10g", "Safe caravans·Plaza+10% / -10g/d");
        case EDICT_MARTIAL_LAW:      return TR("망루+20%·사기보호 / 기분-3/일 · 교단-2", "Tower+20%·Morale+20% / Mood-3");
        default:                     return "";
    }
}

bool HasEdict(const GameState& gs, EdictType e) {
    int idx = (int)e;
    if (idx < 0 || idx >= (int)EDICT_COUNT) return false;
    return gs.activeEdicts[idx];
}

int CountActiveEdicts(const GameState& gs) {
    int cnt = 0;
    for (int i = 0; i < (int)EDICT_COUNT; ++i) {
        if (gs.activeEdicts[i]) cnt++;
    }
    return cnt;
}

bool ToggleEdict(GameState& gs, EdictType e) {
    int idx = (int)e;
    if (idx < 0 || idx >= (int)EDICT_COUNT) return false;
    if (gs.activeEdicts[idx]) {
        gs.activeEdicts[idx] = false;
        std::string msg = std::string(TR("칙령 해제: ", "Edict Revoked: ")) + GetEdictName(e);
        ShowBanner(gs, msg, COLOR_TEXT_MUTED, 2.5f);
        return true;
    }
    if (CountActiveEdicts(gs) >= 3) {
        ShowBanner(gs, TR("칙령은 최대 3개까지만 동시 발효할 수 있습니다!",
                          "Maximum 3 active Edicts allowed simultaneously!"), COLOR_HEALTH, 2.5f);
        return false;
    }
    gs.activeEdicts[idx] = true;
    std::string msg = std::string(TR("영지 칙령 발효: ", "Edict Enacted: ")) + GetEdictName(e);
    ShowBanner(gs, msg, COLOR_GOLD, 3.0f);
    return true;
}

void ProcessSeasonalFactionEdicts(GameState& gs) {
    // Tax policy impact
    if (gs.taxPolicy == 0) {
        AdjustFactionRep(gs, FACTION_MERCHANTS, 3);
        AdjustFactionRep(gs, FACTION_CLERGY, 2);
    } else if (gs.taxPolicy == 2) {
        AdjustFactionRep(gs, FACTION_MERCHANTS, -4);
        AdjustFactionRep(gs, FACTION_CROWN, 2);
    }
    // Active Edicts political shifts
    if (HasEdict(gs, EDICT_WAR_CONSCRIPTION)) {
        AdjustFactionRep(gs, FACTION_CROWN, 3);
        AdjustFactionRep(gs, FACTION_MERCHANTS, -3);
    }
    if (HasEdict(gs, EDICT_FREE_PORT)) {
        AdjustFactionRep(gs, FACTION_ADVENTURERS, 4);
        AdjustFactionRep(gs, FACTION_CROWN, -2);
    }
    if (HasEdict(gs, EDICT_ARCANE_MINING)) {
        AdjustFactionRep(gs, FACTION_ADVENTURERS, 2);
        AdjustFactionRep(gs, FACTION_CLERGY, -6);
    }
    if (HasEdict(gs, EDICT_POOR_RELIEF)) {
        AdjustFactionRep(gs, FACTION_CLERGY, 4);
        AdjustFactionRep(gs, FACTION_MERCHANTS, -2);
    }
    if (HasEdict(gs, EDICT_GUILD_CHARTER)) {
        AdjustFactionRep(gs, FACTION_MERCHANTS, 4);
    }
    if (HasEdict(gs, EDICT_MARTIAL_LAW)) {
        AdjustFactionRep(gs, FACTION_CROWN, 3);
        AdjustFactionRep(gs, FACTION_CLERGY, -2);
    }
    // Memorial & Pension Clergy approval
    if (HasActiveMemorial(gs) && gs.bereavementPension) {
        AdjustFactionRep(gs, FACTION_CLERGY, 3);
    }
    // Crown High-Rep Seasonal Stipend
    if (gs.factionRep[FACTION_CROWN] >= 75) {
        gs.gold += 150;
        gs.econ.dailyTax += 150;
        ShowBanner(gs, TR("제국 황실 신뢰 보상: 계절 지원금 +150g 도착!",
                          "Imperial Crown Trust Stipend: +150g arrived!"), COLOR_GOLD, 3.5f);
    }
}

// ============================================================================
// M4-5: CUSTOM RULESET, SEED SHARING, THEME CHALLENGES (T-43) & 4 MULTI-ENDINGS (T-28)
// ============================================================================
const char* GetChallengeName(ChallengeMode c) {
    switch (c) {
        case CHALLENGE_ENDLESS_WINTER: return TR("영원한 겨울", "Endless Winter");
        case CHALLENGE_GUILD_ONLY:     return TR("무징집 길드 도시", "Guild-Only City");
        case CHALLENGE_BLOOD_MOON:     return TR("붉은 달의 저주", "Blood Moon Curse");
        case CHALLENGE_IRON_TREASURY:  return TR("빈털터리 재건", "Iron Treasury");
        default:                       return TR("표준 개척", "Standard");
    }
}

const char* GetChallengeRuleDesc(ChallengeMode c) {
    switch (c) {
        case CHALLENGE_ENDLESS_WINTER: return TR("겨울 80% · 혹한 1.5x · 시작 계절 겨울", "80% winter · 1.5x chill · Winter start");
        case CHALLENGE_GUILD_ONLY:     return TR("민병대 징집 영구 비활성화 (모험가·용병·망루 전용)", "Militia Rally disabled (Guild & Towers only)");
        case CHALLENGE_BLOOD_MOON:     return TR("매 5일 마왕군 침공 · 침공 강도 1.5x", "Invasions every 5d · 1.5x raid strength");
        case CHALLENGE_IRON_TREASURY:  return TR("시작 100g + 제국 차관 500g · 철인 모드 강제", "100g start + 500g loan · Forced Ironman");
        default:                       return TR("자유 커스텀 룰셋 및 일반 캠페인 진행", "Free custom rules & standard campaign");
    }
}

const char* GetChallengeGoalDesc(ChallengeMode c) {
    switch (c) {
        case CHALLENGE_ENDLESS_WINTER: return TR("목표: 60일 생존 + T2 이상 던전 2곳 정복", "Goal: Survive 60d + clear 2 T2+ dungeons");
        case CHALLENGE_GUILD_ONLY:     return TR("목표: 민병대 없이 1구역 완전 제패", "Goal: Clear Sector 1 without Militia");
        case CHALLENGE_BLOOD_MOON:     return TR("목표: 침공 4회 격퇴 + T3 전초기지 함락", "Goal: Repel 4 waves + clear T3 Outpost");
        case CHALLENGE_IRON_TREASURY:  return TR("목표: 40일 내 차관 500g 상환 & 금고 흑자", "Goal: Repay 500g loan in 40d with surplus");
        default:                       return TR("목표: 접경 개척 및 4대 엔딩 달성", "Goal: Expand frontier & reach an Ending");
    }
}

const char* GetChallengeRewardTitle(ChallengeMode c) {
    switch (c) {
        case CHALLENGE_ENDLESS_WINTER: return TR("서리 왕관 영주", "Frost Crown Lord");
        case CHALLENGE_GUILD_ONLY:     return TR("황금 길드장", "Golden Guildmaster");
        case CHALLENGE_BLOOD_MOON:     return TR("핏빛 성채 수호자", "Blood Citadel Warden");
        case CHALLENGE_IRON_TREASURY:  return TR("강철 재무관", "Iron Chancellor");
        default:                       return TR("개척 영주", "Frontier Lord");
    }
}

const char* GetEndingTitle(EndingType e) {
    switch (e) {
        case ENDING_IMPERIAL_MARGRAVE: return TR("제국의 변경백 (정통 황실 엔딩)", "Imperial Margrave (Crown Ending)");
        case ENDING_GOLDEN_FREE_CITY:  return TR("황금 자유 무역도시 (길드 자치 엔딩)", "Golden Free City (Guild Ending)");
        case ENDING_IRON_CITADEL:      return TR("철혈의 성채 수호자 (용사 공투 엔딩)", "Iron Citadel Warden (Heroic Ending)");
        case ENDING_ARCANE_HEGEMONY:   return TR("금기의 아케인 요새 (독립 패권 엔딩)", "Arcane Hegemony (Independent Ending)");
        default:                       return "";
    }
}

const char* GetEndingDesc(EndingType e) {
    switch (e) {
        case ENDING_IMPERIAL_MARGRAVE:
            return TR("폐허였던 고향을 제국 최고의 접경 요새로 재건한 공로로, 황실로부터 변경백 작위와 영구 통치권을 하사받았습니다.",
                      "For rebuilding ruins into the Empire's finest bastion, the Crown grants you the title of Frontier Margrave.");
        case ENDING_GOLDEN_FREE_CITY:
            return TR("상인단과 모험가 길드의 절대적 신뢰를 등에 업고, 막대한 부와 자유 무역 특허로 빛나는 자치 길드 도시를 세웠습니다.",
                      "Backed by Merchant and Adventurer Guilds, your keep rises as an autonomous Free Trade City of legend.");
        case ENDING_IRON_CITADEL:
            return TR("수차례 마왕군 대침공을 분쇄하고 접경 던전을 소탕하며, 제국 용사 일행과 함께 인류 최전선의 불멸 요새를 완성했습니다.",
                      "After shattering Demon Army waves and frontier dungeons, your keep stands beside the Heroes as mankind's shield.");
        case ENDING_ARCANE_HEGEMONY:
            return TR("교단의 금기를 넘어 어둠의 핵과 마력 결계를 장악하며, 제국과 마왕군 모두 경외하는 독자적 아케인 패권을 열었습니다.",
                      "Mastering forbidden Dark Cores and Arcane Wards, you forge an independent hegemony feared by Empire and Demons alike.");
        default:
            return "";
    }
}

std::string FormatRulesetSeedCode(const CustomRuleset& r) {
    int wInt = (int)roundf(r.winterSeverity * 10.0f);
    int iInt = (int)roundf(r.invasionIntensity * 10.0f);
    std::string code = "MK-S" + std::to_string(r.mapSeed) +
                       "-D" + std::to_string(r.daysPerSeason) +
                       "-W" + std::to_string(wInt) +
                       "-I" + std::to_string(iInt) +
                       "-G" + std::to_string(r.startingWealthTier) +
                       "-C" + std::to_string((int)r.challenge);
    if (r.ironman) code += "-IR";
    return code;
}

bool ParseRulesetSeedCode(const std::string& code, CustomRuleset& out) {
    if (code.size() < 6 || code.rfind("MK-", 0) != 0) return false;
    CustomRuleset tmp;
    tmp.ironman = false;
    bool gotSeed = false;

    std::stringstream ss(code.substr(3));
    std::string tok;
    while (std::getline(ss, tok, '-')) {
        if (tok.empty()) continue;
        if (tok == "IR") {
            tmp.ironman = true;
            continue;
        }
        if (tok.size() < 2) return false;
        char prefix = tok[0];
        std::string numStr = tok.substr(1);
        for (char ch : numStr) {
            if (ch < '0' || ch > '9') return false;
        }
        unsigned long val = 0;
        try {
            val = std::stoul(numStr);
        } catch (...) {
            return false;
        }
        if (prefix == 'S') {
            tmp.mapSeed = (unsigned int)std::max<unsigned long>(1, std::min<unsigned long>(999999, val));
            gotSeed = true;
        } else if (prefix == 'D') {
            tmp.daysPerSeason = (int)std::max<unsigned long>(4, std::min<unsigned long>(30, val));
        } else if (prefix == 'W') {
            tmp.winterSeverity = fmaxf(0.5f, fminf(2.5f, (float)val / 10.0f));
        } else if (prefix == 'I') {
            tmp.invasionIntensity = fmaxf(0.5f, fminf(2.5f, (float)val / 10.0f));
        } else if (prefix == 'G') {
            tmp.startingWealthTier = (int)std::min<unsigned long>(2, val);
        } else if (prefix == 'C') {
            tmp.challenge = (ChallengeMode)std::min<unsigned long>((unsigned long)(CHALLENGE_COUNT - 1), val);
        } else {
            return false;
        }
    }
    if (!gotSeed) return false;
    if (tmp.challenge == CHALLENGE_IRON_TREASURY) tmp.ironman = true;
    out = tmp;
    return true;
}

void ApplyChallengePreset(CustomRuleset& r, ChallengeMode c) {
    r.challenge = c;
    if (c == CHALLENGE_NONE) {
        r.daysPerSeason = 10;
        r.winterSeverity = 1.0f;
        r.invasionIntensity = 1.0f;
        r.startingWealthTier = 1;
        r.ironman = false;
    } else if (c == CHALLENGE_ENDLESS_WINTER) {
        r.daysPerSeason = 10;
        r.winterSeverity = 1.5f;
        r.invasionIntensity = 1.0f;
        r.startingWealthTier = 1;
    } else if (c == CHALLENGE_GUILD_ONLY) {
        r.daysPerSeason = 10;
        r.winterSeverity = 1.0f;
        r.invasionIntensity = 1.0f;
        r.startingWealthTier = 1;
    } else if (c == CHALLENGE_BLOOD_MOON) {
        r.daysPerSeason = 10;
        r.winterSeverity = 1.0f;
        r.invasionIntensity = 1.5f;
        r.startingWealthTier = 1;
    } else if (c == CHALLENGE_IRON_TREASURY) {
        r.daysPerSeason = 10;
        r.winterSeverity = 1.0f;
        r.invasionIntensity = 1.0f;
        r.startingWealthTier = 0;
        r.ironman = true;
    }
}

bool RepayImperialLoan(GameState& gs, int amount) {
    if (gs.imperialLoanDebt <= 0 || amount <= 0) return false;
    int pay = std::min(gs.imperialLoanDebt, amount);
    if (gs.gold < pay) {
        ShowBanner(gs, TR("차관 상환에 필요한 골드가 부족합니다!", "Not enough gold to repay Imperial Loan!"), COLOR_HEALTH, 2.5f);
        return false;
    }
    gs.gold -= pay;
    gs.imperialLoanDebt -= pay;
    gs.econ.dailyWagesPaid += pay;
    AdjustFactionRep(gs, FACTION_CROWN, 3);
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("제국 차관 상환 -" + std::to_string(pay) + "g (잔여 부채 " + std::to_string(gs.imperialLoanDebt) + "g)")
        : ("Repaid Imperial Loan -" + std::to_string(pay) + "g (" + std::to_string(gs.imperialLoanDebt) + "g left)");
    ShowBanner(gs, msg, gs.imperialLoanDebt == 0 ? COLOR_SURPLUS : COLOR_GOLD, 3.0f);
    if (gs.imperialLoanDebt == 0) {
        AddChronicleEntry(gs, 0, TR("제국 차관 전액 상환 달성!", "Imperial Loan fully repaid!"), 20, 20);
        EvaluateChallengeAndEnding(gs);
    }
    return true;
}

bool IsEndingQualified(const GameState& gs, EndingType e) {
    if (gs.campaignStage < 4) return false;
    switch (e) {
        case ENDING_ARCANE_HEGEMONY:
            return (HasEdict(gs, EDICT_ARCANE_MINING) && gs.factionRep[FACTION_CLERGY] < 45 &&
                    (gs.townDarkCore >= 3 || gs.townRareWeapons >= 2));
        case ENDING_GOLDEN_FREE_CITY:
            return ((gs.factionRep[FACTION_MERCHANTS] + gs.factionRep[FACTION_ADVENTURERS]) >= 145 &&
                    gs.gold >= 3000);
        case ENDING_IRON_CITADEL:
            return (gs.invasionsRepelled >= 3);
        case ENDING_IMPERIAL_MARGRAVE:
            return (gs.factionRep[FACTION_CROWN] >= 75 || gs.frontierSector >= 2);
        default:
            return false;
    }
}

bool ClaimEndingDestiny(GameState& gs, EndingType e) {
    if (e == ENDING_NONE) return false;
    gs.achievedEnding = e;
    gs.activeLegacyPerk = e;
    std::string eLog = std::string(TR("캠페인 엔딩 선포: ", "Proclaimed Destiny: ")) +
                       GetEndingTitle(e) + " (" + GetLegacyPerkDesc(e) + ")";
    ShowBanner(gs, eLog, COLOR_GOLD, 5.5f);
    AddChronicleEntry(gs, 0, eLog, 20, 20);
    return true;
}

void EvaluateChallengeAndEnding(GameState& gs) {
    // 1. Challenge Evaluation
    if (gs.ruleset.challenge != CHALLENGE_NONE && !gs.challengeCompleted && !gs.challengeFailed) {
        int clearedT2 = (int)gs.holdings.size() * 2;
        bool t3Cleared = (!gs.holdings.empty());
        for (const auto& d : gs.dungeons) {
            if (d.cleared && d.tier >= 2) clearedT2++;
            if (d.cleared && d.tier >= 3) t3Cleared = true;
        }
        bool won = false;
        if (gs.ruleset.challenge == CHALLENGE_ENDLESS_WINTER) {
            won = (gs.totalDaysElapsed >= 60 && clearedT2 >= 2);
        } else if (gs.ruleset.challenge == CHALLENGE_GUILD_ONLY) {
            won = (gs.campaignStage >= 4);
        } else if (gs.ruleset.challenge == CHALLENGE_BLOOD_MOON) {
            won = (gs.invasionsRepelled >= 4 && t3Cleared);
        } else if (gs.ruleset.challenge == CHALLENGE_IRON_TREASURY) {
            if (gs.imperialLoanDebt <= 0 && gs.gold > 0 && gs.totalDaysElapsed <= 40) {
                won = true;
            } else if (gs.totalDaysElapsed > 40 && gs.imperialLoanDebt > 0) {
                gs.challengeFailed = true;
                gs.factionRep[FACTION_CROWN] = std::min(gs.factionRep[FACTION_CROWN], 20);
                ShowBanner(gs, TR("챌린지 실패: 차관 연체! 황실 신뢰도 20으로 추락 및 징벌 과세 발동!",
                                  "CHALLENGE FAILED: Loan Default! Crown rep dropped to 20 & tax penalty applied!"), COLOR_HEALTH, 5.0f);
            }
        }
        if (won) {
            gs.challengeCompleted = true;
            std::string cLog = (GetLanguage() == LANG_KO)
                ? (std::string("챌린지 정복 [") + GetChallengeName(gs.ruleset.challenge) + "] — 칭호: " + GetChallengeRewardTitle(gs.ruleset.challenge))
                : (std::string("Challenge Cleared [") + GetChallengeName(gs.ruleset.challenge) + "] — Title: " + GetChallengeRewardTitle(gs.ruleset.challenge));
            ShowBanner(gs, cLog, COLOR_GOLD, 5.0f);
            AddChronicleEntry(gs, 0, cLog, 20, 20);
        }
    }

    // 2. 4 Multi-Ending Evaluation (T-28)
    if (gs.achievedEnding == ENDING_NONE && gs.campaignStage >= 4) {
        EndingType order[4] = {
            ENDING_ARCANE_HEGEMONY,
            ENDING_GOLDEN_FREE_CITY,
            ENDING_IRON_CITADEL,
            ENDING_IMPERIAL_MARGRAVE
        };
        for (int i = 0; i < 4; ++i) {
            if (IsEndingQualified(gs, order[i])) {
                ClaimEndingDestiny(gs, order[i]);
                break;
            }
        }
    }
}

// ============================================================================
// M5-1: 4 ADVENTURER CLASSES, 4-MEMBER PARTY FORMATION & GUILD RANKS F -> S (T-12)
// ============================================================================
const char* GetAdventurerClassName(AdventurerClass c) {
    switch (c) {
        case ADV_WARRIOR: return TR("전사 (탱커)", "Warrior (Tank)");
        case ADV_ARCHER:  return TR("궁수 (원거리)", "Archer (Ranged)");
        case ADV_MAGE:    return TR("마법사 (광역)", "Mage (Arcane AoE)");
        case ADV_CLERIC:  return TR("성직자 (치유)", "Cleric (Healer)");
        default:          return TR("전사 (탱커)", "Warrior (Tank)");
    }
}

const char* GetAdventurerClassShortName(AdventurerClass c) {
    switch (c) {
        case ADV_WARRIOR: return TR("전사", "War");
        case ADV_ARCHER:  return TR("궁수", "Arc");
        case ADV_MAGE:    return TR("마법사", "Mag");
        case ADV_CLERIC:  return TR("성직자", "Clr");
        default:          return TR("전사", "War");
    }
}

const char* GetAdventurerClassRoleDesc(AdventurerClass c) {
    switch (c) {
        case ADV_WARRIOR: return TR("체력 125 · 피감 -22% · 스킬: 방패 강타(광역 도발·기절)", "125 HP · -22% dmg · Skill: Shield Slam Taunt");
        case ADV_ARCHER:  return TR("사거리 4.5칸 카이팅 · 스킬: 화살 3연사 일제 사격", "4.5t kiting · Skill: 3-Target Arrow Volley");
        case ADV_MAGE:    return TR("사거리 4칸 스플래시 · 스킬: 아케인 노바 · 마법부여 -15%", "4t splash · Skill: Arcane Nova · Enchant -15%");
        case ADV_CLERIC:  return TR("단일 치유 + 스킬: 성역 광역 치유(동상 정화) · 강타 +25%", "Heal + Skill: Sanctuary AoE Cleanse · Smite +25%");
        default:          return "";
    }
}

const char* GetArchetypeName(AdventurerArchetype a) {
    switch (a) {
        case ARCH_PALADIN:     return TR("성기사", "Paladin");
        case ARCH_BERSERKER:   return TR("광전사", "Berserker");
        case ARCH_MARKSMAN:    return TR("명사수", "Marksman");
        case ARCH_SHADOW:      return TR("그림자 사냥꾼", "Shadow");
        case ARCH_ARCHMAGE:    return TR("대마도사", "Archmage");
        case ARCH_RUNECASTER:  return TR("룬술사", "Runecaster");
        case ARCH_HIGH_PRIEST: return TR("대사제", "High Priest");
        case ARCH_INQUISITOR:  return TR("심판관", "Inquisitor");
        default:               return TR("미전직", "Base");
    }
}

const char* GetClassSkillName(AdventurerClass c) {
    switch (c) {
        case ADV_WARRIOR: return TR("방패 강타·도발", "Shield Slam");
        case ADV_ARCHER:  return TR("화살 일제 사격", "Arrow Volley");
        case ADV_MAGE:    return TR("아케인 노바", "Arcane Nova");
        case ADV_CLERIC:  return TR("성역 광역 치유", "Sanctuary Heal");
        default:          return "";
    }
}

Color GetAdventurerClassColor(AdventurerClass c) {
    switch (c) {
        case ADV_WARRIOR: return Color{ 78, 128, 192, 255 };
        case ADV_ARCHER:  return Color{ 68, 158, 102, 255 };
        case ADV_MAGE:    return Color{ 152, 92, 206, 255 };
        case ADV_CLERIC:  return Color{ 218, 192, 118, 255 };
        default:          return Color{ 142, 68, 173, 255 };
    }
}

float GetAdventurerMaxHp(const NPC& npc) {
    if (npc.isLord) return GetConfig().combat.lord.maxHp;
    float traitBonus = (npc.personalTrait == PTRAIT_STURDY || npc.personalTrait == PTRAIT_GLUTTON) ? 15.0f : 0.0f;
    if (!npc.isAdventurer) return 100.0f + traitBonus;
    switch (npc.advClass) {
        case ADV_WARRIOR: return 125.0f + traitBonus;
        case ADV_ARCHER:  return 95.0f + traitBonus;
        case ADV_MAGE:    return 85.0f + traitBonus;
        case ADV_CLERIC:  return 100.0f + traitBonus;
        default:          return 100.0f + traitBonus;
    }
}

bool HasTownMageBonus(const GameState& gs) {
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer && n.advClass == ADV_MAGE && n.health > 0.0f) return true;
    }
    return false;
}

bool HasTownRunecasterBonus(const GameState& gs) {
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer && n.archetype == ARCH_RUNECASTER && n.health > 0.0f) return true;
    }
    return false;
}

bool TryPromoteAdventurerArchetype(GameState& gs, NPC& npc) {
    if (!npc.isAdventurer || npc.adventurerLevel < 5 || npc.archetype != ARCH_NONE) return false;
    bool alt = (npc.id % 2 == 1);
    if (npc.advClass == ADV_WARRIOR)      npc.archetype = alt ? ARCH_BERSERKER : ARCH_PALADIN;
    else if (npc.advClass == ADV_ARCHER)  npc.archetype = alt ? ARCH_SHADOW : ARCH_MARKSMAN;
    else if (npc.advClass == ADV_MAGE)    npc.archetype = alt ? ARCH_RUNECASTER : ARCH_ARCHMAGE;
    else                                  npc.archetype = alt ? ARCH_INQUISITOR : ARCH_HIGH_PRIEST;

    npc.health = GetAdventurerMaxHp(npc);
    SpawnWorldEffect(gs, npc.gridPos, 2.2f, COLOR_GOLD, 2, 0.85f);
    PlayWorldSfx(SFX_LEVELUP, npc.gridPos, 0.88f);
    std::string msg = (GetLanguage() == LANG_KO)
        ? (npc.name + " 2차 전직 달성: [" + GetArchetypeName(npc.archetype) + "]!")
        : (npc.name + " promoted to [" + GetArchetypeName(npc.archetype) + "]!");
    ShowBanner(gs, msg, COLOR_GOLD, 3.8f);
    AddChronicleEntry(gs, 2, msg, (int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f));
    return true;
}

int GetGuildRankIndex(const GameState& gs) {
    int r = gs.guildReputation;
    if (r >= 500) return 6; // S
    if (r >= 350) return 5; // A
    if (r >= 230) return 4; // B
    if (r >= 140) return 3; // C
    if (r >= 75)  return 2; // D
    if (r >= 30)  return 1; // E
    return 0;               // F
}

const char* GetGuildRankLabel(int rankIdx) {
    switch (rankIdx) {
        case 6:  return TR("S급 (전설 길드)", "Rank S (Legendary)");
        case 5:  return TR("A급 (제국 최정예)", "Rank A (Elite)");
        case 4:  return TR("B급 (정예 원정단)", "Rank B (Veteran)");
        case 3:  return TR("C급 (중견 길드)", "Rank C (Established)");
        case 2:  return TR("D급 (신흥 길드)", "Rank D (Rising)");
        case 1:  return TR("E급 (초급 길드)", "Rank E (Novice)");
        default: return TR("F급 (개척 지부)", "Rank F (Outpost)");
    }
}

const char* GetGuildRankPerkDesc(int rankIdx) {
    switch (rankIdx) {
        case 6:  return TR("신규 영웅 Lv6~8 · 룬 무기(+2) 및 철갑옷 지참", "Recruits Lv6-8 · Runic (+2) & Iron Armor");
        case 5:  return TR("신규 영웅 Lv5~6 · 철무기(+2) 및 철갑옷 지참", "Recruits Lv5-6 · Iron (+2) & Armor");
        case 4:  return TR("신규 모험가 Lv4~5 · 철무기·철갑옷 지참", "Recruits Lv4-5 · Iron Weapon & Armor");
        case 3:  return TR("신규 모험가 Lv3~4 · 철제 무기 지참 합류", "Recruits Lv3-4 · Arrives with Iron Weapon");
        case 2:  return TR("신규 모험가 Lv2~3 · 숙련 파티 결성 가속", "Recruits Lv2-3 · Faster party synergy");
        case 1:  return TR("신규 모험가 Lv1~2 · 길드 명성 성장 개시", "Recruits Lv1-2 · Guild renown rising");
        default: return TR("신규 모험가 Lv1 · 의뢰·던전 정복으로 승급", "Recruits Lv1 · Clear quests to rank up");
    }
}

int GetGuildNextRankThreshold(int rankIdx) {
    static const int thresholds[7] = { 30, 75, 140, 230, 350, 500, 500 };
    if (rankIdx < 0) return 30;
    if (rankIdx >= 6) return 500;
    return thresholds[rankIdx];
}

void AddGuildReputation(GameState& gs, int delta) {
    if (delta == 0) return;
    int prevRank = GetGuildRankIndex(gs);
    gs.guildReputation = std::max(0, gs.guildReputation + delta);
    int newRank = GetGuildRankIndex(gs);
    if (newRank > prevRank) {
        PlayUiSfx(SFX_LEVELUP, 0.88f);
        std::string msg = (GetLanguage() == LANG_KO)
            ? (std::string("모험가 길드 승급: ") + GetGuildRankLabel(newRank) + "!")
            : (std::string("ADVENTURER GUILD PROMOTED: ") + GetGuildRankLabel(newRank) + "!");
        ShowBanner(gs, msg, COLOR_GOLD, 4.5f);
        AddChronicleEntry(gs, 0, msg, 20, 20);
    }
}

AdventurerParty* FindPartyById(GameState& gs, int partyId) {
    if (partyId <= 0) return nullptr;
    for (auto& p : gs.parties) {
        if (p.id == partyId) return &p;
    }
    return nullptr;
}

const AdventurerParty* FindPartyById(const GameState& gs, int partyId) {
    if (partyId <= 0) return nullptr;
    for (const auto& p : gs.parties) {
        if (p.id == partyId) return &p;
    }
    return nullptr;
}

int GetPartyLeaderIndex(const GameState& gs, const AdventurerParty& p) {
    int fallback = -1;
    for (int mid : p.memberIds) {
        int idx = FindNpcById(gs, mid);
        if (idx < 0 || !gs.npcs[idx].isAdventurer) continue;
        if (fallback < 0) fallback = idx;
        if (gs.npcs[idx].advClass == ADV_WARRIOR) return idx;
    }
    return fallback;
}

const char* GetPartyMissionLabel(const GameState& gs, const AdventurerParty& p) {
    if (p.mission == PARTY_RAID_DUNGEON) {
        int dIdx = FindDungeonById(gs, p.targetDungeonId);
        if (dIdx >= 0 && !gs.dungeons[dIdx].cleared) {
            return TR("던전 원정 중", "Raiding Dungeon");
        }
        return TR("원정 이동 중", "Marching");
    }
    if (p.mission == PARTY_HUNT) return TR("합동 토벌 중", "Squad Hunt");
    if (p.mission == PARTY_RECALL) return TR("마을 귀환 중", "Recalling");
    return TR("대기 · 순찰", "Standby");
}

bool IsPartyPaladinAuraActive(const GameState& gs, const NPC& npc) {
    if (!npc.isAdventurer || npc.partyId <= 0) return false;
    const AdventurerParty* p = FindPartyById(gs, npc.partyId);
    if (!p) return false;
    for (int mid : p->memberIds) {
        int idx = FindNpcById(gs, mid);
        if (idx >= 0 && gs.npcs[idx].archetype == ARCH_PALADIN &&
            GridDist(npc.gridPos.x, npc.gridPos.y, gs.npcs[idx].gridPos.x, gs.npcs[idx].gridPos.y) <= 6.0f) {
            return true;
        }
    }
    return false;
}

bool DispatchPartyToDungeon(GameState& gs, int partyId, int dungeonId) {
    AdventurerParty* p = FindPartyById(gs, partyId);
    if (!p || p->memberIds.empty()) return false;
    int chosenDngId = dungeonId;
    if (chosenDngId <= 0) {
        int bestTier = 99;
        for (const auto& d : gs.dungeons) {
            if (!d.cleared && d.tier < bestTier) {
                bestTier = d.tier;
                chosenDngId = d.id;
            }
        }
    }
    int dIdx = FindDungeonById(gs, chosenDngId);
    if (dIdx < 0 || gs.dungeons[dIdx].cleared) {
        ShowBanner(gs, TR("파견할 미정복 던전이 없습니다!", "No uncleared dungeon available to raid!"), COLOR_TEXT_MUTED, 2.5f);
        return false;
    }
    p->mission = PARTY_RAID_DUNGEON;
    p->targetDungeonId = chosenDngId;
    p->focusMonsterId = -1;
    for (int mid : p->memberIds) {
        int idx = FindNpcById(gs, mid);
        if (idx < 0) continue;
        NPC& m = gs.npcs[idx];
        m.isSleeping = false;
        m.headingToTavern = false;
        m.headingToLodging = false;
        m.headingToBlacksmith = false;
        m.isIdle = false;
        m.path.clear();
    }
    bool dExplored = (!gs.fogEnabled || IsTileExplored(gs, gs.dungeons[dIdx].x, gs.dungeons[dIdx].y));
    std::string dLabel = dExplored ? GetDungeonDisplayName(gs.dungeons[dIdx]) : std::string(TR("미탐색 접경 던전", "Unexplored Frontier Dungeon"));
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("파티 원정 파견: [" + p->name + "] → " + dLabel)
        : ("Party Dispatched: [" + p->name + "] -> " + dLabel);
    ShowBanner(gs, msg, COLOR_GOLD, 3.5f);
    PlayUiSfx(SFX_WARHORN, 0.78f);
    return true;
}

bool RecallPartyToTown(GameState& gs, int partyId) {
    AdventurerParty* p = FindPartyById(gs, partyId);
    if (!p) return false;
    p->mission = PARTY_RECALL;
    p->targetDungeonId = -1;
    p->focusMonsterId = -1;
    for (int mid : p->memberIds) {
        int idx = FindNpcById(gs, mid);
        if (idx >= 0) gs.npcs[idx].path.clear();
    }
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("파티 귀환 명령: [" + p->name + "] 마을 광장으로 복귀")
        : ("Party Recalled: [" + p->name + "] returning to Town Square");
    ShowBanner(gs, msg, COLOR_TEXT_LIGHT, 2.5f);
    return true;
}

void SyncPartyQuestToMembers(GameState& gs, int partyId, int questId, int targetDungeonId) {
    if (partyId <= 0 || questId <= 0) return;
    AdventurerParty* p = FindPartyById(gs, partyId);
    if (!p) return;
    if (targetDungeonId > 0) {
        p->mission = PARTY_RAID_DUNGEON;
        p->targetDungeonId = targetDungeonId;
    } else {
        p->mission = PARTY_HUNT;
    }
}

void SpawnWorldEffect(GameState& gs, Vector2 gridPos, float maxRadius, Color col, int style, float duration) {
    if (gs.worldEffects.size() >= 24) {
        gs.worldEffects.erase(gs.worldEffects.begin());
    }
    gs.worldEffects.push_back(WorldEffect{ gridPos, 0.0f, fmaxf(0.15f, duration), maxRadius, col, style });
}

static void RecomputePartySynergy(const GameState& gs, AdventurerParty& p) {
    bool hasTank = false, hasHeal = false, hasDps = false;
    for (int mid : p.memberIds) {
        int idx = FindNpcById(gs, mid);
        if (idx < 0) continue;
        AdventurerClass c = gs.npcs[idx].advClass;
        if (c == ADV_WARRIOR) hasTank = true;
        else if (c == ADV_CLERIC) hasHeal = true;
        else if (c == ADV_ARCHER || c == ADV_MAGE) hasDps = true;
    }
    p.hasGoldenSynergy = (p.memberIds.size() >= 3 && hasTank && hasHeal && hasDps);
}

bool IsPartyGoldenSynergyActive(const GameState& gs, const NPC& npc) {
    if (!npc.isAdventurer || npc.partyId <= 0) return false;
    const AdventurerParty* p = FindPartyById(gs, npc.partyId);
    if (!p || !p->hasGoldenSynergy) return false;
    for (int mid : p->memberIds) {
        if (mid == npc.id) continue;
        int oIdx = FindNpcById(gs, mid);
        if (oIdx >= 0 && GridDist(npc.gridPos.x, npc.gridPos.y,
                                  gs.npcs[oIdx].gridPos.x, gs.npcs[oIdx].gridPos.y) <= 7.0f) {
            return true;
        }
    }
    return false;
}

int UpdateAdventurerParties(GameState& gs) {
    // 1. Prune dead/non-adventurer members and clear stale partyIds
    for (auto& p : gs.parties) {
        p.memberIds.erase(
            std::remove_if(p.memberIds.begin(), p.memberIds.end(), [&](int mid) {
                int idx = FindNpcById(gs, mid);
                return (idx < 0 || !gs.npcs[idx].isAdventurer);
            }),
            p.memberIds.end());
    }
    gs.parties.erase(
        std::remove_if(gs.parties.begin(), gs.parties.end(),
                       [](const AdventurerParty& p) { return p.memberIds.size() < 2; }),
        gs.parties.end());

    for (auto& n : gs.npcs) {
        if (!n.isAdventurer) { n.partyId = 0; continue; }
        bool found = false;
        for (const auto& p : gs.parties) {
            if (std::find(p.memberIds.begin(), p.memberIds.end(), n.id) != p.memberIds.end()) {
                n.partyId = p.id;
                found = true;
                break;
            }
        }
        if (!found) n.partyId = 0;
    }

    // 2. Fill existing parties (< 4 members) preferring missing classes
    for (auto& p : gs.parties) {
        while (p.memberIds.size() < 4) {
            bool hasClass[ADV_CLASS_COUNT] = { false, false, false, false };
            for (int mid : p.memberIds) {
                int idx = FindNpcById(gs, mid);
                if (idx >= 0) hasClass[(int)gs.npcs[idx].advClass] = true;
            }
            int bestIdx = -1;
            int bestScore = -999;
            for (size_t i = 0; i < gs.npcs.size(); ++i) {
                const NPC& cand = gs.npcs[i];
                if (!cand.isAdventurer || cand.partyId != 0) continue;
                int score = hasClass[(int)cand.advClass] ? 10 : 50;
                if (!hasClass[ADV_WARRIOR] && cand.advClass == ADV_WARRIOR) score += 25;
                if (!hasClass[ADV_CLERIC] && cand.advClass == ADV_CLERIC) score += 25;
                if (score > bestScore) { bestScore = score; bestIdx = (int)i; }
            }
            if (bestIdx < 0) break;
            gs.npcs[bestIdx].partyId = p.id;
            p.memberIds.push_back(gs.npcs[bestIdx].id);
        }
        RecomputePartySynergy(gs, p);
    }

    // 3. Form new parties from solo adventurers (need >= 2)
    int formed = 0;
    while (true) {
        std::vector<int> solos;
        for (size_t i = 0; i < gs.npcs.size(); ++i) {
            if (gs.npcs[i].isAdventurer && gs.npcs[i].partyId == 0) solos.push_back((int)i);
        }
        if (solos.size() < 2) break;

        AdventurerParty np;
        np.id = gs.nextPartyId++;
        static const char* koNames[6] = {
            "은빛 방패 결사대", "여명의 창 원정단", "황금 여우 길드단",
            "철벽 성기사단", "별빛 순례단", "서리 송곳니단"
        };
        static const char* enNames[6] = {
            "Silver Shield Pact", "Dawn Spear Squad", "Golden Fox Band",
            "Iron Bastion Order", "Starlight Seekers", "Frost Fang Vanguard"
        };
        int ni = (np.id - 1) % 6;
        np.name = (GetLanguage() == LANG_KO) ? koNames[ni] : enNames[ni];

        const AdventurerClass order[4] = { ADV_WARRIOR, ADV_CLERIC, ADV_ARCHER, ADV_MAGE };
        std::vector<int> picked;
        for (int c = 0; c < 4 && picked.size() < 4; ++c) {
            for (int idx : solos) {
                if (std::find(picked.begin(), picked.end(), idx) != picked.end()) continue;
                if (gs.npcs[idx].advClass == order[c]) {
                    picked.push_back(idx);
                    break;
                }
            }
        }
        for (int idx : solos) {
            if (picked.size() >= 4) break;
            if (std::find(picked.begin(), picked.end(), idx) == picked.end()) {
                picked.push_back(idx);
            }
        }
        for (int idx : picked) {
            gs.npcs[idx].partyId = np.id;
            np.memberIds.push_back(gs.npcs[idx].id);
        }
        RecomputePartySynergy(gs, np);
        gs.parties.push_back(np);
        formed++;

        std::string pLog = (GetLanguage() == LANG_KO)
            ? ("모험가 파티 결성: [" + np.name + "] (" + std::to_string(np.memberIds.size()) + "인" +
               (np.hasGoldenSynergy ? " · 황금 조합!" : "") + ")")
            : ("Adventurer Party Formed: [" + np.name + "] (" + std::to_string(np.memberIds.size()) +
               (np.hasGoldenSynergy ? " · Golden Synergy!" : "") + ")");
        ShowBanner(gs, pLog, np.hasGoldenSynergy ? COLOR_GOLD : COLOR_INN, 3.5f);
        AddChronicleEntry(gs, 2, pLog, 20, 20);
    }

    return formed;
}

void RecordDailyEconSnapshot(GameState& gs) {
    DailySnapshot snap;
    snap.day = gs.totalDaysElapsed;
    snap.gold = gs.gold;
    snap.food = gs.townMeat + gs.townPlant;
    snap.firewood = gs.townFirewood;
    snap.population = (int)gs.npcs.size();
    snap.netIncome = gs.econ.lastDayNet;
    snap.taxIncome = gs.econ.lastDayTax;
    snap.serviceIncome = gs.econ.lastDayService;
    snap.wagesExpense = gs.econ.lastDayWages;
    snap.questExpense = gs.econ.lastDayQuest;
    snap.marketNet = gs.econ.lastDayMarketNet;
    snap.upkeepExpense = gs.econ.lastDayUpkeep;
    gs.econHistory.push_back(snap);
    if (gs.econHistory.size() > 30) {
        gs.econHistory.erase(gs.econHistory.begin());
    }
}

void InitFrontierMap(GameState& gs, int sector, LordOrigin origin,
                     bool ruinsOnboarding, const CustomRuleset* customRules) {
    const GameConfig& cfg = GetConfig();
    bool carryCampaign = (sector > 1);
    LordOrigin keepOrigin = carryCampaign ? gs.lordOrigin : origin;
    std::vector<HeirloomItem> keepHeirlooms = carryCampaign ? gs.heirlooms : std::vector<HeirloomItem>{};
    int keepNextHeirloomId = carryCampaign ? gs.nextHeirloomId : 1;
    std::vector<ChronicleEntry> keepChronicle = carryCampaign ? gs.chronicle : std::vector<ChronicleEntry>{};
    int keepNextChron = carryCampaign ? gs.nextChronicleId : 1;
    int keepYear = carryCampaign ? gs.currentYear : 1;
    std::vector<SectorHolding> keepHoldings = carryCampaign ? gs.holdings : std::vector<SectorHolding>{};
    SupplyFocus keepFocus = carryCampaign ? gs.supplyFocus : SUPPLY_FOOD;
    bool keepEscort = carryCampaign ? gs.caravanEscort : true;
    int keepCaravanDay = carryCampaign ? gs.caravanDayCounter : 0;
    int keepCaravanArr = carryCampaign ? gs.totalCaravansArrived : 0;
    int keepCaravanRaid = carryCampaign ? gs.totalCaravansRaided : 0;
    int keepRep[FACTION_COUNT] = { 50, 50, 50, 50 };
    bool keepEdicts[EDICT_COUNT] = { false, false, false, false, false, false };
    CustomRuleset keepRules = carryCampaign ? gs.ruleset : (customRules ? *customRules : CustomRuleset{});
    int keepTotalDays = carryCampaign ? gs.totalDaysElapsed : 1;
    int keepLoan = carryCampaign ? gs.imperialLoanDebt : 0;
    int keepDngTotal = carryCampaign ? gs.dungeonsClearedTotal : 0;
    bool keepChalDone = carryCampaign ? gs.challengeCompleted : false;
    bool keepChalFail = carryCampaign ? gs.challengeFailed : false;
    EndingType keepEnding = carryCampaign ? gs.achievedEnding : ENDING_NONE;
    bool keepEndDism = carryCampaign ? gs.endingDismissed : false;
    int keepGuildRep = carryCampaign ? gs.guildReputation : 0;
    int keepLordWpn = carryCampaign ? gs.lordWeaponTier : 1;
    int keepLordArm = carryCampaign ? gs.lordArmorTier : 1;
    int keepLordEnh = carryCampaign ? gs.lordEnhanceLevel : 0;
    int keepLordEnc = carryCampaign ? gs.lordEnchantType : 0;
    int keepLordTrt = carryCampaign ? gs.lordNamedTrait : 0;
    std::string keepLordTitle = carryCampaign ? gs.lordNamedTitle : "";
    int keepLordKills = carryCampaign ? gs.lordWeaponKills : 0;
    std::vector<FallenHeroRecord> keepFallen = carryCampaign ? gs.fallenHeroes : std::vector<FallenHeroRecord>{};
    int keepFallenCnt = carryCampaign ? gs.fallenHeroesCount : 0;
    int keepDrills = carryCampaign ? gs.veteranDrillmasters : 0;
    EndingType keepPerk = carryCampaign ? gs.activeLegacyPerk : ENDING_NONE;
    int keepInvRep = carryCampaign ? gs.invasionsRepelled : 0;
    int keepInvWave = carryCampaign ? gs.invasionWave : 0;
    int keepGold = carryCampaign ? gs.gold : 0;
    int keepTaxPol = carryCampaign ? gs.taxPolicy : 1;
    int keepTaxPct = carryCampaign ? gs.taxRatePct : -1;
    int keepWagePol = carryCampaign ? gs.wagePolicy : 1;
    int keepPricePol = carryCampaign ? gs.pricePolicy : 1;
    bool keepAutoTrd = carryCampaign ? gs.autoTradeEnabled : true;
    bool keepAutoRos = carryCampaign ? gs.autoSeasonalRoster : false;
    bool keepPen = carryCampaign ? gs.bereavementPension : false;
    bool keepWinRec = carryCampaign ? gs.winterSurvivedRecorded : false;
    int keepKills = carryCampaign ? gs.totalMonstersKilled : 0;
    int keepWounded = carryCampaign ? gs.lordWoundedDays : 0;
    MarketRegime keepRegime = carryCampaign ? gs.marketRegime : MARKET_NORMAL;
    std::vector<DailySnapshot> keepEconHist = carryCampaign ? gs.econHistory : std::vector<DailySnapshot>{};
    if (carryCampaign) {
        for (int i = 0; i < (int)FACTION_COUNT; ++i) keepRep[i] = gs.factionRep[i];
        for (int i = 0; i < (int)EDICT_COUNT; ++i) keepEdicts[i] = gs.activeEdicts[i];
    }

    gs = GameState();
    gs.lordOrigin = keepOrigin;
    gs.lordSavedHp = cfg.combat.lord.maxHp;
    gs.lordWoundedDays = keepWounded;
    gs.lordWeaponTier = keepLordWpn;
    gs.lordArmorTier = keepLordArm;
    gs.lordEnhanceLevel = keepLordEnh;
    gs.lordEnchantType = keepLordEnc;
    gs.lordNamedTrait = keepLordTrt;
    gs.lordNamedTitle = keepLordTitle;
    gs.lordWeaponKills = keepLordKills;
    gs.fallenHeroes = keepFallen;
    gs.fallenHeroesCount = std::max(keepFallenCnt, (int)keepFallen.size());
    gs.veteranDrillmasters = keepDrills;
    gs.activeLegacyPerk = keepPerk;
    gs.invasionsRepelled = keepInvRep;
    gs.invasionWave = keepInvWave;
    gs.taxPolicy = keepTaxPol;
    gs.taxRatePct = keepTaxPct;
    gs.wagePolicy = keepWagePol;
    gs.pricePolicy = keepPricePol;
    gs.autoTradeEnabled = keepAutoTrd;
    gs.autoSeasonalRoster = keepAutoRos;
    gs.bereavementPension = keepPen;
    gs.winterSurvivedRecorded = keepWinRec;
    gs.totalMonstersKilled = keepKills;
    gs.marketRegime = keepRegime;
    gs.econHistory = keepEconHist;
    gs.heirlooms = keepHeirlooms;
    gs.nextHeirloomId = keepNextHeirloomId;
    gs.chronicle = keepChronicle;
    gs.nextChronicleId = keepNextChron;
    gs.currentYear = keepYear;
    gs.frontierSector = std::max(1, sector);
    gs.currentBiome = GetSectorBiome(gs.frontierSector);
    gs.holdings = keepHoldings;
    gs.supplyFocus = keepFocus;
    gs.caravanEscort = keepEscort;
    gs.caravanDayCounter = keepCaravanDay;
    gs.totalCaravansArrived = keepCaravanArr;
    gs.totalCaravansRaided = keepCaravanRaid;
    for (int i = 0; i < (int)FACTION_COUNT; ++i) gs.factionRep[i] = keepRep[i];
    for (int i = 0; i < (int)EDICT_COUNT; ++i) gs.activeEdicts[i] = keepEdicts[i];

    gs.ruleset = keepRules;
    gs.totalDaysElapsed = keepTotalDays;
    gs.imperialLoanDebt = keepLoan;
    gs.dungeonsClearedTotal = keepDngTotal;
    gs.challengeCompleted = keepChalDone;
    gs.challengeFailed = keepChalFail;
    gs.achievedEnding = keepEnding;
    gs.endingDismissed = keepEndDism;
    gs.guildReputation = keepGuildRep;

    int baseGold = cfg.economy.startingGold;
    if (!carryCampaign) {
        if (gs.ruleset.startingWealthTier == 0) baseGold = 400;
        else if (gs.ruleset.startingWealthTier == 2) baseGold = 1800;
        if (gs.ruleset.challenge == CHALLENGE_IRON_TREASURY) {
            baseGold = 100;
            gs.imperialLoanDebt = 500;
            gs.ruleset.ironman = true;
        }
    }
    if (gs.ruleset.challenge == CHALLENGE_ENDLESS_WINTER) {
        gs.currentSeason = WINTER;
    }
    int sectorFloor = baseGold + (gs.frontierSector - 1) * cfg.economy.sectorGoldBonus;
    gs.gold = carryCampaign
        ? ((gs.ruleset.challenge == CHALLENGE_IRON_TREASURY) ? std::max(100, keepGold) : std::max(keepGold, sectorFloor))
        : sectorFloor;
    gs.townMeat = cfg.economy.startingMeat;
    gs.townPlant = cfg.economy.startingPlant;
    gs.townFirewood = cfg.economy.startingFirewood;
    gs.townWeapons = cfg.economy.startingWeapons;

  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      gs.grid[y][x] = Building{};
    }
  }

  int center = GRID_SIZE / 2; // 20
  for (int i = 0; i < GRID_SIZE; ++i) {
    gs.grid[i][center].type = ROAD;
    gs.grid[i][center].color = GetBuildingBaseColor(ROAD);
  }
  for (int x = 16; x <= 24; ++x) {
    gs.grid[20][x].type = ROAD;
    gs.grid[20][x].color = GetBuildingBaseColor(ROAD);
  }

  // Town Square (3x3)
  for (int y = 19; y <= 21; ++y) {
    for (int x = 19; x <= 21; ++x) {
      gs.grid[y][x].type = TOWN_SQUARE;
      gs.grid[y][x].color = GetBuildingBaseColor(TOWN_SQUARE);
    }
  }

  auto setB = [&](int x, int y, BuildingType bt) {
    Building b;
    b.type = bt;
    b.color = GetBuildingBaseColor(bt);
    b.height = GetBuildingHeight(bt);
    b.level = 1;
    b.autoCraftIron = true;
    gs.grid[y][x] = b;
  };

  // Town Hall
  setB(22, 20, TOWN_HALL);

  // Starter Peasant Huts (3 huts -> 3 families / 9 pop cap)
  setB(21, 18, PEASANT_HUT);
  setB(21, 22, PEASANT_HUT);
  setB(19, 18, PEASANT_HUT);

    // Starter Farmland (or Hometown Ruins Onboarding set on Sector 1)
    if (gs.frontierSector == 1 && ruinsOnboarding) {
        gs.onboardingStage = 1;
        auto setRuin = [&](int x, int y, BuildingType bt) {
            setB(x, y, bt);
            gs.grid[y][x].isRuined = true;
        };
        setRuin(18, 22, FARMLAND);
        setRuin(18, 19, WOODCUTTER);
        setRuin(22, 18, BLACKSMITH);
        setRuin(18, 21, ADVENTURER_LODGING);
        AddChronicleEntry(gs, 0, TR("고향 마을 폐허 도착 — 재건 착수", "Arrived at hometown ruins — Restoration begun"), 20, 20);
    } else {
        setB(18, 22, FARMLAND);
        if (gs.frontierSector == 1) {
            AddChronicleEntry(gs, 0, TR("접경 1구역 영지 개척 개시", "Founded Frontier Sector 1 Keep"), 20, 20);
        }
    }

  // Forest Clusters (default layout for seed 1042; deterministic LCG seeded layout for custom seeds)
  if (gs.ruleset.mapSeed == 1042u) {
    int forestCoords[18][2] = {{10, 10}, {10, 11}, {11, 10}, {11, 12}, {12, 11},
                               {28, 10}, {28, 11}, {29, 10}, {29, 12}, {27, 11},
                               {10, 28}, {10, 29}, {11, 28}, {11, 30}, {12, 29},
                               {28, 28}, {28, 29}, {29, 28}};
    for (int f = 0; f < 18; ++f) {
      setB(forestCoords[f][0], forestCoords[f][1], FOREST);
    }
  } else {
    unsigned int lcg = gs.ruleset.mapSeed * 1664525u + (unsigned int)gs.frontierSector * 1013904223u;
    auto nextRand = [&](int lo, int hi) -> int {
      lcg = lcg * 1664525u + 1013904223u;
      return lo + (int)((lcg >> 16) % (unsigned int)(hi - lo + 1));
    };
    int placed = 0;
    for (int tries = 0; tries < 240 && placed < 18; ++tries) {
      int fx = nextRand(3, GRID_SIZE - 4);
      int fy = nextRand(3, GRID_SIZE - 4);
      if (fx >= 12 && fx <= 28 && fy >= 12 && fy <= 28) continue;
      if (fx == 20 || fy == 20) continue;
      if (gs.grid[fy][fx].type == NONE) {
        setB(fx, fy, FOREST);
        placed++;
      }
    }
  }

  // Perimeter Fence (y=13..27, x=13..27, open gates at x=20 and y=20)
  const int FN = 13, FS = 27, FW = 13, FE = 27;
  auto placeFence = [&](int fx, int fy) {
    if (gs.grid[fy][fx].type == NONE || gs.grid[fy][fx].type == ROAD) {
      setB(fx, fy, FENCE);
    }
  };
  for (int x = FW; x <= FE; ++x)
    if (x != 20)
      placeFence(x, FN);
  for (int x = FW; x <= FE; ++x)
    if (x != 20)
      placeFence(x, FS);
  for (int y = FN + 1; y <= FS - 1; ++y)
    if (y != 20)
      placeFence(FW, y);
  for (int y = FN + 1; y <= FS - 1; ++y)
    if (y != 20)
      placeFence(FE, y);

  // 5 Starting Citizens grouped into 2 settled families with realistic ages, traits & starter homes
  {
    NPC s1 = SpawnCitizen(gs, 20, 20, 1, "Smith");
    s1.gender = "Male"; s1.ageDays = 28.0f; s1.ageStage = AGE_ADULT; s1.homeX = 21; s1.homeY = 18; s1.personalTrait = PTRAIT_DILIGENT;
    NPC s2 = SpawnCitizen(gs, 19, 20, 1, "Smith");
    s2.gender = "Female"; s2.ageDays = 26.0f; s2.ageStage = AGE_ADULT; s2.homeX = 21; s2.homeY = 18; s2.personalTrait = PTRAIT_STURDY;
    s2.health = GetAdventurerMaxHp(s2);
    NPC s3 = SpawnCitizen(gs, 21, 20, 1, "Smith");
    s3.ageDays = 14.0f; s3.ageStage = AGE_YOUTH; s3.homeX = 21; s3.homeY = 18; s3.personalTrait = PTRAIT_BOOKWORM;

    NPC m1 = SpawnCitizen(gs, 20, 19, 2, "Miller");
    m1.gender = "Male"; m1.ageDays = 25.0f; m1.ageStage = AGE_ADULT; m1.homeX = 21; m1.homeY = 22; m1.personalTrait = PTRAIT_OPTIMIST;
    NPC m2 = SpawnCitizen(gs, 20, 21, 2, "Miller");
    m2.gender = "Female"; m2.ageDays = 23.0f; m2.ageStage = AGE_ADULT; m2.homeX = 21; m2.homeY = 22; m2.personalTrait = PTRAIT_SOCIABLE;

    gs.npcs.push_back(s1);
    gs.npcs.push_back(s2);
    gs.npcs.push_back(s3);
    gs.npcs.push_back(m1);
    gs.npcs.push_back(m2);
    SyncFamilyAccountsFromNpcs(gs);
  }
  RecordDailyEconSnapshot(gs);

  // 3 Frontier Dungeons scaled by sector, Biome-themed names, deterministic Seeded coordinates & Modifiers
  float hpScale = (float)gs.frontierSector;
  const char *dNames[3] = { "Goblin Cave", "Blighted Crypt", "Demon Outpost" };
  if (gs.currentBiome == BIOME_HIGHLANDS) {
    dNames[0] = "Ironjaw Cavern"; dNames[1] = "Crag Barrow"; dNames[2] = "Obsidian Keep";
  } else if (gs.currentBiome == BIOME_MARSH) {
    dNames[0] = "Mire Hive"; dNames[1] = "Sunken Tomb"; dNames[2] = "Plague Citadel";
  } else if (gs.currentBiome == BIOME_TUNDRA) {
    dNames[0] = "Frostfang Den"; dNames[1] = "Glacial Vault"; dNames[2] = "Icebound Spire";
  } else if (gs.currentBiome == BIOME_ASHLANDS) {
    dNames[0] = "Cinder Pit"; dNames[1] = "Ashen Reliquary"; dNames[2] = "Abyssal Citadel";
  }
  int dx[3] = { 6, 5, 34 };
  int dy[3] = { 20, 6, 34 };
  int dMod[3] = { 0, 1, 4 };
  if (gs.ruleset.mapSeed != 1042u) {
    unsigned int dlcg = gs.ruleset.mapSeed * 22695477u + (unsigned int)gs.frontierSector * 777u;
    auto dRand = [&](int lo, int hi) -> int {
      dlcg = dlcg * 1664525u + 1013904223u;
      return lo + (int)((dlcg >> 16) % (unsigned int)(hi - lo + 1));
    };
    dx[0] = dRand(4, 9);   dy[0] = dRand(15, 25);
    dx[1] = dRand(4, 11);  dy[1] = dRand(4, 10);
    dx[2] = dRand(30, 35); dy[2] = dRand(29, 35);
    dMod[0] = dRand(0, 4);
    dMod[1] = dRand(1, 4);
    dMod[2] = dRand(1, 4);
  }
  Dungeon d1{1, dNames[0], 1, dx[0], dy[0],
             cfg.combat.dungeons.tier1Hp * hpScale, cfg.combat.dungeons.tier1Hp * hpScale,
             false, 8.0f, 0, dMod[0]};
  Dungeon d2{2, dNames[1], 2, dx[1], dy[1],
             cfg.combat.dungeons.tier2Hp * hpScale, cfg.combat.dungeons.tier2Hp * hpScale,
             false, 12.0f, 0, dMod[1]};
  Dungeon d3{3, dNames[2], 3, dx[2], dy[2],
             cfg.combat.dungeons.tier3Hp * hpScale, cfg.combat.dungeons.tier3Hp * hpScale,
             false, 16.0f, 0, dMod[2]};
  gs.dungeons = {d1, d2, d3};

  // Ensure dungeon tiles are walkable/clear & set starting weather
  for (const auto &d : gs.dungeons) {
    gs.grid[d.y][d.x] = Building{};
  }
  RollDailyWeather(gs);
  gs.prosperityScore = ComputeSettlementProsperity(gs);

  // Initialize 3-Stage Frontier Fog of War & reveal starting settlement vision
  for (int fy = 0; fy < GRID_SIZE; ++fy) {
    for (int fx = 0; fx < GRID_SIZE; ++fx) {
      gs.fogGrid[fy][fx] = 0;
    }
  }
  gs.fogEnabled = true;
  UpdateFogOfWar(gs);

    if (gs.frontierSector > 1) {
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("제국 개척령: 접경 " + std::to_string(gs.frontierSector) + "구역 개척 시작!")
            : ("EMPIRE EXPEDITION: Frontier Sector " + std::to_string(gs.frontierSector) + " Founded!");
        ShowBanner(gs, msg, COLOR_GOLD, 4.5f);
        AddChronicleEntry(gs, 0, msg, 20, 20);
    }
}

// ============================================================================
// M5-4: 3-STAGE FRONTIER FOG OF WAR & SCOUTING VISION (T-30)
// ============================================================================
void RevealFogCircle(GameState& gs, float cx, float cy, float radius) {
    if (radius <= 0.0f) return;
    int minX = std::max(0, (int)floorf(cx - radius));
    int maxX = std::min(GRID_SIZE - 1, (int)ceilf(cx + radius));
    int minY = std::max(0, (int)floorf(cy - radius));
    int maxY = std::min(GRID_SIZE - 1, (int)ceilf(cy + radius));
    float r2 = radius * radius;
    for (int y = minY; y <= maxY; ++y) {
        float dy = (float)y - cy;
        float dy2 = dy * dy;
        for (int x = minX; x <= maxX; ++x) {
            float dx = (float)x - cx;
            if (dx * dx + dy2 <= r2) {
                gs.fogGrid[y][x] = 2;
            }
        }
    }
}

void UpdateFogOfWar(GameState& gs) {
    // Demote previously Visible(2) tiles to Explored Shroud(1); keep Unexplored(0) intact
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (!gs.fogEnabled) {
                gs.fogGrid[y][x] = 2;
            } else if (gs.fogGrid[y][x] == 2) {
                gs.fogGrid[y][x] = 1;
            }
        }
    }
    if (!gs.fogEnabled) return;

    // 1. Safe territory + 2-tile border margin is always visible
    int half = (gs.territoryLevel == 1) ? 7 : (gs.territoryLevel == 2 ? 12 : 17);
    int bMin = std::max(0, 20 - half - 2);
    int bMax = std::min(GRID_SIZE - 1, 20 + half + 2);
    for (int y = bMin; y <= bMax; ++y) {
        for (int x = bMin; x <= bMax; ++x) {
            gs.fogGrid[y][x] = 2;
        }
    }

    // 2. Active settlement buildings provide structural watch vision
    float wtBonus = (gs.currentWeather == WEATHER_BLIZZARD) ? -2.0f : 0.0f;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.type == NONE || b.type == FOREST || b.type == ROAD) continue;
            float r = 6.0f;
            if (b.isRuined) {
                r = 4.0f;
            } else if (b.type == WATCHTOWER) {
                r = fmaxf(7.0f, 12.0f + wtBonus);
            } else if (b.type == TOWN_HALL) {
                r = 9.0f;
            } else if (b.type == WARD_PYLON) {
                r = (b.wardEnabled && b.wardFuel > 0.0f) ? 8.0f : 5.0f;
            }
            RevealFogCircle(gs, (float)x, (float)y, r);
        }
    }

    // 3. Friendly NPCs & Scouts dynamically part the frontier mist
    for (const auto& n : gs.npcs) {
        if (n.health <= 0.0f) continue;
        float r = 4.5f;
        if (n.isLord) {
            r = 9.0f;
        } else if (n.isAdventurer) {
            bool isScout = (n.advClass == ADV_ARCHER || n.archetype == ARCH_MARKSMAN || n.archetype == ARCH_SHADOW);
            r = isScout ? 9.5f : 7.5f;
        } else if (n.isHiredMerc) {
            r = 7.5f;
        } else if (n.isMilitia || n.isGuard) {
            r = 6.5f;
        }
        RevealFogCircle(gs, n.gridPos.x, n.gridPos.y, r);
    }

    // 4. Active Supply Caravan illuminates its escort corridor
    if (gs.activeCaravan.active) {
        RevealFogCircle(gs, gs.activeCaravan.gridPos.x, gs.activeCaravan.gridPos.y, 6.0f);
    }

    // 5. Active Demon Invasion entry gate beacon reveals vanguard staging zone
    if (gs.invasionActive) {
        int gx = (gs.invasionGateDir == 1) ? 35 : (gs.invasionGateDir == 3 ? 4 : 20);
        int gy = (gs.invasionGateDir == 0) ? 4  : (gs.invasionGateDir == 2 ? 35 : 20);
        RevealFogCircle(gs, (float)gx, (float)gy, 4.5f);
    }
}

int GetFogExploredPct(const GameState& gs) {
    int explored = 0;
    const int total = GRID_SIZE * GRID_SIZE;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (!gs.fogEnabled || gs.fogGrid[y][x] >= 1) explored++;
        }
    }
    return (explored * 100 + total / 2) / total;
}

bool IsTileVisible(const GameState& gs, int x, int y) {
    if (!gs.fogEnabled) return true;
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE) return false;
    return gs.fogGrid[y][x] >= 2;
}

bool IsTileExplored(const GameState& gs, int x, int y) {
    if (!gs.fogEnabled) return true;
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE) return false;
    return gs.fogGrid[y][x] >= 1;
}

// ============================================================================
// M6-1: TRANSPARENT IMMIGRATION, EMIGRATION, MARRIAGE, BIRTH & LIFECYCLE
// ============================================================================
int GetTerritoryMaxNpcs(const GameState& gs) {
    const SimulationConfig& sc = GetConfig().sim;
    if (gs.territoryLevel >= 3) return std::max(sc.maxNpcs, sc.maxNpcsLv3);
    if (gs.territoryLevel == 2) return std::max(sc.maxNpcs, sc.maxNpcsLv2);
    return std::max(16, sc.maxNpcsLv1);
}

int GetCivilianCount(const GameState& gs) {
    int cnt = 0;
    for (const auto& n : gs.npcs) {
        if (!n.isAdventurer && !n.isLord && n.health > 0.0f) cnt++;
    }
    return cnt;
}

int GetAdventurerCount(const GameState& gs) {
    int cnt = 0;
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer && n.health > 0.0f) cnt++;
    }
    return cnt;
}

int GetInnCapacity(const GameState& gs) {
    int lodgings = 0;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (!gs.grid[y][x].isRuined && gs.grid[y][x].type == ADVENTURER_LODGING) {
                lodgings++;
            }
        }
    }
    return lodgings * 4;
}

AgeStage ComputeAgeStage(float ageDays) {
    const SimulationConfig& sc = GetConfig().sim;
    if (ageDays < sc.childEndDay) return AGE_CHILD;
    if (ageDays < sc.youthEndDay) return AGE_YOUTH;
    if (ageDays < sc.elderStartDay) return AGE_ADULT;
    return AGE_ELDER;
}

const char* GetAgeStageName(AgeStage stage) {
    switch (stage) {
        case AGE_CHILD: return TR("아동", "Child");
        case AGE_YOUTH: return TR("청년", "Youth");
        case AGE_ADULT: return TR("장년", "Adult");
        case AGE_ELDER: return TR("노년", "Elder");
        default:        return TR("장년", "Adult");
    }
}

const char* GetAgeStageShortTag(AgeStage stage) {
    switch (stage) {
        case AGE_CHILD: return TR("아", "C");
        case AGE_YOUTH: return TR("청", "Y");
        case AGE_ADULT: return TR("장", "A");
        case AGE_ELDER: return TR("노", "E");
        default:        return TR("장", "A");
    }
}

float GetNpcAgeWorkMult(const NPC& npc, bool isCraft) {
    if (npc.isAdventurer || npc.isLord) return 1.0f;
    switch (npc.ageStage) {
        case AGE_CHILD: return 0.0f;
        case AGE_YOUTH: return 0.85f;
        case AGE_ADULT: return 1.00f;
        case AGE_ELDER: return isCraft ? 1.20f : 0.70f;
        default:        return 1.00f;
    }
}

float GetNpcAgeFoodMult(const NPC& npc) {
    if (npc.isAdventurer || npc.isLord) return 1.0f;
    switch (npc.ageStage) {
        case AGE_CHILD: return 0.50f;
        case AGE_YOUTH: return 1.00f;
        case AGE_ADULT: return 1.10f;
        case AGE_ELDER: return 0.80f;
        default:        return 1.00f;
    }
}

bool CanNpcConscript(const NPC& npc) {
    if (npc.isLord || npc.isAdventurer || npc.isGuard || npc.isMilitia) return false;
    if (npc.ageStage == AGE_CHILD || npc.ageStage == AGE_ELDER) return false;
    return true;
}

AttractionBreakdown ComputeSettlementAttraction(const GameState& gs) {
    AttractionBreakdown ab;
    ab.baseScore = 50;

    int civs = GetCivilianCount(gs);
    int hutCap = GetTotalHousingCapacity(gs);
    ab.freeBeds = std::max(0, hutCap - civs);

    if (ab.freeBeds >= 3) ab.housingBonus = 15;
    else if (ab.freeBeds >= 1) ab.housingBonus = 10;

    int totalFood = gs.townMeat + gs.townPlant;
    int effPop = std::max(1, civs);
    if (totalFood < 20 || gs.townFirewood < 10) ab.supplyBonus = -30;
    else if (totalFood >= effPop * 10 && gs.townFirewood >= effPop * 5) ab.supplyBonus = 15;
    else if (totalFood >= effPop * 6 && gs.townFirewood >= effPop * 3) ab.supplyBonus = 8;

    int taxPct = GetEffectiveTaxRatePct(gs);
    if (taxPct <= 60) ab.taxEffect = 15;
    else if (taxPct <= 90) ab.taxEffect = 10;
    else if (taxPct >= 160) ab.taxEffect = -35;
    else if (taxPct >= 130) ab.taxEffect = -15;

    if (gs.wagePolicy >= 2) ab.wageEffect = 10;
    else if (gs.wagePolicy <= 0) ab.wageEffect = -8;

    bool hasTavern = false, hasPlaza = false, hasInfirmary = false;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.isRuined) continue;
            if (b.type == TAVERN) hasTavern = true;
            if (b.type == TOWN_SQUARE || b.type == MEMORIAL) hasPlaza = true;
            if (b.type == INFIRMARY) hasInfirmary = true;
        }
    }
    ab.infraBonus = (hasTavern ? 5 : 0) + (hasPlaza ? 5 : 0) + (hasInfirmary ? 8 : 0);

    if (gs.prosperityScore >= 65) ab.prosperityBonus = 10;
    else if (gs.prosperityScore >= 45) ab.prosperityBonus = 5;

    if (gs.settlerCharterDays > 0) ab.charterBonus += 30;
    if (gs.festivalDaysLeft > 0 && gs.activeFestival == FESTIVAL_AUTUMN_HARVEST) ab.charterBonus += 20;

    if (gs.settlementUnrest >= 65.0f) ab.unrestPenalty = -30;
    else if (gs.settlementUnrest >= 40.0f) ab.unrestPenalty = -20;

    if (gs.invasionActive || gs.currentWeather == WEATHER_BLIZZARD) ab.hazardPenalty -= 15;
    int sickCnt = CountSickCitizens(gs);
    if (sickCnt > 0) ab.hazardPenalty -= std::min(15, sickCnt * 5);
    if (gs.recentCitizenDeathDays > 0) ab.tragedyPenalty = -20;

    float moodSum = 0.0f;
    int moodCnt = 0;
    for (const auto& n : gs.npcs) {
        if (!n.isAdventurer && !n.isLord && n.health > 0.0f) {
            moodSum += n.mood;
            moodCnt++;
        }
    }
    ab.avgCivMood = (moodCnt > 0) ? (moodSum / (float)moodCnt) : 75.0f;

    int rawSum = ab.baseScore + ab.housingBonus + ab.supplyBonus + ab.taxEffect +
                 ab.wageEffect + ab.infraBonus + ab.prosperityBonus + ab.charterBonus +
                 ab.unrestPenalty + ab.hazardPenalty + ab.tragedyPenalty;
    ab.total = std::max(0, std::min(100, rawSum));

    int maxNpcs = GetTerritoryMaxNpcs(gs);
    if ((int)gs.npcs.size() >= maxNpcs) {
        ab.dailyProgressRate = 0.0f;
        ab.blockerReason = TR("영토 인구 상한 도달 (영토 확장 필요)", "Territory pop cap reached (Expand land)");
    } else if (ab.freeBeds <= 0) {
        ab.dailyProgressRate = 0.0f;
        ab.blockerReason = TR("빈 민가 침대 없음 (민가 건설·증축 필요)", "No free hut beds (Build/Upgrade house)");
    } else if (ab.total < 35) {
        ab.dailyProgressRate = 0.0f;
        ab.blockerReason = TR("정착 매력도 35 미만 (세율·식량·민심 개선)", "Attraction below 35 (Fix tax/food/mood)");
    } else {
        float rate = 18.0f + (float)(ab.total - 35) * 0.85f;
        if (gs.settlerCharterDays > 0) rate *= 2.0f;
        if (HasEdict(gs, EDICT_FREE_PORT)) rate *= 1.25f;
        ab.dailyProgressRate = rate;
    }
    return ab;
}

AdventurerArrivalInfo ComputeAdventurerArrivalInfo(const GameState& gs) {
    AdventurerArrivalInfo info;
    info.currentCount = GetAdventurerCount(gs);
    info.capacity = GetInnCapacity(gs);
    info.progress = gs.adventurerImmigrantProgress;
    const SimulationConfig& sc = GetConfig().sim;
    bool raidsUnlocked = (gs.currentSeason != SPRING || gs.currentDay >= 3 || gs.frontierSector > 1);

    if (info.capacity <= 0) {
        info.canProgress = false;
        info.dailyRate = 0.0f;
        info.statusReason = TR("모험가 여관 건설 필요 (채당 4명 수용)", "Build Adventurer Inn (4 beds each)");
    } else if (!raidsUnlocked) {
        info.canProgress = false;
        info.dailyRate = 0.0f;
        info.statusReason = TR("봄 3일차 개방 대기 (초반 안정 기간)", "Unlocks on Spring Day 3 (Grace period)");
    } else if (info.currentCount >= info.capacity) {
        info.canProgress = false;
        info.dailyRate = 0.0f;
        info.statusReason = TR("여관 정원 가득 참 (여관 추가 건설)", "Inn full (Build another Inn)");
    } else if ((int)gs.npcs.size() >= GetTerritoryMaxNpcs(gs)) {
        info.canProgress = false;
        info.dailyRate = 0.0f;
        info.statusReason = TR("영토 인구 상한 도달 (영토 확장 필요)", "Territory pop cap reached");
    } else {
        info.canProgress = true;
        float prospImmMult = (gs.prosperityScore >= 60) ? 0.80f : (gs.prosperityScore < 25 ? 1.30f : 1.0f);
        float advInt = sc.adventurerImmigrantInterval * prospImmMult * (HasEdict(gs, EDICT_FREE_PORT) ? 0.50f : 1.0f);
        if (gs.marketRegime == MARKET_GUILD_FESTIVAL) advInt *= 0.70f;
        if (gs.festivalDaysLeft > 0 && gs.activeFestival == FESTIVAL_SUMMER_TOURNEY) advInt *= 0.50f;
        if (gs.factionRep[FACTION_ADVENTURERS] < 30) advInt *= 2.0f;
        info.dailyRate = (fmaxf(1.0f, sc.dayDuration) / fmaxf(5.0f, advInt)) * 100.0f;

        if (gs.factionRep[FACTION_ADVENTURERS] < 30) {
            info.statusReason = TR("길드 보이콧 중 (유입 속도 절반)", "Guild Boycott (Arrival speed 50%)");
        } else if (gs.festivalDaysLeft > 0 && gs.activeFestival == FESTIVAL_SUMMER_TOURNEY) {
            info.statusReason = TR("여름 검술제 개최 가속 (2배 유입)", "Summer Tourney Festival (2x speed)");
        } else if (gs.marketRegime == MARKET_GUILD_FESTIVAL) {
            info.statusReason = TR("길드 대축제 가속 (+30% 유입)", "Guild Festival boost (+30% speed)");
        } else if (HasEdict(gs, EDICT_FREE_PORT)) {
            info.statusReason = TR("자유항 칙령 가속 (2배 유입)", "Free Port Edict boost (2x speed)");
        } else {
            info.statusReason = TR("정상 합류 진행 중 (남/동문 진입)", "Arrivals active via Gate roads");
        }
    }
    return info;
}

FamilyBirthStatus EvaluateFamilyBirthStatus(const GameState& gs, int familyId) {
    FamilyBirthStatus st;
    st.familyId = familyId;
    const FamilyAccount* fa = FindFamilyAccount(gs, familyId);
    if (fa) {
        st.surname = fa->surname;
        st.treasuryGold = fa->gold;
        st.birthProgress = fa->birthProgress;
    } else {
        st.surname = GetFamilyNameById(gs, familyId);
    }

    float moodSum = 0.0f;
    bool anyFrostbite = false;
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer || n.isLord || n.health <= 0.0f || n.familyId != familyId) continue;
        st.totalMembers++;
        moodSum += n.mood;
        if (n.hasFrostbite) anyFrostbite = true;
        if (n.ageStage == AGE_CHILD) st.children++;
        else if (n.ageStage == AGE_YOUTH) st.youths++;
        else if (n.ageStage == AGE_ADULT) st.adults++;
        else st.elders++;
        if (st.homeX < 0 && n.homeX >= 0 && n.homeX < GRID_SIZE && n.homeY >= 0 && n.homeY < GRID_SIZE) {
            const Building& hb = gs.grid[n.homeY][n.homeX];
            if (hb.type == PEASANT_HUT && !hb.isRuined) {
                st.homeX = n.homeX;
                st.homeY = n.homeY;
            }
        }
    }
    if (st.totalMembers > 0) st.avgMood = moodSum / (float)st.totalMembers;

    bool hasWarmOrCoopBackyard = false;
    if (st.homeX >= 0 && st.homeY >= 0) {
        const Building& hb = gs.grid[st.homeY][st.homeX];
        int cap = GetHousePopCapacity(hb.level);
        int occ = 0;
        for (const auto& p : gs.npcs) {
            if (!p.isLord && p.homeX == st.homeX && p.homeY == st.homeY) occ++;
        }
        st.freeBedsInHome = std::max(0, cap - occ);
        if (hb.level >= 2 && (hb.backyard == BACKYARD_HEARTH || hb.backyard == BACKYARD_COOP)) {
            hasWarmOrCoopBackyard = true;
        }
    }

    st.condHasBed = (st.homeX >= 0 && st.freeBedsInHome >= 1);
    st.condHasCouple = ((st.adults + st.youths) >= 2);
    st.condSurvivalOk = ((gs.townMeat + gs.townPlant) > 0 && !anyFrostbite);
    st.condMoodWealthOk = (st.avgMood >= 55.0f && st.treasuryGold >= 20.0f);
    st.canProgress = (st.totalMembers > 0 && st.condHasBed && st.condHasCouple &&
                      st.condSurvivalOk && st.condMoodWealthOk);

    if (st.canProgress) {
        const SimulationConfig& sc = GetConfig().sim;
        float mult = 1.0f;
        if (hasWarmOrCoopBackyard) mult += 0.20f;
        if (st.avgMood >= 80.0f) mult += 0.15f;
        if (gs.birthSubsidyEnabled) mult += 0.30f;
        if (gs.festivalDaysLeft > 0 && gs.activeFestival == FESTIVAL_SPRING_SOWING) mult += 0.35f;
        st.dailyRate = fmaxf(5.0f, sc.baseBirthDailyRate) * mult;
    } else {
        st.dailyRate = 0.0f;
        if (!st.condHasCouple) st.missingReason = TR("성인/청년 2명 필요 (혼인 대기)", "Need 2+ Adults/Youths");
        else if (!st.condHasBed) st.missingReason = TR("빈 침대 부족 (민가 증축 필요)", "No empty bed (Upgrade Hut)");
        else if (!st.condSurvivalOk) st.missingReason = TR("식량 비축 및 동상 해소 필요", "Need food & no frostbite");
        else st.missingReason = TR("기분 55+ · 가문 금고 20g+ 필요", "Need Mood 55+ & 20g+");
    }
    return st;
}

bool ActivateSettlerCharter(GameState& gs) {
    const SimulationConfig& sc = GetConfig().sim;
    if (gs.settlerCharterDays > 0) {
        ShowBanner(gs, TR("이미 정착민 초청 공고가 발효 중입니다.", "Settler Charter is already active."), COLOR_GOLD, 2.2f);
        return false;
    }
    if (gs.gold < sc.settlerCharterCost) {
        std::string err = (GetLanguage() == LANG_KO)
            ? ("금고 부족: 정착민 초청 공고에 " + std::to_string(sc.settlerCharterCost) + "g가 필요합니다.")
            : ("Need " + std::to_string(sc.settlerCharterCost) + "g for Settler Charter.");
        ShowBanner(gs, err, COLOR_HEALTH, 2.5f);
        return false;
    }
    gs.gold -= sc.settlerCharterCost;
    gs.econ.dailyUpkeep += sc.settlerCharterCost;
    gs.settlerCharterDays = std::max(1, sc.settlerCharterDays);
    PlayUiSfx(SFX_WARHORN, 0.75f);
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("정착민 초청 공고 발효! (" + std::to_string(gs.settlerCharterDays) + "일간 매력도 +30 · 이주 속도 2배)")
        : ("Settler Charter issued! (" + std::to_string(gs.settlerCharterDays) + "d: Attraction +30 & 2x immigration)");
    ShowBanner(gs, msg, COLOR_SURPLUS, 3.5f);
    AddChronicleEntry(gs, 0, msg, 20, 20);
    return true;
}

void ToggleBirthSubsidy(GameState& gs) {
    gs.birthSubsidyEnabled = !gs.birthSubsidyEnabled;
    const SimulationConfig& sc = GetConfig().sim;
    std::string msg = gs.birthSubsidyEnabled
        ? ((GetLanguage() == LANG_KO)
               ? ("출산 장려 보조금 ON (출산 시 가문에 " + std::to_string(sc.birthSubsidyCost) + "g 지원 · 출산 속도 +30%)")
               : ("Birth Subsidy ON (" + std::to_string(sc.birthSubsidyCost) + "g per birth · +30% birth speed)"))
        : std::string(TR("출산 장려 보조금 OFF", "Birth Subsidy OFF"));
    ShowBanner(gs, msg, gs.birthSubsidyEnabled ? COLOR_SURPLUS : COLOR_TEXT_MUTED, 2.6f);
}

static void PickEntryGateAndPath(const GameState& gs, int destX, int destY,
                                 int& outGateX, int& outGateY, std::vector<Vector2>& outPath) {
    int preferEast = GetRandomValue(0, 1);
    int gates[3][2] = {
        { preferEast ? 37 : 20, preferEast ? 20 : 37 },
        { preferEast ? 20 : 37, preferEast ? 37 : 20 },
        { 20, 26 }
    };
    for (int g = 0; g < 3; ++g) {
        int gx = gates[g][0];
        int gy = gates[g][1];
        std::vector<Vector2> p = FindPathBFS(gx, gy, destX, destY, gs.grid);
        if (!p.empty()) {
            outGateX = gx;
            outGateY = gy;
            outPath = std::move(p);
            return;
        }
    }
    outGateX = 20;
    outGateY = 26;
    outPath = FindPathBFS(20, 26, 20, 20, gs.grid);
}

bool SpawnImmigrantArrival(GameState& gs) {
    int maxNpcs = GetTerritoryMaxNpcs(gs);
    if ((int)gs.npcs.size() >= maxNpcs) return false;

    int coupleHutX = -1, coupleHutY = -1;
    int singleNewFamHutX = -1, singleNewFamHutY = -1;
    int joinHutX = -1, joinHutY = -1, joinFamId = 0;
    std::string joinFamName;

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
            int freeB = GetHousePopCapacity(hb.level) - occ;
            if (freeB <= 0) continue;
            bool hasFreeFam = ((int)hfams.size() < GetHouseFamilyCapacity(hb.level));
            if (hasFreeFam) {
                if (freeB >= 2 && coupleHutX < 0) { coupleHutX = hx; coupleHutY = hy; }
                if (singleNewFamHutX < 0) { singleNewFamHutX = hx; singleNewFamHutY = hy; }
            }
            if (joinFamId == 0 && !hfams.empty()) {
                joinHutX = hx;
                joinHutY = hy;
                joinFamId = hfams[0];
                joinFamName = GetFamilyNameById(gs, joinFamId);
            }
        }
    }

    int destX = 20, destY = 20;
    int gateX = 20, gateY = 37;
    std::vector<Vector2> walkPath;

    // Prioritize settling a new 2-adult couple family whenever an empty family slot + 2 beds exist
    if (coupleHutX >= 0 && ((int)gs.npcs.size() + 2) <= maxNpcs) {
        destX = coupleHutX;
        destY = coupleHutY;
        PickEntryGateAndPath(gs, destX, destY, gateX, gateY, walkPath);

        NPC p1 = SpawnCitizen(gs, gateX, gateY, 0, "", true);
        p1.gender = "Male";
        p1.ageDays = (float)GetRandomValue(22, 32);
        p1.ageStage = ComputeAgeStage(p1.ageDays);
        EnsureNpcPersonalTrait(p1);
        p1.health = GetAdventurerMaxHp(p1);
        p1.homeX = destX; p1.homeY = destY;
        p1.isArrivingImmigrant = true;
        p1.path = walkPath;
        p1.targetNodeIndex = 0;
        p1.isIdle = false;

        NPC p2 = SpawnCitizen(gs, gateX, gateY, p1.familyId, p1.familyName, false);
        p2.gender = "Female";
        p2.ageDays = (float)GetRandomValue(21, 30);
        p2.ageStage = ComputeAgeStage(p2.ageDays);
        EnsureNpcPersonalTrait(p2);
        p2.health = GetAdventurerMaxHp(p2);
        p2.homeX = destX; p2.homeY = destY;
        p2.isArrivingImmigrant = true;
        p2.path = walkPath;
        p2.targetNodeIndex = 0;
        p2.isIdle = false;
        p2.gridPos.x = fminf((float)(GRID_SIZE - 2), p1.gridPos.x + 0.35f);
        ChangeOpinion(p1, p2.name, 65);
        ChangeOpinion(p2, p1.name, 65);

        if (FamilyAccount* fa = FindFamilyAccount(gs, p1.familyId)) {
            fa->gold = fmaxf(fa->gold, 40.0f);
        }
        gs.npcs.push_back(p1);
        gs.npcs.push_back(p2);
        SyncFamilyAccountsFromNpcs(gs);
        gs.totalImmigrants += 2;

        gs.floatTexts.push_back(FloatingText{
            TR("+이주민 부부 합류", "+Settler Couple Arrived"),
            GetIsometricPos((float)gateX, (float)gateY), 3.0f, COLOR_SURPLUS
        });
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("환영: 신규 이주민 부부(" + p1.familyName + " 가문 · 2인)가 관문 도로로 입성했습니다!")
            : ("WELCOME: Settler couple (" + p1.familyName + " family, 2 adults) marched through the gate!");
        ShowBanner(gs, msg, COLOR_MOOD, 3.5f);
        AddChronicleEntry(gs, 0, msg, gateX, gateY);
        return true;
    }

    int targetHutX = -1, targetHutY = -1, targetFamId = 0;
    std::string targetFamName;
    if (singleNewFamHutX >= 0 && (joinFamId == 0 || GetRandomValue(0, 1) == 0)) {
        targetHutX = singleNewFamHutX;
        targetHutY = singleNewFamHutY;
    } else if (joinHutX >= 0) {
        targetHutX = joinHutX;
        targetHutY = joinHutY;
        targetFamId = joinFamId;
        targetFamName = joinFamName;
    } else {
        return false;
    }

    destX = targetHutX;
    destY = targetHutY;
    PickEntryGateAndPath(gs, destX, destY, gateX, gateY, walkPath);

    NPC c = SpawnCitizen(gs, gateX, gateY, targetFamId, targetFamName, targetFamId == 0);
    c.ageDays = (float)GetRandomValue(20, 34);
    c.ageStage = ComputeAgeStage(c.ageDays);
    EnsureNpcPersonalTrait(c);
    c.health = GetAdventurerMaxHp(c);
    c.homeX = destX;
    c.homeY = destY;
    c.isArrivingImmigrant = true;
    c.path = walkPath;
    c.targetNodeIndex = 0;
    c.isIdle = false;
    if (targetFamId == 0) {
        if (FamilyAccount* fa = FindFamilyAccount(gs, c.familyId)) {
            fa->gold = fmaxf(fa->gold, 40.0f);
        }
    }
    gs.npcs.push_back(c);
    SyncFamilyAccountsFromNpcs(gs);
    gs.totalImmigrants += 1;

    gs.floatTexts.push_back(FloatingText{
        TR("+이주민 합류", "+Settler Arrived"),
        GetIsometricPos((float)gateX, (float)gateY), 3.0f, COLOR_SURPLUS
    });
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("환영: 신규 이주민 " + c.name + " (" + c.familyName + " 가문)이 관문 도로로 도착했습니다!")
        : ("WELCOME: New settler " + c.name + " (" + c.familyName + ") marched in via the gate road!");
    ShowBanner(gs, msg, COLOR_MOOD, 3.2f);
    return true;
}

bool SpawnAdventurerArrival(GameState& gs) {
    if ((int)gs.npcs.size() >= GetTerritoryMaxNpcs(gs)) return false;
    if (GetAdventurerCount(gs) >= GetInnCapacity(gs)) return false;

    int innX = 20, innY = 20;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (!gs.grid[y][x].isRuined && gs.grid[y][x].type == ADVENTURER_LODGING) {
                innX = x; innY = y;
                break;
            }
        }
    }

    int gateX = 20, gateY = 37;
    std::vector<Vector2> walkPath;
    PickEntryGateAndPath(gs, innX, innY, gateX, gateY, walkPath);

    NPC adv = SpawnAdventurer(gs, gateX, gateY);
    adv.ageDays = (float)GetRandomValue(22, 36);
    adv.ageStage = AGE_ADULT;
    EnsureNpcPersonalTrait(adv);
    adv.health = GetAdventurerMaxHp(adv);
    adv.isArrivingImmigrant = true;
    adv.path = walkPath;
    adv.targetNodeIndex = 0;
    adv.isIdle = false;
    if (gs.factionRep[FACTION_CLERGY] < 30 && adv.advClass == ADV_CLERIC) {
        adv.advClass = ADV_WARRIOR;
        adv.health = GetAdventurerMaxHp(adv);
    }
    if (gs.factionRep[FACTION_ADVENTURERS] >= 75) adv.adventurerLevel = std::max(adv.adventurerLevel, 2);
    gs.npcs.push_back(adv);
    UpdateAdventurerParties(gs);
    gs.floatTexts.push_back(FloatingText{
        TR("+모험가 합류", "+Hero Arrived"),
        GetIsometricPos((float)gateX, (float)gateY), 2.8f, COLOR_INN
    });
    ShowBanner(gs, TR("환영: 새로운 모험가가 관문 도로를 통해 여관에 도착했습니다!",
                      "WELCOME: A new Adventurer marched in toward the Inn!"), COLOR_INN, 3.0f);
    return true;
}

void ProcessDailyPopulationAndLifecycle(GameState& gs) {
    const SimulationConfig& sc = GetConfig().sim;
    if (gs.settlerCharterDays > 0) gs.settlerCharterDays--;
    if (gs.recentCitizenDeathDays > 0) gs.recentCitizenDeathDays--;

    // 1. Daily Aging, Stage Milestones & Peaceful Elder Retirement (110d+)
    int livingCivs = GetCivilianCount(gs);
    for (int i = (int)gs.npcs.size() - 1; i >= 0; --i) {
        NPC& n = gs.npcs[i];
        if (n.isAdventurer || n.isLord || n.health <= 0.0f) continue;

        AgeStage prevStage = n.ageStage;
        n.ageDays += 1.0f;
        n.ageStage = ComputeAgeStage(n.ageDays);

        if (n.ageStage != prevStage) {
            Vector2 wp = GetIsometricPos(n.gridPos.x, n.gridPos.y);
            if (prevStage == AGE_CHILD && n.ageStage == AGE_YOUTH) {
                n.isIdle = true;
                n.path.clear();
                gs.floatTexts.push_back(FloatingText{ TR("청년 성장! (도제 노동)", "Grew to Youth!"), wp, 2.6f, COLOR_SURPLUS });
                std::string gMsg = (GetLanguage() == LANG_KO)
                    ? ("성장 알림: " + n.name + " (" + n.familyName + ")이(가) 청년으로 자라 도제 노동을 시작합니다!")
                    : ("Milestone: " + n.name + " (" + n.familyName + ") came of age as a Youth worker!");
                ShowBanner(gs, gMsg, COLOR_SURPLUS, 3.0f);
            } else if (prevStage == AGE_YOUTH && n.ageStage == AGE_ADULT) {
                gs.floatTexts.push_back(FloatingText{ TR("장년 성인식!", "Became Adult!"), wp, 2.4f, COLOR_GOLD });
            } else if (prevStage == AGE_ADULT && n.ageStage == AGE_ELDER) {
                if (n.isMilitia) {
                    n.isMilitia = false;
                    n.isSelected = false;
                }
                gs.floatTexts.push_back(FloatingText{ TR("원로 장인 등극!", "Became Elder Mentor!"), wp, 2.6f, COLOR_GOLD });
            }
        }

        // Peaceful natural retirement at 110d+ (estate remains safely in Family Treasury; never wipes last 2 citizens)
        if (n.ageDays >= sc.naturalRetireDay && livingCivs > 2) {
            bool retireNow = (n.ageDays >= sc.naturalRetireDay + 10.0f) || (GetRandomValue(1, 100) <= 25);
            if (retireNow) {
                if (n.weaponTier >= 1 && n.namedTrait > 0) RecoverNamedWeaponToVault(gs, n);
                std::string rMsg = (GetLanguage() == LANG_KO)
                    ? ("평온한 은퇴: " + n.familyName + " 가문의 원로 " + n.name + "이(가) 천수를 누리고 은퇴했습니다 (유산은 가문 금고 보존).")
                    : ("Peaceful Passing: Elder " + n.name + " (" + n.familyName + ") passed peacefully (estate kept in family treasury).");
                AddChronicleEntry(gs, 0, rMsg, 20, 20);
                ShowBanner(gs, rMsg, COLOR_TEXT_MUTED, 3.0f);
                gs.npcs.erase(gs.npcs.begin() + i);
                livingCivs--;
            }
        }
    }

    // 2. Auto-Marriage & Household Merging for Single Eligible Adults/Youths
    {
        std::vector<int> singleIndices;
        for (size_t i = 0; i < gs.npcs.size(); ++i) {
            const NPC& n = gs.npcs[i];
            if (n.isAdventurer || n.isLord || n.health <= 0.0f) continue;
            if (n.ageStage == AGE_CHILD || n.ageStage == AGE_ELDER) continue;
            if (n.ageStage == AGE_YOUTH && n.ageDays < 16.0f) continue;
            int famAdults = 0;
            for (const auto& m : gs.npcs) {
                if (!m.isAdventurer && !m.isLord && m.familyId == n.familyId &&
                    (m.ageStage == AGE_ADULT || m.ageStage == AGE_YOUTH)) {
                    famAdults++;
                }
            }
            if (famAdults == 1) singleIndices.push_back((int)i);
        }
        if (singleIndices.size() >= 2) {
            int idxA = -1, idxB = -1;
            for (size_t a = 0; a < singleIndices.size() && idxA < 0; ++a) {
                for (size_t b = a + 1; b < singleIndices.size(); ++b) {
                    const NPC& na = gs.npcs[singleIndices[a]];
                    const NPC& nb = gs.npcs[singleIndices[b]];
                    if (na.familyId == nb.familyId) continue;
                    // Prefer opposite gender or positive social opinion
                    bool goodMatch = (na.gender != nb.gender) || (GetOpinion(na, nb.name) >= 10);
                    if (!goodMatch) continue;
                    // Check whether either home has room for the spouse
                    auto homeHasBed = [&](int hx, int hy) -> bool {
                        if (hx < 0 || hy < 0 || hx >= GRID_SIZE || hy >= GRID_SIZE) return false;
                        const Building& hb = gs.grid[hy][hx];
                        if (hb.type != PEASANT_HUT || hb.isRuined) return false;
                        int occ = 0;
                        for (const auto& p : gs.npcs) if (!p.isLord && p.homeX == hx && p.homeY == hy) occ++;
                        return occ < GetHousePopCapacity(hb.level);
                    };
                    if (homeHasBed(na.homeX, na.homeY)) { idxA = singleIndices[a]; idxB = singleIndices[b]; break; }
                    if (homeHasBed(nb.homeX, nb.homeY)) { idxA = singleIndices[b]; idxB = singleIndices[a]; break; }
                }
            }
            if (idxA >= 0 && idxB >= 0) {
                NPC& host = gs.npcs[idxA];
                NPC& joiner = gs.npcs[idxB];
                int oldFamId = joiner.familyId;
                FamilyAccount* oldFa = FindFamilyAccount(gs, oldFamId);
                FamilyAccount* hostFa = FindFamilyAccount(gs, host.familyId);
                if (oldFa && hostFa && oldFamId != host.familyId) {
                    hostFa->gold += oldFa->gold;
                    oldFa->gold = 0.0f;
                }
                joiner.familyId = host.familyId;
                joiner.familyName = host.familyName;
                joiner.homeX = host.homeX;
                joiner.homeY = host.homeY;
                ChangeOpinion(host, joiner.name, 45);
                ChangeOpinion(joiner, host.name, 45);
                host.mood = fminf(100.0f, host.mood + 15.0f);
                joiner.mood = fminf(100.0f, joiner.mood + 15.0f);
                gs.totalMarriages++;
                std::string mMsg = (GetLanguage() == LANG_KO)
                    ? ("혼인 성사! " + host.name + " & " + joiner.name + " → " + host.familyName + " 가문 합가")
                    : ("Marriage! " + host.name + " & " + joiner.name + " united in the " + host.familyName + " family");
                ShowBanner(gs, mMsg, COLOR_GOLD, 3.2f);
                AddChronicleEntry(gs, 0, mMsg, host.homeX, host.homeY);
                SpawnLevelUpBurst(gs, host.gridPos);
            }
        }
    }

    // 3. Family Natural Births (4-Condition Transparent Gauge)
    SyncFamilyAccountsFromNpcs(gs);
    int maxNpcs = GetTerritoryMaxNpcs(gs);
    for (size_t fi = 0; fi < gs.families.size(); ++fi) {
        int famId = gs.families[fi].familyId;
        FamilyBirthStatus st = EvaluateFamilyBirthStatus(gs, famId);
        if (st.totalMembers <= 0) {
            gs.families[fi].birthProgress = 0.0f;
            continue;
        }
        if (st.canProgress && (int)gs.npcs.size() < maxNpcs) {
            gs.families[fi].birthProgress += st.dailyRate;
            if (gs.families[fi].birthProgress >= 100.0f) {
                gs.families[fi].birthProgress = 0.0f;
                gs.families[fi].birthsCount++;
                gs.totalBirths++;

                // Inherit 50% of highest parent mastery & positive personal trait hint
                int maxParentWork = 0;
                PersonalTrait parentTraitHint = PTRAIT_NONE;
                for (const auto& p : gs.npcs) {
                    if (!p.isAdventurer && !p.isLord && p.familyId == famId) {
                        if (p.familyWorkDone > maxParentWork) maxParentWork = p.familyWorkDone;
                        if (parentTraitHint == PTRAIT_NONE && IsPersonalTraitPositive(p.personalTrait)) {
                            parentTraitHint = p.personalTrait;
                        }
                    }
                }
                NPC child = SpawnCitizen(gs, st.homeX, st.homeY, famId, gs.families[fi].surname, false);
                child.ageDays = 0.0f;
                child.ageStage = AGE_CHILD;
                child.homeX = st.homeX;
                child.homeY = st.homeY;
                child.familyWorkDone = maxParentWork / 2;
                child.mood = 95.0f;
                child.stress = 0.0f;
                EnsureNpcPersonalTrait(child, parentTraitHint);
                child.health = GetAdventurerMaxHp(child);

                if (gs.birthSubsidyEnabled && gs.gold >= sc.birthSubsidyCost) {
                    gs.gold -= sc.birthSubsidyCost;
                    gs.econ.dailyWagesPaid += sc.birthSubsidyCost;
                    gs.families[fi].gold += (float)sc.birthSubsidyCost;
                }
                gs.npcs.push_back(child);

                Vector2 hPos = GetIsometricPos((float)st.homeX, (float)st.homeY);
                SpawnLevelUpBurst(gs, Vector2{ (float)st.homeX, (float)st.homeY });
                gs.floatTexts.push_back(FloatingText{ TR("새 생명 탄생!", "New Child Born!"), hPos, 3.0f, COLOR_GOLD });
                std::string bMsg = (GetLanguage() == LANG_KO)
                    ? ("새 생명 탄생! " + gs.families[fi].surname + " 가문에 자녀 " + child.name + "이(가) 태어났습니다!")
                    : ("NEW BIRTH! " + child.name + " was born into the " + gs.families[fi].surname + " family!");
                ShowBanner(gs, bMsg, COLOR_GOLD, 3.5f);
                AddChronicleEntry(gs, 0, bMsg, st.homeX, st.homeY);
            }
        } else if (!st.condSurvivalOk) {
            gs.families[fi].birthProgress = fmaxf(0.0f, gs.families[fi].birthProgress - 10.0f);
        }
    }

    // 4. Emigration Safety Net (2-day warning -> Day 3 departure)
    AttractionBreakdown ab = ComputeSettlementAttraction(gs);
    if (ab.total < 25 && ab.avgCivMood < 30.0f && GetCivilianCount(gs) > 2) {
        gs.emigrationWarningDays++;
        if (gs.emigrationWarningDays == 2) {
            ShowBanner(gs, TR("[이탈 경고] 정착 매력도와 민심이 위기입니다! 내일 주민이 영지를 떠납니다.",
                              "[EMIGRATION WARNING] Attraction & Mood critical! A citizen will leave tomorrow!"),
                       COLOR_HEALTH, 4.5f);
        } else if (gs.emigrationWarningDays >= 3) {
            int leaveIdx = -1;
            float lowestMood = 999.0f;
            for (int i = 0; i < (int)gs.npcs.size(); ++i) {
                const NPC& n = gs.npcs[i];
                if (n.isAdventurer || n.isLord || n.isGuard || n.isMilitia || n.ageStage == AGE_CHILD) continue;
                if (n.mood < lowestMood) {
                    lowestMood = n.mood;
                    leaveIdx = i;
                }
            }
            if (leaveIdx >= 0) {
                NPC departing = gs.npcs[leaveIdx];
                if (departing.weaponTier >= 1 && departing.namedTrait > 0) {
                    RecoverNamedWeaponToVault(gs, gs.npcs[leaveIdx]);
                }
                gs.npcs.erase(gs.npcs.begin() + leaveIdx);
                gs.totalEmigrants++;
                gs.emigrationWarningDays = 1; // Require another warning day before next departure
                std::string eMsg = (GetLanguage() == LANG_KO)
                    ? ("주민 이탈: 민심 악화로 " + departing.name + " (" + departing.familyName + ")이(가) 영지를 떠났습니다.")
                    : ("EMIGRATION: " + departing.name + " (" + departing.familyName + ") left due to poor conditions.");
                ShowBanner(gs, eMsg, COLOR_HEALTH, 4.0f);
                AddChronicleEntry(gs, 0, eMsg, 20, 26);
            }
        }
    } else {
        gs.emigrationWarningDays = 0;
    }

    SyncFamilyAccountsFromNpcs(gs);
}

// ============================================================================
// M6-2: EXTENSIBLE BUILDING METADATA, 12 TRAITS, STRESS, DISEASE/INFIRMARY & 4 FESTIVALS
// ============================================================================
Color GetBuildingColorSafe(BuildingType bt) {
    if (bt == INFIRMARY) return Color{ 118, 178, 146, 255 };
    return GetBuildingBaseColor(bt);
}

float GetBuildingHeightSafe(BuildingType bt) {
    if (bt == INFIRMARY) return GetConfig().buildings.infirmary.height;
    return GetBuildingHeight(bt);
}

const char* GetBuildingNameSafe(BuildingType bt) {
    if (bt == INFIRMARY) return TR("의무소", "Infirmary");
    return GetBuildingName(bt);
}

int GetBuildingCostSafe(BuildingType bt) {
    if (bt == INFIRMARY) return GetConfig().buildings.infirmary.cost;
    return GetBuildingCost(bt);
}

PersonalTrait RollPersonalTrait(int seedHint) {
    int r = (seedHint > 0) ? (1 + (seedHint % ((int)PTRAIT_COUNT - 1)))
                           : GetRandomValue(1, (int)PTRAIT_COUNT - 1);
    return (PersonalTrait)std::max(1, std::min((int)PTRAIT_COUNT - 1, r));
}

void EnsureNpcPersonalTrait(NPC& npc, PersonalTrait parentHint) {
    if (npc.isLord) return;
    if (npc.personalTrait != PTRAIT_NONE) return;
    if (parentHint != PTRAIT_NONE && IsPersonalTraitPositive(parentHint) && GetRandomValue(0, 1) == 0) {
        npc.personalTrait = parentHint;
    } else {
        npc.personalTrait = RollPersonalTrait(0);
    }
}

const char* GetPersonalTraitName(PersonalTrait t) {
    switch (t) {
        case PTRAIT_DILIGENT:    return TR("근면함", "Diligent");
        case PTRAIT_LAZY:        return TR("게으름", "Lazy");
        case PTRAIT_FRUGAL:      return TR("검소함", "Frugal");
        case PTRAIT_GLUTTON:     return TR("대식가", "Glutton");
        case PTRAIT_STURDY:      return TR("강건함", "Sturdy");
        case PTRAIT_FRAIL:       return TR("병약함", "Frail");
        case PTRAIT_OPTIMIST:    return TR("낙천가", "Optimist");
        case PTRAIT_MELANCHOLIC: return TR("우울함", "Melancholic");
        case PTRAIT_BRAVE:       return TR("용감함", "Brave");
        case PTRAIT_TIMID:       return TR("겁쟁이", "Timid");
        case PTRAIT_SOCIABLE:    return TR("사교적", "Sociable");
        case PTRAIT_BOOKWORM:    return TR("학구적", "Scholarly");
        default:                 return TR("평범함", "Ordinary");
    }
}

const char* GetPersonalTraitDesc(PersonalTrait t) {
    switch (t) {
        case PTRAIT_DILIGENT:    return TR("작업 +15% · 스트레스 +10%", "Work +15% · Stress +10%");
        case PTRAIT_LAZY:        return TR("작업 -15% · 스트레스 회복 +25%", "Work -15% · Stress Recov +25%");
        case PTRAIT_FRUGAL:      return TR("식량·체온 소모 -15% · 기분 +4", "Food/Chill -15% · Mood +4");
        case PTRAIT_GLUTTON:     return TR("식량 +25% · 체력 +15 · 한기 -10%", "Food +25% · HP +15 · Cold -10%");
        case PTRAIT_STURDY:      return TR("질병·동상 저항 50% · 체력 +15", "Illness/Frost -50% · HP +15");
        case PTRAIT_FRAIL:       return TR("질병 위험 +40% · 제작 숙련 +25%", "Illness +40% · Craft Mastery +25%");
        case PTRAIT_OPTIMIST:    return TR("기분 +12 · 스트레스 -25%", "Mood +12 · Stress Gain -25%");
        case PTRAIT_MELANCHOLIC: return TR("기분 -8 · 스트레스 +25% · 축제 2배", "Mood -8 · Stress +25% · 2x Fest");
        case PTRAIT_BRAVE:       return TR("전투 공격 +15% · 사기 감소 -30%", "ATK +15% · Morale Drain -30%");
        case PTRAIT_TIMID:       return TR("도주 속도 +15% · 사기 감소 +30%", "Flee +15% · Morale Drain +30%");
        case PTRAIT_SOCIABLE:    return TR("주변 기분 +4 · 교류·혼인 활발", "Nearby Mood +4 · Social");
        case PTRAIT_BOOKWORM:    return TR("숙련 1.5배 · 대장간 효율 +20%", "1.5x Mastery · Smith +20%");
        default:                 return TR("특이 성향 없음", "No special quirk");
    }
}

bool IsPersonalTraitPositive(PersonalTrait t) {
    switch (t) {
        case PTRAIT_DILIGENT:
        case PTRAIT_FRUGAL:
        case PTRAIT_STURDY:
        case PTRAIT_OPTIMIST:
        case PTRAIT_BRAVE:
        case PTRAIT_SOCIABLE:
        case PTRAIT_BOOKWORM:
            return true;
        default:
            return false;
    }
}

float GetTraitWorkSpeedMult(PersonalTrait t, bool isCraft) {
    if (t == PTRAIT_DILIGENT) return 1.15f;
    if (t == PTRAIT_LAZY) return 0.85f;
    if (t == PTRAIT_BOOKWORM && isCraft) return 1.20f;
    return 1.00f;
}

float GetTraitFoodDrainMult(PersonalTrait t) {
    if (t == PTRAIT_FRUGAL) return 0.85f;
    if (t == PTRAIT_GLUTTON) return 1.25f;
    return 1.00f;
}

float GetTraitStressGainMult(PersonalTrait t) {
    if (t == PTRAIT_OPTIMIST) return 0.75f;
    if (t == PTRAIT_DILIGENT) return 1.10f;
    if (t == PTRAIT_MELANCHOLIC) return 1.25f;
    return 1.00f;
}

float GetTraitIllnessRiskMult(PersonalTrait t) {
    if (t == PTRAIT_STURDY) return 0.50f;
    if (t == PTRAIT_FRAIL) return 1.40f;
    return 1.00f;
}

float GetTraitMoodOffset(PersonalTrait t) {
    if (t == PTRAIT_OPTIMIST) return 12.0f;
    if (t == PTRAIT_FRUGAL) return 4.0f;
    if (t == PTRAIT_MELANCHOLIC) return -8.0f;
    return 0.0f;
}

float GetTraitCombatAtkMult(PersonalTrait t) {
    return (t == PTRAIT_BRAVE) ? 1.15f : 1.00f;
}

float GetTraitMoraleDrainMult(PersonalTrait t) {
    if (t == PTRAIT_BRAVE) return 0.70f;
    if (t == PTRAIT_TIMID) return 1.30f;
    return 1.00f;
}

const char* GetIllnessName(IllnessType il) {
    switch (il) {
        case ILLNESS_COLD:         return TR("동계 감기", "Winter Chill");
        case ILLNESS_FEVER:        return TR("열병", "Marsh Fever");
        case ILLNESS_WOUND_INFECT: return TR("전상 감염", "Infected Wound");
        default:                   return TR("건강", "Healthy");
    }
}

const char* GetIllnessEffectDesc(IllnessType il) {
    switch (il) {
        case ILLNESS_COLD:         return TR("작업 -25% · 이동 -15% · 약한 전염성", "Work -25% · Move -15% · Mild contagion");
        case ILLNESS_FEVER:        return TR("작업 -35% · 체력 -3/일 · 전염성 높음", "Work -35% · -3 HP/d · Contagious");
        case ILLNESS_WOUND_INFECT: return TR("작업 -30% · 체력 -5/일 · 의무소 치료 필요", "Work -30% · -5 HP/d · Needs Infirmary");
        default:                   return TR("질병 없음", "No illness");
    }
}

bool HasActiveInfirmary(const GameState& gs) {
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            if (!gs.grid[y][x].isRuined && gs.grid[y][x].type == INFIRMARY) return true;
        }
    }
    return false;
}

int CountSickCitizens(const GameState& gs) {
    int cnt = 0;
    for (const auto& n : gs.npcs) {
        if (!n.isLord && n.health > 0.0f && n.illness != ILLNESS_NONE) cnt++;
    }
    return cnt;
}

int CountInfirmaryPatients(const GameState& gs, int ix, int iy) {
    int cnt = 0;
    for (const auto& n : gs.npcs) {
        if (n.headingToInfirmary && n.infirmaryTargetX == ix && n.infirmaryTargetY == iy) cnt++;
    }
    return cnt;
}

bool CureNpcIllness(GameState& gs, NPC& npc, bool atInfirmary) {
    bool wasSickOrHurt = (npc.illness != ILLNESS_NONE || npc.hasFrostbite || npc.health < GetAdventurerMaxHp(npc) * 0.85f);
    npc.illness = ILLNESS_NONE;
    npc.illnessDays = 0;
    npc.hasFrostbite = false;
    npc.health = fminf(GetAdventurerMaxHp(npc), npc.health + (atInfirmary ? 45.0f : 25.0f));
    npc.stress = fmaxf(0.0f, npc.stress - (atInfirmary ? 25.0f : 10.0f));
    npc.mood = fminf(100.0f, npc.mood + 10.0f);
    if (atInfirmary && wasSickOrHurt) {
        gs.totalPatientsCured++;
        TriggerNpcEmote(npc, 9, 2.2f);
        SpawnImpactSparks(gs, npc.gridPos, COLOR_SURPLUS, 8, 2);
        PlayWorldSfx(SFX_HEAL, npc.gridPos, 0.75f);
        gs.floatTexts.push_back(FloatingText{
            TR("의무소 완치!", "Infirmary Cured!"),
            GetIsometricPos(npc.gridPos.x, npc.gridPos.y), 2.2f, COLOR_SURPLUS
        });
    }
    return wasSickOrHurt;
}

bool TriggerEmergencySanitation(GameState& gs) {
    const SimulationConfig& sc = GetConfig().sim;
    if (gs.sanitationDays > 0) {
        ShowBanner(gs, TR("이미 긴급 방역이 시행 중입니다.", "Emergency Sanitation is already active."), COLOR_SURPLUS, 2.0f);
        return false;
    }
    if (gs.gold < sc.sanitationCostGold) {
        std::string err = (GetLanguage() == LANG_KO)
            ? ("금고 부족: 긴급 방역에 " + std::to_string(sc.sanitationCostGold) + "g가 필요합니다.")
            : ("Need " + std::to_string(sc.sanitationCostGold) + "g for Emergency Sanitation.");
        ShowBanner(gs, err, COLOR_HEALTH, 2.4f);
        return false;
    }
    gs.gold -= sc.sanitationCostGold;
    gs.econ.dailyUpkeep += sc.sanitationCostGold;
    gs.sanitationDays = 3;
    int treated = 0;
    for (auto& n : gs.npcs) {
        if (n.isLord || n.health <= 0.0f) continue;
        n.stress = fmaxf(0.0f, n.stress - 10.0f);
        if (n.illness != ILLNESS_NONE) {
            n.illnessDays += 2;
            treated++;
        }
    }
    PlayUiSfx(SFX_HEAL, 0.85f);
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("긴급 방역 실시! (3일간 전염률 -80% · 환자 " + std::to_string(treated) + "명 증상 완화)")
        : ("Emergency Sanitation active! (3d -80% contagion · " + std::to_string(treated) + " eased)");
    ShowBanner(gs, msg, COLOR_SURPLUS, 3.2f);
    AddChronicleEntry(gs, 0, msg, 20, 20);
    return true;
}

FestivalType GetCurrentSeasonFestival(Season s) {
    switch (s) {
        case SPRING: return FESTIVAL_SPRING_SOWING;
        case SUMMER: return FESTIVAL_SUMMER_TOURNEY;
        case AUTUMN: return FESTIVAL_AUTUMN_HARVEST;
        case WINTER: return FESTIVAL_WINTER_SOLSTICE;
        default:     return FESTIVAL_SPRING_SOWING;
    }
}

const char* GetFestivalName(FestivalType f) {
    switch (f) {
        case FESTIVAL_SPRING_SOWING:   return TR("봄 파종제", "Spring Planting Feast");
        case FESTIVAL_SUMMER_TOURNEY:  return TR("여름 검술제", "Summer Tourney");
        case FESTIVAL_AUTUMN_HARVEST:  return TR("가을 수확제", "Autumn Harvest Feast");
        case FESTIVAL_WINTER_SOLSTICE: return TR("겨울 동지 불꽃제", "Winter Solstice Vigil");
        default:                       return TR("없음", "None");
    }
}

const char* GetFestivalDesc(FestivalType f) {
    switch (f) {
        case FESTIVAL_SPRING_SOWING:   return TR("2일간 작물 성장 +40% · 출산 속도 +35% · 스트레스 대폭 해소", "2d: Crops +40% · Births +35% · Stress relief");
        case FESTIVAL_SUMMER_TOURNEY:  return TR("2일간 모험가 유입 2배 · 명성 +20 · 전투 XP +40%", "2d: 2x Hero arrival · +20 Renown · +40% XP");
        case FESTIVAL_AUTUMN_HARVEST:  return TR("2일간 세수 +25% · 매력도 +20 · 소요 -15", "2d: Tax +25% · Attraction +20 · Unrest -15");
        case FESTIVAL_WINTER_SOLSTICE: return TR("2일간 한기 -40% · 동상/감기 치유 · 사기 +20", "2d: Chill -40% · Clears Cold/Frost · Morale +20");
        default:                       return "";
    }
}

bool CanHostSeasonalFestival(const GameState& gs, std::string* outReason) {
    const SimulationConfig& sc = GetConfig().sim;
    if (gs.festivalDaysLeft > 0) {
        if (outReason) *outReason = TR("축제가 이미 진행 중입니다.", "Festival already in progress.");
        return false;
    }
    if (gs.festivalCooldownDays > 0) {
        if (outReason) {
            *outReason = (GetLanguage() == LANG_KO)
                ? ("재개최 대기 (" + std::to_string(gs.festivalCooldownDays) + "일 남음)")
                : ("Cooldown (" + std::to_string(gs.festivalCooldownDays) + "d left)");
        }
        return false;
    }
    if (gs.gold < sc.festivalCostGold) {
        if (outReason) {
            *outReason = (GetLanguage() == LANG_KO)
                ? ("골드 부족 (" + std::to_string(sc.festivalCostGold) + "g 필요)")
                : ("Need " + std::to_string(sc.festivalCostGold) + "g");
        }
        return false;
    }
    if ((gs.townMeat + gs.townPlant) < sc.festivalCostFood) {
        if (outReason) {
            *outReason = (GetLanguage() == LANG_KO)
                ? ("식량 부족 (" + std::to_string(sc.festivalCostFood) + " 필요)")
                : ("Need " + std::to_string(sc.festivalCostFood) + " food");
        }
        return false;
    }
    return true;
}

bool HostSeasonalFestival(GameState& gs) {
    std::string reason;
    if (!CanHostSeasonalFestival(gs, &reason)) {
        ShowBanner(gs, reason, COLOR_HEALTH, 2.4f);
        return false;
    }
    const SimulationConfig& sc = GetConfig().sim;
    gs.gold -= sc.festivalCostGold;
    gs.econ.dailyUpkeep += sc.festivalCostGold;
    int foodNeed = sc.festivalCostFood;
    int takePlant = std::min(gs.townPlant, foodNeed);
    gs.townPlant -= takePlant;
    foodNeed -= takePlant;
    if (foodNeed > 0) gs.townMeat = std::max(0, gs.townMeat - foodNeed);

    FestivalType ft = GetCurrentSeasonFestival(gs.currentSeason);
    gs.activeFestival = ft;
    gs.festivalDaysLeft = std::max(1, sc.festivalDurationDays);
    gs.festivalCooldownDays = 6;
    gs.totalFestivalsHeld++;

    for (auto& n : gs.npcs) {
        if (n.health <= 0.0f) continue;
        float moodGain = (ft == FESTIVAL_AUTUMN_HARVEST) ? 25.0f : 20.0f;
        float stressDrop = (ft == FESTIVAL_AUTUMN_HARVEST) ? 40.0f : 35.0f;
        if (n.personalTrait == PTRAIT_MELANCHOLIC) stressDrop *= 1.8f;
        n.mood = fminf(100.0f, n.mood + moodGain);
        n.stress = fmaxf(0.0f, n.stress - stressDrop);
        if (ft == FESTIVAL_WINTER_SOLSTICE) {
            n.warmth = fminf(100.0f, n.warmth + 25.0f);
            n.hasFrostbite = false;
            n.morale = fminf(100.0f, n.morale + 20.0f);
            if (n.illness == ILLNESS_COLD) {
                n.illness = ILLNESS_NONE;
                n.illnessDays = 0;
            }
        }
        TriggerNpcEmote(n, 7, 3.0f);
    }

    if (ft == FESTIVAL_SUMMER_TOURNEY) {
        AddGuildReputation(gs, 20);
    } else if (ft == FESTIVAL_AUTUMN_HARVEST) {
        gs.settlementUnrest = fmaxf(0.0f, gs.settlementUnrest - 15.0f);
    }

    SpawnLevelUpBurst(gs, Vector2{ 20.0f, 20.0f });
    SpawnWorldEffect(gs, Vector2{ 20.0f, 20.0f }, 6.0f, COLOR_GOLD, 1, 1.0f);
    PlayUiSfx(SFX_LEVELUP, 0.90f);
    PlayWorldSfx(SFX_CHEER, Vector2{ 20.0f, 20.0f }, 0.85f);

    std::string msg = (GetLanguage() == LANG_KO)
        ? (std::string("마을 축제 개막! [") + GetFestivalName(ft) + "] — " + GetFestivalDesc(ft))
        : (std::string("VILLAGE FESTIVAL! [") + GetFestivalName(ft) + "] — " + GetFestivalDesc(ft));
    ShowBanner(gs, msg, COLOR_GOLD, 4.2f);
    AddChronicleEntry(gs, 0, msg, 20, 20);
    return true;
}

void ProcessDailyHealthStressAndFestivals(GameState& gs) {
    if (gs.sanitationDays > 0) gs.sanitationDays--;
    if (gs.festivalCooldownDays > 0) gs.festivalCooldownDays--;
    if (gs.festivalDaysLeft > 0) {
        gs.festivalDaysLeft--;
        if (gs.festivalDaysLeft == 0) {
            gs.activeFestival = FESTIVAL_NONE;
        }
    }

    bool hasInf = HasActiveInfirmary(gs);
    bool hasCleric = false;
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer && n.advClass == ADV_CLERIC && n.health > 0.0f) { hasCleric = true; break; }
    }
    int effTax = GetEffectiveTaxRatePct(gs);
    bool winterSolstice = (gs.festivalDaysLeft > 0 && gs.activeFestival == FESTIVAL_WINTER_SOLSTICE);
    float hygieneMult = (hasInf ? 0.40f : 1.0f) * (gs.sanitationDays > 0 ? 0.20f : 1.0f);

    // 1. Daily Stress Update & Existing Illness Wear/Recovery
    std::vector<int> contagiousIndices;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
        NPC& n = gs.npcs[i];
        if (n.isLord || n.health <= 0.0f) continue;
        EnsureNpcPersonalTrait(n);

        if (!n.isAdventurer) {
            float stressGain = 0.0f;
            float stressDrop = 4.0f;
            if (effTax >= 130) stressGain += 6.0f;
            if (n.mood < 40.0f) stressGain += 8.0f;
            if (gs.currentWeather == WEATHER_BLIZZARD || gs.invasionActive) stressGain += 6.0f;
            if (n.hasFrostbite) stressGain += 7.0f;
            if (n.illness != ILLNESS_NONE) stressGain += 8.0f;

            if (n.homeX >= 0 && n.homeY >= 0 && gs.grid[n.homeY][n.homeX].type == PEASANT_HUT && gs.grid[n.homeY][n.homeX].level >= 2) {
                stressDrop += 4.0f;
            }
            if (hasInf) stressDrop += 3.0f;
            if (gs.festivalDaysLeft > 0) stressDrop += 15.0f;
            if (n.personalTrait == PTRAIT_LAZY) stressDrop *= 1.25f;

            stressGain *= GetTraitStressGainMult(n.personalTrait);
            n.stress = fmaxf(0.0f, fminf(100.0f, n.stress + stressGain - stressDrop));
            if (n.stress >= 92.0f) {
                gs.settlementUnrest = fminf(100.0f, gs.settlementUnrest + 2.5f);
                n.mood = fmaxf(0.0f, n.mood - 6.0f);
            }
        }

        if (n.illness != ILLNESS_NONE) {
            n.illnessDays++;
            if (n.illness == ILLNESS_FEVER) {
                n.health = fmaxf(15.0f, n.health - 3.0f);
                contagiousIndices.push_back((int)i);
            } else if (n.illness == ILLNESS_WOUND_INFECT) {
                n.health = fmaxf(15.0f, n.health - 5.0f);
            } else if (n.illness == ILLNESS_COLD) {
                contagiousIndices.push_back((int)i);
            }
            int recoverThreshold = (n.illness == ILLNESS_COLD) ? 4 : (n.illness == ILLNESS_FEVER ? 5 : 6);
            if (hasInf) recoverThreshold = std::max(2, recoverThreshold - 1);
            if (gs.sanitationDays > 0) recoverThreshold = std::max(1, recoverThreshold - 1);
            if (n.illnessDays >= recoverThreshold) {
                CureNpcIllness(gs, n, false);
            }
        }
    }

    // 2. Contagion Spread (capped to 1 transmission per carrier/day)
    for (int srcIdx : contagiousIndices) {
        const NPC& src = gs.npcs[srcIdx];
        if (src.illness != ILLNESS_COLD && src.illness != ILLNESS_FEVER) continue;
        float baseChance = (src.illness == ILLNESS_FEVER) ? 18.0f : 12.0f;
        for (size_t j = 0; j < gs.npcs.size(); ++j) {
            if ((int)j == srcIdx) continue;
            NPC& dst = gs.npcs[j];
            if (dst.isLord || dst.health <= 0.0f || dst.illness != ILLNESS_NONE) continue;
            bool sameHome = (src.homeX >= 0 && src.homeX == dst.homeX && src.homeY == dst.homeY);
            bool nearTile = (GridDist(src.gridPos.x, src.gridPos.y, dst.gridPos.x, dst.gridPos.y) <= 2.5f);
            if (!sameHome && !nearTile) continue;
            int chance = (int)roundf(baseChance * hygieneMult * GetTraitIllnessRiskMult(dst.personalTrait));
            if (chance > 0 && GetRandomValue(1, 100) <= chance) {
                dst.illness = src.illness;
                dst.illnessDays = 0;
                gs.floatTexts.push_back(FloatingText{
                    std::string(TR("전염: ", "Caught ")) + GetIllnessName(dst.illness),
                    GetIsometricPos(dst.gridPos.x, dst.gridPos.y), 2.4f, COLOR_HEALTH
                });
                break;
            }
        }
    }

    // 3. Spontaneous New Illness Triggers
    for (auto& n : gs.npcs) {
        if (n.isLord || n.health <= 0.0f || n.illness != ILLNESS_NONE) continue;
        float riskMult = GetTraitIllnessRiskMult(n.personalTrait) * (hasInf ? 0.50f : 1.0f) * (gs.sanitationDays > 0 ? 0.20f : 1.0f);
        if (!winterSolstice && (n.hasFrostbite || (gs.currentSeason == WINTER && n.warmth < 35.0f))) {
            int ch = (int)roundf(14.0f * riskMult);
            if (ch > 0 && GetRandomValue(1, 100) <= ch) {
                n.illness = ILLNESS_COLD;
                n.illnessDays = 0;
                gs.floatTexts.push_back(FloatingText{ TR("질병: 동계 감기!", "Sick: Winter Chill!"),
                                                      GetIsometricPos(n.gridPos.x, n.gridPos.y), 2.4f, COLOR_WARMTH });
                continue;
            }
        }
        if (gs.currentBiome == BIOME_MARSH || gs.currentWeather == WEATHER_MIASMA || n.stress >= 75.0f) {
            int ch = (int)roundf(10.0f * riskMult);
            if (ch > 0 && GetRandomValue(1, 100) <= ch) {
                n.illness = ILLNESS_FEVER;
                n.illnessDays = 0;
                gs.floatTexts.push_back(FloatingText{ TR("질병: 열병!", "Sick: Fever!"),
                                                      GetIsometricPos(n.gridPos.x, n.gridPos.y), 2.4f, COLOR_HEALTH });
                continue;
            }
        }
        if (n.health < 55.0f && !n.isSleeping) {
            int ch = (int)roundf(12.0f * riskMult * (hasCleric ? 0.50f : 1.0f));
            if (ch > 0 && GetRandomValue(1, 100) <= ch) {
                n.illness = ILLNESS_WOUND_INFECT;
                n.illnessDays = 0;
                gs.floatTexts.push_back(FloatingText{ TR("질병: 전상 감염!", "Sick: Infected Wound!"),
                                                      GetIsometricPos(n.gridPos.x, n.gridPos.y), 2.4f, COLOR_HEALTH });
            }
        }
    }
}

