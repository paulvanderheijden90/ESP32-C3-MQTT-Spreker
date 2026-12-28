// ============================================================
// algemeen.h - gedeelde code van de P2000-projecten op een ESP32-C3
//
// Dit bestand, bijwerken.h en mqtt_ca.h zijn in alle projecten precies gelijk: Spreker, Lichtkrant
// Groot en Lichtkrant Klein. Pas ze niet in 1 project aan. Verander je iets, verhoog dan
// ALGEMEEN_VERSIE en kopieer ze naar alle drie.
//
// Hierin: instellingen, logboek, klok, wifi, ontvangst via MQTT en ntfy, opdrachten, lichtsensor,
// LED 1, LED 2 en interne led, IN/UIT 1 en 2, de schermen, en de bewaking die het bordje herstart als het
// vastloopt. Uitleg: docs/verbinding.md
//
// De sketch zet eerst zijn eigen waarden en haalt dan dit bestand op:
//   PROJECT, VERSIE en UPDATE_REPO                  verplicht
//   MQTT_BUFFER, NTFY_SINDS, HEEFT_INUIT, UPDATE_PAUZE_MS   naar keuze
// en maakt zelf de functies die hieronder bij "Eigen deel" staan.
// ============================================================
#pragma once

#define ALGEMEEN_VERSIE "1.0.2"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebSocketsClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <esp_rom_gpio.h>
#include <soc/gpio_sig_map.h>
#include <stdarg.h>
#include <esp_system.h>
#include <esp_sntp.h>
#include <esp_task_wdt.h>
#include <sys/time.h>
#include "mqtt_ca.h"

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "Zet in de Arduino IDE bij Boards Manager esp32 (Espressif) op versie 3.3 of hoger"
#endif
#ifndef CONFIG_IDF_TARGET_ESP32C3
#error "Kies in de Arduino IDE het bord ESP32C3 Dev Module"
#endif
#if !defined(PROJECT) || !defined(VERSIE) || !defined(UPDATE_REPO)
#error "PROJECT, VERSIE en UPDATE_REPO moeten boven #include algemeen.h staan"
#endif
#ifndef MQTT_BUFFER            // grootste MQTT-bericht, in bytes
#define MQTT_BUFFER 4096
#endif
#ifndef NTFY_SINDS             // bijvoorbeeld "?since=1m": ook wat net gemist is
#define NTFY_SINDS ""
#endif
#ifndef UPDATE_PAUZE_MS        // zo lang stopt een update om de 10%, om het percentage te laten zien
#define UPDATE_PAUZE_MS 0
#endif
#ifndef HEEFT_INUIT            // 1 = IN/UIT 1 en 2 op pin 7 en 0
#define HEEFT_INUIT 0
#endif

// ---------- Instellingen ----------
// geheim.h (wifi en logins) staat alleen op je eigen computer en in de prive-repo.
// Met geheim.h, dus via USB: alles uit geheim.h en config.h wordt in het bordje bewaard.
// Zonder geheim.h, dus een update van GitHub: het bordje gebruikt wat het bewaard heeft.
#if __has_include("geheim.h")
#include "geheim.h"
#define VIA_USB true
#else
#define VIA_USB false
#define WIFI_SSID     ""
#define WIFI_PASSWORD ""
#define APPARAAT      "onbekend"
#define MQTT_HOST     ""
#define MQTT_USER     ""
#define MQTT_PASS     ""
#define NTFY_TOPIC    ""
#endif
#include "config.h"
#ifndef SCHERM                 // een oudere config.h
#define SCHERM 1
#endif
#ifndef SCHERM_EXTERN
#define SCHERM_EXTERN 2
#endif

