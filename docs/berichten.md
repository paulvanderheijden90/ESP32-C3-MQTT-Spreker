# Berichten 1.0.2

Alles wat de Pi en de bordjes naar elkaar sturen, met voorbeelden. Dit bestand is gelijk in Rpi-P2000-home en de drie ESP32-projecten.

## Overzicht

| Kanaal | Van | Naar | Inhoud | Blijft staan |
| --- | --- | --- | --- | --- |
| `P2000/melding` | ontvanger | lichtkranten, spraakprogramma, Homey, Telegram | JSON, 1 bericht per melding | nee |
| `P2000/status` | ontvanger | lichtkranten, Telegram | `online`, `gestopt`, `offline` | ja |
| `P2000/status` | ontvanger | lichtkranten, Telegram | gewone tekst: start, stop en storingen | nee |
| `esp/cmd/<naam>` | jij | 1 bordje | opdracht | nee |
| `esp/cmd/spreker` | jij, op de Pi | spraakprogramma | `melding <tekst>` | nee |
| `esp/cmd/spreker/audio` | spraakprogramma | alle sprekers | geluid | nee |
| `esp/status/<naam>` | bordje | jij | `online`, `offline` | ja |
| `esp/status/<naam>` | bordje | jij | logboek en antwoorden | nee |
| `esp/status/<naam>/in1`, `in2` | bordje | jij | `aan`, `uit` | ja |

`<naam>` is `APPARAAT` uit `geheim.h`, bijvoorbeeld `esp_lichtkrant_kazerne`.

De kanaalnamen staan vast in de bordjes en in de koppeling met EMQX. Verander `MQTT_TOPIC`, `MQTT_STATUS`, `MQTT_AUDIO` en `MQTT_CMD` op de Pi dus niet.

> **Stuur zelf nooit een melding naar `P2000/melding`.** Homey en Telegram luisteren mee en behandelen het als een echt alarm. Testen doe je met `test.sh` of met een opdracht aan 1 bordje.

## Meldingen: `P2000/melding`

### Uitruk Steenbergen

```json
{
  "id": "20261224140211482-0001201999",
  "tijd": "2026-12-24T14:02:11+01:00",
  "unix": 1798117331,
  "types": ["brwstb", "homealarm", "stb", "brw"],
  "doe": ["krant", "oled", "voorrang", "relais-15"],
  "titel": "Uitruk Steenbergen",
  "prio": 1,
  "prio_tekst": "P 1",
  "homealarm": "alert1",
  "tekst": "P 1 BZB-01 BR woning Grote Kerkstraat Steenbergen NB 201634 201681",
  "spraak": "Brand woning. Grote Kerkstraat Steenbergen NB .T S 16 34 201681",
  "capcodes": ["0001201999", "0001201972", "0001200768"],
  "voertuigen": [
    {"nr": "20-1634", "post": "Steenbergen", "type": "TS", "functie": "Tankautospuit"},
    {"nr": "20-1681", "post": "Steenbergen", "type": "HA-T", "functie": "Haakarmvoertuig Terreinvaardig (Regionaal Inzetbaar)"}
  ],
  "ruw": "FLEX|1600/2|06.051.A|0001201999|SG|5|ALN|3.0.K|0001201972|0001200768|P 1 BZB-01 BR woning Grote Kerkstraat Steenbergen NB 201634 201681"
}
```

### De andere soorten

Zelfde vorm. Dit zijn de velden die verschillen:

