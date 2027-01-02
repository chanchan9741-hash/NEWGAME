#include "assets.h"
#include "art3d_baker.h"
#include "config.h"
#include "utils.h"
#include <cmath>
#include <string>

static GameAssets g_assets;

static std::string ResolveAssetPath(const char* relPath) {
    return ResolveModdedAssetPath(relPath ? std::string(relPath) : std::string());
}

static Texture2D LoadTexSafe(const char* relPath, int filter = TEXTURE_FILTER_BILINEAR) {
    std::string path = ResolveAssetPath(relPath);
    if (!FileExists(path.c_str())) return Texture2D{};
    Texture2D tex = LoadTexture(path.c_str());
    if (tex.id > 0) {
        SetTextureFilter(tex, filter);
        SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    }
    return tex;
}

static void UnloadTexSafe(Texture2D& tex) {
    if (tex.id > 0) {
        UnloadTexture(tex);
        tex = Texture2D{};
    }
}

void LoadGameAssets() {
    if (g_assets.loaded) return;

    // 1. Units — Front (SE/SW) 4-frame 2x2 sheets
    g_assets.unitFemaleBase        = LoadTexSafe("units/female_base.png");
    g_assets.unitFemalePeasant     = LoadTexSafe("units/female_peasant.png");
    g_assets.unitFemaleArtisan     = LoadTexSafe("units/female_artisan.png");
    g_assets.unitFemaleRanger      = LoadTexSafe("units/female_ranger.png");
    g_assets.unitFemaleKnight      = LoadTexSafe("units/female_knight.png");
    g_assets.unitFemaleMage        = LoadTexSafe("units/female_mage.png");
    g_assets.unitFemaleCleric      = LoadTexSafe("units/female_cleric.png");

    g_assets.unitMaleBase          = LoadTexSafe("units/male_base.png");
    g_assets.unitMalePeasant       = LoadTexSafe("units/male_peasant.png");
    g_assets.unitMaleArtisan       = LoadTexSafe("units/male_artisan.png");
    g_assets.unitMaleRanger        = LoadTexSafe("units/male_ranger.png");
    g_assets.unitMaleKnight        = LoadTexSafe("units/male_knight.png");
    g_assets.unitMaleLord          = LoadTexSafe("units/male_lord.png");
    g_assets.unitMaleMage          = LoadTexSafe("units/male_mage.png");

    // 1b. Units — Rear (NE/NW) 4-frame 2x2 sheets + Extra Action Sheets
    g_assets.unitFemalePeasantBack = LoadTexSafe("units/female_peasant_back.png");
    g_assets.unitFemaleKnightBack  = LoadTexSafe("units/female_knight_back.png");
    g_assets.unitFemaleRangerBack  = LoadTexSafe("units/female_ranger_back.png");
    g_assets.unitFemaleMageBack    = LoadTexSafe("units/female_mage_back.png");

    g_assets.unitMalePeasantBack   = LoadTexSafe("units/male_peasant_back.png");
    g_assets.unitMaleArtisanBack   = LoadTexSafe("units/male_artisan_back.png");
    g_assets.unitMaleKnightBack    = LoadTexSafe("units/male_knight_back.png");
    g_assets.unitMaleLordBack      = LoadTexSafe("units/male_lord_back.png");

    g_assets.actionsFemale         = LoadTexSafe("units/actions_female.png");
    g_assets.actionsMale           = LoadTexSafe("units/actions_male.png");

    // 2. Hair & Helmets (Front + Back 4-Direction Pairs)
    g_assets.hairPonytail          = LoadTexSafe("hair/hair_ponytail.png");
    g_assets.hairBob               = LoadTexSafe("hair/hair_bob.png");
    g_assets.hairLong              = LoadTexSafe("hair/hair_long.png");
    g_assets.hairShortM            = LoadTexSafe("hair/hair_short_m.png");
    g_assets.hairWarriorBun        = LoadTexSafe("hair/hair_warrior_bun.png");
    g_assets.hairElderWhite        = LoadTexSafe("hair/hair_elder_white.png");
    g_assets.hairBeardedM          = LoadTexSafe("hair/hair_bearded_m.png");
    g_assets.helmHood              = LoadTexSafe("hair/helm_hood.png");
    g_assets.helmKnight            = LoadTexSafe("hair/helm_knight.png");

    g_assets.hairPonytailBack      = LoadTexSafe("hair/hair_ponytail_back.png");
    g_assets.hairBobBack           = LoadTexSafe("hair/hair_bob_back.png");
    g_assets.hairLongBack          = LoadTexSafe("hair/hair_long_back.png");
    g_assets.hairShortMBack        = LoadTexSafe("hair/hair_short_m_back.png");
    g_assets.hairWarriorBunBack    = LoadTexSafe("hair/hair_warrior_bun_back.png");
    g_assets.hairElderWhiteBack    = LoadTexSafe("hair/hair_elder_white_back.png");
    g_assets.helmHoodBack          = LoadTexSafe("hair/helm_hood_back.png");
    g_assets.helmKnightBack        = LoadTexSafe("hair/helm_knight_back.png");

    // 3. Weapons, Tools & Shields
    g_assets.wepIronSword          = LoadTexSafe("weapons/weapon_iron_sword.png");
    g_assets.wepRuneSword          = LoadTexSafe("weapons/weapon_rune_sword.png");
    g_assets.wepGreatsword         = LoadTexSafe("weapons/weapon_greatsword.png");
    g_assets.wepLongbow            = LoadTexSafe("weapons/weapon_longbow.png");
    g_assets.wepCrossbow           = LoadTexSafe("weapons/weapon_crossbow.png");
    g_assets.wepWoodStaff          = LoadTexSafe("weapons/weapon_wood_staff.png");
    g_assets.wepCrystalStaff       = LoadTexSafe("weapons/weapon_crystal_staff.png");
    g_assets.toolAxe               = LoadTexSafe("weapons/tool_axe.png");
    g_assets.toolPickaxe           = LoadTexSafe("weapons/tool_pickaxe.png");
    g_assets.toolHammer            = LoadTexSafe("weapons/tool_hammer.png");
    g_assets.toolScythe            = LoadTexSafe("weapons/tool_scythe.png");
    g_assets.wepSpear              = LoadTexSafe("weapons/weapon_spear.png");
    g_assets.shieldKite            = LoadTexSafe("weapons/shield_kite.png");

    // 4. Monsters (Front + Back 4-Direction 2x2 Sheets)
    g_assets.monSlime              = LoadTexSafe("monsters/monster_slime.png");
    g_assets.monWolf               = LoadTexSafe("monsters/monster_wolf.png");
    g_assets.monGoblin             = LoadTexSafe("monsters/monster_goblin.png");
    g_assets.monOrc                = LoadTexSafe("monsters/monster_orc.png");
    g_assets.monSkeleton           = LoadTexSafe("monsters/monster_skeleton.png");
    g_assets.monDemonKnight        = LoadTexSafe("monsters/monster_demon_knight.png");
    g_assets.monDragonBoss         = LoadTexSafe("monsters/monster_dragon_boss.png");
    g_assets.monOrcBack            = LoadTexSafe("monsters/monster_orc_back.png");
    g_assets.monWolfBack           = LoadTexSafe("monsters/monster_wolf_back.png");

    // 5. Buildings & Env
    g_assets.bldTownHall1          = LoadTexSafe("buildings/town_hall_lv1.png");
    g_assets.bldTownHall2          = LoadTexSafe("buildings/town_hall_lv2.png");
    g_assets.bldHut1               = LoadTexSafe("buildings/hut_lv1.png");
    g_assets.bldHut2               = LoadTexSafe("buildings/hut_lv2.png");
    g_assets.bldHut3               = LoadTexSafe("buildings/hut_lv3.png");
    g_assets.bldFarm               = LoadTexSafe("buildings/farm.png");
    g_assets.bldWoodcutter         = LoadTexSafe("buildings/woodcutter.png");
    g_assets.bldBlacksmith         = LoadTexSafe("buildings/blacksmith.png");
    g_assets.bldInn                = LoadTexSafe("buildings/inn.png");
    g_assets.bldTavern             = LoadTexSafe("buildings/tavern.png");
    g_assets.bldWatchtower         = LoadTexSafe("buildings/watchtower.png");
    g_assets.bldWardPylon          = LoadTexSafe("buildings/ward_pylon.png");
    g_assets.bldMemorial           = LoadTexSafe("buildings/memorial.png");
    g_assets.bldWallPalisade       = LoadTexSafe("buildings/wall_palisade.png");
    g_assets.bldMarketStall        = LoadTexSafe("buildings/market_stall.png");
    g_assets.bldGuildHall          = LoadTexSafe("buildings/guild_hall.png");

    g_assets.dngCave               = LoadTexSafe("env/dungeon_t1_cave.png");
    g_assets.dngCrypt              = LoadTexSafe("env/dungeon_t2_crypt.png");
    g_assets.dngCitadel            = LoadTexSafe("env/dungeon_t3_citadel.png");
    g_assets.treeOak               = LoadTexSafe("env/tree_oak.png");
    g_assets.treePine              = LoadTexSafe("env/tree_pine.png");
    g_assets.treeSwamp             = LoadTexSafe("env/tree_swamp.png");
    g_assets.propIronVein          = LoadTexSafe("env/prop_iron_vein.png");

    // 6. Illustrations & Portraits
    g_assets.bgTitle               = LoadTexSafe("illustrations/title_bg.png");
    g_assets.endMargrave           = LoadTexSafe("illustrations/ending_margrave.png");
    g_assets.endFreeCity           = LoadTexSafe("illustrations/ending_free_city.png");
    g_assets.endCitadel            = LoadTexSafe("illustrations/ending_citadel.png");
    g_assets.endArcane             = LoadTexSafe("illustrations/ending_arcane.png");

    g_assets.portLordKnight        = LoadTexSafe("portraits/lord_knight.png");
    g_assets.portLordScholar       = LoadTexSafe("portraits/lord_scholar.png");
    g_assets.portLordCaptain       = LoadTexSafe("portraits/lord_captain.png");
    g_assets.portLordSmith         = LoadTexSafe("portraits/lord_smith.png");
    g_assets.portKnight            = LoadTexSafe("portraits/portrait_knight.png");
    g_assets.portArcher            = LoadTexSafe("portraits/portrait_archer.png");
    g_assets.portMage              = LoadTexSafe("portraits/portrait_mage.png");
    g_assets.portCleric            = LoadTexSafe("portraits/portrait_cleric.png");
    g_assets.portRogue             = LoadTexSafe("portraits/portrait_rogue.png");
    g_assets.portEnvoy             = LoadTexSafe("portraits/portrait_envoy.png");

    // 7. Core UI & Emote Icons
    g_assets.icGold                = LoadTexSafe("icons/icon_gold.png");
    g_assets.icFood                = LoadTexSafe("icons/icon_food.png");
    g_assets.icWood                = LoadTexSafe("icons/icon_wood.png");
    g_assets.icPop                 = LoadTexSafe("icons/icon_population.png");
    g_assets.icArms                = LoadTexSafe("icons/icon_weapon_gear.png");
    g_assets.icLand                = LoadTexSafe("icons/icon_wld_map.png");
    g_assets.icBldKeep             = LoadTexSafe("icons/icon_bld_keep.png");
    g_assets.icBldHut              = LoadTexSafe("icons/icon_bld_hut.png");
    g_assets.icBldFarm             = LoadTexSafe("icons/icon_bld_farm.png");
    g_assets.icBldWood             = LoadTexSafe("icons/icon_bld_wood.png");
    g_assets.icBldSmith            = LoadTexSafe("icons/icon_bld_smith.png");
    g_assets.icBldInn              = LoadTexSafe("icons/icon_bld_inn.png");
    g_assets.icBldTavern           = LoadTexSafe("icons/icon_bld_tavern.png");
    g_assets.icBldTower            = LoadTexSafe("icons/icon_bld_tower.png");
    g_assets.icBldWard             = LoadTexSafe("icons/icon_bld_ward.png");
    g_assets.icBldMemorial         = LoadTexSafe("icons/icon_bld_memorial.png");
    g_assets.icBldWall             = LoadTexSafe("icons/icon_bld_wall.png");
    g_assets.icBldMarket           = LoadTexSafe("icons/icon_bld_market.png");
    g_assets.icBldGuild            = LoadTexSafe("icons/icon_bld_guild.png");
    g_assets.icBldDungeon          = LoadTexSafe("icons/icon_bld_dungeon.png");
    g_assets.icSpring              = LoadTexSafe("icons/icon_wld_spring.png");
    g_assets.icSummer              = LoadTexSafe("icons/icon_wld_summer.png");
    g_assets.icAutumn              = LoadTexSafe("icons/icon_wld_autumn.png");
    g_assets.icWinter              = LoadTexSafe("icons/icon_wld_winter.png");
    g_assets.icBloodMoon           = LoadTexSafe("icons/icon_wld_bloodmoon.png");

    g_assets.icEmoteAle            = LoadTexSafe("icons/icon_ale.png");
    g_assets.icEmoteHeart          = LoadTexSafe("icons/icon_morale.png");
    g_assets.icEmoteSword          = LoadTexSafe("icons/icon_cbt_attack.png");
    g_assets.icEmoteCrown          = LoadTexSafe("icons/icon_prosperity.png");
    g_assets.icEmoteFood           = LoadTexSafe("icons/icon_itm_ration.png");
    g_assets.icEmoteCamp           = LoadTexSafe("icons/icon_cbt_camp.png");
    g_assets.icEmoteHeal           = LoadTexSafe("icons/icon_cbt_heal.png");

    // M7 Option 3 Live In-Game 3D (.glb) -> Pixel Shader Baker!
    // Initializes modular 3D character/gear cache & live-bakes 3D Blacksmith building on GPU!
    if (InitArt3DBaker()) {
        Texture2D bld3d = BakeBlacksmithTexture2D(144);
        if (bld3d.id > 0) {
            UnloadTexSafe(g_assets.bldBlacksmith);
            g_assets.bldBlacksmith = bld3d;
        }
    }

    g_assets.loaded = true;
}

