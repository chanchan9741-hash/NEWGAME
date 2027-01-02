#include "utils.h"
#include "config.h"
#include "constants.h"
#include "loc.h"
#include "settlement_systems.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>

Color GetShadedColor(Color col, float factor) {
  return Color{(unsigned char)fmax(0, fmin(255, col.r * factor)),
               (unsigned char)fmax(0, fmin(255, col.g * factor)),
               (unsigned char)fmax(0, fmin(255, col.b * factor)), col.a};
}

Vector2 GetIsometricPos(float x, float y) {
  return Vector2{ORIGIN_X + (x - y) * (TILE_WIDTH / 2.0f),
                 ORIGIN_Y + (x + y) * (TILE_HEIGHT / 2.0f)};
}

Vector2 GetCartesianCoords(Vector2 worldPos) {
  float dx = worldPos.x - ORIGIN_X;
  float dy = worldPos.y - ORIGIN_Y;

  float x = (dx / (TILE_WIDTH / 2.0f) + dy / (TILE_HEIGHT / 2.0f)) / 2.0f;
  float y = (dy / (TILE_HEIGHT / 2.0f) - dx / (TILE_WIDTH / 2.0f)) / 2.0f;

  return Vector2{x, y};
}

Color GetBuildingBaseColor(BuildingType type) {
  switch (type) {
  case PEASANT_HUT:
    return Color{179, 118, 71, 255};
  case WATCHTOWER:
    return Color{132, 140, 148, 255};
  case BLACKSMITH:
    return Color{189, 57, 57, 255};
  case ROAD:
    return COLOR_ROAD;
  case FARMLAND:
    return Color{100, 70, 50, 255};
  case TOWN_HALL:
    return Color{110, 110, 110, 255};
  case TOWN_SQUARE:
    return Color{142, 148, 154, 255};
  case FOREST:
    return Color{25, 45, 27, 255};
  case ADVENTURER_LODGING:
    return COLOR_INN;
  case TAVERN:
    return COLOR_TAVERN;
  case FENCE:
    return Color{148, 140, 126, 255};
  case WOODCUTTER:
    return COLOR_WOODCUTTER;
  case WARD_PYLON:
    return COLOR_DARK_CORE;
  case MEMORIAL:
    return Color{176, 178, 184, 255};
  default:
    return BLANK;
  }
}

float GetBuildingHeight(BuildingType type) {
  const auto &b = GetConfig().buildings;
  switch (type) {
  case PEASANT_HUT:
    return b.peasantHut.height;
  case WATCHTOWER:
    return b.watchtower.height;
  case BLACKSMITH:
    return b.blacksmith.height;
  case ROAD:
    return b.road.height;
  case FARMLAND:
    return b.farmland.height;
  case TOWN_HALL:
    return b.townHall.height;
  case TOWN_SQUARE:
    return b.townSquare.height;
  case FOREST:
    return b.forest.height;
  case ADVENTURER_LODGING:
    return b.adventurerLodging.height;
  case TAVERN:
    return b.tavern.height;
  case FENCE:
    return b.fence.height;
  case WOODCUTTER:
    return b.woodcutter.height;
  case WARD_PYLON:
    return b.wardPylon.height;
  case MEMORIAL:
    return b.memorial.height;
  default:
    return 0.0f;
  }
}

const char *GetBuildingName(BuildingType type) {
  switch (type) {
  case PEASANT_HUT:
    return TR("민가", "Peasant Hut");
  case WATCHTOWER:
    return TR("망루", "Watchtower");
  case BLACKSMITH:
    return TR("대장간", "Blacksmith");
  case ROAD:
    return TR("도로", "Dirt Road");
  case FARMLAND:
    return TR("밭", "Crop Field");
  case TOWN_HALL:
    return TR("시청", "Town Hall");
  case TOWN_SQUARE:
    return TR("광장", "Town Square");
  case FOREST:
    return TR("야생 숲", "Wild Forest");
  case ADVENTURER_LODGING:
    return TR("모험가 여관", "Adventurer Inn");
  case TAVERN:
    return TR("주점", "Tavern");
  case FENCE:
    return TR("석재 울타리", "Stone Fence");
  case WOODCUTTER:
    return TR("벌목장", "Woodcutter");
  case WARD_PYLON:
    return TR("마력 결계석", "Ward Pylon");
  case MEMORIAL:
    return TR("전사자 위령비", "Memorial");
  default:
    return TR("없음", "None");
  }
}

