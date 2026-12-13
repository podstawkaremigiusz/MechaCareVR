@echo off
setlocal
cd /d "%~dp0Plugins\MechaCareUI\Glos"
set "PY=python"
where py >nul 2>nul && set "PY=py -3"
echo ================================================
echo  MechaCare - przygotowanie sterowania glosem
echo ================================================
%PY% --version >nul 2>nul
if errorlevel 1 (
  echo Nie znaleziono Pythona. Zainstaluj Python 3.10+ z python.org
  echo ^(zaznacz "Add python.exe to PATH"^) i uruchom ten plik jeszcze raz.
  pause
  exit /b 1
)
echo [1/3] Instaluje biblioteki: vosk, sounddevice, pyttsx3...
%PY% -m pip install -r requirements.txt
if errorlevel 1 (
  echo Instalacja bibliotek nie powiodla sie - sprawdz komunikat powyzej ^(Python 3 w PATH, internet^).
  pause
  exit /b 1
)
if exist "vosk-model-small-pl-0.22\am" (
  echo [2/3] Model jezyka polskiego juz jest.
) else (
  echo [2/3] Pobieram polski model mowy ^(ok. 50 MB, widac pasek postepu^)...
  curl.exe -L --fail -o model.zip "https://alphacephei.com/vosk/models/vosk-model-small-pl-0.22.zip"
  powershell -NoProfile -ExecutionPolicy Bypass -Command "Expand-Archive -Path 'model.zip' -DestinationPath '.' -Force; Remove-Item 'model.zip'"
  if not exist "vosk-model-small-pl-0.22\am" (
    echo Nie udalo sie pobrac modelu. Pobierz recznie vosk-model-small-pl-0.22.zip
    echo z https://alphacephei.com/vosk/models i rozpakuj do:
    echo %CD%
    pause
    exit /b 1
  )
)
echo [3/3] Naturalny glos lektora ^(Piper, ok. 65 MB^)...
%PY% -m pip install piper-tts
if errorlevel 1 (
  echo Nie udalo sie zainstalowac piper-tts - zostaje glos systemowy Windows.
  goto koniec
)
if not exist "lektor" mkdir "lektor"
if exist "lektor\pl_PL-gosia-medium.onnx.json" (
  echo Glos lektora juz jest.
) else (
  echo Pobieram glos lektora - widac pasek postepu...
  curl.exe -L --fail -o "lektor\pl_PL-gosia-medium.onnx" "https://huggingface.co/rhasspy/piper-voices/resolve/main/pl/pl_PL/gosia/medium/pl_PL-gosia-medium.onnx"
  curl.exe -L --fail -o "lektor\pl_PL-gosia-medium.onnx.json" "https://huggingface.co/rhasspy/piper-voices/resolve/main/pl/pl_PL/gosia/medium/pl_PL-gosia-medium.onnx.json"
  if not exist "lektor\pl_PL-gosia-medium.onnx.json" echo Nie udalo sie pobrac glosu - zostaje glos systemowy Windows.
)
:koniec
echo.
%PY% mechacare_glos.py --test
echo.
echo Gotowe. Sterowanie glosem wlaczasz w grze klawiszem V.
pause
endlocal
