# MechaCare VR

Interfejs VR dla seniorów, także osób leżących – projekt zespołowy MechaCare (Team 12.1), Politechnika Warszawska.

Użytkownik może wybrać się na wirtualny spacer (las, park, jezioro), zwiedzić muzeum z prawdziwymi obrazami i lektorem, porozmawiać w poczekalni albo zrobić ćwiczenie oddechowe. Całość obsługuje się **jednym joystickiem i jednym przyciskiem** albo **głosem po polsku**.

## Funkcje

- **Sterowanie głosem offline** – rozpoznawanie mowy Vosk (model polski) z gramatyką ograniczoną do komend, naturalny lektor neuronowy Piper (zapasowo Windows SAPI), komunikacja z Unrealem po UDP.
- **Duży, czytelny interfejs** – panel UMG w przestrzeni 3D, wysoki kontrast, powiększone napisy, ściąga z obrazkami.
- **Tryb leżący** – kalibracja widoku kompensuje pozycję głowy na łóżku.
- **Spacer automatyczny** – lewa gałka włącza/wyłącza marsz i skręca, prawa rozgląda się; komendy „idź w lewo”, „spójrz w górę”, „usiądź na ławce”, „wróć na ścieżkę”; ściąga komend obok widoku.
- **Muzeum** – sześć obrazów z domeny publicznej, opisy czytane przez lektora, zwiedzanie z przewodnikiem i quiz.
- **Żywe sceny** – spacerowicze, psy, sarny, wiewiórki, ptaki, kaczki; proceduralny dźwięk otoczenia.
- **Panel opiekuna** – czas sesji, wezwania pomocy, historia zdarzeń, log sesji w JSON.
- **Gogle VR** – OpenXR, celowanie kontrolerem Quest (laser); bez gogli wirtualny kontroler sterowany myszą.

## Technologie

Unreal Engine 5.8 (C++, UMG budowane w kodzie), Python 3 (Vosk, Piper, pyttsx3, sounddevice), OpenXR. Teksty, sceny, eksponaty i ustawienia w `Plugins/MechaCareUI/Config/MechaCare/mechacare.json` – zmiana bez kompilacji.

## Struktura

| Ścieżka | Zawartość |
|---|---|
| `Plugins/MechaCareUI/Source` | moduł C++: postać i sterowanie, logika ekranów, panel, sceny testowe, sesja |
| `Plugins/MechaCareUI/Glos` | usługa głosowa (Python) i lista komend |
| `Plugins/MechaCareUI/Config` | konfiguracja i treści interfejsu |
| `Plugins/MechaCareUI/Obrazy` | skrypt pobierający obrazy do muzeum |

## Uruchomienie (Windows)

1. `0_Przygotuj_glos.bat` – biblioteki Pythona i model mowy (raz).
2. `0b_Pobierz_obrazy.bat` – obrazy do muzeum (raz).
3. `1_Kompiluj_i_otworz_edytor.bat` – kompilacja i edytor, potem **Play**.
4. W grze **V** włącza sterowanie głosem, **P** – panel opiekuna.

Szczegóły: `INSTRUKCJA.txt` i `Plugins/MechaCareUI/README.md`.
