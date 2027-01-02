#ifndef TYPES_H
#define TYPES_H

#include "raylib.h"
#include "constants.h"
#include <cstdint>
#include <string>
#include <vector>

enum BuildingType {
    NONE = 0,
    PEASANT_HUT,
    WATCHTOWER,
    BLACKSMITH,
    ROAD,
    FARMLAND,
    TOWN_HALL,
    TOWN_SQUARE,
    FOREST,
    ADVENTURER_LODGING,
    TAVERN,
    FENCE,       // Town perimeter wall -- impassable to monsters
    WOODCUTTER,  // Firewood logging camp
    WARD_PYLON,  // M4-3: Arcane Ward Pylon (Thermal / Snare / Sanctified)
    MEMORIAL,    // M4-3: Fallen Heroes Memorial Monument
    INFIRMARY    // M6-2: Village Infirmary (Disease Treatment & Quarantine)
};

enum WardMode {
    WARD_THERMAL = 0,    // Frost shield: -50% winter warmth drain, prevents frostbite
    WARD_SNARE,          // Slow field: -30% enemy movement speed
    WARD_SANCTIFIED      // Holy ward: +25% damage taken by enemies
};

enum Season {
    SPRING = 0,
    SUMMER,
    AUTUMN,
    WINTER
};

// M1 Deepening: Daily Seasonal & Biome Weather System
enum WeatherType {
    WEATHER_CLEAR = 0,
    WEATHER_RAIN,        // Spring/Autumn: +35% crop growth, -12% off-road move speed
    WEATHER_DROUGHT,     // Summer: -30% crop growth
    WEATHER_BLIZZARD,    // Winter/Tundra: 1.45x warmth drain, -1.5t tower range
    WEATHER_EMBER_STORM, // Ashlands: scorch hazard outside town
    WEATHER_MIASMA       // Marsh: toxic spore slow outside town
};

// Macroeconomic Imperial Market Regime (cycles seasonally & drives trade/roster strategy)
enum MarketRegime {
    MARKET_NORMAL = 0,      // Balanced Imperial trade
    MARKET_WAR_BOOM,        // Iron Weapons +40%, Wood +20% export prices
    MARKET_FAMINE_DEMAND,   // Food export +45%, import +35%
    MARKET_TIMBER_SHORTAGE, // Firewood/Timber export +45%, import +30%
    MARKET_GUILD_FESTIVAL,  // Tavern/Inn revenue +35%, faster adventurer arrivals
    MARKET_TRADE_SLUMP,     // Exports -25%, daily liquidity cap -150g
    MARKET_REGIME_COUNT
};

// M4-1 Deepening: Family Heritage Professions
enum FamilyTrait {
    TRAIT_NONE = 0,
    TRAIT_AGRARIAN, // +15% Farmland speed/yield
    TRAIT_FORESTER, // +15% Woodcutter speed
    TRAIT_ARTISAN,  // +15% Blacksmith speed
    TRAIT_MASON     // -20% House upgrade wood cost
};

enum BackyardType {
    BACKYARD_NONE = 0,
    BACKYARD_VEGETABLE,
    BACKYARD_COOP,
    BACKYARD_HEARTH
};

// Building Data Structure
struct Building {
    BuildingType type = NONE;
    Color color = BLANK;
    float spawnTime = 0.0f;
    float height = 0.0f;

    // Farmland specific fields
    int farmState = 0;      // 0: Sowing, 1: Growing, 2: Harvesting
    float farmProgress = 0.0f; // Work accumulated (0~50) or growth time accumulated (0~300)

    // Manor-style family housing & workplace assignment fields
    int level = 1;              // 1..3 for PEASANT_HUT (1..3 families / 3..9 capacity)
    int assignedFamilyId = 0;   // 0 = auto/unassigned; >0 = prioritized family
    float workProgress = 0.0f;  // Woodcutter / Blacksmith progress (0~50)
    int craftQueueIron = 0;     // Blacksmith Iron Weapon queue
    int craftQueueRunic = 0;    // Blacksmith Runic Blade queue
    bool autoCraftIron = true;  // Blacksmith automatic iron weapon production

    // M2: Burgage backyard plot & armor crafting queues
    BackyardType backyard = BACKYARD_NONE;
    float backyardTimer = 0.0f;
    int craftQueueIronArmor = 0;
    int craftQueueRunicArmor = 0;
    int maxWorkers = -1;        // -1 = use JSON config default, 0 = paused, 1..6 = player override
    bool autoUpgradeAllowed = true; // M4: permit resident families to self-fund house/backyard upgrades
    bool rosterPinned = false;      // M4: keep manual maxWorkers when applying Seasonal Roster presets

    // M4-3: Ward Pylon & Ruins Restoration fields
    WardMode wardMode = WARD_THERMAL;
    float wardFuel = 0.0f;          // 1 Dark Core = 4.0 fuel units
    bool wardEnabled = true;        // Standby toggle to conserve Dark Cores
    bool isRuined = false;          // T-40: Hometown ruin awaiting 50%-cost restoration

    // M3 Deepening: Structural HP (for real fence breaching & siege) & Watchtower Priority
    float hp = 120.0f;
    float maxHp = 120.0f;
    int wtPriority = 0;             // 0=Nearest, 1=Raider/Boss, 2=Low HP
};

