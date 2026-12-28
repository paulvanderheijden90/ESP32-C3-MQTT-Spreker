# Kastje voor de spreker

> **Meet eerst of de print past.** Dit kastje is gemaakt voor een eerdere print van 103,5 × 60 mm. Print v1.0 is 100 × 60 mm en de schroefgaten zitten iets anders.

Voor de print. De versterker AK170 heeft een eigen metalen behuizing en staat 2 meter verderop bij de speakers.

![Kastje voor de print](img/kastje-print.png)

## Printen

| Bestand | Aantal | Maat |
| --- | --- | --- |
| `stl/kastje-print-bak.stl` | 1 | 145,8 × 101,8 × 43 mm |
| `stl/kastje-print-deksel.stl` | 1 | 119,8 × 101,8 × 6 mm |

PETG, 0,2 mm, 4 wanden, 20 % vulling, zonder support. De bestanden liggen al goed op het bed, het deksel op zijn kop. Het past ook op een bed van 180 × 180 mm.

> **Meet eerst je modules.** De maten komen van foto's en winkelpagina's. Het gat voor de audiostekker is 11,5 mm. Zet je de PCM5102 op voetjes in plaats van hem te solderen, verander dan `audio_z` in 12.6. Alles staat bovenaan in `behuizing.scad`.

## In elkaar zetten

1. Hang de bak op door de ogen (gaten 4,5 mm).
2. Zet het DC-chassisdeel (achterste gat) en de zekeringhouder in de grote gaten rechts.
3. Sluit de draden aan op `12V IN` en `AMP UIT` voordat je de print vastzet. Achter de klemmen is ruimte om de draden te buigen.
4. Schroef de print op de 4 pootjes met M3 × 8. USB en audio naar de openingen achter.
5. Voer de 12V-kabel naar de versterker door het gat achter de klemmen. Leg er binnen een tie-wrap om, dan trek je hem niet los.
6. Lijm de leds in de 3 kleine gaatjes vooraan (van links naar rechts led 1, led 2 en led versterker) en de LDR in het grotere.
7. Gebruik je IN/UIT 1 of 2, voer die kabels dan door de 2 gaten rechtsvoor.
8. Deksel erop met 4 schroeven M3 × 10.
