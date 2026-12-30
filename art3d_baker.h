#ifndef ART3D_BAKER_H
#define ART3D_BAKER_H

#include "raylib.h"
#include <string>

// Runtime 3D equipment loadout for live in-game 3D -> Pixel Art sprite baking (M7 Option 3)
struct CharacterLoadout3D {
    bool  isMale         = false;
    int   headGear       = 0;      // 0 = Bald, 1 = Ponytail, 2 = Knight Helm
    Color hairTint       = Color{ 210, 84, 52, 255 }; // Runtime hair dye (applied only to hair mesh)
    int   weaponKind     = 0;      // 0 = None, 1 = Iron Sword, 2 = Runic Greatsword, 3 = Crystal Staff
    bool  hasShield      = false;  // Offhand 3D Kite Shield
    bool  hasEnhanceGlow = false;  // +7 golden/arcane weapon shimmer
};

// Cached 4-frame 2x2 pixel-art sheets baked live on the GPU from modular 3D .glb parts
struct BakedCharSheets3D {
    RenderTexture2D front512{}; // 512x512 (4 x 128/64 logical cells: F0 Idle, F1 WalkA, F2 WalkB, F3 Attack)
    RenderTexture2D back512{};  // 512x512 (same 3D rig rotated +90 deg -> NE Back view)
    bool valid = false;
};

bool InitArt3DBaker();
void ShutdownArt3DBaker();
bool IsArt3DBakerReady();

// Bake a complete character (Front SE + Back NE 2x2 sheets) live in < 2ms on GPU!
bool BakeCharacterLoadout3D(const CharacterLoadout3D& loadout, BakedCharSheets3D& outSheets);
void UnloadBakedCharSheets3D(BakedCharSheets3D& sheets);

// Bake a 3D building .glb into a crisp 2:1 orthographic pixel-art texture live on GPU!
bool BakeBlacksmithBuilding3D(RenderTexture2D& outTex, int logicalSize = 144);

// Pilot showcase test invoked via `--test-art3d <outDir>`: captures live GPU gear-swap & scene harmony PNGs
int RunArt3DPilotCapture(const std::string& outDir);

#endif // ART3D_BAKER_H
