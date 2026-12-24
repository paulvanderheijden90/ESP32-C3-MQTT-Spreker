# Print v1.0

Print voor de ESP32-C3 met alles erop: de buck-module voor 5 V, de PCM5102-audiomodule, een schakelaar voor de 12 V van de versterker, 3 leds, lichtsensor, 2 in- of uitgangen en alle vrije pinnen. 103,5 × 60 mm, 2 lagen. Alle kabels naar buiten zitten achter, de leds en LDR voor.

![Aansluitschema](P2000-Spreker-print-v1.0-aansluitschema.png)

> **Nog niet gemaakt en getest.** De print is met de computer gecontroleerd: alles is verbonden en er zijn geen kortsluitingen. De maten van de modules komen van de foto's en winkelpagina's. **Print eerst de afdruk op ware grootte en leg je eigen PCM5102 en buck erop**, vóór je bestelt. Bestel het kleinste aantal.

> **Geen 230 V op deze print.** Alleen 12 V, met een zekering in de plusdraad.

## Bestanden

| Bestand | Waarvoor |
| --- | --- |
| `P2000-Spreker-print-v1.0.kicad_pcb` | ontwerp (KiCad), ook om te bestellen bij Aisler |
| `P2000-Spreker-print-v1.0-gerber.zip` | bestellen bij bijvoorbeeld JLCPCB |
| `P2000-Spreker-print-v1.0-soldeerplan.pdf` | **soldeerplan**, stap voor stap met plaatjes |
| `P2000-Spreker-print-v1.0-ware-grootte.pdf` | op papier printen om te passen, vóór je bestelt |
| `P2000-Spreker-print-v1.0-aansluitschema.pdf` | aansluitschema om te printen |
| `P2000-Spreker-print-v1.0-onderdelen.csv` | onderdelenlijst, zie ook de [bestellijst](../BESTELLIJST.md) |
| `P2000-Spreker-print-v1.0.png` | voor- en achterkant |

## Print bestellen

2 lagen, 103,5 × 60 mm, 1,6 mm dik, 1 oz (35 µm) koper, HASL loodvrij. Onderdelen niet laten plaatsen.

**Bij Aisler:** upload het `.kicad_pcb`-bestand, kies *Beautiful Boards* en 1.6mm HASL Lead Free.

## Welke ESP

Er past er maar **één**. Zet hem met de USB naar de rand en vergelijk vóór het solderen alle cijfers op je bordje met die op de print.

| Plek | Bordje | Voetjes |
| --- | --- | --- |
| A | ESP32-C3 met 0,42" OLED | J1 en J2 |
| B | ESP32-C3 Super Mini | J12 en J13 |

## De twee modules

| Module | Hoe leg je hem erop |
| --- | --- |
| PCM5102 (paars, 32 × 17 mm) | 6 pinnen rechts (`VIN` tot en met `SCK`), jack naar de achterrand. De rij van 9 gaatjes gebruik je niet |
| Buck 5 V (20 × 11 mm) | 4 pinnen rechts, onderdelen naar boven. Van boven naar beneden: `VO+`, `GND`, `IN+`, `EN`. `EN` is niet aangesloten, dat hoort zo |

**Buck afstellen, vóór de ESP erin gaat:** JP1 en JP2 eraf, 12 V aan, meten tussen `VO+` en `GND`, en aan het knopje draaien tot er 5,0 V staat. Daarna JP2 erop. Zonder afstellen kan er een te hoge spanning op de ESP en de audiomodule komen.

## Aansluiten