// M6-1: Compressed Gameplay-Paced Age Stages (externalized in data/simulation.json)
enum AgeStage {
    AGE_CHILD = 0, // 0..8d: non-working, 0.5x food, non-conscriptable, +5 family mood aura
    AGE_YOUTH,     // 8..20d: 0.85x labor, 1.5x parent workplace mastery, tavern adventurer aspirant
    AGE_ADULT,     // 20..80d: 1.0x..1.25x labor, levy/guard/marriage/birth
    AGE_ELDER      // 80d+: 0.7x manual / 1.2x craft, 2x mentor mastery, 110d+ peaceful retirement
};

// M6-2: 12 Personal Citizen Traits (T-10)
enum PersonalTrait {
    PTRAIT_NONE = 0,
    PTRAIT_DILIGENT,     // +15% work speed, +10% stress gain
    PTRAIT_LAZY,         // -15% work speed, +25% stress recovery
    PTRAIT_FRUGAL,       // -15% food/warmth drain, +4 target mood
    PTRAIT_GLUTTON,      // +25% food drain, +15 max HP, -10% chill
    PTRAIT_STURDY,       // -50% illness/frostbite chance, +15 max HP
    PTRAIT_FRAIL,        // +40% illness chance, +25% craft mastery
    PTRAIT_OPTIMIST,     // +12 target mood, -25% stress gain
    PTRAIT_MELANCHOLIC,  // -8 target mood, +25% stress gain, 2x festival relief
    PTRAIT_BRAVE,        // -30% morale drain, +15% combat ATK
    PTRAIT_TIMID,        // +15% flee speed, +30% morale drain
    PTRAIT_SOCIABLE,     // +4 nearby mood aura, faster marriage
    PTRAIT_BOOKWORM,     // 1.5x mastery gain, +20% blacksmith/infirmary work
    PTRAIT_COUNT
};

// M6-2: Disease & Contagion Types (T-20)
enum IllnessType {
    ILLNESS_NONE = 0,
    ILLNESS_COLD,         // Winter Chill: -25% work, -15% move, mild contagion
    ILLNESS_FEVER,        // Marsh/Stress Fever: -35% work, -3 HP/d, higher contagion
    ILLNESS_WOUND_INFECT  // Post-combat Wound Infection: -30% work, -5 HP/d, non-contagious
};

// M6-2: 4 Seasonal Village Festivals (T-21)
enum FestivalType {
    FESTIVAL_NONE = 0,
    FESTIVAL_SPRING_SOWING,   // +40% crops, +35% birth speed
    FESTIVAL_SUMMER_TOURNEY,  // 2x hero arrival, +20 renown, +40% XP
    FESTIVAL_AUTUMN_HARVEST,  // +25% tax/trade, +20 attraction, -15 unrest
    FESTIVAL_WINTER_SOLSTICE  // -40% warmth drain, clears cold/frostbite, +20 morale
};

// M4: Shared Family Treasury (citizens pool wages/expenses at family level; adventurers keep personal wallets)
struct FamilyAccount {
    int familyId = 0;
    std::string surname;
    float gold = 0.0f;
    float debt = 0.0f;
    bool autoUpgradeAllowed = true;
    int autonomousUpgradesDone = 0;
    FamilyTrait trait = TRAIT_NONE;
    // M6-1: Transparent natural reproduction state
    float birthProgress = 0.0f; // 0..100%
    int birthsCount = 0;
};

struct SocialRelation {
    std::string targetName;
    int opinion; // -100 to +100
};

enum MonsterType { SLIME, WOLF, ORC, DEMON_KNIGHT };

enum ItemType {
    ITEM_SLIMEBALL,
    ITEM_BONE,
    ITEM_LEATHER,
    ITEM_MEAT,
    ITEM_PLANT,
    ITEM_FIREWOOD,
    ITEM_DARK_CORE
};

enum FormationType {
    FORM_LINE = 0,
    FORM_WEDGE,
    FORM_SQUARE,
    FORM_SKIRMISH,
    FORM_SHIELD_WALL
};

enum QuestType {
    QUEST_SLAY_MONSTERS = 0,
    QUEST_DUNGEON_CORE,
    QUEST_PERIMETER_SWEEP,
    QUEST_RARE_LOOT,
    QUEST_DEFEND_INVASION
};

// M4-2: Protagonist Lord Origin (T-37)
enum LordOrigin {
    LORD_KNIGHT = 0,  // Veteran Knight: Militia/Guard morale & defense
    LORD_SCHOLAR,     // Arcane Scholar: Research/Enchant discount & Runic speed
    LORD_CAPTAIN,     // Caravan Captain: Plaza trade margin & Merc discount
    LORD_SMITH        // Master Smith: Blacksmith speed, enhance bonus & slower wear
};

// M4-2: Recovered Named Equipment Heirloom (T-38)
struct HeirloomItem {
    int id = 0;
    std::string title;
    std::string originalOwner;
    int weaponTier = 1;    // 1=Iron, 2=Runic
    int enhanceLevel = 0;  // 0..5
    int enchantType = 0;   // 0..4
    int namedTrait = 1;    // 1=Bloodforged(1.8x), 2=Abyss(2.5x), 3=Bastion(2.2x), 4=Masterwork(3.0x)
    int kills = 0;
};

