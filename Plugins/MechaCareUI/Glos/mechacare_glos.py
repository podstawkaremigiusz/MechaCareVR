#!/usr/bin/env python3
"""
MechaCare 12.1 - usługa rozpoznawania komend głosowych (język polski).

Słucha mikrofonu (Vosk, działa offline), rozpoznaje tylko frazy z komendy_pl.json
i wysyła identyfikator komendy do Unreala przez UDP (127.0.0.1:7777).
Od Unreala odbiera teksty do przeczytania przez lektora (127.0.0.1:7778).

Uruchomienie:
    python mechacare_glos.py --model vosk-model-small-pl-0.22
    python mechacare_glos.py --tekst          # bez mikrofonu: wpisywanie komend z klawiatury
    python mechacare_glos.py --test           # sprawdzenie dopasowania fraz
    python mechacare_glos.py --lista-urzadzen # numery mikrofonów
"""

import argparse
import json
import queue
import re
import socket
import sys
import threading
import time
import unicodedata
from pathlib import Path

KATALOG = Path(__file__).resolve().parent


# ---------------------------------------------------------------------------
# Dopasowanie tekstu do komend
# ---------------------------------------------------------------------------

def normalizuj(tekst: str) -> str:
    """Małe litery, bez polskich znaków i interpunkcji (tak samo jak FMCConfig::Normalize w C++)."""
    tekst = tekst.lower().replace("ł", "l")
    tekst = unicodedata.normalize("NFKD", tekst)
    tekst = "".join(z for z in tekst if not unicodedata.combining(z))
    tekst = re.sub(r"[^a-z0-9]+", " ", tekst)
    return " ".join(tekst.split())


def zawiera_fraze(slowa: list, fraza: list) -> bool:
    n = len(fraza)
    return any(slowa[i:i + n] == fraza for i in range(len(slowa) - n + 1))


class Dopasowanie:
    def __init__(self, konfiguracja: dict):
        self.priorytet = konfiguracja.get("priorytet", ["stop_sesja"])
        self.frazy = []  # (komenda, oryginalna fraza, słowa po normalizacji)
        for komenda, lista in konfiguracja["komendy"].items():
            for fraza in lista:
                slowa = normalizuj(fraza).split()
                if slowa:
                    self.frazy.append((komenda, fraza, slowa))
        self.dodatkowe = konfiguracja.get("slowa_dodatkowe", [])

    def gramatyka(self) -> list:
        """Lista fraz dla Vosk (z polskimi znakami, małymi literami)."""
        frazy = {f.lower() for _, f, _ in self.frazy}
        frazy.update(s.lower() for s in self.dodatkowe)
        return sorted(frazy) + ["[unk]"]

    def dopasuj(self, tekst: str):
        """Zwraca (komenda, fraza) albo (None, None). Wygrywa komenda priorytetowa, potem najdłuższa fraza."""
        slowa = normalizuj(tekst).split()
        if not slowa:
            return None, None
        najlepsza = None
        for komenda, fraza, f_slowa in self.frazy:
            if not zawiera_fraze(slowa, f_slowa):
                continue
            ocena = (
                1 if komenda in self.priorytet else 0,
                1 if f_slowa == slowa else 0,
                len(f_slowa),
                len(fraza),
            )
            if najlepsza is None or ocena > najlepsza[0]:
                najlepsza = (ocena, komenda, fraza)
        if najlepsza is None:
            return None, None
        return najlepsza[1], najlepsza[2]


# ---------------------------------------------------------------------------
# Komunikacja z Unrealem
# ---------------------------------------------------------------------------

class Nadajnik:
    def __init__(self, port: int):
        self.adres = ("127.0.0.1", port)
        self.gniazdo = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    def wyslij(self, wiadomosc: dict):
        dane = json.dumps(wiadomosc, ensure_ascii=False).encode("utf-8")
        try:
            self.gniazdo.sendto(dane, self.adres)
        except OSError as blad:
            print(f"[!] Nie udało się wysłać do Unreala: {blad}")


