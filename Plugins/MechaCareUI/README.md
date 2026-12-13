# MechaCare UI – interfejs VR (Unreal Engine 5)

Plugin z interfejsem z prezentacji „Projekt interfejsu VR” (podzadanie #5): menu główne, wycieczka, poczekalnia, muzeum, ćwiczenia, pomoc, przerwa i koniec sesji. Sterowanie jednym joystickiem i głosem po polsku. Cały interfejs jest zbudowany w C++, więc nie trzeba niczego wyklikiwać w UMG.

## Zawartość

```
MechaCareUI/
├─ MechaCareUI.uplugin
├─ Config/MechaCare/mechacare.json   ← teksty, imię seniora, sceny, eksponaty, ćwiczenia, klawisze, ustawienia
├─ Source/MechaCareUI/               ← kod C++
│   ├─ MCCharacter      – postać VR: kamera/gogle, panel, ruch, joystick, tryb leżący
│   ├─ MCInterfaceComponent – logika ekranów i komend
│   ├─ MCPanelWidget    – wygląd (panel UMG budowany w kodzie)
│   ├─ MCSessionSubsystem – sesja, limit czasu, dziennik, połączenie z usługą głosową
│   └─ MCGameMode       – tryb gry używający MCCharacter
└─ Glos/                             ← usługa rozpoznawania mowy (Python + Vosk, offline)
```

## Instalacja w projekcie

1. Projekt musi być C++. Jeśli jest tylko Blueprintowy: w edytorze *Tools → New C++ Class → None → Create* (wymaga Visual Studio 2022 z pakietem „Game development with C++”).
2. Skopiuj folder `MechaCareUI` do `<Projekt>/Plugins/` (utwórz `Plugins`, jeśli nie ma).
3. Prawy przycisk na pliku `.uproject` → *Generate Visual Studio project files*, potem otwórz projekt – Unreal zapyta o przebudowanie modułu, kliknij *Tak*.
4. *Project Settings → Maps & Modes → Default GameMode* = `MCGameMode`. Na mapie musi być `Player Start`.
5. Test bez gogli: zwykłe *Play*. Test w goglach: włączony plugin OpenXR, gogle podłączone (np. Quest przez Link) i *Play → VR Preview*.

Przy problemach z budowaniem szczegóły są w *Output Log* edytora albo w logu UnrealBuildTool.

## Sterowanie

| Akcja | Joystick / pad | Klawiatura | Głos |
|---|---|---|---|
| Wybór kafla | wychylenie lewo/prawo (trzeba przytrzymać ¼ s – filtr drżenia) | strzałki / WASD | „w lewo”, „w prawo” albo nazwa kafla |
| Zatwierdzenie | duży przycisk (A) | Enter / spacja | „ok”, „tak”, „wybierz” |
| Wróć | B | Backspace | „wróć” |
| Pomoc | Y | H | „pomoc”, „wezwij opiekuna” |
| Spacer | wychylenie przód/tył, obrót lewo/prawo | strzałki / WASD | „idź”, „stop”, „skręć w lewo”, „zawróć”, „rozejrzyj się”, „wolniej” |
| Menu w trakcie spaceru | duży przycisk | Enter | „pauza” |
| Ustaw widok (tryb leżący) | Menu | R | „ustaw widok” |
| Zakończ sesję | View | End | „stop sesja” |

Klawisze zmienia się w `mechacare.json` → `klawisze` (nazwy jak w Unrealu, np. `Gamepad_FaceButton_Bottom`). Joystick inny niż pad Xbox: włącz plugin *RawInput* i dopisz jego przyciski (np. `GenericUSBController_Button1`).

**Tryb leżący (FR-03):** po założeniu gogli opiekun prosi seniora, żeby patrzył wygodnie przed siebie, i naciska R / mówi „ustaw widok”. Ta pozycja głowy staje się „patrzeniem prosto” w lesie, a w nagłówku pokazuje się szacowany kąt oparcia łóżka. Dla osoby siedzącej ustaw `"tryb_lezacy": false`.

## Sceny testowe i wirtualny joystick

Na mapie-szablonie (`Template_Default`) plugin sam buduje proste sceny z kształtów silnika: ogród przy menu, las (sosny, ścieżka, 3 ptaki na gałęzi do ćwiczenia), park (alejki, ławki, latarnie, fontanna), jezioro (pomost, łódka, trzcina), muzeum (sala z 3 obrazami złożonymi z kształtów – „Następny” i „Przybliż” płynnie przesuwają do obrazu) i poczekalnię (pokój z rozmówczynią w fotelu). Na prawdziwej mapie (np. las kolegi) nic się nie buduje – lista map w `mapy_dla_scen_testowych`.

Na ekranie komputera w prawym dolnym rogu jest wirtualny joystick (test „jak w VR” bez gogli i pada):
- **SPACER: IDŹ/STOP** (albo Q, albo gałka w przód/tył) – marsz rusza i idzie sam, zatrzymuje go drugie kliknięcie,
- **LEWO / PRAWO** (przytrzymać) – skręt w trakcie spaceru, w menu – zmiana kafla,
- **OK, WRÓĆ, GÓRA, DÓŁ, POMOC, WIDOK**,
- **WŁĄCZ GŁOS (V)** – patrz niżej,
- prawy przycisk myszy + ruch myszy – rozglądanie się jak głową w goglach,
- **wirtualny kontroler VR**: w „prawej ręce” jest model kontrolera z laserem, który celuje tam, gdzie kursor; laser robi się złoty nad kaflem, lewy przycisk myszy = spust (wybór kafla). Wyłączenie: `"wirtualny_kontroler": false`.

Wyłączenie joysticka: `"wirtualny_joystick": false`.

## Nowości

- **Laser z kontrolerów Questa** (VR Preview): z prawego kontrolera wychodzi laser, kafel pod laserem podświetla się na złoto, spust wybiera. Spust lewego kontrolera przełącza laser na lewą rękę.
- **Żywe sceny**: ptaki krążą nad drzewami, chmury płyną, motyle latają nad kwiatami, trawa, fontanna z kroplami, kołysząca się łódka, błyski na jeziorze, rozmówczyni w poczekalni kiwa głową, zegar ścienny pokazuje prawdziwą godzinę.
- **Dźwięki natury** generowane w kodzie (bez plików audio): wiatr, świergot ptaków, szum wody, fontanna, tykanie zegara. Wyłącza je przycisk „Dźwięk otoczenia” albo `"dzwieki_natury": false`.
- **Ćwiczenie oddechowe** („Oddech” w menu spaceru albo komenda głosowa „oddech”/„relaks”): koło rośnie przy wdechu, czeka, maleje przy wydechu, lektor podpowiada; 5 oddechów 4-2-6 s (zmiana w `ustawienia.oddech_*`).
- **Panel opiekuna** w lewym górnym rogu monitora (w goglach niewidoczny): czas sesji, ekran i miejsce, stan głosu, liczniki komend i wyniki ćwiczeń, ostatnie zdarzenia. Wezwanie pomocy miga na czerwono, przycisk **PRZYJĄŁEM, IDĘ** mówi seniorowi, że opiekun już idzie. Przyciski: +5 MIN, USTAW WIDOK, ZAKOŃCZ SESJĘ. Klawisz **P** chowa panel.
- **Wygląd**: ikony na kaflach, płynne powiększenie zaznaczonego kafla, łagodne przenikanie ekranów, ekran powitania z dniem tygodnia, datą i godziną.

## Sterowanie w ruchu

- **Lewa gałka** (pad, lewy kontroler VR): przód – idziemy, tył – stop, boki – skręt.
- **Prawa gałka** (pad, prawy kontroler VR): rozglądanie się bez zmiany kierunku marszu. W goglach obrót skokowy (30°/15°), bez gogli płynny.
- Głos: „wróć na ścieżkę” / „reset” ustawia na najbliższej ścieżce przodem wzdłuż niej i prostuje wzrok (na mapie bez ścieżek – miejsce startu; w muzeum – przed bieżący obraz). Ten sam przycisk „NA ŚCIEŻKĘ” jest w menu spaceru.
- Przy włączonym głosie po prawej stronie widoku wisi ściąga komend (`teksty.karta_komend`, wyłączenie: `ustawienia.karta_komend`).

## Lektor

Usługa głosowa najpierw próbuje naturalnego głosu neuronowego **Piper** (offline, `Glos/lektor/*.onnx`, domyślnie `pl_PL-gosia-medium`, pobiera go `0_Przygotuj_glos.bat`), a gdy go nie ma – głosu systemowego Windows. Tempo: `--wolniej 1.15`. Komunikaty o ruchu (siadanie, wstawanie) są tylko na ekranie, lektor czyta instrukcję, opisy obrazów, godzinę i miejsce.

## Czytelność i instrukcja

- Wszystkie napisy są powiększone (`ustawienia.skala_tekstu`, domyślnie 1.15). Menu główne ma 6 dużych kafli: Wycieczka, Rozmowa, Muzeum, Relaks, Jak sterować?, Wezwij opiekuna.
- **Instrukcja** (3 strony z obrazkami: joystick, przycisk, głos / spacer / pomoc) pojawia się sama po „ZACZYNAMY” (raz na sesję, `instrukcja_na_starcie`). Można ją otworzyć kafelkiem „JAK STEROWAĆ?” albo głosem: „instrukcja”, „jak sterować”, „co mogę powiedzieć”. Lektor czyta każdą stronę.
- Treść instrukcji jest w `instrukcja.strony` w mechacare.json (ikona, tytuł, tekst) i można ją zmieniać bez kompilacji.

## Życie w scenach

Ogród: spacerowiczka z psem, wiewiórka. Las: sarna i jeleń na polanie (skubią trawę, zastygają, gdy ktoś podejdzie), turysta na ścieżce, wiewiórki. Park: czworo spacerowiczów w alejkach, pan z psem, wiewiórka. Jezioro: para z psem na brzegu. Muzeum: dwoje zwiedzających, którzy stają z boku obrazów. Postacie zatrzymują się przed użytkownikiem i nie przechodzą przez niego.

## Muzeum z prawdziwymi obrazami

W sali wisi sześć obrazów z domeny publicznej (Chełmoński – „Bociany”, Matejko – „Stańczyk”, Boznańska – „Dziewczynka z chryzantemami”, Szyszkin – „Poranek w lesie sosnowym”, Van Gogh – „Słoneczniki”, Monet – „Staw z liliami wodnymi”), w złotych ramach, z tabliczkami i barierkami.

- Obrazy pobiera raz `0b_Pobierz_obrazy.bat` (z Wikimedia Commons do `Plugins/MechaCareUI/Obrazy`). Bez nich w ramach są obrazy złożone z kształtów.
- **PRZEWODNIK** – oprowadza po wszystkich obrazach: podchodzi do obrazu, lektor czyta tytuł, autora i opis (napisy na ekranie), potem następny obraz. Na koniec proponuje krótki quiz o obrazach.
- Własne obrazy: dopisz pozycję w `muzeum.eksponaty` (`tytul`, `autor`, `rok`, `opis`, `plik`: ścieżka JPG/PNG względem folderu pluginu).

## Ruch i spojrzenie głosem (spacer)

| Powiedz | Co się dzieje |
|---|---|
| „idź w lewo” / „idź w prawo” | skręt o 90° i dalszy spacer |
| „spójrz w lewo / w prawo / w górę / w dół”, „obejrzyj się” | powolne spojrzenie bez obracania ciała |
| „patrz prosto” | powrót wzroku przed siebie (też sam przy ruszeniu) |
| „usiądź na ławce” | podejście do najbliższej ławki (do 25 m) i siadanie – niższy punkt widzenia |
| „wstań” | wstanie z ławki („idź” też wstaje) |
| „która godzina”, „gdzie jestem” | lektor odpowiada na każdym ekranie |

Spojrzenie i siadanie działają też w muzeum (ławki na środku sali). Na własnej mapie (np. las kolegi) ławką jest każdy aktor z tagiem `MC_Lawka` – przodem tam, gdzie siedzi się twarzą. Kąty i zasięg: `ustawienia.spojrzenie_*`, `obrot_idz_st`, `lawka_zasieg_cm`.

## Sterowanie głosem

Rozpoznawanie działa w osobnym programie na tym samym komputerze (PC VR / Quest przez Link). Model słucha tylko fraz z `Glos/komendy_pl.json`, co poprawia skuteczność przy cichym, niewyraźnym głosie.

1. Python 3.10+ → w folderze `Glos`: `pip install -r requirements.txt`
2. Pobierz model **vosk-model-small-pl-0.22** (ok. 50 MB) z https://alphacephei.com/vosk/models i rozpakuj do `Glos/`.
3. W grze naciśnij **V** (albo przycisk „WŁĄCZ GŁOS” na wirtualnym joysticku, LB na padzie). Gra sama uruchomi usługę (okno konsoli startuje zminimalizowane), po kilku sekundach na pasku pojawi się zielone „GŁOS: SŁUCHAM”. Kolejne V wstrzymuje i wznawia słuchanie. Można też uruchomić usługę ręcznie: `uruchom_glos.bat`.
4. Bez mikrofonu: `uruchom_tekstowo.bat` – wpisujesz komendy z klawiatury (np. `wybierz las`).
5. `python mechacare_glos.py --test` sprawdza dopasowanie fraz; `--lista-urzadzen` pokazuje numery mikrofonów (`--urzadzenie N`), `--prog 0.5` obniża wymaganą pewność.

Gdy usługa nie działa, interfejs pokazuje „GŁOS: WYŁĄCZONY” i wszystko da się zrobić joystickiem (zapasowa metoda z analizy ryzyk).

**Lektor:** jeśli w Windows jest polski głos (np. Paulina) widoczny dla SAPI5, usługa czyta komunikaty i opisy eksponatów. Gdy go nie ma, działają same napisy. Wyłączenie: `"lektor": false` albo `--bez-lektora`.

Nowa fraza = dopisanie jej do listy w `komendy_pl.json` (bez rekompilacji). Identyfikatorów (kluczy) nie zmieniajcie – C++ na nie reaguje.

## Połączenie z lasem kolegi

1. Wkopiujcie plugin do jego projektu (albo jego mapę do waszego) i ustawcie `MCGameMode` (w *Project Settings* albo w *World Settings → GameMode Override* mapy lasu).
2. W `mechacare.json` → `sceny` wpiszcie ścieżkę mapy, np. `"mapa": "/Game/Las/Mapy/Las"`. Wtedy „Wycieczka → Las” wczyta jego poziom i od razu włączy tryb spaceru. Puste `"mapa"` = scena w bieżącym poziomie (można też po prostu ustawić las jako mapę startową).
3. Dźwięki: aktory *Ambient Sound* są wyciszane przyciskiem „Dźwięk otoczenia” automatycznie. Inne źródła (ptaki, strumień) – dodajcie im tag aktora `MC_Otoczenie`.
4. Teren musi mieć kolizję (landscape ma ją domyślnie). Prędkość, obrót i wysokość oczu są w `ustawienia`.
5. Ćwiczenia: pytania w `cwiczenia` powinny pasować do sceny (np. tyle ptaków, ile naprawdę siedzi na gałęzi). Ćwiczenie proponuje się samo po `cwiczenie_po_min` minutach. Można je też wywołać z Blueprintu, np. w Trigger Box: *Get Player Pawn → Cast to MCCharacter → Get UI Logic → Start Exercise (Index)*.
6. Jeśli drzewa zasłaniają panel: zróbcie kopię materiału `Widget3DPassThrough_Translucent` z zaznaczonym *Disable Depth Test* i wpiszcie jej ścieżkę w `material_panelu`.

## Punkty zaczepienia dla reszty systemu

W podsystemie `MCSessionSubsystem` (Blueprint: *Get Game Instance Subsystem*):

- `OnCaregiverCalled` – wezwanie opiekuna (do panelu opiekuna),
- `OnSessionEnded` – koniec sesji z powodem (`glos`, `przycisk`, `przerwa`),
- `OnMicrophoneChanged`, `OnVolumeChanged` – dla czatu głosowego w poczekalni,
- `OnVoiceCommand` – każda rozpoznana komenda.

W `MCInterfaceComponent`: `SetLoungeInfo(rozmówca, temat)` – dane z modułu AI, `ShowScreen`, `StartTrip`, `StartExercise`, `ShowToast`.

Dziennik każdej sesji (czas, ekrany, wezwania, wyniki ćwiczeń, liczba komend głosowych i z joysticka) zapisuje się w `Saved/MechaCare/Sesje/` jako JSON – przyda się do metryk z planu weryfikacji.

## Co jest makietą

- Poczekalnia nie łączy jeszcze dwóch gogli – rozmówca i temat są z pliku (albo z `SetLoungeInfo`), a w miejscu awatara jest pole zastępcze.
- Muzeum pokazuje obrazy jako płaskie tablice; obrazy dodaje się ścieżką tekstury w `eksponaty[].tekstura` (np. `/Game/Muzeum/T_Obraz1`). Teksty opisów są przykładowe.
- Wezwanie opiekuna trafia na razie do logu i do zdarzenia `OnCaregiverCalled`.
