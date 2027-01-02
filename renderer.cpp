#include "renderer.h"
#include "assets.h"
#include "config.h"
#include "loc.h"
#include "military.h"
#include "rlgl.h"
#include "settlement_systems.h"
#include "utils.h"
#include "vfx.h"
#include <algorithm>
#include <cmath>
#include <string>

static unsigned int HashTile2D(int x, int y) {
    unsigned int ux = (unsigned int)(x + 1024);
    unsigned int uy = (unsigned int)(y + 1024);
    unsigned int h = (ux * 374761393u) ^ (uy * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static unsigned char ClampByte(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (unsigned char)v;
}

static Color OffsetColor(Color c, int dr, int dg, int db) {
    return Color{ ClampByte((int)c.r + dr), ClampByte((int)c.g + dg), ClampByte((int)c.b + db), c.a };
}

// Organic multi-tone woodland meadow & biome floor palette (replaces rigid checkerboard & harsh red dirt!)
static Color GetOrganicFloorColor(int x, int y, Season season, int territoryLevel, BiomeType biome) {
    bool safe = IsWithinSafeTerritory(x, y, territoryLevel);
    unsigned int h = HashTile2D(x, y);
    float macroWave = sinf((float)x * 0.36f + (float)y * 0.21f) * 0.55f +
                      cosf((float)y * 0.33f - (float)x * 0.27f) * 0.45f; // -1..+1
    int micro = (int)(h % 11u) - 5; // -5..+5
    int shift = (int)(macroWave * 9.0f) + micro;

    Color base = Color{ 82, 124, 68, 255 }; // Spring Heartland Meadow
    if (biome == BIOME_TUNDRA) {
        base = (season == SUMMER) ? Color{ 118, 146, 134, 255 } : Color{ 166, 184, 198, 255 };
    } else if (biome == BIOME_MARSH) {
        base = (season == WINTER) ? Color{ 118, 136, 132, 255 } : Color{ 62, 98, 64, 255 };
    } else if (biome == BIOME_HIGHLANDS) {
        base = (season == WINTER) ? Color{ 158, 172, 184, 255 }
             : (season == AUTUMN ? Color{ 112, 108, 72, 255 } : Color{ 88, 114, 78, 255 });
    } else if (biome == BIOME_ASHLANDS) {
        base = Color{ 78, 68, 66, 255 };
    } else {
        // Heartland seasonal palette
        if (season == SPRING)      base = Color{ 82, 124, 68, 255 };
        else if (season == SUMMER) base = Color{ 88, 134, 66, 255 };
        else if (season == AUTUMN) base = Color{ 122, 112, 64, 255 };
        else                       base = Color{ 172, 188, 202, 255 };
    }

    if (!safe) {
        // Moody pine-moss frontier shadow outside town walls (natural transition instead of harsh red-brown!)
        if (biome == BIOME_ASHLANDS) {
            base = Color{ 52, 44, 46, 255 };
        } else if (season == WINTER || biome == BIOME_TUNDRA) {
            base = Color{ 118, 136, 152, 255 };
        } else if (season == AUTUMN) {
            base = Color{ 76, 74, 48, 255 };
        } else {
            base = Color{ 48, 76, 50, 255 };
        }
        return OffsetColor(base, shift / 2, (int)(shift * 0.75f), shift / 2);
    }

    return OffsetColor(base, (int)(shift * 0.85f), shift, (int)(shift * 0.65f));
}

// Handcrafted isometric paving stones, plaza flagstones, tilled farmland furrows, and micro grass tufts/wildflowers
static void DrawIsoMiniDiamond(Vector2 c, float rx, float ry, Color fill, Color edge) {
    Vector2 t{ c.x, c.y - ry }, r{ c.x + rx, c.y }, b{ c.x, c.y + ry }, l{ c.x - rx, c.y };
    DrawTriangle(l, b, r, fill);
    DrawTriangle(l, r, t, fill);
    DrawLineV(t, r, edge);
    DrawLineV(l, t, edge);
}

static void DrawCompactUnitTag(const char* text, float cx, float cy, Color accent) {
    float fs = 10.5f;
    Vector2 sz = MeasureTextUI(text, fs);
    float pw = sz.x + 15.0f;
    float ph = sz.y + 4.0f;
    Rectangle box{ cx - pw * 0.5f, cy - ph * 0.5f, pw, ph };
    DrawRectangleRounded(box, 0.35f, 4, Color{ 15, 17, 22, 186 });
    DrawRectangleRoundedLinesEx(box, 0.35f, 4, 1.0f, Color{ accent.r, accent.g, accent.b, 145 });
    DrawCircle((int)(box.x + 5.5f), (int)(box.y + ph * 0.5f), 2.3f, accent);
    DrawTextUI(text, box.x + 10.5f, box.y + 2.0f, fs, Color{ 238, 240, 244, 245 });
}

static void DrawOrganicTileDetail(Vector2 pos, int x, int y, BuildingType bt, Season season, BiomeType biome, bool safe) {
    unsigned int h = HashTile2D(x * 3 + 7, y * 5 + 11);
    if (bt == ROAD) {
        // Worn isometric sandstone/limestone pavers aligned with 2:1 axes
        Color stA = OffsetColor(Color{ 148, 142, 128, 220 }, (int)(h % 11u) - 5, (int)(h % 9u) - 4, (int)(h % 7u) - 3);
        Color stB = OffsetColor(Color{ 126, 120, 108, 210 }, (int)((h >> 4) % 9u) - 4, (int)((h >> 4) % 9u) - 4, 0);
        Color hi  = Color{ 184, 178, 164, 95 };
        float j1 = (float)((int)(h % 5u) - 2);
        float j2 = (float)((int)((h >> 5) % 5u) - 2);
        DrawIsoMiniDiamond(Vector2{ pos.x - 10.0f + j1, pos.y - 3.0f }, 9.0f, 4.5f, stA, hi);
        DrawIsoMiniDiamond(Vector2{ pos.x + 10.0f + j2, pos.y + 3.0f }, 9.5f, 4.7f, stA, hi);
        DrawIsoMiniDiamond(Vector2{ pos.x + 4.0f - j1,  pos.y - 6.0f }, 7.5f, 3.8f, stB, hi);
        DrawIsoMiniDiamond(Vector2{ pos.x - 5.0f - j2,  pos.y + 6.0f }, 8.0f, 4.0f, stB, hi);
        if ((h % 3u) == 0u) {
            // Subtle tuft of grass peeking at cobble edge
            DrawRectangle((int)(pos.x - 19.0f), (int)(pos.y + 1.0f), 2, 2, Color{ 78, 118, 64, 175 });
        }
        return;
    }
    if (bt == TOWN_SQUARE) {
        // Fitted limestone courtyard tiles with warm sandstone trim
        float iw = TILE_WIDTH * 0.38f;
        float ih = TILE_HEIGHT * 0.38f;
        Color bev = Color{ 186, 180, 166, 98 };
        DrawLineV(Vector2{ pos.x, pos.y - ih }, Vector2{ pos.x + iw, pos.y }, bev);
        DrawLineV(Vector2{ pos.x + iw, pos.y }, Vector2{ pos.x, pos.y + ih }, bev);
        DrawLineV(Vector2{ pos.x, pos.y + ih }, Vector2{ pos.x - iw, pos.y }, bev);
        DrawLineV(Vector2{ pos.x - iw, pos.y }, Vector2{ pos.x, pos.y - ih }, bev);
        DrawIsoMiniDiamond(Vector2{ pos.x, pos.y }, 14.0f, 7.0f, Color{ 158, 154, 144, 110 }, Color{ 194, 188, 174, 80 });
        if (x == 20 && y == 20) {
            // Central courtyard brass-stone compass medallion
            DrawEllipseLines((int)pos.x, (int)pos.y, 20.0f, 10.0f, Color{ 214, 184, 122, 185 });
            DrawEllipseLines((int)pos.x, (int)pos.y, 12.0f, 6.0f, Color{ 214, 184, 122, 130 });
            DrawEllipse((int)pos.x, (int)pos.y, 5.0f, 2.5f, Color{ 214, 184, 122, 165 });
        }
        return;
    }
    if (bt == FARMLAND) {
        // Neat isometric plowed furrows
        Color fur = Color{ 74, 50, 34, 155 };
        for (int k = -2; k <= 2; ++k) {
            float t = (float)k * 5.2f;
            DrawLineEx(Vector2{ pos.x - 16.0f + t * 0.6f, pos.y - 4.0f + t * 0.65f },
                       Vector2{ pos.x + 10.0f + t * 0.6f, pos.y + 9.0f + t * 0.65f }, 1.6f, fur);
        }
        return;
    }
    if (bt != NONE) return;

    // Micro-foliage on ~34% of empty meadow / wilderness tiles (crisp & uncluttered)
    unsigned int roll = h % 100u;
    if (roll >= 34u) return;

    float jx = (float)((int)((h >> 8) % 27u) - 13);
    float jy = (float)((int)((h >> 13) % 13u) - 6);
    float px = pos.x + jx;
    float py = pos.y + jy;

    if (roll < 20u) {
        // Crisp 3-blade pixel grass tuft
        Color darkG = (season == WINTER || biome == BIOME_TUNDRA) ? Color{ 126, 146, 162, 180 }
                    : (season == AUTUMN ? Color{ 96, 86, 44, 195 }
                                        : (safe ? Color{ 56, 94, 46, 200 } : Color{ 34, 58, 36, 190 }));
        Color liteG = (season == WINTER || biome == BIOME_TUNDRA) ? Color{ 208, 224, 236, 195 }
                    : (season == AUTUMN ? Color{ 166, 138, 66, 205 }
                                        : (safe ? Color{ 118, 166, 88, 210 } : Color{ 68, 108, 66, 195 }));
        DrawLineEx(Vector2{ px, py + 1.0f }, Vector2{ px - 2.5f, py - 3.5f }, 1.5f, darkG);
        DrawLineEx(Vector2{ px, py + 1.0f }, Vector2{ px + 0.5f, py - 4.5f }, 1.5f, liteG);
        DrawLineEx(Vector2{ px, py + 1.0f }, Vector2{ px + 3.0f, py - 3.0f }, 1.5f, darkG);
    } else if (roll < 28u && safe && biome != BIOME_ASHLANDS) {
        // Tiny seasonal wildflower or autumn leaf cluster
        if (season == SPRING || season == SUMMER) {
            Color fl = ((h >> 18) % 3u == 0) ? Color{ 248, 240, 212, 225 }
                     : (((h >> 18) % 3u == 1) ? Color{ 246, 208, 92, 225 } : Color{ 158, 204, 244, 220 });
            DrawRectangle((int)px, (int)py, 2, 2, fl);
            DrawRectangle((int)(px + 4.0f), (int)(py - 2.0f), 2, 2, fl);
            DrawRectangle((int)(px - 3.0f), (int)(py + 2.0f), 2, 2, Color{ 98, 146, 74, 210 });
        } else if (season == AUTUMN) {
            DrawRectangle((int)px, (int)py, 3, 2, Color{ 196, 112, 54, 210 });
            DrawRectangle((int)(px + 4.0f), (int)(py + 2.0f), 2, 2, Color{ 222, 166, 62, 210 });
        } else {
            DrawRectangle((int)px, (int)py, 2, 2, Color{ 232, 244, 255, 180 });
        }
    } else {
        // Smooth tiny frontier pebble
        Color peb = (biome == BIOME_ASHLANDS) ? Color{ 98, 86, 84, 185 } : Color{ 122, 128, 120, 170 };
        DrawEllipse((int)px, (int)py, 3.0f, 1.5f, peb);
        DrawRectangle((int)(px - 1.0f), (int)(py - 1.0f), 2, 1, Color{ 182, 186, 178, 145 });
    }
}

// Soft layered warm radial glow pool (designed for BLEND_ADDITIVE twilight ground/window illumination!)
static void DrawWarmGlowPool(Vector2 center, float rx, float ry, Color col, float intensity) {
    if (intensity <= 0.02f) return;
    Color cOuter = Color{ col.r, col.g, col.b, ClampByte((int)(26.0f * intensity)) };
    Color cMid   = Color{ col.r, col.g, col.b, ClampByte((int)(46.0f * intensity)) };
    Color cCore  = Color{ col.r, col.g, col.b, ClampByte((int)(72.0f * intensity)) };
    DrawEllipse((int)center.x, (int)center.y, rx, ry, cOuter);
    DrawEllipse((int)center.x, (int)center.y, rx * 0.56f, ry * 0.56f, cMid);
    DrawEllipse((int)center.x, (int)center.y, rx * 0.24f, ry * 0.24f, cCore);
}

// Crisp multi-layered pixel-art melee slash arc VFX
static void DrawCombatSlashArc(const SlashVfx& s) {
    float prog = fmaxf(0.0f, fminf(1.0f, s.timer / fmaxf(0.01f, s.duration)));
    float fade = 1.0f - prog;
    float sweepSpan = 108.0f * (0.45f + 0.55f * fminf(1.0f, prog * 2.2f));
    float dirSign = s.flipX ? -1.0f : 1.0f;
    float startDeg = s.angleDeg - dirSign * (sweepSpan * 0.55f) + dirSign * (prog * 34.0f);
    float endDeg   = startDeg + dirSign * sweepSpan;

    const int SEGS = 8;
    float rOuter = s.radius * (0.85f + 0.25f * prog);
    float rInner = rOuter * 0.84f;
    Color outerC = Color{ s.color.r, s.color.g, s.color.b, ClampByte((int)(fade * 140.0f)) };
    Color midC   = Color{ s.color.r, s.color.g, s.color.b, ClampByte((int)(fade * 240.0f)) };
    Color coreC  = Color{ 255, 252, 240, ClampByte((int)(fade * 255.0f)) };

    for (int k = 0; k < SEGS; ++k) {
        float t0 = (float)k / (float)SEGS;
        float t1 = (float)(k + 1) / (float)SEGS;
        float a0 = (startDeg + (endDeg - startDeg) * t0) * (3.14159265f / 180.0f);
        float a1 = (startDeg + (endDeg - startDeg) * t1) * (3.14159265f / 180.0f);
        float thickWeight = sinf(((t0 + t1) * 0.5f) * 3.14159265f); // tapered tips!
        Vector2 p0 = { s.worldPos.x + cosf(a0) * rOuter, s.worldPos.y + sinf(a0) * rOuter * 0.68f };
        Vector2 p1 = { s.worldPos.x + cosf(a1) * rOuter, s.worldPos.y + sinf(a1) * rOuter * 0.68f };
        Vector2 q0 = { s.worldPos.x + cosf(a0) * rInner, s.worldPos.y + sinf(a0) * rInner * 0.68f };
        Vector2 q1 = { s.worldPos.x + cosf(a1) * rInner, s.worldPos.y + sinf(a1) * rInner * 0.68f };
        DrawLineEx(p0, p1, fmaxf(1.2f, 5.5f * thickWeight), outerC);
        DrawLineEx(p0, p1, fmaxf(1.0f, 3.0f * thickWeight), midC);
        DrawLineEx(q0, q1, fmaxf(0.8f, 1.8f * thickWeight), coreC);
    }
}

static bool IsWorldPosVisibleInFog(const GameState& gs, Vector2 worldPos, bool fogPlay) {
    if (!fogPlay) return true;
    Vector2 g = GetCartesianCoords(worldPos);
    int gx = ClampGridCoord((int)floorf(g.x + 0.5f));
    int gy = ClampGridCoord((int)floorf(g.y + 0.5f));
    return IsTileVisible(gs, gx, gy);
}

// Render all living-world particles (chimney smoke, dust, forge embers, woodchips, combat sparks, level-up stars!)
static void DrawWorldParticles(const GameState& gs, bool fogPlay) {
    for (const auto& p : gs.particles) {
        if (fogPlay && !IsWorldPosVisibleInFog(gs, p.worldPos, true)) continue;
        float prog = fmaxf(0.0f, fminf(1.0f, p.timer / fmaxf(0.01f, p.maxTimer)));
        float fade = (p.kind == 0)
            ? (prog < 0.2f ? (prog / 0.2f) : (1.0f - (prog - 0.2f) / 0.8f))
            : (1.0f - prog);
        Color col = p.color;
        col.a = ClampByte((int)((float)p.color.a * fmaxf(0.0f, fade)));
        if (col.a <= 2) continue;

        if (p.kind == 0) {
            // Soft rising chimney smoke / footstep dust puff
            DrawCircle((int)p.worldPos.x, (int)p.worldPos.y, p.size, col);
        } else if (p.kind == 2) {
            // Twinkling 4-point pixel star / ember / level-up sparkle
            float r = p.size * (0.65f + 0.45f * sinf(prog * 12.0f));
            Color halo = Color{ col.r, col.g, col.b, (unsigned char)(col.a / 3) };
            DrawCircle((int)p.worldPos.x, (int)p.worldPos.y, r + 1.8f, halo);
            DrawLineEx(Vector2{ p.worldPos.x - r, p.worldPos.y }, Vector2{ p.worldPos.x + r, p.worldPos.y }, 1.4f, col);
            DrawLineEx(Vector2{ p.worldPos.x, p.worldPos.y - r }, Vector2{ p.worldPos.x, p.worldPos.y + r }, 1.4f, col);
            DrawRectangle((int)p.worldPos.x - 1, (int)p.worldPos.y - 1, 2, 2, Color{ 255, 252, 235, col.a });
        } else {
            // Crisp pixel spark / woodchip / impact square
            int sz = std::max(2, (int)roundf(p.size * (1.0f - prog * 0.35f)));
            DrawRectangle((int)p.worldPos.x - sz / 2, (int)p.worldPos.y - sz / 2, sz, sz, col);
        }
    }
}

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

void DrawIsometricBuilding(Vector2 pos, float height, Color baseColor, float scale) {
    float w = (TILE_WIDTH / 2.0f) * 0.85f * scale;
    float h = (TILE_HEIGHT / 2.0f) * 0.85f * scale;
    float currentHeight = height * scale;

    Vector2 bottom_pt = { pos.x, pos.y + h };
    Vector2 left_pt   = { pos.x - w, pos.y };
    Vector2 right_pt  = { pos.x + w, pos.y };

    Vector2 r_bottom_pt = { pos.x, pos.y + h - currentHeight };
    Vector2 r_left_pt   = { pos.x - w, pos.y - currentHeight };
    Vector2 r_right_pt  = { pos.x + w, pos.y - currentHeight };
    Vector2 r_top_pt    = { pos.x, pos.y - h - currentHeight };

    Color colorTop   = baseColor;
    Color colorLeft  = GetShadedColor(baseColor, 0.80f);
    Color colorRight = GetShadedColor(baseColor, 0.60f);

    DrawTriangle(left_pt, bottom_pt, r_bottom_pt, colorLeft);
    DrawTriangle(left_pt, r_bottom_pt, r_left_pt, colorLeft);

    DrawTriangle(bottom_pt, right_pt, r_right_pt, colorRight);
    DrawTriangle(bottom_pt, r_right_pt, r_bottom_pt, colorRight);

    DrawTriangle(r_left_pt, r_bottom_pt, r_right_pt, colorTop);
    DrawTriangle(r_left_pt, r_right_pt, r_top_pt, colorTop);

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

void DrawHouse(Vector2 pos, int level, float height, Color baseColor, float scale, BackyardType backyard) {
    const GameAssets& as = GetAssets();
    const Texture2D& tex = (level >= 3) ? as.bldHut3 : ((level == 2) ? as.bldHut2 : as.bldHut1);
    float drawW = (level >= 3) ? (TILE_WIDTH * 1.32f) : ((level == 2) ? (TILE_WIDTH * 1.26f) : (TILE_WIDTH * 1.20f));
    if (DrawIsoBuildingSprite(tex, pos, drawW, scale, 2.0f)) {
        if (level >= 2 && backyard != BACKYARD_NONE) {
            Vector2 byPos = { pos.x - 24.0f * scale, pos.y + 8.0f * scale };
            Color bCol = (backyard == BACKYARD_VEGETABLE) ? Color{ 82, 186, 94, 235 }
                       : (backyard == BACKYARD_COOP ? Color{ 212, 162, 82, 235 } : Color{ 255, 145, 42, 235 });
            DrawCircle((int)byPos.x, (int)byPos.y, 4.0f * scale, Color{ 16, 18, 22, 200 });
            DrawCircle((int)byPos.x, (int)byPos.y, 2.8f * scale, bCol);
        }
        return;
    }
    if (level <= 1) {
        DrawIsometricBuilding(pos, height, baseColor, scale);
    } else if (level == 2) {
        DrawIsometricBuilding(pos, 18.0f, Color{ 120, 114, 108, 255 }, scale);
        Vector2 upper = { pos.x, pos.y - 18.0f * scale };
        DrawIsometricBuilding(upper, 34.0f, Color{ 196, 134, 82, 255 }, scale * 0.92f);
        Vector2 chimney = { pos.x + 12.0f * scale, pos.y - 46.0f * scale };
        DrawIsometricBuilding(chimney, 14.0f, Color{ 100, 92, 88, 255 }, 0.25f * scale);
    } else {
        DrawIsometricBuilding(pos, 24.0f, Color{ 130, 125, 120, 255 }, scale);
        Vector2 mid = { pos.x, pos.y - 24.0f * scale };
        DrawIsometricBuilding(mid, 32.0f, Color{ 205, 148, 86, 255 }, scale * 0.9f);
        Vector2 spire = { pos.x, pos.y - 54.0f * scale };
        DrawIsometricBuilding(spire, 20.0f, Color{ 186, 62, 52, 255 }, scale * 0.55f);
    }

    if (level >= 2 && backyard != BACKYARD_NONE) {
        Vector2 byPos = { pos.x - 16.0f * scale, pos.y + 8.0f * scale };
        if (backyard == BACKYARD_VEGETABLE) {
            DrawIsometricBuilding(byPos, 7.0f, Color{ 62, 168, 74, 255 }, 0.34f * scale);
        } else if (backyard == BACKYARD_COOP) {
            DrawIsometricBuilding(byPos, 11.0f, Color{ 192, 142, 72, 255 }, 0.36f * scale);
        } else if (backyard == BACKYARD_HEARTH) {
            DrawIsometricBuilding(byPos, 10.0f, Color{ 98, 92, 92, 255 }, 0.32f * scale);
            DrawCircle((int)byPos.x, (int)(byPos.y - 6.0f * scale), 3.5f * scale, Color{ 255, 145, 42, 235 });
        }
    }
}

void DrawWoodcutter(Vector2 pos, float scale) {
    if (DrawIsoBuildingSprite(GetAssets().bldWoodcutter, pos, TILE_WIDTH * 1.24f, scale, 2.0f)) return;
    DrawIsometricBuilding(pos, 28.0f, COLOR_WOODCUTTER, scale * 0.85f);
    // Stacked firewood logs beside cabin
    Vector2 logPos = { pos.x - 14.0f * scale, pos.y + 4.0f * scale };
    DrawIsometricBuilding(logPos, 9.0f, COLOR_FIREWOOD, 0.35f * scale);
    Vector2 logPos2 = { pos.x + 14.0f * scale, pos.y + 2.0f * scale };
    DrawIsometricBuilding(logPos2, 7.0f, Color{ 112, 74, 38, 255 }, 0.3f * scale);
}

void DrawBlacksmith(Vector2 pos, float scale, float time) {
    if (DrawIsoBuildingSprite(GetAssets().bldBlacksmith, pos, TILE_WIDTH * 1.36f, scale, 2.0f)) {
        float pulse = 0.65f + 0.35f * sinf(time * 7.5f);
        DrawCircle((int)(pos.x + 18.0f * scale), (int)(pos.y - 12.0f * scale), 8.0f * scale,
                   Color{ 255, 138, 36, (unsigned char)(55 * pulse) });
        return;
    }
    DrawIsometricBuilding(pos, 46.0f, Color{ 148, 52, 48, 255 }, scale);
    // Chimney
    Vector2 chim = { pos.x - 10.0f * scale, pos.y - 44.0f * scale };
    DrawIsometricBuilding(chim, 16.0f, Color{ 82, 78, 76, 255 }, 0.28f * scale);
    // Animated ember hearth glow
    float pulse = 0.7f + 0.3f * sinf(time * 8.0f);
    DrawCircle((int)(pos.x + 8.0f * scale), (int)(pos.y - 10.0f * scale), 5.0f * scale,
               Color{ 255, (unsigned char)(130 * pulse), 20, 230 });
}

void DrawWardPylon(Vector2 pos, WardMode mode, float fuel, float scale, float time) {
    if (DrawIsoBuildingSprite(GetAssets().bldWardPylon, pos, TILE_WIDTH * 0.90f, scale, 2.0f,
                              fuel > 0.0f ? WHITE : Color{ 165, 170, 180, 255 })) {
        if (fuel > 0.0f) {
            Color crystalCol = (mode == WARD_THERMAL) ? COLOR_WARMTH
                             : (mode == WARD_SNARE ? COLOR_GOLD : COLOR_DARK_CORE);
            float pulse = 0.6f + 0.4f * sinf(time * 4.5f);
            Color halo = crystalCol;
            halo.a = (unsigned char)(72 * pulse);
            DrawCircle((int)pos.x, (int)(pos.y - 54.0f * scale), 12.0f * scale, halo);
        }
        return;
    }
    // Stepped stone base & slender obelisk shaft
    DrawIsometricBuilding(pos, 12.0f, Color{ 72, 76, 84, 255 }, scale * 0.78f);
    Vector2 shaftPos = { pos.x, pos.y - 12.0f * scale };
    DrawIsometricBuilding(shaftPos, 36.0f, Color{ 56, 60, 70, 255 }, scale * 0.42f);

    bool active = (fuel > 0.0f);
    Color crystalCol = Color{ 96, 100, 108, 220 };
    if (active) {
        if (mode == WARD_THERMAL) crystalCol = COLOR_WARMTH;
        else if (mode == WARD_SNARE) crystalCol = COLOR_GOLD;
        else crystalCol = COLOR_DARK_CORE;
    }
    float bob = active ? sinf(time * 4.5f) * 3.0f : 0.0f;
    float cy = pos.y - 54.0f * scale + bob;
    if (active) {
        Color halo = crystalCol;
        halo.a = 52;
        DrawCircle((int)pos.x, (int)cy, 11.0f * scale, halo);
    }
    DrawTriangle(Vector2{ pos.x, cy - 9.0f * scale }, Vector2{ pos.x - 5.5f * scale, cy }, Vector2{ pos.x + 5.5f * scale, cy }, crystalCol);
    DrawTriangle(Vector2{ pos.x - 5.5f * scale, cy }, Vector2{ pos.x, cy + 9.0f * scale }, Vector2{ pos.x + 5.5f * scale, cy }, GetShadedColor(crystalCol, 0.75f));
}

void DrawMemorial(Vector2 pos, int fallenCount, float scale) {
    if (DrawIsoBuildingSprite(GetAssets().bldMemorial, pos, TILE_WIDTH * 0.92f, scale, 2.0f)) {
        int candles = std::min(5, fallenCount);
        for (int c = 0; c < candles; ++c) {
            float cx = pos.x + ((float)c - (float)(candles - 1) * 0.5f) * 7.5f * scale;
            float cy = pos.y + 4.0f * scale;
            DrawCircle((int)cx, (int)cy, 2.2f * scale, Color{ 255, 204, 82, 235 });
        }
        return;
    }
    DrawIsometricBuilding(pos, 9.0f, Color{ 106, 110, 118, 255 }, scale * 0.85f);
    Vector2 plinth = { pos.x, pos.y - 9.0f * scale };
    DrawIsometricBuilding(plinth, 34.0f, Color{ 162, 166, 174, 255 }, scale * 0.36f);
    Vector2 cap = { pos.x, pos.y - 43.0f * scale };
    DrawTriangle(Vector2{ cap.x, cap.y - 8.0f * scale }, Vector2{ cap.x - 7.0f * scale, cap.y }, Vector2{ cap.x + 7.0f * scale, cap.y }, COLOR_GOLD);
    // Remembrance candles around memorial plinth for fallen heroes
    int candles = std::min(5, fallenCount);
    for (int c = 0; c < candles; ++c) {
        float cx = pos.x + ((float)c - (float)(candles - 1) * 0.5f) * 6.5f * scale;
        float cy = pos.y + 3.0f * scale;
        DrawCircle((int)cx, (int)cy, 2.2f * scale, Color{ 255, 198, 72, 235 });
    }
    if (fallenCount > 0) {
        DrawCircle((int)pos.x, (int)(pos.y - 22.0f * scale), 2.5f * scale, COLOR_GOLD);
    }
}

static void DrawInfirmary(Vector2 pos, float scale, float time) {
    float glow = 0.78f + 0.22f * sinf(time * 4.5f);
    if (DrawIsoBuildingSprite(GetAssets().bldHut2, pos, TILE_WIDTH * 1.14f, scale, 1.0f, Color{ 214, 246, 226, 255 })) {
        // Crisp herbal clinic cross badge mounted cleanly on front gable
        float bx = pos.x;
        float by = pos.y - 34.0f * scale;
        DrawRectangleRounded(Rectangle{ bx - 7.0f * scale, by - 7.0f * scale, 14.0f * scale, 14.0f * scale },
                             0.25f, 4, Color{ 18, 28, 24, 232 });
        DrawRectangleRoundedLinesEx(Rectangle{ bx - 7.0f * scale, by - 7.0f * scale, 14.0f * scale, 14.0f * scale },
                                    0.25f, 4, 1.0f, Color{ 112, 226, 152, 220 });
        Color crossCol = Color{ 112, 238, 156, (unsigned char)(250 * glow) };
        DrawRectangle((int)(bx - 1.5f * scale), (int)(by - 4.5f * scale), (int)(3.0f * scale), (int)(9.0f * scale), crossCol);
        DrawRectangle((int)(bx - 4.5f * scale), (int)(by - 1.5f * scale), (int)(9.0f * scale), (int)(3.0f * scale), crossCol);
        return;
    }
    DrawIsometricBuilding(pos, 28.0f, Color{ 216, 212, 198, 255 }, scale * 0.94f);
    Vector2 roof = { pos.x, pos.y - 28.0f * scale };
    DrawIsometricBuilding(roof, 14.0f, Color{ 78, 134, 102, 255 }, scale * 0.80f);
    Color crossCol = Color{ 104, 226, 148, (unsigned char)(245 * glow) };
    DrawRectangle((int)(pos.x + 5.0f * scale), (int)(pos.y - 20.0f * scale), (int)(3.0f * scale), (int)(11.0f * scale), crossCol);
    DrawRectangle((int)(pos.x + 1.0f * scale), (int)(pos.y - 16.0f * scale), (int)(11.0f * scale), (int)(3.0f * scale), crossCol);
}

static void DrawTavern(Vector2 pos, float scale, float time) {
    if (DrawIsoBuildingSprite(GetAssets().bldTavern, pos, TILE_WIDTH * 1.24f, scale, 2.0f)) {
        (void)time;
        return;
    }
    DrawIsometricBuilding(pos, 32.0f, Color{ 152, 92, 52, 255 }, scale * 0.96f);
    Vector2 roof = { pos.x, pos.y - 32.0f * scale };
    DrawIsometricBuilding(roof, 14.0f, Color{ 118, 52, 42, 255 }, scale * 0.78f);
    float glow = 0.80f + 0.20f * sinf(time * 5.0f);
    DrawRectangle((int)(pos.x - 9.0f * scale), (int)(pos.y - 16.0f * scale), (int)(6.0f * scale), (int)(7.0f * scale),
                  Color{ 255, (unsigned char)(195 * glow), 84, 240 });
    DrawRectangle((int)(pos.x + 3.0f * scale), (int)(pos.y - 16.0f * scale), (int)(6.0f * scale), (int)(7.0f * scale),
                  Color{ 255, (unsigned char)(195 * glow), 84, 240 });
    DrawCircle((int)(pos.x + 14.0f * scale), (int)(pos.y - 22.0f * scale), 3.0f * scale, COLOR_GOLD);
}

static void DrawInn(Vector2 pos, float scale, float time) {
    if (DrawIsoBuildingSprite(GetAssets().bldInn, pos, TILE_WIDTH * 1.26f, scale, 2.0f)) {
        (void)time;
        return;
    }
    DrawIsometricBuilding(pos, 38.0f, Color{ 126, 76, 134, 255 }, scale * 0.98f);
    Vector2 upper = { pos.x, pos.y - 38.0f * scale };
    DrawIsometricBuilding(upper, 16.0f, Color{ 82, 54, 96, 255 }, scale * 0.72f);
    float glow = 0.82f + 0.18f * sinf(time * 4.0f + 1.2f);
    DrawCircle((int)(pos.x - 7.0f * scale), (int)(pos.y - 22.0f * scale), 3.2f * scale, Color{ 255, (unsigned char)(215 * glow), 118, 235 });
    DrawCircle((int)(pos.x + 7.0f * scale), (int)(pos.y - 22.0f * scale), 3.2f * scale, Color{ 255, (unsigned char)(215 * glow), 118, 235 });
}

static void DrawSupplyCaravan(const SupplyCaravan& sc, float time) {
    Vector2 pos = GetIsometricPos(sc.gridPos.x, sc.gridPos.y);
    float bob = sinf(time * 10.0f) * 1.5f;
    DrawEllipse((int)pos.x, (int)pos.y + 2, 16, 6, Color{ 0, 0, 0, 75 });
    // Wooden wagon body & golden supply crates
    DrawRectangleRounded(Rectangle{ pos.x - 12.0f, pos.y - 14.0f - bob, 24.0f, 12.0f }, 0.25f, 3, Color{ 138, 92, 48, 255 });
    DrawRectangleLinesEx(Rectangle{ pos.x - 12.0f, pos.y - 14.0f - bob, 24.0f, 12.0f }, 1.2f, COLOR_GOLD);
    DrawRectangle((int)(pos.x - 8.0f), (int)(pos.y - 20.0f - bob), 7, 7, Color{ 214, 184, 122, 255 });
    DrawRectangle((int)(pos.x + 1.0f), (int)(pos.y - 19.0f - bob), 7, 6, Color{ 82, 168, 108, 255 });
    // Wheels
    DrawCircle((int)(pos.x - 8.0f), (int)(pos.y - 1.0f), 3.5f, Color{ 74, 54, 38, 255 });
    DrawCircle((int)(pos.x + 8.0f), (int)(pos.y - 1.0f), 3.5f, Color{ 74, 54, 38, 255 });
    // HP bar & label
    float hpR = fmaxf(0.0f, fminf(1.0f, sc.hp / fmaxf(1.0f, sc.maxHp)));
    DrawRectangle((int)pos.x - 14, (int)(pos.y - 27.0f - bob), 28, 3, Color{ 26, 20, 20, 230 });
    DrawRectangle((int)pos.x - 14, (int)(pos.y - 27.0f - bob), (int)(28.0f * hpR), 3, sc.ambushed ? COLOR_HEALTH : COLOR_SURPLUS);
    DrawTextPill(sc.ambushed ? TR("마차 피습!", "Caravan Ambush!") : TR("보급 마차", "Supply Cart"),
                 pos.x, pos.y - 38.0f - bob, 11.0f, sc.ambushed ? COLOR_HEALTH : COLOR_GOLD);
}

void DrawRuins(Vector2 pos, BuildingType bt) {
    // Low weathered rubble silhouettes distinct from active buildings
    Color rubble = (bt == FARMLAND) ? Color{ 74, 68, 56, 255 } : Color{ 76, 72, 70, 255 };
    DrawIsometricTile(pos, Color{ 54, 48, 44, 220 }, Color{ 120, 108, 92, 140 });
    DrawIsometricBuilding(Vector2{ pos.x - 10.0f, pos.y + 3.0f }, 12.0f, rubble, 0.42f);
    DrawIsometricBuilding(Vector2{ pos.x + 9.0f, pos.y - 1.0f }, 17.0f, GetShadedColor(rubble, 0.85f), 0.36f);
    DrawIsometricBuilding(Vector2{ pos.x - 1.0f, pos.y + 7.0f }, 7.0f, Color{ 98, 86, 70, 255 }, 0.30f);
    DrawTextPill(TR("폐허", "Ruins"), pos.x, pos.y - 24.0f, 11.0f, COLOR_GOLD, Color{ 18, 20, 23, 210 });
}

void DrawDungeon(Vector2 pos, const Dungeon& d, float time) {
    const GameAssets& as = GetAssets();
    const Texture2D& dTex = (d.tier >= 3) ? as.dngCitadel : ((d.tier == 2) ? as.dngCrypt : as.dngCave);
    if (dTex.id > 0) {
        Color tint = d.cleared ? Color{ 118, 122, 132, 225 } : WHITE;
        float dw = TILE_WIDTH * (d.tier >= 3 ? 1.48f : 1.36f);
        DrawIsoBuildingSprite(dTex, pos, dw, 1.0f, 3.0f, tint);
        float topY = pos.y - dw * 0.86f;
        if (d.cleared) {
            DrawTextPill(TR("정복 완료", "CLEARED"), pos.x, topY - 10.0f, 12.0f, COLOR_MOOD);
            return;
        }
        float barW = 58.0f;
        float pct = fmaxf(0.0f, fminf(1.0f, (d.maxHealth > 0.0f) ? (d.health / d.maxHealth) : 0.0f));
        DrawRectangle((int)(pos.x - barW / 2), (int)(topY - 8.0f), (int)barW, 6, Color{ 20, 14, 18, 230 });
        DrawRectangle((int)(pos.x - barW / 2), (int)(topY - 8.0f), (int)(barW * pct), 6, COLOR_DARK_CORE);
        DrawRectangleLines((int)(pos.x - barW / 2), (int)(topY - 8.0f), (int)barW, 6, COLOR_BORDER);
        std::string lbl = "T" + std::to_string(d.tier) + " " + GetDungeonDisplayName(d);
        DrawTextPill(lbl.c_str(), pos.x, topY - 26.0f, 12.0f, COLOR_TEXT_LIGHT);
        return;
    }

    if (d.cleared) {
        DrawIsometricBuilding(pos, 18.0f, Color{ 70, 68, 74, 255 }, 0.85f);
        DrawTextPill(TR("정복 완료", "CLEARED"), pos.x, pos.y - 34.0f, 12.0f, COLOR_MOOD);
        return;
    }

    float height = 45.0f + d.tier * 14.0f;
    Color stoneCol = (d.tier == 1) ? Color{ 76, 68, 82, 255 }
                   : (d.tier == 2 ? Color{ 68, 42, 78, 255 } : Color{ 84, 24, 36, 255 });
    DrawIsometricBuilding(pos, height, stoneCol, 0.95f);

    float pulse = 0.65f + 0.35f * sinf(time * 5.0f + (float)d.id);
    Color portalCol = (d.tier == 3) ? Color{ 230, 50, 90, (unsigned char)(200 * pulse) }
                                    : Color{ 180, 60, 230, (unsigned char)(200 * pulse) };
    DrawEllipse((int)pos.x, (int)(pos.y - 16.0f), 9.0f, 14.0f, portalCol);

    // Overhead Dungeon HP Bar & Title Pill
    float barW = 58.0f;
    float pct = (d.maxHealth > 0.0f) ? (d.health / d.maxHealth) : 0.0f;
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 1.0f) pct = 1.0f;
    DrawRectangle((int)(pos.x - barW / 2), (int)(pos.y - height - 20.0f), (int)barW, 6, Color{ 20, 14, 18, 230 });
    DrawRectangle((int)(pos.x - barW / 2), (int)(pos.y - height - 20.0f), (int)(barW * pct), 6, COLOR_DARK_CORE);
    DrawRectangleLines((int)(pos.x - barW / 2), (int)(pos.y - height - 20.0f), (int)barW, 6, COLOR_BORDER);
    std::string lbl = "T" + std::to_string(d.tier) + " " + GetDungeonDisplayName(d);
    DrawTextPill(lbl.c_str(), pos.x, pos.y - height - 38.0f, 12.0f, COLOR_TEXT_LIGHT);
}

void DrawNPC(const NPC& npc, Vector2 pos, Color clothingColor, bool isBusy, float time) {
    if (npc.isSelected) {
        float pulse = 12.0f + 2.0f * sinf(time * 9.0f);
        DrawEllipseLines((int)pos.x, (int)pos.y + 2, pulse, pulse * 0.5f, GetSemanticAllyColor());
    }

    if (npc.isSleeping && !HasLoadedAssets()) {
        DrawEllipse((int)pos.x, (int)pos.y + 1, 8, 4, Color{ 0, 0, 0, 50 });
        DrawRectangleRounded(Rectangle{ pos.x - 9, pos.y - 7, 14, 8 }, 0.4f, 4, clothingColor);
        DrawCircle((int)pos.x + 8, (int)pos.y - 3, 4.0f, Color{ 245, 195, 150, 255 });
        DrawCircle((int)pos.x + 9, (int)pos.y - 5, 2.0f, Color{ 90, 70, 50, 255 });
        return;
    }

    if (DrawModularUnitSprite(npc, pos, isBusy, time)) {
        float topY = pos.y - (npc.isLord ? 44.0f : (npc.isAdventurer ? 41.0f : (npc.ageStage == AGE_CHILD ? 28.0f : 38.0f)));
        if (npc.isArrivingImmigrant) {
            DrawTextPill(npc.isAdventurer ? TR("모험가", "Hero") : TR("이주민", "Migrant"),
                         pos.x, topY - 12.0f, 10.5f, npc.isAdventurer ? COLOR_INN : COLOR_SURPLUS, Color{ 16, 18, 22, 232 });
        }
        if (npc.hasFrostbite || npc.warmth < 25.0f) {
            DrawCircleLines((int)pos.x, (int)(topY + 10.0f), 8.5f, COLOR_WARMTH);
        }
        if (npc.illness != ILLNESS_NONE) {
            float iPulse = 0.65f + 0.35f * sinf(time * 7.0f + (float)npc.id);
            DrawCircle((int)(pos.x - 11.0f), (int)(topY + 4.0f), 3.6f, Color{ 232, 84, 88, (unsigned char)(240 * iPulse) });
            DrawCircleLines((int)(pos.x - 11.0f), (int)(topY + 4.0f), 4.8f, Color{ 255, 210, 180, (unsigned char)(200 * iPulse) });
        }
        if (npc.isAdventurer) {
            float advMaxHp = fmaxf(1.0f, GetAdventurerMaxHp(npc));
            if (npc.health < advMaxHp * 0.99f && !npc.isHiredMerc) {
                float hpR = fmaxf(0.0f, fminf(1.0f, npc.health / advMaxHp));
                DrawRectangle((int)pos.x - 10, (int)topY - 4, 20, 3, Color{ 22, 24, 28, 225 });
                DrawRectangle((int)pos.x - 10, (int)topY - 4, (int)(20.0f * hpR), 3,
                              (hpR < 0.35f) ? GetSemanticBadColor() : GetSemanticGoodColor());
            }
        }
        if (npc.enchantType > 0 && npc.weaponTier >= 1) {
            Color encCol = (npc.enchantType == 1) ? Color{ 60, 225, 110, 255 }
                         : (npc.enchantType == 2 ? Color{ 245, 145, 45, 255 }
                                                 : (npc.enchantType == 3 ? Color{ 235, 230, 210, 255 } : COLOR_DARK_CORE));
            DrawCircle((int)(pos.x + 12.0f), (int)(pos.y - 20.0f), 2.5f, encCol);
        }
        if (npc.isMilitia || npc.isHiredMerc || npc.isLord) {
            Color morCol = npc.isLord ? COLOR_GOLD : (npc.isRouting ? GetSemanticBadColor() : (npc.isRetreating ? COLOR_GOLD : GetSemanticAllyColor()));
            float barRatio = npc.isLord ? fmaxf(0.0f, fminf(1.0f, npc.health / 180.0f))
                                        : fmaxf(0.0f, fminf(1.0f, npc.morale / 100.0f));
            DrawRectangle((int)pos.x - 11, (int)topY - 4, 22, 3, Color{ 22, 24, 28, 225 });
            DrawRectangle((int)pos.x - 11, (int)topY - 4, (int)(22.0f * barRatio), 3, morCol);
        }
        return;
    }

    float bob = isBusy ? sinf(npc.walkTimer * 18.0f) * 4.5f : sinf(npc.walkTimer * 14.0f) * 3.5f;
    DrawEllipse((int)pos.x, (int)pos.y + 2, 7, 3, Color{ 0, 0, 0, 60 });
    DrawRectangleRounded(Rectangle{ pos.x - 5, pos.y - 18 - bob, 10, 16 }, 0.4f, 4, clothingColor);
    DrawCircle((int)pos.x, (int)(pos.y - 22 - bob), 4.5f, Color{ 245, 195, 150, 255 });
    DrawCircle((int)pos.x, (int)(pos.y - 25 - bob), 2.5f, Color{ 90, 70, 50, 255 });

    // Armor torso plate indicator
    if (npc.armorTier >= 1) {
        Color armCol = (npc.armorTier >= 2) ? COLOR_DARK_CORE : Color{ 192, 204, 218, 255 };
        DrawRectangleLinesEx(Rectangle{ pos.x - 5.5f, pos.y - 17 - bob, 11, 12 }, 1.5f, armCol);
    }

    // Frostbite / cold warning indicator
    if (npc.hasFrostbite || npc.warmth < 25.0f) {
        DrawCircleLines((int)pos.x, (int)(pos.y - 22 - bob), 7.5f, COLOR_WARMTH);
    }

    // Militia spear & shield
    if (npc.isMilitia) {
        DrawRectangleRounded(Rectangle{ pos.x - 9, pos.y - 16 - bob, 5, 11 }, 0.2f, 2, Color{ 160, 170, 185, 255 });
        Color spearCol = (npc.weaponTier >= 2) ? COLOR_DARK_CORE
                       : (npc.weaponTier == 1 ? Color{ 210, 220, 230, 255 } : Color{ 160, 130, 95, 255 });
        DrawLineEx(Vector2{ pos.x + 6, pos.y - 4 - bob }, Vector2{ pos.x + 6, pos.y - 28 - bob }, 2.0f, spearCol);
    }

    // M4-2: Deployed Protagonist Lord — royal mantle, crown & banner blade
    if (npc.isLord) {
        DrawRectangleRounded(Rectangle{ pos.x - 7, pos.y - 18 - bob, 14, 15 }, 0.35f, 4, Color{ 44, 48, 56, 255 });
        DrawRectangleLinesEx(Rectangle{ pos.x - 7, pos.y - 18 - bob, 14, 15 }, 1.4f, COLOR_GOLD);
        // Minimal 3-point gold crown
        DrawTriangle(Vector2{ pos.x - 4.0f, pos.y - 26.5f - bob }, Vector2{ pos.x - 4.5f, pos.y - 31.0f - bob }, Vector2{ pos.x - 1.5f, pos.y - 27.0f - bob }, COLOR_GOLD);
        DrawTriangle(Vector2{ pos.x - 1.8f, pos.y - 26.8f - bob }, Vector2{ pos.x, pos.y - 32.5f - bob }, Vector2{ pos.x + 1.8f, pos.y - 26.8f - bob }, COLOR_GOLD);
        DrawTriangle(Vector2{ pos.x + 1.5f, pos.y - 27.0f - bob }, Vector2{ pos.x + 4.5f, pos.y - 31.0f - bob }, Vector2{ pos.x + 4.0f, pos.y - 26.5f - bob }, COLOR_GOLD);
        Color bladeCol = (npc.weaponTier >= 2) ? COLOR_DARK_CORE : Color{ 226, 232, 238, 255 };
        DrawLineEx(Vector2{ pos.x + 7, pos.y - 9 - bob }, Vector2{ pos.x + 13, pos.y - 25 - bob }, 2.4f, bladeCol);
        DrawCircle((int)(pos.x + 13), (int)(pos.y - 25 - bob), 2.5f, COLOR_GOLD);
    }

    // Adventurer Distinct Class Gear (Warrior Shield/Helm, Archer Bow, Mage Crystal Staff, Cleric Halo/Scepter)
    if (npc.isAdventurer) {
        Color clsCol = GetAdventurerClassColor(npc.advClass);
        Color featherCol = npc.isHiredMerc ? COLOR_GOLD : clsCol;
        DrawLineEx(Vector2{ pos.x - 6, pos.y - 17 - bob }, Vector2{ pos.x + 6, pos.y - 17 - bob }, 2.0f, clsCol);

        if (npc.advClass == ADV_WARRIOR) {
            // Knight crest helm & steel kite shield
            DrawTriangle(Vector2{ pos.x - 1.0f, pos.y - 26 - bob }, Vector2{ pos.x + 2.0f, pos.y - 32 - bob },
                         Vector2{ pos.x + 4.0f, pos.y - 25 - bob }, featherCol);
            DrawRectangleRounded(Rectangle{ pos.x - 10.5f, pos.y - 17 - bob, 6.5f, 12.0f }, 0.35f, 3, Color{ 96, 126, 162, 255 });
            DrawRectangleLinesEx(Rectangle{ pos.x - 10.5f, pos.y - 17 - bob, 6.5f, 12.0f }, 1.2f,
                                 (npc.archetype == ARCH_PALADIN) ? COLOR_GOLD : Color{ 210, 222, 236, 255 });
            Color bladeCol = (npc.weaponTier >= 2) ? COLOR_DARK_CORE : Color{ 222, 230, 238, 255 };
            DrawLineEx(Vector2{ pos.x + 6, pos.y - 9 - bob }, Vector2{ pos.x + 13, pos.y - 24 - bob }, 2.4f, bladeCol);
            if (npc.enhanceLevel > 0 || npc.namedTrait > 0) {
                DrawCircle((int)(pos.x + 13), (int)(pos.y - 24 - bob), npc.namedTrait > 0 ? 3.0f : 2.2f, COLOR_GOLD);
            }
        } else if (npc.advClass == ADV_ARCHER) {
            // Ranger hood + curved longbow & bowstring
            DrawTriangle(Vector2{ pos.x - 5.5f, pos.y - 22 - bob }, Vector2{ pos.x, pos.y - 29 - bob },
                         Vector2{ pos.x + 5.5f, pos.y - 22 - bob }, Color{ 56, 134, 88, 255 });
            Color bowCol = (npc.weaponTier >= 2) ? COLOR_DARK_CORE : Color{ 196, 146, 86, 255 };
            DrawLineEx(Vector2{ pos.x + 7, pos.y - 22 - bob }, Vector2{ pos.x + 11, pos.y - 14 - bob }, 2.0f, bowCol);
            DrawLineEx(Vector2{ pos.x + 11, pos.y - 14 - bob }, Vector2{ pos.x + 7, pos.y - 6 - bob }, 2.0f, bowCol);
            DrawLineEx(Vector2{ pos.x + 7, pos.y - 22 - bob }, Vector2{ pos.x + 7, pos.y - 6 - bob }, 1.0f, Color{ 225, 225, 225, 200 });
            if (npc.enhanceLevel > 0 || npc.namedTrait > 0) {
                DrawCircle((int)(pos.x + 11), (int)(pos.y - 14 - bob), 2.3f, COLOR_GOLD);
            }
        } else if (npc.advClass == ADV_MAGE) {
            // Pointed wizard hat + glowing crystal orb staff
            DrawTriangle(Vector2{ pos.x - 6.0f, pos.y - 23 - bob }, Vector2{ pos.x + 0.5f, pos.y - 34 - bob },
                         Vector2{ pos.x + 6.0f, pos.y - 23 - bob }, Color{ 126, 76, 198, 255 });
            DrawLineEx(Vector2{ pos.x - 7.5f, pos.y - 23 - bob }, Vector2{ pos.x + 7.5f, pos.y - 23 - bob }, 1.8f, COLOR_GOLD);
            DrawLineEx(Vector2{ pos.x + 7, pos.y - 4 - bob }, Vector2{ pos.x + 9, pos.y - 25 - bob }, 2.0f, Color{ 138, 102, 74, 255 });
            float orbPulse = 2.6f + 0.8f * sinf(time * 7.0f);
            DrawCircle((int)(pos.x + 9), (int)(pos.y - 26 - bob), orbPulse + 1.4f, Color{ 178, 120, 246, 95 });
            DrawCircle((int)(pos.x + 9), (int)(pos.y - 26 - bob), orbPulse, Color{ 212, 168, 255, 255 });
        } else {
            // Cleric radiant halo + golden sanctuary staff
            DrawEllipseLines((int)pos.x, (int)(pos.y - 29 - bob), 5.5f, 2.0f, COLOR_GOLD);
            DrawLineEx(Vector2{ pos.x + 7, pos.y - 4 - bob }, Vector2{ pos.x + 8, pos.y - 25 - bob }, 2.0f, COLOR_GOLD);
            DrawLineEx(Vector2{ pos.x + 5, pos.y - 22 - bob }, Vector2{ pos.x + 11, pos.y - 22 - bob }, 1.8f, COLOR_GOLD);
            DrawCircle((int)(pos.x + 8), (int)(pos.y - 26 - bob), 2.3f, Color{ 255, 242, 186, 255 });
        }

        // Thin adventurer HP bar when injured
        float advMaxHp = fmaxf(1.0f, GetAdventurerMaxHp(npc));
        if (npc.health < advMaxHp * 0.99f && !npc.isHiredMerc) {
            float hpR = fmaxf(0.0f, fminf(1.0f, npc.health / advMaxHp));
            DrawRectangle((int)pos.x - 9, (int)(pos.y - 36 - bob), 18, 3, Color{ 28, 30, 34, 220 });
            DrawRectangle((int)pos.x - 9, (int)(pos.y - 36 - bob), (int)(18.0f * hpR), 3,
                          (hpR < 0.35f) ? GetSemanticBadColor() : GetSemanticGoodColor());
        }
    }

    // M3: Loot Enchantment glow & Military Morale Bar
    if (npc.enchantType > 0 && npc.weaponTier >= 1) {
        Color encCol = (npc.enchantType == 1) ? Color{ 60, 225, 110, 255 }
                     : (npc.enchantType == 2 ? Color{ 245, 145, 45, 255 }
                                             : (npc.enchantType == 3 ? Color{ 235, 230, 210, 255 } : COLOR_DARK_CORE));
        DrawCircle((int)(pos.x + (npc.isAdventurer ? 12.0f : 6.0f)),
                   (int)(pos.y - (npc.isAdventurer ? 22.0f : 28.0f) - bob), 2.8f, encCol);
    }
    if (npc.isMilitia || npc.isHiredMerc || npc.isLord) {
        Color morCol = npc.isLord ? COLOR_GOLD : (npc.isRouting ? GetSemanticBadColor() : (npc.isRetreating ? COLOR_GOLD : GetSemanticAllyColor()));
        float barRatio = npc.isLord ? fmaxf(0.0f, fminf(1.0f, npc.health / 180.0f))
                                    : fmaxf(0.0f, fminf(1.0f, npc.morale / 100.0f));
        DrawRectangle((int)pos.x - 10, (int)(pos.y - 36 - bob), 20, 3, Color{ 28, 30, 34, 220 });
        DrawRectangle((int)pos.x - 10, (int)(pos.y - 36 - bob),
                      (int)(20.0f * barRatio), 3, morCol);
    }
}

void DrawSlime(Vector2 pos, float walkTimer) {
    float bounce = sinf(walkTimer * 12.0f) * 3.0f;
    DrawEllipse((int)pos.x, (int)pos.y + 1, 9, 3, Color{ 0, 0, 0, 45 });
    DrawEllipse((int)pos.x, (int)(pos.y - 4 - bounce), 8, 7, Color{ 0, 230, 115, 200 });
    DrawCircle((int)pos.x - 3, (int)(pos.y - 5 - bounce), 1.2f, Color{ 20, 50, 30, 255 });
    DrawCircle((int)pos.x + 3, (int)(pos.y - 5 - bounce), 1.2f, Color{ 20, 50, 30, 255 });
}

void DrawWolf(Vector2 pos, float walkTimer) {
    float bounce = sinf(walkTimer * 14.0f) * 2.0f;
    DrawEllipse((int)pos.x, (int)pos.y + 1, 10, 4, Color{ 0, 0, 0, 50 });
    DrawRectangleRounded(Rectangle{ pos.x - 8, pos.y - 12 - bounce, 15, 9 }, 0.3f, 4, Color{ 110, 115, 120, 255 });
    DrawTriangle(
        Vector2{ pos.x + 4, pos.y - 15 - bounce },
        Vector2{ pos.x + 10, pos.y - 10 - bounce },
        Vector2{ pos.x + 4, pos.y - 8 - bounce },
        Color{ 90, 95, 100, 255 }
    );
    DrawTriangle(
        Vector2{ pos.x + 2, pos.y - 12 - bounce },
        Vector2{ pos.x + 4, pos.y - 18 - bounce },
        Vector2{ pos.x + 5, pos.y - 12 - bounce },
        Color{ 70, 75, 80, 255 }
    );
}

void DrawOrc(Vector2 pos, float walkTimer) {
    float bounce = sinf(walkTimer * 11.0f) * 2.5f;
    DrawEllipse((int)pos.x, (int)pos.y + 2, 10, 4, Color{ 0, 0, 0, 60 });
    DrawRectangleRounded(Rectangle{ pos.x - 7, pos.y - 21 - bounce, 14, 19 }, 0.3f, 4, Color{ 76, 122, 62, 255 });
    DrawCircle((int)pos.x, (int)(pos.y - 25 - bounce), 5.0f, Color{ 98, 145, 78, 255 });
    DrawLineEx(Vector2{ pos.x + 8, pos.y - 10 - bounce }, Vector2{ pos.x + 10, pos.y - 24 - bounce }, 2.5f, Color{ 150, 150, 160, 255 });
}

void DrawDemonKnight(Vector2 pos, float walkTimer) {
    float bounce = sinf(walkTimer * 10.0f) * 2.0f;
    DrawEllipse((int)pos.x, (int)pos.y + 2, 12, 5, Color{ 0, 0, 0, 75 });
    DrawRectangleRounded(Rectangle{ pos.x - 8, pos.y - 24 - bounce, 16, 22 }, 0.25f, 4, Color{ 120, 26, 38, 255 });
    DrawCircle((int)pos.x, (int)(pos.y - 28 - bounce), 5.5f, Color{ 45, 22, 32, 255 });
    // Horns
    DrawTriangle(Vector2{ pos.x - 6, pos.y - 31 - bounce }, Vector2{ pos.x - 10, pos.y - 38 - bounce }, Vector2{ pos.x - 2, pos.y - 32 - bounce }, COLOR_GOLD);
    DrawTriangle(Vector2{ pos.x + 2, pos.y - 32 - bounce }, Vector2{ pos.x + 10, pos.y - 38 - bounce }, Vector2{ pos.x + 6, pos.y - 31 - bounce }, COLOR_GOLD);
    DrawLineEx(Vector2{ pos.x + 9, pos.y - 8 - bounce }, Vector2{ pos.x + 12, pos.y - 28 - bounce }, 3.0f, COLOR_DARK_CORE);
}

void DrawDroppedItem(Vector2 pos, ItemType type) {
    if (type == ITEM_SLIMEBALL) {
        DrawCircle((int)pos.x, (int)pos.y, 4.0f, Color{ 46, 204, 113, 200 });
        DrawCircle((int)pos.x - 1, (int)pos.y - 1, 1.5f, Color{ 240, 255, 240, 255 });
    } else if (type == ITEM_BONE) {
        DrawLineEx(Vector2{ pos.x - 5, pos.y - 2 }, Vector2{ pos.x + 5, pos.y + 2 }, 2.0f, COLOR_TEXT_LIGHT);
        DrawCircle((int)pos.x - 5, (int)pos.y - 2, 2.0f, COLOR_TEXT_LIGHT);
        DrawCircle((int)pos.x + 5, (int)pos.y + 2, 2.0f, COLOR_TEXT_LIGHT);
    } else if (type == ITEM_LEATHER) {
        DrawRectangleRounded(Rectangle{ pos.x - 5, pos.y - 3, 10, 6 }, 0.3f, 4, Color{ 160, 110, 70, 255 });
        DrawRectangleRoundedLines(Rectangle{ pos.x - 5, pos.y - 3, 10, 6 }, 0.3f, 4, Color{ 90, 50, 30, 255 });
    } else if (type == ITEM_MEAT) {
        DrawEllipse((int)pos.x, (int)pos.y, 4.5f, 2.2f, Color{ 180, 40, 40, 255 });
        DrawCircle((int)pos.x - 1, (int)pos.y - 1, 1.2f, Color{ 245, 245, 245, 255 });
    } else if (type == ITEM_FIREWOOD) {
        DrawRectangleRounded(Rectangle{ pos.x - 5, pos.y - 3, 10, 4 }, 0.2f, 2, COLOR_WOODCUTTER);
        DrawRectangleRounded(Rectangle{ pos.x - 4, pos.y - 6, 8, 3 }, 0.2f, 2, COLOR_FIREWOOD);
    } else if (type == ITEM_DARK_CORE) {
        DrawCircle((int)pos.x, (int)pos.y - 2, 5.0f, COLOR_DARK_CORE);
        DrawCircle((int)pos.x - 1, (int)pos.y - 3, 2.0f, WHITE);
    } else {
        DrawCircle((int)pos.x - 2, (int)pos.y, 2.0f, Color{ 46, 204, 113, 255 });
        DrawCircle((int)pos.x + 2, (int)pos.y, 2.0f, Color{ 39, 174, 96, 255 });
        DrawCircle((int)pos.x, (int)pos.y - 2, 2.0f, Color{ 230, 126, 34, 255 });
    }
}

void DrawFormationMarker(Vector2 worldPos, Color col, float time) {
    float r = 10.0f + 3.0f * sinf(time * 8.0f);
    DrawEllipseLines((int)worldPos.x, (int)worldPos.y, r, r * 0.5f, col);
    DrawCircle((int)worldPos.x, (int)worldPos.y, 2.5f, col);
}

// ============================================================================
// WORLD SCENE RENDERING & SCREENSHOT CAPTURE
// ============================================================================
void RenderWorldScene(const GameState &gs, const UIState &ui,
                             const Camera2D &camera,
                             const Snowflake snowflakes[MAX_SNOWFLAKES],
                             int gridX, int gridY, bool overUI,
                             Vector2 mousePos, float time) {
  BeginMode2D(camera);

  // P0-9 Fix: Pre-collect active Watchtowers & Ward Pylons once before 40x40 heatmap loop (O(N^2) vs O(N^4))
  struct WardCache { float x, y, r; WardMode mode; };
  std::vector<Vector2> wtCache;
  std::vector<WardCache> wardCache;
  float effWtRange = fmaxf(3.0f, GetConfig().combat.watchtower.range - ((gs.currentWeather == WEATHER_BLIZZARD) ? 1.5f : 0.0f));
  if (ui.activeLens == LENS_DEFENSE || ui.activeLens == LENS_WARMTH) {
    for (int ty = 0; ty < GRID_SIZE; ++ty) {
      for (int tx = 0; tx < GRID_SIZE; ++tx) {
        const Building &tb = gs.grid[ty][tx];
        if (tb.isRuined) continue;
        if (tb.type == WATCHTOWER) wtCache.push_back(Vector2{(float)tx, (float)ty});
        else if (tb.type == WARD_PYLON && tb.wardEnabled && tb.wardFuel > 0.0f) {
          wardCache.push_back(WardCache{(float)tx, (float)ty, GetWardEffectiveRadius(gs, tb.wardMode), tb.wardMode});
        }
      }
    }
  }

  // Floor Tilemap — Organic natural meadow, dressed cobble roads, subtle build-only grid, clean safe border
  const Color subtleGrid = (ui.showBuildMenu || ui.activeLens != LENS_NONE)
      ? Color{ 232, 238, 224, 38 }
      : Color{ 16, 24, 18, 14 };
  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      Vector2 tilePos = GetIsometricPos((float)x, (float)y);
      BuildingType bt = gs.grid[y][x].type;
      bool safe = IsWithinSafeTerritory(x, y, gs.territoryLevel);
      unsigned int th = HashTile2D(x, y);
      int roadShift = (int)(th % 9u) - 4;

      if (bt == ROAD) {
        Color roadCol = OffsetColor(Color{ 132, 126, 114, 255 }, roadShift, roadShift, roadShift);
        DrawIsometricTile(tilePos, roadCol, Color{ 82, 78, 68, 44 });
      } else if (bt == TOWN_SQUARE) {
        Color sqCol = OffsetColor(Color{ 148, 144, 134, 255 }, roadShift / 2, roadShift / 2, roadShift / 2);
        DrawIsometricTile(tilePos, sqCol, Color{ 98, 95, 88, 72 });
      } else if (bt == FOREST) {
        Color fFloor = (gs.currentSeason == WINTER || gs.currentBiome == BIOME_TUNDRA)
            ? Color{ 112, 132, 146, 255 }
            : (gs.currentBiome == BIOME_ASHLANDS ? Color{ 48, 42, 42, 255 } : Color{ 42, 68, 42, 255 });
        DrawIsometricTile(tilePos, OffsetColor(fFloor, roadShift / 2, roadShift, roadShift / 2), subtleGrid);
      } else if (bt == FARMLAND) {
        DrawIsometricTile(tilePos, OffsetColor(Color{ 104, 76, 52, 255 }, roadShift, roadShift / 2, 0), subtleGrid);
      } else {
        Color meadow = GetOrganicFloorColor(x, y, gs.currentSeason, gs.territoryLevel, gs.currentBiome);
        DrawIsometricTile(tilePos, meadow, subtleGrid);
      }

      DrawOrganicTileDetail(tilePos, x, y, bt, gs.currentSeason, gs.currentBiome, safe);

      // Subtle safe-territory edge accent so the settlement frontier reads cleanly without harsh grid borders
      if (safe) {
        float hw = TILE_WIDTH * 0.5f;
        float hh = TILE_HEIGHT * 0.5f;
        Color bLine = Color{ 214, 192, 124, 62 };
        if (y == 0 || !IsWithinSafeTerritory(x, y - 1, gs.territoryLevel)) {
          DrawLineEx(Vector2{ tilePos.x, tilePos.y - hh }, Vector2{ tilePos.x + hw, tilePos.y }, 1.5f, bLine);
        }
        if (x == GRID_SIZE - 1 || !IsWithinSafeTerritory(x + 1, y, gs.territoryLevel)) {
          DrawLineEx(Vector2{ tilePos.x + hw, tilePos.y }, Vector2{ tilePos.x, tilePos.y + hh }, 1.5f, bLine);
        }
        if (y == GRID_SIZE - 1 || !IsWithinSafeTerritory(x, y + 1, gs.territoryLevel)) {
          DrawLineEx(Vector2{ tilePos.x, tilePos.y + hh }, Vector2{ tilePos.x - hw, tilePos.y }, 1.5f, bLine);
        }
        if (x == 0 || !IsWithinSafeTerritory(x - 1, y, gs.territoryLevel)) {
          DrawLineEx(Vector2{ tilePos.x - hw, tilePos.y }, Vector2{ tilePos.x, tilePos.y - hh }, 1.5f, bLine);
        }
      }

      // M5-2: 4 Tactical Heatmap Lens Overlays (T-19) — synced with Legend & Hover Diagnostic!
      bool fogPlayTile = (gs.fogEnabled && !ui.devMode && ui.screen == SCREEN_PLAYING);
      uint8_t floorFog = fogPlayTile ? gs.fogGrid[y][x] : 2;
      if (ui.activeLens != LENS_NONE && floorFog >= 1) {
        Color overlay = BLANK;
        const Building &hb = gs.grid[y][x];
        if (ui.activeLens == LENS_WARMTH) {
          bool inThermal = false;
          for (const auto &wc : wardCache) {
            if (wc.mode == WARD_THERMAL && GridDist((float)x, (float)y, wc.x, wc.y) <= wc.r) { inThermal = true; break; }
          }
          if (inThermal) {
            overlay = Color{236, 174, 76, 68};
          } else if (hb.type == PEASANT_HUT && !hb.isRuined) {
            overlay = (hb.level >= 2 && hb.backyard == BACKYARD_HEARTH)
                          ? Color{238, 198, 86, 92}
                          : Color{196, 130, 72, 54};
          } else if (IsWithinSafeTerritory(x, y, gs.territoryLevel)) {
            overlay = (gs.currentSeason == WINTER || gs.currentBiome == BIOME_TUNDRA)
                          ? Color{76, 146, 206, 48}
                          : Color{84, 152, 124, 24};
          }
        } else if (ui.activeLens == LENS_DEFENSE) {
          bool inTower = false;
          for (const auto &wt : wtCache) {
            if (GridDist((float)x, (float)y, wt.x, wt.y) <= effWtRange) { inTower = true; break; }
          }
          bool inWard = false;
          for (const auto &wc : wardCache) {
            if ((wc.mode == WARD_SNARE || wc.mode == WARD_SANCTIFIED) &&
                GridDist((float)x, (float)y, wc.x, wc.y) <= wc.r) { inWard = true; break; }
          }
          bool nearThreat = false;
          for (const auto &mon : gs.monsters) {
            int mgx = ClampGridCoord((int)floorf(mon.gridPos.x + 0.5f));
            int mgy = ClampGridCoord((int)floorf(mon.gridPos.y + 0.5f));
            if (fogPlayTile && !IsTileVisible(gs, mgx, mgy)) continue;
            if (GridDist((float)x, (float)y, mon.gridPos.x, mon.gridPos.y) <= 2.8f) {
              nearThreat = true;
              break;
            }
          }
          if (!nearThreat) {
            for (const auto &dng : gs.dungeons) {
              if (fogPlayTile && !IsTileExplored(gs, dng.x, dng.y)) continue;
              if (!dng.cleared && GridDist((float)x, (float)y, (float)dng.x, (float)dng.y) <= 3.0f) {
                nearThreat = true;
                break;
              }
            }
          }
          if (nearThreat) {
            Color tc = GetSemanticEnemyColor();
            overlay = Color{ tc.r, tc.g, tc.b, 84 };
          } else if (inWard) {
            overlay = Color{156, 98, 214, 58};
          } else if (inTower) {
            overlay = Color{78, 148, 214, 48};
          }
        } else if (ui.activeLens == LENS_WEALTH) {
          if (hb.type == PEASANT_HUT && !hb.isRuined) {
            float fg = GetHouseFamiliesGold(gs, x, y);
            // Synced with Legend: Gold=Rich(200g+), Good=Stable(80g+), Bad=Poor(<80g)
            Color gc = GetSemanticGoodColor();
            Color bc = GetSemanticBadColor();
            overlay = (fg >= 200.0f) ? Color{214, 184, 122, 96}
                    : (fg >= 80.0f ? Color{gc.r, gc.g, gc.b, 92}
                                   : Color{bc.r, bc.g, bc.b, 92});
          } else if (hb.type == TOWN_SQUARE || hb.type == TOWN_HALL) {
            overlay = Color{214, 184, 122, 42};
          }
        } else if (ui.activeLens == LENS_WORK) {
          if ((hb.type == FARMLAND || hb.type == WOODCUTTER || hb.type == BLACKSMITH) && !hb.isRuined) {
            int cw = CountAssignedWorkers(gs, x, y);
            int mw = GetBuildingMaxWorkers(hb);
            // Synced with Legend: Good=Open(working<cap or Growing farm), Gold=Full(cw>=mw), Bad=Idle/Off
            Color gc = GetSemanticGoodColor();
            Color bc = GetSemanticBadColor();
            if (hb.type == FARMLAND && hb.farmState == 1) overlay = Color{gc.r, gc.g, gc.b, 86};
            else if (mw == 0 || cw == 0) overlay = Color{bc.r, bc.g, bc.b, 96};
            else if (cw >= mw) overlay = Color{214, 184, 122, 96};
            else overlay = Color{gc.r, gc.g, gc.b, 96};
          }
        }
        if (overlay.a > 0) {
          DrawIsometricTile(tilePos, overlay, Color{overlay.r, overlay.g, overlay.b, 115});
        }
      }

      // M5-4: 3-Stage Frontier Fog of War floor mist & explored shroud (T-30)
      if (gs.fogEnabled && !ui.devMode && ui.screen == SCREEN_PLAYING) {
        uint8_t fog = gs.fogGrid[y][x];
        if (fog == 0) {
          int mShift = (int)(th % 13u) - 6;
          DrawIsometricTile(tilePos, Color{ 12, 16, 24, ClampByte(198 + mShift) }, Color{ 14, 18, 28, 120 });
        } else if (fog == 1) {
          DrawIsometricTile(tilePos, Color{ 12, 16, 26, 86 }, BLANK);
        }
      }
    }
  }

  // Formation Move Markers, Watchtower Range Ring, Animated Ward Pylon Fields & Deployed Lord Command Aura
  for (int wy = 0; wy < GRID_SIZE; ++wy) {
    for (int wx = 0; wx < GRID_SIZE; ++wx) {
      const Building &wb = gs.grid[wy][wx];
      if (wb.type == WARD_PYLON && !wb.isRuined && wb.wardEnabled && wb.wardFuel > 0.0f) {
        Vector2 wp = GetIsometricPos((float)wx, (float)wy);
        float effR = GetWardEffectiveRadius(gs, wb.wardMode);
        float rx = effR * (TILE_WIDTH * 0.5f);
        float ry = effR * (TILE_HEIGHT * 0.5f);
        bool isSel = (ui.activePanel == PANEL_TILE && ui.selectedTileX == wx && ui.selectedTileY == wy);
        Color wc = (wb.wardMode == WARD_THERMAL) ? COLOR_WARMTH
                 : (wb.wardMode == WARD_SNARE ? COLOR_GOLD : COLOR_DARK_CORE);
        Color fillC = wc; fillC.a = isSel ? 36 : 20;
        Color lineC = wc; lineC.a = isSel ? 170 : 88;
        DrawEllipse((int)wp.x, (int)wp.y, rx, ry, fillC);
        DrawEllipseLines((int)wp.x, (int)wp.y, rx, ry, lineC);
        // Animated expanding rune pulse inside Ward field
        float wPulse = fmodf(time * 0.45f + (float)(wx + wy) * 0.1f, 1.0f);
        Color pCol = wc;
        pCol.a = (unsigned char)((1.0f - wPulse) * 120.0f);
        DrawEllipseLines((int)wp.x, (int)wp.y, rx * (0.35f + 0.65f * wPulse), ry * (0.35f + 0.65f * wPulse), pCol);
      } else if (wb.type == WATCHTOWER && !wb.isRuined &&
                 ui.activePanel == PANEL_TILE && ui.selectedTileX == wx && ui.selectedTileY == wy) {
        Vector2 wp = GetIsometricPos((float)wx, (float)wy);
        float wtR = GetConfig().combat.watchtower.range - ((gs.currentWeather == WEATHER_BLIZZARD) ? 1.5f : 0.0f);
        float rx = wtR * (TILE_WIDTH * 0.5f);
        float ry = wtR * (TILE_HEIGHT * 0.5f);
        DrawEllipse((int)wp.x, (int)wp.y, rx, ry, Color{ 84, 176, 240, 22 });
        DrawEllipseLines((int)wp.x, (int)wp.y, rx, ry, Color{ 84, 176, 240, 145 });
      }
    }
  }
  if (ui.showBuildMenu && ui.selectedType == WATCHTOWER &&
      gridX >= 0 && gridX < GRID_SIZE && gridY >= 0 && gridY < GRID_SIZE) {
    Vector2 wp = GetIsometricPos((float)gridX, (float)gridY);
    float wtR = GetConfig().combat.watchtower.range;
    DrawEllipseLines((int)wp.x, (int)wp.y, wtR * (TILE_WIDTH * 0.5f), wtR * (TILE_HEIGHT * 0.5f), Color{ 84, 176, 240, 130 });
  }
  if (gs.lordDeployed && gs.lordWoundedDays <= 0) {
    int lIdx = FindLordNpcIndex(gs);
    if (lIdx >= 0) {
      Vector2 lp = GetIsometricPos(gs.npcs[lIdx].gridPos.x, gs.npcs[lIdx].gridPos.y);
      float auraTiles = GetConfig().combat.lord.auraRadius;
      float rx = auraTiles * (TILE_WIDTH * 0.5f);
      float ry = auraTiles * (TILE_HEIGHT * 0.5f);
      bool buffOn = (gs.lordSkillBuffTimer > 0.0f);
      float pulse = buffOn ? (1.0f + 0.06f * sinf(time * 8.0f)) : 1.0f;
      DrawEllipse((int)lp.x, (int)lp.y, rx * pulse, ry * pulse,
                  buffOn ? Color{214, 184, 122, 26} : Color{214, 184, 122, 12});
      DrawEllipseLines((int)lp.x, (int)lp.y, rx * pulse, ry * pulse,
                       buffOn ? Color{214, 184, 122, 150} : Color{214, 184, 122, 64});
    }
  }
  bool fogPlayGlobal = (gs.fogEnabled && !ui.devMode && ui.screen == SCREEN_PLAYING);
  for (const auto &n : gs.npcs) {
    if (!n.isSelected || !n.hasManualOrder) continue;
    if (n.orderTargetMonsterId == -1 && n.orderTargetDungeonId == -1) {
      DrawFormationMarker(GetIsometricPos(n.orderPos.x, n.orderPos.y),
                          GetSemanticAllyColor(), time);
    } else if (n.orderTargetMonsterId >= 0) {
      int mIdx = FindMonsterById(gs, n.orderTargetMonsterId);
      if (mIdx >= 0) {
        const Monster &tm = gs.monsters[mIdx];
        int mgx = ClampGridCoord((int)floorf(tm.gridPos.x + 0.5f));
        int mgy = ClampGridCoord((int)floorf(tm.gridPos.y + 0.5f));
        if (!fogPlayGlobal || IsTileVisible(gs, mgx, mgy)) {
          Vector2 tw = GetIsometricPos(tm.gridPos.x, tm.gridPos.y);
          float r = 15.0f + 2.5f * sinf(time * 9.0f);
          Color ec = GetSemanticEnemyColor();
          DrawEllipseLines((int)tw.x, (int)tw.y + 2, r, r * 0.5f, ec);
          DrawLineEx(Vector2{ tw.x - r - 4.0f, tw.y + 2.0f }, Vector2{ tw.x - r + 4.0f, tw.y + 2.0f }, 1.8f, ec);
          DrawLineEx(Vector2{ tw.x + r - 4.0f, tw.y + 2.0f }, Vector2{ tw.x + r + 4.0f, tw.y + 2.0f }, 1.8f, ec);
        }
      }
    } else if (n.orderTargetDungeonId >= 0) {
      int dIdx = FindDungeonById(gs, n.orderTargetDungeonId);
      if (dIdx >= 0 && !gs.dungeons[dIdx].cleared &&
          (!fogPlayGlobal || IsTileExplored(gs, gs.dungeons[dIdx].x, gs.dungeons[dIdx].y))) {
        Vector2 dw = GetIsometricPos((float)gs.dungeons[dIdx].x, (float)gs.dungeons[dIdx].y);
        float r = 24.0f + 3.0f * sinf(time * 8.0f);
        Color ec = GetSemanticEnemyColor();
        DrawEllipseLines((int)dw.x, (int)dw.y, r, r * 0.5f, ec);
      }
    }
  }

  float growthThreshold = gs.researchPlow ? GetConfig().sim.cropGrowthPlow
                                          : GetConfig().sim.cropGrowthBase;

  // Y-Sorted Entities
  for (int y = 0; y < GRID_SIZE; ++y) {
    for (int x = 0; x < GRID_SIZE; ++x) {
      Vector2 tilePos = GetIsometricPos((float)x, (float)y);
      const Building &b = gs.grid[y][x];

      // Selected NPC Ring
      if (ui.activePanel == PANEL_NPC && ui.selectedNpcIndex >= 0 &&
          ui.selectedNpcIndex < (int)gs.npcs.size()) {
        const NPC &sn = gs.npcs[ui.selectedNpcIndex];
        if ((int)floor(sn.gridPos.x + 0.5f) == x &&
            (int)floor(sn.gridPos.y + 0.5f) == y) {
          Vector2 wp = GetIsometricPos(sn.gridPos.x, sn.gridPos.y);
          float br = 13.0f + 2.0f * sinf(time * 10.0f);
          DrawEllipseLines((int)wp.x, (int)wp.y + 2, br, br * 0.5f, COLOR_GOLD);
        }
      }

      // Selected Tile Outline (Tile / House / Workplace)
      if ((ui.activePanel == PANEL_TILE || ui.activePanel == PANEL_HOUSE ||
           ui.activePanel == PANEL_WORKPLACE) &&
          ui.selectedTileX == x && ui.selectedTileY == y) {
        float sp = 0.65f + 0.35f * sinf(time * 8.0f);
        Color selCol = COLOR_GOLD;
        selCol.a = (unsigned char)(sp * 255);
        DrawIsometricTile(tilePos, Color{238, 198, 86, 48}, selCol);
      }

      // Buildings
      float scale = 1.0f;
      if (b.spawnTime > 0.0f && (time - b.spawnTime) < 0.25f) {
        scale = sinf(((time - b.spawnTime) / 0.25f) * (float)PI / 2.0f);
      }
      // Soft ground contact shadows beneath buildings & trees so structures sit firmly grounded
      if (b.type != NONE && b.type != ROAD && b.type != TOWN_SQUARE && b.type != FARMLAND && b.type != FENCE && !b.isRuined) {
        float shRx = (b.type == TOWN_HALL) ? 46.0f : (b.type == FOREST ? 24.0f : 36.0f);
        float shRy = shRx * 0.48f;
        DrawEllipse((int)tilePos.x + 2, (int)tilePos.y + 4, (int)(shRx * scale), (int)(shRy * scale), Color{ 10, 16, 12, 62 });
      }

      if (b.isRuined && b.type != NONE) {
        DrawRuins(tilePos, b.type);
      } else if (b.type == PEASANT_HUT) {
        DrawHouse(tilePos, b.level, b.height, b.color, scale, b.backyard);
      } else if (b.type == WOODCUTTER) {
        DrawWoodcutter(tilePos, scale);
      } else if (b.type == BLACKSMITH) {
        DrawBlacksmith(tilePos, scale, time);
      } else if (b.type == WARD_PYLON) {
        DrawWardPylon(tilePos, b.wardMode, b.wardEnabled ? b.wardFuel : 0.0f, scale, time);
      } else if (b.type == MEMORIAL) {
        DrawMemorial(tilePos, gs.fallenHeroesCount, scale);
      } else if (b.type == INFIRMARY) {
        DrawInfirmary(tilePos, scale, time);
      } else if (b.type == TAVERN) {
        DrawTavern(tilePos, scale, time);
      } else if (b.type == ADVENTURER_LODGING) {
        DrawInn(tilePos, scale, time);
      } else if (b.type == FOREST) {
        const GameAssets& as = GetAssets();
        const Texture2D& tTex = (gs.currentBiome == BIOME_TUNDRA || gs.currentBiome == BIOME_HIGHLANDS)
                                    ? as.treePine
                                    : ((gs.currentBiome == BIOME_MARSH || gs.currentBiome == BIOME_ASHLANDS) ? as.treeSwamp : as.treeOak);
        Color tTint = WHITE;
        if (gs.currentSeason == WINTER || gs.currentBiome == BIOME_TUNDRA) tTint = Color{ 212, 232, 248, 255 };
        else if (gs.currentSeason == AUTUMN) tTint = Color{ 248, 212, 168, 255 };
        else if (gs.currentBiome == BIOME_ASHLANDS) tTint = Color{ 186, 156, 152, 255 };
        if (gs.fogEnabled && !ui.devMode && ui.screen == SCREEN_PLAYING) {
          uint8_t tfog = gs.fogGrid[y][x];
          if (tfog == 0) tTint = Color{ 34, 44, 58, 210 };
          else if (tfog == 1) tTint = Color{ (unsigned char)(tTint.r * 0.62f), (unsigned char)(tTint.g * 0.64f), (unsigned char)(tTint.b * 0.72f), 255 };
        }
        // Gentle organic wind sway on trees (stronger in Rain/Blizzard!)
        float windAmp = (gs.currentWeather == WEATHER_BLIZZARD || gs.currentWeather == WEATHER_RAIN) ? 2.8f : 1.3f;
        float swayX = sinf(time * 1.85f + (float)x * 0.72f + (float)y * 0.54f) * windAmp;
        Vector2 treeAnchor = Vector2{ tilePos.x + swayX * 0.45f, tilePos.y };
        if (!DrawIsoBuildingSprite(tTex, treeAnchor, TILE_WIDTH * 0.92f, 1.0f, -2.0f, tTint)) {
          Color trunkC = (gs.currentBiome == BIOME_ASHLANDS) ? Color{ 56, 48, 46, 255 } : Color{ 101, 67, 33, 255 };
          Color leafC = Color{ 39, 139, 34, 255 };
          if (gs.currentBiome == BIOME_TUNDRA) leafC = Color{ 176, 208, 224, 255 };
          else if (gs.currentBiome == BIOME_MARSH) leafC = Color{ 58, 108, 72, 255 };
          else if (gs.currentBiome == BIOME_HIGHLANDS) leafC = Color{ 82, 114, 78, 255 };
          else if (gs.currentBiome == BIOME_ASHLANDS) leafC = Color{ 78, 52, 54, 255 };
          DrawIsometricBuilding(tilePos, 15.0f, trunkC, 0.6f);
          DrawIsometricBuilding(Vector2{tilePos.x, tilePos.y - 10.0f}, 22.0f, leafC, 1.0f);
        }
      } else if (b.type == TOWN_HALL) {
        const GameAssets& as = GetAssets();
        const Texture2D& thTex = (gs.territoryLevel >= 2 && as.bldTownHall2.id > 0) ? as.bldTownHall2 : as.bldTownHall1;
        if (!DrawIsoBuildingSprite(thTex, tilePos, TILE_WIDTH * 1.54f, scale, 4.0f)) {
          DrawIsometricBuilding(tilePos, 50.0f, Color{120, 120, 120, 255}, 1.0f);
          DrawIsometricBuilding(Vector2{tilePos.x, tilePos.y - 25.0f}, 45.0f,
                                Color{41, 128, 185, 255}, 0.5f);
        }
      } else if (b.type == WATCHTOWER) {
        if (!DrawIsoBuildingSprite(GetAssets().bldWatchtower, tilePos, TILE_WIDTH * 0.94f, scale, 2.0f)) {
          DrawIsometricBuilding(tilePos, b.height, b.color, scale);
        }
      } else if (b.type == FENCE) {
        // Unflipped wall_palisade runs along SW-NE (+Y in GetIsometricPos); flip for NW-SE (+X) runs!
        bool hasX = (x > 0 && gs.grid[y][x - 1].type == FENCE) || (x + 1 < GRID_SIZE && gs.grid[y][x + 1].type == FENCE);
        bool hasY = (y > 0 && gs.grid[y - 1][x].type == FENCE) || (y + 1 < GRID_SIZE && gs.grid[y + 1][x].type == FENCE);
        bool flipFence = (hasX && !hasY);
        if (!DrawIsoBuildingSprite(GetAssets().bldWallPalisade, tilePos, TILE_WIDTH * 0.72f, scale, -2.0f, WHITE, flipFence)) {
          DrawIsometricBuilding(tilePos, b.height, b.color, scale);
        }
        if (b.hp < b.maxHp) {
          float fR = fmaxf(0.0f, fminf(1.0f, b.hp / fmaxf(1.0f, b.maxHp)));
          DrawRectangle((int)tilePos.x - 12, (int)tilePos.y - 36, 24, 3, Color{ 32, 18, 18, 230 });
          DrawRectangle((int)tilePos.x - 12, (int)tilePos.y - 36, (int)(24.0f * fR), 3, GetSemanticBadColor());
        }
      } else if (b.type == TOWN_SQUARE && x == 19 && y == 19) {
        DrawIsoBuildingSprite(GetAssets().bldMarketStall, tilePos, TILE_WIDTH * 1.12f, 1.0f, 1.0f);
      } else if (b.type != NONE && b.type != ROAD && b.type != FARMLAND &&
                 b.type != TOWN_SQUARE) {
        DrawIsometricBuilding(tilePos, b.height, b.color, scale);
      }
      // M6-2: Festive golden lanterns & confetti glow over Town Square during Seasonal Festivals
      if (gs.festivalDaysLeft > 0 && b.type == TOWN_SQUARE && x == 20 && y == 20) {
        for (int fl = 0; fl < 6; ++fl) {
          float ang = time * 1.4f + (float)fl * 1.0472f;
          float fx = tilePos.x + cosf(ang) * 26.0f;
          float fy = tilePos.y - 16.0f + sinf(ang) * 11.0f - fabsf(sinf(time * 3.0f + (float)fl)) * 6.0f;
          Color lc = (fl % 2 == 0) ? COLOR_GOLD : Color{ 255, 168, 92, 235 };
          DrawCircle((int)fx, (int)fy, 3.0f, Color{ lc.r, lc.g, lc.b, 95 });
          DrawCircle((int)fx, (int)fy, 1.6f, lc);
        }
      }

      // Farmland Crops
      if (b.type == FARMLAND && !b.isRuined) {
        const Texture2D& fTex = GetAssets().bldFarm;
        if (fTex.id > 0) {
          Color fTint = (b.farmState == 2) ? WHITE
                      : (b.farmState == 1 ? Color{ 186, 224, 174, 255 } : Color{ 195, 182, 165, 235 });
          DrawIsoBuildingSprite(fTex, tilePos, TILE_WIDTH * 1.12f, scale, 1.0f, fTint);
        } else {
          Vector2 s1 = {tilePos.x - 12, tilePos.y - 2};
          Vector2 s2 = {tilePos.x + 12, tilePos.y + 2};
          Vector2 s3 = {tilePos.x, tilePos.y - 6};
          if (b.farmState == 1) {
            float sh = 6.0f + 14.0f * (b.farmProgress / growthThreshold);
            DrawIsometricBuilding(s1, sh, Color{76, 175, 80, 255}, 0.5f);
            DrawIsometricBuilding(s2, sh, Color{76, 175, 80, 255}, 0.5f);
            DrawIsometricBuilding(s3, sh * 1.2f, Color{46, 125, 50, 255}, 0.5f);
          } else if (b.farmState == 2) {
            DrawIsometricBuilding(s1, 22.0f, Color{241, 196, 15, 255}, 0.6f);
            DrawIsometricBuilding(s2, 22.0f, Color{241, 196, 15, 255}, 0.6f);
            DrawIsometricBuilding(s3, 26.0f, Color{230, 126, 34, 255}, 0.6f);
          }
        }
      }

      // Dungeons (hidden until tile is Explored >= 1 in Fog of War)
      bool fogActivePlay = (gs.fogEnabled && !ui.devMode && ui.screen == SCREEN_PLAYING);
      uint8_t tileFog = fogActivePlay ? gs.fogGrid[y][x] : 2;
      for (const auto &dng : gs.dungeons) {
        if (dng.x == x && dng.y == y) {
          if (tileFog < 1) continue;
          if (ui.activePanel == PANEL_DUNGEON &&
              dng.id == ui.selectedDungeonId) {
            float dp = 0.65f + 0.35f * sinf(time * 8.0f);
            Color dCol = COLOR_GOLD;
            dCol.a = (unsigned char)(dp * 255);
            DrawIsometricTile(tilePos, Color{238, 198, 86, 56}, dCol);
          }
          DrawDungeon(tilePos, dng, time);
        }
      }

      // Dropped Items (visible only in real-time Vision == 2)
      if (tileFog >= 2) {
        for (const auto &di : gs.droppedItems) {
          if (di.active && (int)floor(di.gridPos.x + 0.5f) == x &&
              (int)floor(di.gridPos.y + 0.5f) == y) {
            DrawDroppedItem(GetIsometricPos(di.gridPos.x, di.gridPos.y), di.type);
          }
        }
      }

      // Monsters (visible only in real-time Vision == 2)
      if (tileFog >= 2) {
        for (const auto &mon : gs.monsters) {
          if ((int)floor(mon.gridPos.x + 0.5f) == x &&
              (int)floor(mon.gridPos.y + 0.5f) == y) {
            Vector2 mw = GetIsometricPos(mon.gridPos.x, mon.gridPos.y);
            if (mon.isInvasionRaider) {
              DrawEllipseLines((int)mw.x, (int)mw.y + 2, 13.0f, 6.5f,
                               GetSemanticEnemyColor());
            }
            if (mon.isBoss) {
              DrawEllipseLines((int)mw.x, (int)mw.y + 2, 16.0f, 8.0f, COLOR_GOLD);
              DrawTriangle(Vector2{ mw.x - 5.0f, mw.y - 36.0f }, Vector2{ mw.x, mw.y - 43.0f }, Vector2{ mw.x + 5.0f, mw.y - 36.0f }, COLOR_GOLD);
            }
            if (mon.id == gs.bountyMarkedMonsterId) {
              float bmR = 14.0f + 3.0f * sinf(time * 10.0f);
              DrawEllipseLines((int)mw.x, (int)mw.y + 2, bmR, bmR * 0.5f, COLOR_GOLD);
            }
            if (mon.poisonTimer > 0.0f) {
              DrawCircle((int)mw.x + 7, (int)mw.y - 24, 2.5f, Color{ 62, 232, 118, 225 });
            }
            if (ui.activePanel == PANEL_MONSTER &&
                mon.id == ui.selectedMonsterId) {
              float mr = 15.0f + 2.0f * sinf(time * 10.0f);
              DrawEllipseLines((int)mw.x, (int)mw.y + 2, mr, mr * 0.5f,
                               COLOR_GOLD);
            }
            if (!DrawMonsterSheetSprite(mon, mw, time)) {
              if (mon.type == SLIME)
                DrawSlime(mw, mon.walkTimer);
              else if (mon.type == WOLF)
                DrawWolf(mw, mon.walkTimer);
              else if (mon.type == ORC)
                DrawOrc(mw, mon.walkTimer);
              else
                DrawDemonKnight(mw, mon.walkTimer);
            }
          }
        }
      }

      // NPCs (body sprites stay inside Y-sort for physical roof/building occlusion; tags & emotes draw in post-entity pass!)
      for (size_t i = 0; i < gs.npcs.size(); ++i) {
        const NPC &n = gs.npcs[i];
        if ((int)floor(n.gridPos.x + 0.5f) == x &&
            (int)floor(n.gridPos.y + 0.5f) == y) {
          Vector2 nw = GetIsometricPos(n.gridPos.x, n.gridPos.y);
          Color clothing = (i % 3 == 0)
                               ? Color{52, 152, 219, 255}
                               : (i % 3 == 1 ? Color{231, 76, 60, 255}
                                             : Color{46, 204, 113, 255});
          if (n.isGuard)
            clothing = Color{80, 90, 100, 255};
          if (n.isMilitia)
            clothing = COLOR_MILITIA;
          if (n.isAdventurer)
            clothing = GetAdventurerClassColor(n.advClass);
          if (n.isLord)
            clothing = COLOR_GOLD;

          bool isInsideHouse = (n.isSleeping && (b.type == PEASANT_HUT ||
                                                 b.type == ADVENTURER_LODGING ||
                                                 b.type == TAVERN));
          if (!isInsideHouse) {
            DrawNPC(n, nw, clothing,
                    n.isWorking || n.isForaging || n.isGuarding, time);
          }
        }
      }

      // Hover tile outline & build cost pill (uses resolved building target in Inspect Mode so roof/overlap highlights match exact click!)
      int effHoverX = (!ui.showBuildMenu && ui.hoverInspectTileX >= 0) ? ui.hoverInspectTileX : gridX;
      int effHoverY = (!ui.showBuildMenu && ui.hoverInspectTileY >= 0) ? ui.hoverInspectTileY : gridY;
      bool showTileHover = (ui.showBuildMenu || ui.hoverInspectNpc < 0);
      if (ui.screen == SCREEN_PLAYING && !overUI && !ui.commandMode && showTileHover &&
          effHoverX == x && effHoverY == y) {
        float pulse = 0.5f + 0.3f * sinf(time * 8.0f);
        bool safe = IsWithinSafeTerritory(effHoverX, effHoverY, gs.territoryLevel);
        bool dungeonHere = false;
        for (const auto &dng : gs.dungeons) {
          if (dng.x == effHoverX && dng.y == effHoverY) {
            dungeonHere = true;
            break;
          }
        }
        bool canPlace = safe && b.type == NONE && !dungeonHere;
        Color ol = COLOR_GOLD;
        Color fill = Color{255, 255, 255, 28};
        if (ui.showBuildMenu) {
          ol = canPlace ? GetBuildingColorSafe(ui.selectedType)
                        : Color{219, 68, 85, 255};
          fill = canPlace ? Color{255, 255, 255, 32} : Color{120, 20, 20, 96};
        }
        ol.a = (unsigned char)(pulse * 255);
        DrawIsometricTile(tilePos, fill, ol);
        if (ui.showBuildMenu && b.type == NONE) {
          int bCost = GetBuildingCostSafe(ui.selectedType);
          std::string tip;
          if (!safe) {
            tip = TR("건설 불가 (영토 밖)", "Outside Territory");
          } else if (dungeonHere) {
            tip = TR("건설 불가 (던전 유적)", "Blocked (Dungeon)");
          } else {
            tip = std::string(GetBuildingNameSafe(ui.selectedType)) + " " +
                  std::to_string(bCost) + "g";
          }
          DrawTextPill(tip.c_str(), tilePos.x, tilePos.y - 24.0f, 11.5f,
                       (canPlace && gs.gold >= bCost) ? COLOR_GOLD
                                                      : COLOR_HEALTH,
                       Color{18, 22, 24, 235});
        } else if (b.type == FARMLAND || b.type == WOODCUTTER ||
                   b.type == BLACKSMITH) {
          int cw = CountAssignedWorkers(gs, x, y);
          int mw = GetBuildingMaxWorkers(b);
          std::string wTip = std::string(GetBuildingName(b.type)) + " (" +
                             std::to_string(cw) + "/" + std::to_string(mw) + ")";
          Color wCol = (mw == 0) ? GetSemanticBadColor()
                                 : ((cw >= mw) ? COLOR_GOLD : GetSemanticGoodColor());
          DrawTextPill(wTip.c_str(), tilePos.x, tilePos.y - b.height - 16.0f,
                       11.0f, wCol, Color{18, 22, 24, 235});
        }
      }
    }
  }

  // Physical On-Map Supply Caravan Cart (M4-4 Deep)
  if (gs.activeCaravan.active) {
    DrawSupplyCaravan(gs.activeCaravan, time);
  }

  // Arrows & Arcane/Holy Magic Bolts (aligned with velocity vector, Fog of War culled)
  for (const auto &arr : gs.arrows) {
    if (arr.active) {
      if (fogPlayGlobal && !IsWorldPosVisibleInFog(gs, arr.currentPos, true)) continue;
      float dx = arr.targetWorldPos.x - arr.currentPos.x;
      float dy = arr.targetWorldPos.y - arr.currentPos.y;
      float len = sqrtf(dx * dx + dy * dy);
      float ux = (len > 0.001f) ? (dx / len) : 1.0f;
      float uy = (len > 0.001f) ? (dy / len) : 0.0f;
      if (arr.isMagic) {
        Color mc = arr.tint;
        DrawCircle((int)(arr.currentPos.x - ux * 10.0f), (int)(arr.currentPos.y - uy * 10.0f), 2.5f, Color{ mc.r, mc.g, mc.b, 95 });
        DrawCircle((int)(arr.currentPos.x - ux * 5.0f),  (int)(arr.currentPos.y - uy * 5.0f),  3.8f, Color{ mc.r, mc.g, mc.b, 165 });
        DrawCircle((int)arr.currentPos.x, (int)arr.currentPos.y, 7.0f, Color{ mc.r, mc.g, mc.b, 80 });
        DrawCircle((int)arr.currentPos.x, (int)arr.currentPos.y, 4.2f, mc);
        DrawCircle((int)arr.currentPos.x, (int)arr.currentPos.y, 2.0f, WHITE);
      } else {
        Vector2 tail = {arr.currentPos.x - ux * 10.0f,
                        arr.currentPos.y - uy * 10.0f};
        Vector2 tip = {arr.currentPos.x + ux * 3.0f,
                       arr.currentPos.y + uy * 3.0f};
        DrawLineEx(tail, tip, 2.0f, Color{ 168, 128, 84, 255 });
        DrawCircle((int)tail.x, (int)tail.y, 1.6f, Color{ 235, 232, 224, 225 });
        DrawCircle((int)tip.x, (int)tip.y, 2.0f, Color{ 226, 234, 242, 255 });
      }
    }
  }

  // Crisp Melee Slash Arcs & Living World Particles (Fog of War culled)
  for (const auto &sl : gs.slashes) {
    if (fogPlayGlobal && !IsWorldPosVisibleInFog(gs, sl.worldPos, true)) continue;
    DrawCombatSlashArc(sl);
  }
  DrawWorldParticles(gs, fogPlayGlobal);

  // M5-1 Active Class Skill Isometric World VFX Rings (Fog of War culled)
  for (const auto &fx : gs.worldEffects) {
    int fgx = ClampGridCoord((int)floorf(fx.gridPos.x + 0.5f));
    int fgy = ClampGridCoord((int)floorf(fx.gridPos.y + 0.5f));
    if (fogPlayGlobal && !IsTileVisible(gs, fgx, fgy)) continue;
    float prog = fmaxf(0.0f, fminf(1.0f, fx.timer / fmaxf(0.01f, fx.duration)));
    float curR = fmaxf(0.4f, fx.maxRadius * (0.28f + 0.72f * prog));
    Vector2 cPos = GetIsometricPos(fx.gridPos.x, fx.gridPos.y);
    float rx = curR * (TILE_WIDTH * 0.5f);
    float ry = curR * (TILE_HEIGHT * 0.5f);
    float fade = fmaxf(0.0f, 1.0f - prog);
    Color fillC = fx.color;
    fillC.a = (unsigned char)(fade * 58.0f);
    Color ringC = fx.color;
    ringC.a = (unsigned char)(fade * 235.0f);
    DrawEllipse((int)cPos.x, (int)cPos.y, rx, ry, fillC);
    DrawEllipseLines((int)cPos.x, (int)cPos.y, rx, ry, ringC);
    DrawEllipseLines((int)cPos.x, (int)cPos.y, rx * 0.68f, ry * 0.68f, ringC);
    if (fx.style == 1) {
      // Sanctuary golden cross pulse
      DrawLineEx(Vector2{ cPos.x - 10.0f, cPos.y - 12.0f }, Vector2{ cPos.x + 10.0f, cPos.y - 12.0f }, 2.4f, ringC);
      DrawLineEx(Vector2{ cPos.x, cPos.y - 22.0f }, Vector2{ cPos.x, cPos.y - 2.0f }, 2.4f, ringC);
    } else if (fx.style == 2) {
      // Arrow volley / siege burst rays
      for (int s = 0; s < 4; ++s) {
        float ang = s * 1.5708f + prog * 0.8f;
        DrawLineEx(Vector2{ cPos.x + cosf(ang) * rx * 0.35f, cPos.y + sinf(ang) * ry * 0.35f },
                   Vector2{ cPos.x + cosf(ang) * rx * 0.95f, cPos.y + sinf(ang) * ry * 0.95f }, 1.8f, ringC);
      }
    }
  }

  EndMode2D();

  // Smooth Full-Screen Dawn / Sunset Dusk / Cozy Midnight Atmospheric Wash (applied BEFORE additive lanterns & crisp HUD!)
  float dayDur = fmaxf(1.0f, GetConfig().sim.dayDuration);
  float gameHour = fmodf((gs.dayTimer / dayDur) * 24.0f, 24.0f);
  float nightFactor = 0.0f;
  float duskFactor = 0.0f;
  float dawnFactor = 0.0f;
  if (gameHour >= 20.5f || gameHour < 4.5f) {
    nightFactor = 1.0f;
  } else if (gameHour >= 17.0f && gameHour < 20.5f) {
    float t = (gameHour - 17.0f) / 3.5f;
    duskFactor = sinf(t * 3.14159265f);
    nightFactor = t * t * 0.92f;
  } else if (gameHour >= 4.5f && gameHour < 7.5f) {
    float t = (gameHour - 4.5f) / 3.0f;
    dawnFactor = sinf(t * 3.14159265f);
    nightFactor = (1.0f - t) * (1.0f - t) * 0.85f;
  }
  const int viewW = GetViewW();
  const int viewH = GetViewH();
  if (duskFactor > 0.02f) {
    DrawRectangle(0, 0, viewW, viewH, Color{ 196, 86, 36, ClampByte((int)(duskFactor * 44.0f)) });
  }
  if (dawnFactor > 0.02f) {
    DrawRectangle(0, 0, viewW, viewH, Color{ 232, 152, 86, ClampByte((int)(dawnFactor * 32.0f)) });
  }
  if (nightFactor > 0.02f) {
    DrawRectangle(0, 0, viewW, viewH, Color{ 12, 22, 54, ClampByte((int)(nightFactor * 84.0f)) });
  }

  // Post-Atmosphere World Pass: Additive Warm Lantern/Hearth Glow Pools + Unobstructed Unit Overlays (Emotes, Tags, HP, Floating Text)
  BeginMode2D(camera);
  float lampIntensity = 0.16f + 0.84f * fmaxf(nightFactor, duskFactor * 0.90f);
  BeginBlendMode(BLEND_ADDITIVE);
  for (int ly = 0; ly < GRID_SIZE; ++ly) {
    for (int lx = 0; lx < GRID_SIZE; ++lx) {
      const Building& lb = gs.grid[ly][lx];
      if (lb.isRuined || lb.type == NONE || lb.type == ROAD || lb.type == FOREST || lb.type == FARMLAND || lb.type == FENCE) continue;
      Vector2 lp = GetIsometricPos((float)lx, (float)ly);
      float flick = 0.88f + 0.12f * sinf(time * 6.5f + (float)lx * 1.9f + (float)ly * 2.7f);
      if (lb.type == BLACKSMITH) {
        DrawWarmGlowPool(Vector2{ lp.x + 18.0f, lp.y - 2.0f }, 60.0f, 32.0f, Color{ 255, 132, 36, 255 }, (0.45f + 0.55f * lampIntensity) * flick);
      } else if (lb.type == TAVERN || lb.type == ADVENTURER_LODGING) {
        DrawWarmGlowPool(Vector2{ lp.x - 4.0f, lp.y + 6.0f }, 64.0f, 34.0f, Color{ 255, 186, 78, 255 }, lampIntensity * 0.90f * flick);
      } else if (lb.type == TOWN_HALL) {
        DrawWarmGlowPool(Vector2{ lp.x - 4.0f, lp.y + 6.0f }, 80.0f, 40.0f, Color{ 255, 196, 98, 255 }, lampIntensity * 0.92f * flick);
      } else if (lb.type == PEASANT_HUT) {
        DrawWarmGlowPool(Vector2{ lp.x - 2.0f, lp.y + 6.0f }, 46.0f, 24.0f, Color{ 255, 178, 78, 255 }, lampIntensity * 0.72f * flick);
      } else if (lb.type == WATCHTOWER) {
        DrawWarmGlowPool(Vector2{ lp.x, lp.y - 42.0f }, 50.0f, 26.0f, Color{ 255, 166, 62, 255 }, lampIntensity * 0.88f * flick);
      } else if (lb.type == WARD_PYLON && lb.wardEnabled && lb.wardFuel > 0.0f) {
        Color wc = (lb.wardMode == WARD_THERMAL) ? COLOR_WARMTH : (lb.wardMode == WARD_SNARE ? COLOR_GOLD : COLOR_DARK_CORE);
        DrawWarmGlowPool(Vector2{ lp.x, lp.y - 34.0f }, 60.0f, 32.0f, wc, (0.40f + 0.60f * lampIntensity) * flick);
      }
    }
  }
  for (const auto &sl : gs.slashes) {
    if (fogPlayGlobal && !IsWorldPosVisibleInFog(gs, sl.worldPos, true)) continue;
    DrawCombatSlashArc(sl);
  }
  for (const auto& dng : gs.dungeons) {
    if (!dng.cleared) {
      if (gs.fogEnabled && !ui.devMode && ui.screen == SCREEN_PLAYING && !IsTileExplored(gs, dng.x, dng.y)) continue;
      Vector2 dp = GetIsometricPos((float)dng.x, (float)dng.y);
      Color dc = (dng.tier >= 3) ? Color{ 230, 56, 88, 255 } : Color{ 168, 86, 232, 255 };
      float dpulse = 0.75f + 0.25f * sinf(time * 4.2f + (float)dng.id);
      DrawWarmGlowPool(Vector2{ dp.x, dp.y - 14.0f }, 58.0f, 30.0f, dc, (0.35f + 0.55f * lampIntensity) * dpulse);
    }
  }
  EndBlendMode();

  // Unobstructed Post-Entity Overlays: Monster HP Bars, Unit Tags, Emote Bubbles, House Zzz, Floating Texts
  for (const auto &mon : gs.monsters) {
    int mgx = ClampGridCoord((int)floor(mon.gridPos.x + 0.5f));
    int mgy = ClampGridCoord((int)floor(mon.gridPos.y + 0.5f));
    if (gs.fogEnabled && !ui.devMode && ui.screen == SCREEN_PLAYING && !IsTileVisible(gs, mgx, mgy)) continue;
    Vector2 mw = GetIsometricPos(mon.gridPos.x, mon.gridPos.y);
    int barY = (int)mw.y - (mon.isBoss ? 56 : (mon.type == SLIME ? 30 : 44));
    DrawRectangle((int)mw.x - 13, barY, 26, 3, Color{ 32, 14, 16, 230 });
    DrawRectangle((int)mw.x - 13, barY,
                  (int)(26.0f * fmaxf(0.0f, fminf(1.0f, mon.health / fmaxf(1.0f, mon.maxHealth)))), 3,
                  GetSemanticEnemyColor());
  }
  for (size_t i = 0; i < gs.npcs.size(); ++i) {
    const NPC &n = gs.npcs[i];
    int gx = ClampGridCoord((int)floor(n.gridPos.x + 0.5f));
    int gy = ClampGridCoord((int)floor(n.gridPos.y + 0.5f));
    const Building &hb = gs.grid[gy][gx];
    Vector2 nw = GetIsometricPos(n.gridPos.x, n.gridPos.y);
    bool isInsideHouse = (n.isSleeping && (hb.type == PEASANT_HUT ||
                                           hb.type == ADVENTURER_LODGING ||
                                           hb.type == TAVERN));
    if (isInsideHouse) {
      float zBob = sinf(time * 2.6f + (float)i * 1.1f) * 3.0f;
      DrawTextShadow("Zzz", nw.x - 10.0f, nw.y - hb.height - 20.0f + zBob, 13.0f, COLOR_SLEEP, true);
    } else {
      if (n.isLord) {
        DrawCompactUnitTag(TR("영주", "Lord"), nw.x, nw.y - 47.0f, COLOR_GOLD);
      } else if (n.isAdventurer) {
        const char *roleTag = (n.archetype != ARCH_NONE)
                                  ? GetArchetypeName(n.archetype)
                                  : GetAdventurerClassShortName(n.advClass);
        std::string pBadge;
        if (n.partyId > 0) {
          for (size_t pi = 0; pi < gs.parties.size(); ++pi) {
            if (gs.parties[pi].id == n.partyId) {
              pBadge = " P" + std::to_string((int)pi + 1) + (gs.parties[pi].hasGoldenSynergy ? "★" : "");
              break;
            }
          }
        }
        std::string lbl = "Lv" + std::to_string(n.adventurerLevel) + " " +
                          roleTag + pBadge +
                          (n.isHiredMerc ? TR("·용병", "·M") : "");
        DrawCompactUnitTag(lbl.c_str(), nw.x, nw.y - 45.0f,
                           n.isHiredMerc ? COLOR_GOLD : GetAdventurerClassColor(n.advClass));
      } else if (n.isMilitia) {
        DrawCompactUnitTag(TR("민병대", "Militia"), nw.x, nw.y - 44.0f, COLOR_MILITIA);
      }
      if ((int)i == ui.hoverInspectNpc && !overUI && !ui.showBuildMenu && !ui.commandMode) {
        DrawEllipseLines((int)nw.x, (int)nw.y + 2, 13.0f, 6.5f, Color{ 236, 234, 228, 210 });
      }
      DrawNpcEmoteBubble(n, nw, time);
    }
  }
  for (const auto &ft : gs.floatTexts) {
    if (fogPlayGlobal && !IsWorldPosVisibleInFog(gs, ft.worldPos, true)) continue;
    DrawTextShadow(ft.text.c_str(), ft.worldPos.x - 36.0f, ft.worldPos.y - 26.0f, 12.5f, ft.color, false);
  }

  // Interactive Tutorial World Target Beacon (pulsing gold diamond + floating arrow + label)
  {
    int tutX = -1, tutY = -1;
    const char *tutLbl = nullptr;
    if (GetActiveTutorialTargetTile(gs, ui, tutX, tutY, tutLbl) && tutLbl) {
      Vector2 tp = GetIsometricPos((float)tutX, (float)tutY);
      float pulse = 0.60f + 0.40f * sinf(time * 5.2f);
      float bob = sinf(time * 4.5f) * 5.0f;
      Color ringC = COLOR_GOLD;
      ringC.a = (unsigned char)(145.0f + 110.0f * pulse);
      DrawIsometricTile(tp, Color{ 214, 184, 122, (unsigned char)(32.0f + 34.0f * pulse) }, ringC);
      DrawEllipseLines((int)tp.x, (int)tp.y, 38.0f + 8.0f * pulse, 19.0f + 4.0f * pulse, ringC);
      // Downward-pointing golden chevron (counter-clockwise in Y-down screen space)
      float ay = tp.y - 42.0f + bob;
      DrawTriangle(Vector2{ tp.x - 8.0f, ay - 10.0f }, Vector2{ tp.x, ay }, Vector2{ tp.x + 8.0f, ay - 10.0f }, COLOR_GOLD);
      DrawTextPill(tutLbl, tp.x, ay - 26.0f, 13.0f, COLOR_GOLD, Color{ 16, 18, 22, 242 });
    }
  }
  EndMode2D();

  // Box selection marquee
  if (ui.screen == SCREEN_PLAYING && ui.isDraggingBox) {
    float rx = std::min(ui.dragStart.x, mousePos.x);
    float ry = std::min(ui.dragStart.y, mousePos.y);
    float rw = fabsf(mousePos.x - ui.dragStart.x);
    float rh = fabsf(mousePos.y - ui.dragStart.y);
    Color allyC = GetSemanticAllyColor();
    DrawRectangle((int)rx, (int)ry, (int)rw, (int)rh, Color{ allyC.r, allyC.g, allyC.b, 42 });
    DrawRectangleLines((int)rx, (int)ry, (int)rw, (int)rh, allyC);
  }

  // Dynamic Seasonal & Biome Weather Screen Overlay (Rain / Blizzard / Ember Storm / Spore Miasma / Blood Moon)
  if (gs.currentWeather == WEATHER_RAIN) {
    for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
      Vector2 p = snowflakes[i].screenPos;
      DrawLineEx(p, Vector2{ p.x - 4.0f, p.y + 12.0f }, 1.2f, Color{ 152, 198, 236, 135 });
    }
  } else if (gs.currentWeather == WEATHER_EMBER_STORM) {
    DrawRectangle(0, 0, viewW, viewH, Color{ 120, 32, 14, 18 });
    for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
      DrawCircle((int)snowflakes[i].screenPos.x, (int)snowflakes[i].screenPos.y,
                 fmaxf(1.5f, snowflakes[i].size * 0.7f), Color{ 255, 138, 42, 210 });
    }
  } else if (gs.currentWeather == WEATHER_MIASMA) {
    DrawRectangle(0, 0, viewW, viewH, Color{ 38, 78, 48, 20 });
    for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
      DrawCircle((int)snowflakes[i].screenPos.x, (int)snowflakes[i].screenPos.y,
                 snowflakes[i].size * 1.1f, Color{ 108, 214, 118, 120 });
    }
  } else if (gs.currentSeason == WINTER || gs.currentWeather == WEATHER_BLIZZARD) {
    if (gs.currentWeather == WEATHER_BLIZZARD) {
      DrawRectangle(0, 0, viewW, viewH, Color{ 195, 220, 245, 22 });
    }
    for (int i = 0; i < MAX_SNOWFLAKES; ++i) {
      DrawCircle((int)snowflakes[i].screenPos.x, (int)snowflakes[i].screenPos.y,
                 snowflakes[i].size, Color{ 255, 255, 255, 215 });
    }
  }
  if (gs.ruleset.challenge == CHALLENGE_BLOOD_MOON && gs.invasionActive) {
    DrawRectangle(0, 0, viewW, viewH, Color{ 140, 18, 28, 26 });
  }
}