| Soort | `types` | `titel` | `homealarm` | `doe` (standaard) | `tekst`, voorbeeld |
| --- | --- | --- | --- | --- | --- |
| uitruk, prio 2 | `["brwstb", "homealarm", "stb", "brw"]` | `Uitruk Steenbergen` | `"alert2"` | `krant`, `oled`, `voorrang`, `relais-15` | `P 2 BZB-02 HV Zeelandweg-Oost Steenbergen NB 201634` |
| huisalarm | `["homealarm"]` | `Home alarm` | `"alert1"` of `"alert2"` | `krant`, `oled`, `voorrang`, `relais-15` | `P 1 BR woning Markt Halsteren` |
| Steenbergen | `["stb", "amb"]` | `P2000 Steenbergen` | `null` | `krant`, `oled`, `relais-15` | `A1 Molenweg Steenbergen NB Rit 123457` |
| brandweer | `["brw"]` | `Brandweer MWB` | `null` | `krant`, `oled`, `relais-15` | `P 1 BZB-03 OMS brandmelding Markt Bergen op Zoom 200131` |
| ambulance | `["amb"]` | `Ambulance MWB` | `null` | `krant`, `oled`, `relais-15` | `A1 Molenweg Roosendaal 4701 Rit 123456` |
| politie | `["pol"]` | `Politie MWB` | `null` | `krant`, `oled`, `relais-15` | `P 1 Aanrijding letsel A58 Roosendaal` |
| proefalarm | `["proef"]` | `Proefalarm brandweer` | `null` | `krant`, `oled` | `Proefalarm brandweer Midden en West-Brabant` |
| testoproep | `["test"]` | `P2000 testoproep` | `null` | `led-indicatie` | `TESTOPROEP MKOB DEN HAAG` |

Past een melding bij meer soorten, dan staan ze allemaal in `types`, de belangrijkste vooraan. Die bepaalt `titel` en `doe`.

### Wie gebruikt wat

| Veld | Lichtkrant | Spraakprogramma | Waarvoor |
| --- | --- | --- | --- |
| `id` | ja | - | dezelfde melding via MQTT en ntfy herkennen |
| `unix` | ja | - | te oud? Dan overslaan (`MAX_OUD_SEC`) |
| `tijd` | - | ja | te oud? Dan niet voorlezen |
| `doe` | ja | - | wat de lichtkrant doet |
| `titel`, `tekst` | ja | `tekst` als reserve | wat er te lezen is |
| `types` | - | ja | alleen `brwstb` en `proef` voorlezen |
| `spraak`, `prio_tekst`, `voertuigen` | - | ja | de zin die je hoort |
| `prio`, `homealarm`, `capcodes`, `ruw` | - | - | voor Homey en om na te kijken |

Een melding met alleen `homealarm` komt dus wel op de lichtkrant, maar wordt niet voorgelezen.

### Woorden in `doe`

Zelf kiezen per soort: `DOEN` in `config.py` op de Pi. Daarna de ontvanger opnieuw starten.

| Woord | Wat de lichtkrant doet |
| --- | --- |
| `krant` | tekst over de lichtkrant |
| `oled` | tekst op het schermpje |
| `voorrang` | gaat voor andere meldingen en blijft langer staan |
| `relais-15` | relais 15 seconden aan, 1 tot en met 600 |
| `uit1-30`, `uit2-30` | uitgang 1 of 2 zo lang aan, 1 tot en met 600 (alleen Lichtkrant Groot) |
| `herhaal-3` | tekst precies 3 keer voorbij, 1 tot en met 50 |
| `helder-10` | helderheid 1 tot en met 10, alleen voor deze melding |
| `nacht` | werkt ook in het donker |
| `stil` | de leds flitsen niet |
| `led-indicatie` | alleen de leds, 3 keer traag. De andere woorden tellen dan niet |

Voorbeeld: een uitruk die ook 's nachts te zien is, op volle helderheid:

```python
"brwstb": ["krant", "oled", "voorrang", "relais-15", "nacht", "helder-10"],
```

## Status van de ontvanger: `P2000/status`

De stand, die blijft op de broker staan:

| Bericht | Betekenis | Op het schermpje |
| --- | --- | --- |
| `online` | alles werkt | `wifi ok` |
| `gestopt` | netjes gestopt, of geen ontvangst van de radio | `Pi gestopt` |
| `offline` | het programma is onverwacht weggevallen | `Pi offline` |

Gewone tekst komt 1 minuut op het schermpje, niet op de lichtkrant:

```text
Ontvanger V1.0.0 gestart, luistert op 169.65M
Ontvanger V1.0.0 gestopt
Geen ontvangst: rtl_fm/multimon-ng is gestopt (zit de stick er nog in?). Ik blijf het opnieuw proberen.
Geen ontvangst: al 15 minuten niets gehoord (antenne?). Ik blijf het opnieuw proberen.
Ontvangst werkt weer
MQTT-verbinding hersteld
ntfy niet bereikbaar, bericht niet verstuurd: Uitruk Steenbergen
ntfy werkt weer, 3 berichten niet verstuurd
DOEN in config.py: onbekend bij brw: relais-900
```

