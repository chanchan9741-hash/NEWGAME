#ifndef ASSETS_H
#define ASSETS_H

#include "raylib.h"
#include "types.h"

struct GameAssets {
    bool loaded = false;

    // 4-Keyframe 2x2 Unit Sheets (512x512 = 4 x 256x256 cells: 0=Idle, 1=WalkA, 2=WalkB, 3=Attack/Work)
    Texture2D unitFemaleBase{};
    Texture2D unitFemalePeasant{};
    Texture2D unitFemaleArtisan{};
    Texture2D unitFemaleRanger{};
    Texture2D unitFemaleKnight{};
    Texture2D unitFemaleMage{};
    Texture2D unitFemaleCleric{};

    Texture2D unitMaleBase{};
    Texture2D unitMalePeasant{};
    Texture2D unitMaleArtisan{};
    Texture2D unitMaleRanger{};
    Texture2D unitMaleKnight{};
    Texture2D unitMaleLord{};
    Texture2D unitMaleMage{};

    // 4-Direction Rear-View (NE/NW) 4-Keyframe Unit Sheets (512x512 = 4 x 256x256)
    Texture2D unitFemalePeasantBack{};
    Texture2D unitFemaleKnightBack{};
    Texture2D unitFemaleRangerBack{};
    Texture2D unitFemaleMageBack{};

    Texture2D unitMalePeasantBack{};
    Texture2D unitMaleArtisanBack{};
    Texture2D unitMaleKnightBack{};
    Texture2D unitMaleLordBack{};

    // Extra Action Keyframe Sheets (Bow Aim / Magic Cast / Overhead Chop / Cheer / Hit Recoil / Sleep)
    Texture2D actionsFemale{};
    Texture2D actionsMale{};

    // 3/4 Top-Down Modular Hair & Helmets (Front + Back 4-Direction Pairs!)
    Texture2D hairPonytail{};
    Texture2D hairBob{};
    Texture2D hairLong{};
    Texture2D hairShortM{};
    Texture2D hairWarriorBun{};
    Texture2D hairElderWhite{};
    Texture2D hairBeardedM{};
    Texture2D helmHood{};
    Texture2D helmKnight{};

    Texture2D hairPonytailBack{};
    Texture2D hairBobBack{};
    Texture2D hairLongBack{};
    Texture2D hairShortMBack{};
    Texture2D hairWarriorBunBack{};
    Texture2D hairElderWhiteBack{};
    Texture2D helmHoodBack{};
    Texture2D helmKnightBack{};

    // Hand-Socket Weapons, Tools & Shields
    Texture2D wepIronSword{};
    Texture2D wepRuneSword{};
    Texture2D wepGreatsword{};
    Texture2D wepLongbow{};
    Texture2D wepCrossbow{};
    Texture2D wepWoodStaff{};
    Texture2D wepCrystalStaff{};
    Texture2D toolAxe{};
    Texture2D toolPickaxe{};
    Texture2D toolHammer{};
    Texture2D toolScythe{};
    Texture2D wepSpear{};
    Texture2D shieldKite{};

    // 4-Keyframe 2x2 Monster Sheets
    Texture2D monSlime{};
    Texture2D monWolf{};
    Texture2D monGoblin{};
    Texture2D monOrc{};
    Texture2D monSkeleton{};
    Texture2D monDemonKnight{};
    Texture2D monDragonBoss{};
    Texture2D monOrcBack{};
    Texture2D monWolfBack{};

    // 3D-Blockout 2:1 Orthographic Isometric Buildings
    Texture2D bldTownHall1{};
    Texture2D bldTownHall2{};
    Texture2D bldHut1{};
    Texture2D bldHut2{};
    Texture2D bldHut3{};
    Texture2D bldFarm{};
    Texture2D bldWoodcutter{};
    Texture2D bldBlacksmith{};
    Texture2D bldInn{};
    Texture2D bldTavern{};
    Texture2D bldWatchtower{};
    Texture2D bldWardPylon{};
    Texture2D bldMemorial{};
    Texture2D bldWallPalisade{};
    Texture2D bldMarketStall{};
    Texture2D bldGuildHall{};

    // Dungeons & Biome Props
    Texture2D dngCave{};
    Texture2D dngCrypt{};
    Texture2D dngCitadel{};
    Texture2D treeOak{};
    Texture2D treePine{};
    Texture2D treeSwamp{};
    Texture2D propIronVein{};

    // Illustrations (Title & 4 Multi-Endings)
    Texture2D bgTitle{};
    Texture2D endMargrave{};
    Texture2D endFreeCity{};
    Texture2D endCitadel{};
    Texture2D endArcane{};

    // Portraits (4 Lord Origins + 6 Classes/NPCs)
    Texture2D portLordKnight{};
    Texture2D portLordScholar{};
    Texture2D portLordCaptain{};
    Texture2D portLordSmith{};
    Texture2D portKnight{};
    Texture2D portArcher{};
    Texture2D portMage{};
    Texture2D portCleric{};
    Texture2D portRogue{};
    Texture2D portEnvoy{};

    // Core UI Icons (64x64 RGBA)
    Texture2D icGold{};
    Texture2D icFood{};
    Texture2D icWood{};
    Texture2D icPop{};
    Texture2D icArms{};
    Texture2D icLand{};
    Texture2D icBldKeep{};
    Texture2D icBldHut{};
    Texture2D icBldFarm{};
    Texture2D icBldWood{};
    Texture2D icBldSmith{};
    Texture2D icBldInn{};
    Texture2D icBldTavern{};
    Texture2D icBldTower{};
    Texture2D icBldWard{};
    Texture2D icBldMemorial{};
    Texture2D icBldWall{};
    Texture2D icBldMarket{};
    Texture2D icBldGuild{};
    Texture2D icBldDungeon{};
    Texture2D icSpring{};
    Texture2D icSummer{};
    Texture2D icAutumn{};
    Texture2D icWinter{};
    Texture2D icBloodMoon{};

    // Evil-Hunter-Style Floating Emote Bubble Icons
    Texture2D icEmoteAle{};
    Texture2D icEmoteHeart{};
    Texture2D icEmoteSword{};
    Texture2D icEmoteCrown{};
    Texture2D icEmoteFood{};
    Texture2D icEmoteCamp{};
    Texture2D icEmoteHeal{};
};

void LoadGameAssets();
void UnloadGameAssets();
void ReloadGameAssets();
const GameAssets& GetAssets();
bool HasLoadedAssets();

// Sprite Helper Renderers
bool DrawIsoBuildingSprite(const Texture2D& tex, Vector2 tileCenter, float drawWidth, float scale = 1.0f, float yOffset = 0.0f, Color tint = WHITE, bool flipX = false);
bool DrawModularUnitSprite(const NPC& npc, Vector2 footPos, bool isBusy, float time);
void DrawNpcEmoteBubble(const NPC& npc, Vector2 footPos, float time);
bool DrawMonsterSheetSprite(const Monster& mon, Vector2 footPos, float time);
const Texture2D* GetBuildingIconTex(BuildingType bt);
const Texture2D* GetLordOriginPortraitTex(LordOrigin origin);
const Texture2D* GetEndingIllustrationTex(EndingType ending);
const Texture2D* GetNpcPortraitTex(const NPC& npc);

#endif // ASSETS_H
