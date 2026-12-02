@echo off
rem Double-click to play the Unreal version of Paws Before Dawn.
rem To join a friend straight away, drag this file into a terminal and add their address, e.g.:
rem   "Play Paws Before Dawn.bat" 192.168.1.20
set UE=C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe
if not exist "%UE%" (
  echo Unreal Engine 5.8 was not found at "%UE%".
  echo Install it from the Epic Games Launcher, or edit this file to point at it.
  pause
  exit /b 1
)
start "" "%UE%" "%~dp0PawsBeforeDawn\PawsBeforeDawn.uproject" %1 -game -windowed -ResX=1600 -ResY=900
