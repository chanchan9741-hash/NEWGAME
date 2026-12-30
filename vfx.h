#ifndef VFX_H
#define VFX_H

#include "types.h"

// Compute 4-direction isometric facing from grid delta (dx, dy):
//   0 = SE (front-right), 1 = SW (front-left), 2 = NE (back-right), 3 = NW (back-left)
int ComputeIsoFacing4(float dx, float dy, int fallbackDir);

void TriggerNpcAttackAnim(NPC& npc, Vector2 targetGrid, int animKind, float duration = 0.42f);
void TriggerNpcHitReaction(NPC& npc, Vector2 attackerGrid);
void TriggerNpcEmote(NPC& npc, int emoteKind, float duration = 2.4f);

void TriggerMonsterAttackAnim(Monster& mon, Vector2 targetGrid, float duration = 0.42f);
void TriggerMonsterHitReaction(Monster& mon, Vector2 attackerGrid);

void SpawnCombatSlash(GameState& gs, Vector2 attackerGrid, Vector2 targetGrid, Color color, float radius = 19.0f);
void SpawnImpactSparks(GameState& gs, Vector2 gridPos, Color color, int count = 6, int kind = 1);
void SpawnLevelUpBurst(GameState& gs, Vector2 gridPos);
void SpawnWorkParticles(GameState& gs, Vector2 gridPos, int workType);
void SpawnFootstepDust(GameState& gs, Vector2 gridPos);
void SpawnConstructionBurst(GameState& gs, Vector2 gridPos);

// Camera micro-shake trauma juice for heavy combat / boss / invasion moments
void TriggerCameraShake(float intensity);
Vector2 GetCameraShakeOffset();

void UpdateWorldVfxAndAmbient(GameState& gs, float dt, float timeScale, bool headless);

#endif // VFX_H
