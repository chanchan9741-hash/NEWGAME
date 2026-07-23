@echo off

echo ===================================================
echo   MetroGrid: 2D Builder Auto-Build Script
echo ===================================================

REM 1. Check and download Raylib
if exist raylib goto SKIP_DOWNLOAD

echo [INFO] raylib directory not found.
echo [INFO] Downloading raylib-6.0_win64_msvc16.zip from GitHub...

powershell -Command "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; Invoke-WebRequest -Uri 'https://github.com/raysan5/raylib/releases/download/6.0/raylib-6.0_win64_msvc16.zip' -OutFile 'raylib.zip'"
if errorlevel 1 goto DOWNLOAD_ERROR

echo [INFO] Download complete. Extracting archive...
powershell -Command "Expand-Archive -Path 'raylib.zip' -DestinationPath 'raylib_temp' -Force"
if errorlevel 1 goto EXTRACT_ERROR

echo [INFO] Organizing directories...
move raylib_temp\raylib-6.0_win64_msvc16 raylib
del raylib.zip
rmdir /s /q raylib_temp

echo [INFO] Raylib library setup complete!
goto SKIP_DOWNLOAD

:DOWNLOAD_ERROR
echo [ERROR] Failed to download Raylib.
exit /b 1

:EXTRACT_ERROR
echo [ERROR] Failed to extract archive.
exit /b 1

:SKIP_DOWNLOAD

REM 2. VS Developer Environment Setup
set "VS_PATH="
if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"

if "%VS_PATH%"=="" goto VS_ERROR

echo [INFO] Loading MSVC compiler environment: "%VS_PATH%"
call "%VS_PATH%" x64
goto COMPILER_OK

:VS_ERROR
echo [ERROR] MSVC compiler environment script (vcvarsall.bat) not found.
exit /b 1

:COMPILER_OK

REM 3. Compile
if exist build goto SKIP_MKDIR
mkdir build
:SKIP_MKDIR

echo [INFO] Compiling C++ code (main.cpp -> build\game.exe)...
cl.exe /utf-8 /EHsc /MD /O2 /std:c++17 /I raylib/include main.cpp /Fe:build/game.exe /link /LIBPATH:raylib/lib raylib.lib User32.lib Gdi32.lib Winmm.lib Shell32.lib Opengl32.lib

if errorlevel 1 goto BUILD_ERROR

echo ===================================================
echo   [SUCCESS] Build successful!
echo   Executable path: build\game.exe
echo ===================================================
exit /b 0

:BUILD_ERROR
echo [ERROR] Compilation failed.
exit /b 1
