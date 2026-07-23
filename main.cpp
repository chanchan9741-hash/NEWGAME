#include "raylib.h"
#include <vector>
#include <string>
#include <cmath>
#include <queue>
#include <algorithm>

// 1. Medieval Building Types
enum BuildingType {
    NONE = 0,
    PEASANT_HUT,
    WATCHTOWER,
    BLACKSMITH,
    ROAD
};

// Building Data Structure
struct Building {
    BuildingType type;
    Color color;
    float spawnTime;
    float height;
};

// NPC (Citizen) Data Structure
struct NPC {
    Vector2 gridPos;
    int targetNodeIndex;
    std::vector<Vector2> path;
    float moveSpeed;
    float walkTimer;
    float idleTimer;
    bool isIdle;
};

// 2. Grid & Screen Constants
const int GRID_SIZE = 40; // 40x40 (1,600 tiles)
const float TILE_WIDTH = 84.0f;
const float TILE_HEIGHT = 42.0f;

const float ORIGIN_X = 0.0f;
const float ORIGIN_Y = 0.0f;

const int SCREEN_WIDTH = 1024;
const int SCREEN_HEIGHT = 768;

// 3. Premium Medieval Palette Colors
const Color COLOR_BG = { 20, 31, 21, 255 };           // Dark Grassland Green
const Color COLOR_PANEL = { 61, 46, 34, 255 };        // Deep Antique Leather Brown
const Color COLOR_BORDER = { 158, 126, 88, 255 };     // Gold/Bronze Trim
const Color COLOR_GRID_LINE = { 35, 48, 36, 255 };    // Grassland Grid Line
const Color COLOR_TEXT_LIGHT = { 247, 238, 220, 255 };// Warm parchment white
const Color COLOR_TEXT_MUTED = { 179, 158, 137, 255 };// Muted copper gray
const Color COLOR_GOLD = { 235, 177, 47, 255 };       // Gold
const Color COLOR_ROAD = { 115, 100, 85, 255 };       // Cobblestone Dirt Road

// Shading Helper for 3D faces
Color GetShadedColor(Color col, float factor) {
    return Color{
        (unsigned char)fmax(0, fmin(255, col.r * factor)),
        (unsigned char)fmax(0, fmin(255, col.g * factor)),
        (unsigned char)fmax(0, fmin(255, col.b * factor)),
        col.a
    };
}

// Convert Grid Coordinate to Isometric World Position
Vector2 GetIsometricPos(float x, float y) {
    return Vector2{
        ORIGIN_X + (x - y) * (TILE_WIDTH / 2.0f),
        ORIGIN_Y + (x + y) * (TILE_HEIGHT / 2.0f)
    };
}

// Convert World Coordinate back to Grid Indices
Vector2 GetCartesianCoords(Vector2 worldPos) {
    float dx = worldPos.x - ORIGIN_X;
    float dy = worldPos.y - ORIGIN_Y;
    
    float x = (dx / (TILE_WIDTH / 2.0f) + dy / (TILE_HEIGHT / 2.0f)) / 2.0f;
    float y = (dy / (TILE_HEIGHT / 2.0f) - dx / (TILE_WIDTH / 2.0f)) / 2.0f;
    
    return Vector2{ x, y };
}

Color GetBuildingBaseColor(BuildingType type) {
    switch (type) {
        case PEASANT_HUT: return Color{ 179, 118, 71, 255 };   // Thatch wood brown
        case WATCHTOWER:  return Color{ 132, 140, 148, 255 };  // Stone gray
        case BLACKSMITH:  return Color{ 189, 57, 57, 255 };    // Forge red
        case ROAD:        return COLOR_ROAD;                    // Cobblestone dirt
        default:          return BLANK;
    }
}

float GetBuildingHeight(BuildingType type) {
    switch (type) {
        case PEASANT_HUT: return 40.0f;
        case WATCHTOWER:  return 85.0f;
        case BLACKSMITH:  return 50.0f;
        case ROAD:        return 0.0f;
        default:          return 0.0f;
    }
}