class Stan:
    def __init__(self):
        self.mowi = threading.Event()        # lektor mówi -> ignorujemy mikrofon, żeby nie słuchać samego siebie
        self.wstrzymany = threading.Event()  # przycisk GŁOS / V w grze wstrzymuje słuchanie
        self.tryb = "slucham"
        self.do_lektora = queue.Queue()


def puls(nadajnik: Nadajnik, stan: Stan):
    """Co 2 s informuje Unreala, że usługa działa (napis GŁOS: SŁUCHAM)."""
    while True:
        if stan.wstrzymany.is_set():
            biezacy = "wstrzymany"
        elif stan.mowi.is_set():
            biezacy = "mowie"
        else:
            biezacy = stan.tryb
        nadajnik.wyslij({"typ": "status", "stan": biezacy})
        time.sleep(2.0)


def obsluz_tekst(tekst: str, pewnosc: float, prog: float, dop: Dopasowanie, nadajnik: Nadajnik):
    tekst = tekst.replace("[unk]", " ").strip()
    tekst = " ".join(tekst.split())
    if not tekst:
        return
    komenda, fraza = dop.dopasuj(tekst)
    if komenda and pewnosc >= prog:
        print(f"  -> {komenda:16s} „{tekst}”  (pewność {pewnosc:.2f})")
        nadajnik.wyslij({"typ": "komenda", "komenda": komenda, "tekst": tekst, "pewnosc": round(pewnosc, 2)})
    elif komenda:
        print(f"  ?  niepewne „{tekst}” ({pewnosc:.2f} < {prog})")
        nadajnik.wyslij({"typ": "nieznane", "tekst": tekst, "pewnosc": round(pewnosc, 2)})
    else:
        # Nie komenda, ale może odpowiedź w ćwiczeniu - Unreal sprawdzi sam.
        print(f"  .  tekst „{tekst}”")
        nadajnik.wyslij({"typ": "tekst", "tekst": tekst, "pewnosc": round(pewnosc, 2)})


# ---------------------------------------------------------------------------
# Lektor (opcjonalnie, pyttsx3 + polski głos systemu)
# ---------------------------------------------------------------------------

def odbiornik(port: int, stan: Stan, nadajnik: Nadajnik):
    """Wiadomości z Unreala: teksty dla lektora oraz wstrzymanie/wznowienie słuchania."""
    gniazdo = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        gniazdo.bind(("127.0.0.1", port))
    except OSError:
        print(f"[!] Port {port} jest zajęty - czy usługa głosowa nie działa już w innym oknie?")
        nadajnik.wyslij({"typ": "blad", "tekst": "usługa głosowa działa już w innym oknie"})
        return
    while True:
        dane, _ = gniazdo.recvfrom(65536)
        try:
            wiadomosc = json.loads(dane.decode("utf-8"))
        except ValueError:
            continue
        typ = wiadomosc.get("typ")
        if typ == "powiedz":
            tekst = wiadomosc.get("tekst", "").strip()
            if tekst:
                stan.do_lektora.put(tekst)
        elif typ == "sluchaj":
            if wiadomosc.get("wartosc", True):
                stan.wstrzymany.clear()
                print("[i] Słuchanie wznowione")
            else:
                stan.wstrzymany.set()
                print("[i] Słuchanie wstrzymane")


def znajdz_model_lektora(sciezka: str):
    """Model Piper (.onnx) podany w --lektor albo pierwszy z katalogu lektor/ obok skryptu."""
    if sciezka:
        p = Path(sciezka)
        if not p.is_absolute():
            p = KATALOG / p
        return p if p.exists() else None
    modele = sorted((KATALOG / "lektor").glob("*.onnx"))
    # Najpierw głos żeński "gosia" (spokojny, dla seniorów), potem dowolny inny.
    modele.sort(key=lambda m: 0 if "gosia" in m.name else 1)
    return modele[0] if modele else None