// M4-3: Settlement Chronicle & Citizen-Adventurer Emergent Drama (T-41)
struct ChronicleEntry {
    int id = 0;
    int year = 1;
    int season = 0;
    int day = 1;
    int category = 0; // 0=Milestone, 1=Combat, 2=Legend, 3=Tragedy, 4=Drama
    std::string text;
    int focusX = -1;
    int focusY = -1;
};

enum DramaType {
    DRAMA_NONE = 0,
    DRAMA_TAVERN_RECRUIT,
    DRAMA_PILGRIM_BOOM,
    DRAMA_TAVERN_BRAWL,
    DRAMA_HERO_SETTLEMENT,
    DRAMA_FORGE_COMMISSION,  // M4-3 Deep: Renowned champion commissions Runic craft
    DRAMA_SMUGGLER_RING,     // M4-3 Deep: Black-market Dark Core deal vs Crown rep
    DRAMA_GRAIN_HOARDING,    // M4-3 Deep: Wealthy family hoards food vs Poor Relief
    DRAMA_HERO_DUEL          // M4-3 Deep: Rival heroes duel -> sponsor vs mediate
};

// M4-3 Deep: Fallen Heroes Honor Roll Record
struct FallenHeroRecord {
    std::string name;
    std::string roleLabel;
    std::string namedWeapon;
    int level = 1;
    int kills = 0;
    int year = 1;
    int season = 0;
    int day = 1;
};

// M4-4 Deep: Physical On-Map Supply Caravan Entity
struct SupplyCaravan {
    bool active = false;
    Vector2 gridPos = { 20.0f, 38.0f };
    float hp = 140.0f;
    float maxHp = 140.0f;
    int food = 0;
    int wood = 0;
    int weapons = 0;
    int gold = 0;
    bool escorted = true;
    bool ambushed = false;
};

struct DramaEvent {
    DramaType type = DRAMA_NONE;
    int targetNpcId = -1;
    bool active = false;
    std::string title;
    std::string desc;
    std::string optALabel;
    std::string optBLabel;
};

// M4-4: 5 Frontier Biomes (T-26)
enum BiomeType {
    BIOME_PLAINS = 0,    // Sector 1: Balanced Heartland Plains
    BIOME_HIGHLANDS,     // Sector 2: Iron Highlands (Smith +30%, Farm -40%)
    BIOME_MARSH,         // Sector 3: Blighted Marsh (Slime/Leather 2x, Farm -15%)
    BIOME_TUNDRA,        // Sector 4: Frozen Tundra (Warmth 1.6x, Farm 0.25x, Bounty +40%)
    BIOME_ASHLANDS       // Sector 5+: Demon Ashlands (Dark Core 2x, No regen, Invasion 0.75x)
};

// M4-4: Multi-Holding Persistent Supply Logistics (T-18)
enum SupplyFocus {
    SUPPLY_FOOD = 0,
    SUPPLY_WOOD,
    SUPPLY_ARMS,
    SUPPLY_GOLD
};

struct SectorHolding {
    int sector = 1;
    BiomeType biome = BIOME_PLAINS;
    int population = 5;
    int farms = 0;
    int woodcutters = 0;
    int blacksmiths = 0;
    int dailyFood = 0;
    int dailyWood = 0;
    int dailyGold = 0;
    int dailyWeapons = 0;
    int storedFood = 0;
    int storedWood = 0;
    int storedWeapons = 0;
    int storedGold = 0;
};

// M4-4: 4 Imperial Factions & 6 Active Settlement Edicts (T-27)
enum FactionId {
    FACTION_CROWN = 0,
    FACTION_MERCHANTS,
    FACTION_ADVENTURERS,
    FACTION_CLERGY,
    FACTION_COUNT
};

enum EdictType {
    EDICT_WAR_CONSCRIPTION = 0,
    EDICT_FREE_PORT,
    EDICT_ARCANE_MINING,
    EDICT_POOR_RELIEF,
    EDICT_GUILD_CHARTER,
    EDICT_MARTIAL_LAW,
    EDICT_COUNT
};

// M4-5: Custom Ruleset, Map Seed Sharing & Theme Challenge Modes (T-43)
enum ChallengeMode {
    CHALLENGE_NONE = 0,
    CHALLENGE_ENDLESS_WINTER, // 80% winter, 60d survival + 2 T2+ dungeons
    CHALLENGE_GUILD_ONLY,     // Militia rally permanently disabled, clear Sector 1
    CHALLENGE_BLOOD_MOON,     // 5-day invasions, repel 4 waves + clear T3 Demon Outpost
    CHALLENGE_IRON_TREASURY,  // 100g start + 500g Imperial Loan + Ironman, repay in 40d
    CHALLENGE_COUNT
};

