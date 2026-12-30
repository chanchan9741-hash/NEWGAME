@echo off
setlocal

echo ===================================================
echo   Medieval Keep: 2D Builder Auto-Build Script
echo ===================================================

if exist raylib goto SKIP_DOWNLOAD
echo [ERROR] raylib directory not found.
exit /b 1

:SKIP_DOWNLOAD
if not exist build mkdir build

set "VS_PATH="
if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"

set "SRC_FILES=main.cpp assets.cpp art3d_baker.cpp audio.cpp vfx.cpp config.cpp loc.cpp utils.cpp settlement_systems.cpp save_system.cpp renderer.cpp simulation.cpp npc_ai.cpp military.cpp ui_panels.cpp ui_drawers.cpp smoke_tests.cpp"

if not "%VS_PATH%"=="" (
    echo [INFO] Compiling with MSVC: "%VS_PATH%"
    call "%VS_PATH%" x64
    cl.exe /utf-8 /EHsc /MD /O2 /std:c++17 /I raylib/include %SRC_FILES% /Fe:build/game.exe /link /LIBPATH:raylib/lib raylib.lib User32.lib Gdi32.lib Winmm.lib Shell32.lib Opengl32.lib
    if errorlevel 1 goto BUILD_ERROR
    goto BUILD_OK
)

where g++ >nul 2>nul
if errorlevel 1 (
    echo [ERROR] Neither MSVC nor g++ compiler was found.
    exit /b 1
)

echo [INFO] MSVC not found; compiling with g++ (MinGW)...
g++ -std=c++17 -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall -Wextra -Wno-missing-field-initializers -Iraylib/include %SRC_FILES% -Lraylib/lib -lraylibdll -lopengl32 -lgdi32 -lwinmm -o build/game.exe
if errorlevel 1 goto BUILD_ERROR

:BUILD_OK
if exist raylib\lib\raylib.dll (
    copy /Y raylib\lib\raylib.dll build\raylib.dll >nul
)
echo ===================================================
echo   [SUCCESS] Build successful!
echo   Executable path: build\game.exe
echo ===================================================
exit /b 0

:BUILD_ERROR
echo [ERROR] Compilation failed.
exit /b 1