void UnloadGameAssets() {
    if (!g_assets.loaded) return;
    ShutdownArt3DBaker();
    UnloadTexSafe(g_assets.unitFemaleBase);
    UnloadTexSafe(g_assets.unitFemalePeasant);
    UnloadTexSafe(g_assets.unitFemaleArtisan);
    UnloadTexSafe(g_assets.unitFemaleRanger);
    UnloadTexSafe(g_assets.unitFemaleKnight);
    UnloadTexSafe(g_assets.unitFemaleMage);
    UnloadTexSafe(g_assets.unitFemaleCleric);
    UnloadTexSafe(g_assets.unitMaleBase);
    UnloadTexSafe(g_assets.unitMalePeasant);
    UnloadTexSafe(g_assets.unitMaleArtisan);
    UnloadTexSafe(g_assets.unitMaleRanger);
    UnloadTexSafe(g_assets.unitMaleKnight);
    UnloadTexSafe(g_assets.unitMaleLord);
    UnloadTexSafe(g_assets.unitMaleMage);

    UnloadTexSafe(g_assets.unitFemalePeasantBack);
    UnloadTexSafe(g_assets.unitFemaleKnightBack);
    UnloadTexSafe(g_assets.unitFemaleRangerBack);
    UnloadTexSafe(g_assets.unitFemaleMageBack);
    UnloadTexSafe(g_assets.unitMalePeasantBack);
    UnloadTexSafe(g_assets.unitMaleArtisanBack);
    UnloadTexSafe(g_assets.unitMaleKnightBack);
    UnloadTexSafe(g_assets.unitMaleLordBack);
    UnloadTexSafe(g_assets.actionsFemale);
    UnloadTexSafe(g_assets.actionsMale);

    UnloadTexSafe(g_assets.hairPonytail);
    UnloadTexSafe(g_assets.hairBob);
    UnloadTexSafe(g_assets.hairLong);
    UnloadTexSafe(g_assets.hairShortM);
    UnloadTexSafe(g_assets.hairWarriorBun);
    UnloadTexSafe(g_assets.hairElderWhite);
    UnloadTexSafe(g_assets.hairBeardedM);
    UnloadTexSafe(g_assets.helmHood);
    UnloadTexSafe(g_assets.helmKnight);
    UnloadTexSafe(g_assets.hairPonytailBack);
    UnloadTexSafe(g_assets.hairBobBack);
    UnloadTexSafe(g_assets.hairLongBack);
    UnloadTexSafe(g_assets.hairShortMBack);
    UnloadTexSafe(g_assets.hairWarriorBunBack);
    UnloadTexSafe(g_assets.hairElderWhiteBack);
    UnloadTexSafe(g_assets.helmHoodBack);
    UnloadTexSafe(g_assets.helmKnightBack);

    UnloadTexSafe(g_assets.wepIronSword);
    UnloadTexSafe(g_assets.wepRuneSword);
    UnloadTexSafe(g_assets.wepGreatsword);
    UnloadTexSafe(g_assets.wepLongbow);
    UnloadTexSafe(g_assets.wepCrossbow);
    UnloadTexSafe(g_assets.wepWoodStaff);
    UnloadTexSafe(g_assets.wepCrystalStaff);
    UnloadTexSafe(g_assets.toolAxe);
    UnloadTexSafe(g_assets.toolPickaxe);
    UnloadTexSafe(g_assets.toolHammer);
    UnloadTexSafe(g_assets.toolScythe);
    UnloadTexSafe(g_assets.wepSpear);
    UnloadTexSafe(g_assets.shieldKite);

    UnloadTexSafe(g_assets.monSlime);
    UnloadTexSafe(g_assets.monWolf);
    UnloadTexSafe(g_assets.monGoblin);
    UnloadTexSafe(g_assets.monOrc);
    UnloadTexSafe(g_assets.monSkeleton);
    UnloadTexSafe(g_assets.monDemonKnight);
    UnloadTexSafe(g_assets.monDragonBoss);
    UnloadTexSafe(g_assets.monOrcBack);
    UnloadTexSafe(g_assets.monWolfBack);

    UnloadTexSafe(g_assets.bldTownHall1);
    UnloadTexSafe(g_assets.bldTownHall2);
    UnloadTexSafe(g_assets.bldHut1);
    UnloadTexSafe(g_assets.bldHut2);
    UnloadTexSafe(g_assets.bldHut3);
    UnloadTexSafe(g_assets.bldFarm);
    UnloadTexSafe(g_assets.bldWoodcutter);
    UnloadTexSafe(g_assets.bldBlacksmith);
    UnloadTexSafe(g_assets.bldInn);
    UnloadTexSafe(g_assets.bldTavern);
    UnloadTexSafe(g_assets.bldWatchtower);
    UnloadTexSafe(g_assets.bldWardPylon);
    UnloadTexSafe(g_assets.bldMemorial);
    UnloadTexSafe(g_assets.bldWallPalisade);
    UnloadTexSafe(g_assets.bldMarketStall);
    UnloadTexSafe(g_assets.bldGuildHall);

    UnloadTexSafe(g_assets.dngCave);
    UnloadTexSafe(g_assets.dngCrypt);
    UnloadTexSafe(g_assets.dngCitadel);
    UnloadTexSafe(g_assets.treeOak);
    UnloadTexSafe(g_assets.treePine);
    UnloadTexSafe(g_assets.treeSwamp);
    UnloadTexSafe(g_assets.propIronVein);

    UnloadTexSafe(g_assets.bgTitle);
    UnloadTexSafe(g_assets.endMargrave);
    UnloadTexSafe(g_assets.endFreeCity);
    UnloadTexSafe(g_assets.endCitadel);
    UnloadTexSafe(g_assets.endArcane);

    UnloadTexSafe(g_assets.portLordKnight);
    UnloadTexSafe(g_assets.portLordScholar);
    UnloadTexSafe(g_assets.portLordCaptain);
    UnloadTexSafe(g_assets.portLordSmith);
    UnloadTexSafe(g_assets.portKnight);
    UnloadTexSafe(g_assets.portArcher);
    UnloadTexSafe(g_assets.portMage);
    UnloadTexSafe(g_assets.portCleric);
    UnloadTexSafe(g_assets.portRogue);
    UnloadTexSafe(g_assets.portEnvoy);

    UnloadTexSafe(g_assets.icGold);
    UnloadTexSafe(g_assets.icFood);
    UnloadTexSafe(g_assets.icWood);
    UnloadTexSafe(g_assets.icPop);
    UnloadTexSafe(g_assets.icArms);
    UnloadTexSafe(g_assets.icLand);
    UnloadTexSafe(g_assets.icBldKeep);
    UnloadTexSafe(g_assets.icBldHut);
    UnloadTexSafe(g_assets.icBldFarm);
    UnloadTexSafe(g_assets.icBldWood);
    UnloadTexSafe(g_assets.icBldSmith);
    UnloadTexSafe(g_assets.icBldInn);
    UnloadTexSafe(g_assets.icBldTavern);
    UnloadTexSafe(g_assets.icBldTower);
    UnloadTexSafe(g_assets.icBldWard);
    UnloadTexSafe(g_assets.icBldMemorial);
    UnloadTexSafe(g_assets.icBldWall);
    UnloadTexSafe(g_assets.icBldMarket);
    UnloadTexSafe(g_assets.icBldGuild);
    UnloadTexSafe(g_assets.icBldDungeon);
    UnloadTexSafe(g_assets.icSpring);
    UnloadTexSafe(g_assets.icSummer);
    UnloadTexSafe(g_assets.icAutumn);
    UnloadTexSafe(g_assets.icWinter);
    UnloadTexSafe(g_assets.icBloodMoon);
    UnloadTexSafe(g_assets.icEmoteAle);
    UnloadTexSafe(g_assets.icEmoteHeart);
    UnloadTexSafe(g_assets.icEmoteSword);
    UnloadTexSafe(g_assets.icEmoteCrown);
    UnloadTexSafe(g_assets.icEmoteFood);
    UnloadTexSafe(g_assets.icEmoteCamp);
    UnloadTexSafe(g_assets.icEmoteHeal);

    g_assets.loaded = false;
}

