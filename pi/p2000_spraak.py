# ============================================================
# Rpi P2000 home - Spraak, versie 1.0
#
# Los programma. Leest elke melding op P2000/spraak voor. De ontvanger op de Pi
# zet daar alleen de uitruk, het huisalarm en het proefalarm op, dus hier zit geen filter. Maakt van de tekst geluid met Piper en
# stuurt dat in stukjes naar esp/cmd/spreker/audio. Hetzelfde geluid gaat ook als bijlage naar ntfy, als
# tweede weg. De ESP32-C3 met versterker speelt af wat het eerst binnen is.
#
# Het regionale proefalarm (type "proef" op P2000/melding) leest hij ook voor, altijd
# met dezelfde zin. De ESP speelt dan 4 piepjes in plaats van het kazerne-alarm.
#
# Ontvanger, Telegram en de lichtkranten blijven zoals ze zijn.
# Instellingen staan in config.py (zie config_voorbeeld.py).
# ============================================================

import fcntl
import json
import logging
import logging.handlers
import os
import queue
import re
import signal
import struct
import sys
import threading
import time
import urllib.error
import urllib.request
import zlib
from datetime import datetime

import numpy as np
import paho.mqtt.client as mqtt

try:                                             # nieuwe naam van het pakket
    from piper_tts import PiperVoice, SynthesisConfig
except ImportError:                              # oudere versie
    from piper import PiperVoice, SynthesisConfig

try:
    import config
except ImportError:
    sys.exit("[SPRAAK FOUT] config.py ontbreekt. Maak hem met:\n"
             "  cp config_voorbeeld.py config.py")

VERSIE = "1.0"
MAP = os.path.dirname(os.path.abspath(__file__))


def instelling(naam, standaard):
    return getattr(config, naam, standaard)


MQTT_HOST = instelling("MQTT_HOST", "localhost")
MQTT_PORT = instelling("MQTT_PORT", 1883)
MQTT_SPRAAK = instelling("MQTT_SPRAAK", "P2000/spraak")
MQTT_MELDING = instelling("MQTT_MELDING", "P2000/melding")
MQTT_AUDIO = instelling("MQTT_AUDIO", "esp/cmd/spreker/audio")
MQTT_CMD = instelling("MQTT_CMD", "esp/cmd/spreker")
NTFY_URL = instelling("NTFY_URL", "").strip()
STEM = os.path.join(MAP, instelling("STEM", "nl_NL-pim-medium.onnx"))
TEMPO = float(instelling("TEMPO", 0.85))
PRIO_ZEGGEN = instelling("PRIO_ZEGGEN", True)
VOERTUIGEN_ZEGGEN = instelling("VOERTUIGEN_ZEGGEN", True)
MAX_OUD = instelling("MAX_OUD_SECONDEN", 120)

STUK = 2048                  # bytes geluid per MQTT-bericht, gelijk aan de ESP
MAX_SECONDEN = 17            # langer past niet in het geheugen van de ESP
# kenmerk, id, tijd, stuknr, aantal, samplerate, soort, totaal bytes, crc32
# soort: 0 = melding (kazerne-alarm vooraf), 1 = regionaal proefalarm (4 piepjes)
KOP = struct.Struct("<4sIIHHHHII")

PROEF_ZIN = "regionaal Proefalarm Brandweer Midden en West-Brabant"
PROEF_VENSTER = 60           # seconden: hetzelfde proefalarm via het andere kanaal overslaan

log = logging.getLogger("spraak")
log.setLevel(logging.INFO)
_vorm = logging.Formatter("%(asctime)s %(levelname)s %(message)s", "%d-%m-%Y %H:%M:%S")
_scherm = logging.StreamHandler(sys.stdout)
_scherm.setFormatter(_vorm)
log.addHandler(_scherm)
try:
    _bestand = logging.handlers.RotatingFileHandler(
        os.path.join(MAP, "spraak_log.txt"), maxBytes=500_000, backupCount=2, encoding="utf-8")
    _bestand.setFormatter(_vorm)
    log.addHandler(_bestand)
except OSError as fout:
    log.warning("logbestand niet te openen: %s", fout)


# ------------------------------------------------------------
# TEKST
# ------------------------------------------------------------

PRIO = {"P1": "Prio één.", "P2": "Prio twee.", "P3": "Prio drie.",
        "A0": "Ambulance, A nul.", "A1": "Ambulance, A één.",
        "A2": "Ambulance, A twee.", "B1": "Ambulance, B één.", "B2": "Ambulance, B twee."}


