<p align="right">
  <a href="./README.md">🇰🇷 한국어</a> | <a href="./README.en.md">🇺🇸 English</a> | <b>🇯🇵 日本語</b>
</p>

# Medieval Keep — 2Dアイソメトリック領地経営＆リアルタイム戦術RPG

**C++17 コアシミュレーション DLL（`ABI v4`・Raylib非依存）＋ Godot 4.7.2 Mono（C#）クライアント**の二層アーキテクチャで単独設計・実装した **2Dアイソメトリック・ファンタジー領地経営＆リアルタイム部隊戦闘シミュレーション**です。  
M1〜M5（v1.0）の全システム、**M6-1/M6-2 人口・健康・季節の祭り（`Save V20`）**、**M6.5 Godot 4.7.2 エンジン移行**、**M7 リアルタイム GPU 3D→ドット絵ベーカー**を統合し、**54ソースファイル（`42,012 LoC`、シェーダ含む `42,072 LoC`）**・**78件のヘッドレス自動スモークテスト**・**C ABI v4 検証テスト**を備えています。

---

## 1. 主な指標サマリー

| 項目 | 値 / 仕様 |
| :--- | :--- |
| **構成 / スタック** | **C++17 Core DLL（`ABI v4`・Zero-Raylib）** ＋ **Godot 4.7.2 Mono（C# / `net8.0`）** *（ヘッドレス検証用にRaylib 6.0単体ビルドも併用）* |
| **コード規模** | **C++：43ファイル（`34,820 LoC`）** — ルート `.cpp` 17（`29,613`）・`.h` 18（`2,522`）＋ `core_bridge/` 8（`2,685`）<br>**Godot C#：11ファイル（`7,192 LoC`）** ＋ `pixel_cel.gdshader`（`60 LoC`）＝ **計 `54` ソースファイル / `42,012 LoC`** |
| **自動テスト検証** | **`--smoke-test` 78/78 ALL PASS** ＋ **`core_dll_test` C ABI v4 PASS** ＋ `--balance-sim` 100日マルチシード負荷検証 |
| **セーブ互換性** | `MEDIEVAL_KEEP_SAVE_V20` アトミック複数スロット保存（手動3＋自動回転3＋クイック、**V2〜V19後方互換**） |
| **描画 / 音声** | 4方向ドット絵 ＋ **GPU 3D→ドット絵リアルタイムベイク（`< 2ms`・`.glb`装備拡張）** ＋ `pixel_cel.gdshader` ＋ 4曲適応型OST＆16ch空間SFX（`AudioManager.cs`） |
| **UX / モッド対応** | 韓/英リアルタイム切替、Okabe-Ito色覚多様性パレット、HiDPI対応、`data/*.json`＆`mods/` ホットリロード（`F10`） |

---

## 2. 二層システムアーキテクチャ

