<p align="right">
  <a href="./README.md">🇰🇷 한국어</a> | <b>🇺🇸 English</b> | <a href="./README.ja.md">🇯🇵 日本語</a>
</p>

# Medieval Keep — 2D Isometric Frontier City Builder & Tactical RPG

A **C++17 Core Simulation DLL (`ABI v4`, zero Raylib dependency) + Godot 4.7.2 Mono (C#) Client** 2D isometric medieval frontier settlement builder and real-time tactical RPG.  
Unifies **M1–M5 (v1.0)** core systems, **M6-1/M6-2 population, health & seasonal festivals (`Save V20`)**, **M6.5 Godot 4.7.2 engine migration**, and the **M7 live GPU 3D→Pixel Art sprite baker** across **54 source files (`42,012 LoC`, `42,072 LoC` incl. shader)**, verified by **78 automated headless smoke tests** and a **C ABI v4 verification test**.

## Key Metrics
| Metric | Value |
| :--- | :--- |
| **Architecture / Stack** | **C++17 Core DLL (`ABI v4`, Zero-Raylib)** + **Godot 4.7.2 Mono (C# / `net8.0`)** *(legacy Raylib 6.0 standalone retained)* |
| **Codebase** | C++ **43 files (`34,820 LoC`)** — root `.cpp` 17 (`29,613`), `.h` 18 (`2,522`) + `core_bridge/` 8 (`2,685`)<br>Godot C# **11 files (`7,192 LoC`)** + `pixel_cel.gdshader` (`60 LoC`) = **`54` source files / `42,012 LoC`** |
| **Automated Tests** | **`--smoke-test` 78/78 ALL PASS** + **`core_dll_test` C ABI v4 PASS** + `--balance-sim` 100-day multi-seed stress sim |
| **Persistence** | `MEDIEVAL_KEEP_SAVE_V20` atomic multi-slot saves (`3` manual + `3` rolling autosave + quick save, **V2–V19 backward-compatible**) |
| **Art / Audio** | 4-direction sprites + **live GPU 3D→pixel-art baking (`< 2ms`, expanded `.glb` gear set)** + `pixel_cel.gdshader` + 4-track adaptive OST & 16 spatial SFX (`AudioManager.cs`) |
| **UX / Modding** | Live KO/EN localization, Okabe-Ito colorblind palette, HiDPI scaling, hot-reloadable `data/*.json` & `mods/` loader (`F10`) |

## Core Systems
- **3-Entity Closed-Loop Economy**: Independent Family Treasuries (`FamilyAccount`), Adventurer wallets, and Royal Treasury connected by wages, continuous `0–200%` tax slider, 6 market regimes, Imperial Bonds, autonomous house upgrades (Lv 1–3), and interactive 30-day cashflow charts (`TimeSeriesChart.cs`).
- **M6-1 / M6-2 Living Population, Health & Festivals (`Save V19–V20`)**: Attraction score breakdown, Settler Charter (`+30 / 2×`), territory pop caps (`32/52/76`), gate-road couple immigration, 4-condition reproduction & lifecycle (aging stages, 50% mastery inheritance, auto-marriage), 2-day emigration warning → Day-3 departure, **12 personal traits & stress**, **Infirmary** disease healing & emergency sanitation, and **4 seasonal festivals** (all roundtrip-persisted in **Save V20**).
- **Tactical RTS & 4-Class Party Raids**: Warrior, Archer, Mage, and Cleric promoting at Lv5+ into 8 archetypes; 4-member party synergy (`+20% ATK / -15% DMG`), Guild Rank `F → S`, Lord Origin aura & active command skills (`V`), box-drag RTS selection, 5 formations (`F`), and control groups (`Ctrl+1~4`).
- **3-Stage Fog of War & 5-Biome Campaign**: Unexplored / Shroud / Live Vision synced across world, minimap, outliner, and inspect picking; persistent supply holdings, physical supply caravans, 4 Imperial Factions, 6 Edicts, seeded challenges (`MK-S...`), Ironman, and 4 multi-endings.
- **M6.5 Dual-Layer Engine — C++17 Core DLL (`ABI v4`) + Godot 4.7.2 Mono (C#)**:
  - `core_bridge/` isolates pure C++17 simulation modules behind `core_shim/raylib.h`, `core_loc_stub.cpp`, and `core_audio_stub.cpp` (zero Raylib dependency, compiled with `-Wall -Wextra -Wshadow -Wpedantic -Werror`), exporting flat C ABI structs (`Hud=276B`, `Tile=56B`, `Npc=144B`, `Mon=44B`) and JSON panel serialization (`core_panel_json.cpp`).
  - `godot/scripts/` (11 C# files: `CoreBridge.cs`, `MainGame.cs`, `IsoWorld.cs`, `Pixel3DBaker.cs`, `DrawerPanels.cs`, `OverlayModals.cs`, `MinimapWidget.cs`, `TimeSeriesChart.cs`, `AudioManager.cs`, `AssetBank.cs`, `UiTheme.cs`) + `shaders/pixel_cel.gdshader` drive presentation/UI via P/Invoke without duplicating simulation rules.
- **M7 Live GPU 3D→Pixel Art Baker (`art3d_baker.h/cpp` & `Pixel3DBaker.cs`)**: Bakes modular `.glb` gear (`hair_ponytail`, `hair_short_m`, `helm_knight`, `helm_hood`, `tool_axe`, `wep_longbow` + `+7` enhance shimmer) into SE/NE `512×512` 2×2 sprite sheets at runtime in **`< 2ms`**.
- **Data-Driven `data/*.json` & `mods/` Loader**: Hot-reloadable via **`F10`** without recompiling.

## STAR Engineering Highlights
- **Zero-Dependency C++17 Core DLL (`ABI v4`) + Godot 4.7 C# Decoupling**: *S:* UI/rendering needs outgrew raw Raylib 2D while rewriting 30K+ LoC of coupled simulation logic risked regressions and broken determinism. *T:* Migrate presentation/UI to Godot 4.7 (C#) with zero rule duplication. *A:* Isolated pure simulation modules behind `core_bridge/core_shim/raylib.h` with a versioned C ABI (`ABI v4`, fixed-layout structs + JSON panel bridge) compiled under `-Werror`, connected 11 C# scripts via `CoreBridge.cs` P/Invoke, and added `core_dll_test.cpp`. *R:* Completed engine migration at 100% parity (`core_dll_test` **ABI=4 PASS**, `--smoke-test` **78/78 PASS**).
- **78-Test Headless Regression Safety Net**: Built `--smoke-test` and 100-day multi-seed `--balance-sim` in `smoke_tests.cpp` covering economy, Fog of War, immigration/lifecycle/emigration, 12 traits, infirmary, seasonal festivals, **V2–V20** save compatibility, `mods/` overrides, colorblind settings, and smart overlap picking — **78/78 checks passing**.
- **Hot-Reloadable Data & Runtime 3D→Pixel Baking**: Decoupled tuning constants into `data/*.json` + `mods/` (`config.cpp`) and implemented `< 2ms` GPU 3D→pixel-art baking in both `art3d_baker.cpp` and Godot `Pixel3DBaker.cs` (+ `pixel_cel.gdshader`).

## Build & Verify
```cmd
:: 1. C++17 Core DLL (ABI v4) + C ABI verification test
build_core.bat

:: 2. Godot 4.7.2 Mono (C#) client
play_godot.bat

:: 3. Legacy Raylib standalone build
build.bat
```
```powershell
dotnet build godot\MedievalKeep.csproj -c Debug
.\build\game.exe --smoke-test
.\build\game.exe --balance-sim
```

See the [Korean README](./README.md) for full module breakdown and controls.