> Valt thuis de stroom of het internet uit, dan blijft bij de bordjes `online` staan: de Pi kan het dan niet meer melden. Kijk dan naar de tijd achter `MQTT` op het schermpje. Er komt elke 5 minuten een testoproep, dus die tijd hoort nooit ver achter te lopen.

## Dezelfde melding via ntfy

De lichtkranten krijgen elke melding ook via ntfy, met `id` en `doe` als tags:

```json
{
  "topic": "JOUW_NTFY_KANAAL",
  "title": "Uitruk Steenbergen",
  "message": "P 1 BZB-01 BR woning Grote Kerkstraat Steenbergen NB 201634 201681",
  "priority": 5,
  "tags": ["rotating_light", "fire_engine", "kanaal-brwstb", "type-brwstb", "type-homealarm", "type-stb", "type-brw",
           "id-20261224140211482-0001201999", "doe-krant", "doe-oled", "doe-voorrang", "doe-relais-15", "homealarm-alert1"]
}
```

Tekst van de ontvanger zelf, zonder `id`. Daar herkent het bordje een dubbele aan de tekst:

```json
{
  "topic": "JOUW_NTFY_KANAAL",
  "title": "P2000 debug",
  "message": "Ontvanger V1.0.0 gestart, luistert op 169.65M",
  "priority": 2,
  "tags": ["wrench", "kanaal-debug", "type-debug", "doe-oled"]
}
```

De testoproep gaat maar 1 keer per uur naar ntfy, vanwege de daglimiet. Via MQTT komt hij elke 5 minuten.

## Geluid voor de spreker: `esp/cmd/spreker/audio`

Het spraakprogramma maakt het geluid en stuurt het in stukjes. Elk stukje is een kop van 28 bytes en hoogstens 2048 bytes geluid (IMA ADPCM, 4 bits). Dit kun je niet met de hand sturen.

| Deel van de kop | Bytes | Voorbeeld | Wat |
| --- | --- | --- | --- |
| merk | 4 | `PSA1` | herkenning |
| id | 4 | `2848572069` | zelfde bij MQTT en ntfy |
| tijd | 4 | `1798117331` | seconden sinds 1970 |
| nummer, aantal | 2 + 2 | `0`, `31` | stukje 0 van 31 |
| samples per seconde | 2 | `22050` | 8000 tot en met 48000 |
| soort | 2 | `0` | `0` = melding, `1` = proefalarm (piepjes) |
| totaal | 4 | `62181` | bytes geluid, hoogstens 200000 |
| crc32 | 4 | - | controle over al het geluid |

Via ntfy gaat hetzelfde geluid als 1 bijlage `melding.psa`, met `PSA1 2848572069` als tekst. De spreker haalt die alleen op als MQTT niet compleet is. Hij heeft een **eigen** ntfy-kanaal, niet dat van de lichtkranten.

## Opdrachten aan een bordje: `esp/cmd/<naam>`

Op de Pi, elk in een eigen venster:

```bash
mosquitto_sub -t 'esp/status/#' -v                                                # meelezen
mosquitto_pub -t esp/cmd/esp_lichtkrant_kazerne -m "status"                       # opdracht sturen
```

Gebruik nooit `-r`: dan blijft de opdracht op de broker staan. Je kunt opdrachten ook typen in de seriële monitor, of sturen met een MQTT-app op je telefoon.

### Alle bordjes

| Bericht | Wat |
| --- | --- |
| `help` | alle opdrachten van dit bordje |
| `status` | verbindingen, geheugen, licht en tellers |
| `info` | versies, chip en instellingen |
| `ldr` | lichtsensor nu meten |
| `update` | nu kijken of er een nieuwe versie is |
| `uit1 10`, `uit2 10` | uitgang 10 seconden aan, `0` = uit (Lichtkrant Klein: alleen met de print) |
| `herstart` | opnieuw opstarten |

### Lichtkranten

| Bericht | Wat |
| --- | --- |
| `test` | testoproep: alleen de leds |
| `debug Dit is een test` | schermpje en leds, niet de lichtkrant |
| `proef Proefalarm brandweer` | proefalarm, zonder relais |
| `melding P 1 Aanrijding letsel A58 Roosendaal` | melding, relais 15 seconden |
| `uitruk P 1 BR woning Markt Steenbergen` | melding met voorrang, relais 15 seconden |
| `doe krant,helder-10,herhaal-3 Proef` | zelf woorden kiezen, met komma's zonder spaties |
| `matrix` | alles aan, dan op elk blok zijn nummer |
| `helder 5` | helderheid 1 tot en met 10, wordt onthouden (alleen Groot) |

