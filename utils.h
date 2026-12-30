#ifndef UTILS_H
#define UTILS_H

#include "raylib.h"
#include "types.h"
#include "constants.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// Shared Grid Math Helpers
inline float GridDist(float ax, float ay, float bx, float by) {
    float dx = ax - bx;
    float dy = ay - by;
    return sqrtf(dx * dx + dy * dy);
}

inline int ClampGridCoord(int v) {
    return std::max(1, std::min(GRID_SIZE - 2, v));
}

// Isometric Shading & Projection Math
Color GetShadedColor(Color col, float factor);
Vector2 GetIsometricPos(float x, float y);
Vector2 GetCartesianCoords(Vector2 worldPos);

// Building & World Attributes
Color GetBuildingBaseColor(BuildingType type);
float GetBuildingHeight(BuildingType type);
const char* GetBuildingName(BuildingType type);
int GetBuildingCost(BuildingType type);
const char* GetSeasonName(Season season);
std::string GetDungeonDisplayName(const Dungeon& d);

// Territory Checks
bool IsWithinSafeTerritory(int x, int y, int level);
Color GetFloorColor(int x, int y, Season season, int territoryLevel, BiomeType biome = BIOME_PLAINS);

// Entity Spawners
NPC SpawnCitizen(GameState& gs, int startX, int startY, int familyId = 0, std::string surname = "", bool registerFamily = true);
NPC SpawnAdventurer(GameState& gs, int startX, int startY);
Monster SpawnMonster(GameState& gs, MonsterType type, int territoryLevel, int spawnX = -1, int spawnY = -1, int dungeonId = -1);

// Stable ID Lookups & Family / Housing / Workplace Helpers
int FindNpcById(const GameState& gs, int id);
int FindMonsterById(const GameState& gs, int id);
int FindDungeonById(const GameState& gs, int id);
std::vector<int> GetUniqueFamilyIds(const GameState& gs);
std::string GetFamilyNameById(const GameState& gs, int familyId);
int GetHouseFamilyCapacity(int level);
int GetHousePopCapacity(int level);
int GetTotalHousingCapacity(const GameState& gs);
int GetDefaultMaxWorkers(BuildingType type);
int GetBuildingMaxWorkers(const Building& b);
int CountAssignedWorkers(const GameState& gs, int x, int y, int excludeNpcId = -1);

// Display Labels & Pure Formula Helpers
const char* GetBackyardName(BackyardType bt);
int GetDynamicMarketPrice(int basePrice, int currentStock, int targetStock, Season season, bool isFood, bool isFirewood);
float GetTaxPolicyMultiplier(int taxPolicy);
const char* GetFormationName(FormationType f);
const char* GetEnchantName(int enchantType);
float GetBountyLevelMultiplier(int level);

// Banner Notifications
void ShowBanner(GameState& gs, const std::string& msg, Color col, float duration = 3.5f);

// Social Relationships
int GetOpinion(const NPC& npc, const std::string& targetName);
void ChangeOpinion(NPC& npc, const std::string& targetName, int delta);
std::string GetRelationType(int opinion);

// A* Pathfinding (Manhattan heuristic)
std::vector<Vector2> FindPathBFS(int startX, int startY, int targetX, int targetY, const Building grid[GRID_SIZE][GRID_SIZE]);

#endif // UTILS_H
