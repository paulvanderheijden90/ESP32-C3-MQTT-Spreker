# OUD - ESP32-C3 MQTT Spreker

> **Deze repo is oud en wordt niet meer bijgewerkt.** Gebruik [ESP32-C3-MQTT-P2000LICHTKRANT](https://github.com/paulvanderheijden90/ESP32-C3-MQTT-P2000LICHTKRANT) en kies daar `SPREKER`.

Leest P2000-meldingen voor over 4 speakers, alleen als het licht aan is. De Pi maakt het geluid (stem Pim), de ESP32-C3 speelt het af. Hoort bij [Rpi-P2000-home](https://github.com/paulvanderheijden90/Rpi-P2000-home) (privé).

**Versie 1.0.3** · verbindingscode 1.0.2

![Kastje](behuizing/img/kastje-print.png)

> **Stand van zaken:** de code compileert, maar is nog niet op echte hardware getest. De print en het kastje zijn nog niet gemaakt.

## Documentatie

| Wat | Waar |
| --- | --- |
| Verbinding: wifi, MQTT, ntfy, leds en storingen | [docs/verbinding.md](docs/verbinding.md) |
| Berichten: voorbeelden van alles wat je kunt sturen | [docs/berichten.md](docs/berichten.md) |
| Product: aansluiten, instellen en opdrachten | [docs/product.md](docs/product.md) |
| Print v1.0: solderen en bestellen | [print/](print/README.md) |
| 3D-geprint kastje | [behuizing/](behuizing/README.md) |
| Onderdelen, prijzen en links | [BESTELLIJST.md](BESTELLIJST.md) |
| Wijzigingen | [CHANGELOG.md](CHANGELOG.md) |

## Installeren

### Op de Pi: het spraakprogramma

Vervang `raspberrypi.local` door het adres van je Pi.

1. Op de Pi, controleer of hij 64-bit is (er moet `aarch64` staan) en installeer Piper:

   ```bash
   uname -m
   mkdir -p /home/pi/spreker && cd /home/pi/spreker
   python3 -m venv venv
   venv/bin/pip install piper-tts paho-mqtt numpy
   venv/bin/python -m piper_tts.download_voices nl_NL-pim-medium
   ```

2. Op je Mac, in de map `pi` van dit project:

   ```bash
   scp p2000_spraak.py config_voorbeeld.py p2000-spraak.service pi@raspberrypi.local:/home/pi/spreker/
   ```

3. Op de Pi, alleen de eerste keer. Vul `NTFY_URL` in, met dezelfde naam als `NTFY_TOPIC` van de spreker. Laat je hem leeg, dan komt het geluid alleen via MQTT:

   ```bash
   cd /home/pi/spreker
   cp -n config_voorbeeld.py config.py && nano config.py
   venv/bin/python p2000_spraak.py
   ```

4. Werkt het? Stop met Ctrl+C en laat het voortaan vanzelf starten, ook na een herstart van de Pi:

   ```bash
   sudo cp /home/pi/spreker/p2000-spraak.service /etc/systemd/system/
   sudo systemctl daemon-reload
   sudo systemctl enable --now p2000-spraak
   ```

De [ontvanger](https://github.com/paulvanderheijden90/Rpi-P2000-home) zet elke melding op `P2000/melding`.

### Op de ESP32-C3

1. Installeer in de Arduino IDE **esp32** van Espressif, versie 3.3 of hoger. Kies het bord *ESP32C3 Dev Module*.
2. Zet **USB CDC On Boot** op *Enabled*. Zet **Partition Scheme** op *Huge APP (3MB No OTA/1MB SPIFFS)*, anders krijg je de fout `Sketch too big`. Updates via wifi blijven werken: de map heeft een eigen indeling (`partitions.csv`).
3. Installeer de bibliotheken **WebSockets** (Markus Sattler), **ArduinoJson** (7), **U8g2** en **PubSubClient** (Nick O'Leary).
4. Kopieer `spreker/geheim.example.h` naar `spreker/geheim.h` en vul de regels met `<<<` in: wifi, logins, ntfy-kanaal en een eigen naam bij `APPARAAT`. Kijk daarna of `config.h` klopt voor dit bordje.
5. Haal eerst de voeding en jumper JP1 los. Steek dan pas de USB-kabel in.
6. Klik op *Verify* en daarna op *Upload*. Lukt dat niet: houd **BOOT** vast, druk op **RESET**, laat **BOOT** los en probeer opnieuw.
7. Haal USB los, zet JP1 terug en zet de voeding aan. LED 1 en LED 2 horen allebei te branden.

**Bijwerken** gaat vanzelf: bij elke start en als de wifi terugkomt haalt het bordje een nieuwe versie van GitHub. Zie [verbinding.md](docs/verbinding.md#bijwerken). Alleen de eerste keer moet via USB.

## Testen

Op de Pi. Alle sprekers lezen dit voor, Homey en Telegram merken er niets van:

```bash
mosquitto_pub -t esp/cmd/spreker -m "melding P 1 Brand woning Grote Kerkstraat Steenbergen NB 201634 201681"
```

## Nieuwe versie uitbrengen

1. Verander de code en probeer hem via USB op één bordje.
2. Maak `VERSIE` in `spreker/spreker.ino` hoger, bijvoorbeeld van `1.0.0` naar `1.0.1`. Zet het in `CHANGELOG.md`.
3. Zet het op `main`. GitHub bouwt hem in een paar minuten (tabblad *Actions*).
4. Herstart de bordjes, of stuur de opdracht `update`.

> Een extra naast de pieper, geen vervanging. Zonder stroom of internet komt er niets binnen.
