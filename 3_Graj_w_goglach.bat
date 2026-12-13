@echo off
setlocal
cd /d "%~dp0"

set "UE=%USERPROFILE%\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" set "UE=C:\Program Files\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" (
  echo Nie znaleziono Unreal Engine 5.8. Popraw sciezke UE w tym pliku.
  pause
  exit /b 1
)
if not exist "%~dp0Plugins\MechaCareUI\Binaries\Win64\UnrealEditor-MechaCareUI.dll" (
  echo Najpierw uruchom 1_Kompiluj_i_otworz_edytor.bat
  pause
  exit /b 1
)
echo Gogle musza byc podlaczone (np. Quest przez Link / Air Link) przed startem.
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0MechaCareVR.uproject" -game -vr
endlocal