struct Instelling {
  static inline Instelling* eerste = nullptr;
  const char* naam;                              // hoogstens 15 tekens
  int* getal;                                    // een getal...
  char* tekst;                                   // ...of een tekst
  int laag, hoog;                                // grenzen, bij een tekst is hoog de lengte
  Instelling* volgende;
  Instelling(const char* n, int* g, char* t, int l, int h) : naam(n), getal(g), tekst(t), laag(l), hoog(h), volgende(eerste) { eerste = this; }
};
#define GETAL(var, NAAM, laag, hoog) \
  static_assert((NAAM) >= (laag) && (NAAM) <= (hoog), #NAAM " in config.h moet " #laag " tot en met " #hoog " zijn"); \
  static_assert(sizeof(#var) <= 16, #var " is te lang"); \
  int var = NAAM; \
  Instelling instel_##var(#var, &var, nullptr, laag, hoog);
#define TEKST(var, NAAM, lengte) \
  static_assert(sizeof(NAAM) <= (lengte) + 1, #NAAM " in geheim.h is te lang"); \
  char var[(lengte) + 1] = NAAM; \
  Instelling instel_##var(#var, nullptr, var, 0, (lengte) + 1);

TEKST(wifiNaam,  WIFI_SSID,     32)
TEKST(wifiPass,  WIFI_PASSWORD, 64)
TEKST(apparaat,  APPARAAT,      30)
TEKST(mqttHost,  MQTT_HOST,     80)
TEKST(mqttUser,  MQTT_USER,     64)
TEKST(mqttPass,  MQTT_PASS,     64)
TEKST(ntfyTopic, NTFY_TOPIC,    64)
GETAL(updateAan,   UPDATE_AAN,  0, 1)
GETAL(mqttLog,     MQTT_LOG,    0, 1)
GETAL(ntfyAan,     NTFY_AAN,    0, 1)
GETAL(maxOudSec,   MAX_OUD_SEC, 10, 3600)
GETAL(lichtsensor, LICHTSENSOR, 0, 1)
GETAL(ldrLicht,    LDR_LICHT,   0, 4095)
GETAL(ldrDonker,   LDR_DONKER,  0, 4095)
GETAL(donkerSec,   DONKER_SEC,  1, 3600)
GETAL(scherm,       SCHERM,        0, 3)
GETAL(schermExtern, SCHERM_EXTERN, 0, 3)
static_assert(LDR_DONKER < LDR_LICHT, "LDR_DONKER in config.h moet lager zijn dan LDR_LICHT");
#if HEEFT_INUIT
GETAL(inUit1, INUIT_1, 0, 3)   // 0 = uitgang met opdracht, 1 = bij elke melding, 2 = eigen keuze van het project, 3 = ingang
GETAL(inUit2, INUIT_2, 0, 3)
GETAL(uitgangSec, UITGANG_SECONDEN, 1, 600)
#else
const int inUit1 = 0, inUit2 = 0, uitgangSec = 1;
#endif

bool instellingenOk = true;

void instellingenLaden() {                       // vooraan in setup(), voor alles wat een instelling gebruikt
  Preferences p;
  bool open = p.begin("instellingen", false);
  instellingenOk = open && (VIA_USB || p.isKey("wifiNaam"));
  for (Instelling* i = Instelling::eerste; i && open; i = i->volgende) {
    bool er = p.isKey(i->naam);
    if (i->getal) {
      int w = er ? p.getInt(i->naam) : 0;
      if (!VIA_USB) { if (er) *i->getal = constrain(w, i->laag, i->hoog); }   // nieuw in deze versie: standaard
      else if (!er || w != *i->getal) instellingenOk &= p.putInt(i->naam, *i->getal) > 0;
    } else {
      String w = er ? p.getString(i->naam) : String();
      if (!VIA_USB) { if (er) strlcpy(i->tekst, w.c_str(), i->hoog); }
      else if (!er || w != i->tekst) { p.putString(i->naam, i->tekst); instellingenOk &= p.getString(i->naam, "?") == i->tekst; }
    }
  }
}

// Seriele monitor altijd via de USB-poort van de C3, ook als in de Arduino IDE
// "USB CDC On Boot" op Disabled staat (dan gaat Serial naar GPIO 21, niet naar USB).
#if ARDUINO_USB_CDC_ON_BOOT
#define MON Serial
#else
HWCDC usbMonitor;
#define MON usbMonitor
#endif

// ---------- Eigen deel: deze functies maakt elk project zelf ----------
bool eigenAbonneren();                                          // mqtt.subscribe van de eigen kanalen, true = gelukt
bool eigenMqttDirect(const char* topic, const uint8_t* data, size_t len);   // grote berichten meteen verwerken (in mqttTaak), true = verwerkt
void eigenMqtt(const String& topic, const String& inhoud, bool vers);       // MQTT-bericht, in loop()
void eigenNtfy(JsonDocument& bericht);                          // ntfy-bericht, in loop()
void eigenNtfyStap();                                           // steeds, in ntfyTaak
void eigenLicht();                                              // het is net licht of donker geworden, zie "licht"
void eigenStatus();                                             // extra regels bij "status"
void eigenInfo();                                               // extra regels bij "info"
bool eigenOpdracht(const String& opdracht, const String& rest); // opdracht van het project, "help" toont de eigen lijst. true = bekend
bool eigenBezig();                                              // er loopt een melding: nu niet bijwerken

// ---------- Vaste instellingen ----------
bool mqttAan = false;                                            // er is een MQTT_HOST ingevuld
const uint16_t MQTT_POORT = 8883;                                // TLS
#define NTFY_HOST "ntfy.sh"
char mqttStatus[48], mqttCmd[48], mqttIn[2][48];   // kanalen van dit bordje, zie kanalenMaken()

const int PIN_LED1 = 1, PIN_LED2 = 20;            // LED 1 = MQTT, LED 2 = ntfy
const int PIN_LED_INTERN = 8;                     // actief laag
const int PIN_LDR = 3;
const int PIN_SDA = 5, PIN_SCL = 6;               // OLED
const int PIN_UIT[2] = { 7, 0 };                  // IN/UIT 1 en 2, aan = 3,3V
int uitBij[2] = { 0, 0 };                         // wat doen ze, zie INUIT_1 en INUIT_2
const int INGANG = 3;

const uint32_t INGANG_MS   = 50;      // ingang: zo lang moet de stand gelijk blijven (contactdender)
const uint32_t KNIPPER_MS  = 10000;   // stroboscoop bij elk bericht
const uint32_t TEST_MS     = 1800;    // testoproep: 3 trage flitsen van 300 ms
const uint32_t MONITOR_MS  = 60000;   // seriele monitor: zo vaak een statusregel
const uint32_t WIFI_MS     = 120000;  // zo lang geen wifi: zelf opnieuw verbinden
const int      NET_MAX     = 40;      // berichten die nog verwerkt moeten worden
const uint32_t VAST_SEC    = 30;      // loop() staat zo lang stil: herstart (watchdog)
const uint32_t TAAK_VAST_MS = 300000; // mqttTaak of ntfyTaak zo lang zonder teken van leven: herstart
const uint32_t ALLES_WEG_MS = 3600000; // zo lang geen enkele verbinding: herstart

// ---------- Status ----------
WebSocketsClient ws;            // alleen gebruiken in ntfyTaak
WiFiClientSecure mqttNet;
PubSubClient mqtt(mqttNet);     // alleen gebruiken in mqttTaak

struct NetIn { String topic, inhoud; bool vers; };
QueueHandle_t netRij = nullptr; // berichten van mqttTaak en ntfyTaak naar loop()
QueueHandle_t logRij = nullptr; // logregels voor MQTT, mqttTaak verstuurt ze
volatile bool mqttOk = false, ntfyOk = false, licht = true;
volatile uint32_t nIp = 0;            // zo vaak een IP-adres gekregen
volatile bool logAlleenUsb = false;   // de vaste statusregels van elke minuut niet via MQTT
volatile int mqttFout = 0;
volatile uint32_t mqttSinds = 0, nMqttVerbonden = 0, nMqttMislukt = 0;
volatile uint32_t ntfySinds = 0, nNtfyVerbonden = 0, nNtfyMislukt = 0;
uint32_t nKeepalive = 0, nJsonFout = 0;
volatile uint32_t nWifiWeg = 0, nVol = 0;
volatile uint32_t mqttLeeft = 0, ntfyLeeft = 0;   // laatste teken van leven van de taken
int ldrWaarde = -1;

// bijwerken, zie bijwerken.h
volatile bool updateBezig = true;                // MQTT en ntfy wachten zolang dit true is
volatile bool updateWens = false;                // zo snel mogelijk kijken
volatile int  updateProcent = -1;                // 0..100 tijdens het ophalen
volatile bool updatePauze = false;               // even niet schrijven, dan kan het beeld veilig aan
char updateNieuw[16] = "";                       // de versie die hij ophaalt
volatile bool mqttRust = true, ntfyRust = true;  // de netwerktaken staan stil

volatile uint32_t knipperTot = 0, testTot = 0;   // tot dan flitsen de leds
bool ledFlits = false;                     // de leds zijn nu aan door een flits
volatile uint32_t uitTot[2] = {0, 0};      // tot dan is uitgang 1 of 2 aan
volatile bool nachtActief = false;          // wat nu aan is mag in het donker aan blijven
volatile bool uitVast[2] = {false, false}; // uitgang blijft aan zolang dit true is
volatile bool inAan[2] = {false, false};   // stand van ingang 1 en 2
volatile bool inMelden[2] = {false, false}; // stand moet nog naar MQTT

bool nogBezig(uint32_t tot) { return (int32_t)(tot - millis()) > 0; }

// ---------- Klok ----------
const long KLOK_MIN = 1700000000;       // daarvoor is de klok nog niet gezet
volatile bool ntpOk = false;            // tijd via internet (NTP) gekregen, daarna ongeveer elk uur vanzelf opnieuw
bool klokOk() { return time(nullptr) > KLOK_MIN; }
void ntpGezet(struct timeval*) { ntpOk = true; }

// Reserve als een netwerk NTP blokkeert: klok gelijk zetten met de tijd van een bericht.
void klokUitBericht(long tijd) {
  if (ntpOk || tijd <= KLOK_MIN) return;
  struct timeval tv = {};
  tv.tv_sec = tijd;
  settimeofday(&tv, nullptr);
}

String klok(time_t t) {
  char buf[8];
  struct tm tm;
  localtime_r(&t, &tm);
  strftime(buf, sizeof(buf), "%H:%M", &tm);
  return buf;
}

// ---------- Logboek: regel met klok, looptijd en groep, naar USB en MQTT ----------
String duur(uint32_t ms) {
  uint32_t s = ms / 1000;
  char buf[24];
  if (s >= 86400) snprintf(buf, sizeof(buf), "%lud %02lu:%02lu:%02lu", s / 86400, s / 3600 % 24, s / 60 % 60, s % 60);
  else snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", s / 3600, s / 60 % 60, s % 60);
  return buf;
}

void logf(const char* groep, const char* fmt, ...) {
  char tekst[512];
  va_list a;
  va_start(a, fmt);
  vsnprintf(tekst, sizeof(tekst), fmt, a);
  va_end(a);
  char tijd[12] = "--:--:--";
  if (klokOk()) {
    time_t t = time(nullptr);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(tijd, sizeof(tijd), "%H:%M:%S", &tm);
  }
  char regel[600];
  snprintf(regel, sizeof(regel), "%s +%s [%-7s] %s", tijd, duur(millis()).c_str(), groep, tekst);
  MON.println(regel);
  // Alleen als er verbinding en genoeg geheugen is. Rij vol: regel vervalt, wachten mag hier niet.
  if (mqttLog && logRij && mqttOk && !logAlleenUsb && ESP.getFreeHeap() > 25000) {
    String* s = new String(regel);
    if (xQueueSend(logRij, &s, 0) != pdTRUE) delete s;
  }
}

const char* resetReden() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "stroom aan";
    case ESP_RST_SW:       return "herstart door software";
    case ESP_RST_PANIC:    return "crash (panic)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "watchdog";
    case ESP_RST_BROWNOUT: return "te lage spanning (brownout)";
    case ESP_RST_DEEPSLEEP:return "uit deep sleep";
    case ESP_RST_EXT:      return "resetknop";
    default:               return "onbekend";
  }
}

// ---------- Berichten naar loop() ----------
void naarLoop(const char* topic, const uint8_t* data, size_t len, bool vers) {
  if (ESP.getMaxAllocHeap() < len + 8192) {    // te weinig geheugen: liever 1 bericht kwijt dan een crash
    nVol = nVol + 1;
    return;
  }
  NetIn* in = new NetIn;
  in->topic = topic;
  in->inhoud.reserve(len);
  for (size_t i = 0; i < len; i++) in->inhoud += (char)data[i];
  in->vers = vers;
  if (xQueueSend(netRij, &in, pdMS_TO_TICKS(1000)) != pdTRUE) {
    nVol = nVol + 1;
    delete in;
  }
}

// ---------- ntfy ----------
void wsEvent(WStype_t type, uint8_t* data, size_t len) {
  if (type == WStype_CONNECTED) {
    ntfyOk = true;
    nNtfyVerbonden = nNtfyVerbonden + 1;
    ntfySinds = millis();
    logf("NTFY", "verbonden met " NTFY_HOST " (verbinding %lu)", (unsigned long)nNtfyVerbonden);
  } else if (type == WStype_DISCONNECTED) {
    if (ntfyOk) logf("NTFY", "verbinding verbroken na %s, opnieuw over 5 s", duur(millis() - ntfySinds).c_str());
    else {
      nNtfyMislukt = nNtfyMislukt + 1;
      logf("NTFY", "verbinden mislukt (poging %lu), opnieuw over 5 s", (unsigned long)nNtfyMislukt);
    }
    ntfyOk = false;
  } else if (type == WStype_ERROR) {
    logf("NTFY", "fout: %.*s", (int)len, (const char*)data);
  } else if (type == WStype_TEXT) {
    naarLoop("ntfy", data, len, true);
  }
}

void ntfyStart() { ws.beginSSL(NTFY_HOST, 443, (String("/") + ntfyTopic + "/ws" NTFY_SINDS).c_str()); }

// Eigen taak: is ntfy niet bereikbaar, dan duurt elke poging tot 5 s. In loop() stond de rest dan stil.
void ntfyTaak(void*) {
  for (;;) {
    ntfyLeeft = millis();
    ntfyRust = false;
    if (updateBezig) {                           // plaats maken voor de update
      if (ws.isConnected()) ws.disconnect();
      ntfyOk = false;
      ntfyRust = true;
      delay(100);
    } else if (WiFi.status() == WL_CONNECTED) {
      ws.loop();
      eigenNtfyStap();
    } else {
      ntfyOk = false;
    }
    delay(10);
  }
}

void ntfyVerwerk(const String& inhoud) {
  JsonDocument doc;
  DeserializationError fout = deserializeJson(doc, inhoud);
  if (fout) {
    nJsonFout++;
    logf("NTFY", "onleesbaar bericht (%s): %.200s", fout.c_str(), inhoud.c_str());
    return;
  }
  String event = doc["event"] | "?";
  if (event == "message") eigenNtfy(doc);
  else if (event == "keepalive") nKeepalive++;
  else logf("NTFY", "event %s", event.c_str());
}

// ---------- MQTT ----------
// Verbinden met TLS kan seconden duren. Dat gebeurt daarom in een eigen taak, zodat de rest
// blijft lopen. De berichten gaan via een wachtrij naar loop().
void mqttOntvangen(char* topic, byte* data, unsigned int len) {
  if (eigenMqttDirect(topic, data, len)) return;
  naarLoop(topic, data, len, millis() - mqttSinds > 2000);   // vlak na het verbinden: bewaard (retained) bericht
}

void mqttTaak(void*) {
  char id[40];
  snprintf(id, sizeof(id), "%s-%08lx", apparaat, (unsigned long)(ESP.getEfuseMac() >> 16));
  uint32_t wacht = 5000;
  for (;;) {
    mqttLeeft = millis();
    mqttRust = false;
    if (updateBezig) {                           // plaats maken voor de update
      if (mqttOk) {
        mqtt.publish(mqttStatus, "offline", true);
        mqtt.disconnect();
      }
      mqttNet.stop();
      mqttOk = false;
      mqttRust = true;
      delay(100);
    } else if (WiFi.status() != WL_CONNECTED) {
      mqttOk = false;
      delay(500);
    } else if (mqtt.connected()) {
      mqtt.loop();
      String* regel;
      for (int i = 0; i < 4 && logRij && xQueueReceive(logRij, &regel, 0) == pdTRUE; i++) {
        mqtt.publish(mqttStatus, regel->c_str(), false);   // niet bewaren: op de broker blijft online of offline staan
        delete regel;
      }
      for (int i = 0; i < 2; i++) if (inMelden[i]) {
        inMelden[i] = false;                   // eerst wissen: verandert hij nu, dan gaat hij nog een keer
        if (!mqtt.publish(mqttIn[i], inAan[i] ? "aan" : "uit", true)) inMelden[i] = true;
      }
      delay(2);
    } else {
      mqttOk = false;
      if (mqtt.connect(id, mqttUser, mqttPass, mqttStatus, 1, true, "offline")) {
        mqttSinds = millis();
        mqtt.publish(mqttStatus, "online", true);
        if (eigenAbonneren() && mqtt.subscribe(mqttCmd, 1)) {
          for (int i = 0; i < 2; i++) if (HEEFT_INUIT && uitBij[i] == INGANG) inMelden[i] = true;   // huidige stand sturen
          nMqttVerbonden = nMqttVerbonden + 1;
          mqttOk = true;
          wacht = 5000;
          continue;
        }
      }
      mqttFout = mqtt.state();
      nMqttMislukt = nMqttMislukt + 1;
      mqttNet.stop();
      for (uint32_t t = millis(); millis() - t < wacht && !updateBezig; delay(100)) {}
      wacht = wacht >= 30000 ? 60000 : wacht * 2;
    }
  }
}

void opdrachtVerwerk(String regel);

void netStap() {                               // meldingen in het logboek en de wachtrij leegmaken
  static bool vorigeOk = false;
  static uint32_t vorigeMislukt = 0, sinds = 0;
  if (mqttOk != vorigeOk) {
    vorigeOk = mqttOk;
    if (vorigeOk) {
      sinds = millis();
      logf("MQTT", "verbonden met %s als %s (verbinding %lu)", mqttHost, mqttUser, (unsigned long)nMqttVerbonden);
    } else {
      logf("MQTT", "verbinding verbroken na %s", duur(millis() - sinds).c_str());
    }
  }
  if (nMqttMislukt != vorigeMislukt) {
    vorigeMislukt = nMqttMislukt;
    int f = mqttFout;
    logf("MQTT", "verbinden mislukt (poging %lu): code %d, %s", (unsigned long)vorigeMislukt, f,
         f == 4 || f == 5 ? "gebruikersnaam of wachtwoord klopt niet"
         : f == -2 ? "broker niet bereikbaar (adres, poort 8883 of certificaat)"
         : f == -4 ? "geen antwoord van de broker" : "zie PubSubClient state()");
  }
  NetIn* in;
  while (xQueueReceive(netRij, &in, 0) == pdTRUE) {
    if (in->topic == "ntfy") ntfyVerwerk(in->inhoud);
    else if (in->topic == mqttCmd) {
      if (in->vers) opdrachtVerwerk(in->inhoud);
      else logf("MQTT", "bewaarde opdracht overgeslagen: %s", in->inhoud.c_str());
    }
    else eigenMqtt(in->topic, in->inhoud, in->vers);
    delete in;
  }
}

// ---------- Wifi ----------
void wifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      logf("WIFI", "verbonden met %s, kanaal %d", WiFi.SSID().c_str(), WiFi.channel());
      break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      nIp = nIp + 1;
      logf("WIFI", "IP %s, gateway %s, DNS %s, signaal %d dBm, router %s",
           WiFi.localIP().toString().c_str(), WiFi.gatewayIP().toString().c_str(),
           WiFi.dnsIP().toString().c_str(), WiFi.RSSI(), WiFi.BSSIDstr().c_str());
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      nWifiWeg = nWifiWeg + 1;
      logf("WIFI", "verbinding weg (reden %d), opnieuw verbinden", info.wifi_sta_disconnected.reason);
      break;
    default:
      break;
  }
}