struct CustomRuleset {
    unsigned int mapSeed = 1042;
    int daysPerSeason = 10;        // 6, 10, 14, 20
    float winterSeverity = 1.0f;   // 0.7, 1.0, 1.5, 2.0
    float invasionIntensity = 1.0f;// 0.5, 1.0, 1.5, 2.0
    int startingWealthTier = 1;    // 0=Poor(400g), 1=Standard(1000g), 2=Rich(1800g)
    bool ironman = false;          // Disables manual load; auto-saves daily
    ChallengeMode challenge = CHALLENGE_NONE;
};

// M4-5: 4 Narrative Multi-Endings (T-28)
enum EndingType {
    ENDING_NONE = 0,
    ENDING_IMPERIAL_MARGRAVE, // Crown rep >= 75 + frontier conquest
    ENDING_GOLDEN_FREE_CITY,  // Merchant + Adventurer Guild dominance + treasury >= 3000g
    ENDING_IRON_CITADEL,      // 3+ invasions repelled + all dungeons cleared
    ENDING_ARCANE_HEGEMONY    // Arcane Mining / Ward mastery + independent hegemony
};

// M5-1: 4 Adventurer Classes & 4-Member Parties (T-12)
enum AdventurerClass {
    ADV_WARRIOR = 0, // Tank: High HP, -22% dmg taken, Shield Slam taunt
    ADV_ARCHER,      // Ranged physical DPS (4.5t arrows), kiting & Volley
    ADV_MAGE,        // Ranged arcane AoE DPS (4.0t), Arcane Nova & enchant discount
    ADV_CLERIC,      // Healer (4.5t ally heal + Sanctuary group heal) & smite
    ADV_CLASS_COUNT
};

// M5-1 Deepening: Lv5+ 2nd Promotion Archetypes (8 specializations)
enum AdventurerArchetype {
    ARCH_NONE = 0,
    ARCH_PALADIN,     // Warrior: +10% party defense aura
    ARCH_BERSERKER,   // Warrior: +35% ATK when HP < 60%
    ARCH_MARKSMAN,    // Archer: +1.5t range & 25% crit (1.8x)
    ARCH_SHADOW,      // Archer: +20% speed & 2x loot drop
    ARCH_ARCHMAGE,    // Mage: +35% Arcane Nova radius & dmg
    ARCH_RUNECASTER,  // Mage: +20% town Blacksmith runic craft speed
    ARCH_HIGH_PRIEST, // Cleric: +40% healing & morale boost
    ARCH_INQUISITOR,  // Cleric: +50% smite vs Orcs/Demons/Dungeons
    ARCH_COUNT
};

enum PartyMission {
    PARTY_IDLE = 0,
    PARTY_HUNT,
    PARTY_RAID_DUNGEON,
    PARTY_RECALL
};

struct AdventurerParty {
    int id = 0;
    std::string name;
    std::vector<int> memberIds; // Up to 4 adventurer NPC IDs (memberIds[0] = Leader)
    int questsCleared = 0;
    int dungeonsCleared = 0;
    bool hasGoldenSynergy = false; // Warrior + Cleric + DPS (3+ members) => +20% ATK, -15% DMG
    PartyMission mission = PARTY_IDLE;
    int targetDungeonId = -1;
    int focusMonsterId = -1;
};

struct Dungeon {
    int id = 0;
    std::string name;
    int tier = 1; // 1..3
    int x = 0;
    int y = 0;
    float health = 180.0f;
    float maxHealth = 180.0f;
    bool cleared = false;
    float spawnTimer = 0.0f;
    int phaseTriggered = 0; // M3 Deep: 0=none, 1=66% boss wave, 2=33% boss wave
    int modifier = 0;       // M3 Deep: 0=None, 1=Fortified, 2=Frenzied, 3=Miasma, 4=Vault
};

struct Quest {
    int id = 0;
    QuestType type = QUEST_SLAY_MONSTERS;
    std::string title;
    int rewardGold = 80;
    int targetCount = 2;
    int progress = 0;
    int assignedNpcId = -1; // -1 if open
    int targetDungeonId = -1;
    bool completed = false;
    bool active = true;
};

// NPC (Citizen / Guard / Militia / Adventurer) Data Structure
struct NPC {
    int id = 0;
    std::string name;
    std::string gender;
    std::string familyName;
    int familyId = 0;
    int homeX = -1;
    int homeY = -1;
    float ageDays = 24.0f;        // M6-1: Compressed age in game days
    AgeStage ageStage = AGE_ADULT;// M6-1: Child / Youth / Adult / Elder
    bool isArrivingImmigrant = false; // Ephemeral: walking in from South/East Gate road
    // M6-2: Personal Trait, Stress & Illness State (Save V20)
    PersonalTrait personalTrait = PTRAIT_NONE;
    float stress = 10.0f;         // 0..100 (>=70 overworked -20%, >=92 burnout risk)
    IllnessType illness = ILLNESS_NONE;
    int illnessDays = 0;          // Days sick so far (auto-recovers or cured at Infirmary)
    bool headingToInfirmary = false;
    int infirmaryTargetX = -1;
    int infirmaryTargetY = -1;
    float infirmaryTreatTimer = 0.0f;
    std::vector<SocialRelation> relations;
    float socialTimer = 5.0f;

    // Core Survival Stats (0 - 100)
    float health = 100.0f;
    float hunger = 100.0f;
    float mood = 90.0f;
    float sleep = 90.0f;
    float warmth = 90.0f;
    bool isSleeping = false;

