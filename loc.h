#ifndef LOC_H
#define LOC_H

#include "raylib.h"

enum Language {
    LANG_KO = 0,
    LANG_EN = 1
};

Language GetLanguage();
void SetLanguage(Language lang);
void ToggleLanguage();

// Dual-language selector (Korean / English)
const char* TR(const char* ko, const char* en);

// TrueType font lifecycle (Malgun Gothic Regular & Bold with fallback)
void InitUIFonts();
void UnloadUIFonts();
bool AreUIFontsLoaded();

// High-visibility text rendering helpers
void DrawTextUI(const char* text, float x, float y, float fontSize, Color col);
void DrawTextBold(const char* text, float x, float y, float fontSize, Color col);
void DrawTextShadow(const char* text, float x, float y, float fontSize, Color col, bool bold = false);
Vector2 MeasureTextUI(const char* text, float fontSize, bool bold = false);
void DrawTextCentered(const char* text, Rectangle rect, float fontSize, Color col, bool bold = false, bool shadow = true);
void DrawTextPill(const char* text, float centerX, float y, float fontSize, Color textCol, Color bgCol = Color{ 18, 16, 16, 210 });

const char* GetAllKoreanGlyphSeed();

#endif // LOC_H