def nummer_uitspreken(nr):
    """'20-1634' -> '16 34', '20-0105' -> '0 1 0 5'."""
    cijfers = re.sub(r"\D", "", nr)[-4:]
    if len(cijfers) != 4:
        return " ".join(cijfers)
    paren = (cijfers[:2], cijfers[2:])
    return " ".join(" ".join(p) if p[0] == "0" else p for p in paren)


def kern(m):
    """De melding zelf: zonder prio, codes, haakjes en voertuignummers."""
    tekst = str(m.get("spraak") or m.get("tekst") or "")
    tekst = re.sub(r"\([^)]*\)", " ", tekst)               # tekst tussen haakjes
    tekst = re.sub(r"^\s*((P|Prio) ?\d|Prio|[AB] ?\d)\b[\s:.,]*", "", tekst, flags=re.I)  # zeggen we zelf
    tekst = re.sub(r"\bBZB-\S*", " ", tekst)
    tekst = re.sub(r"\.T S \d\d \d\d", " ", tekst)         # voertuig in spraakvorm
    tekst = re.sub(r"\b\d{5,6}\b", " ", tekst)             # voertuig- en ritnummers
    tekst = re.sub(r"\bNB\b", " ", tekst)
    tekst = re.sub(r"\s+\d{4}\s*$", "", tekst)             # postcodecijfers achteraan
    return re.sub(r"\s+", " ", tekst).strip(" .,")


def lees_tekst(tekst):
    """Gewone tekst op P2000/spraak -> zelfde vorm als het JSON-bericht."""
    tekst = " ".join(tekst.split())
    m = {"tekst": tekst, "spraak": tekst}
    prio = re.match(r"(?:(?:P|Prio) ?(\d)|([AB]) ?(\d))\b", tekst, re.I)
    if prio:
        m["prio_tekst"] = "P " + prio[1] if prio[1] else prio[2].upper() + prio[3]
    nummers = re.findall(r"\b\d{6}\b", tekst.replace(".T S 16 34", " 201634 "))
    m["voertuigen"] = [{"nr": n} for n in dict.fromkeys(nummers)]
    if "." not in tekst:                         # onuitgewerkte tekst: pauze na het soort brand
        m["spraak"] = re.sub(r"\b(?:BR|Brand) (\w+)", r"Brand \1.", tekst, count=1)
    return m


def maak_zin(m):
    """Maakt van het bericht een zin die goed klinkt."""
    tekst = kern(m)
    if not tekst:
        return ""

    delen = []
    prio = PRIO.get(str(m.get("prio_tekst") or "").replace(" ", ""))
    if PRIO_ZEGGEN and prio:
        delen.append(prio)
    delen.append(tekst[:300] + ".")
    nummers = [nummer_uitspreken(str(v.get("nr", ""))) for v in m.get("voertuigen") or []]
    nummers = [n for n in nummers if n][:5]
    if VOERTUIGEN_ZEGGEN and nummers:
        delen.append(("Voertuig " if len(nummers) == 1 else "Voertuigen ")
                     + ", ".join(nummers) + ".")
    return " ".join(delen)


def is_proef(m):
    """Regionaal proefalarm? Aan het type, of aan het woord in de tekst."""
    types = m.get("types")
    if isinstance(types, list) and "proef" in types:
        return True
    return bool(re.search(r"proef\s?alarm", f"{m.get('spraak') or ''} {m.get('tekst') or ''}", re.I))


def proef_melding(m):
    """Altijd dezelfde zin, zonder prio en voertuigen."""
    return {"tekst": m.get("tekst"), "spraak": PROEF_ZIN, "tijd": m.get("tijd"), "proef": True}


def te_oud(m):
    """Meldingen die te laat binnenkomen lezen we niet meer voor."""
    try:
        t = datetime.fromisoformat(m["tijd"])
        return time.time() - t.timestamp() > MAX_OUD
    except (KeyError, TypeError, ValueError):
        return False                             # geen leesbare tijd: gewoon voorlezen


# ------------------------------------------------------------
# GELUID
# ------------------------------------------------------------

def maak_geluid(stem, zin):
    """Zin -> 16-bit samples, met korte pauzes tussen de zinnen."""
    rate = stem.config.sample_rate
    pauze = np.zeros(int(rate * 0.18), dtype=np.float32)
    delen = []
    for stuk in stem.synthesize(zin, SynthesisConfig(length_scale=TEMPO)):
        a = np.asarray(stuk.audio_float_array, dtype=np.float32)
        hoorbaar = np.where(np.abs(a) > 0.01)[0]
        if len(hoorbaar) == 0:
            continue
        delen += [a[max(0, hoorbaar[0] - 400):hoorbaar[-1] + 1200], pauze]
    if not delen:
        raise RuntimeError("Piper gaf geen geluid terug")
    a = np.concatenate(delen)
    if len(a) > MAX_SECONDEN * rate:
        log.warning("geluid is %.1f s, ingekort tot %d s", len(a) / rate, MAX_SECONDEN)
        a = a[:MAX_SECONDEN * rate]
    a = a / max(float(np.abs(a).max()), 0.01) * 0.9        # altijd even hard
    return (a * 32767).astype(np.int16), rate


