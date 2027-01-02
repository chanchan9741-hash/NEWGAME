#ifndef SETTLEMENT_SYSTEMS_H
#define SETTLEMENT_SYSTEMS_H

#include "types.h"
#include <string>

// Backyard extensions, Territory Expansion & Effective Market Pricing
bool InstallHouseBackyard(GameState& gs, int x, int y, BackyardType bt);
bool ExpandTerritory(GameState& gs);
int GetEffectiveMarketPrice(const GameState& gs, int basePrice, int currentStock, int targetStock,
                            bool isFood, bool isFirewood, bool isTownBuying);

// Closed-Loop Economy: Building Upkeep, Progressive Family Tax, Dynamic Local Prices & Imperial Exchange
int GetBuildingDailyUpkeep(const GameState& gs, const Building& b);
int ComputeDailyBuildingUpkeep(const GameState& gs);
int ComputeDailyFixedExpenses(const GameState& gs);
int ComputeFamilyDailyTax(const GameState& gs, const FamilyAccount& fa);
int ComputeProjectedDailyTax(const GameState& gs);
int GetEffectiveTaxRatePct(const GameState& gs);
void SetTaxRatePct(GameState& gs, int pct);
float GetWagePolicyMult(int wagePolicy);
float GetWageWorkSpeedMult(int wagePolicy);
int GetEffectiveLocalFoodPrice(const GameState& gs);
int GetEffectiveLocalWoodPrice(const GameState& gs);
const char* GetMarketRegimeName(MarketRegime r);
const char* GetMarketRegimeDesc(MarketRegime r);
void RollSeasonalMarketRegime(GameState& gs);
int ComputeSettlementProsperity(const GameState& gs);
const char* GetProsperityTierName(int score);
bool IssueImperialBond(GameState& gs);
void DistributeServiceDividend(GameState& gs, int totalFee, int familySharePct, int preferredFamilyId = 0);
int GetDailyTradeLiquidityCap(const GameState& gs);
void GetImperialExchangePrices(const GameState& gs, int commodity, int& outBuyBatch, int& outSellBatch, int& outTrend);
bool ExecuteImperialTrade(GameState& gs, int commodity, bool isBuy, bool silent = false);
int ProcessDailyAutoTrade(GameState& gs);

// M4-1: Shared Family Treasury, Autonomous House Development & Seasonal Roster
const char* GetWeatherName(WeatherType w);
const char* GetFamilyTraitName(FamilyTrait t);
const char* GetDungeonModifierName(int mod);
const char* GetWatchtowerPriorityName(int prio);
const char* GetLegacyPerkDesc(EndingType e);
void RollDailyWeather(GameState& gs);
FamilyAccount* FindFamilyAccount(GameState& gs, int familyId);
const FamilyAccount* FindFamilyAccount(const GameState& gs, int familyId);
FamilyAccount& EnsureFamilyAccount(GameState& gs, int familyId, const std::string& surname = "");
void SyncFamilyAccountsFromNpcs(GameState& gs);
float GetNpcAvailableGold(const GameState& gs, const NPC& npc);
float GetNpcDebt(const GameState& gs, const NPC& npc);
void AddNpcGold(GameState& gs, NPC& npc, float delta);
void AddNpcDebt(GameState& gs, NPC& npc, float delta);
float GetHouseFamiliesGold(const GameState& gs, int x, int y, float* outSurplus = nullptr);
bool TryAutonomousHouseDevelopment(GameState& gs, int x, int y);
int ProcessAutonomousFamilyDevelopment(GameState& gs);
const char* GetRosterPresetName(int presetIdx);
int ApplySeasonalRosterPreset(GameState& gs, int presetIdx);

// M4-2: Protagonist Lord Origin (T-37) & Equipment Durability / Repair / Named Heirlooms (T-38)
const char* GetLordOriginName(LordOrigin o);
const char* GetLordOriginShortName(LordOrigin o);
const char* GetLordOriginPassiveDesc(LordOrigin o);
const char* GetLordOriginSkillName(LordOrigin o);
bool IsLordPassiveActive(const GameState& gs);
int GetEffectiveResearchCost(const GameState& gs, int baseCost);
int GetEffectiveEnchantCost(const GameState& gs);
int GetEffectiveMercFee(const GameState& gs);