void wifiStap() {                              // komt de wifi niet vanzelf terug: zelf opnieuw beginnen
  static uint32_t sinds = 0;
  if (WiFi.status() == WL_CONNECTED) { sinds = millis(); return; }
  if (millis() - sinds < WIFI_MS) return;
  sinds = millis();
  logf("WIFI", "al %lu s geen verbinding met %s, opnieuw beginnen", (unsigned long)(WIFI_MS / 1000), wifiNaam);
  WiFi.disconnect();
  WiFi.begin(wifiNaam, wifiPass);
}

// ---------- Bewaking ----------
void herstart(const char* reden) {
  logf("BEWAKING", "%s, herstart", reden);
  delay(300);
  MON.flush();
  ESP.restart();
}

// De watchdog bewaakt loop() zelf. Hier: hangt een netwerktaak, of komt er een uur lang geen
// enkele verbinding, dan begint het bordje opnieuw. De klok loopt bij zo'n herstart door.
void bewakingStap() {
  static uint32_t contact = 0;
  uint32_t nu = millis();
  if (mqttOk || ntfyOk || (!mqttAan && !ntfyAan)) contact = nu;
  if (mqttAan && (int32_t)(nu - mqttLeeft) > (int32_t)TAAK_VAST_MS) herstart("MQTT-taak staat stil");
  if (ntfyAan && (int32_t)(nu - ntfyLeeft) > (int32_t)TAAK_VAST_MS) herstart("ntfy-taak staat stil");
  if (nu - contact > ALLES_WEG_MS) herstart("een uur geen MQTT en geen ntfy");
}