int GetBuildingCost(BuildingType type) {
  const auto &b = GetConfig().buildings;
  switch (type) {
  case PEASANT_HUT:
    return b.peasantHut.cost;
  case WATCHTOWER:
    return b.watchtower.cost;
  case BLACKSMITH:
    return b.blacksmith.cost;
  case FARMLAND:
    return b.farmland.cost;
  case ROAD:
    return b.road.cost;
  case TOWN_HALL:
    return b.townHall.cost;
  case TOWN_SQUARE:
    return b.townSquare.cost;
  case ADVENTURER_LODGING:
    return b.adventurerLodging.cost;
  case TAVERN:
    return b.tavern.cost;
  case FENCE:
    return b.fence.cost;
  case WOODCUTTER:
    return b.woodcutter.cost;
  case WARD_PYLON:
    return b.wardPylon.cost;
  case MEMORIAL:
    return b.memorial.cost;
  default:
    return 0;
  }
}

const char *GetSeasonName(Season season) {
  switch (season) {
  case SPRING:
    return TR("봄", "Spring");
  case SUMMER:
    return TR("여름", "Summer");
  case AUTUMN:
    return TR("가을", "Autumn");
  case WINTER:
    return TR("겨울", "Winter");
  default:
    return TR("알 수 없음", "Unknown");
  }
}

std::string GetDungeonDisplayName(const Dungeon &d) {
  if (d.name == "Goblin Cave")
    return TR("고블린 동굴", "Goblin Cave");
  if (d.name == "Blighted Crypt")
    return TR("오염된 지하묘지", "Blighted Crypt");
  if (d.name == "Demon Outpost")
    return TR("마왕군 전초기지", "Demon Outpost");
  if (d.name == "Ironjaw Cavern")
    return TR("철턱 동굴", "Ironjaw Cavern");
  if (d.name == "Crag Barrow")
    return TR("암벽 고분", "Crag Barrow");
  if (d.name == "Obsidian Keep")
    return TR("흑요석 요새", "Obsidian Keep");
  if (d.name == "Mire Hive")
    return TR("진흙 군락", "Mire Hive");
  if (d.name == "Sunken Tomb")
    return TR("가라앉은 무덤", "Sunken Tomb");
  if (d.name == "Plague Citadel")
    return TR("역병 성채", "Plague Citadel");
  if (d.name == "Frostfang Den")
    return TR("서리송곳니 굴", "Frostfang Den");
  if (d.name == "Glacial Vault")
    return TR("빙하 납골당", "Glacial Vault");
  if (d.name == "Icebound Spire")
    return TR("얼음 첨탑", "Icebound Spire");
  if (d.name == "Cinder Pit")
    return TR("잿불 구덩이", "Cinder Pit");
  if (d.name == "Ashen Reliquary")
    return TR("잿빛 성골당", "Ashen Reliquary");
  if (d.name == "Abyssal Citadel")
    return TR("심연의 성채", "Abyssal Citadel");
  return d.name;
}

bool IsWithinSafeTerritory(int x, int y, int level) {
  if (level == 1) {
    return (x >= 14 && x <= 25 && y >= 14 && y <= 25);
  } else if (level == 2) {
    return (x >= 7 && x <= 32 && y >= 7 && y <= 32);
  } else {
    return (x >= 0 && x < GRID_SIZE && y >= 0 && y < GRID_SIZE);
  }
}