int GetEquipmentBasePrice(int tier, bool isArmor);
int ComputeRepairCost(int tier, bool isArmor, float curDur);
int ComputeNpcTotalRepairCost(const NPC& npc);
float GetWeaponDurabilityMult(const NPC& npc);
float GetArmorMitigationMult(const NPC& npc);
void ApplyEquipmentWear(GameState& gs, NPC& npc, float weaponWear, float armorWear);
bool RepairNpcEquipment(GameState& gs, int npcIdx, bool payFromTreasury = false);
int RepairAllGarrisonGear(GameState& gs);
bool EnhanceNpcWeaponDirect(GameState& gs, int npcIdx, bool payFromTreasury = true);
bool TriageWoundedLord(GameState& gs);
const char* GetNamedTraitName(int namedTrait);
float GetHeirloomAuctionMultiplier(int namedTrait);
int GetHeirloomAuctionPrice(const HeirloomItem& h);
bool TryEngraveNamedWeapon(GameState& gs, NPC& npc, int triggerTrait);
void RecoverNamedWeaponToVault(GameState& gs, NPC& npc);
bool AuctionHeirloom(GameState& gs, int heirloomId);
bool BestowHeirloom(GameState& gs, int heirloomId, int targetNpcIdx = -1);

// M4-3: Ward Pylon (T-42), Ruins Restoration Onboarding (T-40), Chronicle & Drama (T-41)
const char* GetWardModeName(WardMode mode);
const char* GetWardModeDesc(WardMode mode);
float GetWardEffectiveRadius(const GameState& gs, WardMode mode);
bool IsTileUnderWard(const GameState& gs, float gx, float gy, WardMode mode);
bool RefuelWardPylon(GameState& gs, int x, int y);
bool HasDormantWardPylon(const GameState& gs);
bool HasActiveMemorial(const GameState& gs);

const char* GetRuinsDisplayName(BuildingType bt);
int GetRestoreRuinsCost(BuildingType bt);
bool RestoreRuinedBuilding(GameState& gs, int x, int y);
void UpdateOnboardingProgress(GameState& gs);
const char* GetOnboardingStageText(int stage);

void AddChronicleEntry(GameState& gs, int category, const std::string& text, int focusX = -1, int focusY = -1);
bool CheckAndTriggerDramaEvent(GameState& gs);
bool ResolveDramaEvent(GameState& gs, bool chooseOptionA);

// M4-4: 5 Frontier Biomes (T-26), Multi-Holding Supply Caravans (T-18), 4 Factions & 6 Edicts (T-27)
BiomeType GetSectorBiome(int sector);
const char* GetBiomeName(BiomeType biome);
const char* GetBiomeShortName(BiomeType biome);
const char* GetBiomeEffectDesc(BiomeType biome);
float GetBiomeFarmGrowthMult(BiomeType biome);
float GetBiomeWarmthDrainMult(BiomeType biome);
float GetBiomeSmithSpeedMult(BiomeType biome);

const char* GetSupplyFocusName(SupplyFocus focus);
SectorHolding BuildHoldingSnapshot(const GameState& gs);
void AdvanceToNextFrontierSector(GameState& gs);
bool InvestInHolding(GameState& gs, int holdingIdx);
bool SpawnSupplyCaravan(GameState& gs);
void CompleteSupplyCaravanDelivery(GameState& gs);
bool ProcessDailyHoldingsAndCaravan(GameState& gs);

const char* GetFactionName(FactionId f);
const char* GetFactionBonusDesc(FactionId f);
void AdjustFactionRep(GameState& gs, FactionId f, int delta);

const char* GetEdictName(EdictType e);
const char* GetEdictDesc(EdictType e);
bool HasEdict(const GameState& gs, EdictType e);
int CountActiveEdicts(const GameState& gs);
bool ToggleEdict(GameState& gs, EdictType e);
void ProcessSeasonalFactionEdicts(GameState& gs);