void watchdogStart() {
  esp_task_wdt_config_t w = {};
  w.timeout_ms = VAST_SEC * 1000;
  w.trigger_panic = true;                      // herstarten, niet alleen melden
  if (esp_task_wdt_reconfigure(&w) != ESP_OK && esp_task_wdt_init(&w) != ESP_OK) logf("BEWAKING", "FOUT: watchdog start niet");
  enableLoopWDT();
}

#include "bijwerken.h"

// ---------- Schermen ----------
// Beide schermen zitten op pin 5 en 6 en hebben hetzelfde adres. Toch werken ze los van elkaar: op de
// print is het externe scherm gekruist aangesloten, SCL op pin 5 en SDA op pin 6. Een scherm met
// gekruiste draden ziet nooit zijn eigen adres en doet niets. schermKies() ruilt SDA en SCL om.
struct Scherm { U8G2* u; bool groot, kruis; int x, breed; };   // groot = 128 x 64, x en breed: lopende tekst
Scherm schermen[2];
int nSchermen = 0;

void schermKruis(bool kruis) {                   // alleen tussen twee berichten, dan zijn beide lijnen hoog
  static bool nu = false;                        // zoals Wire.begin() ze zet
  if (nu == kruis) return;
  nu = kruis;
  int sda = kruis ? PIN_SCL : PIN_SDA, scl = kruis ? PIN_SDA : PIN_SCL;
  esp_rom_gpio_connect_out_signal(sda, I2CEXT0_SDA_OUT_IDX, false, false);
  esp_rom_gpio_connect_out_signal(scl, I2CEXT0_SCL_OUT_IDX, false, false);
  esp_rom_gpio_connect_in_signal(sda, I2CEXT0_SDA_IN_IDX, false);
  esp_rom_gpio_connect_in_signal(scl, I2CEXT0_SCL_IN_IDX, false);
}