def lektor_piper(stan: Stan, model_path: Path, tempo_mnoznik: float) -> bool:
    """Naturalny głos neuronowy (Piper, offline). Zwraca False, gdy nie da się go uruchomić."""
    try:
        import sounddevice as sd
        from piper import PiperVoice
    except Exception as blad:
        print(f"[i] Lektor neuronowy niedostępny ({blad}) - używam głosu systemowego.")
        return False
    try:
        glos = PiperVoice.load(str(model_path))
        czestotliwosc = int(glos.config.sample_rate)
    except Exception as blad:
        print(f"[i] Nie udało się wczytać głosu {model_path.name}: {blad}")
        return False

    # Wolniejsze tempo dla seniorów (length_scale > 1 = wolniej). Dwie wersje API piper-tts.
    try:
        from piper import SynthesisConfig
        ustawienia = SynthesisConfig(length_scale=tempo_mnoznik)
    except Exception:
        ustawienia = None

    def fragmenty(tekst):
        if hasattr(glos, "synthesize_stream_raw"):          # piper-tts 1.2
            yield from glos.synthesize_stream_raw(tekst, length_scale=tempo_mnoznik)
        elif ustawienia is not None:                         # piper-tts 1.3+
            for kawalek in glos.synthesize(tekst, syn_config=ustawienia):
                yield kawalek.audio_int16_bytes
        else:
            for kawalek in glos.synthesize(tekst):
                yield kawalek.audio_int16_bytes

    def petla():
        print(f"[i] Lektor: {model_path.stem} (głos neuronowy)")
        while True:
            tekst = stan.do_lektora.get()
            while not stan.do_lektora.empty():
                tekst = stan.do_lektora.get()
            stan.mowi.set()
            try:
                with sd.RawOutputStream(samplerate=czestotliwosc, channels=1, dtype="int16") as wyjscie:
                    for dane in fragmenty(tekst):
                        wyjscie.write(dane)
                        if not stan.do_lektora.empty():
                            break  # nowy komunikat ważniejszy niż dokończenie starego
            except Exception as blad:
                print(f"[!] Lektor: {blad}")
            finally:
                time.sleep(0.3)
                stan.mowi.clear()

    threading.Thread(target=petla, daemon=True).start()
    return True


def lektor(stan: Stan, glos_nazwa: str, tempo: int, model_lektora: str = "", tempo_mnoznik: float = 1.15):
    model = znajdz_model_lektora(model_lektora)
    if model is not None and lektor_piper(stan, model, tempo_mnoznik):
        return
    try:
        import pyttsx3
    except ImportError:
        print("[i] Brak pyttsx3 - lektor wyłączony (pip install pyttsx3).")
        return

    try:
        silnik = pyttsx3.init()
    except Exception as blad:  # brak sterownika mowy w systemie
        print(f"[i] Lektor niedostępny: {blad}")
        return

    # Kolejność: głos podany w --glos, Paulina (polski głos Windows), dowolny polski.
    glosy = silnik.getProperty("voices")
    for glos in glosy:
        print(f"    głos w systemie: {glos.name}")
    def opis(g):
        return f"{g.id} {g.name} {getattr(g, 'languages', '')}".lower()
    wybrany = None
    if glos_nazwa:
        wybrany = next((g for g in glosy if glos_nazwa.lower() in opis(g)), None)
    if wybrany is None:
        wybrany = next((g for g in glosy if "paulina" in opis(g)), None)
    if wybrany is None:
        wybrany = next((g for g in glosy if any(k in opis(g) for k in ("polish", "pl-pl", "pl_pl", "zosia", "adam", "0415"))), None)
    if wybrany is None:
        print("[i] Nie znaleziono polskiego głosu w systemie - lektor wyłączony. Napisy nadal działają.")
        print("    Dodaj głos: Ustawienia Windows > Czas i język > Mowa > Dodaj głosy > Polski.")
        return
    silnik.setProperty("voice", wybrany.id)
    silnik.setProperty("rate", tempo)  # spokojne tempo dla seniorów
    print(f"[i] Lektor: {wybrany.name}")

    while True:
        tekst = stan.do_lektora.get()
        # Czytamy tylko najnowszy komunikat, żeby lektor nie zostawał w tyle za ekranem.
        while not stan.do_lektora.empty():
            tekst = stan.do_lektora.get()
        stan.mowi.set()
        try:
            silnik.say(tekst)
            silnik.runAndWait()
        finally:
            time.sleep(0.3)
            stan.mowi.clear()


