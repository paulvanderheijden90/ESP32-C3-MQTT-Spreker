# Spreker 1.0.2

Alles wat alleen bij dit product hoort. Wifi, MQTT, ntfy en leds staan in [verbinding.md](verbinding.md), voorbeelden van alle berichten in [berichten.md](berichten.md).

## Wat doet hij

```
P2000/melding ──> pi/p2000_spraak.py ──> MQTT en ntfy ──> ESP32-C3 ──> versterker ──> 4 speakers
```

| Bericht | Wat je hoort | Uitgang "bij elke melding" |
| --- | --- | --- |
| uitruk Steenbergen | riedeltje of kazerne-alarm (`TOON_AAN`), dan 2 keer de tekst | aan |
| regionaal proefalarm | 4 piepjes, dan 2 keer een vaste zin | **uit** |

- Alle meldingen staan op `P2000/melding`. Een uitruk van Steenbergen (`brwstb`) en het regionale proefalarm (`proef`) leest hij voor, de rest niet. Ook een melding met alleen `homealarm` niet.
- Zelf iets laten voorlezen: stuur `melding <tekst>` naar `esp/cmd/spreker`.
- Het geluid komt via MQTT. Is dat niet compleet, dan haalt hij het na ongeveer 2,5 seconden bij ntfy op.
- De 12 V van de versterker gaat aan zodra er een melding binnenkomt en 5 seconden na het spreken weer uit.
- **Donker** (30 seconden): hij blijft stil, **ook bij een uitruk**. De melding komt later niet alsnog.
- Meldingen ouder dan 2 minuten leest hij niet meer voor. Een melding duurt hoogstens 17 seconden.

## Aansluiten

![Aansluitschema](../print/P2000-Spreker-print-v1.0-aansluitschema.png)

| Van | Naar | Pin van de ESP32-C3 |
| --- | --- | --- |
| PCM5102 BCK / LCK / DIN | ESP | GPIO 4 / 21 (`TX`) / 10 |
| PCM5102 VIN / GND en SCK | 5V / GND | - |
| Schakelaar 12 V versterker (laag = aan) | ESP | GPIO 2 |
| IN/UIT 1 / IN/UIT 2 | ESP, 3,3V | GPIO 7 / 0 |
| LED 1 / LED 2, via 220 Ω | ESP | GPIO 1 / 20 (`RX`) |
| LDR | tussen 3V3 en GPIO 3, met 10 kΩ van GPIO 3 naar GND | GPIO 3 |
| Schermpje van de C3 | zit op het bordje | GPIO 5 (SDA), 6 (SCL) |
| Extern scherm, naar keuze | ESP, gekruist | GPIO 5 (**SCL**), 6 (**SDA**) |

| Buiten de print | Naar |
| --- | --- |
| Voeding 12 V, 5 A | zekering 5 A traag in de plus, dan `12V IN` |
| `AMP UIT` | 12V-ingang AK170: 2 m kabel van minstens 2 × 1,5 mm², plug 5,5 × 2,1 mm |
| Jack van de PCM5102 | tulpingang AK170, kabel 3,5 mm jack naar 2 × tulp |
| Versterker links | speaker 1 en 2 parallel, plus aan plus |
| Versterker rechts | speaker 3 en 4 parallel, plus aan plus |

**Let op**

- **Zet eerst de buck-module op 5,0 V**, met JP1 en JP2 eraf en zonder ESP. Zie het [soldeerplan](../print/P2000-Spreker-soldeerplan-eerdere-print.pdf).
- Haal jumper JP1 eraf voordat je USB insteekt.
- Meet plus en min van de versterkerplug na voordat je hem insteekt.
- Per kanaal precies 2 speakers van 8 Ω (samen 4 Ω). Verbind de min van een speaker nooit met GND, en links nooit met rechts.
- **Nooit 5V op de pin van IN/UIT**, en geen 230V op de print.
- Houd de 12V van de spreker en de 5V van de lichtkrant gescheiden.
- Test de versterker los: 12V-plug eruit en er weer in. Gaat hij niet vanzelf aan, zet dan `VERSTERKER` op `0`.