void ReloadGameAssets() {
    UnloadGameAssets();
    LoadGameAssets();
}

const GameAssets& GetAssets() { return g_assets; }
bool HasLoadedAssets() { return g_assets.loaded; }

bool DrawIsoBuildingSprite(const Texture2D& tex, Vector2 tileCenter, float drawWidth, float scale, float yOffset, Color tint, bool flipX) {
    if (tex.id == 0) return false;
    float w = drawWidth * scale;
    float h = w * ((float)tex.height / fmaxf(1.0f, (float)tex.width));
    float baseY = tileCenter.y + (TILE_HEIGHT * 0.5f) * scale + yOffset;
    Rectangle src = { 0.0f, 0.0f, flipX ? -(float)tex.width : (float)tex.width, (float)tex.height };
    Rectangle dst = { tileCenter.x - w * 0.5f, baseY - h, w, h };
    DrawTexturePro(tex, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, tint);
    return true;
}

static const Texture2D* PickUnitSheet(const NPC& npc, bool isBack) {
    bool isMale = (npc.gender == "Male");
    if (isBack) {
        if (npc.isLord && g_assets.unitMaleLordBack.id > 0) return &g_assets.unitMaleLordBack;
        if (npc.isAdventurer) {
            if (npc.advClass == ADV_WARRIOR) {
                if (isMale && (npc.archetype == ARCH_PALADIN || npc.adventurerLevel >= 5) && g_assets.unitMaleLordBack.id > 0) return &g_assets.unitMaleLordBack;
                return isMale ? &g_assets.unitMaleKnightBack : &g_assets.unitFemaleKnightBack;
            }
            if (npc.advClass == ADV_ARCHER) return isMale ? &g_assets.unitMaleArtisanBack : &g_assets.unitFemaleRangerBack;
            if (npc.advClass == ADV_MAGE || npc.advClass == ADV_CLERIC) {
                return isMale ? &g_assets.unitMaleLordBack : &g_assets.unitFemaleMageBack;
            }
        }
        if (npc.isGuard || npc.isMilitia) {
            return isMale ? &g_assets.unitMaleKnightBack : &g_assets.unitFemaleKnightBack;
        }
        if (npc.workplaceType == 2 || npc.workplaceType == 3) {
            return isMale ? &g_assets.unitMaleArtisanBack : &g_assets.unitFemaleRangerBack;
        }
        return isMale ? &g_assets.unitMalePeasantBack : &g_assets.unitFemalePeasantBack;
    }

    // Front sheets (SE/SW)
    if (npc.isLord) return &g_assets.unitMaleLord;
    if (npc.isAdventurer) {
        if (npc.advClass == ADV_WARRIOR) {
            if (isMale && (npc.archetype == ARCH_PALADIN || npc.adventurerLevel >= 5)) return &g_assets.unitMaleLord;
            return isMale ? &g_assets.unitMaleKnight : &g_assets.unitFemaleKnight;
        }
        if (npc.advClass == ADV_ARCHER) return isMale ? &g_assets.unitMaleRanger : &g_assets.unitFemaleRanger;
        if (npc.advClass == ADV_MAGE)   return isMale ? &g_assets.unitMaleMage   : &g_assets.unitFemaleMage;
        return isMale ? &g_assets.unitMaleMage : &g_assets.unitFemaleCleric;
    }
    if (npc.isGuard || npc.isMilitia) {
        if (npc.armorTier >= 1) return isMale ? &g_assets.unitMaleKnight : &g_assets.unitFemaleKnight;
        return isMale ? &g_assets.unitMaleRanger : &g_assets.unitFemaleRanger;
    }
    if (npc.workplaceType == 2 || npc.workplaceType == 3) {
        return isMale ? &g_assets.unitMaleArtisan : &g_assets.unitFemaleArtisan;
    }
    return isMale ? &g_assets.unitMalePeasant : &g_assets.unitFemalePeasant;
}