# ---------------------------------------------------------------------------
# Tryby pracy
# ---------------------------------------------------------------------------

def tryb_mikrofonu(args, dop: Dopasowanie, nadajnik: Nadajnik, stan: Stan):
    try:
        import sounddevice as sd
        from vosk import KaldiRecognizer, Model, SetLogLevel
    except ImportError:
        nadajnik.wyslij({"typ": "blad", "tekst": "brak bibliotek – uruchom 0_Przygotuj_glos.bat"})
        sys.exit("Brak bibliotek. Uruchom 0_Przygotuj_glos.bat (albo: pip install -r requirements.txt)")

    sciezka = Path(args.model)
    if not sciezka.is_absolute():
        sciezka = (KATALOG / sciezka) if (KATALOG / sciezka).exists() else sciezka
    if not sciezka.exists():
        nadajnik.wyslij({"typ": "blad", "tekst": "brak modelu mowy – uruchom 0_Przygotuj_glos.bat"})
        sys.exit(f"Nie znaleziono modelu Vosk: {sciezka}\n"
                 "Pobierz vosk-model-small-pl-0.22 z https://alphacephei.com/vosk/models i rozpakuj obok skryptu.")

    SetLogLevel(-1)
    model = Model(str(sciezka))
    czestotliwosc = args.czestotliwosc or int(sd.query_devices(args.urzadzenie, "input")["default_samplerate"])
    gramatyka = dop.gramatyka()
    rozpoznawanie = KaldiRecognizer(model, czestotliwosc, json.dumps(gramatyka, ensure_ascii=False))
    rozpoznawanie.SetWords(True)

    kolejka = queue.Queue()

    def odbior(dane, ramki, czas, status):
        kolejka.put(bytes(dane))

    print(f"[i] Słucham ({len(gramatyka) - 1} fraz, {czestotliwosc} Hz). Ctrl+C kończy.")
    try:
        strumien = sd.RawInputStream(samplerate=czestotliwosc, blocksize=4000, device=args.urzadzenie,
                                     dtype="int16", channels=1, callback=odbior)
    except Exception as blad:
        nadajnik.wyslij({"typ": "blad", "tekst": "nie można otworzyć mikrofonu"})
        sys.exit(f"Nie można otworzyć mikrofonu: {blad}")
    with strumien:
        while True:
            dane = kolejka.get()
            if stan.mowi.is_set() or stan.wstrzymany.is_set():
                rozpoznawanie.Reset()
                continue
            if rozpoznawanie.AcceptWaveform(dane):
                wynik = json.loads(rozpoznawanie.Result())
                slowa = [s for s in wynik.get("result", []) if s.get("word") != "[unk]"]
                pewnosc = sum(s.get("conf", 0.0) for s in slowa) / len(slowa) if slowa else 0.0
                obsluz_tekst(wynik.get("text", ""), pewnosc, args.prog, dop, nadajnik)


