<p align="right">
  <a href="./README.md">🇰🇷 한국어</a> | <b>🇺🇸 English</b> | <a href="./README.ja.md">🇯🇵 日本語</a>
</p>

# Medieval Keep — 2D Isometric Frontier City Builder & Tactical RPG

A **C++17 / Raylib 6.0** 2D isometric medieval frontier settlement builder and real-time tactical RPG, featuring completed **M1–M5 (v1.0)** systems plus the **M7 live GPU 3D→Pixel Art sprite baker (`art3d_baker.h/cpp`)**, built across **17 C++ translation units (`29,085 LoC`)** and verified by **70 automated headless smoke tests**.

## Key Metrics
| Metric | Value |
| :--- | :--- |
| **Stack** | `C++17`, `Raylib 6.0`, MSVC (`build.bat`), data-driven JSON |
| **Codebase** | **17 `.cpp` files (`26,785 LoC`) + 18 `.h` files (`2,300 LoC`) = `29,085 LoC`** |
| **Automated Tests** | **`--smoke-test` 70/70 ALL PASS** + `--balance-sim` 100-day multi-seed stress sim |
| **Persistence** | `MEDIEVAL_KEEP_SAVE_V18` atomic multi-slot saves (`3` manual + `3` rolling autosave + quick save, **V2–V17 backward-compatible**) |
| **Art / Audio** | 4-direction sprites + **live GPU 3D→pixel-art baking (`< 2ms`)** + 4-track adaptive OST & 16 spatial SFX |
| **UX / Modding** | Live KO/EN localization, Okabe-Ito colorblind palette, HiDPI scaling, hot-reloadable `mods/` loader (`F10`) |

## Core Systems
- **3-Entity Closed-Loop Economy**: Independent Family Treasuries (`FamilyAccount`), Adventurer wallets, and Royal Treasury connected by wages, continuous `0–200%` tax slider, 6 market regimes, Imperial Bonds, autonomous house upgrades (Lv 1–3), and interactive 30-day cashflow charts.
- **Tactical RTS & 4-Class Party Raids**: Warrior, Archer, Mage, and Cleric promoting at Lv5+ into 8 archetypes; 4-member party synergy (`+20% ATK / -15% DMG`), Guild Rank `F → S`, Lord Origin aura & active command skills (`V`), box-drag RTS selection, 5 formations (`F`), and control groups (`Ctrl+1~4`).
- **3-Stage Fog of War & 5-Biome Campaign**: Unexplored / Shroud / Live Vision synced across world, minimap, outliner, and inspect picking (persisted in **Save V18**); persistent supply holdings, physical supply caravans, 4 Imperial Factions, 6 Edicts, seeded challenges (`MK-S...`), Ironman, and 4 multi-endings.
- **M7 Live GPU 3D→Pixel Art Baker (`art3d_baker.h/cpp`)**: Bakes modular `.glb` hair/helm/weapon/shield loadouts (including `+7` enhance shimmer) into SE/NE `512×512` 2×2 sprite sheets at runtime in **`< 2ms`**.
- **Data-Driven `data/*.json` & `mods/` Loader**: Hot-reloadable via **`F10`** without recompiling.

## STAR Engineering Highlights
- **70-Test Headless Regression Safety Net**: Built `--smoke-test` and 100-day multi-seed `--balance-sim` in `smoke_tests.cpp` covering economy, Fog of War, V2–V18 save compatibility, multi-slot autosaves, `mods/` overrides, colorblind settings, and smart overlap picking — **70/70 checks passing**.
- **Hot-Reloadable Data & Runtime 3D→Pixel Baking**: Decoupled tuning constants into `data/*.json` + `mods/` (`config.cpp`) and added GPU `RenderTexture2D` runtime baking (`art3d_baker.cpp`) to avoid exponential manual sprite authoring for equipment permutations.

## Build & Verify
```cmd
build.bat
```
```powershell
.\build\game.exe --smoke-test
.\build\game.exe --balance-sim
```

See the [Korean README](./README.md) for full architecture and controls.