| Plek op de print | Wat |
| --- | --- |
| `12V IN` | voeding 12 V 5 A, na de zekering |
| `AMP UIT` | 12 V naar de versterker, alleen aan bij een melding |
| `LED 1`, `LED 2`, `LED AMP` | leds, zonder extra weerstand. Lange poot aan de + |
| `LDR` | lichtsensor, maakt niet uit hoe om |
| `IN/UIT 1` | 5V, GND, pin 7 en 3,3V |
| `IN/UIT 2` | 5V, GND, pin 0 en 3,3V |
| `JP1` | 5 V naar de ESP. Eraf voordat je USB insteekt |
| `JP2` | 5 V van de buck naar de rest van de print |
| `SCHERM` | extern scherm, zie [Extern scherm](#extern-scherm) |
| `EXTRA PINNEN` | zie hieronder |

Neem voor modules op de 5V-pinnen samen niet meer dan ongeveer 1 A, en 0,1 A uit de 3,3V-pinnen.

## Extern scherm

Een scherm van 0,96 inch (SSD1306) of 1,3 inch (SH1106) met 4 pinnen (I²C) past op `SCHERM`: met een kabel of direct op de print. Het gebruikt pin 5 en 6, dezelfde als het schermpje van de C3. Je offert dus geen pinnen op. Het bordje ziet zelf welk scherm erop zit. Zitten ze er allebei, dan werken ze allebei.

**`SCHERM` heeft 2 rijen. Soldeer er maar 1:** kijk wat er op jouw scherm staat.

| Op je scherm | Rij |
| --- | --- |
| `GND VCC SCL SDA` | boven |
| `VCC GND SCL SDA` | onder |

> **Verkeerde rij = plus en min omgedraaid.** Dan gaat het scherm stuk.

- **Direct erop:** soldeer een female header van 4 pinnen. Het scherm steekt ongeveer 1,5 cm (0,96 inch) of 2 cm (1,3 inch) buiten de onderrand van de print. Zet het op hoogte vast, zodat het geen soldeerpunten raakt.
- **Met kabel:** soldeer 4 male pinnen en verbind elke pin met dezelfde naam op het scherm. Houd de kabel kort, hoogstens ongeveer 20 cm.
- **Zelf bedraden, bijvoorbeeld op `EXTRA PINNEN`:** `SCL` van het scherm op pin **5** en `SDA` op pin **6**. Dat is gekruist ten opzichte van het schermpje van de C3, en daardoor storen ze elkaar niet.
- 0,96 inch werkt meteen. Heb je 1,3 inch, zet dan `SCHERM_EXTERN` op `3` in `config.h`.
- De kastjes hebben geen venster voor een extern scherm.

## Extra pinnen

Elk met 3,3 V, GND en 5 V eronder. **Nooit 5 V op de IO-rij.** Sluit niet twee dingen op dezelfde pin aan.

| Pin | Let op |
| --- | --- |
| 8, 9 | vrij, maar opstartpinnen: niet laag tijdens het opstarten. 8 is ook de blauwe led, 9 de BOOT-knop |
| 2 | schakelt de versterker. Niet voor iets anders gebruiken |
| 5, 6 | vrij als je geen scherm gebruikt |
| 7, 0 | ook van IN/UIT 1 en 2 |
| 20 | ook van LED 2 |

## Wat zit erop

- **U1**: buck-module, maakt 5 V van 12 V voor de ESP en de PCM5102.
- **Q3 met Q1, Q2, R8 t/m R13 en C4**: zet de 12 V van de versterker aan als pin 2 laag wordt. Tijdens het opstarten van de ESP blijft hij uit. Geruisloos, zonder relais.
- **LED AMP en R14**: zitten na Q3, dus de led brandt alleen als er echt 12 V naar de versterker gaat.
- **D3**: sluit de voeding kort als je plus en min omdraait, dan slaat de voeding of de zekering af. Haal in dat geval meteen de stekker eruit. **D1**: houdt omgedraaide spanning weg bij de buck.
- **D2, JP1 en JP2**: scheiden USB, de ESP en de buck.
- **C1, C2, C3**: houden de spanning rustig.
- **R1, R3**: voorschakelweerstanden van de leds. **R2**: hoort bij de LDR.
- **R4, R5**: begrenzen de stroom bij IN/UIT. **R6, R7**: houden de pin laag, dus een uitgang blijft uit tijdens het opstarten.
