#ifndef CORE_BRIDGE_CORE_API_H
#define CORE_BRIDGE_CORE_API_H

#include <stdint.h>

#ifdef _WIN32
  #ifdef MEDIEVAL_CORE_EXPORTS
    #define CORE_API __declspec(dllexport)
  #else
    #define CORE_API __declspec(dllimport)
  #endif
#else
  #define CORE_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define MEDIEVAL_CORE_ABI_VERSION 4
#define CORE_GRID_SIZE 40

typedef struct CoreHudSnap {
    int32_t gold;
    int32_t townMeat;
    int32_t townPlant;
    int32_t townFirewood;
    int32_t townWeapons;
    int32_t townRareWeapons;
    int32_t townIronArmor;
    int32_t townRunicArmor;
    int32_t townDarkCore;

    int32_t currentYear;
    int32_t currentSeason;
    int32_t currentDay;
    int32_t totalDaysElapsed;
    int32_t currentWeather;
    float dayTimer;
    float dayDuration;

    int32_t territoryLevel;
    int32_t campaignStage;
    int32_t frontierSector;
    int32_t currentBiome;

    int32_t citizenCount;
    int32_t citizenCap;
    int32_t housingCap;
    int32_t adventurerCount;
    int32_t adventurerCap;
    int32_t guardCount;
    int32_t militiaCount;
    int32_t monsterCount;
    int32_t activeDungeonCount;
    int32_t sickCount;
    int32_t familyCount;

    int32_t prosperityScore;
    float settlementUnrest;
    int32_t taxRatePct;
    int32_t lastDayNet;
    int32_t projectedDailyTax;
    int32_t marketRegime;

    int32_t attractionTotal;
    float immigrantProgress;
    float adventurerImmigrantProgress;
    int32_t settlerCharterDays;
    int32_t birthSubsidyEnabled;
    int32_t emigrationWarningDays;

    int32_t activeFestival;
    int32_t festivalDaysLeft;
    int32_t sanitationDays;
    int32_t hasInfirmary;

    int32_t invasionActive;
    int32_t invasionWave;
    int32_t invasionTelegraphDays;
    int32_t fogEnabled;
    int32_t fogExploredPct;
    int32_t guildRankIndex;
    int32_t guildReputation;
    int32_t lordOrigin;
    int32_t lordDeployed;
    int32_t lordWoundedDays;
    float lordSkillCooldown;
    float lordSkillBuffTimer;
    int32_t formation;
    int32_t selectedTroopCount;
    int32_t caravanActive;
    float caravanX;
    float caravanY;
    int32_t colorblindMode;
    int32_t language;
    float combatAudioIntensity;
    float bannerTimer;
    uint8_t bannerR;
    uint8_t bannerG;
    uint8_t bannerB;
    uint8_t _pad0;
} CoreHudSnap;

typedef struct CoreTileSnap {
    int32_t buildingType;
    int32_t level;
    int32_t backyard;
    int32_t farmState;
    float farmProgress;
    float hp;
    float maxHp;
    float height;
    int32_t assignedFamilyId;
    int32_t maxWorkers;
    int32_t wardMode;
    uint8_t wardEnabled;
    uint8_t isRuined;
    uint8_t fogState;       // 0=Unexplored, 1=Shroud, 2=Visible
    uint8_t inTerritory;    // 1 if inside safe territory
    uint8_t floorR;
    uint8_t floorG;
    uint8_t floorB;
    uint8_t bldR;
    uint8_t bldG;
    uint8_t bldB;
    uint8_t _pad0;
    uint8_t _pad1;
} CoreTileSnap;

typedef struct CoreNpcSnap {
    int32_t id;
    int32_t familyId;
    float gridX;
    float gridY;
    float health;
    float maxHealth;
    float hunger;
    float mood;
    float warmth;
    float stress;
    float morale;
    float stamina;
    float orderX;
    float orderY;
    float walkTimer;
    float attackAnimTimer;
    float hitFlashTimer;
    float emoteTimer;
    int32_t facingDir;
    int32_t ageStage;
    int32_t personalTrait;
    int32_t illness;
    int32_t advClass;
    int32_t archetype;
    int32_t adventurerLevel;
    int32_t weaponTier;
    int32_t armorTier;
    int32_t enhanceLevel;
    int32_t namedTrait;
    int32_t workplaceType;
    int32_t attackAnimKind;
    int32_t emoteKind;
    uint8_t isAdventurer;
    uint8_t isGuard;
    uint8_t isMilitia;
    uint8_t isHiredMerc;
    uint8_t isLord;
    uint8_t isSelected;
    uint8_t isSleeping;
    uint8_t isWorking;
    uint8_t isRouting;
    uint8_t isArrivingImmigrant;
    uint8_t isFemale;
    uint8_t isMoving;
    uint8_t hasManualOrder;
    uint8_t _pad0;
    uint8_t _pad1;
    uint8_t _pad2;
} CoreNpcSnap;

