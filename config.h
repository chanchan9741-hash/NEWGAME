#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <vector>

struct BuildingSpec {
    int cost = 0;
    float height = 0.0f;
};

struct BuildingConfig {
    BuildingSpec peasantHut        = { 100, 40.0f };
    BuildingSpec watchtower        = { 300, 85.0f };
    BuildingSpec blacksmith        = { 600, 50.0f };
    BuildingSpec farmland          = { 200, 0.0f };
    BuildingSpec road              = { 10, 0.0f };
    BuildingSpec townHall          = { 1000, 75.0f };
    BuildingSpec townSquare        = { 30, 0.0f };
    BuildingSpec forest            = { 0, 35.0f };
    BuildingSpec adventurerLodging = { 400, 55.0f };
    BuildingSpec tavern            = { 800, 65.0f };
    BuildingSpec fence             = { 25, 22.0f };
    BuildingSpec woodcutter        = { 150, 38.0f };
    BuildingSpec wardPylon         = { 350, 62.0f };
    BuildingSpec memorial          = { 180, 48.0f };
    BuildingSpec infirmary         = { 260, 44.0f };

    int houseUpgradeLv2Gold = 250;
    int houseUpgradeLv2Wood = 20;
    int houseUpgradeLv3Gold = 500;
    int houseUpgradeLv3Wood = 40;
    int backyardCostGold    = 120;
    int backyardCostWood    = 10;
};

struct EconomyConfig {
    int startingGold      = 1000;
    int sectorGoldBonus   = 400;
    int startingMeat      = 80;
    int startingPlant     = 70;
    int startingFirewood  = 60;
    int startingWeapons   = 2;

    float taxPerCitizen   = 2.0f;
    float farmlandTaxRate = 0.10f;
    float taxResearchMult = 1.20f;

    int guardDailyWage    = 50;
    float farmSowWage     = 12.0f;
    float farmHarvestWage = 20.0f;
    float woodcutterWage  = 15.0f;
    float ironCraftWage   = 18.0f;
    float runicCraftWage  = 25.0f;
    float ironArmorWage   = 20.0f;
    float runicArmorWage  = 28.0f;

    int foodPrice         = 10;
    int firewoodPrice     = 8;
    int tavernFee         = 15;
    int innLodgingFee     = 20;

    int ironWeaponPrice   = 60;
    int runicWeaponPrice  = 160;
    int ironArmorPrice    = 80;
    int runicArmorPrice   = 200;
    int enhanceBaseCost   = 40;
    int enhanceStepCost   = 25;
    int enhanceBaseChance = 80;
    int enhanceStepPenalty= 12;

    int mercHireFee       = 100;
    float mercDuration    = 180.0f;
    int questSlayCost     = 80;
    int questDungeonCost  = 150;
    int questSweepCost    = 100;
    int questLootCost     = 110;
    int questDefendCost   = 140;
    int enchantCost       = 50;

    int expandLv2Cost     = 1500;
    int expandLv3Cost     = 4000;

    int researchSowingCost     = 300;
    int researchTaxCost        = 500;
    int researchPlowCost       = 700;
    int researchInsulationCost = 450;

    int marketMeatBuy     = 6;
    int marketMeatSell    = 8;
    int marketPlantBuy    = 5;
    int marketPlantSell   = 7;
    int marketWoodBuy     = 4;
    int marketWoodSell    = 6;
    int marketSlimeBuy    = 10;
    int marketBoneBuy     = 8;
    int marketLeatherBuy  = 15;
    int marketDarkCoreBuy = 40;

    // M4-2: Equipment Repair Economy (T-38)
    float repairCostFactor       = 0.25f;
    int repairMinCost            = 5;
    int repairWorkerWage         = 8;
    float repairTriggerThreshold = 75.0f;
};

struct SimulationConfig {
    float dayDuration                 = 360.0f;
    int daysPerSeason                 = 10;
    int maxNpcs                       = 40;
    float immigrantInterval           = 100.0f;
    float adventurerImmigrantInterval = 20.0f;
    float monsterSpawnInterval        = 34.0f;
    int wildMonsterCapBase            = 6;

    float cropGrowthBase              = 300.0f;
    float cropGrowthPlow              = 240.0f;

    float hungerDrainRate             = 0.278f;
    float winterHungerMult            = 1.5f;
    float autumnHungerMult            = 0.8f;

    float warmthDrainBase             = 0.12f;
    float warmthDrainSummer           = 0.04f;
    float warmthDrainWinter           = 0.42f;
    float insulationMult              = 0.70f;

    float familyWorkplaceBonus        = 1.25f;
    int farmHarvestPlant              = 80;
    float farmHarvestRevenue          = 200.0f;
    int woodcutterYield               = 25;
    int craftWoodCost                 = 10;
    int autoCraftWeaponCap            = 8;
    int farmlandMaxWorkers            = 2;
    int woodcutterMaxWorkers          = 2;
    int blacksmithMaxWorkers          = 1;