Color GetFloorColor(int x, int y, Season season, int territoryLevel,
                    BiomeType biome) {
  bool isEven = ((x + y) % 2 == 0);
  Color baseCol;
  if (biome == BIOME_HIGHLANDS) {
    if (season == WINTER) {
      baseCol = isEven ? Color{168, 174, 182, 255} : Color{158, 164, 172, 255};
    } else {
      baseCol = isEven ? Color{68, 66, 60, 255} : Color{60, 58, 52, 255};
    }
  } else if (biome == BIOME_MARSH) {
    if (season == WINTER) {
      baseCol = isEven ? Color{130, 148, 146, 255} : Color{120, 138, 136, 255};
    } else {
      baseCol = isEven ? Color{30, 54, 52, 255} : Color{24, 46, 44, 255};
    }
  } else if (biome == BIOME_TUNDRA) {
    if (season == SUMMER) {
      baseCol = isEven ? Color{122, 136, 144, 255} : Color{112, 126, 134, 255};
    } else {
      baseCol = isEven ? Color{186, 198, 210, 255} : Color{176, 188, 200, 255};
    }
  } else if (biome == BIOME_ASHLANDS) {
    baseCol = isEven ? Color{54, 42, 42, 255} : Color{46, 36, 36, 255};
  } else {
    switch (season) {
    case SPRING:
      baseCol = isEven ? Color{34, 50, 36, 255} : Color{30, 44, 32, 255};
      break;
    case SUMMER:
      baseCol = isEven ? Color{18, 44, 22, 255} : Color{14, 38, 18, 255};
      break;
    case AUTUMN:
      baseCol = isEven ? Color{75, 48, 28, 255} : Color{68, 43, 25, 255};
      break;
    case WINTER:
      baseCol = isEven ? Color{190, 202, 212, 255} : Color{180, 192, 202, 255};
      break;
    default:
      baseCol = isEven ? Color{34, 50, 36, 255} : Color{30, 44, 32, 255};
    }
  }

  if (!IsWithinSafeTerritory(x, y, territoryLevel)) {
    baseCol.r = (unsigned char)(baseCol.r * 0.35f + 30);
    baseCol.g = (unsigned char)(baseCol.g * 0.15f + 10);
    baseCol.b = (unsigned char)(baseCol.b * 0.15f + 10);
  }
  return baseCol;
}

NPC SpawnCitizen(GameState &gs, int startX, int startY, int familyId,
                 std::string surname, bool registerFamily) {
  NPC npc;
  npc.id = gs.nextNpcId++;
  npc.gridPos = Vector2{(float)startX, (float)startY};
  npc.targetNodeIndex = 0;
  npc.moveSpeed = 1.3f;
  npc.walkTimer = 0.0f;
  npc.idleTimer = (float)GetRandomValue(5, 20) / 10.0f;
  npc.isIdle = true;

  npc.health = 100.0f;
  npc.hunger = (float)GetRandomValue(75, 100);
  npc.sleep = (float)GetRandomValue(65, 95);
  npc.mood = 90.0f;
  npc.warmth = (float)GetRandomValue(80, 100);
  npc.isSleeping = false;

  float startingCash = (float)GetRandomValue(25, 50);
  npc.npcGold = registerFamily ? 0.0f : startingCash;
  npc.npcDebt = 0.0f;
  npc.inventory.meat = GetRandomValue(1, 2) * 10;
  npc.inventory.plant = GetRandomValue(0, 1) * 10;
  npc.inventory.firewood = 5;

  static int globalNextFamilyId = 1;
  const char *familySurnames[20] = {
      "Smith",  "Miller", "Baker",    "Fisher", "Cooper", "Taylor", "Mason",
      "Wright", "Carter", "Fletcher", "Hill",   "Wood",   "Hall",   "Ward",
      "Turner", "Clark",  "Cook",     "White",  "Green",  "King"};

  if (familyId != 0 && !surname.empty()) {
    npc.familyId = familyId;
    npc.familyName = surname;
  } else {
    if (familyId != 0) {
      npc.familyId = familyId;
    } else {
      int maxExisting = 0;
      for (const auto &other : gs.npcs) {
        if (other.familyId > maxExisting)
          maxExisting = other.familyId;
      }
      for (const auto &fa : gs.families) {
        if (fa.familyId > maxExisting)
          maxExisting = fa.familyId;
      }
      if (globalNextFamilyId <= maxExisting)
        globalNextFamilyId = maxExisting + 1;
      npc.familyId = globalNextFamilyId++;
    }
    npc.familyName =
        surname.empty() ? familySurnames[GetRandomValue(0, 19)] : surname;
  }

  if (registerFamily && npc.familyId > 0) {
    FamilyAccount &fa = EnsureFamilyAccount(gs, npc.familyId, npc.familyName);
    fa.gold += startingCash;
  }

  npc.homeX = -1;
  npc.homeY = -1;
  npc.socialTimer = (float)GetRandomValue(5, 12);

  int genderSelect = GetRandomValue(0, 1);
  if (genderSelect == 0) {
    npc.gender = "Male";
    const char *maleNames[] = {"Aldous",  "Baldwin", "Cedric",  "Godwin",
                               "Osric",   "Wulfric", "Gregory", "Robin",
                               "Eustace", "Piers"};
    npc.name = npc.familyName + " " + maleNames[GetRandomValue(0, 9)];
  } else {
    npc.gender = "Female";
    const char *femaleNames[] = {"Adela",   "Beatrice", "Edith", "Gisela",
                                 "Matilda", "Rowena",   "Agnes", "Joan",
                                 "Maud",    "Sybil"};
    npc.name = npc.familyName + " " + femaleNames[GetRandomValue(0, 9)];
  }
  return npc;
}

