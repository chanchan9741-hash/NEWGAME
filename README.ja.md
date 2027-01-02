<p align="right">
  <a href="./README.md">🇰🇷 한국어</a> | <a href="./README.en.md">🇺🇸 English</a> | <b>🇯🇵 日本語</b>
</p>

# Medieval Keep — 2Dアイソメトリック領地経営＆リアルタイム戦術RPG

**C++17 コアシミュレーション DLL（`ABI v4`・Raylib非依存）＋ Godot 4.7.2 Mono（C#）クライアント**の二層アーキテクチャで単独設計・実装した **2Dアイソメトリック・ファンタジー領地経営＆リアルタイム部隊戦闘シミュレーション**です。  
M1〜M5（v1.0）の全システム、**M6-1/M6-2 人口・健康・季節の祭り（`Save V20`）**、**M6.5 Godot 4.7.2 エンジン移行**、**M7 リアルタイム GPU 3D→ドット絵ベーカー**を統合し、**54ソースファイル（`42,012 LoC`、シェーダ含む `42,072 LoC`）**・**78件のヘッドレス自動スモークテスト**・**C ABI v4 検証テスト**を備えています。

## 主な指標
| 項目 | 値 / 仕様 |
| :--- | :--- |
| **構成 / 環境** | **C++17 Core DLL（`ABI v4`・Zero-Raylib）** + **Godot 4.7.2 Mono（C# / `net8.0`）** *（従来Raylib 6.0単体ビルド併用）* |
| **コード規模** | C++ **43ファイル（`34,820 LoC`）** — ルート `.cpp` 17（`29,613`）・`.h` 18（`2,522`）+ `core_bridge/` 8（`2,685`）<br>Godot C# **11ファイル（`7,192 LoC`）** + `pixel_cel.gdshader`（`60 LoC`）= **計 `54` ソースファイル / `42,012 LoC`** |
| **自動テスト** | **`--smoke-test` 78/78 ALL PASS** + **`core_dll_test` C ABI v4 PASS** + `--balance-sim` 100日マルチシード負荷検証 |
| **セーブ互換性** | `MEDIEVAL_KEEP_SAVE_V20` アトミック複数スロット保存（手動3＋自動回転3＋クイック、**V2〜V19後方互換**） |
| **描画 / 音声** | 4方向ドット絵 + **GPU 3D→ドット絵リアルタイムベイク（`< 2ms`・`.glb`パーツ拡充）** + `pixel_cel.gdshader` + 4曲適応型OST＆16ch空間SFX（`AudioManager.cs`） |
| **UX / モッド** | 韓/英リアルタイム切替、Okabe-Ito色覚多様性パレット、HiDPI対応、`data/*.json`＆`mods/` ホットリロード（`F10`） |

## 主なゲームシステム
- **3主体閉鎖循環経済**: 住民の家計（`FamilyAccount`）・冒険者の財布・領主国庫が賃金・連続税率（`0〜200%`）・6種の市場局面・帝国債・自律的な住宅増築（Lv1〜3）・30日間収支チャート（`TimeSeriesChart.cs`）で連動。
- **M6-1 / M6-2 人口・健康・季節の祭り（`Save V19〜V20`）**: 魅力度スコア算出、入植者憲章（`+30 / 2×`）、領土別人口上限（`32/52/76`）、門道ベースの夫婦移住、4条件出産＆ライフサイクル（加齢段階・熟練度50%継承・自動婚姻）、2日警告→3日目離脱、**12種の個人特性＆ストレス**、**医務室（Infirmary）**による自動治癒・緊急防疫、**4季節の祭り**を **Save V20** に完全永続化。
- **リアルタイム部隊戦闘＆4職業パーティレイド**: 戦士・弓兵・魔法使い・聖職者がLv5+で8種の上級職へ転職。4人パーティ相乗効果（`ATK+20% / 被ダメ-15%`）、ギルドランク `F→S`、領主オーラ＆指揮スキル（`V`）、ボックス選択・5陣形（`F`）・部隊グループ（`Ctrl+1〜4`）。
- **3段階の戦場の霧（Fog of War）＆5バイオーム**: 未探索/既探索シュラウド/リアルタイム視界をワールド・ミニマップ・アウトライナー・ピッキングに一貫適用。補給拠点・物理キャラバン・4派閥/6勅令・シード共有（`MK-S...`）・鉄人モード・4マルチエンディング。
- **M6.5 二層エンジン設計 — C++17 Core DLL（`ABI v4`）＋ Godot 4.7.2 Mono（C#）**:
  - `core_bridge/` が `core_shim/raylib.h`・`core_loc_stub.cpp`・`core_audio_stub.cpp` でRaylib依存を完全排除（`-Wall -Wextra -Wshadow -Wpedantic -Werror`）。固定レイアウトC ABI構造体（`Hud=276B`, `Tile=56B`, `Npc=144B`, `Mon=44B`）およびJSONパネル直列化（`core_panel_json.cpp`）を公開。
  - `godot/scripts/`（11 C#ファイル：`CoreBridge.cs`, `MainGame.cs`, `IsoWorld.cs`, `Pixel3DBaker.cs`, `DrawerPanels.cs`, `OverlayModals.cs`, `MinimapWidget.cs`, `TimeSeriesChart.cs`, `AudioManager.cs`, `AssetBank.cs`, `UiTheme.cs`）＋ `pixel_cel.gdshader` がP/Invoke経由で描画・UIのみを担当。
