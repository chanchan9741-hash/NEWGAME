using System.Collections.Generic;
using System.IO;
using Godot;

namespace MedievalKeep;

public sealed class AssetBank
{
    private readonly Dictionary<string, Texture2D> _textures = new();

    public string WorkspaceRoot { get; }
    public int LoadedCount => _textures.Count;

    public AssetBank(string workspaceRoot)
    {
        WorkspaceRoot = workspaceRoot;
        LoadAll();
    }

    public Texture2D? Get(string relPath) =>
        _textures.TryGetValue(relPath, out Texture2D? tex) ? tex : null;

    public bool Has(string relPath) => _textures.ContainsKey(relPath);

    private void LoadAll()
    {
        string assetsDir = Path.Combine(WorkspaceRoot, "assets");
        if (!Directory.Exists(assetsDir)) return;

        string[] paths =
        {
            // Illustrations
            "illustrations/title_bg.png",
            "illustrations/ending_margrave.png",
            "illustrations/ending_citadel.png",
            "illustrations/ending_free_city.png",
            "illustrations/ending_arcane.png",

            // Portraits
            "portraits/lord_knight.png",
            "portraits/lord_scholar.png",
            "portraits/lord_captain.png",
            "portraits/lord_smith.png",
            "portraits/portrait_knight.png",
            "portraits/portrait_archer.png",
            "portraits/portrait_mage.png",
            "portraits/portrait_cleric.png",
            "portraits/portrait_rogue.png",
            "portraits/portrait_envoy.png",

            // Resource & HUD Icons
            "icons/icon_gold.png",
            "icons/icon_food.png",
            "icons/icon_wood.png",
            "icons/icon_population.png",
            "icons/icon_weapon_gear.png",
            "icons/icon_armor_gear.png",
            "icons/icon_herbs.png",
            "icons/icon_wld_seal.png",
            "icons/icon_wld_alert.png",
            "icons/icon_wld_map.png",
            "icons/icon_wld_settings.png",
            "icons/icon_wld_book.png",
            "icons/icon_wld_time.png",
            "icons/icon_wld_build.png",
            "icons/icon_tax.png",
            "icons/icon_trade_scales.png",
            "icons/icon_prosperity.png",
            "icons/icon_morale.png",

            // Building Icons
            "icons/icon_bld_keep.png",
            "icons/icon_bld_hut.png",
            "icons/icon_bld_house.png",
            "icons/icon_bld_farm.png",
            "icons/icon_bld_wood.png",
            "icons/icon_bld_smith.png",
            "icons/icon_bld_inn.png",
            "icons/icon_bld_tavern.png",
            "icons/icon_bld_tower.png",
            "icons/icon_bld_ward.png",
            "icons/icon_bld_memorial.png",
            "icons/icon_bld_wall.png",
            "icons/icon_bld_market.png",
            "icons/icon_bld_guild.png",
            "icons/icon_bld_dungeon.png",

            // Environment & Dungeons
            "env/tree_oak.png",
            "env/tree_pine.png",
            "env/tree_swamp.png",
            "env/dungeon_t1_cave.png",
            "env/dungeon_t2_crypt.png",
            "env/dungeon_t3_citadel.png",
            "env/prop_iron_vein.png",

            // Buildings
            "buildings/town_hall_lv1.png",
            "buildings/town_hall_lv2.png",
            "buildings/hut_lv1.png",
            "buildings/hut_lv2.png",
            "buildings/hut_lv3.png",
            "buildings/farm.png",
            "buildings/woodcutter.png",
            "buildings/blacksmith.png",
            "buildings/inn.png",
            "buildings/tavern.png",
            "buildings/watchtower.png",
            "buildings/ward_pylon.png",
            "buildings/wall_palisade.png",
            "buildings/memorial.png",
            "buildings/market_stall.png",
            "buildings/guild_hall.png",

            // Units (4-dir 2x2 sheets)
            "units/male_peasant.png", "units/female_peasant.png",
            "units/male_peasant_back.png", "units/female_peasant_back.png",
            "units/male_knight.png", "units/female_knight.png",
            "units/male_knight_back.png", "units/female_knight_back.png",
            "units/male_ranger.png", "units/female_ranger.png", "units/female_ranger_back.png",
            "units/male_mage.png", "units/female_mage.png", "units/female_mage_back.png",
            "units/female_cleric.png",
            "units/male_lord.png", "units/male_lord_back.png",
            "units/male_artisan.png", "units/male_artisan_back.png",

            // Monsters (4-dir 2x2 sheets)
            "monsters/monster_slime.png",
            "monsters/monster_wolf.png", "monsters/monster_wolf_back.png",
            "monsters/monster_goblin.png", "units/female_base.png",
            "monsters/monster_orc.png", "monsters/monster_orc_back.png",
            "monsters/monster_skeleton.png",
            "monsters/monster_demon_knight.png",
            "monsters/monster_dragon_boss.png"
        };

        foreach (string rel in paths)
        {
            string full = Path.Combine(assetsDir, rel.Replace('/', Path.DirectorySeparatorChar));
            if (!File.Exists(full)) continue;
            var img = new Image();
            if (img.Load(full) == Error.Ok)
            {
                _textures[rel] = ImageTexture.CreateFromImage(img);
            }
        }
        GD.Print($"[AssetBank] Loaded {_textures.Count} workspace art assets from {assetsDir}");
    }

    public Texture2D? GetBuildingIcon(int bt) => bt switch
    {
        1  => Get("icons/icon_bld_hut.png"),
        2  => Get("icons/icon_bld_tower.png"),
        3  => Get("icons/icon_bld_smith.png"),
        4  => Get("icons/icon_bld_market.png"),
        5  => Get("icons/icon_bld_farm.png"),
        6  => Get("icons/icon_bld_keep.png"),
        7  => Get("icons/icon_bld_market.png"),
        9  => Get("icons/icon_bld_inn.png"),
        10 => Get("icons/icon_bld_tavern.png"),
        11 => Get("icons/icon_bld_wall.png"),
        12 => Get("icons/icon_bld_wood.png"),
        13 => Get("icons/icon_bld_ward.png"),
        14 => Get("icons/icon_bld_memorial.png"),
        15 => Get("icons/icon_herbs.png"),
        _  => null
    };

    public Texture2D? GetLordPortrait(int origin) => origin switch
    {
        1 => Get("portraits/lord_scholar.png"),
        2 => Get("portraits/lord_captain.png"),
        3 => Get("portraits/lord_smith.png"),
        _ => Get("portraits/lord_knight.png")
    };

    public Texture2D? GetAdvPortrait(int advClass) => advClass switch
    {
        1 => Get("portraits/portrait_archer.png"),
        2 => Get("portraits/portrait_mage.png"),
        3 => Get("portraits/portrait_cleric.png"),
        _ => Get("portraits/portrait_knight.png")
    };
}
