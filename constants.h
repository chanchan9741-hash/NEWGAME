#ifndef CONSTANTS_H
#define CONSTANTS_H

#include "raylib.h"

// Grid & Screen Settings
const int GRID_SIZE = 40;
const float TILE_WIDTH = 84.0f;
const float TILE_HEIGHT = 42.0f;

const float ORIGIN_X = 0.0f;
const float ORIGIN_Y = 0.0f;

const int SCREEN_WIDTH = 1280;
const int SCREEN_HEIGHT = 800;

// Live viewport dimensions (tracks dynamic resolution & fullscreen; falls back to defaults in headless tests)
inline int GetViewW() { return IsWindowReady() ? GetScreenWidth() : SCREEN_WIDTH; }
inline int GetViewH() { return IsWindowReady() ? GetScreenHeight() : SCREEN_HEIGHT; }

// Global logical UI scale (crisp rlScalef UI scaling across 720p..1440p + Settings preset)
inline float& ActiveUiScaleRef() {
    static float s_uiScale = 1.0f;
    return s_uiScale;
}
inline float GetUiScale() { return ActiveUiScaleRef(); }
inline void SetActiveUiScale(float s) {
    if (s < 0.85f) s = 0.85f;
    if (s > 1.85f) s = 1.85f;
    ActiveUiScaleRef() = s;
}
inline int GetUiW() { return (int)((float)GetViewW() / GetUiScale() + 0.5f); }
inline int GetUiH() { return (int)((float)GetViewH() / GetUiScale() + 0.5f); }
inline Vector2 GetUiMouse(Vector2 rawMouse) {
    float s = GetUiScale();
    return Vector2{ rawMouse.x / s, rawMouse.y / s };
}

// Colorblind High-Contrast Accessibility Mode (T-35: Okabe-Ito Blue/Orange deuteranopia-safe palette)
inline bool& ColorblindModeRef() {
    static bool s_cbMode = false;
    return s_cbMode;
}
inline bool IsColorblindMode() { return ColorblindModeRef(); }
inline void SetColorblindMode(bool enabled) { ColorblindModeRef() = enabled; }

const int MAX_SNOWFLAKES = 60;
const float DAY_DURATION = 360.0f;  // 1 day = 6 real minutes

// Minimal Matte Charcoal & Warm Sand UI Palette
const Color COLOR_BG = { 20, 26, 22, 255 };            // Deep Forest Slate
const Color COLOR_PANEL = { 16, 18, 21, 246 };         // Matte Charcoal Surface
const Color COLOR_PANEL_HEADER = { 23, 25, 29, 250 };  // Subtle Header Surface
const Color COLOR_CARD = { 25, 28, 33, 248 };          // Flat Control Surface
const Color COLOR_CARD_HOVER = { 36, 40, 47, 255 };    // Tactile Hover Surface
const Color COLOR_CARD_ACTIVE = { 42, 41, 36, 255 };   // Quiet Warm Active Fill
const Color COLOR_BORDER = { 255, 255, 255, 28 };      // 1px Subtle Hairline
const Color COLOR_BRASS_DARK = { 255, 255, 255, 16 };  // Quiet Inner Divider
const Color COLOR_OUTLINER_HDR = { 24, 26, 30, 242 };  // Calm Subheader
const Color COLOR_SURPLUS = { 126, 184, 142, 255 };    // Desaturated Sage Green
const Color COLOR_GRID_LINE = { 32, 42, 34, 255 };     // Soft Grassland Grid
const Color COLOR_TEXT_LIGHT = { 236, 234, 228, 255 }; // Warm Off-White Ink
const Color COLOR_TEXT_MUTED = { 156, 162, 170, 255 }; // Crisp Muted Neutral Grey
const Color COLOR_GOLD = { 214, 184, 122, 255 };       // Restrained Warm Sand
const Color COLOR_ROAD = { 112, 100, 86, 255 };        // Cobblestone Road
const Color COLOR_INN = { 110, 74, 146, 255 };         // Muted Inn Plum
const Color COLOR_TAVERN = { 148, 86, 44, 255 };       // Warm Tavern Oak

// Extended World & Semantic Palette (Low-Saturation, Harmonized)
const Color COLOR_WOODCUTTER = { 132, 92, 58, 255 };   // Timber Brown
const Color COLOR_FIREWOOD = { 202, 142, 84, 255 };    // Warm Cedar
const Color COLOR_WARMTH = { 112, 168, 206, 255 };     // Frost Slate Blue
const Color COLOR_DUNGEON = { 84, 42, 76, 255 };       // Dark Dungeon Stone
const Color COLOR_MILITIA = { 186, 76, 76, 255 };      // Muted Crimson
const Color COLOR_DARK_CORE = { 166, 126, 194, 255 };  // Soft Arcane Plum
const Color COLOR_SELECT = { 126, 198, 150, 255 };     // Soft Selection Green

// Status Bar Colors (Calm Semantic Tones)
const Color COLOR_HEALTH = { 204, 92, 96, 255 };       // Muted Terracotta
const Color COLOR_HUNGER = { 212, 146, 86, 255 };      // Warm Ochre
const Color COLOR_SLEEP = { 118, 152, 198, 255 };      // Twilight Blue
const Color COLOR_MOOD = { 126, 184, 142, 255 };       // Calm Sage

// Accessible Semantic Colors (automatically switch to Okabe-Ito Blue/Orange/Yellow in Colorblind Mode)
inline Color GetSemanticGoodColor() {
    return IsColorblindMode() ? Color{ 74, 184, 242, 255 } : COLOR_SURPLUS;
}
inline Color GetSemanticBadColor() {
    return IsColorblindMode() ? Color{ 238, 120, 32, 255 } : COLOR_HEALTH;
}
inline Color GetSemanticWarnColor() {
    return IsColorblindMode() ? Color{ 246, 224, 92, 255 } : COLOR_HUNGER;
}
inline Color GetSemanticAllyColor() {
    return IsColorblindMode() ? Color{ 84, 198, 252, 255 } : COLOR_SELECT;
}
inline Color GetSemanticEnemyColor() {
    return IsColorblindMode() ? Color{ 244, 122, 26, 255 } : Color{ 226, 72, 72, 255 };
}

#endif // CONSTANTS_H