    float backyardProduceInterval     = 60.0f;
    int backyardPlantYield            = 12;
    int backyardMeatYield             = 10;
    float frostbiteWarmthThreshold    = 20.0f;
    float frostbiteSpeedMult          = 0.75f;
    float familyUpgradeReserveGold    = 100.0f;
    int autonomousWoodMinReserve      = 30;
    float autonomousMinMood           = 55.0f;
    float autonomousCheckInterval     = 20.0f;
    int rosterSpringFarm              = 3;
    int rosterSpringWood              = 2;
    int rosterSpringSmith             = 1;
    int rosterSummerFarm              = 2;
    int rosterSummerWood              = 2;
    int rosterSummerSmith             = 2;
    int rosterAutumnFarm              = 4;
    int rosterAutumnWood              = 2;
    int rosterAutumnSmith             = 1;
    int rosterWinterFarm              = 0;
    int rosterWinterWood              = 3;
    int rosterWinterSmith             = 2;

    // M6-1: Territory-Scaled Pop Caps, Compressed Lifecycle & Population Policies
    int maxNpcsLv1                    = 32;
    int maxNpcsLv2                    = 52;
    int maxNpcsLv3                    = 76;
    float childEndDay                 = 8.0f;
    float youthEndDay                 = 20.0f;
    float elderStartDay               = 80.0f;
    float naturalRetireDay            = 110.0f;
    int settlerCharterCost            = 120;
    int settlerCharterDays            = 3;
    int birthSubsidyCost              = 30;
    float baseBirthDailyRate          = 20.0f;

    // M6-2: Stress, Disease/Infirmary & Seasonal Festivals
    int festivalCostGold              = 100;
    int festivalCostFood              = 15;
    int festivalDurationDays          = 2;
    int infirmaryHealFee              = 10;
    int sanitationCostGold            = 50;
};

struct MonsterSpec {
    float hp     = 35.0f;
    float speed  = 0.75f;
    float damage = 6.0f;
    int bounty   = 50;
    float xp     = 35.0f;
};

struct WatchtowerSpec {
    float arrowDamage   = 15.0f;
    float arrowCooldown = 2.0f;
    float range         = 7.0f;
    float arrowSpeed    = 350.0f;
};

struct DungeonSpec {
    float tier1Hp          = 180.0f;
    float tier2Hp          = 260.0f;
    float tier3Hp          = 380.0f;
    int clearBountyPerTier = 250;
};

struct CampaignSpec {
    int stage1Grant = 500;
    int stage2Grant = 1000;
    int stage3Grant = 2000;
};

struct InvasionSpec {
    int intervalDays      = 10;
    int bountyBase        = 250;
    float raiderSpeedMult = 1.15f;
};

struct LordSpec {
    float maxHp          = 180.0f;
    float auraRadius     = 5.0f;
    float auraMoraleSave = 0.30f;
    float skillCooldown  = 60.0f;
    int woundedDays      = 5;
};

struct DurabilitySpec {
    float wearNormal    = 4.0f;
    float wearHeavy     = 12.0f;
    float wearRout      = 18.0f;
    float wornThreshold = 30.0f;
    float wornPenalty   = 0.80f;
    int slayerKills     = 15;
};

struct WardSpec {
    float thermalRadius        = 6.0f;
    float snareRadius          = 7.0f;
    float sanctifiedRadius     = 7.0f;
    float fuelPerCore          = 4.0f;
    float thermalFuelPerDay    = 1.0f;
    float snareFuelPerDay      = 1.0f;
    float sanctifiedFuelPerDay = 1.4f;
    float snareSpeedMult       = 0.70f;
    float sanctifiedDmgMult    = 1.25f;
    float thermalWarmthMult    = 0.50f;
};

struct CombatConfig {
    MonsterSpec slime       = { 35.0f, 0.75f, 6.0f, 6, 35.0f };
    MonsterSpec wolf        = { 60.0f, 1.70f, 15.0f, 14, 50.0f };
    MonsterSpec orc         = { 95.0f, 1.35f, 20.0f, 35, 70.0f };
    MonsterSpec demonKnight = { 160.0f, 1.25f, 28.0f, 100, 120.0f };
    WatchtowerSpec watchtower;
    DungeonSpec dungeons;
    CampaignSpec campaign;
    InvasionSpec invasion;
    LordSpec lord;
    DurabilitySpec durability;
    WardSpec ward;
};

struct GameConfig {
    BuildingConfig buildings;
    EconomyConfig economy;
    SimulationConfig sim;
    CombatConfig combat;
};

struct ModInfo {
    std::string id;
    std::string name;
    std::string author;
    std::string version;
    std::string rootDir;
    bool enabled = true;
    int jsonOverrides = 0;
    int assetOverrides = 0;
};

const GameConfig& GetConfig();
void ResetDefaultConfig();
bool LoadGameConfig(const std::string& dataDir = "data", std::string* outErr = nullptr);
bool LoadModsOverlay(const std::string& modsDir = "mods", std::string* outErr = nullptr);
bool LoadGameConfigWithMods(const std::string& dataDir = "data", const std::string& modsDir = "mods", std::string* outErr = nullptr);
const std::vector<ModInfo>& GetLoadedMods();
int GetActiveModCount();
std::string ResolveModdedAssetPath(const std::string& relPath);
const std::string& GetLoadedConfigDir();

#endif // CONFIG_H
