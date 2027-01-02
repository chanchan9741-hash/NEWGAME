<p align="right">
  <a href="./README.md">🇰🇷 한국어</a> | <b>🇺🇸 English</b> | <a href="./README.ja.md">🇯🇵 日本語</a>
</p>

# Medieval Keep — 2D Isometric Frontier City Builder & Real-Time Tactical RPG

A solo-designed and engineered **2D isometric medieval frontier settlement builder & real-time squad combat simulation** built on a dual-layer **C++17 Core Simulation DLL (`ABI v4`, zero Raylib dependency) + Godot 4.7.2 Mono (C#) Client** architecture.  
Unifies **M1–M5 (v1.0)** core systems, **M6-1/M6-2 living population, health & seasonal festivals (`Save V20`)**, **M6.5 Godot 4.7.2 engine migration**, and the **M7 live GPU 3D→Pixel Art sprite baker** across **54 source files (`42,012 LoC`, `42,072 LoC` incl. shader)**, verified by **78 automated headless smoke tests** and a **C ABI v4 verification suite**.

---

## 1. Key Metrics Summary

| Metric | Specification |
| :--- | :--- |
| **Architecture / Stack** | **C++17 Core DLL (`ABI v4`, Zero-Raylib)** + **Godot 4.7.2 Mono (C# / `net8.0`)** *(legacy Raylib 6.0 standalone build retained for headless CI tests)* |
| **Codebase Scale** | **C++: 43 files (`34,820 LoC`)** — root `.cpp` 17 (`29,613`), `.h` 18 (`2,522`) + `core_bridge/` 8 (`2,685`)<br>**Godot C#: 11 files (`7,192 LoC`)** + `pixel_cel.gdshader` (`60 LoC`) = **`54` source files / `42,012 LoC`** |
| **Automated Verification** | **`--smoke-test` 78/78 ALL PASS** + **`core_dll_test` C ABI v4 PASS** + `--balance-sim` 100-day multi-seed stress sim |
| **Save Architecture** | `MEDIEVAL_KEEP_SAVE_V20` atomic multi-slot saves (`3` manual + `3` rolling autosave + quick save, **V2–V19 backward-compatible**) |
| **Rendering / Audio** | 4-direction sprites + **live GPU 3D→pixel-art baking (`< 2ms`, modular `.glb` gear)** + `pixel_cel.gdshader` + 4-track adaptive OST & 16-ch spatial SFX (`AudioManager.cs`) |
| **Accessibility / Modding** | Live KO/EN localization, Okabe-Ito colorblind high-contrast palette, HiDPI UI scaling, hot-reloadable `data/*.json` & `mods/` loader (`F10`) |

---

## 2. Dual-Layer System Architecture

```mermaid
flowchart LR
    subgraph GODOT["Godot 4.7.2 Mono (C# Client · 11 Scripts / 7,192 LoC)"]
        UI["MainGame · DrawerPanels · OverlayModals · TimeSeriesChart · MinimapWidget"]
        REN["IsoWorld · Pixel3DBaker (.glb→Sprite) · pixel_cel.gdshader · AudioManager"]
        BR["CoreBridge.cs (P/Invoke + Fixed-Layout Struct Marshaling)"]
    end

    subgraph CORE["C++17 Core Simulation DLL (medieval_core.dll · ABI v4 · Zero-Raylib)"]
        API["core_api.cpp · core_panel_json.cpp (Flat C ABI + JSON Inspector)"]
        SIM["simulation · settlement_systems · npc_ai · military · save_system (V20) · config"]
        SHIM["core_shim/raylib.h · core_loc_stub · core_audio_stub"]
    end

    subgraph DATA["External Data & Verification"]
        JSON["data/*.json · mods/ (F10 Hot-Reload)"]
        TEST["smoke_tests (78/78 PASS) · core_dll_test (ABI=4 PASS) · --balance-sim"]
    end

    UI --> BR
    REN --> BR
    BR -->|"C ABI v4 (Hud=276B, Tile=56B, Npc=144B, Mon=44B)"| API
    API --> SIM
    SIM --- SHIM
    JSON --> SIM
    TEST -.-> SIM
    TEST -.-> API
```

---

## 3. Core Gameplay Systems (M1–M7)

- **3-Entity Closed-Loop Economy (M1–M5)**: Independent Family Treasuries (`FamilyAccount`), Adventurer personal/party wallets, and the Royal Treasury interconnect via wages, a continuous `0–200%` tax slider, 6 Market Regimes, Imperial Bonds, autonomous house upgrades (Lv 1–3), backyard investments, and interactive 30-day cashflow charts (`TimeSeriesChart.cs`).
- **M6-1 / M6-2 Living Population, Health & Seasonal Festivals (`Save V19–V20`)**:
  - Settlement Attraction breakdown, Settler Charter (`+30 / 2×`), Territory Pop Caps (`32/52/76`), Gate-Road Couple Immigration, 4-condition Reproduction & Lifecycle (aging stages, 50% skill mastery inheritance, auto-marriage), and 2-day Emigration Warning → Day-3 departure.
  - **12 Personal Traits & Stress** progression, **Infirmary** disease auto-healing & emergency sanitation, and **4 Seasonal Festivals** (Spring/Summer/Autumn/Winter buffs, renown, unrest & cold relief), all roundtrip-persisted in **Save V20**.
- **4-Class Adventurers · 8 Promotions · Tactical RTS Combat**: Warrior, Archer, Mage, and Cleric promoting at Lv5+ into 8 archetypes; 4-member Golden Synergy (`+20% ATK / -15% DMG`), Guild Rank `F → S`, Lord Origin aura & command skills (`V`), box-drag RTS selection, 5 formations (`F`), and control groups (`Ctrl+1~4`).
- **3-Stage Fog of War & 5-Biome Campaign**: Unexplored (`0`) / Shroud (`1`) / Live Vision (`2`) synced across world, minimap, outliner, and inspect picking; persistent supply holdings (`SectorHolding`), physical supply caravans, 4 Imperial Factions, 6 Edicts, seeded challenges (`MK-S...`), Ironman mode, and 4 multi-endings.
- **M7 Live GPU 3D→Pixel Art Baker (`art3d_baker.h/cpp` & `Pixel3DBaker.cs`)**: Bakes modular `.glb` gear (`hair_ponytail`, `hair_short_m`, `helm_knight`, `helm_hood`, `tool_axe`, `wep_longbow` + `+7` enhance shimmer) into SE/NE `512×512` 2×2 pixel-art sheets at runtime in **`< 2ms`**.
- **Data-Driven `data/*.json` & `mods/` Hot-Reload**: Custom built-in JSON parser (`config.cpp`, zero external JSON dependency) hot-reloads `data/*.json` and `mods/<mod_name>/` overrides on **`F10`** without recompiling.

---

## 4. Core Engineering & Troubleshooting Highlights (STAR)

### Case 1. Decoupling a 35K LoC C++17 Simulation into a Zero-Raylib Core DLL (`ABI v4`) + Godot 4.7 C# Migration
- **S (Situation):** Growing UI complexity, cel-shading, and 3D→pixel-art rendering needs pushed beyond raw Raylib 2D limits, yet rewriting 30K+ LoC of tightly coupled economy, AI, and combat rules into C# risked logic drift, regressions, and broken determinism.
- **T (Task):** Migrate the entire presentation, UI, audio, and shader layer to **Godot 4.7.2 Mono (C#)** while keeping a single authoritative C++17 simulation core with zero rule duplication.
- **A (Action):**
  - Isolated pure C++17 simulation modules behind a zero-Raylib compatibility shim (`core_bridge/core_shim/raylib.h`, `core_loc_stub.cpp`, `core_audio_stub.cpp`) and enforced strict compilation (`-std=c++17 -O2 -Wall -Wextra -Wshadow -Wpedantic -Werror`) via `build_core.bat`.
  - Designed a versioned flat C ABI (`MEDIEVAL_CORE_ABI_VERSION 4`) exposing packed, fixed-layout state structs (`Hud=276B`, `Tile=56B`, `Npc=144B`, `Mon=44B`) alongside on-demand JSON panel serialization (`core_panel_json.cpp`).
  - Built 11 Godot C# client scripts (`7,192 LoC`) consuming `medieval_core.dll` via `CoreBridge.cs` P/Invoke, paired with an automated C ABI test (`core_bridge/core_dll_test.cpp`).
- **R (Result):** Completed the Godot 4.7 engine transition with **100% simulation parity** (`core_dll_test` **`[PASS] medieval_core.dll ABI=4`**, `--smoke-test` **78/78 ALL PASS**), cleanly decoupling native C++ simulation performance from modern engine UI/rendering.

### Case 2. Preventing Regressions Across a 42K LoC Multi-System Simulation — 78 Headless Smoke Tests & 100-Day Stress Sim
- **S (Situation):** Family accounts, market regimes, immigration/reproduction, 12 traits, disease/festivals, 4-hero party AI, Fog of War, and save migrations (`V2 → V20`) interact tightly; every milestone risked silent cascade regressions or late-game economic collapse.
- **T (Task):** Establish a fast, GUI-free automated verification safety net validating domain invariants, save backward-compatibility, and multi-season economic stability within seconds.
- **A (Action):** Built headless `--smoke-test` and 100-day multi-seed `--balance-sim` modes in `smoke_tests.cpp`, automating assertions across closed-loop economy, Fog of War, multi-slot rolling autosaves, `mods/` overrides, Okabe-Ito accessibility settings, M6-1 immigration/lifecycle/emigration, M6-2 traits/infirmary/4 seasonal festivals, and **V2–V20 save roundtrip compatibility**.
- **R (Result):** Maintained **78/78 `[PASS]` (`FAIL=0`, `ALL SMOKE TESTS PASSED.`)** continuously across M1–M7 integration, catching regressions immediately before commits.

### Case 3. Hot-Reloadable Data-Driven Design & `< 2ms` Runtime GPU 3D→Pixel Art Baking
- **S (Situation):** Recompiling C++ for every balance tweak slowed iteration, and hand-authoring 4-direction pixel-art sprite sheets for every hair/helm/weapon/shield permutation scaled combinatorially.
- **T (Task):** Externalize gameplay/balance tuning for zero-recompile iteration and generate consistent pixel-art sprite sheets dynamically from modular 3D equipment assets at runtime.
- **A (Action):** Implemented a zero-dependency JSON parser and `F10` hot-reload pipeline (`config.cpp`) supporting `data/*.json` and `mods/` partial overrides, and built a GPU runtime baker (`art3d_baker.cpp` & Godot `Pixel3DBaker.cs` + `pixel_cel.gdshader`) rendering modular `.glb` loadouts into SE/NE `512×512` 2×2 sprite sheets.
- **R (Result):** Enabled instant live balance/mod iteration without recompiling and achieved **`< 2ms` GPU runtime sprite baking** across modular `.glb` equipment combinations.

---

## 5. Module Structure

- **C++17 Core & Legacy Raylib (`root`, `17 .cpp / 18 .h`)**: `main.cpp`, `constants.h`, `types.h`, `utils`, `settlement_systems`, `save_system` (`V20`), `simulation`, `npc_ai`, `military`, `config`, `smoke_tests`, `assets`, `art3d_baker` (M7), `vfx`, `audio`, `renderer`, `ui_panels`, `ui_drawers`, `loc`
- **C++17 Core DLL Bridge (`core_bridge/`, `8 files`)**: `core_api.h/cpp`, `core_internal.h`, `core_panel_json.cpp`, `core_loc_stub.cpp`, `core_audio_stub.cpp`, `core_shim/raylib.h`, `core_dll_test.cpp`
- **Godot 4.7.2 Mono C# Client (`godot/`)**: `project.godot`, `MedievalKeep.csproj`, `scenes/Main.tscn`, `shaders/pixel_cel.gdshader`, `scripts/` (`CoreBridge.cs`, `MainGame.cs`, `IsoWorld.cs`, `Pixel3DBaker.cs`, `DrawerPanels.cs`, `OverlayModals.cs`, `MinimapWidget.cs`, `TimeSeriesChart.cs`, `AudioManager.cs`, `AssetBank.cs`, `UiTheme.cs`)
- **External Data / Modding / Assets**: `data/*.json`, `mods/`, `assets/models/gear/*.glb`, `tools/art3d/`

---

## 6. Build & Verification

```cmd
:: 1. Build C++17 Core DLL (ABI v4, Zero-Raylib) & run C ABI verification test
build_core.bat

:: 2. Build & launch Godot 4.7.2 Mono (C#) client
play_godot.bat

:: 3. Legacy Raylib 6.0 standalone build
build.bat
```
```powershell
dotnet build godot\MedievalKeep.csproj -c Debug
.\build\game.exe --smoke-test
.\build\game.exe --balance-sim
```

See the [Korean README](./README.md) for the full shortcut key reference.
