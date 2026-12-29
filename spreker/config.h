// Instellingen zonder geheimen. Wifi en logins staan in geheim.h.
//
// Het bordje bewaart ze zodra je via USB uploadt. Een update van GitHub verandert ze niet:
// wijzig je hier iets, upload dan 1 keer via USB.
#pragma once

// ============================================================
// ALGEMEEN - in elk P2000-project hetzelfde, zie docs/verbinding.md
// ============================================================

#define UPDATE_AAN    1      // 1 = bij het starten en als de wifi terugkomt een nieuwe versie ophalen
#define MQTT_LOG      1      // 1 = logboek ook via MQTT (esp/status/<APPARAAT>), 0 = alleen USB
#define NTFY_AAN      1      // 1 = ook via ntfy ontvangen, 0 = alleen MQTT
#define MAX_OUD_SEC   120    // melding die later dan dit binnenkomt overslaan, in seconden

// ---------- Lichtsensor ----------
#define LICHTSENSOR   1      // 1 = in het donker uit, 0 = altijd aan
#define LDR_LICHT     1000   // daarboven is het licht (0..4095). Meten: opdracht "ldr"
#define LDR_DONKER    700    // daaronder is het donker (lager dan LDR_LICHT)
#define DONKER_SEC    30     // zo lang donker voordat hij uitgaat

// ---------- Schermen ----------
// Beide op pin 5 en 6 en ze werken tegelijk. Zit er geen, dan merkt hij dat zelf.
#define SCHERM        1      // SDA op 5, SCL op 6: 0 = geen, 1 = schermpje van de C3 (0,42 inch), 2 = 0,96 inch (SSD1306), 3 = 1,3 inch (SH1106)
#define SCHERM_EXTERN 2      // gekruist, SCL op 5, SDA op 6: 0 = geen, 2 = 0,96 inch (SSD1306), 3 = 1,3 inch (SH1106)

// ============================================================
// PRODUCT - alleen voor dit project, zie docs/product.md
// ============================================================

// ---------- Geluid ----------
#define VOLUME         40     // 0 tot en met 100. Begin laag! Ook met de opdracht "volume 40"
#define TOON_AAN       2      // vooraf: 0 = geen toon, 1 = kazerne-alarm, 2 = riedeltje (bij het regionale proefalarm altijd 4 piepjes)
#define HERHALEN       2      // zo vaak wordt een melding voorgelezen

// ---------- Versterker (12V via de print, pin 2) ----------
#define VERSTERKER          1     // 1 = alleen aan bij een melding, 0 = altijd aan
#define VERSTERKER_START_MS 1500  // zo lang heeft hij nodig om op te starten. Mis je het begin: hoger
#define VERSTERKER_NA_SEC   5     // zo lang blijft hij aan na het spreken

// ---------- IN/UIT 1 en 2 (pin 7 en pin 0) ----------
// Uitgang: 0 = alleen met de opdracht uit1 / uit2, 1 = bij elke melding, 2 = zolang hij spreekt
//          Voor een relais- of MOSFET-module die "hoog-actief" is en 3,3V begrijpt.
// Ingang:  3 = knop (tussen de pin en 3V3) of sensor met 3,3V-signaal. NOOIT 5V op de pin.
//          De stand gaat naar MQTT: esp/status/<APPARAAT>/in1 en /in2, "aan" of "uit".
#define INUIT_1          1
#define INUIT_2          2
#define UITGANG_SECONDEN 15   // zo lang gaan ze aan bij keuze 1
