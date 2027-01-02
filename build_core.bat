@echo off
setlocal

echo ===================================================
echo   Medieval Keep: C++17 Core DLL Auto-Build Script
echo ===================================================

if not exist godot\bin mkdir godot\bin
if not exist build mkdir build

set "CORE_SRCS=config.cpp utils.cpp settlement_systems.cpp simulation.cpp npc_ai.cpp military.cpp save_system.cpp vfx.cpp core_bridge\core_loc_stub.cpp core_bridge\core_audio_stub.cpp core_bridge\core_api.cpp core_bridge\core_panel_json.cpp"

where g++ >nul 2>nul
if errorlevel 1 (
    echo [ERROR] g++ compiler not found in PATH.
    exit /b 1
)

echo [1/2] Compiling godot\bin\medieval_core.dll (zero Raylib dependency)...
g++ -shared -std=c++17 -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
    -Wall -Wextra -Wshadow -Wpedantic -Werror -Wno-missing-field-initializers ^
    -DMEDIEVAL_CORE_EXPORTS ^
    -Icore_bridge\core_shim -Icore_bridge -I. ^
    %CORE_SRCS% ^
    -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic ^
    -Wl,--out-implib,build\libmedieval_core.a ^
    -o godot\bin\medieval_core.dll
if errorlevel 1 (
    echo [ERROR] medieval_core.dll compilation failed.
    exit /b 1
)

echo [2/2] Building and running C ABI verification test...
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror ^
    -Icore_bridge core_bridge\core_dll_test.cpp ^
    -Lbuild -lmedieval_core ^
    -static-libgcc -static-libstdc++ ^
    -o build\core_dll_test.exe
if errorlevel 1 (
    echo [ERROR] core_dll_test.exe compilation failed.
    exit /b 1
)

copy /Y godot\bin\medieval_core.dll build\medieval_core.dll >nul
build\core_dll_test.exe
if errorlevel 1 (
    echo [ERROR] core_dll_test failed!
    exit /b 1
)

echo ===================================================
echo   [SUCCESS] godot\bin\medieval_core.dll verified!
echo ===================================================
exit /b 0
