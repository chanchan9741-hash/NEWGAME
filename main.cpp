#include "raylib.h"
#include <vector>
#include <string>
#include <cmath>

// 건물 타입 정의
enum BuildingType {
    NONE = 0,
    RESIDENTIAL,
    COMMERCIAL,
    INDUSTRIAL
};

// 건물 구조체
struct Building {
    BuildingType type;
    Color color;
    float spawnTime; // 애니메이션용 설치 시간
};

// 메인 게임 상수
const int GRID_SIZE = 10;
const int CELL_SIZE = 52; // 셀 크기
const int GRID_OFFSET_X = 80;
const int GRID_OFFSET_Y = 140;

// 색상 팔레트 (Premium Aesthetics)
const Color COLOR_BG = { 20, 24, 35, 255 };          // 어두운 네이비 백그라운드
const Color COLOR_PANEL = { 30, 37, 54, 255 };       // 패널 배경
const Color COLOR_BORDER = { 52, 63, 89, 255 };      // 경계선 색
const Color COLOR_GRID_LINE = { 40, 48, 68, 255 };   // 격자선 색
const Color COLOR_TEXT_MUTED = { 130, 143, 175, 255 };// 보조 텍스트 색
const Color COLOR_TEXT_LIGHT = { 235, 240, 255, 255 };// 기본 밝은 텍스트

// 건물별 색상 및 이름 정의
Color GetBuildingColor(BuildingType type) {
    switch (type) {
        case RESIDENTIAL: return Color{ 45, 212, 191, 255 }; // 터코이즈/민트
        case COMMERCIAL:  return Color{ 245, 158, 11, 255 }; // 황색/오렌지
        case INDUSTRIAL:  return Color{ 129, 140, 248, 255 };// 퍼플/인디고
        default:          return BLANK;
    }
}

const char* GetBuildingName(BuildingType type) {
    switch (type) {
        case RESIDENTIAL: return "Residential (Zone 1)";
        case COMMERCIAL:  return "Commercial (Zone 2)";
        case INDUSTRIAL:  return "Industrial (Zone 3)";
        default:          return "None";
    }
}