void RunCaptureScreens(const std::string &outDir, GameState &gs,
                              UIState &ui, Camera2D &camera,
                              Snowflake snowflakes[MAX_SNOWFLAKES]) {
  SetActiveUiScale(ComputeEffectiveUiScale(0));
  auto captureFrame = [&](const std::string &fileName, bool isTitle,
                          Vector2 hoverMouse = Vector2{640.0f, 400.0f}) {
    std::string fullPath =
        (outDir == ".") ? fileName : (outDir + "/" + fileName);
    Camera2D uiCam{};
    uiCam.zoom = 1.0f;
    ui.cameraZoom = camera.zoom;
    float uSc = GetUiScale();
    Vector2 uiHover = GetUiMouse(hoverMouse);
    for (int f = 0; f < 2; ++f) {
      BeginDrawing();
      ClearBackground(COLOR_BG);
      RenderWorldScene(gs, ui, camera, snowflakes, ui.hoverGridX, ui.hoverGridY, true,
                       hoverMouse, 2.5f);
      BeginMode2D(uiCam);
      rlPushMatrix();
      rlScalef(uSc, uSc, 1.0f);
      if (isTitle) {
        DrawTitleScreen(gs, ui, Vector2{140.0f, 352.0f}, 2.5f);
      } else {
        DrawHUDAndPanels(gs, ui, uiHover);
      }
      rlPopMatrix();
      EndMode2D();
      if (f == 1)
        TakeScreenshot(fullPath.c_str());
      EndDrawing();
    }
  };

  // 1. Title Screen (KO)
  SetLanguage(LANG_KO);
  InitFrontierMap(gs, 1);
  ui.screen = SCREEN_TITLE;
  ui.hasSaveFile = true;
  camera.target = GetIsometricPos(20.0f, 20.0f);
  camera.zoom = 0.92f;
  captureFrame("title_ko.png", true);

  // 2. In-Game Minimal HUD Overview (KO, open map + alert + outliner + dock + toasts)
  ui.screen = SCREEN_PLAYING;
  ui.activePanel = PANEL_NONE;
  ui.showBuildMenu = false;
  ui.showPauseMenu = false;
  ui.isTimePaused = false;
  ui.speedStep = 2;
  gs.townFirewood = 10;
  gs.bannerTimer = 3.0f;
  gs.bannerMsg =
      TR("개척 1구역에 오신 것을 환영합니다! 자원을 모아 영지를 넓히세요.",
         "Welcome to Frontier Sector 1! Gather stock and expand.");
  gs.bannerColor = COLOR_GOLD;
  gs.taxNotifyTimer = 2.0f;
  gs.lastCollectedTax = 32;
  camera.zoom = 0.9f;
  captureFrame("ingame_ko_overview.png", false);

  // 3. In-Game Build Drawer (KO)
  gs.taxNotifyTimer = 0.0f;
  ui.showBuildMenu = true;
  ui.buildCategory = 2;
  ui.selectedType = BLACKSMITH;
  captureFrame("ingame_ko_build.png", false);

  // 4. In-Game Economy Drawer (KO — Family Treasury & Seasonal Roster)
  ui.showBuildMenu = false;
  gs.bannerTimer = 0.0f;
  gs.autoSeasonalRoster = true;
  gs.activeRosterPreset = 0;
  gs.autonomousUpgradesCount = 2;
  gs.autonomousBackyardsCount = 1;
  ui.activePanel = PANEL_ECONOMY;
  captureFrame("ingame_ko_econ.png", false);

  // 5. In-Game Military & RTS Command Mode (EN)
  SetLanguage(LANG_EN);
  ui.activePanel = PANEL_MILITARY;
  ui.commandMode = true;
  ui.isTimePaused = true;
  captureFrame("ingame_en_mil.png", false);

  // 6. In-Game Quest Board (KO) & Military Active Invasion (KO)
  SetLanguage(LANG_KO);
  ui.commandMode = false;
  ui.isTimePaused = false;
  gs.questBountyLevel = 1;
  PostQuest(gs, QUEST_RARE_LOOT, GetBountyLevelMultiplier(1));
  ui.activePanel = PANEL_QUESTS;
  captureFrame("ingame_ko_quests.png", false);

  gs.invasionActive = true;
  gs.formation = FORM_SHIELD_WALL;
  DeployLordToField(gs);
  ui.activePanel = PANEL_MILITARY;
  captureFrame("ingame_ko_mil.png", false);

  // 6b. In-Game Town Hall Lord & Research Drawer (KO)
  ui.activePanel = PANEL_TOWNHALL;
  captureFrame("ingame_ko_townhall.png", false);

  // 7. In-Game Workplace (Blacksmith) Worker Cap, Repair & Heirloom Vault Drawer (KO)
  gs.grid[18][22] = Building{
      BLACKSMITH, GetBuildingBaseColor(BLACKSMITH), 0.0f,
      GetBuildingHeight(BLACKSMITH), 0, 0.0f, 1, 0, 18.0f, 1, 0, true};
  gs.grid[18][22].rosterPinned = true;
  int capLordIdx = FindLordNpcIndex(gs);
  if (capLordIdx >= 0) gs.npcs[capLordIdx].weaponDurability = 68.0f;
  HeirloomItem demoH{1, TR("혈전의 철검", "Bloodforged Blade"), "Aldric", 1, 3, 1, 1, 17};
  gs.heirlooms.push_back(demoH);
  ui.selectedTileX = 22;
  ui.selectedTileY = 18;
  ui.activePanel = PANEL_WORKPLACE;
  captureFrame("ingame_ko_workplace.png", false);

  // 7b. In-Game Peasant House Family Wealth & Auto-Upgrade Drawer (KO)
  gs.grid[18][21].level = 2;
  gs.grid[18][21].backyard = BACKYARD_HEARTH;
  for (auto &n : gs.npcs) {
    if (!n.isAdventurer && n.familyId == 1) {
      n.homeX = 21;
      n.homeY = 18;
    }
  }
  if (FamilyAccount *sf = FindFamilyAccount(gs, 1)) {
    sf->gold = 340.0f;
    sf->birthProgress = 68.0f;
  }
  ClearInspectSelection(ui);
  ui.selectedTileX = 21;
  ui.selectedTileY = 18;
  ui.activePanel = PANEL_HOUSE;
  captureFrame("ingame_ko_house.png", false);

  // 7c. M6-1 Population / Immigration / Family Reproduction Drawer (KO — Tab 0 & Tab 1)
  gs.immigrantProgress = 64.0f;
  gs.adventurerImmigrantProgress = 42.0f;
  gs.totalBirths = 2;
  gs.totalImmigrants = 4;
  gs.totalMarriages = 1;
  if (FamilyAccount *mf = FindFamilyAccount(gs, 2)) {
    mf->gold = 125.0f;
    mf->birthProgress = 82.0f;
  }
  ui.activePanel = PANEL_POPULATION;
  ui.popTab = 0;
  captureFrame("m61_population_imm.png", false);
  ui.popTab = 1;
  captureFrame("m61_population_fam.png", false);

  // 7d. M6-2 Citizen Personal Traits, Stress, Illness, Infirmary & Seasonal Festival Showcase (KO)
  Building infDemo;
  infDemo.type = INFIRMARY;
  infDemo.color = GetBuildingColorSafe(INFIRMARY);
  infDemo.height = GetBuildingHeightSafe(INFIRMARY);
  gs.grid[22][22] = infDemo;
  gs.totalPatientsCured = 4;
  gs.activeFestival = FESTIVAL_SPRING_SOWING;
  gs.festivalDaysLeft = 2;
  if (!gs.npcs.empty()) {
    gs.npcs[0].personalTrait = PTRAIT_DILIGENT;
    gs.npcs[0].stress = 74.0f;
    gs.npcs[0].illness = ILLNESS_COLD;
    gs.npcs[0].illnessDays = 1;
    ui.selectedNpcIndex = 0;
    ui.activePanel = PANEL_NPC;
    captureFrame("m62_npc_traits.png", false);
  }
  ClearInspectSelection(ui);
  ui.selectedTileX = 22;
  ui.selectedTileY = 22;
  ui.activePanel = PANEL_TILE;
  captureFrame("m62_infirmary_festival.png", false);
  gs.activeFestival = FESTIVAL_NONE;
  gs.festivalDaysLeft = 0;
  if (!gs.npcs.empty()) {
    gs.npcs[0].illness = ILLNESS_NONE;
    gs.npcs[0].stress = 12.0f;
  }

  // 8. In-Game Monster, Dungeon & Tile Inspection Drawers (KO)
  Monster capMon = SpawnMonster(gs, ORC, gs.territoryLevel, 23, 21, 2);
  capMon.isInvasionRaider = true;
  capMon.health = capMon.maxHealth * 0.65f;
  gs.monsters.push_back(capMon);
  ClearInspectSelection(ui);
  ui.selectedMonsterId = capMon.id;
  ui.activePanel = PANEL_MONSTER;
  camera.target = GetIsometricPos(19.0f, 20.0f);
  captureFrame("ingame_ko_monster.png", false);

  if (!gs.dungeons.empty()) {
    gs.dungeons[0].health = gs.dungeons[0].maxHealth * 0.72f;
    ClearInspectSelection(ui);
    ui.selectedDungeonId = gs.dungeons[0].id;
    ui.activePanel = PANEL_DUNGEON;
    camera.target = GetIsometricPos((float)gs.dungeons[0].x - 2.0f,
                                    (float)gs.dungeons[0].y);
    captureFrame("ingame_ko_dungeon.png", false);
  }

  Building wt;
  wt.type = WATCHTOWER;
  wt.color = GetBuildingBaseColor(WATCHTOWER);
  wt.height = GetBuildingHeight(WATCHTOWER);
  gs.grid[18][23] = wt;
  ClearInspectSelection(ui);
  ui.selectedTileX = 23;
  ui.selectedTileY = 18;
  ui.activePanel = PANEL_TILE;
  camera.target = GetIsometricPos(20.0f, 19.0f);
  captureFrame("ingame_ko_tile.png", false);

  // 9. M4-3 Ward Pylon & Chronicle/Drama Screenshots (KO)
  Building wpDemo;
  wpDemo.type = WARD_PYLON;
  wpDemo.color = GetBuildingBaseColor(WARD_PYLON);
  wpDemo.height = GetBuildingHeight(WARD_PYLON);
  wpDemo.wardMode = WARD_THERMAL;
  wpDemo.wardFuel = 3.2f;
  gs.townDarkCore = 3;
  gs.grid[21][23] = wpDemo;
  ClearInspectSelection(ui);
  ui.selectedTileX = 23;
  ui.selectedTileY = 21;
  ui.activePanel = PANEL_TILE;
  camera.target = GetIsometricPos(20.0f, 20.0f);
  captureFrame("ingame_ko_ward.png", false);

  // Chronicle + Active Drama Event
  gs.activeDrama = DramaEvent{
      DRAMA_PILGRIM_BOOM, -1, true,
      TR("유명 영웅 순례자 유입", "Pilgrims Flock to Hero"),
      TR("명명 무기의 소문을 듣고 외부 상인과 여행객이 몰려듭니다.",
         "Travelers flock to witness your renowned hero."),
      TR("특별 연회 (80g · 4일 +50%)", "Host Feast (80g · 4d)"),
      TR("평상시 운영 (2일 +50%)", "Standard (2d +50%)")
  };
  AddChronicleEntry(gs, 1, TR("고블린 동굴 정복 완료 (+250g)", "Goblin Cave cleared (+250g)"));
  AddChronicleEntry(gs, 2, TR("명명 장비 [혈전의 철검] 각인", "Forged Named [Bloodforged Blade]"));
  ClearInspectSelection(ui);
  ui.activePanel = PANEL_CHRONICLE;
  captureFrame("ingame_ko_chronicle.png", false);

  // 10. M4-3 Ruins Restoration Onboarding Screenshot (KO)
  InitFrontierMap(gs, 1, LORD_KNIGHT, true);
  ClearInspectSelection(ui);
  ui.selectedTileX = 18;
  ui.selectedTileY = 19;
  ui.activePanel = PANEL_TILE;
  camera.target = GetIsometricPos(20.0f, 20.0f);
  captureFrame("ingame_ko_ruins.png", false);

  // 11. M4-4 Multi-Holding Supply & Highlands Biome + 4 Factions & Edicts Screenshots (KO)
  InitFrontierMap(gs, 1, LORD_KNIGHT, false);
  gs.grid[18][21] = Building{WOODCUTTER, GetBuildingBaseColor(WOODCUTTER), 0.0f, GetBuildingHeight(WOODCUTTER)};
  gs.grid[18][22] = Building{BLACKSMITH, GetBuildingBaseColor(BLACKSMITH), 0.0f, GetBuildingHeight(BLACKSMITH)};
  AdvanceToNextFrontierSector(gs); // Archives Sector 1 -> Sector 2 (Iron Highlands)
  gs.caravanDayCounter = 2;
  gs.totalCaravansArrived = 3;
  gs.factionRep[FACTION_CROWN] = 78;
  gs.factionRep[FACTION_MERCHANTS] = 66;
  gs.factionRep[FACTION_ADVENTURERS] = 82;
  gs.factionRep[FACTION_CLERGY] = 54;
  ToggleEdict(gs, EDICT_GUILD_CHARTER);
  ToggleEdict(gs, EDICT_FREE_PORT);
  gs.bannerTimer = 0.0f;
  ClearInspectSelection(ui);
  ui.activePanel = PANEL_CAMPAIGN;
  ui.campaignTab = 0;
  camera.target = GetIsometricPos(20.0f, 20.0f);
  captureFrame("ingame_ko_empire.png", false);

  ui.campaignTab = 1;
  captureFrame("ingame_ko_factions.png", false);

  // 12. M4-5 Custom Rules / Challenges Modal & Campaign Multi-Ending Overlay Screenshots (KO)
  ui.screen = SCREEN_TITLE;
  ui.showRulesModal = true;
  ApplyChallengePreset(ui.pendingRuleset, CHALLENGE_BLOOD_MOON);
  ui.pendingRuleset.mapSeed = 4829;
  ui.pendingRuleset.ironman = true;
  captureFrame("title_ko_rules.png", true);

  ui.showRulesModal = false;
  ui.screen = SCREEN_PLAYING;
  ClearInspectSelection(ui);
  gs.campaignStage = 4;
  gs.dungeonsClearedTotal = 6;
  gs.invasionsRepelled = 4;
  gs.achievedEnding = ENDING_IMPERIAL_MARGRAVE;
  gs.endingDismissed = false;
  captureFrame("ingame_ko_ending.png", false);

  // 13. M5-1 Adventurer 4 Classes, Lv5 2nd Promotion Archetypes, Party Raid & Active Skill VFX Screenshot (KO)
  InitFrontierMap(gs, 1, LORD_KNIGHT, false);
  gs.guildReputation = 260; // Rank B
  for (int k = 0; k < 4; ++k) {
    NPC a = SpawnAdventurer(gs, 20 + (k % 2) * 2, 19 + (k / 2) * 2);
    a.adventurerLevel = 5;
    a.weaponTier = 2;
    TryPromoteAdventurerArchetype(gs, a);
    gs.npcs.push_back(a);
  }
  UpdateAdventurerParties(gs);
  if (!gs.parties.empty()) {
    gs.parties[0].questsCleared = 5;
    DispatchPartyToDungeon(gs, gs.parties[0].id);
  }
  SpawnWorldEffect(gs, Vector2{20.5f, 19.5f}, 3.2f, GetAdventurerClassColor(ADV_WARRIOR), 0, 0.75f);
  if (!gs.worldEffects.empty()) gs.worldEffects.back().timer = 0.28f;
  SpawnWorldEffect(gs, Vector2{22.0f, 21.0f}, 3.6f, COLOR_SURPLUS, 1, 0.85f);
  if (!gs.worldEffects.empty()) gs.worldEffects.back().timer = 0.30f;
  SpawnWorldEffect(gs, Vector2{23.0f, 19.2f}, 2.8f, GetAdventurerClassColor(ADV_MAGE), 0, 0.80f);
  if (!gs.worldEffects.empty()) gs.worldEffects.back().timer = 0.24f;
  gs.bannerTimer = 0.0f;
  ClearInspectSelection(ui);
  ui.activePanel = PANEL_QUESTS;
  ui.questsTab = 1;
  ui.hoverGridX = -1;
  ui.hoverGridY = -1;
  camera.target = GetIsometricPos(20.0f, 20.0f);
  captureFrame("ingame_ko_guild.png", false);

  // 14. M5-2 30-Day Interactive Economy Charts (Hover Readout + Cashflow Breakdown) & Heatmap Legend + Minimap (KO)
  gs.econHistory.clear();
  for (int d = 1; d <= 24; ++d) {
    DailySnapshot s;
    s.day = d;
    s.gold = 920 + d * 85 + ((d % 4) * 45) - ((d % 6 == 0) ? 140 : 0);
    s.food = 140 + d * 14 - ((d >= 16) ? (d - 15) * 8 : 0);
    s.firewood = 65 + d * 5 - ((d >= 18) ? (d - 17) * 6 : 0);
    s.population = 5 + d / 3;
    s.taxIncome = 62 + (d % 5) * 14;
    s.serviceIncome = 48 + (d % 4) * 18;
    s.wagesExpense = 42 + (d / 4) * 6;
    s.questExpense = (d % 6 == 0) ? 160 : 12;
    s.marketNet = (d % 3 == 0) ? 54 : ((d % 5 == 0) ? -28 : 22);
    s.upkeepExpense = 22 + (d / 8) * 4;
    s.netIncome = (s.taxIncome + s.serviceIncome + s.marketNet) - (s.wagesExpense + s.questExpense + s.upkeepExpense);
    gs.econHistory.push_back(s);
  }
  ui.activePanel = PANEL_ECONOMY;
  ui.econTab = 1;
  ui.activeLens = LENS_NONE;
  ui.cameraGridCenter = Vector2{20.0f, 20.0f};
  // Hover right over Day 18 inside scaled Chart 1 (1.32x Info Drawer) to showcase interactive crosshair & readout
  captureFrame("ingame_ko_charts.png", false, Vector2{340.0f, 188.0f});

  // 15. Imperial Exchange Plaza Market showcase (KO) with active War Boom regime
  gs.marketRegime = MARKET_WAR_BOOM;
  gs.townMeat = 75;
  gs.townPlant = 240;
  gs.townFirewood = 110;
  gs.townWeapons = 7;
  gs.townSlimeball = 6; gs.townBone = 4; gs.townLeather = 3;
  gs.dailyTradeGoldUsed = 140;
  ui.activePanel = PANEL_PLAZA;
  ui.plazaTab = 0;
  captureFrame("ingame_ko_plaza.png", false);

  // Defense Heatmap Lens + Legend & Hover Diagnostic + Zoom-Scaled Minimap showcase
  Building wtDef;
  wtDef.type = WATCHTOWER;
  wtDef.color = GetBuildingBaseColor(WATCHTOWER);
  wtDef.height = GetBuildingHeight(WATCHTOWER);
  gs.grid[17][22] = wtDef;
  Building wpDef;
  wpDef.type = WARD_PYLON;
  wpDef.color = GetBuildingBaseColor(WARD_PYLON);
  wpDef.height = GetBuildingHeight(WARD_PYLON);
  wpDef.wardMode = WARD_SANCTIFIED;
  wpDef.wardFuel = 3.5f;
  gs.grid[21][23] = wpDef;
  Monster raidDemo = SpawnMonster(gs, ORC, 1, 25, 22, -1);
  raidDemo.isInvasionRaider = true;
  gs.monsters.push_back(raidDemo);
  ClearInspectSelection(ui);
  ui.activeLens = LENS_DEFENSE;
  ui.hoverGridX = 23;
  ui.hoverGridY = 21;
  captureFrame("ingame_ko_heatmap.png", false);

  // 16. 4-Direction Characters, Multi-Action Poses, Combat Slashes, Particles & Emote Bubbles Close-Up Showcase!
  InitFrontierMap(gs, 1, LORD_KNIGHT, false);
  gs.dayTimer = GetConfig().sim.dayDuration * (11.5f / 24.0f); // Crisp sunlit noon
  // Place showcase workshops along outer road edges so central plaza & front meadow stay 100% open and unobstructed!
  gs.grid[17][22] = Building{ BLACKSMITH, GetBuildingBaseColor(BLACKSMITH), 0.0f, GetBuildingHeight(BLACKSMITH) };
  gs.grid[17][18] = Building{ TAVERN, GetBuildingBaseColor(TAVERN), 0.0f, GetBuildingHeight(TAVERN) };
  gs.grid[22][17] = Building{ ADVENTURER_LODGING, GetBuildingBaseColor(ADVENTURER_LODGING), 0.0f, GetBuildingHeight(ADVENTURER_LODGING) };
  Building demoWard;
  demoWard.type = WARD_PYLON;
  demoWard.color = GetBuildingBaseColor(WARD_PYLON);
  demoWard.height = GetBuildingHeight(WARD_PYLON);
  demoWard.wardMode = WARD_THERMAL;
  demoWard.wardFuel = 3.5f;
  gs.grid[18][23] = demoWard;
  Building demoHut;
  demoHut.type = PEASANT_HUT;
  demoHut.color = GetBuildingBaseColor(PEASANT_HUT);
  demoHut.height = GetBuildingHeight(PEASANT_HUT);
  demoHut.level = 2;
  demoHut.backyard = BACKYARD_HEARTH;
  gs.grid[23][21] = demoHut;

  // Spawn 4-direction party heroes & villagers cleanly spaced on the open south meadow!
  gs.npcs.clear();
  NPC hWar = SpawnAdventurer(gs, 21, 24);
  hWar.gender = "Male"; hWar.advClass = ADV_WARRIOR; hWar.weaponTier = 2; hWar.armorTier = 1; hWar.adventurerLevel = 5;
  hWar.gridPos = Vector2{ 21.8f, 24.1f }; hWar.facingDir = 0; // SE Front-Right melee strike vs Orc!
  hWar.attackAnimKind = 0; hWar.attackAnimTimer = 0.18f; hWar.emoteKind = 6; hWar.emoteTimer = 2.0f;
  gs.npcs.push_back(hWar);

  NPC hMage = SpawnAdventurer(gs, 20, 24);
  hMage.gender = "Female"; hMage.advClass = ADV_MAGE; hMage.weaponTier = 2; hMage.adventurerLevel = 4;
  hMage.gridPos = Vector2{ 20.1f, 24.4f }; hMage.facingDir = 0; // SE Magic Cast + Foot Rune Halo (100% open meadow!)
  hMage.attackAnimKind = 2; hMage.attackAnimTimer = 0.35f;
  gs.npcs.push_back(hMage);

  NPC hArch = SpawnAdventurer(gs, 23, 21);
  hArch.gender = "Female"; hArch.advClass = ADV_ARCHER; hArch.weaponTier = 1; hArch.adventurerLevel = 4;
  hArch.gridPos = Vector2{ 23.0f, 21.7f }; hArch.facingDir = 1; // SW Bow Aim!
  hArch.attackAnimKind = 1; hArch.attackAnimTimer = 0.32f;
  gs.npcs.push_back(hArch);

  NPC hBack = SpawnAdventurer(gs, 19, 22);
  hBack.gender = "Female"; hBack.advClass = ADV_WARRIOR; hBack.weaponTier = 1; hBack.armorTier = 1; hBack.adventurerLevel = 3;
  hBack.gridPos = Vector2{ 19.4f, 22.0f }; hBack.facingDir = 2; // NE Back-Right view!
  hBack.walkTimer = 0.42f;
  gs.npcs.push_back(hBack);

  NPC cBack = SpawnCitizen(gs, 18, 22, 1, "Oak");
  cBack.gender = "Male"; cBack.gridPos = Vector2{ 18.4f, 21.4f }; cBack.facingDir = 3; // NW Back-Left view + Gold bubble!
  cBack.emoteKind = 5; cBack.emoteTimer = 2.0f;
  gs.npcs.push_back(cBack);

  NPC cCheer = SpawnCitizen(gs, 17, 19, 1, "Oak");
  cCheer.gender = "Male"; cCheer.gridPos = Vector2{ 17.5f, 19.3f }; cCheer.facingDir = 0; // Tavern Cheer + Ale Emote + Level-Up Stars!
  cCheer.attackAnimKind = 4; cCheer.attackAnimTimer = 0.45f; cCheer.emoteKind = 1; cCheer.emoteTimer = 2.2f;
  gs.npcs.push_back(cCheer);

  NPC cSmith = SpawnCitizen(gs, 22, 18, 2, "Iron");
  cSmith.gender = "Male"; cSmith.workplaceType = 3; cSmith.isWorking = true;
  cSmith.gridPos = Vector2{ 22.2f, 18.3f }; cSmith.facingDir = 1; // Overhead Hammer Windup + Forge Sparks!
  cSmith.attackAnimKind = 3; cSmith.attackAnimTimer = 0.30f; cSmith.emoteKind = 8; cSmith.emoteTimer = 2.0f;
  gs.npcs.push_back(cSmith);

  NPC cSleep = SpawnCitizen(gs, 17, 23, 2, "Iron");
  cSleep.gender = "Female"; cSleep.gridPos = Vector2{ 18.2f, 23.3f }; cSleep.isSleeping = true; // Outdoor Sleeping F3!
  gs.npcs.push_back(cSleep);

  // Add Orc (front hit flash) & Wolf (rear NW view) in the wide-open south battleground + Slashes + Magic Bolt + Stars + Smoke!
  gs.monsters.clear();
  Monster mOrc = SpawnMonster(gs, ORC, 1, 22, 24, -1);
  mOrc.id = 4; // Force Orc sprite (not Goblin/Skeleton modulo variant)
  mOrc.gridPos = Vector2{ 22.7f, 24.0f }; mOrc.facingDir = 1; mOrc.hitFlashTimer = 0.14f; mOrc.health = mOrc.maxHealth * 0.55f;
  gs.monsters.push_back(mOrc);
  Monster mWolf = SpawnMonster(gs, WOLF, 1, 24, 23, -1);
  mWolf.gridPos = Vector2{ 23.8f, 23.2f }; mWolf.facingDir = 3; // Rear-view NW Wolf!
  gs.monsters.push_back(mWolf);

  SpawnCombatSlash(gs, hWar.gridPos, mOrc.gridPos, COLOR_GOLD, 26.0f);
  if (!gs.slashes.empty()) gs.slashes.back().timer = 0.06f;
  SpawnImpactSparks(gs, mOrc.gridPos, COLOR_GOLD, 12, 1);
  SpawnWorkParticles(gs, cSmith.gridPos, 3);
  SpawnLevelUpBurst(gs, cCheer.gridPos);
  Arrow demoBolt;
  demoBolt.currentPos = GetIsometricPos(21.1f, 24.2f); demoBolt.currentPos.y -= 18.0f;
  demoBolt.targetWorldPos = GetIsometricPos(mOrc.gridPos.x, mOrc.gridPos.y);
  demoBolt.active = true; demoBolt.isMagic = true; demoBolt.tint = GetAdventurerClassColor(ADV_MAGE);
  gs.arrows.push_back(demoBolt);
  for (int sp = 0; sp < 4; ++sp) {
    WorldParticle sm;
    Vector2 bp = GetIsometricPos(22.0f, 17.0f);
    sm.worldPos = Vector2{ bp.x + 12.0f + (float)sp * 4.0f, bp.y - 68.0f - (float)sp * 11.0f };
    sm.timer = 0.2f * (float)sp; sm.maxTimer = 1.8f; sm.size = 4.0f + (float)sp * 1.4f;
    sm.color = Color{ 175, 178, 188, 105 }; sm.kind = 0;
    gs.particles.push_back(sm);
  }

  ClearInspectSelection(ui);
  ui.activeLens = LENS_NONE;
  ui.activePanel = PANEL_NONE;
  ui.showBuildMenu = false;
  gs.bannerTimer = 0.0f;
  camera.target = GetIsometricPos(20.6f, 21.0f);
  camera.zoom = 1.38f;
  captureFrame("ingame_ko_action_day.png", false);

  // 17. Sunset / Twilight Warm Additive Lantern Glow Town Showcase!
  gs.dayTimer = GetConfig().sim.dayDuration * (20.2f / 24.0f); // Golden Dusk turning into cozy starry Night!
  camera.target = GetIsometricPos(20.3f, 20.5f);
  camera.zoom = 1.15f;
  captureFrame("ingame_ko_dusk_town.png", false);

  // 18. Settings Modal Showcase (In-Game & Title Screen)
  OpenSettingsModal(ui);
  captureFrame("ingame_ko_settings.png", false);
  ui.screen = SCREEN_TITLE;
  OpenSettingsModal(ui);
  captureFrame("title_ko_settings.png", true);
  ui.showSettingsModal = false;

  // 19. Interactive 8-Step Tutorial Coach Card + World Target Beacon & 4-Tab Illustrated Guide
  InitFrontierMap(gs, 1, LORD_KNIGHT, true);
  ui.screen = SCREEN_PLAYING;
  ClearInspectSelection(ui);
  ui.showBuildMenu = false;
  ui.showPauseMenu = false;
  ui.activeLens = LENS_NONE;
  ResetTutorialForNewGame(ui, true);
  camera.target = GetIsometricPos(20.0f, 20.0f);
  camera.zoom = 0.96f;
  captureFrame("ingame_ko_tutorial.png", false);

  ui.showControlsModal = true;
  ui.guideTab = 0;
  captureFrame("ingame_ko_guide.png", false);
  ui.showControlsModal = false;
  ui.showTutorialPanel = false;

  // 20. M5-4 Release Polish Showcases: Fog of War, Multi-Slot Save Manager, Colorblind Settings & High-Contrast Heatmap
  InitFrontierMap(gs, 1, LORD_KNIGHT, false);
  // Scout western road partially so we see all 3 FoW stages (Visible / Explored Shroud / Unexplored Mist)
  RevealFogCircle(gs, 12.0f, 20.0f, 5.0f);
  UpdateFogOfWar(gs);
  ui.screen = SCREEN_PLAYING;
  ui.activeLens = LENS_NONE;
  camera.target = GetIsometricPos(16.0f, 20.0f);
  camera.zoom = 0.78f;
  captureFrame("m54_fow_overview.png", false);

  // Multi-Slot Save Manager Modal showcase (populate demo cache without touching user saves)
  OpenSaveSlotsModal(ui, true);
  if (ui.cachedSaveSlots.size() >= 7) {
    ui.cachedSaveSlots[0].exists = true; ui.cachedSaveSlots[0].year = 2; ui.cachedSaveSlots[0].season = 2; ui.cachedSaveSlots[0].day = 7; ui.cachedSaveSlots[0].gold = 2480; ui.cachedSaveSlots[0].population = 18; ui.cachedSaveSlots[0].exploredPct = 64; ui.cachedSaveSlots[0].timestampStr = "2026-12-29 20:42";
    ui.cachedSaveSlots[1].exists = true; ui.cachedSaveSlots[1].year = 1; ui.cachedSaveSlots[1].season = 3; ui.cachedSaveSlots[1].day = 9; ui.cachedSaveSlots[1].gold = 1320; ui.cachedSaveSlots[1].population = 12; ui.cachedSaveSlots[1].exploredPct = 48; ui.cachedSaveSlots[1].timestampStr = "2026-12-29 19:55";
    ui.cachedSaveSlots[4].exists = true; ui.cachedSaveSlots[4].year = 2; ui.cachedSaveSlots[4].season = 2; ui.cachedSaveSlots[4].day = 6; ui.cachedSaveSlots[4].gold = 2310; ui.cachedSaveSlots[4].population = 17; ui.cachedSaveSlots[4].exploredPct = 61; ui.cachedSaveSlots[4].timestampStr = "2026-12-29 20:38";
    ui.cachedSaveSlots[5].exists = true; ui.cachedSaveSlots[5].year = 2; ui.cachedSaveSlots[5].season = 2; ui.cachedSaveSlots[5].day = 5; ui.cachedSaveSlots[5].gold = 2190; ui.cachedSaveSlots[5].population = 17; ui.cachedSaveSlots[5].exploredPct = 58; ui.cachedSaveSlots[5].timestampStr = "2026-12-29 20:32";
  }
  captureFrame("m54_save_slots.png", false);
  ui.showSaveModal = false;

  // Colorblind High-Contrast Mode + Settings Modal + Defense/Wealth Heatmap showcase
  ui.settings.colorblindMode = 1;
  ui.draftSettings.colorblindMode = 1;
  ApplyColorblindSettings(ui.settings);
  OpenSettingsModal(ui);
  captureFrame("m54_settings_cb_mods.png", false);
  ui.showSettingsModal = false;

  ui.activeLens = LENS_DEFENSE;
  // Place a Watchtower & visible nearby raider inside scouted vision to showcase Okabe-Ito Blue/Orange Defense Heatmap cleanly!
  gs.grid[17][22] = Building{ WATCHTOWER, GetBuildingBaseColor(WATCHTOWER), 0.0f, GetBuildingHeight(WATCHTOWER) };
  Monster demoTh = SpawnMonster(gs, ORC, 1, 16, 20, -1);
  demoTh.gridPos = Vector2{ 16.0f, 20.0f };
  gs.monsters.push_back(demoTh);
  UpdateFogOfWar(gs);
  camera.target = GetIsometricPos(20.0f, 20.0f);
  camera.zoom = 0.88f;
  captureFrame("m54_cb_heatmap.png", false);
  ui.activeLens = LENS_NONE;
  ui.settings.colorblindMode = 0;
  ui.draftSettings.colorblindMode = 0;
  ApplyColorblindSettings(ui.settings);
}