def tryb_tekstowy(args, dop: Dopasowanie, nadajnik: Nadajnik, stan: Stan):
    print("[i] Tryb tekstowy: wpisz komendę (np. „wybierz las”, „idź naprzód”, „stop sesja”). Pusta linia lub Ctrl+C kończy.")
    while True:
        try:
            linia = input("> ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if not linia:
            break
        if stan.wstrzymany.is_set():
            print("  (słuchanie wstrzymane w grze - naciśnij V, żeby wznowić)")
            continue
        obsluz_tekst(linia, 1.0, 0.0, dop, nadajnik)


def test_dopasowania(dop: Dopasowanie):
    przyklady = [
        ("wybierz las", "las"), ("idź naprzód", "idz"), ("stop", "stop"), ("stop sesja", "stop_sesja"),
        ("skręć w lewo", "skrec_w_lewo"), ("w lewo", "w_lewo"), ("cofnij się", "cofnij_sie"),
        ("cofnij", "wroc"), ("wezwij opiekuna", "pomoc"), ("tak chętnie", "ok"), ("nie teraz", "nie"),
        ("Zakończ rozmowę!", "zakoncz_rozmowe"), ("czytaj opis", "czytaj_opis"), ("następny", "nastepny"),
        ("trzy", "liczba_3"), ("druga", "opcja_2"), ("idziemy dalej", "dalej"), ("muzeum", "muzeum"),
        ("pomocy stop sesja", "stop_sesja"), ("sosnę", None), ("GŁOŚNIEJ", "glosniej"),
    ]
    bledy = 0
    for tekst, oczekiwana in przyklady:
        komenda, _ = dop.dopasuj(tekst)
        ok = komenda == oczekiwana
        bledy += 0 if ok else 1
        print(f"{'OK ' if ok else 'BŁĄD'} {tekst!r:24} -> {komenda} (oczekiwano {oczekiwana})")
    print(f"\nFraz w gramatyce: {len(dop.gramatyka()) - 1}, błędów: {bledy}")
    return bledy


def main():
    parser = argparse.ArgumentParser(description="MechaCare - komendy głosowe po polsku dla Unreal Engine")
    parser.add_argument("--model", default="vosk-model-small-pl-0.22", help="katalog z modelem Vosk")
    parser.add_argument("--komendy", default=str(KATALOG / "komendy_pl.json"), help="plik z komendami")
    parser.add_argument("--port", type=int, default=7777, help="port UDP Unreala (komendy)")
    parser.add_argument("--port-lektora", type=int, default=7778, help="port UDP lektora (teksty z Unreala)")
    parser.add_argument("--urzadzenie", type=int, default=None, help="numer mikrofonu (zob. --lista-urzadzen)")
    parser.add_argument("--czestotliwosc", type=int, default=None, help="częstotliwość próbkowania mikrofonu")
    parser.add_argument("--prog", type=float, default=0.5, help="minimalna pewność rozpoznania 0-1")
    parser.add_argument("--tempo", type=int, default=150, help="tempo lektora (słowa na minutę)")
    parser.add_argument("--glos", default="", help="fragment nazwy głosu lektora, np. Paulina")
    parser.add_argument("--lektor", default="", help="model głosu Piper (.onnx); domyślnie pierwszy z katalogu lektor/")
    parser.add_argument("--wolniej", type=float, default=1.15, help="tempo głosu neuronowego (1 = normalne, więcej = wolniej)")
    parser.add_argument("--bez-lektora", action="store_true", help="nie czytaj komunikatów na głos")
    parser.add_argument("--tekst", action="store_true", help="wpisywanie komend z klawiatury zamiast mikrofonu")
    parser.add_argument("--test", action="store_true", help="test dopasowania fraz i wyjście")
    parser.add_argument("--lista-urzadzen", action="store_true", help="pokaż mikrofony i wyjdź")
    args = parser.parse_args()

    if args.lista_urzadzen:
        import sounddevice as sd
        print(sd.query_devices())
        return

    with open(args.komendy, encoding="utf-8") as plik:
        dop = Dopasowanie(json.load(plik))

    if args.test:
        sys.exit(1 if test_dopasowania(dop) else 0)

    nadajnik = Nadajnik(args.port)
    stan = Stan()
    if args.tekst:
        stan.tryb = "tekstowy"
    threading.Thread(target=puls, args=(nadajnik, stan), daemon=True).start()
    threading.Thread(target=odbiornik, args=(args.port_lektora, stan, nadajnik), daemon=True).start()
    if not args.bez_lektora:
        threading.Thread(target=lektor, args=(stan, args.glos, args.tempo, args.lektor, args.wolniej), daemon=True).start()

    print(f"[i] Komendy -> Unreal 127.0.0.1:{args.port}")
    try:
        if args.tekst:
            tryb_tekstowy(args, dop, nadajnik, stan)
        else:
            tryb_mikrofonu(args, dop, nadajnik, stan)
    except KeyboardInterrupt:
        pass
    print("[i] Koniec.")


if __name__ == "__main__":
    main()