    // Movement & pathfinding
    Vector2 gridPos = { 20.0f, 20.0f };
    int targetNodeIndex = 0;
    std::vector<Vector2> path;
    float moveSpeed = 1.3f;
    float walkTimer = 0.0f;
    float idleTimer = 1.0f;
    bool isIdle = true;

    // Agricultural & Workplace labor states
    bool isWorking = false;
    int workTargetX = -1;
    int workTargetY = -1;
    int workplaceTargetX = -1;
    int workplaceTargetY = -1;
    int workplaceType = 0; // 0=none, 1=farm, 2=woodcutter, 3=blacksmith

    // Food & Warmth states
    bool headingToEat = false;
    int eatTargetX = -1;
    int eatTargetY = -1;
    bool headingToWarm = false;
    int warmTargetX = -1;
    int warmTargetY = -1;

    // Capitalism Individual Economy
    float npcGold = 25.0f;

    // NPC pocket items
    struct Inventory {
        int meat = 0;      // Meat units
        int plant = 0;     // Plant units
        int slimeball = 0;
        int bone = 0;
        int leather = 0;
        int firewood = 0;
        int darkCore = 0;
    } inventory;

    // Equipment & Enhancement
    int weaponTier = 0;   // 0=Rusty/None, 1=Iron, 2=Runic
    int armorTier = 0;    // 0=Cloth/None, 1=Iron Armor, 2=Runic Armor
    int enhanceLevel = 0; // 0..5
    int enchantType = 0;  // 0=None, 1=Venom(Slime), 2=Beast(Leather), 3=Crushing(Bone), 4=Vampiric(Core)
    float weaponDurability = 100.0f; // M4-2: 0..100 (<30 worn -20%, 0 broken)
    float armorDurability = 100.0f;  // M4-2: 0..100 (<30 worn -20%, 0 broken)
    int weaponKills = 0;             // M4-2: kills made with current weapon
    int namedTrait = 0;              // M4-2: 0=None, 1=Bloodforged, 2=Abyss, 3=Bastion, 4=Masterwork
    std::string namedWeaponTitle;    // M4-2: engraved legend title
    bool hasFrostbite = false;
    int familyWorkDone = 0;
    int lastFoodType = 0;          // M1 Deep: 0=none, 1=Meat, 2=Plant
    float balancedDietTimer = 0.0f;// M1 Deep: >0 => +10% work speed & +8 targetMood
    float vengeanceTimer = 0.0f;   // M2 Deep: >0 => +25% ATK after bonded ally dies
    float tavernDwellTimer = 0.0f; // M2 Deep: >0 => socializing inside Tavern

    // Hunting & Foraging AI states
    bool isForaging = false;
    int forageTargetX = -1;
    int forageTargetY = -1;
    float forageTimer = 0.0f;

    // Cooperative plaza retail trade states
    bool headingToTrade = false;
    int tradeType = 0; // 0..9
    int tradeTargetX = -1;
    int tradeTargetY = -1;

    // Runaway safety escape states
    bool isRunningAway = false;
    float runawayTimer = 0.0f;

    // Dropped item pickup states
    bool headingToPickItem = false;
    int itemTargetX = -1;
    int itemTargetY = -1;
    int itemTargetType = 0;

    // Dedicated Guarding State
    bool isGuard = false;
    bool isGuarding = false;
    int guardTargetX = -1;
    int guardTargetY = -1;
    float guardWageTimer = 0.0f;

    // Military RTS & Levy Militia State
    bool isLord = false;   // M4-2: Protagonist Lord deployed to field
    bool isMilitia = false;
    bool isHiredMerc = false;
    float mercTimer = 0.0f;
    bool isSelected = false;
    bool hasManualOrder = false;
    Vector2 orderPos = { 20.0f, 20.0f };
    int orderTargetMonsterId = -1;
    int orderTargetDungeonId = -1;
    float morale = 100.0f;
    float stamina = 100.0f;
    bool isRouting = false;
    bool isRetreating = false;

    // Adventurer Role, Quests & Blacksmith Shopping
    bool isAdventurer = false;
    AdventurerClass advClass = ADV_WARRIOR;      // M5-1: Warrior / Archer / Mage / Cleric
    AdventurerArchetype archetype = ARCH_NONE;   // M5-1: Lv5+ 2nd promotion specialization
    int partyId = 0;                             // M5-1: 0 = solo, >0 = AdventurerParty::id
    float classSkillCooldown = 0.0f;             // M5-1: Active class skill cooldown timer
    int adventurerLevel = 1;
    float adventurerExp = 0.0f;
    int activeQuestId = -1;
    float questWorkTimer = 0.0f;
    bool headingToBlacksmith = false;
    int smithTargetX = -1;
    int smithTargetY = -1;
    bool headingToTavern = false;
    int tavernTargetX = -1;
    int tavernTargetY = -1;
    bool headingToLodging = false;
    int lodgingTargetX = -1;
    int lodgingTargetY = -1;
    float npcDebt = 0.0f; // Debt owed to the town (lodging fee arrears)