NPC SpawnAdventurer(GameState &gs, int startX, int startY) {
  NPC npc = SpawnCitizen(gs, startX, startY, 0, "", false);
  npc.isAdventurer = true;

  // Pick least-represented class so the guild naturally balances 4 roles
  int counts[ADV_CLASS_COUNT] = {0, 0, 0, 0};
  for (const auto &existing : gs.npcs) {
    if (existing.isAdventurer) {
      int ci = std::max(
          0, std::min((int)(ADV_CLASS_COUNT - 1), (int)existing.advClass));
      counts[ci]++;
    }
  }
  int minCnt = counts[0];
  for (int c = 1; c < (int)ADV_CLASS_COUNT; ++c) {
    if (counts[c] < minCnt)
      minCnt = counts[c];
  }
  std::vector<int> candidates;
  for (int c = 0; c < (int)ADV_CLASS_COUNT; ++c) {
    if (counts[c] == minCnt)
      candidates.push_back(c);
  }
  npc.advClass = (AdventurerClass)
      candidates[GetRandomValue(0, (int)candidates.size() - 1)];
  npc.partyId = 0;

  // Scale arrival level & starting gear by Guild Rank (F -> S)
  int gRank = GetGuildRankIndex(gs);
  int minLv = 1, maxLv = 1;
  if (gRank == 1) {
    minLv = 1;
    maxLv = 2;
  } else if (gRank == 2) {
    minLv = 2;
    maxLv = 3;
  } else if (gRank == 3) {
    minLv = 3;
    maxLv = 4;
  } else if (gRank == 4) {
    minLv = 4;
    maxLv = 5;
  } else if (gRank == 5) {
    minLv = 5;
    maxLv = 6;
  } else if (gRank >= 6) {
    minLv = 6;
    maxLv = 8;
  }
  npc.adventurerLevel = GetRandomValue(minLv, maxLv);
  npc.adventurerExp = 0.0f;
  npc.health = GetAdventurerMaxHp(npc);
  npc.moveSpeed = (npc.advClass == ADV_ARCHER)
                      ? 1.78f
                      : (npc.advClass == ADV_WARRIOR ? 1.55f : 1.60f);
  npc.npcGold = (float)GetRandomValue(90 + gRank * 20, 160 + gRank * 35);
  npc.weaponTier = (gRank >= 6) ? 2 : (gRank >= 3 ? 1 : 0);
  npc.armorTier = (gRank >= 4) ? 1 : 0;
  npc.enhanceLevel = (gRank >= 5) ? 2 : 0;

  const char *prefix = "Slayer";
  if (npc.advClass == ADV_WARRIOR)
    prefix = (GetRandomValue(0, 1) == 0) ? "Vanguard" : "Knight";
  else if (npc.advClass == ADV_ARCHER)
    prefix = (GetRandomValue(0, 1) == 0) ? "Ranger" : "Hunter";
  else if (npc.advClass == ADV_MAGE)
    prefix = (GetRandomValue(0, 1) == 0) ? "Arcanist" : "Invoker";
  else
    prefix = (GetRandomValue(0, 1) == 0) ? "Cleric" : "Paladin";
  npc.name = std::string(prefix) + " " + npc.name;
  if (npc.adventurerLevel >= 5) {
    TryPromoteAdventurerArchetype(gs, npc);
  }

  return npc;
}

