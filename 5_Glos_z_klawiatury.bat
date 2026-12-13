@echo off
setlocal
cd /d "%~dp0Plugins\MechaCareUI\Glos"
set "PY=python"
where py >nul 2>nul && set "PY=py -3"
chcp 65001 >nul
echo MechaCare - komendy wpisywane z klawiatury (test bez mikrofonu).
echo Wpisz np.: wybierz las / idz naprzod / skrec w lewo / stop sesja
%PY% mechacare_glos.py --tekst %*
pause
endlocal
