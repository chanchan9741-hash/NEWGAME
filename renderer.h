#ifndef RENDERER_H
#define RENDERER_H

#include "raylib.h"
#include "types.h"
#include "constants.h"
#include "ui_panels.h"
#include <string>

void DrawIsometricTile(Vector2 pos, Color fillColor, Color outlineColor);
void DrawIsometricBuilding(Vector2 pos, float height, Color baseColor, float scale);
void DrawHouse(Vector2 pos, int level, float height, Color baseColor, float scale, BackyardType backyard = BACKYARD_NONE);
void DrawWoodcutter(Vector2 pos, float scale);
void DrawBlacksmith(Vector2 pos, float scale, float time);
void DrawWardPylon(Vector2 pos, WardMode mode, float fuel, float scale, float time);
void DrawMemorial(Vector2 pos, int fallenCount, float scale);
void DrawRuins(Vector2 pos, BuildingType bt);
void DrawDungeon(Vector2 pos, const Dungeon& d, float time);
void DrawNPC(const NPC& npc, Vector2 pos, Color clothingColor, bool isBusy, float time);
void DrawSlime(Vector2 pos, float walkTimer);
void DrawWolf(Vector2 pos, float walkTimer);
void DrawOrc(Vector2 pos, float walkTimer);
void DrawDemonKnight(Vector2 pos, float walkTimer);
void DrawDroppedItem(Vector2 pos, ItemType type);
void DrawFormationMarker(Vector2 worldPos, Color col, float time);

// Full World Scene Rendering & Automated UI Screenshot Capture
void RenderWorldScene(const GameState& gs, const UIState& ui, const Camera2D& camera,
                      const Snowflake snowflakes[MAX_SNOWFLAKES],
                      int gridX, int gridY, bool overUI, Vector2 mousePos, float time);
void RunCaptureScreens(const std::string& outDir, GameState& gs, UIState& ui,
                       Camera2D& camera, Snowflake snowflakes[MAX_SNOWFLAKES]);

#endif // RENDERER_H
