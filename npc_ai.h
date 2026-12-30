#ifndef NPC_AI_H
#define NPC_AI_H

#include "types.h"
#include "constants.h"

// Update all NPCs for one frame. Mutates all state through GameState.
void UpdateNPCs(GameState& gs, float dt, float timeScale, bool isSleepHour, int& selectedNpcIndex);

#endif // NPC_AI_H
