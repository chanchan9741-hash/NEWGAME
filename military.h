#ifndef MILITARY_H
#define MILITARY_H

#include "types.h"
#include "raylib.h"

struct FormationStats {
    float speedMult = 1.0f;
    float atkMult = 1.0f;
    float dmgTakenMult = 1.0f;
    float moraleDrainMult = 1.0f;
    bool flankImmune = false;
};

FormationStats GetFormationStats(FormationType f);

// Militia & Mercenary Management
int RallyMilitia(GameState& gs);
void DisbandMilitia(GameState& gs);
bool HireAdventurerMerc(GameState& gs, int npcIdx);
void ClearTroopSelection(GameState& gs);
int SelectAllTroops(GameState& gs);
int SelectTroopsInRect(GameState& gs, Rectangle screenRect, Camera2D camera);

// RTS Orders
void IssueFormationMoveOrder(GameState& gs, Vector2 targetGridPos);
void IssueAttackMonsterOrder(GameState& gs, int monsterId);
void IssueAttackDungeonOrder(GameState& gs, int dungeonId);
void IssueRetreatOrder(GameState& gs);

// Quests, Enchanting & Combat Resolution
int PostQuest(GameState& gs, QuestType type, float bountyMult = 1.0f);
bool EnchantNpcWeapon(GameState& gs, int npcIdx, int forcedEnchant = 0);
int TriggerDemonInvasion(GameState& gs, int gateDir = -1);
void TriggerDungeonPhaseWave(GameState& gs, Dungeon& dng, int newPhase);
void ReFormTroopsInPlace(GameState& gs);
void HandleMonsterKilled(GameState& gs, int monIdx, int killerNpcId);

// M4-2: Protagonist Lord Field Command & Tactical Aura (T-37)
int FindLordNpcIndex(const GameState& gs);
bool IsWithinLordAura(const GameState& gs, Vector2 gridPos);
bool DeployLordToField(GameState& gs);
bool RecallLordToHall(GameState& gs);
bool TriggerLordCommandSkill(GameState& gs);

// Frame Update: Dungeons, Militia/Merc RTS Combat, & Campaign Progression
void UpdateMilitaryAndDungeons(GameState& gs, float dt, float timeScale);
void UpdateCampaign(GameState& gs);

#endif // MILITARY_H
