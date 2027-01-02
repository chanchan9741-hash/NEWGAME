@echo off
setlocal

set "GODOT_EXE=E:\coldwar\engine\Godot_v4.7.2-stable_mono_win64\Godot_v4.7.2-stable_mono_win64.exe"

if not exist godot\bin\medieval_core.dll (
    echo [INFO] Building medieval_core.dll first...
    call build_core.bat
    if errorlevel 1 exit /b 1
)

echo [INFO] Building Godot C# assembly...
dotnet build godot\MedievalKeep.csproj -c Debug
if errorlevel 1 exit /b 1

if not exist "%GODOT_EXE%" (
    echo [ERROR] Godot 4.7.2 Mono not found at "%GODOT_EXE%"
    exit /b 1
)

echo [INFO] Launching Medieval Keep on Godot 4.7.2...
start "" "%GODOT_EXE%" --path "%~dp0godot"
exit /b 0