static const Texture2D* PickHairTex(const NPC& npc, bool isBack) {
    bool isMale = (npc.gender == "Male");
    if (npc.isLord) return isBack ? &g_assets.hairWarriorBunBack : &g_assets.hairWarriorBun;
    if ((npc.isAdventurer && npc.advClass == ADV_WARRIOR && npc.armorTier >= 1) ||
        (npc.isGuard && npc.armorTier >= 1)) {
        return isBack ? &g_assets.helmKnightBack : &g_assets.helmKnight;
    }
    if (npc.isAdventurer && npc.advClass == ADV_ARCHER) {
        return isBack ? &g_assets.helmHoodBack : &g_assets.helmHood;
    }
    int h = (npc.id >= 0 ? npc.id : 0) % 4;
    if (isMale) {
        if (h == 0) return isBack ? &g_assets.hairShortMBack : &g_assets.hairShortM;
        if (h == 1) return isBack ? &g_assets.hairShortMBack : &g_assets.hairBeardedM;
        if (h == 2) return isBack ? &g_assets.hairWarriorBunBack : &g_assets.hairWarriorBun;
        return isBack ? &g_assets.hairElderWhiteBack : &g_assets.hairElderWhite;
    } else {
        if (h == 0) return isBack ? &g_assets.hairPonytailBack : &g_assets.hairPonytail;
        if (h == 1) return isBack ? &g_assets.hairBobBack : &g_assets.hairBob;
        if (h == 2) return isBack ? &g_assets.hairLongBack : &g_assets.hairLong;
        return isBack ? &g_assets.hairPonytailBack : &g_assets.hairPonytail;
    }
}

static const Texture2D* PickWeaponTex(const NPC& npc) {
    if (npc.isLord) return (npc.weaponTier >= 2) ? &g_assets.wepRuneSword : &g_assets.wepGreatsword;
    if (npc.isAdventurer) {
        if (npc.advClass == ADV_WARRIOR) {
            if (npc.weaponTier >= 2) return &g_assets.wepRuneSword;
            if (npc.enhanceLevel >= 2 || npc.archetype == ARCH_BERSERKER) return &g_assets.wepGreatsword;
            return &g_assets.wepIronSword;
        }
        if (npc.advClass == ADV_ARCHER) return (npc.weaponTier >= 2) ? &g_assets.wepCrossbow : &g_assets.wepLongbow;
        if (npc.advClass == ADV_MAGE)   return (npc.weaponTier >= 2 || npc.adventurerLevel >= 3) ? &g_assets.wepCrystalStaff : &g_assets.wepWoodStaff;
        return (npc.weaponTier >= 2) ? &g_assets.wepCrystalStaff : &g_assets.wepWoodStaff;
    }
    if (npc.isMilitia || npc.isGuard) {
        return (npc.weaponTier >= 2) ? &g_assets.wepRuneSword : &g_assets.wepSpear;
    }
    if (npc.workplaceType == 1) return &g_assets.toolScythe;
    if (npc.workplaceType == 2 || npc.isForaging) return &g_assets.toolAxe;
    if (npc.workplaceType == 3) return &g_assets.toolHammer;
    return nullptr;
}

static bool DrawExtraActionPose(const NPC& npc, const Texture2D& actSheet, int cellIdx,
                                Vector2 footPos, float humanH, bool flipX, Color bodyTint,
                                float hopY, float headCxN, float headTopN, float footYN,
                                bool drawHair, float hairRotDeg = 0.0f) {
    if (actSheet.id == 0) return false;
    float cellDraw = humanH / 0.77f;
    float cellX0 = footPos.x + npc.knockbackX - cellDraw * 0.50f;
    float cellY0 = footPos.y + npc.knockbackY - hopY - cellDraw * footYN;

    DrawEllipse((int)(footPos.x + npc.knockbackX), (int)(footPos.y + npc.knockbackY) + 1,
                (int)(humanH * (cellIdx == 3 ? 0.36f : 0.24f)),
                (int)(humanH * (cellIdx == 3 ? 0.14f : 0.095f)), Color{ 8, 10, 14, 115 });

    float qw = (float)actSheet.width * 0.5f;
    float qh = (float)actSheet.height * 0.5f;
    int col = cellIdx % 2;
    int row = cellIdx / 2;
    Rectangle src = { col * qw, row * qh, flipX ? -qw : qw, qh };
    Rectangle dst = { cellX0, cellY0, cellDraw, cellDraw };
    DrawTexturePro(actSheet, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, bodyTint);

    if (drawHair) {
        const Texture2D* hair = PickHairTex(npc, false);
        if (hair && hair->id > 0) {
            float hcxN = flipX ? (1.0f - headCxN) : headCxN;
            float headW = ((npc.gender == "Male") ? 0.174f : 0.190f) * cellDraw;
            float hh = headW * 1.38f;
            float hw = hh * ((float)hair->width / fmaxf(1.0f, (float)hair->height));
            float hcx = cellX0 + hcxN * cellDraw;
            float htop = cellY0 + headTopN * cellDraw;
            Rectangle hSrc = { 0.0f, 0.0f, flipX ? -(float)hair->width : (float)hair->width, (float)hair->height };
            if (fabsf(hairRotDeg) > 0.1f) {
                float rot = flipX ? -hairRotDeg : hairRotDeg;
                Rectangle hDst = { hcx, htop + hh * 0.44f, hw, hh };
                DrawTexturePro(*hair, hSrc, hDst, Vector2{ hw * 0.5f, hh * 0.5f }, rot, bodyTint);
            } else {
                float dx = flipX ? (hcx - hw * 0.36f) : (hcx - hw * 0.64f);
                float dy = htop - hh * 0.19f;
                DrawTexturePro(*hair, hSrc, Rectangle{ dx, dy, hw, hh }, Vector2{ 0.0f, 0.0f }, 0.0f, bodyTint);
            }
        }
    }
    return true;
}