Deze berichten gaan alleen naar dat ene bordje. Homey en Telegram merken er niets van.

### Spreker

| Bericht | Wat |
| --- | --- |
| `toon` | kazerne-alarm, ook in het donker |
| `piepjes` | piepjes van het proefalarm, ook in het donker |
| `volume 40` | volume 0 tot en met 100, wordt onthouden |
| `versterker 10` | 12 V van de versterker 10 seconden aan |

Tekst laten voorlezen doet het spraakprogramma op de Pi. Stuur dit daarom **op de Pi** en naar `esp/cmd/spreker`, niet naar de naam van het bordje. Alle sprekers lezen het voor:

```bash
mosquitto_pub -t esp/cmd/spreker -m "melding P 1 Brand woning Grote Kerkstraat Steenbergen NB 201634 201681"
mosquitto_pub -t esp/cmd/spreker -m "melding Proefalarm"
```

De eerste klinkt als: *Prio één. Brand woning. Grote Kerkstraat Steenbergen. Voertuigen 16 34, 16 81.* Staat `proefalarm` in de tekst, dan hoor je de piepjes en de vaste zin.

## Antwoorden van een bordje: `esp/status/<naam>`

`online` en `offline` blijven staan. De rest is het logboek: klok, looptijd, groep en tekst.

```text
online
14:02:11 +02:13:45 [BERICHT] via MQTT, 0 s onderweg: Uitruk Steenbergen: P 1 BZB-01 BR woning Grote Kerkstraat Steenbergen NB 201634 201681
14:02:11 +02:13:45 [ACTIE  ] lichtkrant meteen, voorrang, relais 15 s
14:02:11 +02:13:45 [RELAIS ] aan
14:02:12 +02:13:46 [BERICHT] ook via ntfy binnen
14:02:26 +02:14:00 [RELAIS ] uit
14:05:00 +02:16:34 [OPDRACHT] > ldr
14:05:00 +02:16:34 [OPDRACHT] LDR 1650 van 4095: licht (licht boven 800, donker onder 500), sensor staat aan
22:10:03 +10:21:37 [LICHT  ] het wordt donker (waarde 480), pas na 30 s donker gaat hij uit
22:10:32 +10:22:06 [LICHT  ] het is donker (waarde 210)
22:41:15 +10:52:49 [LICHT  ] het is licht (waarde 1650)
offline
```

Wordt het licht of donker, dan staat dat binnen ongeveer 1 seconde in het logboek, op USB en via MQTT. Uitgaan doet hij pas als het `DONKER_SEC` donker is. Wordt het eerder weer licht, dan staat er `het is weer licht`. Met `LICHTSENSOR` op `0` meet hij niet.

Een knop op IN/UIT 1 of 2 (keuze `3` in `config.h`) stuurt `aan` of `uit` naar `esp/status/<naam>/in1` of `in2`.

## Veilig testen

| Wat | Op de Pi |
| --- | --- |
| de hele weg, zonder huisalarm | `bash /home/pi/src/test.sh` |
| 1 lichtkrant | `mosquitto_pub -t esp/cmd/esp_lichtkrant_kazerne -m "melding Dit is een test"` |
| alle sprekers | `mosquitto_pub -t esp/cmd/spreker -m "melding Dit is een test"` |

`test.sh` stuurt dit, met de tijd van nu in de tekst. De lichtkranten knipperen alleen met de leds, de spreker blijft stil:

```json
{"id": "test-1798117331", "tijd": "2026-12-24T14:02:11+01:00", "unix": 1798117331, "types": ["test"], "doe": ["led-indicatie"], "titel": "Testbericht", "prio": 1, "prio_tekst": "P 1", "homealarm": "alert_test", "tekst": "P 1 TESTBERICHT 14:02:11 van de Pi, geen echte melding", "spraak": "Testbericht 14:02:11 van de Pi, geen echte melding", "capcodes": [], "voertuigen": [], "ruw": ""}
```
