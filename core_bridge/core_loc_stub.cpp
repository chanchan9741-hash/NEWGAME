#include "loc.h"

static Language g_coreLang = LANG_KO;

Language GetLanguage() { return g_coreLang; }
void SetLanguage(Language lang) { g_coreLang = lang; }
void ToggleLanguage() { g_coreLang = (g_coreLang == LANG_KO) ? LANG_EN : LANG_KO; }

const char* TR(const char* ko, const char* en) {
    return (g_coreLang == LANG_KO) ? ko : en;
}

void InitUIFonts() {}
void UnloadUIFonts() {}
bool AreUIFontsLoaded() { return false; }

void DrawTextUI(const char*, float, float, float, Color) {}
void DrawTextBold(const char*, float, float, float, Color) {}
void DrawTextShadow(const char*, float, float, float, Color, bool) {}
Vector2 MeasureTextUI(const char*, float, bool) { return Vector2{ 0.0f, 0.0f }; }
void DrawTextCentered(const char*, Rectangle, float, Color, bool, bool) {}
void DrawTextPill(const char*, float, float, float, Color, Color) {}

const char* GetAllKoreanGlyphSeed() { return ""; }
