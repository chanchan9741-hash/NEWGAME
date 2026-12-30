Medieval Keep — External Modding & Override Guide (T-36)
========================================================

Drop any mod folder inside `mods/` (e.g. `mods/my_balance_mod/`) to override
game data and visual/audio assets without modifying base files.

Folder layout:
  mods/
    load_order.txt           (optional: one folder name per line, bottom wins)
    my_balance_mod/
      mod.json               (optional metadata: name, author, version, enabled)
      data/
        buildings.json       (partial override — only include keys you change!)
        economy.json
        simulation.json
        combat.json
      assets/
        buildings/farm.png   (overrides base assets/buildings/farm.png)
        audio/bgm/...        (overrides base BGM/SFX tracks)

Example `mod.json`:
{
  "name": "Golden Frontier Balance",
  "author": "Player",
  "version": "1.0",
  "enabled": true
}

Press [F10] in-game at any time to hot-reload `data/*.json` and `mods/` live!