U8G2* schermKies(int i) {                        // vanaf nu gaat alles naar scherm i
  schermKruis(schermen[i].kruis);
  return schermen[i].u;
}

// Een scherm dat bij een herstart midden in een bericht zat, kan een lijn laag houden: klok het los.
void schermLos(int sda, int scl) {
  for (int p : { sda, scl }) { pinMode(p, OUTPUT_OPEN_DRAIN | PULLUP); digitalWrite(p, HIGH); }
  delayMicroseconds(50);
  for (int i = 0; i < 9 && digitalRead(sda) == LOW; i++) {
    digitalWrite(scl, LOW);
    delayMicroseconds(10);
    digitalWrite(scl, HIGH);
    delayMicroseconds(10);
  }
}

void schermZoek(int soort, bool kruis) {         // 1 = 0,42" van de C3, 2 = 0,96" (SSD1306), 3 = 1,3" (SH1106)
  if (!soort) return;
  schermKruis(kruis);
  int adres = 0;
  for (int a : { 0x3C, 0x3D }) {
    if (adres) break;
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) adres = a;
  }
  if (!adres) return;
  Scherm& s = schermen[nSchermen++];
  if (soort == 1) s.u = new U8G2_SSD1306_72X40_ER_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
  else if (soort == 2) s.u = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
  else s.u = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
  s.groot = soort > 1;
  s.kruis = kruis;
  s.x = s.breed = 0;
  s.u->setI2CAddress(adres << 1);
  s.u->begin();                                  // Wire loopt al, dit verandert de pinnen niet
  s.u->setContrast(255);
  logf("START", "%s gevonden: %s", kruis ? "extern scherm" : "scherm",
       soort == 1 ? "0,42 inch van de C3" : soort == 2 ? "0,96 inch (SSD1306)" : "1,3 inch (SH1106)");
}