    // Ephemeral Runtime 4-Direction Animation, Combat Feel & Evil-Hunter-Style Emote State
    int facingDir = 0;          // 0=SE(front-right), 1=SW(front-left), 2=NE(back-right), 3=NW(back-left)
    float attackAnimTimer = 0.0f;
    int attackAnimKind = 0;     // 0=Melee, 1=Bow, 2=Magic/Heal, 3=Work Chop/Smith, 4=Cheer/Drink
    float hitFlashTimer = 0.0f;
    float knockbackX = 0.0f;
    float knockbackY = 0.0f;
    float emoteTimer = 0.0f;
    int emoteKind = 0;          // 1=Ale, 2=Sleep, 3=Hungry, 4=Cold, 5=Gold, 6=Battle, 7=LevelUp, 8=Work, 9=Heal
    float dustTimer = 0.0f;
};

// Hostile Monster Structure
struct Monster {
    int id = 0;
    MonsterType type = SLIME;
    Vector2 gridPos = { 0.0f, 0.0f };
    float health = 35.0f;
    float maxHealth = 35.0f;
    float moveSpeed = 0.75f;
    float attackTimer = 0.0f;
    bool hasTarget = false;
    int targetNpcId = -1;
    int sourceDungeonId = -1;
    float roamTimer = 0.0f;
    Vector2 roamTarget = { 0.0f, 0.0f };
    float walkTimer = 0.0f;
    bool isInvasionRaider = false;
    float abilityTimer = 0.0f; // M3 Deep: Demon Knight Dread Cleave / active cooldown
    float poisonTimer = 0.0f;  // M2 Deep: Venom enchant DoT timer
    int lastPoisonerNpcId = -1; // Runtime credit for lethal Venom DoT ticks
    bool isBoss = false;       // M3 Deep: Dungeon Warden Boss
    int hitCounter = 0;        // M3 Deep: Orc 3rd-hit Cleave tracker

    // Ephemeral Runtime 4-Direction Facing & Combat Impact State
    int facingDir = 1;         // 0=SE, 1=SW, 2=NE, 3=NW
    float attackAnimTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    float knockbackX = 0.0f;
    float knockbackY = 0.0f;
};

// Archery Arrow & Arcane Bolt projectile structure
struct Arrow {
    Vector2 currentPos = { 0.0f, 0.0f };
    Vector2 targetWorldPos = { 0.0f, 0.0f };
    float speed = 350.0f;
    float damage = 15.0f;
    bool active = true;
    bool isMagic = false;
    Color tint = COLOR_GOLD;
};

// Dropped Item structure
struct DroppedItem {
    ItemType type = ITEM_SLIMEBALL;
    Vector2 gridPos = { 0.0f, 0.0f };
    int count = 1;
    bool active = true;
};

// Snowflake particle structure
struct Snowflake {
    Vector2 screenPos = { 0.0f, 0.0f };
    float speed = 50.0f;
    float size = 3.0f;
    float drift = 0.0f;
};

// Floating text animations
struct FloatingText {
    std::string text;
    Vector2 worldPos = { 0.0f, 0.0f };
    float timer = 1.5f;
    Color color = WHITE;
};

// M5-1/M5-2: World Combat & Active Skill VFX Rings
struct WorldEffect {
    Vector2 gridPos = { 20.0f, 20.0f };
    float timer = 0.0f;
    float duration = 0.65f;
    float maxRadius = 2.0f;
    Color color = COLOR_GOLD;
    int style = 0; // 0=spell ring, 1=shield slam double-ring, 2=sanctuary heal aura
};

// Ephemeral Ambient & Combat Pixel Particles (Smoke, Forge Sparks, Dust, Woodchips, Crit Sparks)
struct WorldParticle {
    Vector2 worldPos = { 0.0f, 0.0f };
    Vector2 vel = { 0.0f, 0.0f };
    float timer = 0.0f;
    float maxTimer = 0.8f;
    float size = 3.0f;
    Color color = WHITE;
    int kind = 0; // 0=soft smoke/dust circle, 1=crisp pixel spark square, 2=gold star/levelup, 3=impact droplet
};

// Ephemeral Melee Slash & Arcane Cleave Arcs
struct SlashVfx {
    Vector2 worldPos = { 0.0f, 0.0f };
    float angleDeg = 0.0f;
    float timer = 0.0f;
    float duration = 0.24f;
    float radius = 20.0f;
    Color color = WHITE;
    bool flipX = false;
};

// Watchtower shooting cooldowns
struct WatchtowerCooldown {
    int x = 0;
    int y = 0;
    float timer = 0.0f;
};

struct EconomyStats {
    int dailyTax = 0;
    int dailyServiceIncome = 0;
    int dailyWagesPaid = 0;
    int dailyQuestSpent = 0;
    int dailyMarketNet = 0;
    int dailyUpkeep = 0;
    int lastDayTax = 0;
    int lastDayService = 0;
    int lastDayWages = 0;
    int lastDayQuest = 0;
    int lastDayMarketNet = 0;
    int lastDayUpkeep = 0;
    int lastDayNet = 0;
    int unpaidWageEvents = 0;
};

