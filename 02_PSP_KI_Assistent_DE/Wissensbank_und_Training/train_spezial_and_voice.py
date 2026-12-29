import asyncio, json, os, re, struct, subprocess

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V2_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v2_de.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

MORE_SPEZIAL_QA = [
    ("Wie funktioniert Port Royal auf der PSP-1001?", "Port Royal berechnet in einer gotischen Kathedrale spiegelnde Marmorboden-Reflexionen, volumetrische Lichtstrahlen durch Buntglasfenster sowie ein rotierendes Chrom-Gyroskop in Echtzeit."),
    ("Was zeigt der Time Spy Benchmark auf der PSP?", "Time Spy fuehrt durch ein futuristisches Technik-Museum mit einem schwebenden Hologramm-Raumkreuzer, einem Kampf-Mech, einer Doppelhelix und einem vierdimensionalen Zeittunnel."),
    ("Was passiert im Fire Strike Grafiktest?", "In Fire Strike kaempfen ein gluehender Vulkan-Koloss und eine eisblaue Assassine auf einer Basalt-Steinbruecke ueber brodelnder Lava mit Funkenflug und Bodenspiegelung."),
    ("Wie speichert man in 3DMark ein Bildschirmfoto?", "Waehrend eines Benchmarks oder im Ergebnisbildschirm drueckt man die Select-Taste, um ein unkomprimiertes Bitmap-Bild im Ordner PICTURE abzuspeichern."),
    ("Wozu dient der Endurance Stresstest im Hauptmenue?", "Der Stresstest wiederholt den gewaehlten Benchmark zwanzig Mal hintereinander, ueberwacht die Bildraten-Stabilitaet in Prozent und misst die Akkutemperatur vor und nach dem Lauf."),
    ("Was macht der 3D Modell Inspektor im 3DMark Menue?", "Mit der Viereck-Taste oeffnet man den dreidimensionalen Modell-Betrachter, in dem alle fuenf High-Poly-Modelle frei gedreht und herangezoomt werden koennen."),
    ("Welche Gemeinden liegen rund um Haiming in Oberbayern?", "Rund um Haiming liegen Burghausen an der Salzach, Marktl am Inn, Neuoetting, Altoetting sowie auf der oesterreichischen Innseite Ueberackern und Braunau."),
    ("Wo muendet die Salzach in den Inn?", "Die Salzach muendet direkt bei Haiming im Landkreis Altoetting in den Inn und bildet dort ein weites Flussdelta mit Kiesbaenken und Auwaeldern."),
    ("Wie lang ist der Inn insgesamt von der Quelle bis zur Muendung?", "Der Inn entspringt im Schweizer Engadin, fliesst durch Tirol und Oberbayern und muendet nach rund fuenfhundertsiebzehn Kilometern in Passau in die Donau."),
    ("Warum hat der Inn oft eine tuerkisgruene Farbe?", "Das Schmelzwasser der Alpengletscher fuehrt feinstes Gesteinsmehl mit sich, das das Sonnenlicht bricht und dem Inn seine typische gruenliche Farbe verleiht."),
    ("Wie schaltet man bei der PSP WLAN ein und aus?", "An der linken Gehaeusekante der PSP-1000 befindet sich ein mechanischer Schiebeschalter, mit dem das WLAN-Modul jederzeit stromsparend ausgeschaltet werden kann."),
    ("Wie kalibriert man den Analog Stick der PSP-1000?", "Man oeffnet das PSP Hardware Lab oder dreht den Analog-Stick im Kreis bis zum Anschlag, damit der Nullpunkt und die Maximalausschlaege sauber eingemessen werden."),
    ("Was bedeutet VSH auf der Sony PSP?", "VSH steht fuer Visual Shell und bezeichnet das Hauptmenue der PSP mit den Kategorien Einstellungen, Foto, Musik, Video, Spiel und Netzwerk."),
    ("Was bewirkt ein hoher Takt von 333 Megahertz bei der PSP?", "Bei dreihundertdreiunddreissig Megahertz arbeiten Hauptprozessor und Systembus mit voller Geschwindigkeit, was komplexe 3D-Spiele und Benchmarks deutlich fluessiger macht."),
    ("Was ist ein Spannungsteiler mit zwei Widerstaenden?", "Ein Spannungsteiler besteht aus zwei in Reihe geschalteten Widerstaenden und teilt eine Eingangsspannung im Verhaeltnis der Widerstandswerte auf eine kleinere Messspannung herunter."),
    ("Wie schuetzt man eine Schaltung vor Verpolung?", "Eine einfache Siliziumdiode oder ein passender MOSFET in der Zuleitung sperrt den Stromfluss sofort, falls Plus und Minus versehentlich vertauscht werden."),
    ("Was ist der Unterschied zwischen Analogsignal und Digitalsignal?", "Ein Analogsignal kann jeden beliebigen Zwischenwert stufenlos annehmen, waehrend ein Digitalsignal Informationen in festen Stufen aus Nullen und Einsen darstellt."),
    ("Warum verwendet man koaxiale Antennenkabel wie RG58?", "Ein Koaxialkabel schirmt das empfindliche Hochfrequenzsignal durch ein aeusseres Drahtgeflecht vor elektromagnetischen Stoerungen aus der Umgebung ab."),
    ("Was bedeutet Stehwellenverhaeltnis SWR bei einer Antenne?", "Das Stehwellenverhaeltnis gibt an, wie gut eine Antenne an das Kabel angepasst ist. Ein Wert nahe eins zu eins bedeutet, dass fast die gesamte Sendeleistung abgestrahlt wird."),
    ("Wie berechnet man die Frequenz aus der Periodendauer?", "Die Frequenz in Hertz ist der Kehrwert der Periodendauer in Sekunden, also eins geteilt durch die Zeit einer vollen Schwingung."),
    ("Was ist der Unterschied zwischen Masse und Gewichtskraft?", "Die Masse eines Koerpers in Kilogramm bleibt ueberall im Universum gleich, waehrend die Gewichtskraft in Newton von der jeweiligen Schwerkraft abhaengt."),
    ("Warum schwimmt ein schweres Stahlschiff auf dem Wasser?", "Durch seinen hohlen Rumpf verdraengt das Schiff so viel Wasser, dass der Auftrieb genauso gross ist wie das gesamte Gewicht des Schiffes."),
    ("Was passiert beim Fotosynthese Prozess in Pflanzen?", "Gruene Pflanzen wandeln mithilfe von Sonnenlicht aus Kohlendioxid und Wasser energiereichen Traubenzucker und lebenswichtigen Sauerstoff um."),
    ("Wie viele Planeten hat unser Sonnensystem?", "Unser Sonnensystem besitzt acht Planeten: Merkur, Venus, Erde, Mars, Jupiter, Saturn, Uranus und Neptun."),
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
existing, seen_q = [], set()
if os.path.exists(V2_JSONL):
    for line in open(V2_JSONL, encoding="utf-8"):
        obj = json.loads(line)
        existing.append(obj)
        seen_q.add(obj["messages"][1]["content"].strip().lower())

for q, a in MORE_SPEZIAL_QA:
    if q.lower() not in seen_q:
        existing.append({"messages": [{"role": "system", "content": SYS}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]})
        seen_q.add(q.lower())

with open(V2_JSONL, "w", encoding="utf-8") as f:
    for item in existing:
        f.write(json.dumps(item, ensure_ascii=False) + "\n")

def make_keys(q, a):
    raw = norm_de(f"{q} {q} {a[:70]}")
    out = []
    for w in re.findall(r"[a-z0-9]+", raw):
        if len(w) >= 3 and w not in STOPWORDS:
            w = SYNONYMS.get(w, w)
            if w not in out: out.append(w)
    return " ".join(out)[:63]

merged, seen_k = [], set()
for fn in ["psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
    fp = os.path.join(TRAIN_DIR, fn)
    if not os.path.exists(fp): continue
    for line in open(fp, encoding="utf-8"):
        obj = json.loads(line)
        msgs = obj.get("messages", [])
        if len(msgs) < 3: continue
        q, a = msgs[1].get("content", ""), msgs[2].get("content", "")
        if any(bad in a for bad in ["Marieke", "Max weiß", "Leo, das ist", "einsperren"]): continue
        k = make_keys(q, a)
        if k and k not in seen_k and len(merged) < 2380:
            seen_k.add(k)
            merged.append((k, a))

for out_p in [os.path.join(APP_DIR, "wissen.bin"), os.path.join(KI_DIR, "wissen.bin"), os.path.join(GAME_DIR, "wissen.bin")]:
    os.makedirs(os.path.dirname(out_p), exist_ok=True)
    off = 8 + len(merged) * 72
    with open(out_p, "wb") as f:
        f.write(struct.pack("<4sI", b"WDB1", len(merged)))
        enc = []
        for k, a in merged:
            tb = a.encode("utf-8")
            enc.append(tb)
            f.write(struct.pack("<64sII", k.encode("ascii")[:63].ljust(64, b"\x00"), off, len(tb)))
            off += len(tb)
        for tb in enc: f.write(tb)
print(f"Wissensbank aktualisiert: {len(merged)} Eintraege in wissen.bin!")

words_needed = {tok for item in existing for tok in re.findall(r"[a-z]+", norm_de(item["messages"][2]["content"])) if 2 <= len(tok) <= 22}

def load_edg1(path):
    clips = {}
    if not os.path.exists(path): return clips
    with open(path, "rb") as f:
        hdr = f.read(8)
        if len(hdr) < 8 or hdr[:4] != b"EDG1": return clips
        cnt = struct.unpack("<I", hdr[4:8])[0]
        ents = [struct.unpack("<24sII", f.read(32)) for _ in range(cnt)]
        for wb, off, ln in ents:
            w = wb.split(b"\x00", 1)[0].decode("ascii", errors="ignore")
            f.seek(off)
            clips[w] = f.read(ln)
    return clips

async def build_voices():
    try:
        import edge_tts
    except ImportError:
        print("Hinweis: python edge-tts nicht installiert, ueberspringe Audio-Delta.")
        return

    sd_game = None
    for drv in ["e", "f", "g", "h", "i", "j"]:
        os.system(f"sudo mkdir -p /mnt/{drv} && sudo mount -t drvfs {drv.upper()}: /mnt/{drv} 2>/dev/null || true")
        for cand in [f"/mnt/{drv}/PSP/GAME/02_PSP_KI_Assistent_DE", f"/mnt/{drv}/PSP/GAME/PSP-KI-Assistent-DE"]:
            if os.path.exists(f"{cand}/voice_edge.bin"):
                sd_game = cand
                break
        if sd_game: break

    for vfile, vname in [("voice_edge.bin", "de-DE-KatjaNeural"), ("voice_edge_m.bin", "de-DE-ConradNeural")]:
        src_p = f"{sd_game}/{vfile}" if (sd_game and os.path.exists(f"{sd_game}/{vfile}")) else f"{GAME_DIR}/{vfile}"
        clips = load_edg1(src_p)
        missing = sorted([w for w in words_needed if w not in clips])
        print(f"[{vname}] Vorhanden: {len(clips)} | Neue Spezial-Woerter: {len(missing)}")
        if missing:
            sem = asyncio.Semaphore(12)
            async def synth(w):
                async with sem:
                    sp = w.replace("ae", "ä").replace("oe", "ö").replace("ue", "ü")
                    try:
                        comm = edge_tts.Communicate(sp, vname, rate="+2%")
                        mp3 = bytearray()
                        async for ch in comm.stream():
                            if ch["type"] == "audio": mp3.extend(ch["data"])
                        if not mp3: return w, None
                        p = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", "pipe:0", "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "22050", "-ac", "1", "pipe:1"],
                                           input=bytes(mp3), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                        pcm = p.stdout
                        smp = struct.unpack(f"<{len(pcm)//2}h", pcm)
                        s_i, e_i = 0, len(smp)
                        while s_i < e_i and abs(smp[s_i]) < 240: s_i += 1
                        while e_i > s_i and abs(smp[e_i - 1]) < 240: e_i -= 1
                        tr = pcm[max(0, (s_i - 160) * 2) : min(len(pcm), (e_i + 160) * 2)]
                        return w, tr if len(tr) > 400 else pcm
                    except Exception:
                        return w, None
            for coro in asyncio.as_completed([synth(w) for w in missing]):
                w, pcm = await coro
                if pcm: clips[w] = pcm

        sw = sorted(clips.keys())
        off = 8 + len(sw) * 32
        out_target = f"{GAME_DIR}/{vfile}"
        with open(out_target, "wb") as f:
            f.write(struct.pack("<4sI", b"EDG1", len(sw)))
            for w in sw:
                f.write(struct.pack("<24sII", w.encode("ascii")[:23].ljust(24, b"\x00"), off, len(clips[w])))
                off += len(clips[w])
            for w in sw: f.write(clips[w])
        if sd_game:
            with open(f"{sd_game}/{vfile}", "wb") as f2, open(out_target, "rb") as f1:
                f2.write(f1.read())
        print(f"Gespeichert: {vfile} ({len(sw)} Wortschnipsel)")

    if sd_game:
        drive_mnt = "/".join(sd_game.split("/")[:3])
        os.system(f"sync && sudo umount {drive_mnt}")

asyncio.run(build_voices())