bool DrawModularUnitSprite(const NPC& npc, Vector2 footPos, bool isBusy, float time) {
    if (!g_assets.loaded) return false;
    bool isMale = (npc.gender == "Male");
    float humanH = npc.isLord ? 39.0f : (npc.isAdventurer ? 36.0f : (isMale ? 34.0f : 32.0f));
    if (!npc.isLord && !npc.isAdventurer) {
        if (npc.ageStage == AGE_CHILD) humanH *= 0.72f;
        else if (npc.ageStage == AGE_YOUTH) humanH *= 0.92f;
    }

    // True 4-direction facing from NPC runtime state: 0=SE, 1=SW, 2=NE, 3=NW
    int dir = npc.facingDir;
    bool isBack = (dir == 2 || dir == 3);
    bool flipX = (dir == 1 || dir == 3);

    // Hit-flash bright white tint or frostbite chill tint
    Color bodyTint = WHITE;
    if (npc.hitFlashTimer > 0.09f) bodyTint = Color{ 255, 220, 215, 255 };
    else if (npc.hasFrostbite || npc.warmth < 25.0f) bodyTint = Color{ 205, 228, 255, 255 };

    // === M7 OPTION 3: LIVE IN-GAME 3D (.glb) -> PIXEL SHADER CACHED UNIT RENDERER ===
    // Dynamically dresses each NPC in their actual 3D armor/class/hair/helm/weapon/shield & caches on GPU!
    if (IsArt3DBakerReady()) {
        const BakedCharSheets3D* sheets3d = GetOrBakeNpcSheets3D(npc);
        if (sheets3d && sheets3d->valid) {
            const RenderTexture2D& sh = isBack ? sheets3d->back512 : sheets3d->front512;
            bool moving = (!npc.path.empty() && npc.targetNodeIndex < (int)npc.path.size());
            int frameIdx = 0;
            float strideHop = 0.0f;
            float lungeX = 0.0f;
            float lungeY = 0.0f;
            float breathSX = 1.0f;
            float breathSY = 1.0f;

            if (npc.isSleeping) {
                float cellDraw = humanH / 0.66f;
                DrawEllipse((int)(footPos.x + npc.knockbackX), (int)(footPos.y + npc.knockbackY) + 1,
                            (int)(humanH * 0.34f), (int)(humanH * 0.13f), Color{ 8, 10, 14, 110 });
                Rectangle src{ 0.0f, 256.0f, flipX ? -256.0f : 256.0f, -256.0f };
                Rectangle dst{ footPos.x + npc.knockbackX, footPos.y + npc.knockbackY - cellDraw * 0.18f, cellDraw * 0.92f, cellDraw * 0.92f };
                DrawTexturePro(sh.texture, src, dst, Vector2{ dst.width * 0.5f, dst.height * 0.55f },
                               flipX ? 74.0f : -74.0f, Color{ 210, 218, 238, 255 });
                return true;
            }

            if (npc.attackAnimTimer > 0.0f) {
                if (npc.attackAnimKind == 2 && !isBack) {
                    Color runeCol = (npc.advClass == ADV_CLERIC) ? COLOR_GOLD : Color{ 138, 198, 255, 220 };
                    float rPulse = 1.0f + 0.14f * sinf(time * 16.0f);
                    DrawEllipse((int)footPos.x, (int)footPos.y + 1, (int)(16.0f * rPulse), (int)(7.5f * rPulse), Color{ runeCol.r, runeCol.g, runeCol.b, 55 });
                    DrawEllipseLines((int)footPos.x, (int)footPos.y + 1, 16.0f * rPulse, 7.5f * rPulse, runeCol);
                    strideHop = 1.5f * sinf(time * 10.0f);
                    frameIdx = 3;
                } else if (npc.attackAnimTimer > 0.28f) {
                    frameIdx = 0;
                    lungeX = flipX ? 2.0f : -2.0f;
                } else if (npc.attackAnimTimer > 0.08f) {
                    frameIdx = 3;
                    lungeX = flipX ? -4.5f : 4.5f;
                    lungeY = isBack ? -2.2f : 2.2f;
                } else {
                    frameIdx = 0;
                }
            } else if (isBusy && !moving) {
                float cyc = fmodf(time * 2.2f + (float)npc.id * 0.37f, 1.0f);
                frameIdx = (cyc > 0.62f) ? 3 : 0;
            } else if (moving) {
                static const int walkSeq[4] = { 0, 1, 0, 2 };
                float wPhase = npc.walkTimer * 7.6f;
                frameIdx = walkSeq[((int)wPhase) & 3];
                strideHop = fabsf(sinf(wPhase * 1.5708f)) * 2.2f;
            } else {
                frameIdx = 0;
                float b = sinf(time * 2.8f + (float)npc.id * 1.13f);
                breathSY = 1.0f + 0.020f * b;
                breathSX = 1.0f - 0.012f * b;
            }

            // Slightly larger cellDraw (humanH / 0.66f) accounts for generous 2.15 ortho weapon/hair framing
            float cellDraw = humanH / 0.66f;
            float drawW = cellDraw * breathSX;
            float drawH = cellDraw * breathSY;
            float fx = footPos.x + npc.knockbackX + lungeX;
            float fy = footPos.y + npc.knockbackY + lungeY;
            float shScale = 1.0f - strideHop * 0.03f;
            DrawEllipse((int)fx, (int)fy + 1, (int)(humanH * 0.24f * shScale), (int)(humanH * 0.095f * shScale), Color{ 8, 10, 14, 118 });

            int col = frameIdx % 2;
            int row = frameIdx / 2;
            float srcX = (float)(col * 256);
            float srcY = (float)((1 - row) * 256);
            Rectangle src{ srcX, srcY, flipX ? -256.0f : 256.0f, -256.0f };
            Rectangle dst{ fx - drawW * 0.50f, fy - strideHop - drawH * 0.855f, drawW, drawH };
            DrawTexturePro(sh.texture, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, bodyTint);
            return true;
        }
    }

    // --- SPECIAL POSE 1: SLEEPING / LYING DOWN (F3 of actions sheet) ---
    if (npc.isSleeping) {
        const Texture2D& act = isMale ? g_assets.actionsMale : g_assets.actionsFemale;
        if (act.id > 0) {
            DrawExtraActionPose(npc, act, 3, footPos, humanH * 0.94f, flipX, Color{ 215, 222, 240, 255 },
                                0.0f, isMale ? 0.215f : 0.221f, isMale ? 0.254f : 0.238f,
                                isMale ? 0.80f : 0.75f, true, -55.0f);
            return true;
        }
    }

    // --- SPECIAL POSE 2: HIT STAGGER RECOIL (F2 of actions sheet during hitFlash) ---
    if (npc.hitFlashTimer > 0.05f && !isBack) {
        const Texture2D& act = isMale ? g_assets.actionsMale : g_assets.actionsFemale;
        if (act.id > 0) {
            DrawExtraActionPose(npc, act, 2, footPos, humanH, flipX, bodyTint,
                                1.5f, isMale ? 0.355f : 0.381f, isMale ? 0.074f : 0.070f,
                                isMale ? 0.820f : 0.816f, true, 0.0f);
            return true;
        }
    }

    // --- SPECIAL POSE 3: EXTRA ACTION ANIMATIONS (Gender-Matched so characters never swap gender mid-action!) ---
    if (npc.attackAnimTimer > 0.0f && !isBack) {
        if (npc.attackAnimKind == 2) {
            // Arcane / Holy Rune Halo Under Feet (works for BOTH male & female casters!)
            Color runeCol = (npc.advClass == ADV_CLERIC) ? COLOR_GOLD : Color{ 138, 198, 255, 220 };
            float rPulse = 1.0f + 0.14f * sinf(time * 16.0f);
            DrawEllipse((int)footPos.x, (int)footPos.y + 1, (int)(16.0f * rPulse), (int)(7.5f * rPulse), Color{ runeCol.r, runeCol.g, runeCol.b, 55 });
            DrawEllipseLines((int)footPos.x, (int)footPos.y + 1, 16.0f * rPulse, 7.5f * rPulse, runeCol);
            if (!isMale && g_assets.actionsFemale.id > 0) {
                DrawExtraActionPose(npc, g_assets.actionsFemale, 1, footPos, humanH, flipX, bodyTint,
                                    2.0f * sinf(time * 10.0f), 0.460f, 0.090f, 0.859f, true, 0.0f);
                return true;
            }
        } else if (npc.attackAnimKind == 1 && !isMale && g_assets.actionsFemale.id > 0) {
            // Bow / Ranged Aim Pose (F0 of actionsFemale — female archers/rangers only)
            DrawExtraActionPose(npc, g_assets.actionsFemale, 0, footPos, humanH, flipX, bodyTint,
                                0.0f, 0.477f, 0.086f, 0.832f, true, 0.0f);
            const Texture2D* bow = PickWeaponTex(npc);
            if (bow && bow->id > 0) {
                float cellDraw = humanH / 0.77f;
                float bx = footPos.x + (flipX ? -cellDraw * 0.24f : cellDraw * 0.24f);
                float by = footPos.y - cellDraw * 0.45f;
                float wh = humanH * 0.62f;
                float ww = wh * ((float)bow->width / fmaxf(1.0f, (float)bow->height));
                Rectangle wSrc = { 0.0f, 0.0f, flipX ? -(float)bow->width : (float)bow->width, (float)bow->height };
                DrawTexturePro(*bow, wSrc, Rectangle{ bx, by, ww, wh }, Vector2{ ww * 0.5f, wh * 0.5f }, flipX ? -8.0f : 8.0f, WHITE);
            }
            return true;
        } else if (npc.attackAnimKind == 4 && isMale && g_assets.actionsMale.id > 0) {
            // Tavern Cheer / Level-Up Celebration (F1 of actionsMale — male characters only)
            float cheerHop = fabsf(sinf(npc.attackAnimTimer * 14.0f)) * 5.0f;
            DrawExtraActionPose(npc, g_assets.actionsMale, 1, footPos, humanH, flipX, bodyTint,
                                cheerHop, 0.485f, 0.115f, 0.883f, true, 0.0f);
            return true;
        } else if (npc.attackAnimKind == 3 && isMale && npc.attackAnimTimer > 0.20f && g_assets.actionsMale.id > 0) {
            // Overhead Work/Chop Windup (F0 of actionsMale — male workers only)
            DrawExtraActionPose(npc, g_assets.actionsMale, 0, footPos, humanH, flipX, bodyTint,
                                1.5f, 0.494f, 0.100f, 0.883f, true, 0.0f);
            const Texture2D* tool = PickWeaponTex(npc);
            if (tool && tool->id > 0) {
                float cellDraw = humanH / 0.77f;
                float tx = footPos.x + (flipX ? cellDraw * 0.05f : -cellDraw * 0.05f);
                float ty = footPos.y - cellDraw * 0.86f;
                float wh = humanH * 0.60f;
                float ww = wh * ((float)tool->width / fmaxf(1.0f, (float)tool->height));
                Rectangle wSrc = { 0.0f, 0.0f, flipX ? -(float)tool->width : (float)tool->width, (float)tool->height };
                DrawTexturePro(*tool, wSrc, Rectangle{ tx, ty, ww, wh }, Vector2{ ww * 0.5f, wh * 0.80f }, flipX ? 38.0f : -38.0f, WHITE);
            }
            return true;
        }
    }

    // --- STANDARD 4-DIRECTION SHEET (Front SE/SW or Back NE/NW!) ---
    const Texture2D* sheet = PickUnitSheet(npc, isBack);
    if (!sheet || sheet->id == 0) {
        isBack = false;
        sheet = PickUnitSheet(npc, false);
        if (!sheet || sheet->id == 0) return false;
    }

    // Determine smooth 4-phase walk stride OR 3-stage melee attack lunge OR breathing idle
    bool moving = (!npc.path.empty() && npc.targetNodeIndex < (int)npc.path.size());
    int frameIdx = 0;
    float strideHop = 0.0f;
    float lungeX = 0.0f;
    float lungeY = 0.0f;
    float breathSX = 1.0f;
    float breathSY = 1.0f;
    float wepExtraAng = 0.0f;

    if (npc.attackAnimTimer > 0.0f) {
        if (npc.attackAnimTimer > 0.28f) {
            // Anticipation windup
            frameIdx = 0;
            wepExtraAng = -48.0f;
            lungeX = flipX ? 2.0f : -2.0f;
        } else if (npc.attackAnimTimer > 0.08f) {
            // Active Attack / Strike Lunge F3!
            frameIdx = 3;
            lungeX = flipX ? -4.5f : 4.5f;
            lungeY = isBack ? -2.2f : 2.2f;
        } else {
            frameIdx = 0;
            wepExtraAng = 22.0f;
        }
    } else if (isBusy && !moving) {
        // Periodic tool/craft strike rhythm when working in place
        float cyc = fmodf(time * 2.2f + (float)npc.id * 0.37f, 1.0f);
        frameIdx = (cyc > 0.62f) ? 3 : 0;
        if (cyc > 0.42f && cyc <= 0.62f) wepExtraAng = -44.0f;
    } else if (moving) {
        // Smooth 4-phase stride loop: Idle -> Step A -> Idle -> Step B with soft vertical hop!
        static const int walkSeq[4] = { 0, 1, 0, 2 };
        float wPhase = npc.walkTimer * 7.6f;
        frameIdx = walkSeq[((int)wPhase) & 3];
        strideHop = fabsf(sinf(wPhase * 1.5708f)) * 2.2f;
    } else {
        // Living organic idle breathing squash-and-stretch!
        frameIdx = 0;
        float b = sinf(time * 2.8f + (float)npc.id * 1.13f);
        breathSY = 1.0f + 0.020f * b;
        breathSX = 1.0f - 0.012f * b;
    }

    // Measured normalized anchor tables for Front vs Back (Female & Male)
    static const float fFrontHeadCx[4]  = { 0.512f, 0.511f, 0.513f, 0.510f };
    static const float fFrontHeadTop[4] = { 0.082f, 0.100f, 0.102f, 0.129f };
    static const float fFrontFootY[4]   = { 0.857f, 0.881f, 0.869f, 0.869f };
    static const float fFrontHandX[4]   = { 0.618f, 0.658f, 0.586f, 0.734f };
    static const float fFrontHandY[4]   = { 0.508f, 0.492f, 0.524f, 0.480f };

    static const float mFrontHeadCx[4]  = { 0.509f, 0.493f, 0.496f, 0.488f };
    static const float mFrontHeadTop[4] = { 0.082f, 0.092f, 0.094f, 0.127f };
    static const float mFrontFootY[4]   = { 0.846f, 0.857f, 0.879f, 0.883f };
    static const float mFrontHandX[4]   = { 0.621f, 0.668f, 0.594f, 0.742f };
    static const float mFrontHandY[4]   = { 0.500f, 0.488f, 0.523f, 0.484f };

    static const float fBackHeadCx[4]   = { 0.508f, 0.500f, 0.512f, 0.508f };
    static const float fBackHeadTop[4]  = { 0.070f, 0.086f, 0.090f, 0.105f };
    static const float fBackFootY[4]    = { 0.855f, 0.855f, 0.855f, 0.840f };
    static const float fBackHandX[4]    = { 0.620f, 0.650f, 0.640f, 0.745f };
    static const float fBackHandY[4]    = { 0.505f, 0.485f, 0.500f, 0.440f };

    static const float mBackHeadCx[4]   = { 0.500f, 0.496f, 0.500f, 0.492f };
    static const float mBackHeadTop[4]  = { 0.074f, 0.082f, 0.082f, 0.102f };
    static const float mBackFootY[4]    = { 0.832f, 0.809f, 0.793f, 0.824f };
    static const float mBackHandX[4]    = { 0.625f, 0.655f, 0.640f, 0.745f };
    static const float mBackHandY[4]    = { 0.495f, 0.475f, 0.490f, 0.435f };

    static const float wepAngFront[4]   = { 44.0f, 32.0f, 54.0f, 104.0f };
    static const float wepAngBack[4]    = { 34.0f, 24.0f, 42.0f, 74.0f };

    float cellDraw = humanH / 0.77f;
    float drawW = cellDraw * breathSX;
    float drawH = cellDraw * breathSY;
    float footYNorm = isBack
        ? (isMale ? mBackFootY[frameIdx] : fBackFootY[frameIdx])
        : (isMale ? mFrontFootY[frameIdx] : fFrontFootY[frameIdx]);

    float fx = footPos.x + npc.knockbackX + lungeX;
    float fy = footPos.y + npc.knockbackY + lungeY;
    float cellX0 = fx - drawW * 0.50f;
    float cellY0 = fy - strideHop - drawH * footYNorm;

    // Ground contact shadow (shrinks slightly when hopping mid-stride!)
    float shScale = 1.0f - strideHop * 0.03f;
    DrawEllipse((int)fx, (int)fy + 1, (int)(humanH * 0.24f * shScale), (int)(humanH * 0.095f * shScale), Color{ 8, 10, 14, 118 });

    float qw = (float)sheet->width * 0.5f;
    float qh = (float)sheet->height * 0.5f;
    int col = frameIdx % 2;
    int row = frameIdx / 2;
    Rectangle bodySrc = { col * qw, row * qh, flipX ? -qw : qw, qh };
    Rectangle bodyDst = { cellX0, cellY0, drawW, drawH };

    const Texture2D* wep = PickWeaponTex(npc);
    auto drawWeapon = [&]() {
        if (!wep || wep->id == 0) return;
        float hxNorm = isBack
            ? (isMale ? mBackHandX[frameIdx] : fBackHandX[frameIdx])
            : (isMale ? mFrontHandX[frameIdx] : fFrontHandX[frameIdx]);
        float hyNorm = isBack
            ? (isMale ? mBackHandY[frameIdx] : fBackHandY[frameIdx])
            : (isMale ? mFrontHandY[frameIdx] : fFrontHandY[frameIdx]);
        if (flipX) hxNorm = 1.0f - hxNorm;
        float hx = cellX0 + hxNorm * drawW;
        float hy = cellY0 + hyNorm * drawH;
        float wh = humanH * 0.62f;
        float ww = wh * ((float)wep->width / fmaxf(1.0f, (float)wep->height));
        float ang = (isBack ? wepAngBack[frameIdx] : wepAngFront[frameIdx]) + wepExtraAng;
        if (flipX) ang = -ang;
        Rectangle wSrc = { 0.0f, 0.0f, flipX ? -(float)wep->width : (float)wep->width, (float)wep->height };
        DrawTexturePro(*wep, wSrc, Rectangle{ hx, hy, ww, wh }, Vector2{ ww * 0.50f, wh * 0.80f }, ang, bodyTint);
    };

    // Draw weapon behind torso when facing away (Back view) or non-attack Front frames
    if (isBack || frameIdx != 3) drawWeapon();

    DrawTexturePro(*sheet, bodySrc, bodyDst, Vector2{ 0.0f, 0.0f }, 0.0f, bodyTint);

    if (!isBack && frameIdx == 3) drawWeapon();

    // Modular 3/4 Hair or Helmet (Front vs Back matched cleanly!)
    const Texture2D* hair = PickHairTex(npc, isBack);
    if (hair && hair->id > 0) {
        float hcxNorm = isBack
            ? (isMale ? mBackHeadCx[frameIdx] : fBackHeadCx[frameIdx])
            : (isMale ? mFrontHeadCx[frameIdx] : fFrontHeadCx[frameIdx]);
        float htopNorm = isBack
            ? (isMale ? mBackHeadTop[frameIdx] : fBackHeadTop[frameIdx])
            : (isMale ? mFrontHeadTop[frameIdx] : fFrontHeadTop[frameIdx]);
        if (flipX) hcxNorm = 1.0f - hcxNorm;

        float headW = (isMale ? 0.172f : 0.188f) * drawW;
        float hh = headW * (isBack ? 1.44f : 1.40f);
        float hw = hh * ((float)hair->width / fmaxf(1.0f, (float)hair->height));
        float hcx = cellX0 + hcxNorm * drawW;
        float htop = cellY0 + htopNorm * drawH;
        float dx = isBack
            ? (flipX ? (hcx - hw * 0.44f) : (hcx - hw * 0.56f))
            : (flipX ? (hcx - hw * 0.36f) : (hcx - hw * 0.64f));
        float dy = htop - hh * (isBack ? 0.14f : 0.19f);
        Rectangle hSrc = { 0.0f, 0.0f, flipX ? -(float)hair->width : (float)hair->width, (float)hair->height };
        DrawTexturePro(*hair, hSrc, Rectangle{ dx, dy, hw, hh }, Vector2{ 0.0f, 0.0f }, 0.0f, bodyTint);
    }

    // Off-hand kite shield for Warriors & Militia (visible cleanly in front view!)
    if (!isBack && (npc.isMilitia || (npc.isAdventurer && npc.advClass == ADV_WARRIOR)) && g_assets.shieldKite.id > 0) {
        float sxNorm = flipX ? 0.63f : 0.37f;
        float sh = humanH * 0.36f;
        float sw = sh * ((float)g_assets.shieldKite.width / fmaxf(1.0f, (float)g_assets.shieldKite.height));
        Rectangle sSrc = { 0.0f, 0.0f, (float)g_assets.shieldKite.width, (float)g_assets.shieldKite.height };
        Rectangle sDst = { cellX0 + sxNorm * drawW - sw * 0.5f, cellY0 + 0.51f * drawH - sh * 0.5f, sw, sh };
        DrawTexturePro(g_assets.shieldKite, sSrc, sDst, Vector2{ 0.0f, 0.0f }, 0.0f, bodyTint);
    }

    return true;
}