void schermenStart() {
  schermLos(PIN_SDA, PIN_SCL);
  schermLos(PIN_SCL, PIN_SDA);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setTimeOut(50);
  schermZoek(scherm, false);
  schermZoek(schermExtern, true);
  if (!nSchermen) logf("START", scherm || schermExtern ? "geen OLED gevonden, de rest werkt gewoon door" : "zonder OLED");
}

// Rechtsboven op het scherm. Een vraagteken: nieuwe versie op proef, zet hem nog niet uit.
const char* versieTekst() { return updateOpProef ? VERSIE "?" : VERSIE; }

// ---------- Lichtsensor ----------
int ldrLees() {
  long som = 0;
  for (int i = 0; i < 10; i++) som += analogRead(PIN_LDR);
  return som / 10;
}

void lichtMeten() {
  static uint32_t vorige = 0;
  static int teller = donkerSec;              // eerste meting na het opstarten telt meteen
  static bool gemeld = false;                 // "het wordt donker" staat al in het logboek
  if (!lichtsensor || millis() - vorige < 1000) return;
  if (ledFlits) return;                       // niet meten tijdens een flits van de leds
  vorige = millis();
  int waarde = ldrLees();
  ldrWaarde = waarde;
  bool wil = licht ? waarde >= ldrDonker : waarde > ldrLicht;
  teller = (wil == licht) ? 0 : teller + 1;
  // Donker meteen melden, uitgaan pas na donkerSec. Rond de grens niet elke seconde een regel.
  if (licht && !wil && teller < donkerSec && !gemeld) {
    gemeld = true;
    logf("LICHT", "het wordt donker (waarde %d), pas na %d s donker gaat hij uit", waarde, donkerSec);
  } else if (licht && gemeld && waarde > ldrLicht) {
    gemeld = false;
    logf("LICHT", "het is weer licht (waarde %d), hij blijft aan", waarde);
  }
  if (teller == 0 || (!wil && teller < donkerSec)) return;   // licht: meteen aan, donker: pas na donkerSec uit
  teller = 0;
  gemeld = false;
  licht = wil;
  logf("LICHT", "%s (waarde %d)", licht ? "het is licht" : "het is donker", waarde);
  if (!licht && !nachtActief) for (int i = 0; i < 2; i++) uitTot[i] = millis();
  eigenLicht();
}

// ---------- IN/UIT 1 en 2 ----------
void inUitStart() {
  uitBij[0] = inUit1;
  uitBij[1] = inUit2;
  if (!HEEFT_INUIT) return;
  for (int i = 0; i < 2; i++) {
    if (uitBij[i] == INGANG) { pinMode(PIN_UIT[i], INPUT_PULLDOWN); continue; }
    digitalWrite(PIN_UIT[i], LOW);
    pinMode(PIN_UIT[i], OUTPUT);
  }
}

void inUitStap() {
  static bool laatst[2] = {false, false};
  static uint32_t sinds[2] = {0, 0};
  if (!HEEFT_INUIT) return;
  for (int i = 0; i < 2; i++) {
    if (uitBij[i] != INGANG) {
      bool aan = nogBezig(uitTot[i]) || uitVast[i];
      digitalWrite(PIN_UIT[i], aan ? HIGH : LOW);
      if (aan != laatst[i]) logf("UITGANG", "%d %s", i + 1, aan ? "aan" : "uit");
      laatst[i] = aan;
      continue;
    }
    bool nu = digitalRead(PIN_UIT[i]) == HIGH;
    if (nu != laatst[i]) { laatst[i] = nu; sinds[i] = millis(); }
    if (nu == inAan[i] || millis() - sinds[i] < INGANG_MS) continue;
    inAan[i] = nu;
    inMelden[i] = true;
    logf("INGANG", "%d %s", i + 1, nu ? "aan" : "uit");
  }
}

// ---------- LED 1 = MQTT, LED 2 = ntfy, interne led = zelfde als LED 1 ----------
void ledStap() {
  uint32_t fase = millis() % 600;              // stroboscoop: 2 korte flitsen, dan pauze
  bool knipper = (nogBezig(knipperTot) && (fase < 60 || (fase >= 150 && fase < 210)))
              || (nogBezig(testTot) && ((testTot - millis()) / 300) % 2 == 1);
  bool led1 = mqttOk, led2 = ntfyOk;           // basis uit, aan bij verbinding met de server
  if (nogBezig(knipperTot) || nogBezig(testTot)) led1 = led2 = knipper;          // bericht gaat voor
  else if (updateProcent >= 0) led2 = !(led1 = millis() % 500 < 250);            // update: om en om
  else if (WiFi.status() != WL_CONNECTED) led1 = led2 = millis() % 1000 < 500;   // geen wifi
  digitalWrite(PIN_LED1, led1 ? HIGH : LOW);
  digitalWrite(PIN_LED2, led2 ? HIGH : LOW);
  digitalWrite(PIN_LED_INTERN, led1 ? LOW : HIGH);   // ook te zien als de ESP los draait
  ledFlits = knipper;
}

