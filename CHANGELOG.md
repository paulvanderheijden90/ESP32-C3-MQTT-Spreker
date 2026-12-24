# Changelog

## 1.0.0 - 24 december 2026

Eerste versie.

- Leest P2000-meldingen voor met de stem Pim, met het kazerne-alarm vooraf. Bij het proefalarm klinken 4 piepjes.
- Krijgt het geluid via MQTT en ntfy. Wat het eerst compleet is wordt gespeeld.
- Schakelt de 12 V van de versterker alleen in als er een melding is.
- Haalt zelf een nieuwe versie op van GitHub en laat dat zien op het OLED. Werkt die niet, dan komt de vorige terug.
- Wifi en logins staan apart in `geheim.h`. Het bordje bewaart zijn instellingen, een update verandert ze niet.
- Herstart zelf als hij vastloopt of een uur geen verbinding heeft. Te oude meldingen slaat hij over.
- Print v4, 3D-geprint kastje en bestellijst.