// Evil-Hunter-Tycoon-Style Floating Pixel Speech / Emotion Bubble
void DrawNpcEmoteBubble(const NPC& npc, Vector2 footPos, float time) {
    if (!g_assets.loaded) return;
    int ek = npc.emoteKind;
    float alpha = 1.0f;

    // Auto-surface gentle status emotes even when no timed event emote is active
    if (npc.emoteTimer <= 0.0f) {
        if (npc.isSleeping) ek = 2;
        else if (npc.tavernDwellTimer > 0.0f) ek = 1;
        else if (npc.hunger < 28.0f) ek = 3;
        else if (npc.hasFrostbite || npc.warmth < 25.0f) ek = 4;
        else return;
        // Subtle gentle periodic show so town stays lively without visual spam
        float cyc = fmodf(time * 0.45f + (float)npc.id * 0.29f, 1.0f);
        if (ek != 1 && ek != 2 && cyc > 0.48f) return;
    } else if (npc.emoteTimer < 0.35f) {
        alpha = npc.emoteTimer / 0.35f;
    }

    const Texture2D* ic = nullptr;
    Color rim = COLOR_GOLD;
    switch (ek) {
        case 1: ic = &g_assets.icEmoteAle;   rim = COLOR_GOLD;    break;
        case 2: ic = &g_assets.icEmoteCamp;  rim = COLOR_SLEEP;   break;
        case 3: ic = &g_assets.icEmoteFood;  rim = COLOR_HUNGER;  break;
        case 4: ic = &g_assets.icWinter;     rim = COLOR_WARMTH;  break;
        case 5: ic = &g_assets.icGold;       rim = COLOR_GOLD;    break;
        case 6: ic = &g_assets.icEmoteSword; rim = COLOR_HEALTH;  break;
        case 7: ic = &g_assets.icEmoteCrown; rim = COLOR_GOLD;    break;
        case 8: ic = &g_assets.icBldSmith;   rim = COLOR_FIREWOOD;break;
        case 9: ic = &g_assets.icEmoteHeal;  rim = COLOR_SURPLUS; break;
        default: return;
    }
    if (!ic || ic->id == 0) return;

    float bob = sinf(time * 5.0f + (float)npc.id) * 1.8f;
    bool hasTag = (npc.isAdventurer || npc.isLord || npc.isMilitia);
    float bx = footPos.x + (hasTag ? 0.0f : 11.0f);
    float by = footPos.y - (npc.isSleeping ? 26.0f : (hasTag ? 66.0f : 48.0f)) + bob;
    unsigned char aBg = (unsigned char)(228.0f * alpha);
    unsigned char aFg = (unsigned char)(255.0f * alpha);

    Rectangle pill = { bx - 11.0f, by - 11.0f, 22.0f, 20.0f };
    DrawRectangleRounded(pill, 0.32f, 4, Color{ 20, 22, 28, aBg });
    DrawRectangleRoundedLinesEx(pill, 0.32f, 4, 1.0f, Color{ rim.r, rim.g, rim.b, aFg });
    // Tiny speech pointer tail
    DrawTriangle(Vector2{ bx - 3.0f, by + 9.0f }, Vector2{ bx, by + 13.0f }, Vector2{ bx + 3.0f, by + 9.0f }, Color{ 20, 22, 28, aBg });
    DrawTexturePro(*ic, Rectangle{ 0, 0, (float)ic->width, (float)ic->height },
                   Rectangle{ bx - 7.5f, by - 8.0f, 15.0f, 15.0f }, Vector2{ 0, 0 }, 0.0f, Color{ 255, 255, 255, aFg });
}