const char* GetBuildingName(BuildingType type) {
    switch (type) {
        case PEASANT_HUT: return "Peasant Hut";
        case WATCHTOWER:  return "Watchtower";
        case BLACKSMITH:  return "Blacksmith";
        case ROAD:        return "Dirt Road";
        default:          return "None";
    }
}

// Draws flat isometric tile
void DrawIsometricTile(Vector2 pos, Color fillColor, Color outlineColor) {
    float w = TILE_WIDTH / 2.0f;
    float h = TILE_HEIGHT / 2.0f;

    Vector2 top    = { pos.x, pos.y - h };
    Vector2 right  = { pos.x + w, pos.y };
    Vector2 bottom = { pos.x, pos.y + h };
    Vector2 left   = { pos.x - w, pos.y };

    DrawTriangle(left, bottom, right, fillColor);
    DrawTriangle(left, right, top, fillColor);

    DrawLineV(left, bottom, outlineColor);
    DrawLineV(bottom, right, outlineColor);
    DrawLineV(right, top, outlineColor);
    DrawLineV(top, left, outlineColor);
}

// Draws 3D isometric building block with lighting shading
void DrawIsometricBuilding(Vector2 pos, float height, Color baseColor, float scale) {
    float w = (TILE_WIDTH / 2.0f) * 0.85f;
    float h = (TILE_HEIGHT / 2.0f) * 0.85f;
    
    w *= scale;
    h *= scale;
    float currentHeight = height * scale;

    Vector2 bottom_pt = { pos.x, pos.y + h };
    Vector2 left_pt   = { pos.x - w, pos.y };
    Vector2 right_pt  = { pos.x + w, pos.y };
    Vector2 top_pt    = { pos.x, pos.y - h };

    Vector2 r_bottom_pt = { pos.x, pos.y + h - currentHeight };
    Vector2 r_left_pt   = { pos.x - w, pos.y - currentHeight };
    Vector2 r_right_pt  = { pos.x + w, pos.y - currentHeight };
    Vector2 r_top_pt    = { pos.x, pos.y - h - currentHeight };

    Color colorTop   = baseColor;
    Color colorLeft  = GetShadedColor(baseColor, 0.80f);
    Color colorRight = GetShadedColor(baseColor, 0.60f);

    // Left Wall
    DrawTriangle(left_pt, bottom_pt, r_bottom_pt, colorLeft);
    DrawTriangle(left_pt, r_bottom_pt, r_left_pt, colorLeft);

    // Right Wall
    DrawTriangle(bottom_pt, right_pt, r_right_pt, colorRight);
    DrawTriangle(bottom_pt, r_right_pt, r_bottom_pt, colorRight);

    // Top Face
    DrawTriangle(r_left_pt, r_bottom_pt, r_right_pt, colorTop);
    DrawTriangle(r_left_pt, r_right_pt, r_top_pt, colorTop);

    // Outlines
    Color wireframe = Color{ 255, 255, 255, 30 };
    DrawLineV(bottom_pt, left_pt, wireframe);
    DrawLineV(bottom_pt, right_pt, wireframe);
    DrawLineV(bottom_pt, r_bottom_pt, wireframe);
    DrawLineV(left_pt, r_left_pt, wireframe);
    DrawLineV(right_pt, r_right_pt, wireframe);
    
    DrawLineV(r_bottom_pt, r_left_pt, wireframe);
    DrawLineV(r_bottom_pt, r_right_pt, wireframe);
    DrawLineV(r_right_pt, r_top_pt, wireframe);
    DrawLineV(r_top_pt, r_left_pt, wireframe);
}