STAPPEN = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55,
    60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411,
    1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500,
    20350, 22385, 24623, 27086, 29794, 32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def comprimeer(samples):
    """IMA ADPCM: 4 bits per sample, dus 4 keer zo klein. De ESP pakt het weer uit."""
    waarden = samples.tolist()
    if len(waarden) % 2:
        waarden.append(0)
    uit = bytearray(len(waarden) // 2)
    vorige, index = 0, 0
    for i, w in enumerate(waarden):
        stap = STAPPEN[index]
        verschil = w - vorige
        code = 0
        if verschil < 0:
            code, verschil = 8, -verschil
        d = stap >> 3
        if verschil >= stap:
            code |= 4
            verschil -= stap
            d += stap
        if verschil >= stap >> 1:
            code |= 2
            verschil -= stap >> 1
            d += stap >> 1
        if verschil >= stap >> 2:
            code |= 1
            d += stap >> 2
        vorige = max(-32768, vorige - d) if code & 8 else min(32767, vorige + d)
        index = min(88, max(0, index + INDEX[code & 7]))
        uit[i >> 1] |= code << 4 if i & 1 else code
    return bytes(uit)


def verstuur_ntfy(data, nr, tijd, rate, crc, soort):
    """Hetzelfde geluid als 1 bijlage naar ntfy: tweede weg als MQTT hapert."""
    kop = KOP.pack(b"PSA1", nr, tijd, 0, 1, rate, soort, len(data), crc)
    vraag = urllib.request.Request(NTFY_URL, data=kop + data, method="PUT", headers={
        "Filename": "melding.psa", "Message": f"PSA1 {nr}", "Priority": "min",
        "Content-Type": "application/octet-stream"})
    for poging in range(3):
        try:
            with urllib.request.urlopen(vraag, timeout=15) as antwoord:
                antwoord.read()
            log.info("ook via ntfy verstuurd")
            return
        except (OSError, urllib.error.URLError) as fout:
            log.warning("ntfy, poging %d: %s", poging + 1, fout)
            if getattr(fout, "code", 0) == 429:  # daglimiet van ntfy bereikt
                return
            time.sleep(1 + poging)


def verstuur(client, data, rate, soort=0):
    aantal = (len(data) + STUK - 1) // STUK
    nu = time.time()
    nr = int(nu * 1000) & 0xFFFFFFFF
    crc = zlib.crc32(data)
    if NTFY_URL:                                 # tegelijk, zodat de ene weg niet op de andere wacht
        threading.Thread(target=verstuur_ntfy, args=(data, nr, int(nu), rate, crc, soort), daemon=True).start()
    laatste = None
    for i in range(aantal):
        kop = KOP.pack(b"PSA1", nr, int(nu), i, aantal, rate, soort, len(data), crc)
        laatste = client.publish(MQTT_AUDIO, kop + data[i * STUK:(i + 1) * STUK], qos=1)
        if laatste.rc != mqtt.MQTT_ERR_SUCCESS:
            raise RuntimeError("MQTT versturen mislukt: " + mqtt.error_string(laatste.rc))
    laatste.wait_for_publish(timeout=15)
    if not laatste.is_published():
        raise RuntimeError("de broker bevestigt het geluid niet")
    return aantal


# ------------------------------------------------------------
# VERWERKEN, in een eigen thread zodat MQTT blijft lopen
# ------------------------------------------------------------

rij = queue.Queue(maxsize=10)


def werker(client, stem):
    while True:
        m = rij.get()
        try:
            if te_oud(m):
                log.warning("melding is te oud, niet voorgelezen: %s", m.get("tekst"))
                continue
            zin = maak_zin(m)
            if not zin:
                log.warning("geen spraaktekst in melding: %s", m.get("tekst"))
                continue
            t0 = time.monotonic()
            samples, rate = maak_geluid(stem, zin)
            data = comprimeer(samples)
            t1 = time.monotonic()
            aantal = verstuur(client, data, rate, 1 if m.get("proef") else 0)
            log.info("voorgelezen: %s", zin)
            log.info("%.1f s geluid, %d stukjes, maken %.1f s, versturen %.1f s",
                     len(samples) / rate, aantal, t1 - t0, time.monotonic() - t1)
        except Exception:                        # 1 slechte melding mag niets stoppen
            log.exception("melding niet voorgelezen")


def bij_verbinden(client, userdata, flags, code, *args):
    if getattr(code, "is_failure", code != 0):
        log.error("MQTT weigert de verbinding: %s", code)
        return
    client.subscribe([(MQTT_SPRAAK, 1), (MQTT_CMD, 1), (MQTT_MELDING, 1)])
    log.info("MQTT verbonden, luistert op %s", MQTT_SPRAAK)


def bij_verbreken(client, *args):
    log.warning("MQTT-verbinding weg, opnieuw verbinden als dat niet de bedoeling was")


laatste_proef = None                             # wanneer het vorige proefalarm in de rij ging


def proef_in_rij(m, kanaal):
    """Het proefalarm kan op twee kanalen binnenkomen: 1 keer voorlezen."""
    global laatste_proef
    nu = time.monotonic()
    if laatste_proef is not None and nu - laatste_proef < PROEF_VENSTER:
        log.info("proefalarm ook via %s, overgeslagen", kanaal)
        return
    rij.put_nowait(proef_melding(m))
    laatste_proef = nu
    log.info("proefalarm ontvangen via %s: %s", kanaal, m.get("tekst"))


def bij_bericht(client, userdata, msg):
    try:
        if msg.retain:                           # bewaard bericht, dus niet nieuw
            return
        if msg.topic == MQTT_CMD:                # "melding <tekst>": deze tekst voorlezen
            opdracht = msg.payload.decode("utf-8", "ignore").strip()
            if opdracht.lower().startswith("melding "):
                m = {"spraak": opdracht[8:], "tekst": opdracht[8:]}
                rij.put_nowait(proef_melding(m) if is_proef(m) else m)
                log.info("opdracht: %s", opdracht)
            return
        if msg.topic == MQTT_MELDING:            # alleen het proefalarm, de rest komt via P2000/spraak
            m = json.loads(msg.payload)
            if "proef" in (m.get("types") or []):
                proef_in_rij(m, MQTT_MELDING)
            return
        # elke melding op P2000/spraak, gewone tekst of JSON
        tekst = msg.payload.decode("utf-8", "replace").strip()
        m = json.loads(tekst) if tekst.startswith("{") else lees_tekst(tekst)
        if is_proef(m):
            proef_in_rij(m, MQTT_SPRAAK)
            return
        if not kern(m):
            log.warning("leeg bericht op %s", MQTT_SPRAAK)
            return
        rij.put_nowait(m)
        log.info("melding ontvangen: %s", m.get("tekst"))
    except queue.Full:
        log.error("te veel meldingen tegelijk, deze is overgeslagen")
    except Exception:
        log.exception("onleesbaar bericht")


def een_keer():
    """Draait het al? Dan stopt de tweede meteen, anders gooien ze elkaar van de broker."""
    slot = open(os.path.join(MAP, "spraak.lock"), "w")
    try:
        fcntl.flock(slot, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        sys.exit("Spraak draait al. Kijk met: pgrep -af p2000_")
    return slot


def main():
    slot = een_keer()                            # vasthouden zolang het programma draait
    log.info("P2000 spraak %s gestart", VERSIE)
    if not (os.path.isfile(STEM) and os.path.isfile(STEM + ".json")):
        log.error("stem niet gevonden: %s (en .json). Zie stap 1 van de installatie in README.md", STEM)
        sys.exit(1)
    stem = PiperVoice.load(STEM)
    t0 = time.monotonic()
    maak_geluid(stem, "Spraak gestart.")         # opwarmen, dan is de eerste melding sneller
    log.info("stem geladen, proefzin duurde %.1f s", time.monotonic() - t0)

    try:
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="p2000-spraak")
    except AttributeError:                       # paho-mqtt 1.x
        client = mqtt.Client(client_id="p2000-spraak")
    client.on_connect = bij_verbinden
    client.on_disconnect = bij_verbreken
    client.on_message = bij_bericht
    client.reconnect_delay_set(1, 10)

    threading.Thread(target=werker, args=(client, stem), daemon=True).start()

    def stop(*_):
        raise KeyboardInterrupt
    signal.signal(signal.SIGTERM, stop)

    client.connect_async(MQTT_HOST, MQTT_PORT, keepalive=30)
    try:
        client.loop_forever(retry_first_connection=True)
    except KeyboardInterrupt:
        log.info("gestopt")
    client.disconnect()
    slot.close()


if __name__ == "__main__":
    main()
