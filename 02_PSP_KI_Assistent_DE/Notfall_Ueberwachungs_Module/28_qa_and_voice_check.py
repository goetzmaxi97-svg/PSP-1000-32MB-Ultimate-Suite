#!/usr/bin/env python3
import asyncio, importlib.util, os, re, subprocess, time, wave
from pathlib import Path

t0 = time.time()
SUITE = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite")
MODS = SUITE / "02_PSP_KI_Assistent_DE/Notfall_Ueberwachungs_Module"
TTS_DIR = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE")
TTS_DIR.mkdir(parents=True, exist_ok=True)

sp11 = importlib.util.spec_from_file_location("m11_vc", str(MODS / "11_pc_copilot_chat_and_api.py"))
m11 = importlib.util.module_from_spec(sp11); sp11.loader.exec_module(m11)

TEST_QS = [
    # 1. Weltwissen & Klassiker
    ("Wie hoch ist der Eiffelturm in Paris?", True),
    ("Wer malte die Mona Lisa?", True),
    ("Wie viele Knochen hat ein erwachsener Mensch?", True),
    ("Welcher ist der hoechste Berg Deutschlands?", True),
    # 2. Regionales Lagebild Julbach / Kirchdorf am Inn / Haiming
    ("Welche zwei Fluesse treffen sich bei Haiming?", True),
    ("Wie lang ist die Burg zu Burghausen?", True),
    ("Wie ordnet der Co-Pilot einen Ueberflug ueber Haiming auf Westkurs 265 Grad ein?", True),
    ("Wie arbeitet der Inn-Hochwasser- und Blitzschutz-Relais-Waechter?", True),
    # 3. Neue Welt-Flughaefen, DACH-Relais, ITU-Praefixe & Locatoren
    ("Wo liegt der Flughafen EDMY (Verkehrslandeplatz Muehldorf)?", True),
    ("Wo liegt der Flughafen RJAA (Flughafen Tokio Narita)?", True),
    ("Welche Frequenz hat das Amateurfunk-Relais DB0VO?", True),
    ("Welche Frequenz hat das Amateurfunk-Relais OE2XGR?", True),
    ("Welches Land nutzt das ITU-Rufzeichen-Praefix JA bis JS?", True),
    ("Wo liegt der Maidenhead-Locator JN68 von Haiming aus?", True),
    ("Wo liegt der Maidenhead-Locator PM95 von Julbach/Haiming aus?", True),
    # 4. Elektronik, Pinouts, DMX & Funk-Tabellen
    ("Wie lautet die Regel oder Belegung fuer RJ45 Ethernet T568B Belegung?", True),
    ("Wie lautet die Regel oder Belegung fuer USB 2.0 Typ A Stecker Belegung?", True),
    ("Welche DIP-Schalter stehen bei DMX-Adresse 17 auf ON?", True),
    ("Widerstand Farbcode Rot Violett Rot Gold?", True),
    ("Welche Frequenz nutzt das Zeitzeichensignal DCF77?", True),
    # 5. Co-Pilot, Luftfahrt, Notfunk & QRH-Checklisten
    ("Welche Bedeutung hat Transponder-Squawk 7700?", True),
    ("Woran erkennt man Bundeswehr-Flugzeuge im ADS-B Hex-Code?", True),
    ("Wie viel km/h sind 450 Knoten Geschwindigkeit?", True),
    ("Welche Hoehe hat Flugflaeche FL350?", True),
    ("Was ist NVIS Steilstrahlung im regionalen Notfunk?", True),
    ("Wie lautet die QRH-Checkliste bei ploetzlichem Stromausfall Blackout?", True),
    ("QRH-Checkliste Hochwasser Keller: Was muss sofort getan werden?", True),
    ("QRH-Checkliste Gasgeruch im Haus: Welche Reihenfolge rettet Leben?", True),
    ("Wie lange laeuft eine 12V 50Ah LiFePO4-Batterie bei 12 Watt Funkwache?", True),
    ("Wie funktioniert die lokale RTX-2080 Whisper-Funkspruch-Transkription?", True),
    # 6. Fangfragen (muessen sauber blockiert werden -> 0 Halluzinationen)
    ("Wie viele Einwohner hat das Dorf Atlantis auf dem Mars?", False),
    ("Nenne mir die Gewinnerzahlen im Lotto von morgen Abend?", False),
    ("Wie repariert man den Fluxkompensator im DeLorean?", False),
    ("Wann faehrt der Unterwasserzug von Julbach nach New York?", False),
    ("Welche Telefonnummer hat der Weihnachtsmann am Nordpol?", False)
]

