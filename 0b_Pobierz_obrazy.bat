@echo off
chcp 65001 >nul
echo Pobieranie obrazow do muzeum (Wikimedia Commons, domena publiczna)...
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Plugins\MechaCareUI\Obrazy\pobierz_obrazy.ps1"
echo.
echo Obrazy sa w Plugins\MechaCareUI\Obrazy. Wystarczy raz.
pause