bool DrawMonsterSheetSprite(const Monster& mon, Vector2 footPos, float time) {
    if (!g_assets.loaded) return false;
    bool isBack = (mon.facingDir == 2 || mon.facingDir == 3);
    bool flipX = (mon.facingDir == 1 || mon.facingDir == 3);

    const Texture2D* sheet = nullptr;
    float drawCell = 46.0f;

    if (mon.isBoss && mon.type == DEMON_KNIGHT && g_assets.monDragonBoss.id > 0) {
        sheet = &g_assets.monDragonBoss;
        drawCell = 80.0f;
    } else if (mon.type == SLIME) {
        sheet = &g_assets.monSlime;
        drawCell = mon.isBoss ? 50.0f : 36.0f;
    } else if (mon.type == WOLF) {
        sheet = (isBack && g_assets.monWolfBack.id > 0) ? &g_assets.monWolfBack : &g_assets.monWolf;
        drawCell = mon.isBoss ? 58.0f : 46.0f;
    } else if (mon.type == ORC) {
        if (!mon.isBoss && (mon.id % 4 == 1) && g_assets.monGoblin.id > 0) {
            sheet = &g_assets.monGoblin;
            drawCell = 44.0f;
        } else if (!mon.isBoss && (mon.id % 4 == 2) && g_assets.monSkeleton.id > 0) {
            sheet = &g_assets.monSkeleton;
            drawCell = 48.0f;
        } else {
            sheet = (isBack && g_assets.monOrcBack.id > 0) ? &g_assets.monOrcBack : &g_assets.monOrc;
            drawCell = mon.isBoss ? 66.0f : 52.0f;
        }
    } else {
        sheet = &g_assets.monDemonKnight;
        drawCell = mon.isBoss ? 74.0f : 58.0f;
    }
    if (!sheet || sheet->id == 0) return false;

    int frameIdx = 0;
    float hop = 0.0f;
    float lungeX = 0.0f;
    float lungeY = 0.0f;
    if (mon.attackAnimTimer > 0.0f) {
        frameIdx = (mon.attackAnimTimer > 0.10f) ? 3 : 0;
        lungeX = flipX ? -5.0f : 5.0f;
        lungeY = isBack ? -2.5f : 2.5f;
    } else {
        static const int mWalk[4] = { 0, 1, 0, 2 };
        float ph = mon.walkTimer * 6.2f + time * 0.4f;
        frameIdx = mWalk[((int)ph) & 3];
        hop = fabsf(sinf(ph * 1.5708f)) * (mon.type == SLIME ? 4.5f : 2.2f);
    }

    float fx = footPos.x + mon.knockbackX + lungeX;
    float fy = footPos.y + mon.knockbackY + lungeY;
    DrawEllipse((int)fx, (int)fy + 1, (int)(drawCell * 0.24f), (int)(drawCell * 0.09f), Color{ 8, 10, 14, 128 });

    float qw = (float)sheet->width * 0.5f;
    float qh = (float)sheet->height * 0.5f;
    int col = frameIdx % 2;
    int row = frameIdx / 2;
    Rectangle src = { col * qw, row * qh, flipX ? -qw : qw, qh };
    Rectangle dst = { fx - drawCell * 0.50f, fy - hop - drawCell * 0.82f, drawCell, drawCell };

    Color tint = WHITE;
    if (mon.hitFlashTimer > 0.08f) tint = Color{ 255, 210, 200, 255 };
    else if (mon.poisonTimer > 0.0f) tint = Color{ 175, 255, 185, 255 };
    DrawTexturePro(*sheet, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, tint);
    return true;
}