Monster SpawnMonster(GameState &gs, MonsterType type, int territoryLevel,
                     int spawnX, int spawnY, int dungeonId) {
  Monster m;
  m.id = gs.nextMonsterId++;
  m.type = type;
  m.sourceDungeonId = dungeonId;

  const auto &cb = GetConfig().combat;
  const MonsterSpec &ms =
      (type == SLIME)
          ? cb.slime
          : (type == WOLF ? cb.wolf : (type == ORC ? cb.orc : cb.demonKnight));
  float sectorScale =
      1.0f + 0.25f * (float)(std::max(1, gs.frontierSector) - 1);
  m.health = ms.hp * sectorScale;
  m.moveSpeed = ms.speed;
  m.maxHealth = m.health;

  if (spawnX >= 0 && spawnX < GRID_SIZE && spawnY >= 0 && spawnY < GRID_SIZE) {
    m.gridPos = Vector2{(float)spawnX, (float)spawnY};
  } else {
    int rx = 0, ry = 0;
    int tries = 0;
    while (tries < 200) {
      rx = GetRandomValue(0, GRID_SIZE - 1);
      ry = GetRandomValue(0, GRID_SIZE - 1);
      if (!IsWithinSafeTerritory(rx, ry, territoryLevel) ||
          territoryLevel >= 3) {
        if (territoryLevel < 3 || rx < 10 || rx > 30 || ry < 10 || ry > 30) {
          break;
        }
      }
      tries++;
    }
    m.gridPos = Vector2{(float)rx, (float)ry};
  }
  m.roamTarget = m.gridPos;
  return m;
}

int FindNpcById(const GameState &gs, int id) {
  if (id < 0)
    return -1;
  for (size_t i = 0; i < gs.npcs.size(); ++i) {
    if (gs.npcs[i].id == id)
      return (int)i;
  }
  return -1;
}

int FindMonsterById(const GameState &gs, int id) {
  if (id < 0)
    return -1;
  for (size_t i = 0; i < gs.monsters.size(); ++i) {
    if (gs.monsters[i].id == id)
      return (int)i;
  }
  return -1;
}

int FindDungeonById(const GameState &gs, int id) {
  if (id < 0)
    return -1;
  for (size_t i = 0; i < gs.dungeons.size(); ++i) {
    if (gs.dungeons[i].id == id)
      return (int)i;
  }
  return -1;
}

std::vector<int> GetUniqueFamilyIds(const GameState &gs) {
  std::vector<int> ids;
  for (const auto &npc : gs.npcs) {
    if (!npc.isAdventurer && npc.familyId > 0) {
      if (std::find(ids.begin(), ids.end(), npc.familyId) == ids.end()) {
        ids.push_back(npc.familyId);
      }
    }
  }
  std::sort(ids.begin(), ids.end());
  return ids;
}

std::string GetFamilyNameById(const GameState &gs, int familyId) {
  for (const auto &npc : gs.npcs) {
    if (npc.familyId == familyId && !npc.familyName.empty()) {
      return npc.familyName;
    }
  }
  return "Family #" + std::to_string(familyId);
}

int GetHouseFamilyCapacity(int level) {
  return std::max(1, std::min(3, level));
}

int GetHousePopCapacity(int level) { return GetHouseFamilyCapacity(level) * 3; }

int GetTotalHousingCapacity(const GameState &gs) {
  int cap = 0;
  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      if (gs.grid[y][x].type == PEASANT_HUT && !gs.grid[y][x].isRuined) {
        cap += GetHousePopCapacity(gs.grid[y][x].level);
      }
    }
  }
  return cap;
}

int GetDefaultMaxWorkers(BuildingType type) {
  const SimulationConfig &sc = GetConfig().sim;
  if (type == FARMLAND)
    return std::max(0, sc.farmlandMaxWorkers);
  if (type == WOODCUTTER)
    return std::max(0, sc.woodcutterMaxWorkers);
  if (type == BLACKSMITH)
    return std::max(0, sc.blacksmithMaxWorkers);
  return 0;
}

