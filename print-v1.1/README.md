# Print v1.1

100 × 60 mm, 2 lagen. Alle P2000-prints hebben deze maat, met de schroefgaten op dezelfde plek: 92 × 52 mm hart op hart, 4 mm van de rand.

![Aansluitschema](P2000-Spreker-print-v1.1-aansluitschema.png)

> **Geen 230V op deze print.** Alleen 12V, met een zekering van 5 A traag in de plusdraad.

> **Nog niet gemaakt en getest.** Met de computer gecontroleerd: geen open verbindingen of kortsluitingen, en de schakeling is nagelopen. Print eerst `P2000-Spreker-print-v1.1-ware-grootte.pdf` op 100% en leg je onderdelen erop. Bestel daarna het kleinste aantal.

## Anders dan v1.0

- Op de print staat nu meer uitleg: MQTT en NTFY bij de leds, en op de achterkant wat de leds en aansluitingen doen.
- 100 × 60 mm in plaats van 103,5 × 60 mm.
- Alles rechts van de ESP is 3,5 mm naar links geschoven. De schroefgaten zitten 4 mm van de rand.
- Onderdelen, waarden, pinnen en software zijn gelijk.
- Controleer of de behuizing van v1.0 nog past: de print is smaller en de gaten zitten anders.

## Aansluiten

`LED 1` = MQTT, `LED 2` = ntfy, `LED AMP` = versterker krijgt 12 V. De rest is gelijk aan v1.0, zie de [README van v1.0](../print/README.md#aansluiten). **Stel eerst de buck af op 5,0V**, met JP1 en JP2 eraf.

## Bestellen

Upload `P2000-Spreker-print-v1.1-gerber.zip`: 2 lagen, 100 × 60 mm, 1,6 mm dik, 1 oz koper, HASL loodvrij. Bij Aisler kan ook het `.kicad_pcb`-bestand.

## Solderen

Volg het [soldeerplan van v1.0](../print/P2000-Spreker-print-v1.0-soldeerplan.pdf). De volgorde en de plekken zijn gelijk.