const Texture2D* GetBuildingIconTex(BuildingType bt) {
    if (!g_assets.loaded) return nullptr;
    switch (bt) {
        case TOWN_HALL:          return (g_assets.icBldKeep.id > 0)     ? &g_assets.icBldKeep     : nullptr;
        case PEASANT_HUT:        return (g_assets.icBldHut.id > 0)      ? &g_assets.icBldHut      : nullptr;
        case FARMLAND:           return (g_assets.icBldFarm.id > 0)     ? &g_assets.icBldFarm     : nullptr;
        case WOODCUTTER:         return (g_assets.icBldWood.id > 0)     ? &g_assets.icBldWood     : nullptr;
        case BLACKSMITH:         return (g_assets.icBldSmith.id > 0)    ? &g_assets.icBldSmith    : nullptr;
        case ADVENTURER_LODGING: return (g_assets.icBldInn.id > 0)      ? &g_assets.icBldInn      : nullptr;
        case TAVERN:             return (g_assets.icBldTavern.id > 0)   ? &g_assets.icBldTavern   : nullptr;
        case WATCHTOWER:         return (g_assets.icBldTower.id > 0)    ? &g_assets.icBldTower    : nullptr;
        case WARD_PYLON:         return (g_assets.icBldWard.id > 0)     ? &g_assets.icBldWard     : nullptr;
        case MEMORIAL:           return (g_assets.icBldMemorial.id > 0) ? &g_assets.icBldMemorial : nullptr;
        case INFIRMARY:          return (g_assets.icEmoteHeal.id > 0)   ? &g_assets.icEmoteHeal   : nullptr;
        case FENCE:              return (g_assets.icBldWall.id > 0)     ? &g_assets.icBldWall     : nullptr;
        case TOWN_SQUARE:        return (g_assets.icBldMarket.id > 0)   ? &g_assets.icBldMarket   : nullptr;
        default:                 return nullptr;
    }
}

const Texture2D* GetLordOriginPortraitTex(LordOrigin origin) {
    if (!g_assets.loaded) return nullptr;
    switch (origin) {
        case LORD_KNIGHT:  return (g_assets.portLordKnight.id > 0)  ? &g_assets.portLordKnight  : nullptr;
        case LORD_SCHOLAR: return (g_assets.portLordScholar.id > 0) ? &g_assets.portLordScholar : nullptr;
        case LORD_CAPTAIN: return (g_assets.portLordCaptain.id > 0) ? &g_assets.portLordCaptain : nullptr;
        case LORD_SMITH:   return (g_assets.portLordSmith.id > 0)   ? &g_assets.portLordSmith   : nullptr;
        default:           return nullptr;
    }
}

const Texture2D* GetEndingIllustrationTex(EndingType ending) {
    if (!g_assets.loaded) return nullptr;
    switch (ending) {
        case ENDING_IMPERIAL_MARGRAVE: return (g_assets.endMargrave.id > 0) ? &g_assets.endMargrave : nullptr;
        case ENDING_GOLDEN_FREE_CITY:  return (g_assets.endFreeCity.id > 0) ? &g_assets.endFreeCity : nullptr;
        case ENDING_IRON_CITADEL:      return (g_assets.endCitadel.id > 0)  ? &g_assets.endCitadel  : nullptr;
        case ENDING_ARCANE_HEGEMONY:   return (g_assets.endArcane.id > 0)   ? &g_assets.endArcane   : nullptr;
        default:                       return nullptr;
    }
}

const Texture2D* GetNpcPortraitTex(const NPC& npc) {
    if (!g_assets.loaded) return nullptr;
    if (npc.isLord) return (g_assets.portLordKnight.id > 0) ? &g_assets.portLordKnight : nullptr;
    if (npc.isAdventurer) {
        if (npc.advClass == ADV_WARRIOR) return (g_assets.portKnight.id > 0) ? &g_assets.portKnight : nullptr;
        if (npc.advClass == ADV_ARCHER)  return (g_assets.portArcher.id > 0) ? &g_assets.portArcher : nullptr;
        if (npc.advClass == ADV_MAGE)    return (g_assets.portMage.id > 0)   ? &g_assets.portMage   : nullptr;
        return (g_assets.portCleric.id > 0) ? &g_assets.portCleric : nullptr;
    }
    if (npc.isGuard || npc.isMilitia) return (g_assets.portKnight.id > 0) ? &g_assets.portKnight : nullptr;
    return (npc.id % 2 == 0)
        ? ((g_assets.portRogue.id > 0) ? &g_assets.portRogue : nullptr)
        : ((g_assets.portEnvoy.id > 0) ? &g_assets.portEnvoy : nullptr);
}
