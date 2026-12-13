@echo off
chcp 65001 >nul
cd /d "%~dp0"
echo MechaCare - komendy wpisywane z klawiatury (test bez mikrofonu)
python mechacare_glos.py --tekst %*
pause