// M4-5: Custom Ruleset, Map Seed Sharing, Theme Challenges (T-43) & 4 Multi-Endings (T-28)
const char* GetChallengeName(ChallengeMode c);
const char* GetChallengeRuleDesc(ChallengeMode c);
const char* GetChallengeGoalDesc(ChallengeMode c);
const char* GetChallengeRewardTitle(ChallengeMode c);
const char* GetEndingTitle(EndingType e);
const char* GetEndingDesc(EndingType e);
std::string FormatRulesetSeedCode(const CustomRuleset& r);
bool ParseRulesetSeedCode(const std::string& code, CustomRuleset& out);
void ApplyChallengePreset(CustomRuleset& r, ChallengeMode c);
bool RepayImperialLoan(GameState& gs, int amount = 100);
bool IsEndingQualified(const GameState& gs, EndingType e);
bool ClaimEndingDestiny(GameState& gs, EndingType e);
void EvaluateChallengeAndEnding(GameState& gs);

// M5-1: 4 Adventurer Classes, 4-Member Party Formation & Guild Ranks F -> S (T-12)
const char* GetAdventurerClassName(AdventurerClass c);
const char* GetAdventurerClassShortName(AdventurerClass c);
const char* GetAdventurerClassRoleDesc(AdventurerClass c);
const char* GetArchetypeName(AdventurerArchetype a);
const char* GetClassSkillName(AdventurerClass c);
Color GetAdventurerClassColor(AdventurerClass c);
float GetAdventurerMaxHp(const NPC& npc);
bool HasTownMageBonus(const GameState& gs);
bool HasTownRunecasterBonus(const GameState& gs);
bool TryPromoteAdventurerArchetype(GameState& gs, NPC& npc);

int GetGuildRankIndex(const GameState& gs); // 0=F .. 6=S
const char* GetGuildRankLabel(int rankIdx);
const char* GetGuildRankPerkDesc(int rankIdx);
int GetGuildNextRankThreshold(int rankIdx);
void AddGuildReputation(GameState& gs, int delta);

AdventurerParty* FindPartyById(GameState& gs, int partyId);
const AdventurerParty* FindPartyById(const GameState& gs, int partyId);
int GetPartyLeaderIndex(const GameState& gs, const AdventurerParty& p);
const char* GetPartyMissionLabel(const GameState& gs, const AdventurerParty& p);
bool IsPartyGoldenSynergyActive(const GameState& gs, const NPC& npc);
bool IsPartyPaladinAuraActive(const GameState& gs, const NPC& npc);
int UpdateAdventurerParties(GameState& gs);
bool DispatchPartyToDungeon(GameState& gs, int partyId, int dungeonId = -1);
bool RecallPartyToTown(GameState& gs, int partyId);
void SyncPartyQuestToMembers(GameState& gs, int partyId, int questId, int targetDungeonId = -1);
void SpawnWorldEffect(GameState& gs, Vector2 gridPos, float maxRadius, Color col, int style = 0, float duration = 0.65f);

// M5-2: Economy Time-Series History (T-32)
void RecordDailyEconSnapshot(GameState& gs);

// M5-4: 3-Stage Frontier Fog of War & Scouting Vision (T-30)
void RevealFogCircle(GameState& gs, float cx, float cy, float radius);
void UpdateFogOfWar(GameState& gs);
int GetFogExploredPct(const GameState& gs);
bool IsTileVisible(const GameState& gs, int x, int y);
bool IsTileExplored(const GameState& gs, int x, int y);

// M6-1: Transparent Immigration, Emigration, Marriage, Natural Birth & Compressed Lifecycle
struct AttractionBreakdown {
    int baseScore = 50;
    int housingBonus = 0;
    int supplyBonus = 0;
    int taxEffect = 0;
    int wageEffect = 0;
    int infraBonus = 0;
    int prosperityBonus = 0;
    int charterBonus = 0;
    int unrestPenalty = 0;
    int hazardPenalty = 0;
    int tragedyPenalty = 0;
    int total = 50;
    int freeBeds = 0;
    float avgCivMood = 75.0f;
    float dailyProgressRate = 0.0f; // % per day (0 when blocked)
    std::string blockerReason;
};

struct AdventurerArrivalInfo {
    int currentCount = 0;
    int capacity = 0;
    float progress = 0.0f;     // 0..100
    float dailyRate = 0.0f;    // % per day
    bool canProgress = false;
    std::string statusReason;
};

