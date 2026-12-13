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
echo ================================================
echo  MechaCare VR - kompilacja kodu C++ (1-5 min)
echo ================================================
call "%UE%\Engine\Build\BatchFiles\Build.bat" MechaCareVREditor Win64 Development -Project="%~dp0MechaCareVR.uproject" -WaitMutex
if errorlevel 1 (
  echo.
  echo ************************************************************
  echo  KOMPILACJA NIE POWIODLA SIE.
  echo  Szczegoly bledu sa w liniach z "error" powyzej.
  echo  Pelny log: %LOCALAPPDATA%\UnrealBuildTool\Log.txt
  echo ************************************************************
  pause
  exit /b 1
)
echo Kompilacja OK - uruchamiam edytor...
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0MechaCareVR.uproject"
endlocal