int GetBuildingMaxWorkers(const Building &b) {
  if (b.maxWorkers >= 0)
    return std::min(6, b.maxWorkers);
  return GetDefaultMaxWorkers(b.type);
}

int CountAssignedWorkers(const GameState &gs, int x, int y, int excludeNpcId) {
  int cnt = 0;
  for (const auto &n : gs.npcs) {
    if (n.isWorking && n.workTargetX == x && n.workTargetY == y &&
        n.id != excludeNpcId) {
      cnt++;
    }
  }
  return cnt;
}

const char *GetBackyardName(BackyardType bt) {
  switch (bt) {
  case BACKYARD_VEGETABLE:
    return TR("채소 텃밭", "Vegetable Garden");
  case BACKYARD_COOP:
    return TR("양계장", "Chicken Coop");
  case BACKYARD_HEARTH:
    return TR("난방 화덕", "Thermal Hearth");
  default:
    return TR("없음", "None");
  }
}

int GetDynamicMarketPrice(int basePrice, int currentStock, int targetStock,
                          Season season, bool isFood, bool isFirewood) {
  float mult =
      (float)std::max(10, targetStock) / (float)(std::max(0, currentStock) + 5);
  mult = fmaxf(0.65f, fminf(1.65f, mult));
  if (isFirewood) {
    if (season == WINTER)
      mult *= 1.50f;
    else if (season == SUMMER)
      mult *= 0.85f;
  } else if (isFood) {
    if (season == WINTER)
      mult *= 1.25f;
    else if (season == AUTUMN)
      mult *= 0.85f;
  }
  int raw = (int)roundf((float)basePrice * mult);
  int minP = std::max(1, (int)roundf((float)basePrice * 0.6f));
  int maxP = std::max(minP + 1, (int)roundf((float)basePrice * 1.8f));
  return std::max(minP, std::min(maxP, raw));
}

float GetTaxPolicyMultiplier(int taxPolicy) {
  if (taxPolicy <= 0)
    return 0.50f;
  if (taxPolicy == 2)
    return 1.50f;
  return 1.00f;
}

void ShowBanner(GameState &gs, const std::string &msg, Color col,
                float duration) {
  gs.bannerMsg = msg;
  gs.bannerColor = col;
  gs.bannerTimer = duration;
}

const char *GetFormationName(FormationType f) {
  switch (f) {
  case FORM_LINE:
    return TR("횡대진 (Line)", "Line Formation");
  case FORM_WEDGE:
    return TR("쐐기진 (Wedge)", "Wedge Formation");
  case FORM_SQUARE:
    return TR("방진 (Square)", "Square Formation");
  case FORM_SKIRMISH:
    return TR("산개진 (Skirmish)", "Skirmish Formation");
  case FORM_SHIELD_WALL:
    return TR("방패벽 (Shield Wall)", "Shield Wall");
  default:
    return TR("횡대진", "Line");
  }
}

const char *GetEnchantName(int enchantType) {
  switch (enchantType) {
  case 1:
    return TR("독성 마법부여 (+15% 공격)", "Venom Enchant (+15% ATK)");
  case 2:
    return TR("야수 사냥꾼 (+10% 공격/속도)", "Beast Enchant (+10% ATK/SPD)");
  case 3:
    return TR("분쇄 마법부여 (+25% 공격)", "Crushing Enchant (+25% ATK)");
  case 4:
    return TR("흡혈 룬 (+20% 공격·흡혈)", "Vampiric Enchant (+20% ATK/Heal)");
  default:
    return TR("없음", "None");
  }
}

float GetBountyLevelMultiplier(int level) {
  if (level == 1)
    return 1.30f;
  if (level >= 2)
    return 1.60f;
  return 1.00f;
}

struct PathNode {
  int x, y;
  int cost;
  int f;
  bool operator>(const PathNode &other) const { return f > other.f; }
};