// ---------- Status en opdrachten, via USB en MQTT ----------
void monitorStatus() {
  logf("MONITOR", "==== status ====");
  logf("MONITOR", "looptijd %s, vrij geheugen %lu bytes (laagste %lu)", duur(millis()).c_str(),
       (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap());
  if (WiFi.status() == WL_CONNECTED)
    logf("MONITOR", "wifi %s, IP %s, signaal %d dBm, %lu keer weg geweest", WiFi.SSID().c_str(),
         WiFi.localIP().toString().c_str(), WiFi.RSSI(), (unsigned long)nWifiWeg);
  else
    logf("MONITOR", "wifi niet verbonden (status %d), %lu keer weg geweest", WiFi.status(), (unsigned long)nWifiWeg);
  if (mqttAan)
    logf("MONITOR", "mqtt %s, %lu keer verbonden, %lu pogingen mislukt",
         mqttOk ? ("verbonden sinds " + duur(millis() - mqttSinds)).c_str() : "niet verbonden",
         (unsigned long)nMqttVerbonden, (unsigned long)nMqttMislukt);
  else
    logf("MONITOR", "mqtt uit (geen MQTT_HOST)");
  logf("MONITOR", "ntfy %s, %lu keer verbonden, %lu pogingen mislukt, %lu keepalives",
       !ntfyAan ? "uit" : ntfyOk ? ("verbonden sinds " + duur(millis() - ntfySinds)).c_str() : "niet verbonden",
       (unsigned long)nNtfyVerbonden, (unsigned long)nNtfyMislukt, (unsigned long)nKeepalive);
  logf("MONITOR", "klok %s, licht %s%s, led %s", !klokOk() ? "nog niet gezet" : ntpOk ? "ok (NTP)" : "ok (uit bericht)",
       lichtsensor ? (licht ? "aan" : "donker") : "sensor uit",
       ldrWaarde >= 0 ? (" (LDR " + String(ldrWaarde) + ")").c_str() : "",
       nogBezig(testTot) ? "testflitsen" : nogBezig(knipperTot) ? "stroboscoop" : "uit");
  logf("MONITOR", "update: %s%s", updateUitslag, updateGekeken ? (", gekeken " + duur(millis() - updateGekeken) + " geleden").c_str() : "");
  if (nVol) logf("MONITOR", "%lu berichten vervallen (geheugen of wachtrij vol)", (unsigned long)nVol);
  eigenStatus();
}

void monitorInfo() {
  logf("INFO", PROJECT " versie " VERSIE ", algemeen versie " ALGEMEEN_VERSIE ", gebouwd " __DATE__ " " __TIME__);
  logf("INFO", "chip %s rev %d, %d kern(en), %lu MHz, flash %lu kB, MAC %s", ESP.getChipModel(),
       ESP.getChipRevision(), ESP.getChipCores(), (unsigned long)ESP.getCpuFreqMHz(),
       (unsigned long)(ESP.getFlashChipSize() / 1024), WiFi.macAddress().c_str());
  logf("INFO", "laatste start: %s", resetReden());
  logf("INFO", "mqtt %s, gebruiker %s, opdrachten op %s", mqttAan ? mqttHost : "uit", mqttAan ? mqttUser : "-", mqttCmd);
  logf("INFO", "ntfy %s, lichtsensor %s, instellingen %s", ntfyAan ? "aan" : "uit", lichtsensor ? "aan" : "uit",
       VIA_USB ? "uit config.h en geheim.h" : "bewaard in het bordje");
  if (HEEFT_INUIT)
    logf("INFO", "IN/UIT 1 = %d, IN/UIT 2 = %d, %lu s (zie config.h, 3 = ingang)", uitBij[0], uitBij[1],
         (unsigned long)uitgangSec);
  eigenInfo();
}

void opdrachtVerwerk(String regel) {
  regel.trim();
  if (regel.isEmpty()) return;
  int spatie = regel.indexOf(' ');
  String opdracht = spatie < 0 ? regel : regel.substring(0, spatie);
  String rest = spatie < 0 ? "" : regel.substring(spatie + 1);
  opdracht.toLowerCase();
  rest.trim();
  logf("OPDRACHT", "> %s", regel.c_str());
  if (opdracht == "status") monitorStatus();
  else if (opdracht == "info") monitorInfo();
  else if (HEEFT_INUIT && (opdracht == "uit1" || opdracht == "uit2")) {
    int i = opdracht == "uit1" ? 0 : 1;
    int sec = rest.length() ? constrain((int)rest.toInt(), 0, 600) : uitgangSec;
    if (uitBij[i] == INGANG) logf("OPDRACHT", "IN/UIT %d is een ingang (stand: %s)", i + 1, inAan[i] ? "aan" : "uit");
    else {
      uitTot[i] = millis() + sec * 1000UL;
      logf("OPDRACHT", "uitgang %d %s", i + 1, sec ? (String(sec) + " s aan").c_str() : "uit");
    }
  }
  else if (opdracht == "ldr") {
    int w = ldrLees();
    logf("OPDRACHT", "LDR %d van 4095: %s (licht boven %d, donker onder %d), sensor staat %s", w,
         w > ldrLicht ? "licht" : w < ldrDonker ? "donker" : "ertussenin", ldrLicht, ldrDonker,
         lichtsensor ? "aan" : "uit in config.h");
  }
  else if (opdracht == "update") {
    Preferences p;
    p.begin("update", false);
    p.clear();                                   // ook een versie die eerder mislukte
    updateWens = true;
    logf("OPDRACHT", "kijken op GitHub, MQTT en ntfy zijn even weg");
  }
  else if (opdracht == "herstart") herstart("opdracht");
  else if (opdracht == "help" || !eigenOpdracht(opdracht, rest)) {
    logf("OPDRACHT", "opdrachten:");
    logf("OPDRACHT", "  status          status nu tonen");
    logf("OPDRACHT", "  info            versies, chip en instellingen");
    logf("OPDRACHT", "  ldr             lichtsensor nu meten");
    logf("OPDRACHT", "  update          nu kijken of er een nieuwe versie is");
    if (HEEFT_INUIT) logf("OPDRACHT", "  uit1 <sec>      uitgang 1 aan (0 = uit), ook uit2");
    eigenOpdracht("help", "");
    logf("OPDRACHT", "  herstart        ESP32 opnieuw opstarten");
  }
}

void monitorStap() {
  static String regel;
  while (MON.available()) {
    char c = MON.read();
    if (c == '\n' || c == '\r') {
      if (regel.length()) opdrachtVerwerk(regel);
      regel = "";
    } else if (regel.length() < 200) {
      regel += c;
    }
  }

  static bool klokGemeld = false;
  static bool ntpGemeld = false;
  if (!klokGemeld && klokOk()) {
    klokGemeld = true;
    if (!ntpOk) logf("KLOK", "tijd gezet met een bericht, NTP nog niet gelukt (poort 123 geblokkeerd?)");
  }
  if (!ntpGemeld && ntpOk) {
    ntpGemeld = true;
    logf("KLOK", "tijd gezet via NTP");
  }

  static uint32_t vorige = 0;
  if (millis() - vorige >= MONITOR_MS) {
    vorige = millis();
    logAlleenUsb = true;
    monitorStatus();
    logAlleenUsb = false;
  }
}

// ---------- Aanroepen vanuit de sketch ----------
void kanalenMaken() {
  mqttAan = mqttHost[0] != 0;
  snprintf(mqttStatus, sizeof(mqttStatus), "esp/status/%s", apparaat);
  snprintf(mqttCmd, sizeof(mqttCmd), "esp/cmd/%s", apparaat);
  for (int i = 0; i < 2; i++) snprintf(mqttIn[i], sizeof(mqttIn[i]), "esp/status/%s/in%d", apparaat, i + 1);
}

void algemeenPinnen() {                        // helemaal vooraan in setup(): na een reset mag er niets blijven branden
  digitalWrite(PIN_LED_INTERN, HIGH);
  instellingenLaden();
  kanalenMaken();
  inUitStart();
  for (int p : { PIN_LED1, PIN_LED2, PIN_LED_INTERN }) pinMode(p, OUTPUT);
}

void algemeenMonitor() {                       // daarna: seriele monitor
  MON.begin(115200);
  for (uint32_t t = millis(); !MON && millis() - t < 3000; ) delay(10);   // max 3 s wachten op de monitor
  MON.println();
  logf("START", "==== " PROJECT " versie " VERSIE " (algemeen " ALGEMEEN_VERSIE ") ====");
  if (!instellingenOk) logf("START", "FOUT: %s", VIA_USB ? "instellingen bewaren mislukt, updates werken dan niet" : "geen instellingen in dit bordje, upload 1 keer via USB met geheim.h");
  monitorInfo();
  logf("START", "typ 'help' voor opdrachten");
}

void algemeenVerbinden() {                     // achteraan in setup(): wifi, klok, ntfy en MQTT
  bool taken = true;
  netRij = xQueueCreate(NET_MAX, sizeof(NetIn*));
  taken = netRij != nullptr;
  mqttLeeft = millis();
  ntfyLeeft = millis();
  if (!strcmp(wifiNaam, "JOUW_WIFI")) logf("START", "FOUT: vul je wifi en EMQX-login in geheim.h in");
  updateBegin();
  if (mqttAan && mqttLog) logRij = xQueueCreate(32, sizeof(String*));

  WiFi.onEvent(wifiEvent);
  WiFi.mode(WIFI_STA);
  logf("WIFI", "verbinden met %s...", wifiNaam);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifiNaam, wifiPass);
  sntp_set_time_sync_notification_cb(ntpGezet);
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org");   // klok, Nederlandse tijd

  if (ntfyAan) {
    ntfyStart();
    ws.onEvent(wsEvent);
    ws.setReconnectInterval(5000);
    ws.enableHeartbeat(25000, 5000, 2);
    taken = xTaskCreate(ntfyTaak, "ntfy", 12288, nullptr, 1, nullptr) == pdPASS && taken;
  }
  if (mqttAan) {
    mqttNet.setCACert(MQTT_CA);
    mqttNet.setHandshakeTimeout(15);           // seconden
    mqtt.setServer(mqttHost, MQTT_POORT);
    if (!mqtt.setBufferSize(MQTT_BUFFER)) logf("START", "FOUT: te weinig geheugen voor MQTT");
    mqtt.setKeepAlive(30);
    mqtt.setSocketTimeout(10);
    mqtt.setCallback(mqttOntvangen);
    taken = xTaskCreate(mqttTaak, "mqtt", 12288, nullptr, 1, nullptr) == pdPASS && taken;
  }
  if (!taken) {
    logf("START", "FOUT: te weinig geheugen om te starten, opnieuw over 10 s");
    delay(10000);
    ESP.restart();
  }
  watchdogStart();
}

void algemeenStap() {                          // steeds in loop()
  netStap();
  wifiStap();
  bewakingStap();
  updateStap();
  lichtMeten();
  monitorStap();
  // verlopen tijden meeschuiven: anders lijken ze na 25 dagen aanstaan opnieuw bezig
  for (volatile uint32_t* t : { &uitTot[0], &uitTot[1], &knipperTot, &testTot }) if (!nogBezig(*t)) *t = millis();
  inUitStap();
  ledStap();
}
