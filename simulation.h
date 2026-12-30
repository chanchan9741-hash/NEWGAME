#ifndef SIMULATION_H
#define SIMULATION_H

#include "constants.h"
#include "types.h"
#include "ui_panels.h"

struct SimulationTimers {
    float immigrantTimer = 0.0f;
    float adventurerImmigrantTimer = 0.0f;
    float monsterSpawnTimer = 0.0f;
    float autonomousUpgradeTimer = 0.0f;
};

// Advance one world simulation tick (works identically in GUI and headless modes)
void StepWorldSimulation(GameState& gs, UIState& ui, float dt, float timeScale,
                         Snowflake snowflakes[MAX_SNOWFLAKES],
                         SimulationTimers& timers, bool headless);

#endif // SIMULATION_H
