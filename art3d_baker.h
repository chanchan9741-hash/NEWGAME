#ifndef ART3D_BAKER_H
#define ART3D_BAKER_H

#include "raylib.h"
#include "types.h"
#include <string>

// Runtime 3D equipment loadout for live in-game 3D -> Pixel Art sprite caching (M7 Option 3)
struct CharacterLoadout3D {
    bool  isMale         = false;
    int   headGear       = 0;      // 0=Bald, 1=Ponytail, 2=KnightHelm, 3=ShortHairM, 4=RangerHood
    Color hairTint       = Color{ 210, 84, 52, 255 }; // Runtime hair dye (applied only to hair mesh)
    Color outfitTint     = WHITE;  // Chest/armor/cloth tint multiplier
    Color skirtTint      = WHITE;  // Skirt/tunic tint multiplier
    bool  clothOutfit    = false;  // True for matte wool/linen villagers & mages (disables metal glint)
    int   weaponKind     = 0;      // 0=None, 1=IronSword, 2=RunicGreatsword, 3=CrystalStaff, 4=Longbow, 5=WorkAxe
    bool  hasShield      = false;  // Offhand 3D Kite Shield
    bool  hasEnhanceGlow = false;  // +7 golden/arcane weapon shimmer
};

// Cached 4-frame 2x2 pixel-art sheets baked live on the GPU from modular 3D .glb parts
struct BakedCharSheets3D {
    RenderTexture2D front512{}; // 512x512 (4 x 256 cells: F0 Idle, F1 WalkA, F2 WalkB, F3 Attack/Work)
    RenderTexture2D back512{};  // 512x512 (same 3D rig rotated +90 deg -> NE Back view)
    bool valid = false;
};

bool InitArt3DBaker();
void ShutdownArt3DBaker();
bool IsArt3DBakerReady();

// Direct low-level baker (for tests / tools)
bool BakeCharacterLoadout3D(const CharacterLoadout3D& loadout, BakedCharSheets3D& outSheets);
void UnloadBakedCharSheets3D(BakedCharSheets3D& sheets);

// In-game LRU cache lookup: builds loadout from NPC's live gear/role/class, bakes ONCE (~3ms), reuses forever!
CharacterLoadout3D BuildNpcLoadout3D(const NPC& npc);
const BakedCharSheets3D* GetOrBakeNpcSheets3D(const NPC& npc);
int GetCachedArt3DLoadoutCount();

// Bake 3D blacksmith .glb into a tight-cropped upright Texture2D ready for DrawIsoBuildingSprite!
bool BakeBlacksmithBuilding3D(RenderTexture2D& outTex, int logicalSize = 144);
Texture2D BakeBlacksmithTexture2D(int logicalSize = 144);

// Pilot showcase test invoked via `--test-art3d <outDir>`
int RunArt3DPilotCapture(const std::string& outDir);

#endif // ART3D_BAKER_H
