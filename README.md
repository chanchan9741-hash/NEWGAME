<p align="right">
  <b>🇰🇷 한국어</b> | <a href="./README.en.md">🇺🇸 English</a> | <a href="./README.ja.md">🇯🇵 日本語</a>
</p>

# Medieval Keep — 2D 아이소메트릭 영지 경영 & 실시간 전술 RPG

**C++17 코어 시뮬레이션 DLL(`ABI v4`, Raylib 무의존) + Godot 4.7.2 Mono(C#) 클라이언트** 이중 계층 아키텍처로 단독 설계·구현한 **2D 아이소메트릭 판타지 영지 경영 & 실시간 부대 전투 시뮬레이션**입니다.  
M1~M5(v1.0) 전 시스템, **M6-1/M6-2 인구·건강·계절 축제 시스템(`Save V20`)**, **M6.5 Godot 4.7.2 엔진 전환**, **M7 실시간 GPU 3D→도트 스프라이트 베이커**가 통합되어 있으며, **54개 소스 파일(`42,012 LoC`, 셰이더 포함 `42,072 LoC`)**, **78개 헤드리스 자동 스모크 테스트**, **C ABI v4 검증 테스트**를 갖췄습니다.

---

## 1. 주요 지표 요약

| 항목 | 수치 / 사양 |
| :--- | :--- |
| **아키텍처 / 스택** | **C++17 Core DLL (`ABI v4`, Zero-Raylib)** + **Godot 4.7.2 Mono (C# / `net8.0`)** *(레거시 Raylib 6.0 단독 빌드 유지)* |
| **코드 규모** | C++ **43파일 (`34,820 LoC`)** — 루트 `.cpp` 17(`29,613`) · `.h` 18(`2,522`) + `core_bridge/` 8(`2,685`)<br>Godot C# **11파일 (`7,192 LoC`)** + `pixel_cel.gdshader` (`60 LoC`) = **총 `54` 소스 파일 / `42,012 LoC`** |
| **자동 검증 테스트** | **`--smoke-test` 78/78 ALL PASS** + **`core_dll_test` C ABI v4 PASS** + `--balance-sim` 100일 다중 시드 스트레스 시뮬레이션 |
| **세이브 아키텍처** | `MEDIEVAL_KEEP_SAVE_V20` 원자적 다중 슬롯 저장 (수동 3 + 롤링 자동저장 3 + 퀵세이브, **V2~V19 하위 호환**) |
| **렌더링 / 오디오** | 4방향 도트 스프라이트 + **실시간 GPU 3D→도트 베이킹(`< 2ms`, `.glb` 모듈 파츠 확장)** + `pixel_cel.gdshader` + 4트랙 적응형 OST & 16채널 2D 공간 SFX (`AudioManager.cs`) |
| **접근성 / 모딩** | 한·영 실시간 전환, Okabe-Ito 색약 고대비 팔레트, HiDPI UI 스케일, `data/*.json` & `mods/` 핫리로드(`F10`) |

---

## 2. 핵심 게임플레이 시스템 (M1–M7)

- **3주체 폐쇄순환 경제 & 거시/미시 모델**:
  - 주민 가문 공동 재산(`FamilyAccount`), 모험가 개인/파티 지갑, 영주 금고가 임금·세금(0~200% 연속 슬라이더)·상거래·전리품 수매·자율 주택 증축(Lv 1~3)·뒷마당 투자로 맞물립니다.
  - 6개 시장 국면(Market Regimes), 임금 정책, 제국 채권, 30일 인터랙티브 수지 차트(`TimeSeriesChart.cs`) 및 현금흐름 분해 UI 제공.
- **영지 개척 · 계절/한파 · 아케인 와드**:
  - 4단계 고향 폐허 복구 온보딩, 사계절 순환 및 겨울철 땔감/동상, `Thermal`·`Snare`·`Sanctified` 와드 파일론, 계절별 작업장 로스터 프리셋.
- **M6-1 / M6-2 살아있는 인구·건강·계절 축제 시스템 (`Save V19–V20`)**:
  - 정착 매력도(Attraction) 점수 산정, 정착민 헌장(`+30` / `2×`), 영토별 인구 상한(`32/52/76`), 남문/동문 도로 기반 **부부 이민(Gate-Road Immigration)**.
  - 4조건 출산 및 생애주기(연령 단계, 숙련도 50% 계승, 자동 혼인), 2일 이주 경고 후 3일차 이탈(Emigration).
  - **12종 개인 특성(Traits)** 및 스트레스(Stress) 누적, **의무실(Infirmary)**·질병 자동 치유/긴급 방역, **4대 계절 축제**(봄/여름/가을/겨울 버프, 명성, 불만·한파 완화)를 **Save V20**에 완전 영속화.
- **4직업 모험가 · 8종 2차 전직 · 4인 파티 레이드 & RTS 전투**:
  - 전사·궁수·마법사·성직자 4클래스와 Lv5+ 8개 아키타입 전직, 골든 시너지(`+20% ATK / -15% DMG`), 길드 랭크 `F → S`, 영주 출전 오라/명령 스킬(`V`), 박스 드래그 RTS 조작·5대 진형(`F`)·부대 그룹(`Ctrl+1~4`).
- **3단계 전장의 안개(`Fog of War`) & 멀티 바이옴 캠페인**:
  - 미탐색(`0`) / 탐색 장막(`1`) / 실시간 시야(`2`)를 월드·미니맵·아웃라이너·피킹 전체에 일관 적용하며 영속화.
  - 5개 개척 바이옴, 영구 보급 거점(`SectorHolding`) & 물리 보급 마차, 4대 제국 파벌/6대 칙령, 4개 테마 챌린지·시드 공유(`MK-S...`)·철인 모드·4개 멀티 엔딩.
- **M6.5 이중 계층 엔진 아키텍처 — C++17 Core DLL (`ABI v4`) + Godot 4.7.2 Mono (C#)**:
  - **네이티브 시뮬레이션 코어 (`core_bridge/`, 8파일 / `2,685 LoC`)**: `core_shim/raylib.h` + `core_loc_stub.cpp` + `core_audio_stub.cpp`로 Raylib 의존성을 완전히 제거하고 `-Wall -Wextra -Wshadow -Wpedantic -Werror`로 컴파일(`build_core.bat`)하여 `medieval_core.dll`을 생성합니다. 고정 레이아웃 C ABI 구조체(`Hud=276B`, `Tile=56B`, `Npc=144B`, `Mon=44B`)와 JSON 패널 직렬화(`core_panel_json.cpp`)를 노출합니다.
  - **Godot 4.7.2 Mono (C#) 표현 계층 (`godot/scripts/`, 11파일 / `7,192 LoC`)**: `CoreBridge.cs` P/Invoke를 통해 시뮬레이션 로직 중복 없이 `MainGame.cs`·`IsoWorld.cs`·`Pixel3DBaker.cs`·`DrawerPanels.cs`·`OverlayModals.cs`·`MinimapWidget.cs`·`TimeSeriesChart.cs`·`AudioManager.cs`·`AssetBank.cs`·`UiTheme.cs` 및 `pixel_cel.gdshader`로 렌더링·입력·UI를 담당합니다.
- **M7 실시간 GPU 3D→픽셀 아트 베이커 (`art3d_baker.h/cpp` & `Pixel3DBaker.cs`)**:
  - 모듈형 3D `.glb` 파츠(`hair_ponytail`, `hair_short_m`, `helm_knight`, `helm_hood`, `tool_axe`, `wep_longbow` 등/+7 강화 발광)를 런타임 GPU에서 SE 정면 / NE 후면 2×2 시트(`512×512`)로 **`< 2ms` 내 실시간 베이킹**.
- **외부 데이터 주도 설계 & `mods/` 오버라이드 로더**:
  - `data/buildings.json`, `economy.json`, `simulation.json`, `combat.json`을 구동 시 로드하고 **`F10`** 으로 재컴파일 없이 핫리로드. `mods/<mod_name>/`로 부분 JSON·에셋 오버라이드 지원.

---

## 3. 핵심 문제 해결 사례 (STAR)

### 사례 1. Raylib 무의존 C++17 Core DLL(`ABI v4`) 분리 및 Godot 4.7 C# 엔진 전환
- **S (Situation · 상황):** UI·렌더링·셰이더 요구사항이 커지며 순수 Raylib 2D 렌더링만으로는 확장에 한계가 왔지만, 이미 30K+ LoC 규모로 결합된 시뮬레이션 규칙을 C#으로 처음부터 재작성하면 버그와 결정론(Determinism) 붕괴 위험이 매우 컸습니다.
- **T (Task · 과제):** 게임 규칙 중복이나 시뮬레이션 동작 변화 없이 표현·UI 계층만 Godot 4.7(C#)으로 안전하게 이관해야 했습니다.
- **A (Action · 행동):** `core_bridge/core_shim/raylib.h`와 스텁(`core_loc_stub.cpp`, `core_audio_stub.cpp`)으로 순수 C++17 시뮬레이션 모듈을 Raylib에서 완전히 격리하고, `-Werror` 엄격 빌드로 버전드 C ABI(`ABI v4`, 고정 크기 구조체 + `core_panel_json.cpp`) `medieval_core.dll`을 추출했습니다. 이후 `CoreBridge.cs` P/Invoke로 11개 Godot C# 스크립트를 연결하고 `core_dll_test.cpp` 자동 ABI 검증을 구축했습니다.
- **R (Result · 결과):** **100% 시뮬레이션 동등성**을 유지한 채 엔진 전환을 완료(`core_dll_test` **ABI=4 PASS**, `--smoke-test` **78/78 ALL PASS**)했으며, 성능 핵심(C++ DLL)과 표현·UI(Godot C#)가 깔끔히 분리된 확장형 구조를 확보했습니다.

### 사례 2. 42K LoC 복합 시뮬레이션의 회귀 버그 차단 — 78종 헤드리스 스모크 테스트 & 100일 밸런스 시뮬레이터
- **S (Situation · 상황):** 가문 경제·시장 국면·이민/출산/특성·질병/축제·4인 파티 AI·전장의 안개·세이브 마이그레이션(`V2→V20`)이 강하게 결합되어 기능 추가 때마다 연쇄 회귀 버그와 후반 경제 붕괴 위험이 높았습니다.
- **T (Task · 과제):** GUI 실행 없이 수 초 내에 모든 핵심 도메인 불변식과 구버전 세이브 호환성을 자동 검증하는 회귀 안전망이 필요했습니다.
- **A (Action · 행동):** `smoke_tests.cpp`에 헤드리스 시뮬레이션 모드(`--smoke-test`)와 100일 다중 시드 스트레스 테스트(`--balance-sim`)를 구축해 경제 수지·전장의 안개·이민/생애주기/이주·12특성/의무실/4계절 축제·`mods/` 로더·색약 팔레트·**V2~V20 세이브 왕복 검증**을 자동화했습니다.
- **R (Result · 결과):** 현재 **78/78 스모크 테스트 전량 통과**(`ALL SMOKE TESTS PASSED.`)를 유지하며 대규모 M1~M7 기능을 안정적으로 통합했습니다.

### 사례 3. 데이터 주도 JSON/모드 핫리로드 + 런타임 GPU 3D→도트 베이킹 파이프라인
- **S (Situation · 상황):** 밸런스 수치를 수정할 때마다 재컴파일해야 했고, 장비/헤어 조합마다 4방향 도트 스프라이트를 수작업으로 그리는 비용이 기하급수적으로 증가했습니다.
- **T (Task · 과제):** 기획·밸런스 파라미터를 외부화하고, 모듈형 장비 조합을 런타임에 즉시 픽셀 아트 시트로 생성하는 파이프라인을 구축해야 했습니다.
- **A (Action · 행동):** `config.cpp`에서 `data/*.json`과 `mods/` 오버라이드를 핫리로드(`F10`)하도록 분리하고, C++ `art3d_baker.cpp`와 Godot `Pixel3DBaker.cs`(+ `pixel_cel.gdshader`)에서 `.glb` 모듈형 파츠를 `512×512` 2×2 시트(SE 정면 / NE 후면)로 실시간 베이킹하도록 구현했습니다.
- **R (Result · 결과):** 재컴파일 없는 밸런스 튜닝 및 장비 조합별 `< 2ms` GPU 실시간 스프라이트 베이킹 기반을 완성했습니다.

---

## 4. 모듈 구조

- **C++17 시뮬레이션 / 코어 (`root`, `17 .cpp / 18 .h`)**:
  - 진입점: `main.cpp`
  - 코어 / 영속성: `constants.h`, `types.h`, `utils.h/cpp`, `settlement_systems.h/cpp`, `save_system.h/cpp` (`SAVE_V20`)
  - 시뮬레이션 / AI / 전투: `simulation.h/cpp`, `npc_ai.h/cpp`, `military.h/cpp`
  - 레거시 Raylib 표현 계층: `assets.h/cpp`, `art3d_baker.h/cpp` (M7), `vfx.h/cpp`, `audio.h/cpp`, `renderer.h/cpp`, `ui_panels.h/cpp`, `ui_drawers.h/cpp`, `loc.h/cpp`
  - 설정 / 검증: `config.h/cpp`, `smoke_tests.h/cpp`
- **C++17 Core DLL 브리지 (`core_bridge/`, `8파일`)**:
  - `core_api.h/cpp`, `core_internal.h`, `core_panel_json.cpp`, `core_loc_stub.cpp`, `core_audio_stub.cpp`, `core_shim/raylib.h`, `core_dll_test.cpp`
- **Godot 4.7.2 Mono C# 클라이언트 (`godot/`)**:
  - 프로젝트 / 씬 / 셰이더: `project.godot`, `MedievalKeep.csproj`, `scenes/Main.tscn`, `shaders/pixel_cel.gdshader`
  - 스크립트(`scripts/`, `11파일`): `CoreBridge.cs`, `MainGame.cs`, `IsoWorld.cs`, `Pixel3DBaker.cs`, `DrawerPanels.cs`, `OverlayModals.cs`, `MinimapWidget.cs`, `TimeSeriesChart.cs`, `AudioManager.cs`, `AssetBank.cs`, `UiTheme.cs`
- **외부 데이터 / 모딩 / 에셋**: `data/*.json`, `mods/`, `assets/models/gear/*.glb`, `tools/art3d/`

---

## 5. 빌드 및 검증

### C++17 Core DLL (`ABI v4`) & C ABI 검증 테스트
```cmd
build_core.bat
```
(`godot\bin\medieval_core.dll` 빌드 및 `build\core_dll_test.exe` 자동 실행 검증)

### Godot 4.7.2 Mono (C#) 클라이언트 실행 / 빌드
```cmd
play_godot.bat
```
```powershell
dotnet build godot\MedievalKeep.csproj -c Debug
```

### 레거시 Raylib 단독 빌드 & 헤드리스 자동 테스트
```cmd
build.bat
```
```powershell
.\build\game.exe --smoke-test
.\build\game.exe --balance-sim
```

### 주요 단축키
- **카메라**: `WASD` / 방향키 / 휠 드래그 · 줌: 마우스 휠 · `Home` 시청 이동 · `Ctrl+F1~F4` / `F1~F4` 북마크
- **시간**: `Space` 일시정지/재개 · `+` / `-` 배속(`1x`–`15x`)
- **모드 / UI**: `B` 건설 · `C` 명령 · `Q` 퀘스트/길드 · `M` 군사 · `Tab` 경제 차트 · `L` 연대기 · `K` 제국/외교 · `H` 히트맵 · `E` 영토 확장
- **전투 / 시스템**: `Ctrl+1~4` / `1~4` 부대 그룹 · `V` 영주 스킬 · `F` 5대 진형 · `R` 후퇴 · `F5`/`F9` 퀵 세이브/로드 · **`F10` JSON·모드 핫리로드** · `ESC` 메뉴