## Instellingen op de ESP

Deel PRODUCT in `config.h`:

| Instelling | Standaard | Wat |
| --- | --- | --- |
| `VOLUME` | `40` | 0 tot en met 100, begin laag |
| `TOON_AAN` | `2` | vooraf: `0` geen toon, `1` kazerne-alarm, `2` riedeltje. Het proefalarm houdt bij `1` en `2` zijn piepjes |
| `HERHALEN` | `2` | zo vaak wordt de tekst voorgelezen |
| `VERSTERKER` | `1` | `1` = alleen aan bij een melding, `0` = altijd aan |
| `VERSTERKER_START_MS` | `1500` | opstarttijd. Mis je het begin: hoger |
| `VERSTERKER_NA_SEC` | `5` | zo lang blijft hij aan na het spreken |
| `INUIT_1`, `INUIT_2` | `1`, `2` | uitgang: `0` alleen met opdracht, `1` elke melding, `2` zolang hij spreekt. `3` = ingang |
| `UITGANG_SECONDEN` | `15` | zo lang gaan ze aan bij keuze `1` |

## Instellingen op de Pi

Het spraakprogramma draait op een ander apparaat en heeft daarom een eigen bestand, `config.py`:

| Instelling | Standaard | Wat |
| --- | --- | --- |
| `NTFY_URL` | **zelf invullen** | zelfde kanaal als `NTFY_TOPIC` in `geheim.h`, **niet** dat van de lichtkranten. Leeg = alleen MQTT |
| `TEMPO` | `0.85` | lager = sneller praten |
| `PRIO_ZEGGEN` | `True` | "Prio één" vooraan |
| `VOERTUIGEN_ZEGGEN` | `True` | voertuignummers achteraan |
| `MAX_OUD_SECONDEN` | `120` | oudere meldingen overslaan |

ntfy.sh is gratis tot een aantal berichten per dag. De meldingen van de Pi tellen daarin mee.

## Opdrachten

Naast die voor [alle bordjes](berichten.md#alle-bordjes):

| Opdracht | Wat |
| --- | --- |
| `toon` | kazerne-alarm afspelen, ook in het donker |
| `riedeltje` | riedeltje afspelen, ook in het donker |
| `piepjes` | piepjes van het proefalarm, ook in het donker |
| `volume 40` | volume, wordt onthouden |
| `versterker 10` | 12 V van de versterker 10 seconden aan |
| `melding <tekst>` | voorlezen op alle sprekers. Alleen vanaf de Pi, op `esp/cmd/spreker` |

Alle sprekers krijgen hetzelfde geluid van `esp/cmd/spreker/audio`, welke naam je ook kiest.

## Problemen

| Wat je ziet of hoort | Wat je doet |
| --- | --- |
| Stil, logboek zegt `melding voorlezen` | soldeerbruggen onder de PCM5102: 1 = L, 2 = L, 3 = H, 4 = L |
| Stil, logboek zegt `donker` | meet met `ldr` |
| Begin van het alarm mist | `VERSTERKER_START_MS` hoger |
| Brom | aardlusfilter tussen PCM5102 en audiokabel |
| `flashgeheugen werkt niet` | `partitions.csv` moet in de map staan |
| Extern scherm blijft zwart | staat er `GND VCC SCL SDA` op het scherm? Bij zelf bedraden: `SCL` op pin 5, `SDA` op pin 6. Het logboek zegt bij het starten `extern scherm gevonden` |
| Extern scherm: sneeuw of een rare rand | zet `SCHERM_EXTERN` op `2` (0,96 inch) of `3` (1,3 inch) |
| Er komt niets binnen | draait `p2000_spraak.py`? Als service: `systemctl is-active p2000-spraak`. Kijk in `spraak_log.txt` op de Pi |