typedef struct CoreMonsterSnap {
    int32_t id;
    int32_t type;
    float gridX;
    float gridY;
    float health;
    float maxHealth;
    float walkTimer;
    float attackAnimTimer;
    float hitFlashTimer;
    int32_t facingDir;
    uint8_t isBoss;
    uint8_t isInvasionRaider;
    uint8_t _pad0;
    uint8_t _pad1;
} CoreMonsterSnap;

typedef struct CoreDungeonSnap {
    int32_t id;
    int32_t tier;
    int32_t x;
    int32_t y;
    float health;
    float maxHealth;
    int32_t modifier;
    uint8_t cleared;
    uint8_t _pad0;
    uint8_t _pad1;
    uint8_t _pad2;
} CoreDungeonSnap;

typedef struct CoreArrowSnap {
    float worldX;
    float worldY;
    float targetX;
    float targetY;
    uint8_t isMagic;
    uint8_t r;
    uint8_t g;
    uint8_t b;
} CoreArrowSnap;

typedef struct CoreDroppedItemSnap {
    int32_t type;
    int32_t count;
    float gridX;
    float gridY;
} CoreDroppedItemSnap;

typedef struct CoreWorldEffectSnap {
    float gridX;
    float gridY;
    float timer;
    float duration;
    float maxRadius;
    int32_t style;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t _pad0;
} CoreWorldEffectSnap;

typedef struct CoreParticleSnap {
    float worldX;
    float worldY;
    float timer;
    float maxTimer;
    float size;
    int32_t kind;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t _pad0;
} CoreParticleSnap;

typedef struct CoreSlashSnap {
    float worldX;
    float worldY;
    float angleDeg;
    float timer;
    float duration;
    float radius;
    uint8_t flipX;
    uint8_t r;
    uint8_t g;
    uint8_t b;
} CoreSlashSnap;

typedef struct CoreFloatTextSnap {
    float worldX;
    float worldY;
    float timer;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t _pad0;
    char text[64];
} CoreFloatTextSnap;

typedef struct CoreColorRgba {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} CoreColorRgba;

typedef struct CorePickResult {
    int32_t kind;   // 0=None, 1=NPC, 2=Monster, 3=Dungeon, 4=Tile
    int32_t idOrX;
    int32_t tileY;
    int32_t _pad0;
} CorePickResult;

typedef struct CoreAudioEvent {
    int32_t sfxId;
    int32_t isWorld;
    float gridX;
    float gridY;
    float volume;
} CoreAudioEvent;

typedef enum CorePolicyCode {
    CORE_POLICY_SETTLER_CHARTER = 1,
    CORE_POLICY_TOGGLE_BIRTH_SUBSIDY = 2,
    CORE_POLICY_EMERGENCY_SANITATION = 3,
    CORE_POLICY_HOST_FESTIVAL = 4,
    CORE_POLICY_EXPAND_TERRITORY = 5,
    CORE_POLICY_TOGGLE_FOG = 6
} CorePolicyCode;

CORE_API int32_t Core_GetAbiVersion(void);
CORE_API void*   Core_Create(const char* workDirUtf8);
CORE_API void    Core_Destroy(void* ctx);

CORE_API int32_t Core_NewGame(void* ctx, int32_t lordOrigin, int32_t enableRuins, int32_t challenge, uint32_t seed);
CORE_API int32_t Core_ReloadConfigs(void* ctx);
CORE_API void    Core_Step(void* ctx, float dt, float timeScale, int32_t paused);

CORE_API void    Core_SetLanguage(void* ctx, int32_t lang);
CORE_API int32_t Core_GetLanguage(void* ctx);
CORE_API void    Core_SetColorblindMode(void* ctx, int32_t enabled);