```mermaid
flowchart LR
    subgraph GODOT["Godot 4.7.2 Mono（C# クライアント · 11スクリプト / 7,192 LoC）"]
        UI["MainGame · DrawerPanels · OverlayModals · TimeSeriesChart · MinimapWidget"]
        REN["IsoWorld · Pixel3DBaker (.glb→Sprite) · pixel_cel.gdshader · AudioManager"]
        BR["CoreBridge.cs（P/Invoke + 固定レイアウト構造体マーシャリング）"]
    end

    subgraph CORE["C++17 コアシミュレーション DLL（medieval_core.dll · ABI v4 · Zero-Raylib）"]
        API["core_api.cpp · core_panel_json.cpp（フラット C ABI + JSONインスペクタ）"]
        SIM["simulation · settlement_systems · npc_ai · military · save_system (V20) · config"]
        SHIM["core_shim/raylib.h · core_loc_stub · core_audio_stub"]
    end

    subgraph DATA["外部データ＆自動検証"]
        JSON["data/*.json · mods/（F10 ホットリロード）"]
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

## 3. 主なゲームシステム（M1–M7）

- **3主体閉鎖循環経済（M1〜M5）**：住民の家計（`FamilyAccount`）・冒険者の財布・領主国庫が賃金・連続税率（`0〜200%`）・6種の市場局面・帝国債・自律的な住宅増築（Lv1〜3）・裏庭投資・30日間収支チャート（`TimeSeriesChart.cs`）で連動します。
- **M6-1 / M6-2 人口・健康・季節の祭り（`Save V19〜V20`）**：
  - 魅力度スコア算出、入植者憲章（`+30 / 2×`）、領土別人口上限（`32/52/76`）、門道ベースの夫婦移住、4条件出産＆ライフサイクル（加齢段階・熟練度50%継承・自動婚姻）、2日警告→3日目離脱。
  - **12種の個人特性＆ストレス**、**医務室（Infirmary）**による自動治癒・緊急防疫、**4季節の祭り**（春夏秋冬バフ・名声・不満/寒波緩和）を **Save V20** に完全永続化。
- **4職業冒険者・8上級職・リアルタイムRTS戦闘**：戦士・弓兵・魔法使い・聖職者がLv5+で8種へ転職。4人パーティ相乗効果（`ATK+20% / 被ダメ−15%`）、ギルドランク `F→S`、領主オーラ＆指揮スキル（`V`）、ボックス選択・5陣形（`F`）・部隊グループ（`Ctrl+1〜4`）。
- **3段階の戦場の霧（Fog of War）＆5バイオーム**：未探索(`0`) / 既探索シュラウド(`1`) / リアルタイム視界(`2`)をワールド・ミニマップ・アウトライナー・ピッキングに一貫適用。補給拠点（`SectorHolding`）・物理キャラバン・4派閥/6勅令・シード共有（`MK-S...`）・鉄人モード・4マルチエンディング。
- **M7 リアルタイム GPU 3D→ピクセルアートベーカー（`art3d_baker.h/cpp`・`Pixel3DBaker.cs`）**：モジュール式 `.glb` パーツ（`hair_ponytail`, `hair_short_m`, `helm_knight`, `helm_hood`, `tool_axe`, `wep_longbow` 等＋`+7`発光）を **`< 2ms`** で SE正面 / NE背面 2×2 シート（`512×512`）へ実行時ベイク。
- **外部データ駆動＆`mods/` ホットリロード**：自前JSONパーサー（`config.cpp`・外部JSON依存ゼロ）により、`data/*.json` と `mods/` の部分オーバーライドを **`F10`** で再コンパイル不要ホットリロード。

---

## 4. 主要エンジニアリング・課題解決事例（STAR）

### 事例 1. Raylib非依存 C++17 Core DLL（`ABI v4`）分離および Godot 4.7（C#）エンジン移行
- **S (Situation · 状況):** UI表現・トゥーンシェーダ・3D→ドット絵描画の拡張要求が高まり、Raylib 2D単体では開発効率と表現力に限界が見え始めました。一方で、既に3万行超へ成長した経済・AI・戦闘ロジックをC#で書き直すと回帰バグと決定性崩壊の危険が極めて高い状況でした。
- **T (Task · 課題):** シミュレーション規則を一切重複・劣化させずに、描画・UI・音声レイヤーだけを **Godot 4.7.2 Mono（C#）** へ安全に移行する二層構造を確立する必要がありました。
- **A (Action · 行動):**
  - `core_bridge/core_shim/raylib.h` とスタブ（`core_loc_stub.cpp`, `core_audio_stub.cpp`）で純粋C++17ロジックからRaylib依存を完全遮断し、`build_core.bat` で厳格ビルド（`-std=c++17 -O2 -Wall -Wextra -Wshadow -Wpedantic -Werror`）を強制しました。
  - バージョン管理されたフラット C ABI（`MEDIEVAL_CORE_ABI_VERSION 4`、固定サイズ構造体 `Hud=276B / Tile=56B / Npc=144B / Mon=44B` ＋ `core_panel_json.cpp`）を設計・公開しました。
  - Godot 側の11個のC#スクリプト（`7,192 LoC`）を `CoreBridge.cs` の P/Invoke で接続し、自動検証テスト `core_bridge/core_dll_test.cpp` を整備しました。
- **R (Result · 結果):** **100%の動作等価性**を保ったままエンジン移行を完遂（`core_dll_test` **`[PASS] medieval_core.dll ABI=4`**、`--smoke-test` **78/78 ALL PASS**）し、ネイティブ計算コア（C++ DLL）と表現・UI（Godot C#）の明確な分離を実現しました。

### 事例 2. 4.2万LoC複合シミュレーションの回帰バグ抑止 — 78件ヘッドレス自動テスト＆100日負荷検証
- **S (Situation · 状況):** 家計経済・市場局面・移住/出産・12特性・疾病/祭り・4人パーティAI・戦場の霧・セーブ移行（`V2→V20`）が密結合しており、機能追加のたびに連鎖的な回帰バグや後半の経済破綻が起きやすい構造でした。
- **T (Task · 課題):** GUIを起動せず数秒で主要ドメインの不変条件・後方互換セーブ・長期経済バランスを自動検証できる回帰安全網が必要でした。
- **A (Action · 行動):** `smoke_tests.cpp` にヘッドレス検証（`--smoke-test`）と100日マルチシード負荷テスト（`--balance-sim`）を構築し、経済収支・霧・自動セーブ回転・`mods/`ローダー・色覚パレット・M6-1移住/ライフサイクル・M6-2特性/医務室/4季節祭り・**V2〜V20セーブ往復互換**を全自動化しました。
- **R (Result · 結果):** M1〜M7の大規模統合を通じて **78/78 全通過（`FAIL=0`, `ALL SMOKE TESTS PASSED.`）** を維持し、安全な継続開発を実現しました。

### 事例 3. ホットリロード対応データ駆動設計＆`< 2ms` GPU 3D→ドット絵実行時ベイク
- **S (Situation · 状況):** バランス調整のたびにC++を再コンパイルする必要があり、さらに髪型・兜・武器・盾の組合せごとに4方向ドット絵を手描きすると制作コストが組合せ爆発する課題がありました。
- **T (Task · 課題):** 再コンパイル不要でパラメータを即時反映できる外部データ駆動と、モジュール式3D装備から実行時にドット絵シートを自動生成するパイプラインを構築しました。
- **A (Action · 行動):** 外部ライブラリ不使用の自前JSONパーサーと `F10` ホットリロード（`config.cpp`：`data/*.json`＋`mods/`）を実装し、C++ `art3d_baker.cpp` および Godot `Pixel3DBaker.cs`（＋`pixel_cel.gdshader`）で `.glb` 装備を SE正面 / NE背面 `512×512` 2×2 シートへ実行時ベイクする仕組みを完成させました。
- **R (Result · 結果):** 再コンパイルなしの即時チューニングと、装備組合せごとの **`< 2ms` GPUリアルタイムベイク**基盤を確立しました。

---

## 5. モジュール構成

- **C++17 コア＆従来Raylib層（ルート `17 .cpp / 18 .h`）**: `main.cpp`, `constants.h`, `types.h`, `utils`, `settlement_systems`, `save_system` (`V20`), `simulation`, `npc_ai`, `military`, `config`, `smoke_tests`, `assets`, `art3d_baker` (M7), `vfx`, `audio`, `renderer`, `ui_panels`, `ui_drawers`, `loc`
- **C++17 Core DLL ブリッジ（`core_bridge/` `8ファイル`）**: `core_api.h/cpp`, `core_internal.h`, `core_panel_json.cpp`, `core_loc_stub.cpp`, `core_audio_stub.cpp`, `core_shim/raylib.h`, `core_dll_test.cpp`
- **Godot 4.7.2 Mono C# クライアント（`godot/`）**: `project.godot`, `MedievalKeep.csproj`, `scenes/Main.tscn`, `shaders/pixel_cel.gdshader`, `scripts/`（`CoreBridge.cs`, `MainGame.cs`, `IsoWorld.cs`, `Pixel3DBaker.cs`, `DrawerPanels.cs`, `OverlayModals.cs`, `MinimapWidget.cs`, `TimeSeriesChart.cs`, `AudioManager.cs`, `AssetBank.cs`, `UiTheme.cs`）
- **外部データ・モッド・アセット**: `data/*.json`, `mods/`, `assets/models/gear/*.glb`, `tools/art3d/`

---

## 6. ビルド＆検証

```cmd
:: 1. C++17 Core DLL（ABI v4・Zero-Raylib）ビルド＆C ABI検証テスト実行
build_core.bat

:: 2. Godot 4.7.2 Mono (C#) クライアント起動
play_godot.bat

:: 3. 従来 Raylib 6.0 単体ビルド
build.bat
```
```powershell
dotnet build godot\MedievalKeep.csproj -c Debug
.\build\game.exe --smoke-test
.\build\game.exe --balance-sim
```

全操作キー一覧は [韓国語 README](./README.md) をご覧ください。