// Draws a cute little stylized medieval villager (NPC)
void DrawNPC(Vector2 pos, float walkTimer, Color clothingColor) {
    float bob = sinf(walkTimer * 14.0f) * 3.5f; // Bouncing walk animation
    
    // Bottom shadow
    DrawEllipse(pos.x, pos.y + 2, 7, 3, Color{ 0, 0, 0, 60 });
    
    // Body (Tunics)
    DrawRectangleRounded(
        Rectangle{ pos.x - 5, pos.y - 18 - bob, 10, 16 }, 
        0.4f, 4, clothingColor
    );
    
    // Head (Skin tone)
    DrawCircle(pos.x, pos.y - 22 - bob, 4.5f, Color{ 245, 195, 150, 255 });
    
    // Hat
    DrawCircle(pos.x, pos.y - 25 - bob, 2.5f, Color{ 90, 70, 50, 255 });
}

// BFS Pathfinding algorithm: Finds shortest path strictly using ROAD tiles
std::vector<Vector2> FindPathBFS(int startX, int startY, int targetX, int targetY, Building grid[GRID_SIZE][GRID_SIZE]) {
    std::vector<Vector2> path;
    if (startX == targetX && startY == targetY) return path;

    std::queue<std::pair<int, int>> q;
    
    static bool visited[GRID_SIZE][GRID_SIZE];
    static std::pair<int, int> parent[GRID_SIZE][GRID_SIZE];
    
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            visited[y][x] = false;
            parent[y][x] = { -1, -1 };
        }
    }

    q.push({ startX, startY });
    visited[startY][startX] = true;
    bool found = false;

    int dx[4] = { 1, -1, 0, 0 };
    int dy[4] = { 0, 0, 1, -1 };

    while (!q.empty()) {
        auto curr = q.front();
        q.pop();

        if (curr.first == targetX && curr.second == targetY) {
            found = true;
            break;
        }

        for (int i = 0; i < 4; ++i) {
            int nx = curr.first + dx[i];
            int ny = curr.second + dy[i];

            if (nx >= 0 && nx < GRID_SIZE && ny >= 0 && ny < GRID_SIZE) {
                if (!visited[ny][nx]) {
                    bool walkable = (grid[ny][nx].type == ROAD || (nx == targetX && ny == targetY));
                    
                    if (walkable) {
                        visited[ny][nx] = true;
                        parent[ny][nx] = curr;
                        q.push({ nx, ny });
                    }
                }
            }
        }
    }

    if (found) {
        std::pair<int, int> curr = { targetX, targetY };
        while (curr.first != -1 && curr.second != -1) {
            path.push_back(Vector2{ (float)curr.first, (float)curr.second });
            curr = parent[curr.second][curr.first];
        }
        std::reverse(path.begin(), path.end());
    }
    
    return path;
}

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Medieval Keep - Isometric Kingdom Builder");
    SetTargetFPS(60);

    // 1. Initialize Grid (40x40)
    Building grid[GRID_SIZE][GRID_SIZE];
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            grid[y][x] = { NONE, BLANK, 0.0f, 0.0f };
        }
    }

    std::vector<NPC> npcs;
    const int MAX_NPCS = 30;

    // --- Generate Default Pre-Built Medieval Village ---
    int center = GRID_SIZE / 2; // 20
    
    // Create a grand avenue crossing the middle of the realm (vertical axis)
    for (int i = 0; i < GRID_SIZE; ++i) {
        grid[i][center] = { ROAD, GetBuildingBaseColor(ROAD), 0.0f, 0.0f };
    }

    // Place two Peasant Huts adjacent to the grand avenue
    struct SpawnerPos { int x; int y; };
    SpawnerPos hutPositions[2] = {
        { center - 1, center - 2 }, // Left side (19, 18)
        { center + 1, center + 2 }  // Right side (21, 22)
    };

    for (int i = 0; i < 2; ++i) {
        int hx = hutPositions[i].x;
        int hy = hutPositions[i].y;
        grid[hy][hx] = { PEASANT_HUT, GetBuildingBaseColor(PEASANT_HUT), 0.0f, GetBuildingHeight(PEASANT_HUT) };

        // Spawn initial citizens at each home
        NPC defaultNpc;
        defaultNpc.gridPos = Vector2{ (float)hx, (float)hy };
        defaultNpc.targetNodeIndex = 0;
        defaultNpc.moveSpeed = 1.4f;
        defaultNpc.walkTimer = 0.0f;
        defaultNpc.idleTimer = (float)GetRandomValue(5, 15) / 10.0f;
        defaultNpc.isIdle = true;
        npcs.push_back(defaultNpc);
    }

    // 2. Initialize Camera Focus aligned to screen center (panning sidebar removed)
    Camera2D camera = { 0 };
    camera.zoom = 0.9f; 
    camera.rotation = 0.0f;
    camera.offset = Vector2{ SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f }; // Centered
    camera.target = GetIsometricPos((float)center, (float)center);

    BuildingType selectedType = PEASANT_HUT;
    int gold = 1000;
    float goldTimer = 0.0f;

    // Build Menu UI state (Toggled with key B)
    bool showBuildMenu = false;

    // Dimensions of the bottom popup build panel
    const int menuX = 100;
    const int menuY = 580;
    const int menuW = 824;
    const int menuH = 150;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        float time = (float)GetTime();

        // --- 1. Toggle Build Menu with key B ---
        if (IsKeyPressed(KEY_B)) {
            showBuildMenu = !showBuildMenu;
        }

        // --- 2. Camera Controls ---
        float camSpeed = 500.0f * dt;
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    camera.target.y -= camSpeed / camera.zoom;
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  camera.target.y += camSpeed / camera.zoom;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  camera.target.x -= camSpeed / camera.zoom;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) camera.target.x += camSpeed / camera.zoom;

        if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
            Vector2 mouseDelta = GetMouseDelta();
            camera.target.x -= mouseDelta.x / camera.zoom;
            camera.target.y -= mouseDelta.y / camera.zoom;
        }

        float wheelMove = GetMouseWheelMove();
        if (wheelMove != 0.0f) {
            camera.zoom += wheelMove * 0.08f;
            if (camera.zoom < 0.35f) camera.zoom = 0.35f;
            if (camera.zoom > 2.0f)  camera.zoom = 2.0f;
        }

        // --- 3. Resource Collection ---
        goldTimer += dt;
        if (goldTimer >= 1.0f) {
            goldTimer = 0.0f;
            int income = 0;
            for (int y = 0; y < GRID_SIZE; ++y) {
                for (int x = 0; x < GRID_SIZE; ++x) {
                    if (grid[y][x].type == PEASANT_HUT) income += 4;
                    else if (grid[y][x].type == WATCHTOWER) income += 8;
                    else if (grid[y][x].type == BLACKSMITH) income += 22;
                }
            }
            gold += income;
        }

        // Shortcut Selection Keys (Still active for quick swap)
        if (IsKeyPressed(KEY_ONE))   selectedType = PEASANT_HUT;
        if (IsKeyPressed(KEY_TWO))   selectedType = WATCHTOWER;
        if (IsKeyPressed(KEY_THREE)) selectedType = BLACKSMITH;
        if (IsKeyPressed(KEY_FOUR))  selectedType = ROAD;

        // --- 4. NPC AI Pathfinding Updates ---
        for (size_t i = 0; i < npcs.size(); ++i) {
            NPC& npc = npcs[i];

            if (npc.isIdle) {
                npc.idleTimer -= dt;
                
                if (npc.idleTimer <= 0.0f) {
                    std::vector<std::pair<int, int>> roadTiles;
                    for (int y = 0; y < GRID_SIZE; ++y) {
                        for (int x = 0; x < GRID_SIZE; ++x) {
                            if (grid[y][x].type == ROAD) {
                                roadTiles.push_back({ x, y });
                            }
                        }
                    }

                    if (!roadTiles.empty()) {
                        int randIdx = GetRandomValue(0, (int)roadTiles.size() - 1);
                        auto dest = roadTiles[randIdx];

                        int startX = (int)floor(npc.gridPos.x + 0.5f);
                        int startY = (int)floor(npc.gridPos.y + 0.5f);

                        std::vector<Vector2> newPath = FindPathBFS(startX, startY, dest.first, dest.second, grid);
                        
                        if (!newPath.empty()) {
                            npc.path = newPath;
                            npc.targetNodeIndex = 0;
                            npc.isIdle = false;
                        } else {
                            npc.idleTimer = (float)GetRandomValue(10, 30) / 10.0f;
                        }
                    } else {
                        npc.idleTimer = 1.5f;
                    }
                }
            } else {
                if (npc.targetNodeIndex < (int)npc.path.size()) {
                    Vector2 nextNode = npc.path[npc.targetNodeIndex];
                    
                    float dx = nextNode.x - npc.gridPos.x;
                    float dy = nextNode.y - npc.gridPos.y;
                    float dist = sqrtf(dx * dx + dy * dy);

                    npc.walkTimer += dt;

                    if (dist < 0.05f) {
                        npc.gridPos = nextNode;
                        npc.targetNodeIndex++;
                    } else {
                        npc.gridPos.x += (dx / dist) * npc.moveSpeed * dt;
                        npc.gridPos.y += (dy / dist) * npc.moveSpeed * dt;
                    }
                } else {
                    npc.path.clear();
                    npc.isIdle = true;
                    npc.idleTimer = (float)GetRandomValue(10, 30) / 10.0f;
                    npc.walkTimer = 0.0f;
                }
            }
        }

        // --- 5. Interactive UI Check & Input Handling ---
        Vector2 mousePos = GetMousePosition();
        
        // Block interaction if mouse is over top header or bottom menu (if shown)
        bool isHoveringHeader = (mousePos.y <= 90);
        bool isHoveringBottomMenu = (showBuildMenu && 
                                     mousePos.x >= menuX && mousePos.x <= menuX + menuW && 
                                     mousePos.y >= menuY && mousePos.y <= menuY + menuH);
        bool isHoveringUI = isHoveringHeader || isHoveringBottomMenu;
        
        Vector2 worldMouse = GetScreenToWorld2D(mousePos, camera);
        Vector2 cartesian = GetCartesianCoords(worldMouse);
        int gridX = (int)floor(cartesian.x + 0.5f);
        int gridY = (int)floor(cartesian.y + 0.5f);
        
        bool isInsideGrid = (!isHoveringUI && gridX >= 0 && gridX < GRID_SIZE && gridY >= 0 && gridY < GRID_SIZE);

        // Process clicks inside the bottom menu buttons
        if (showBuildMenu && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && isHoveringBottomMenu) {
            BuildingType types[4] = { PEASANT_HUT, WATCHTOWER, BLACKSMITH, ROAD };
            int btnW = 160;
            int btnH = 110;
            int btnGap = 34;
            int startBtnX = menuX + 40;
            int startBtnY = menuY + 20;

            for (int i = 0; i < 4; ++i) {
                int bx = startBtnX + i * (btnW + btnGap);
                int by = startBtnY;

                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)bx, (float)by, (float)btnW, (float)btnH })) {
                    selectedType = types[i];
                }
            }
        }

        // Process build/demolish clicks inside the grid map
        if (isInsideGrid) {
            // Build blueprint
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                int cost = 0;
                if (selectedType == PEASANT_HUT) cost = 100;
                else if (selectedType == WATCHTOWER) cost = 300;
                else if (selectedType == BLACKSMITH) cost = 600;
                else if (selectedType == ROAD)       cost = 10;

                if (grid[gridY][gridX].type == NONE && gold >= cost) {
                    gold -= cost;
                    grid[gridY][gridX] = { 
                        selectedType, 
                        GetBuildingBaseColor(selectedType), 
                        time, 
                        GetBuildingHeight(selectedType) 
                    };

                    // Spawn one citizen at Peasant Hut
                    if (selectedType == PEASANT_HUT && (int)npcs.size() < MAX_NPCS) {
                        NPC newNpc;
                        newNpc.gridPos = Vector2{ (float)gridX, (float)gridY };
                        newNpc.targetNodeIndex = 0;
                        newNpc.moveSpeed = 1.4f;
                        newNpc.walkTimer = 0.0f;
                        newNpc.idleTimer = 1.0f;
                        newNpc.isIdle = true;
                        npcs.push_back(newNpc);
                    }
                }
            }
            // Demolish entity
            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                if (grid[gridY][gridX].type != NONE) {
                    grid[gridY][gridX] = { NONE, BLANK, 0.0f, 0.0f };
                    gold += 50; 
                }
            }
        }

        // --- 6. Draw Rendering ---
        BeginDrawing();
        ClearBackground(COLOR_BG);

        // --- 2D Camera Scope ---
        BeginMode2D(camera);

            // Phase 1: Floor tilemap (40x40 grid rendering)
            for (int y = 0; y < GRID_SIZE; ++y) {
                for (int x = 0; x < GRID_SIZE; ++x) {
                    Vector2 tilePos = GetIsometricPos((float)x, (float)y);
                    
                    if (grid[y][x].type == ROAD) {
                        DrawIsometricTile(tilePos, COLOR_ROAD, COLOR_GRID_LINE);
                    } else {
                        Color floorColor = ((x + y) % 2 == 0) ? Color{ 34, 50, 36, 255 } : Color{ 30, 44, 32, 255 };
                        DrawIsometricTile(tilePos, floorColor, COLOR_GRID_LINE);
                    }
                }
            }

            // Phase 2: Y-Sorted entities rendering (Buildings & NPCs)
            for (int y = 0; y < GRID_SIZE; ++y) {
                for (int x = 0; x < GRID_SIZE; ++x) {
                    Vector2 tilePos = GetIsometricPos((float)x, (float)y);

                    // Render Building Structures
                    if (grid[y][x].type != NONE && grid[y][x].type != ROAD) {
                        float age = time - grid[y][x].spawnTime;
                        float scale = 1.0f;
                        if (grid[y][x].spawnTime > 0.0f && age < 0.25f) {
                            scale = age / 0.25f;
                            scale = sinf(scale * (float)PI / 2.0f);
                        }
                        DrawIsometricBuilding(tilePos, grid[y][x].height, grid[y][x].color, scale);
                    }

                    // Render NPCs sharing coordinate indices
                    for (size_t i = 0; i < npcs.size(); ++i) {
                        int cellX = (int)floor(npcs[i].gridPos.x + 0.5f);
                        int cellY = (int)floor(npcs[i].gridPos.y + 0.5f);

                        if (cellX == x && cellY == y) {
                            Vector2 npcWorldPos = GetIsometricPos(npcs[i].gridPos.x, npcs[i].gridPos.y);
                            Color clothing = (i % 3 == 0) ? Color{ 52, 152, 219, 255 } : 
                                             ((i % 3 == 1) ? Color{ 231, 76, 60, 255 } : Color{ 46, 204, 113, 255 });
                            DrawNPC(npcWorldPos, npcs[i].walkTimer, clothing);
                        }
                    }

                    // Dynamic selection hover rhombus boundaries
                    if (isInsideGrid && gridX == x && gridY == y) {
                        float pulse = 0.5f + 0.3f * sinf(time * 8.0f);
                        Color hoverColor = GetBuildingBaseColor(selectedType);
                        hoverColor.a = (unsigned char)(pulse * 255);

                        DrawIsometricTile(tilePos, Color{ 255, 255, 255, 30 }, hoverColor);
                    }
                }
            }

        EndMode2D();
        // --- 2D Camera Scope End ---

        // --- HUD Panels (Static screen space) ---
        // Header Panel
        DrawRectangle(0, 0, SCREEN_WIDTH, 90, COLOR_PANEL);
        DrawLine(0, 90, SCREEN_WIDTH, 90, COLOR_BORDER);
        DrawText("MEDIEVAL KEEP", 30, 20, 28, COLOR_TEXT_LIGHT);
        DrawText("PRESS [B] TO TOGGLE BOTTOM CONSTRUCTION MENU", 30, 52, 14, COLOR_TEXT_MUTED);

        // Gold Counter
        std::string goldText = "TREASURY: " + std::to_string(gold) + " GOLD";
        DrawText(goldText.c_str(), SCREEN_WIDTH - 320, 32, 22, COLOR_GOLD);

        // Prompt helper bar (Always visible at bottom right)
        DrawRectangle(SCREEN_WIDTH - 240, SCREEN_HEIGHT - 40, 220, 30, Color{ 0, 0, 0, 160 });
        DrawRectangleLines(SCREEN_WIDTH - 240, SCREEN_HEIGHT - 40, 220, 30, COLOR_BORDER);
        DrawText("Press [B] for Build Menu", SCREEN_WIDTH - 215, SCREEN_HEIGHT - 32, 11, COLOR_TEXT_LIGHT);

        // --- Bottom Popup Build Menu ---
        if (showBuildMenu) {
            // Draw Panel Background
            DrawRectangle(menuX, menuY, menuW, menuH, COLOR_PANEL);
            DrawRectangleLinesEx(Rectangle{ (float)menuX, (float)menuY, (float)menuW, (float)menuH }, 2.0f, COLOR_BORDER);

            BuildingType types[4] = { PEASANT_HUT, WATCHTOWER, BLACKSMITH, ROAD };
            int costs[4] = { 100, 300, 600, 10 };
            const char* keyLabels[4] = { "[1]", "[2]", "[3]", "[4]" };
            int btnW = 160;
            int btnH = 110;
            int btnGap = 34;
            int startBtnX = menuX + 40;
            int startBtnY = menuY + 20;

            for (int i = 0; i < 4; ++i) {
                int bx = startBtnX + i * (btnW + btnGap);
                int by = startBtnY;
                bool isCurrent = (selectedType == types[i]);

                // Check mouse hover for UI feedback
                bool isHovered = CheckCollisionPointRec(mousePos, Rectangle{ (float)bx, (float)by, (float)btnW, (float)btnH });

                // Render button base
                Color btnBg = isCurrent ? Color{ 84, 65, 49, 255 } : (isHovered ? Color{ 58, 44, 33, 255 } : Color{ 48, 36, 27, 255 });
                DrawRectangle(bx, by, btnW, btnH, btnBg);
                DrawRectangleLinesEx(
                    Rectangle{ (float)bx, (float)by, (float)btnW, (float)btnH }, 
                    2.0f, 
                    isCurrent ? COLOR_BORDER : COLOR_GRID_LINE
                );

                // Render building thumbnail inside button
                Vector2 previewPos = { (float)bx + 35, (float)by + 55 };
                if (types[i] == ROAD) {
                    DrawIsometricTile(previewPos, COLOR_ROAD, COLOR_GRID_LINE);
                } else {
                    DrawIsometricTile(previewPos, Color{ 34, 50, 36, 120 }, COLOR_GRID_LINE);
                    DrawIsometricBuilding(previewPos, GetBuildingHeight(types[i]) * 0.35f, GetBuildingBaseColor(types[i]), 1.0f);
                }

                // Render text properties
                DrawText(GetBuildingName(types[i]), bx + 10, by + 10, 11, COLOR_TEXT_LIGHT);
                
                std::string costText = std::to_string(costs[i]) + "g";
                DrawText(costText.c_str(), bx + 70, by + 48, 10, COLOR_GOLD);
                
                std::string taxText;
                if (types[i] == ROAD) taxText = "Roadway";
                else taxText = "+" + std::to_string((types[i] == PEASANT_HUT ? 4 : (types[i] == WATCHTOWER ? 8 : 22))) + "g/s";
                DrawText(taxText.c_str(), bx + 70, by + 62, 9, COLOR_TEXT_MUTED);

                DrawText(keyLabels[i], bx + btnW - 25, by + 10, 10, isCurrent ? COLOR_TEXT_LIGHT : COLOR_TEXT_MUTED);
            }
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