CORE_API int32_t Core_GetHudSnap(void* ctx, CoreHudSnap* outSnap);
CORE_API int32_t Core_GetBannerText(void* ctx, char* outBuf, int32_t bufSize);
CORE_API int32_t Core_GetGridTiles(void* ctx, CoreTileSnap* outTiles, int32_t maxCount);
CORE_API int32_t Core_GetHeatmapOverlay(void* ctx, int32_t lens, CoreColorRgba* outColors, int32_t maxCount);
CORE_API int32_t Core_GetNpcs(void* ctx, CoreNpcSnap* outNpcs, int32_t maxCount);
CORE_API int32_t Core_GetMonsters(void* ctx, CoreMonsterSnap* outMonsters, int32_t maxCount);
CORE_API int32_t Core_GetDungeons(void* ctx, CoreDungeonSnap* outDungeons, int32_t maxCount);
CORE_API int32_t Core_GetArrows(void* ctx, CoreArrowSnap* outArrows, int32_t maxCount);
CORE_API int32_t Core_GetDroppedItems(void* ctx, CoreDroppedItemSnap* outItems, int32_t maxCount);
CORE_API int32_t Core_GetWorldEffects(void* ctx, CoreWorldEffectSnap* outFx, int32_t maxCount);
CORE_API int32_t Core_GetParticles(void* ctx, CoreParticleSnap* outParticles, int32_t maxCount);
CORE_API int32_t Core_GetSlashes(void* ctx, CoreSlashSnap* outSlashes, int32_t maxCount);
CORE_API int32_t Core_GetFloatTexts(void* ctx, CoreFloatTextSnap* outTexts, int32_t maxCount);
CORE_API int32_t Core_DrainAudioEvents(void* ctx, CoreAudioEvent* outEvents, int32_t maxCount);

// Smart Inspection & Quick Actions
CORE_API int32_t Core_PickWorld(void* ctx, float worldX, float worldY, int32_t gridX, int32_t gridY,
                                int32_t prevKind, int32_t prevIdOrX, int32_t prevTileY, CorePickResult* outPick);
CORE_API int32_t Core_GetInspectJson(void* ctx, int32_t pickKind, int32_t idOrX, int32_t tileY,
                                     char* outBuf, int32_t bufSize);

// RTS Military & Tactical Command
CORE_API void    Core_ClearTroopSelection(void* ctx);
CORE_API int32_t Core_SelectAllTroops(void* ctx);
CORE_API int32_t Core_SelectTroopAtWorld(void* ctx, float worldX, float worldY);
CORE_API int32_t Core_SelectTroopsInWorldRect(void* ctx, float minX, float minY, float maxX, float maxY);
CORE_API int32_t Core_IssueAttackOrMoveAtWorld(void* ctx, float worldX, float worldY, int32_t gridX, int32_t gridY);
CORE_API void    Core_IssueRetreatOrder(void* ctx);
CORE_API int32_t Core_SetFormation(void* ctx, int32_t formationType);
CORE_API int32_t Core_ToggleMilitiaRally(void* ctx);
CORE_API int32_t Core_ToggleLordDeploy(void* ctx);
CORE_API int32_t Core_TriggerLordSkill(void* ctx);

// Building, Economy, Policies & Saves
CORE_API int32_t Core_PlaceBuilding(void* ctx, int32_t gx, int32_t gy, int32_t buildingType);
CORE_API int32_t Core_DemolishBuilding(void* ctx, int32_t gx, int32_t gy);
CORE_API int32_t Core_SetTaxRatePct(void* ctx, int32_t pct);
CORE_API int32_t Core_TriggerPolicy(void* ctx, int32_t policyCode, int32_t arg);
CORE_API int32_t Core_SaveSlot(void* ctx, int32_t slot);
CORE_API int32_t Core_LoadSlot(void* ctx, int32_t slot);

CORE_API int32_t Core_GetBuildingCost(int32_t buildingType);
CORE_API int32_t Core_GetBuildingName(int32_t buildingType, char* outBuf, int32_t bufSize);
CORE_API int32_t Core_GetSeasonName(int32_t season, char* outBuf, int32_t bufSize);
CORE_API int32_t Core_GetFormationName(int32_t formation, char* outBuf, int32_t bufSize);
CORE_API int32_t Core_GetStatusJson(void* ctx, char* outBuf, int32_t bufSize);

// ABI v3: Full Panel/Drawer JSON Queries & Unified Gameplay Action Dispatcher
CORE_API int32_t Core_GetPanelJson(void* ctx, const char* panelNameUtf8, int32_t a1, int32_t a2,
                                   char* outBuf, int32_t bufSize);
CORE_API int32_t Core_ExecAction(void* ctx, const char* actionUtf8, int32_t a1, int32_t a2, int32_t a3);

#ifdef __cplusplus
}
#endif

#endif // CORE_BRIDGE_CORE_API_H
