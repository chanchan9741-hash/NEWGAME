#ifndef UI_DRAWERS_H
#define UI_DRAWERS_H

#include "raylib.h"
#include "types.h"
#include "ui_panels.h"
#include <string>

// Shared Minimal Left Info Drawer Geometry & Palette Tokens (Generous 1.32x = 539x681 on 1280x800, 728x919 on 1080p!)
static const int UI_PANEL_X = 14;
static const int UI_PANEL_Y = 52;
static const int UI_PANEL_W = 408;
static const int UI_PANEL_H = 516;
static const float UI_DRAWER_SCALE = 1.32f;

inline Rectangle GetScaledDrawerRect() {
    return Rectangle{ (float)UI_PANEL_X, (float)UI_PANEL_Y, (float)UI_PANEL_W * UI_DRAWER_SCALE, (float)UI_PANEL_H * UI_DRAWER_SCALE };
}
inline Vector2 MapUiToDrawerLocal(Vector2 uiMouse) {
    return Vector2{
        (float)UI_PANEL_X + (uiMouse.x - (float)UI_PANEL_X) / UI_DRAWER_SCALE,
        (float)UI_PANEL_Y + (uiMouse.y - (float)UI_PANEL_Y) / UI_DRAWER_SCALE
    };
}

static const Color UI_COL_HAIRLINE     = { 255, 255, 255, 24 };
static const Color UI_COL_HAIRLINE_HOV = { 255, 255, 255, 52 };
static const Color UI_COL_DIVIDER      = { 255, 255, 255, 15 };
static const Color UI_COL_TRACK        = { 255, 255, 255, 18 };
static const Color UI_COL_DANGER_BG    = { 44, 24, 26, 240 };
static const Color UI_COL_DANGER_HOV   = { 62, 30, 33, 255 };
static const Color UI_COL_DANGER_LINE  = { 204, 92, 96, 110 };

// Shared Minimal UI Primitives
void DrawTextRight(const char* text, float rightX, float y, float fontSize, Color col, bool bold = false);
std::string FitTextToWidth(const std::string& text, float maxW, float fontSize);
void DrawFlatButton(Rectangle r, const char* label, bool hovered, bool active = false,
                    bool danger = false, bool disabled = false, float fontSize = 13.5f,
                    Color accentOverride = Color{ 0, 0, 0, 0 });
void DrawThinBar(Rectangle r, float ratio, Color fillCol);
void DrawDivider(float x, float y, float w);
void DrawKVRow(const char* label, const std::string& val, float x, float y, float w,
               Color valCol = COLOR_TEXT_LIGHT, float fontSize = 13.5f, bool valBold = false,
               Color labelCol = COLOR_TEXT_MUTED);
std::string GetCampaignObjectiveText(const GameState& gs);
bool HasMobilizedTroops(const GameState& gs);

// Left Side Drawer (12 Inspection & Management Panels)
void HandleDrawerInteractions(GameState& gs, UIState& ui, Vector2 mousePos);
void DrawActiveDrawerPanel(const GameState& gs, const UIState& ui, Vector2 mousePos);

#endif // UI_DRAWERS_H