struct FamilyBirthStatus {
    int familyId = 0;
    std::string surname;
    int homeX = -1;
    int homeY = -1;
    int children = 0;
    int youths = 0;
    int adults = 0;
    int elders = 0;
    int totalMembers = 0;
    int freeBedsInHome = 0;
    float avgMood = 0.0f;
    float treasuryGold = 0.0f;
    float birthProgress = 0.0f; // 0..100
    bool condHasBed = false;
    bool condHasCouple = false;
    bool condSurvivalOk = false;
    bool condMoodWealthOk = false;
    bool canProgress = false;
    float dailyRate = 0.0f;
    std::string missingReason;
};

int GetTerritoryMaxNpcs(const GameState& gs);
int GetCivilianCount(const GameState& gs);
int GetAdventurerCount(const GameState& gs);
int GetInnCapacity(const GameState& gs);

AgeStage ComputeAgeStage(float ageDays);
const char* GetAgeStageName(AgeStage stage);
const char* GetAgeStageShortTag(AgeStage stage);
float GetNpcAgeWorkMult(const NPC& npc, bool isCraft);
float GetNpcAgeFoodMult(const NPC& npc);
bool CanNpcConscript(const NPC& npc);

AttractionBreakdown ComputeSettlementAttraction(const GameState& gs);
AdventurerArrivalInfo ComputeAdventurerArrivalInfo(const GameState& gs);
FamilyBirthStatus EvaluateFamilyBirthStatus(const GameState& gs, int familyId);

bool ActivateSettlerCharter(GameState& gs);
void ToggleBirthSubsidy(GameState& gs);
bool SpawnImmigrantArrival(GameState& gs);
bool SpawnAdventurerArrival(GameState& gs);
void ProcessDailyPopulationAndLifecycle(GameState& gs);

// M6-2: Extensible Building Metadata (preserves utils.cpp untouched) + 12 Traits, Stress, Disease/Infirmary & 4 Festivals
Color GetBuildingColorSafe(BuildingType bt);
float GetBuildingHeightSafe(BuildingType bt);
const char* GetBuildingNameSafe(BuildingType bt);
int GetBuildingCostSafe(BuildingType bt);

PersonalTrait RollPersonalTrait(int seedHint = 0);
void EnsureNpcPersonalTrait(NPC& npc, PersonalTrait parentHint = PTRAIT_NONE);
const char* GetPersonalTraitName(PersonalTrait t);
const char* GetPersonalTraitDesc(PersonalTrait t);
bool IsPersonalTraitPositive(PersonalTrait t);
float GetTraitWorkSpeedMult(PersonalTrait t, bool isCraft);
float GetTraitFoodDrainMult(PersonalTrait t);
float GetTraitStressGainMult(PersonalTrait t);
float GetTraitIllnessRiskMult(PersonalTrait t);
float GetTraitMoodOffset(PersonalTrait t);
float GetTraitCombatAtkMult(PersonalTrait t);
float GetTraitMoraleDrainMult(PersonalTrait t);

const char* GetIllnessName(IllnessType il);
const char* GetIllnessEffectDesc(IllnessType il);
bool HasActiveInfirmary(const GameState& gs);
int CountSickCitizens(const GameState& gs);
int CountInfirmaryPatients(const GameState& gs, int ix, int iy);
bool CureNpcIllness(GameState& gs, NPC& npc, bool atInfirmary = true);
bool TriggerEmergencySanitation(GameState& gs);

FestivalType GetCurrentSeasonFestival(Season s);
const char* GetFestivalName(FestivalType f);
const char* GetFestivalDesc(FestivalType f);
bool CanHostSeasonalFestival(const GameState& gs, std::string* outReason = nullptr);
bool HostSeasonalFestival(GameState& gs);
void ProcessDailyHealthStressAndFestivals(GameState& gs);

// Map Initialization
void InitFrontierMap(GameState& gs, int sector = 1, LordOrigin origin = LORD_KNIGHT,
                     bool ruinsOnboarding = false, const CustomRuleset* customRules = nullptr);

#endif // SETTLEMENT_SYSTEMS_H
