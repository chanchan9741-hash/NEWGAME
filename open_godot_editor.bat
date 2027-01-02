@echo off
setlocal

set "GODOT_EXE=E:\coldwar\engine\Godot_v4.7.2-stable_mono_win64\Godot_v4.7.2-stable_mono_win64.exe"
if not exist "%GODOT_EXE%" (
    echo [ERROR] Godot 4.7.2 Mono not found at "%GODOT_EXE%"
    exit /b 1
)

start "" "%GODOT_EXE%" --editor --path "%~dp0godot"
exit /b 0
