# Verbinding 1.0.0

Dit deel is in alle P2000-projecten op een ESP32-C3 precies gelijk: [Lichtkrant Klein](https://github.com/paulvanderheijden90/ESP32-C3-MQTT-Lichtkrant-Klein), [Lichtkrant Groot](https://github.com/paulvanderheijden90/ESP32-C3-MQTT-Lichtkrant-Groot) en [Spreker](https://github.com/paulvanderheijden90/ESP32-C3-MQTT-Spreker). De code staat in `algemeen.h` en `bijwerken.h`. Wat het product zelf doet, staat in [product.md](product.md).

## Hoe het werkt

```
                      ┌─> MQTT (EMQX Cloud) ─┐
Raspberry Pi thuis ───┤                      ├──> bordje
                      └─> ntfy ──────────────┘
```

Elke melding komt via twee wegen. De eerste die binnen is telt, de tweede wordt overgeslagen. Valt één weg uit, dan werkt de andere door.

De Pi-kant, de logins en de namen per plek staan bij [Rpi-P2000-home](https://github.com/paulvanderheijden90/Rpi-P2000-home/blob/main/docs/verbinding.md).

## Instellen

| Bestand | Wat | Waar |
| --- | --- | --- |
| `geheim.h` | wifi, logins en kanaalnaam | op je eigen computer en in de privé-repo, **nooit hier** |
| `config.h` | alle andere instellingen | in deze repo |

Bij een upload via USB bewaart het bordje alles uit die twee bestanden. Een update van GitHub gebruikt wat er bewaard is. Verander je een instelling, dan moet dat dus 1 keer via USB.

| Instelling | Standaard | Wat |
| --- | --- | --- |
| `WIFI_SSID`, `WIFI_PASSWORD` | **zelf invullen** | wifi, alleen 2,4 GHz |
| `APPARAAT` | naam van het product | eigen naam van dit bordje, elke naam maar 1 keer gebruiken |
| `MQTT_HOST` | **zelf invullen** | adres van de broker, leeg = MQTT uit |
| `MQTT_USER`, `MQTT_PASS` | **zelf invullen** | EMQX-login, let op hoofdletters |
| `MQTT_LOG` | `1` | logboek ook via MQTT |
| `NTFY_AAN` | `1` | `0` = alleen MQTT |
| `NTFY_TOPIC` | **zelf invullen** | moet gelijk zijn aan `NTFY_URL` op de Pi. Houd hem geheim |
| `UPDATE_AAN` | `1` | `0` = nooit zelf bijwerken |
| `MAX_OUD_SEC` | `300` (Spreker `120`) | een melding die later binnenkomt wordt overgeslagen |
| `LICHTSENSOR` | `1` | `0` = altijd aan, ook in het donker |
| `LDR_LICHT`, `LDR_DONKER` | `800`, `500` | grens licht en donker, meten met opdracht `ldr` |
| `DONKER_SEC` | `30` | zo lang donker voordat hij uitgaat |
| `SCHERM` | `1` | scherm op SDA 5 en SCL 6: `0` geen, `1` schermpje van de C3, `2` 0,96 inch (SSD1306), `3` 1,3 inch (SH1106) |
| `SCHERM_EXTERN` | `2` | extern scherm, gekruist op SCL 5 en SDA 6: `0` geen, `2` 0,96 inch, `3` 1,3 inch. Zit er geen, dan maakt dat niet uit |

## Leds

| LED 1 en LED 2 | Betekenis |
| --- | --- |
| LED 1 aan | verbonden met MQTT |
| LED 2 aan | verbonden met ntfy |
| allebei uit | wel wifi, geen verbinding |
| allebei rustig knipperen | geen wifi |
| om en om knipperen | hij haalt een update op |
| 10 seconden snel flitsen | er komt een bericht binnen |
| 3 trage flitsen | testoproep (alleen de lichtkranten) |

## Bijwerken

Bij elke start, en als de wifi terugkomt, kijkt het bordje eerst op GitHub (branch `update`). Daarna pas verbindt het met MQTT en ntfy.

- Niets nieuws: dat duurt een paar seconden.
- Wel iets nieuws: ophalen duurt ongeveer een minuut, daarna herstart hij. **Meldingen in die tijd mist hij.**
- Tijdens het ophalen knipperen LED 1 en LED 2 om en om. Op het OLED en de lichtkrant staat hoe ver hij is. Bij Lichtkrant Groot komt dat om de 10% even in beeld: tussendoor is hij donker, anders blijft er een kolom branden.
- Loopt er nog een melding, dan wacht hij 5 minuten.
- **Haal na een update de stroom er niet meteen af.** Achter de versie op het scherm staat dan een `?`: hij is nog op proef. Valt de stroom in die tijd weg, dan komt de vorige versie terug. Na ongeveer een halve minuut met verbinding is hij definitief.
- De nieuwe versie moet binnen 10 minuten verbinding hebben. Lukt dat niet of loopt hij vast, dan start de vorige weer. Na 2 mislukte pogingen slaat hij die versie over.
- Valt de wifi steeds weg, dan kijkt hij hoogstens elke 10 minuten.
- Nu meteen: opdracht `update`. De uitslag staat bij `status`.

Een bordje dat maanden aan staat kijkt dus niet vanzelf. Stuur dan `update`.

## MQTT-kanalen

| Kanaal | Richting | Inhoud |
| --- | --- | --- |
| `esp/cmd/<APPARAAT>` | naar het bordje | opdrachten |
| `esp/status/<APPARAAT>` | van het bordje | `online` of `offline` |
| `esp/status/<APPARAAT>/log` | van het bordje | logboek en antwoorden |
| `esp/status/<APPARAAT>/in1`, `in2` | van het bordje | stand van een ingang, `aan` of `uit` |

## Opdrachten

Typ ze in de seriële monitor (115200 baud, regeleinde *Newline*) of stuur ze via MQTT. Op de Pi:

```bash
mosquitto_sub -t esp/status/esp_lichtkrant_kazerne/log          # venster 1: meelezen
mosquitto_pub -t esp/cmd/esp_lichtkrant_kazerne -m "status"     # venster 2: opdracht sturen
```

Vul in plaats van `esp_lichtkrant_kazerne` de naam van jouw bordje in. Gebruik nooit `-r`: dan blijft de opdracht op de broker staan.

| Opdracht | Wat |
| --- | --- |
| `help` | alle opdrachten, ook die van het product |
| `status` | verbindingen, geheugen, licht en tellers |
| `info` | versies, chip en instellingen |
| `ldr` | lichtsensor nu meten |
| `update` | nu kijken of er een nieuwe versie is |
| `uit1 10`, `uit2 10` | uitgang 10 seconden aan, `0` = uit (niet bij Lichtkrant Klein) |
| `herstart` | opnieuw opstarten |

## Wat hij zelf oplost

| Storing | Wat hij doet |
| --- | --- |
| wifi weg | verbindt vanzelf, na 2 minuten begint hij helemaal opnieuw |
| MQTT weg | probeert steeds opnieuw, met 5 tot 60 seconden ertussen |
| ntfy weg | probeert het elke 5 seconden |
| programma staat 30 seconden stil | herstart (watchdog) |
| netwerktaak staat 5 minuten stil | herstart |
| een uur geen MQTT en geen ntfy | herstart |
| te weinig geheugen voor een bericht | slaat dat bericht over in plaats van vast te lopen |

De reden van de laatste start staat bij `info`.

## Problemen

| Wat je ziet | Wat je doet |
| --- | --- |
| `geen instellingen in dit bordje` | `geheim.h` ontbreekt: maak hem en upload 1 keer via USB |
| `nog geen update op GitHub (404)` | de repo is niet openbaar, of er is nog geen versie gebouwd |
| `past niet, upload 1 keer via USB` | dit bordje heeft nog de oude indeling |
| allebei de leds knipperen | controleer naam en wachtwoord van de wifi, en of het 2,4 GHz is |
| MQTT: code 4 of 5 | `MQTT_USER` of `MQTT_PASS` klopt niet |
| MQTT: code -2 | broker niet bereikbaar: laat de wifi poort 8883 toe? |
| `melding is te oud` | de melding kwam te laat binnen, of de klok op de Pi loopt fout |
| twee bordjes reageren tegelijk | ze hebben dezelfde `APPARAAT` |

## Code veranderen

`algemeen.h`, `bijwerken.h` en `mqtt_ca.h` moeten in alle drie de projecten gelijk blijven, `lichtkrant.h` bij Klein en Groot. Verander je iets, verhoog dan `ALGEMEEN_VERSIE`, kopieer het bestand naar alle drie en verhoog ook daar `VERSIE`. Pas dan halen de bordjes het op.

Bekende beperking: bij ntfy controleert het bordje het certificaat van de server niet, bij MQTT en updates wel.