- **M7 リアルタイム GPU 3D→ピクセルアートベーカー（`art3d_baker.h/cpp`・`Pixel3DBaker.cs`）**: モジュール式 `.glb` パーツ（`hair_ponytail`, `hair_short_m`, `helm_knight`, `helm_hood`, `tool_axe`, `wep_longbow` 等＋`+7`発光）を **`< 2ms`** で SE正面/NE背面 2×2 シート（`512×512`）へ実行時ベイク。
- **外部データ駆動＆`mods/` ローダー**: `data/*.json` と `mods/` の部分オーバーライドを **`F10`** で再コンパイル不要ホットリロード。

## 課題解決事例（STAR）
- **Raylib非依存 C++17 Core DLL（`ABI v4`）分離＆Godot 4.7 C# 移行**: *S:* UI・描画表現の拡張がRaylib単体の限界に近づいた一方、30K LoC超の結合済みロジックをC#へ書き直すと回帰バグと決定性崩壊の懸念がありました。*T:* ゲーム規則を重複させず表現・UI層のみをGodot 4.7（C#）へ安全に移行。*A:* `core_bridge/core_shim/raylib.h` でシミュレーション層を完全隔離し、`-Werror` ビルドで `ABI v4` DLL（固定構造体＋JSONパネルAPI）を切り出して11個のC#スクリプトとP/Invoke接続、`core_dll_test.cpp` で自動検証。*R:* 100%の動作等価性を維持したまま移行完了（`core_dll_test` **ABI=4 PASS**、`--smoke-test` **78/78 PASS**）。
- **78件のヘッドレス回帰安全網**: 経済・霧・移住/生涯/離脱・12特性・医務室・季節祭り・**V2〜V20**セーブ往復・`mods/`・色覚パレット・重なりピッキングを検証する `--smoke-test` と100日マルチシード `--balance-sim` を実装し、**78/78 全通過**を維持しながら大規模機能を統合しました。
- **ホットリロード設計＆GPU実行時ベイク**: パラメータを `data/*.json`＋`mods/` へ分離し、`art3d_baker.cpp` および `Pixel3DBaker.cs`（＋`pixel_cel.gdshader`）で装備組合せごとの `< 2ms` リアルタイム 3D→ドット絵ベイクを実現しました。

## ビルド＆検証
```cmd
:: 1. C++17 Core DLL (ABI v4) + C ABI 検証テスト
build_core.bat

:: 2. Godot 4.7.2 Mono (C#) クライアント起動
play_godot.bat

:: 3. 従来 Raylib 単体ビルド
build.bat
```
```powershell
dotnet build godot\MedievalKeep.csproj -c Debug
.\build\game.exe --smoke-test
.\build\game.exe --balance-sim
```

モジュール一覧・全操作キーは [韓国語 README](./README.md) をご覧ください。