// M5-2: Rolling 30-day Economy Time-Series Snapshot (T-32)
struct DailySnapshot {
    int day = 1;
    int gold = 1000;
    int food = 150;
    int firewood = 60;
    int population = 5;
    int netIncome = 0;
    int taxIncome = 0;
    int serviceIncome = 0;
    int wagesExpense = 0;
    int questExpense = 0;
    int marketNet = 0;
    int upkeepExpense = 0;
};

struct GameState {
    Building grid[GRID_SIZE][GRID_SIZE];
    std::vector<NPC> npcs;
    std::vector<Monster> monsters;
    std::vector<Dungeon> dungeons;
    std::vector<Quest> quests;
    std::vector<Arrow> arrows;
    std::vector<DroppedItem> droppedItems;
    std::vector<FloatingText> floatTexts;
    std::vector<WorldEffect> worldEffects;
    std::vector<WorldParticle> particles;
    std::vector<SlashVfx> slashes;
    std::vector<WatchtowerCooldown> wtCooldowns;
    std::vector<FamilyAccount> families;

    int gold = 1000;
    int townMeat = 80;
    int townPlant = 70;
    int townFirewood = 60;
    int townSlimeball = 0;
    int townBone = 0;
    int townLeather = 0;
    int townDarkCore = 0;
    int townWeapons = 2;
    int townRareWeapons = 0;
    int townIronArmor = 0;
    int townRunicArmor = 0;
    int taxPolicy = 1; // 0=Low(50%), 1=Normal(100%), 2=High(150%) — synced tier bucket
    int taxRatePct = -1; // Continuous slider 0..200% (-1 = derive from legacy taxPolicy)
    int wagePolicy = 1; // 0=Austerity(80%), 1=Standard(100%), 2=Stimulus(125%)
    int pricePolicy = 1; // 0=Subsidized(80%), 1=Market(100%), 2=Profiteer(125%)
    MarketRegime marketRegime = MARKET_NORMAL; // Seasonal Imperial Market Regime
    int prosperityScore = 40; // 0..100 Settlement Prosperity index
    bool autoTradeEnabled = true; // Auto-export surplus & import emergency food/wood daily
    int dailyTradeGoldUsed = 0;   // Imperial Exchange daily merchant liquidity spent
    bool caravanDeliveredThisCycle = false; // Prevents Day-3 duplicate caravan spawn/escort fee
    int questBountyLevel = 0; // 0=100%, 1=130%, 2=160%
    bool globalAutoHouseUpgrade = true;
    bool autoSeasonalRoster = false;
    int activeRosterPreset = -1; // -1=manual, 0=Spring, 1=Summer, 2=Autumn, 3=Winter
    int autonomousUpgradesCount = 0;
    int autonomousBackyardsCount = 0;
    float dailyFarmlandRevenue = 0.0f;

    // Plaza market orders
    int marketBuyMeatLimit = 5;
    int marketSellMeatLimit = 5;
    int marketBuyPlantLimit = 5;
    int marketSellPlantLimit = 5;
    int marketBuySlimeballLimit = 0;
    int marketBuyBoneLimit = 0;
    int marketBuyLeatherLimit = 0;
    int marketBuyFirewoodLimit = 5;
    int marketSellFirewoodLimit = 10;
    int marketBuyDarkCoreLimit = 5;

    // World clock, seasons & M1 weather / unrest
    float dayTimer = 135.0f; // Starts at 09:00
    int currentDay = 1;
    Season currentSeason = SPRING;
    WeatherType currentWeather = WEATHER_CLEAR;
    float settlementUnrest = 0.0f; // 0..100 (>=40 slowdown, >=75 tax strike)
    int veteranDrillmasters = 0;   // Permanent +10% garrison ATK from retired heroes (cap 3)

    // Territory & Empire Frontier Campaign
    int territoryLevel = 1;
    int campaignStage = 1;  // 1..3, 4=Sector Cleared!
    int frontierSector = 1; // 1+

    // Town Hall Research
    bool researchSowing = false;
    bool researchTax = false;
    bool researchPlow = false;
    bool researchInsulation = false;

    // Military formation & M3 Demon Army Invasion state
    FormationType formation = FORM_LINE;
    int invasionWave = 0;
    bool invasionActive = false;
    int invasionDaysCounter = 0;
    int invasionsRepelled = 0;
    int invasionTelegraphDays = 0; // 1 = Demon Vanguard arriving tomorrow!
    int invasionGateDir = 1;       // 0=N, 1=E, 2=S, 3=W
    int invasionSubWave = 0;       // 1 = 2nd staggered heavy wave pending
    float invasionSubWaveTimer = 0.0f;

    // M4-2: Protagonist Lord Origin & Persistent Field Command Loadout (T-37)
    LordOrigin lordOrigin = LORD_KNIGHT;
    bool lordDeployed = false;
    int lordWoundedDays = 0;         // >0 => incapacitated at Town Hall, origin passive suspended
    bool lordTriagedThisWound = false; // Prevents infinite free Cleric Triage spam per wound
    float lordSkillCooldown = 0.0f;  // 0..60s
    float lordSkillBuffTimer = 0.0f; // Active command buff remaining seconds
    int lordActiveBuffOrigin = -1;   // Active buff origin (0..3) or -1
    float lordSavedHp = 180.0f;
    float lordSavedWeaponDur = 100.0f;
    float lordSavedArmorDur = 100.0f;
    int lordWeaponTier = 1;
    int lordArmorTier = 1;
    int lordEnhanceLevel = 0;
    int lordEnchantType = 0;
    int lordNamedTrait = 0;
    std::string lordNamedTitle;
    int lordWeaponKills = 0;
    int bountyMarkedMonsterId = -1;  // Captain skill marked priority target