int main() {
    // 1. 윈도우 초기화
    const int screenWidth = 1024;
    const int screenHeight = 768;
    InitWindow(screenWidth, screenHeight, "MetroGrid - 2D City Builder Prototype");
    SetTargetFPS(60);

    // 2. 게임 상태 초기화
    Building grid[GRID_SIZE][GRID_SIZE];
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            grid[y][x] = { NONE, BLANK, 0.0f };
        }
    }

    BuildingType selectedType = RESIDENTIAL;
    int money = 1000;
    float moneyTimer = 0.0f;

    // 3. 메인 게임 루프
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        float time = (float)GetTime();

        // --- 업데이트 로직 ---
        
        // 자원 시뮬레이션: 건물 종류에 따라 돈이 실시간 증가
        moneyTimer += dt;
        if (moneyTimer >= 1.0f) {
            moneyTimer = 0.0f;
            int income = 0;
            for (int y = 0; y < GRID_SIZE; ++y) {
                for (int x = 0; x < GRID_SIZE; ++x) {
                    if (grid[y][x].type == RESIDENTIAL) income += 5;
                    else if (grid[y][x].type == COMMERCIAL) income += 12;
                    else if (grid[y][x].type == INDUSTRIAL) income += 20;
                }
            }
            money += income;
        }

        // 숫자 키로 건물 타입 선택
        if (IsKeyPressed(KEY_ONE))   selectedType = RESIDENTIAL;
        if (IsKeyPressed(KEY_TWO))   selectedType = COMMERCIAL;
        if (IsKeyPressed(KEY_THREE)) selectedType = INDUSTRIAL;

        // 마우스 입력 및 격자 위치 계산
        Vector2 mousePos = GetMousePosition();
        int gridX = (int)((mousePos.x - GRID_OFFSET_X) / CELL_SIZE);
        int gridY = (int)((mousePos.y - GRID_OFFSET_Y) / CELL_SIZE);
        
        bool isInsideGrid = (gridX >= 0 && gridX < GRID_SIZE && gridY >= 0 && gridY < GRID_SIZE);

        if (isInsideGrid) {
            // 좌클릭: 건물 건설
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                int cost = 0;
                if (selectedType == RESIDENTIAL) cost = 100;
                else if (selectedType == COMMERCIAL) cost = 250;
                else if (selectedType == INDUSTRIAL) cost = 500;

                // 이미 동일한 건물이 없고 돈이 충분한 경우 건설
                if (grid[gridY][gridX].type == NONE && money >= cost) {
                    money -= cost;
                    grid[gridY][gridX] = { selectedType, GetBuildingColor(selectedType), time };
                }
            }
            // 우클릭: 건물 철거
            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                if (grid[gridY][gridX].type != NONE) {
                    grid[gridY][gridX] = { NONE, BLANK, 0.0f };
                    // 철거 시 일부 비용 환불
                    money += 50; 
                }
            }
        }

        // --- 그리기 로직 ---
        BeginDrawing();
        ClearBackground(COLOR_BG);

        // 1. 상단 헤더 영역
        DrawRectangle(0, 0, screenWidth, 90, COLOR_PANEL);
        DrawLine(0, 90, screenWidth, 90, COLOR_BORDER);
        
        DrawText("METROGRID", 30, 20, 28, COLOR_TEXT_LIGHT);
        DrawText("2D CITY BUILDER PROTOTYPE", 30, 52, 14, COLOR_TEXT_MUTED);

        // 자원 표시 (우측 상단)
        std::string moneyText = "BUDGET: $" + std::to_string(money);
        DrawText(moneyText.c_str(), screenWidth - 250, 30, 24, Color{ 52, 211, 153, 255 }); // 초록색 하이라이트

        // 2. 바둑판 격자(Grid) 그리기
        // 격자 뒷배경
        DrawRectangle(GRID_OFFSET_X, GRID_OFFSET_Y, GRID_SIZE * CELL_SIZE, GRID_SIZE * CELL_SIZE, Color{ 25, 30, 44, 255 });
        
        // 격자선 그리기
        for (int i = 0; i <= GRID_SIZE; ++i) {
            // 세로선
            DrawLine(GRID_OFFSET_X + i * CELL_SIZE, GRID_OFFSET_Y, 
                     GRID_OFFSET_X + i * CELL_SIZE, GRID_OFFSET_Y + GRID_SIZE * CELL_SIZE, 
                     COLOR_GRID_LINE);
            // 가로선
            DrawLine(GRID_OFFSET_X, GRID_OFFSET_Y + i * CELL_SIZE, 
                     GRID_OFFSET_X + GRID_SIZE * CELL_SIZE, GRID_OFFSET_Y + i * CELL_SIZE, 
                     COLOR_GRID_LINE);
        }

        // 3. 배치된 건물 그리기
        for (int y = 0; y < GRID_SIZE; ++y) {
            for (int x = 0; x < GRID_SIZE; ++x) {
                if (grid[y][x].type != NONE) {
                    int drawX = GRID_OFFSET_X + x * CELL_SIZE;
                    int drawY = GRID_OFFSET_Y + y * CELL_SIZE;
                    
                    // 설치 시점의 애니메이션 스케일 (스무스 팝업 효과)
                    float age = time - grid[y][x].spawnTime;
                    float scale = 1.0f;
                    if (age < 0.2f) {
                        scale = age / 0.2f;
                        // Bounce 효과
                        scale = sinf(scale * (float)PI / 2.0f);
                    }

                    int padding = 4;
                    float width = (CELL_SIZE - padding * 2) * scale;
                    float height = (CELL_SIZE - padding * 2) * scale;
                    float currentOffsetX = (CELL_SIZE - width) / 2.0f;
                    float currentOffsetY = (CELL_SIZE - height) / 2.0f;

                    // 둥근 렉트 건물 렌더링
                    DrawRectangleRounded(
                        Rectangle{ (float)drawX + currentOffsetX, (float)drawY + currentOffsetY, width, height }, 
                        0.25f, 4, grid[y][x].color
                    );

                    // 건물의 내부 그림자/하이라이트 디테일 추가
                    DrawRectangleRoundedLinesEx(
                        Rectangle{ (float)drawX + currentOffsetX, (float)drawY + currentOffsetY, width, height }, 
                        0.25f, 4, 1.0f, Color{ 255, 255, 255, 60 }
                    );
                }
            }
        }

        // 4. 격자 호버링 효과
        if (isInsideGrid) {
            int drawX = GRID_OFFSET_X + gridX * CELL_SIZE;
            int drawY = GRID_OFFSET_Y + gridY * CELL_SIZE;
            
            // 펄싱 투명도 계산
            float pulse = 0.5f + 0.3f * sinf(time * 8.0f);
            Color hoverColor = GetBuildingColor(selectedType);
            hoverColor.a = (unsigned char)(pulse * 255);

            DrawRectangleLinesEx(
                Rectangle{ (float)drawX + 1, (float)drawY + 1, (float)CELL_SIZE - 2, (float)CELL_SIZE - 2 }, 
                2.0f, hoverColor
            );
        }

        // 5. 우측 인포메이션/컨트롤 패널
        int panelX = 640;
        int panelY = 140;
        int panelW = 320;
        int panelH = GRID_SIZE * CELL_SIZE;

        DrawRectangle(panelX, panelY, panelW, panelH, COLOR_PANEL);
        DrawRectangleLinesEx(Rectangle{ (float)panelX, (float)panelY, (float)panelW, (float)panelH }, 1.0f, COLOR_BORDER);

        // 패널 제목
        DrawText("CONSTRUCTION SUITE", panelX + 20, panelY + 25, 18, COLOR_TEXT_LIGHT);
        DrawLine(panelX + 20, panelY + 55, panelX + panelW - 20, panelY + 55, COLOR_BORDER);

        // 건설 도구 선택 버튼 시뮬레이션
        int startBtnY = panelY + 75;
        BuildingType types[3] = { RESIDENTIAL, COMMERCIAL, INDUSTRIAL };
        int costs[3] = { 100, 250, 500 };
        const char* keyLabels[3] = { "[Key 1]", "[Key 2]", "[Key 3]" };

        for (int i = 0; i < 3; ++i) {
            int btnY = startBtnY + i * 85;
            bool isCurrent = (selectedType == types[i]);

            // 버튼 배경
            DrawRectangle(panelX + 20, btnY, panelW - 40, 70, isCurrent ? Color{ 40, 50, 75, 255 } : Color{ 25, 31, 46, 255 });
            DrawRectangleLinesEx(
                Rectangle{ (float)panelX + 20, (float)btnY, (float)panelW - 40, 70.0f }, 
                1.5f, 
                isCurrent ? GetBuildingColor(types[i]) : COLOR_BORDER
            );

            // 건물 색상 심볼
            DrawRectangleRounded(Rectangle{ (float)panelX + 35, (float)btnY + 15, 40, 40 }, 0.2f, 4, GetBuildingColor(types[i]));

            // 건물 정보 텍스트
            DrawText(GetBuildingName(types[i]), panelX + 90, btnY + 15, 14, COLOR_TEXT_LIGHT);
            
            std::string costStr = "Cost: $" + std::to_string(costs[i]);
            DrawText(costStr.c_str(), panelX + 90, btnY + 38, 12, COLOR_TEXT_MUTED);

            // 단축키 표시
            DrawText(keyLabels[i], panelX + panelW - 85, btnY + 27, 12, isCurrent ? COLOR_TEXT_LIGHT : COLOR_TEXT_MUTED);
        }

        // 패널 하단 조작 가이드
        int guideY = panelY + panelH - 100;
        DrawLine(panelX + 20, guideY - 15, panelX + panelW - 20, guideY - 15, COLOR_BORDER);
        DrawText("CONTROLS", panelX + 20, guideY, 12, COLOR_TEXT_LIGHT);
        DrawText("- Left Click: Build selected zone", panelX + 20, guideY + 20, 11, COLOR_TEXT_MUTED);
        DrawText("- Right Click: Demolish zone (+$50)", panelX + 20, guideY + 38, 11, COLOR_TEXT_MUTED);
        DrawText("- Press 1, 2, 3: Change building type", panelX + 20, guideY + 56, 11, COLOR_TEXT_MUTED);

        EndDrawing();
    }

    // 4. 정리
    CloseWindow();

    return 0;
}
