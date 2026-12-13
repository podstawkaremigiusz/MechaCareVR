@echo off
chcp 65001 >nul
cd /d "%~dp0"
echo MechaCare - usluga glosowa
if not exist "vosk-model-small-pl-0.22" (
  echo Brak modelu. Pobierz vosk-model-small-pl-0.22 z https://alphacephei.com/vosk/models
  echo i rozpakuj go do tego folderu: %~dp0
  pause
  exit /b 1
)
python mechacare_glos.py --model vosk-model-small-pl-0.22 %*
pause