    // M4-2: Equipment Durability Repair & Named Heirloom Vault (T-38)
    std::vector<HeirloomItem> heirlooms;
    int nextHeirloomId = 1;
    int totalRepairsDone = 0;
    int totalHeirloomsAuctioned = 0;

    // M4-3: Ruins Onboarding (T-40), Chronicle & Memorial/Drama (T-41)
    int onboardingStage = 0;         // 0=off/done, 1..4=active ruins restoration stages
    int currentYear = 1;
    std::vector<ChronicleEntry> chronicle;
    int nextChronicleId = 1;
    int fallenHeroesCount = 0;
    std::vector<FallenHeroRecord> fallenHeroes; // M4-3 Deep: Memorial Honor Roll
    int dramaCooldownDays = 0;                  // M4-3 Deep: Prevents daily drama spam
    bool bereavementPension = false; // 5g/day pension -> civilian mood & defender morale bonus
    int pilgrimBoomDays = 0;         // +50% inn/tavern service revenue boom
    int totalMonstersKilled = 0;
    bool winterSurvivedRecorded = false;
    DramaType lastDramaType = DRAMA_NONE; // Prevents repeating the same Drama event forever
    DramaEvent activeDrama;

    // M4-4: Frontier Biomes (T-26), Multi-Holding Supply (T-18), 4 Factions & 6 Edicts (T-27)
    BiomeType currentBiome = BIOME_PLAINS;
    std::vector<SectorHolding> holdings;
    SupplyFocus supplyFocus = SUPPLY_FOOD;
    bool caravanEscort = true;
    int caravanDayCounter = 0;
    int totalCaravansArrived = 0;
    int totalCaravansRaided = 0;
    SupplyCaravan activeCaravan; // M4-4 Deep: Visible on-map supply cart & ambush defense
    int factionRep[FACTION_COUNT] = { 50, 50, 50, 50 };
    bool activeEdicts[EDICT_COUNT] = { false, false, false, false, false, false };

    // M4-5: Custom Ruleset, Seed, Challenges (T-43) & Multi-Endings (T-28)
    CustomRuleset ruleset;
    int totalDaysElapsed = 1;
    int imperialLoanDebt = 0;
    int dungeonsClearedTotal = 0;
    bool challengeCompleted = false;
    bool challengeFailed = false;
    EndingType achievedEnding = ENDING_NONE;
    EndingType activeLegacyPerk = ENDING_NONE; // M4-5 Deep: Sandbox perk granted on ending claim
    bool endingDismissed = false;

    // M5-1: Adventurer Parties & Guild Rank (F -> S) (T-12)
    std::vector<AdventurerParty> parties;
    int nextPartyId = 1;
    int guildReputation = 0; // F(0), E(30), D(75), C(140), B(230), A(350), S(500)

    // M5-2: Rolling 30-day Economy Time-Series History (T-32)
    std::vector<DailySnapshot> econHistory;

    // M5-4: 3-Stage Frontier Fog of War (T-30: 0=Unexplored, 1=Explored Shroud, 2=Visible)
    uint8_t fogGrid[GRID_SIZE][GRID_SIZE]{};
    bool fogEnabled = true;

    // M6-1: Transparent Immigration, Emigration & Family Reproduction (Save V19)
    float immigrantProgress = 0.0f;           // 0..100%
    float adventurerImmigrantProgress = 0.0f; // 0..100%
    int settlerCharterDays = 0;               // >0 => +30 attraction & 2x immigration speed
    bool birthSubsidyEnabled = false;         // 30g per birth to family & +30% birth speed
    int emigrationWarningDays = 0;            // 2 = urgent warning, 3 = departure
    int recentCitizenDeathDays = 0;           // >0 => -20 attraction tragedy penalty
    int totalBirths = 0;
    int totalImmigrants = 0;
    int totalEmigrants = 0;
    int totalMarriages = 0;

    // M6-2: Seasonal Festivals, Village Sanitation & Infirmary Stats (Save V20)
    FestivalType activeFestival = FESTIVAL_NONE;
    int festivalDaysLeft = 0;
    int festivalCooldownDays = 0;
    int totalFestivalsHeld = 0;
    int totalPatientsCured = 0;
    int sanitationDays = 0;       // >0 => emergency hygiene quarantine (-80% contagion)

    // Stable ID counters
    int nextNpcId = 1;
    int nextMonsterId = 1;
    int nextQuestId = 1;

    EconomyStats econ;

    // Notifications
    std::string bannerMsg;
    float bannerTimer = 0.0f;
    Color bannerColor = COLOR_GOLD;
    std::string lastDeceasedName;
    float deceasedNotifyTimer = 0.0f;
    int lastCollectedTax = 0;
    float taxNotifyTimer = 0.0f;
};

#endif // TYPES_H