std::vector<Vector2> FindPathBFS(int startX, int startY, int targetX,
                                 int targetY,
                                 const Building grid[GRID_SIZE][GRID_SIZE]) {
  std::vector<Vector2> path;
  if (startX < 0 || startX >= GRID_SIZE || startY < 0 || startY >= GRID_SIZE)
    return path;
  if (targetX < 0 || targetX >= GRID_SIZE || targetY < 0 ||
      targetY >= GRID_SIZE)
    return path;
  if (startX == targetX && startY == targetY)
    return path;

  static int distCost[GRID_SIZE][GRID_SIZE];
  static std::pair<int, int> parent[GRID_SIZE][GRID_SIZE];

  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      distCost[y][x] = 999999;
      parent[y][x] = {-1, -1};
    }
  }

  std::priority_queue<PathNode, std::vector<PathNode>, std::greater<PathNode>>
      pq;

  distCost[startY][startX] = 0;
  int startH = std::abs(targetX - startX) + std::abs(targetY - startY);
  pq.push({startX, startY, 0, startH});
  bool found = false;

  int dx[4] = {1, -1, 0, 0};
  int dy[4] = {0, 0, 1, -1};

  while (!pq.empty()) {
    auto curr = pq.top();
    pq.pop();

    if (curr.cost > distCost[curr.y][curr.x])
      continue;

    if (curr.x == targetX && curr.y == targetY) {
      found = true;
      break;
    }

    for (int i = 0; i < 4; ++i) {
      int nx = curr.x + dx[i];
      int ny = curr.y + dy[i];

      if (nx >= 0 && nx < GRID_SIZE && ny >= 0 && ny < GRID_SIZE) {
        BuildingType bType = grid[ny][nx].type;
        int stepCost = -1;

        if (nx == targetX && ny == targetY) {
          stepCost = 1;
        } else if (bType == ROAD || bType == TOWN_SQUARE) {
          stepCost = 1;
        } else if (bType == FARMLAND || bType == FOREST ||
                   bType == WATCHTOWER || bType == WOODCUTTER ||
                   bType == NONE) {
          stepCost = 3;
        }

        if (stepCost > 0) {
          int newCost = curr.cost + stepCost;
          if (newCost < distCost[ny][nx]) {
            distCost[ny][nx] = newCost;
            parent[ny][nx] = {curr.x, curr.y};
            int h = std::abs(targetX - nx) + std::abs(targetY - ny);
            pq.push({nx, ny, newCost, newCost + h});
          }
        }
      }
    }
  }

  if (found) {
    int cx = targetX, cy = targetY;
    while (cx != startX || cy != startY) {
      path.push_back(Vector2{(float)cx, (float)cy});
      auto p = parent[cy][cx];
      if (p.first == -1 || p.second == -1)
        break;
      cx = p.first;
      cy = p.second;
    }
    std::reverse(path.begin(), path.end());
  }

  return path;
}

int GetOpinion(const NPC &npc, const std::string &targetName) {
  for (const auto &rel : npc.relations) {
    if (rel.targetName == targetName) {
      return rel.opinion;
    }
  }
  return 0;
}

void ChangeOpinion(NPC &npc, const std::string &targetName, int delta) {
  if (npc.name == targetName)
    return;
  for (auto &rel : npc.relations) {
    if (rel.targetName == targetName) {
      rel.opinion += delta;
      if (rel.opinion > 100)
        rel.opinion = 100;
      if (rel.opinion < -100)
        rel.opinion = -100;
      return;
    }
  }
  SocialRelation newRel;
  newRel.targetName = targetName;
  newRel.opinion = delta;
  if (newRel.opinion > 100)
    newRel.opinion = 100;
  if (newRel.opinion < -100)
    newRel.opinion = -100;
  npc.relations.push_back(newRel);
}

std::string GetRelationType(int opinion) {
  if (opinion >= 90)
    return TR("연인 / 동반자", "Lover / Partner");
  if (opinion >= 60)
    return TR("절친", "Best Friend");
  if (opinion >= 25)
    return TR("친구", "Friend");
  if (opinion >= -24)
    return TR("지인", "Acquaintance");
  if (opinion >= -59)
    return TR("불편한 사이", "Disliked");
  return TR("적대적", "Rival / Enemy");
}
