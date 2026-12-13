@echo off
setlocal
cd /d "%~dp0Plugins\MechaCareUI\Glos"
set "PY=python"
where py >nul 2>nul && set "PY=py -3"
if not exist "vosk-model-small-pl-0.22\am" (
  echo Brak modelu mowy - najpierw uruchom 0_Przygotuj_glos.bat
  pause
  exit /b 1
)
echo MechaCare - sterowanie glosem. Zostaw to okno otwarte w trakcie gry.
echo Inny mikrofon: dopisz --urzadzenie N  ^(lista: %PY% mechacare_glos.py --lista-urzadzen^)
%PY% mechacare_glos.py --model vosk-model-small-pl-0.22 %*
pause
endlocal