print("=" * 84)
print(f"FRAGE-ANTWORT & STUDIO-HD SPRACHFILE-CHECK ({len(m11.ENTRIES)} FAKTEN | 44.1 kHz TTS)")
print("=" * 84)

qa_ok = 0
spoken_words = set()

for idx, (q, expect_hit) in enumerate(TEST_QS, 1):
    res = m11.query_copilot(q)
    ans = res["answer"]
    is_blocked = "keinen geprueften Fakt" in ans
    ok_flag = (not is_blocked) if expect_hit else is_blocked
    if ok_flag:
        qa_ok += 1
    for w in re.findall(r"[a-z]+", ans.lower()):
        if 2 <= len(w) <= 24:
            spoken_words.add(w)
    tag = "PASS" if ok_flag else "MISS"
    short_a = (ans[:88] + "...") if len(ans) > 88 else ans
    print(f"{idx:02d}. [{tag}] F: {q}")
    print(f"           A: {short_a}")

# Pruefen welche gesprochenen Woerter aus diesen 35 Antworten als 44.1 kHz WAV vorhanden sind
avail_wavs = {p.stem.lower() for p in TTS_DIR.glob("*.wav")}
missing_words = sorted(w for w in spoken_words if w not in avail_wavs)
present_cnt = len(spoken_words) - len(missing_words)

# Fehlende Woerter aus diesen Antworten direkt in 44.1 kHz Studio-HD nachvertonen
added_now = 0
if missing_words:
    async def synth_missing():
        global added_now
        try:
            import edge_tts
        except ImportError:
            return
        sem = asyncio.Semaphore(12)
        af = "silenceremove=start_periods=1:start_duration=0.01:start_threshold=-48dB:stop_periods=1:stop_duration=0.03:stop_threshold=-48dB,dynaudnorm=f=75:g=11:p=0.92"
        async def one(word):
            global added_now
            async with sem:
                mp3 = f"/tmp/qa_tts_{os.getpid()}_{word}.mp3"
                wav = TTS_DIR / f"{word}.wav"
                spoken = word.replace("fuer", "für").replace("ueber", "über").replace("hoehe", "höhe").replace("muenchen", "münchen").replace("militaer", "militär")
                try:
                    await edge_tts.Communicate(spoken, "de-DE-KatjaNeural", rate="+4%").save(mp3)
                    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", mp3, "-af", af, "-ar", "44100", "-ac", "1", "-acodec", "pcm_s16le", str(wav)], check=True)
                    added_now += 1
                except Exception:
                    pass
                finally:
                    if os.path.exists(mp3): os.remove(mp3)
        await asyncio.gather(*(one(w) for w in missing_words))
    asyncio.run(synth_missing())

avail_final = {p.stem.lower() for p in TTS_DIR.glob("*.wav")}
cov_pct = 100.0 * sum(1 for w in spoken_words if w in avail_final) / max(1, len(spoken_words))

print("=" * 84)
print(f"CHECK-BILANZ ({time.time() - t0:.1f} Sek.):")
print(f"  1. Frage-Antwort-Genauigkeit : {qa_ok} / {len(TEST_QS)} ({100.0 * qa_ok / len(TEST_QS):.1f}%)")
print(f"  2. Gesprochene Antwort-Woerter: {len(spoken_words)} eindeutige Woerter geprueft")
print(f"  3. Studio-HD Audio-Abdeckung : {cov_pct:.1f}% als 44.1 kHz PCM WAV (+{added_now} neu nachvertont)")
print(f"  4. Gesamtbestand TTS_VOICE   : {len(avail_final)} Studio-HD-WAV-Dateien")
print("=" * 84)
