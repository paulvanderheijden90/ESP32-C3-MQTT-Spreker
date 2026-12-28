// ============================================================
// Spreker - ESP32-C3 met PCM5102 en geschakelde versterker
//
// Krijgt van de Pi het geluid van een melding via twee wegen tegelijk: MQTT
// (esp/cmd/spreker/audio) en ntfy (als bijlage). Wat het eerst compleet is wordt gespeeld,
// dezelfde melding via de andere weg niet meer. Alleen als het licht aan is (LDR).
// Bij een melding gaat de 12V van de versterker aan, na het spreken weer uit.
// Haalt bij elke start en als de wifi terugkomt zelf een nieuwe versie op van GitHub.
//
// PCM5102: BCK = 4, LCK = 21 (TX), DIN = 10, SCK aan GND, VIN aan 5V
// Versterker: GPIO 2, laag = 12V aan. LDR: 3V3 - LDR - GPIO 3 - 10k - GND
// LED 1 = 1 (MQTT), LED 2 = 20 (RX, ntfy). LED AMP zit op de geschakelde 12V.
// IN/UIT 1 = 7, IN/UIT 2 = 0. Scherm: SDA = 5, SCL = 6. Extern scherm gekruist: SCL = 5, SDA = 6
//
// algemeen.h en bijwerken.h zijn gelijk in alle drie de projecten.
// Bibliotheken: PubSubClient, U8g2, WebSockets (Links2004) en ArduinoJson 7.
// Wifi en logins: geheim.h. De rest: config.h. Uitleg: docs/
// ============================================================

#define PROJECT     "Spreker"
#define VERSIE      "1.0.3"       // hoger maken = alle bordjes halen hem op
#define UPDATE_REPO "ESP32-C3-MQTT-Spreker"

#include <LittleFS.h>
#include <HTTPClient.h>
#include <driver/i2s_std.h>
#include <esp_rom_crc.h>
#include <math.h>

#define HEEFT_INUIT 1
#define MQTT_BUFFER 2304         // een stukje geluid van 2048 bytes met kop en kanaalnaam
#define NTFY_SINDS  "?since=1m"  // na het ophalen van geluid: ook wat intussen binnenkwam
#include "algemeen.h"

GETAL(volume,     VOLUME,              0, 100)
GETAL(toonAan,    TOON_AAN,            0, 2)
GETAL(herhalen,   HERHALEN,            1, 5)
GETAL(ampSchakel, VERSTERKER,          0, 1)
GETAL(ampStartMs, VERSTERKER_START_MS, 0, 10000)
GETAL(ampNaSec,   VERSTERKER_NA_SEC,   0, 60)

const int PIN_BCK = 4, PIN_LCK = 21, PIN_DIN = 10;   // PCM5102
const int PIN_AMP = 2;                          // versterker, actief laag
const char* TOPIC_AUDIO = "esp/cmd/spreker/audio";   // vast: de Pi stuurt het geluid 1 keer, voor alle sprekers
enum { ALLEEN_OPDRACHT, BIJ_MELDING, TIJDENS_SPREKEN };   // keuzes van INUIT_1 en INUIT_2, 3 = ingang

// Kop van elk stukje geluid, gelijk aan KOP in p2000_spraak.py
struct __attribute__((packed)) Kop {
  char     merk[4];
  uint32_t id, tijd;
  uint16_t nr, aantal, rate, soort;                // soort: 0 = melding, 1 = regionaal proefalarm
  uint32_t totaal, crc;
};
struct Bijlage { uint32_t id; char url[160]; };   // geluid dat bij ntfy klaarstaat
const size_t   STUK = 2048;
const uint32_t MAX_BYTES = 200000;              // ongeveer 18 seconden geluid

// Vier plekken in het flashgeheugen, zodat er meldingen kunnen wachten
enum Staat { VRIJ, ONTVANGT, KLAAR, SPEELT };
struct Plek { volatile Staat staat; uint32_t bytes; uint16_t rate; bool proef; };
const int PLEKKEN = 4;
Plek plek[PLEKKEN] = {};
QueueHandle_t speelRij;                         // nummers van plekken die klaar zijn, -1 = alleen toon, -2 = alleen piepjes, -3 = alleen riedeltje

SemaphoreHandle_t audioSlot;                    // MQTT en ntfy schrijven om de beurt
Preferences prefs;
i2s_chan_handle_t i2s = nullptr;

volatile bool fsOk = false;
volatile uint32_t nGespeeld = 0, nMislukt = 0;

volatile bool spreekt = false;

// ---------- Versterker ----------
portMUX_TYPE ampSlot = portMUX_INITIALIZER_UNLOCKED;
volatile bool ampAan = false;
volatile uint32_t ampSinds = 0, ampTot = 0;

void ampVraag(uint32_t ms) {                    // aan, en minstens nog zo lang aan houden
  portENTER_CRITICAL(&ampSlot);
  uint32_t nu = millis();
  if (!ampAan || (int32_t)(nu + ms - ampTot) > 0) ampTot = nu + ms;
  bool nieuw = !ampAan;
  if (nieuw) { ampAan = true; ampSinds = nu; digitalWrite(PIN_AMP, LOW); }
  portEXIT_CRITICAL(&ampSlot);
  if (nieuw) logf("AMP", "versterker aan");
}

void ampStap() {                                // in loop()
  if (!ampSchakel) return;                      // 0 = altijd aan
  portENTER_CRITICAL(&ampSlot);
  bool klaar = ampAan && !spreekt && (int32_t)(millis() - ampTot) >= 0;
  if (klaar) { ampAan = false; digitalWrite(PIN_AMP, HIGH); }
  portEXIT_CRITICAL(&ampSlot);
  if (klaar) logf("AMP", "versterker uit");
}

void ampWacht() {                               // tijd om op te starten, dan mist het begin niet
  uint32_t aan = millis() - ampSinds;
  if (aan < (uint32_t)ampStartMs) delay(ampStartMs - aan);
}

String padVan(int p) { return "/m" + String(p) + ".bin"; }

// ---------- Geluid ontvangen (MQTT en ntfy, altijd met audioSlot) ----------
File inBestand;
volatile int inPlek = -1;
volatile uint32_t inId = 0, inLaatst = 0;
uint32_t inBytes = 0, inCrc = 0;
uint16_t inVolgend = 0;
const int GEHAD = 16;
volatile uint32_t gehad[GEHAD] = {};            // meldingen die klaar of afgekeurd zijn
int gehadPos = 0;

bool alGehad(uint32_t id) {
  for (int i = 0; i < GEHAD; i++) if (gehad[i] == id) return true;
  return false;
}
void onthoud(uint32_t id) {
  gehad[gehadPos] = id;
  gehadPos = (gehadPos + 1) % GEHAD;
}

void ontvangStop(const char* reden) {           // half bericht weggooien
  if (inPlek < 0) return;
  inBestand.close();
  plek[inPlek].staat = VRIJ;
  inPlek = -1;
  logf("AUDIO", "onvolledig: %s", reden);
}

// Een stukje geluid, uit MQTT of ntfy. De stukjes van beide wegen zijn gelijk en vullen elkaar aan.
void audioStuk(const Kop& k, const uint8_t* data, size_t len, const char* weg) {
  if (memcmp(k.merk, "PSA1", 4) != 0 || alGehad(k.id)) return;      // onbekend of al gehad

  if (inPlek < 0 || k.id != inId) {             // nieuw bericht
    if (k.nr != 0) return;                      // begin gemist: misschien lukt het via de andere weg
    ontvangStop("er kwam een nieuwe melding tussendoor");
    const char* fout = nullptr;
    int p = 0;
    while (p < PLEKKEN && plek[p].staat != VRIJ) p++;
    if (!fsOk) fout = "flashgeheugen werkt niet";
    else if (k.totaal == 0 || k.totaal > MAX_BYTES || k.aantal != (k.totaal + STUK - 1) / STUK ||
             k.rate < 8000 || k.rate > 48000) fout = "ongeldig geluid";
    else if (klokOk() && (long)time(nullptr) - (long)k.tijd > maxOudSec) fout = "melding is te oud";
    else if (!licht) fout = "donker: melding niet voorgelezen";
    else if (p == PLEKKEN) fout = "te veel meldingen tegelijk, overgeslagen";
    else if (!(inBestand = LittleFS.open(padVan(p), "w"))) fout = "bestand maken mislukt";
    if (fout) { logf("AUDIO", "%s", fout); onthoud(k.id); return; }
    inId = k.id;
    plek[p].staat = ONTVANGT;
    plek[p].bytes = k.totaal;
    plek[p].rate = k.rate;
    plek[p].proef = k.soort == 1;
    inVolgend = 0;
    inBytes = inCrc = 0;
    inLaatst = millis();
    inPlek = p;
    knipperTot = millis() + KNIPPER_MS;
    ampVraag(25000);                            // vast opstarten. Komt de rest niet, dan gaat hij weer uit
    logf("AUDIO", "melding via %s: %u stukjes, %u bytes", weg, k.aantal, (unsigned)k.totaal);
  }

  if (k.nr != inVolgend) return;                // al gehad via de andere weg, of er mist iets
  if (inBytes + len > plek[inPlek].bytes) { ontvangStop("te veel gegevens"); return; }
  if (inBestand.write(data, len) != len) { ontvangStop("flashgeheugen vol"); return; }
  inCrc = esp_rom_crc32_le(inCrc, data, len);
  inBytes += len;
  inVolgend++;
  inLaatst = millis();
  if (inVolgend < k.aantal) return;

  if (inBytes != plek[inPlek].bytes || inCrc != k.crc) { ontvangStop("controlegetal klopt niet"); return; }
  inBestand.close();
  onthoud(inId);
  int p = inPlek;
  inPlek = -1;
  plek[p].staat = KLAAR;
  logf("AUDIO", "compleet via %s", weg);
  if (xQueueSend(speelRij, &p, 0) != pdTRUE) {
    plek[p].staat = VRIJ;
    logf("AUDIO", "wachtrij vol, overgeslagen");
  }
}

// ---------- ntfy ----------
// De Pi zet hetzelfde geluid ook als bijlage op ntfy. Kwam het al via MQTT binnen, dan halen we
// het niet op. Tijdens het ophalen gaat de websocket dicht: twee keer TLS erbij past niet.
QueueHandle_t bijlageRij;

void eigenNtfy(JsonDocument& bericht) {          // in loop(): bijlage onthouden, ntfyTaak haalt hem zo nodig op
  const char* tekst = bericht["message"] | "";
  if (strncmp(tekst, "PSA1 ", 5) != 0) return;
  Bijlage b;
  b.id = strtoul(tekst + 5, nullptr, 10);
  const char* url = bericht["attachment"]["url"] | "";
  if (strncmp(url, "https://" NTFY_HOST "/", strlen("https://" NTFY_HOST "/")) != 0 || strlen(url) >= sizeof(b.url)) {
    logf("NTFY", "bericht zonder goede bijlage");
    return;
  }
  strlcpy(b.url, url, sizeof(b.url));
  if (!alGehad(b.id)) xQueueSend(bijlageRij, &b, 0);
}

bool leesPrecies(NetworkClient* c, uint8_t* doel, size_t n) {
  uint32_t t = millis();
  size_t k = 0;
  while (k < n) {
    int r = c->read(doel + k, n - k);
    if (r > 0) { k += r; t = millis(); continue; }
    if (!c->connected() && !c->available()) return false;
    if (millis() - t > 8000) return false;
    delay(2);
  }
  return true;
}

bool haalOp(const Bijlage& b) {
  WiFiClientSecure tls;
  tls.setInsecure();                            // net als de lichtkranten; het geluid heeft een controlegetal
  tls.setHandshakeTimeout(15);
  HTTPClient http;
  http.setTimeout(8000);
  http.useHTTP10(true);                         // geen "chunked" antwoord
  if (!http.begin(tls, b.url)) return false;
  int code = http.GET();
  if (code != 200) { logf("NTFY", "ophalen mislukt (code %d)", code); http.end(); return false; }
  static uint8_t blok[STUK];
  Kop k;
  uint32_t begin = millis();                    // traag netwerk: na 40 s stoppen, MQTT staat zo lang stil
  bool goed = leesPrecies(http.getStreamPtr(), (uint8_t*)&k, sizeof(k)) && memcmp(k.merk, "PSA1", 4) == 0 &&
              k.id == b.id && k.totaal > 0 && k.totaal <= MAX_BYTES;
  if (goed) {
    k.aantal = (k.totaal + STUK - 1) / STUK;
    xSemaphoreTake(audioSlot, portMAX_DELAY);   // MQTT wacht zo lang
    for (k.nr = 0; k.nr < k.aantal && goed && !alGehad(k.id); k.nr++) {
      size_t n = min((uint32_t)STUK, k.totaal - k.nr * STUK);
      goed = millis() - begin < 40000 && leesPrecies(http.getStreamPtr(), blok, n);
      if (goed) audioStuk(k, blok, n, "ntfy");
    }
    xSemaphoreGive(audioSlot);
  }
  http.end();
  return goed && alGehad(b.id);
}

void eigenNtfyStap() {                           // in ntfyTaak
  Bijlage b;
  if (xQueueReceive(bijlageRij, &b, 0) != pdTRUE) return;
  // MQTT is meestal sneller: even kijken of het daar vanzelf goed komt
  uint32_t t = millis();
  while (!alGehad(b.id) && millis() - t < 15000 &&
         (millis() - t < 2500 || (inPlek >= 0 && millis() - inLaatst < 2500))) { ws.loop(); delay(20); }
  if (alGehad(b.id) || !licht) return;
  logf("NTFY", "niet via MQTT binnen, geluid ophalen");
  ws.disconnect();
  for (int i = 0; i < 2 && !alGehad(b.id); i++) {
    if (i) delay(1500);
    haalOp(b);
  }
  if (!alGehad(b.id)) { nMislukt = nMislukt + 1; onthoud(b.id); logf("NTFY", "melding niet gelukt"); }
  ntfyStart();
}

// ---------- MQTT ----------
bool eigenAbonneren() { return mqtt.subscribe(TOPIC_AUDIO, 1); }
void eigenMqtt(const String&, const String&, bool) {}   // geluid gaat hieronder, opdrachten in algemeen.h

bool eigenMqttDirect(const char* topic, const uint8_t* data, size_t len) {   // in mqttTaak
  if (strcmp(topic, TOPIC_AUDIO) != 0) return false;
  Kop k;
  if (len <= sizeof(k)) return true;
  memcpy(&k, data, sizeof(k));
  xSemaphoreTake(audioSlot, portMAX_DELAY);
  audioStuk(k, data + sizeof(k), len - sizeof(k), "MQTT");
  xSemaphoreGive(audioSlot);
  return true;
}

void ontvangStap() {                            // in loop(): komt de rest niet, dan weggooien
  if (inPlek < 0 || xSemaphoreTake(audioSlot, 0) != pdTRUE) return;
  if (inPlek >= 0 && millis() - inLaatst > 20000) {
    ontvangStop("de rest kwam niet binnen");
    nMislukt = nMislukt + 1;
  }
  xSemaphoreGive(audioSlot);
}

// ---------- Afspelen ----------
bool i2sStart() {
  i2s_chan_config_t kan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  kan.dma_desc_num = 8;                         // ruime buffer: schrijven naar flash stoort dan niet
  kan.dma_frame_num = 1000;
  kan.auto_clear = true;                        // stil als er niets te spelen is
  if (i2s_new_channel(&kan, &i2s, nullptr) != ESP_OK) return false;
  i2s_std_config_t std = {};
  std.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(22050);
  std.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  std.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  std.gpio_cfg.bclk = (gpio_num_t)PIN_BCK;
  std.gpio_cfg.ws = (gpio_num_t)PIN_LCK;
  std.gpio_cfg.dout = (gpio_num_t)PIN_DIN;
  std.gpio_cfg.din = I2S_GPIO_UNUSED;
  return i2s_channel_init_std_mode(i2s, &std) == ESP_OK && i2s_channel_enable(i2s) == ESP_OK;
}

void rateZetten(uint32_t rate) {
  static uint32_t nu = 22050;
  if (rate == nu) return;
  i2s_std_clk_config_t klok = I2S_STD_CLK_DEFAULT_CONFIG(rate);
  i2s_channel_disable(i2s);
  if (i2s_channel_reconfig_std_clock(i2s, &klok) == ESP_OK) nu = rate;
  else logf("GELUID", "snelheid %lu instellen mislukt", (unsigned long)rate);
  i2s_channel_enable(i2s);
}

int16_t uit[512];                               // 256 samples, links en rechts gelijk
int uitN = 0;

void uitSturen() {
  size_t gedaan;
  if (uitN && i2s_channel_write(i2s, uit, uitN * 2, &gedaan, 2000) != ESP_OK) logf("GELUID", "afspelen hapert");
  uitN = 0;
}

void sample(int32_t s) {
  s = s * volume * volume / 10000;              // kwadratisch: klinkt gelijkmatiger
  uit[uitN++] = s;
  uit[uitN++] = s;
  if (uitN == 512) uitSturen();
}

void stilte(uint32_t rate, int ms) { for (uint32_t i = 0; i < rate * ms / 1000; i++) sample(0); }

// Kazerne-alarm: twee zoemtonen om en om, laag-hoog-laag-hoog. 1 golf per toon staat in een
// tabel, want sinussen uitrekenen tijdens het spelen is te zwaar voor de C3.
const float ALARM_HZ[2] = { 440.7f, 662.7f };
const int   ALARM_MS = 1060, ALARM_KEER = 4, ALARM_PIEK = 5200;
const float PIEP_HZ = 1000;                     // regionaal proefalarm: 4 korte piepjes
const int   PIEP_MS = 120, PIEP_PAUZE_MS = 130, PIEP_KEER = 4, PIEP_PIEK = 9000;
int16_t golf[2][256], piepGolf[256];

void alarmMaken() {                             // blokgolf met de scherpe randjes eraf
  static float v[256];
  for (int i = 0; i < 256; i++) piepGolf[i] = sinf(2 * PI * i / 256) * PIEP_PIEK;
  for (int t = 0; t < 2; t++) {
    float top = 0;
    for (int i = 0; i < 256; i++) {
      v[i] = 0;
      for (int k = 1; k < 16; k += 2) {
        float r = k * ALARM_HZ[t] / 2600;
        v[i] += sinf(2 * PI * k * i / 256) / k / sqrtf(1 + r * r * r * r);
      }
      top = max(top, fabsf(v[i]));
    }
    for (int i = 0; i < 256; i++) golf[t][i] = v[i] / top * ALARM_PIEK;
  }
}

void alarmSpelen(uint32_t rate) {
  uint32_t fase = 0;
  int n = rate * ALARM_MS / 1000, totaal = n * ALARM_KEER, in = rate / 80, uitf = rate / 20;
  for (int i = 0; i < totaal; i++) {
    int t = (i / n) & 1;
    fase += (uint32_t)(ALARM_HZ[t] * (4294967296.0f / rate));
    int32_t a = golf[t][fase >> 24], b = golf[t][((fase >> 24) + 1) & 255];
    int32_t s = a + (((b - a) * (int32_t)((fase >> 16) & 255)) >> 8);
    if (i < in) s = s * i / in;                 // zacht beginnen en eindigen, dan tikt het niet
    if (totaal - i < uitf) s = s * (totaal - i) / uitf;
    sample(s);
  }
  stilte(rate, 350);
}

void piepjesSpelen(uint32_t rate) {
  int n = rate * PIEP_MS / 1000, rand = rate / 200;
  for (int keer = 0; keer < PIEP_KEER; keer++) {
    uint32_t fase = 0;
    for (int i = 0; i < n; i++) {
      fase += (uint32_t)(PIEP_HZ * (4294967296.0f / rate));
      int32_t s = piepGolf[fase >> 24];
      if (i < rand) s = s * i / rand;           // zacht beginnen en eindigen, dan tikt het niet
      if (n - i < rand) s = s * (n - i) / rand;
      sample(s);
    }
    stilte(rate, PIEP_PAUZE_MS);
  }
  stilte(rate, 350);
}

// Riedeltje: vijf keer 5 korte tonen achter elkaar (ZVEI, 70 ms per toon), met dezelfde golf als de piepjes
const uint16_t RIEDEL_HZ[5][5] = {
  { 1830, 2200, 2400, 2600, 2400 },
  { 1830, 2200, 2400, 1160, 2400 },
  { 1830, 2200, 2400, 1160, 1060 },
  { 1830, 2200, 1160, 2600, 1670 },
  { 1830, 2200, 1160, 2600, 2000 } };
const int RIEDEL_MS = 70, RIEDEL_PAUZE_MS = 250;

void riedeltjeSpelen(uint32_t rate) {
  int n = rate * RIEDEL_MS / 1000, rand = rate / 330;
  for (int groep = 0; groep < 5; groep++) {
    for (int toon = 0; toon < 5; toon++) {
      uint32_t fase = 0, stap = (uint32_t)(RIEDEL_HZ[groep][toon] * (4294967296.0f / rate));
      for (int i = 0; i < n; i++) {
        fase += stap;
        int32_t s = piepGolf[fase >> 24];
        if (i < rand) s = s * i / rand;         // zacht beginnen en eindigen, dan tikt het niet
        if (n - i < rand) s = s * (n - i) / rand;
        sample(s);
      }
    }
    stilte(rate, RIEDEL_PAUZE_MS);
  }
  stilte(rate, 350);
}

const int16_t STAPPEN[89] = {
  7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
  107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
  876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
  4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
  22385, 24623, 27086, 29794, 32767 };
const int8_t INDEX[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

int32_t uitpakken(uint8_t code, int32_t& vorige, int& index) {      // IMA ADPCM, 4 bits per sample
  int32_t stap = STAPPEN[index], d = stap >> 3;
  if (code & 4) d += stap;
  if (code & 2) d += stap >> 1;
  if (code & 1) d += stap >> 2;
  vorige = constrain(code & 8 ? vorige - d : vorige + d, (int32_t)-32768, (int32_t)32767);
  index = constrain(index + INDEX[code & 7], 0, 88);
  return vorige;
}

bool speelBestand(int p) {
  File f = LittleFS.open(padVan(p), "r");
  if (!f) return false;
  static uint8_t blok[512];
  int32_t vorige = 0;
  int index = 0;
  size_t n, totaal = 0;
  while ((n = f.read(blok, sizeof(blok))) > 0) {
    for (size_t i = 0; i < n; i++) {
      sample(uitpakken(blok[i] & 15, vorige, index));
      sample(uitpakken(blok[i] >> 4, vorige, index));
    }
    totaal += n;
  }
  f.close();
  return totaal == plek[p].bytes;
}

void speelTaak(void*) {
  int p;
  for (;;) {
    if (xQueueReceive(speelRij, &p, portMAX_DELAY) != pdTRUE) continue;
    uint32_t rate = p < 0 ? 22050 : plek[p].rate;
    rateZetten(rate);
    if (p < 0) {                                // opdracht "toon", "piepjes" of "riedeltje"
      spreekt = true;
      ampVraag(ampStartMs);
      ampWacht();
      if (p == -2) piepjesSpelen(rate);
      else if (p == -3) riedeltjeSpelen(rate);
      else alarmSpelen(rate);
      uitSturen();
      ampVraag(ampNaSec * 1000UL);
      spreekt = false;
      continue;
    }
    plek[p].staat = SPEELT;
    if (!licht) {                               // tijdens het wachten donker geworden
      logf("GELUID", "donker: melding niet voorgelezen");
    } else {
      bool proef = plek[p].proef;               // regionaal proefalarm: piepjes, en geen uitgang "bij elke melding"
      logf("GELUID", "%s voorlezen, volume %d", proef ? "proefalarm" : "melding", volume);
      bool goed = true;
      spreekt = true;
      for (int i = 0; i < 2; i++) if (uitBij[i] == BIJ_MELDING && !proef) uitTot[i] = millis() + uitgangSec * 1000UL;
      ampVraag(ampStartMs);            // stond hij al aan sinds het begin van de melding, dan wachten we niet
      ampWacht();
      if (toonAan) {
        if (proef) piepjesSpelen(rate);
        else if (toonAan == 2) riedeltjeSpelen(rate);
        else alarmSpelen(rate);
      }
      for (int i = 0; i < herhalen && goed; i++) {
        goed = speelBestand(p);
        stilte(rate, 700);
      }
      uitSturen();
      ampVraag(ampNaSec * 1000UL);
      spreekt = false;
      if (goed) nGespeeld = nGespeeld + 1;
      else nMislukt = nMislukt + 1;
      logf("GELUID", goed ? "klaar" : "bestand lezen mislukt");
    }
    plek[p].staat = VRIJ;
  }
}

// ---------- Status en opdrachten van de spreker ----------
bool eigenBezig() { return spreekt || inPlek >= 0 || uxQueueMessagesWaiting(speelRij) > 0; }
void eigenLicht() { logf("LICHT", licht ? "geluid aan" : "geluid uit"); }

void eigenStatus() {
  logf("MONITOR", "versterker %s, volume %d, schermen %d", ampAan ? "aan" : "uit", volume, nSchermen);
  logf("MONITOR", "%lu voorgelezen, %lu mislukt", (unsigned long)nGespeeld, (unsigned long)nMislukt);
}

void eigenInfo() {
  logf("INFO", "SCHERM=%d, SCHERM_EXTERN=%d, VERSTERKER=%d, TOON_AAN=%d, HERHALEN=%d", scherm, schermExtern, ampSchakel, toonAan, herhalen);
}

bool eigenOpdracht(const String& opdracht, const String& rest) {
  if (opdracht == "toon") { int p = -1; xQueueSend(speelRij, &p, 0); }
  else if (opdracht == "piepjes") { int p = -2; xQueueSend(speelRij, &p, 0); }
  else if (opdracht == "riedeltje") { int p = -3; xQueueSend(speelRij, &p, 0); }
  else if (opdracht == "volume") {
    if (rest.isEmpty() || !isDigit(rest[0])) logf("GELUID", "volume is %d, kies 0 tot en met 100, bijvoorbeeld: volume 40", volume);
    else {
      volume = constrain((int)rest.toInt(), 0, 100);
      prefs.putInt("volume", volume);
      logf("GELUID", "volume %d, wordt onthouden", volume);
    }
  }
  else if (opdracht == "versterker") ampVraag(constrain((int)rest.toInt(), 1, 600) * 1000UL);
  else if (opdracht == "melding") logf("OPDRACHT", "voorlezen doet de Pi: stuur dit via MQTT naar esp/cmd/spreker");
  else if (opdracht == "help") {
    logf("OPDRACHT", "  toon            kazerne-alarm afspelen, ook in het donker");
    logf("OPDRACHT", "  riedeltje       riedeltje afspelen, ook in het donker");
    logf("OPDRACHT", "  piepjes         4 piepjes van het proefalarm afspelen, ook in het donker");
    logf("OPDRACHT", "  volume <0-100>  volume, wordt onthouden");
    logf("OPDRACHT", "  versterker <s>  12V van de versterker aan, om te testen");
    logf("OPDRACHT", "  melding <tekst> tekst voorlezen, stuur dit via MQTT naar esp/cmd/spreker");
  }
  else return false;
  return true;
}

// ---------- OLED: 4 regels ----------
void oledTonen() {
  static uint32_t vorige = 0;
  if (!nSchermen || millis() - vorige < 500) return;
  vorige = millis();
  String regel[4] = {
    licht || millis() % 4000 >= 2000 ? "v" + String(versieTekst()) : String("nacht"),
    WiFi.status() != WL_CONNECTED ? "wifi weg" : mqttOk ? "MQTT ok" : updateBezig ? "update?" : "MQTT weg",
    !ntfyAan ? "ntfy uit" : ntfyOk ? "ntfy ok" : "ntfy weg",
    spreekt ? String("SPREEKT") : "volume " + String(volume)
  };
  if (updateProcent >= 0) {
    regel[1] = "update naar";
    regel[2] = "v" + String(updateNieuw);
    regel[3] = String(updateProcent) + "%";
  }
  for (int s = 0; s < nSchermen; s++) {
    U8G2* oled = schermKies(s);
    int h = oled->getDisplayHeight() / 4;
    oled->setFont(schermen[s].groot ? u8g2_font_9x15_tf : u8g2_font_6x10_tf);
    oled->clearBuffer();
    for (int i = 0; i < 4; i++) oled->drawStr(0, (i + 1) * h - (h > 10 ? 3 : 1), regel[i].c_str());
    oled->sendBuffer();
  }
}

// ---------- Start ----------
void setup() {
  algemeenPinnen();                             // haalt ook de instellingen op
  digitalWrite(PIN_AMP, ampSchakel ? HIGH : LOW);   // eerst de stand, dan pas uitgang: geen plof
  pinMode(PIN_AMP, OUTPUT);
  ampAan = !ampSchakel;
  audioSlot = xSemaphoreCreateMutex();
  bijlageRij = xQueueCreate(4, sizeof(Bijlage));
  speelRij = xQueueCreate(PLEKKEN + 2, sizeof(int));
  algemeenMonitor();

  schermenStart();
  prefs.begin("spreker", false);
  if (VIA_USB && prefs.getInt("config", -1) != VOLUME) {   // andere waarde in config.h gaat voor op de opdracht "volume"
    prefs.putInt("config", VOLUME);
    prefs.putInt("volume", VOLUME);
  }
  volume = constrain((int)prefs.getInt("volume", volume), 0, 100);
  fsOk = LittleFS.begin(true);                  // eerste keer: formatteren, duurt even
  logf("START", fsOk ? "flashgeheugen ok" : "FOUT: flashgeheugen werkt niet, staat partitions.csv in de map?");
  alarmMaken();
  if (!i2sStart()) {
    logf("START", "FOUT: geluid starten mislukt, herstart over 10 s");
    delay(10000);
    ESP.restart();
  }
  if (!audioSlot || !bijlageRij || !speelRij ||
      xTaskCreate(speelTaak, "speel", 6144, nullptr, 3, nullptr) != pdPASS) {
    logf("START", "FOUT: te weinig geheugen om te starten, opnieuw over 10 s");
    delay(10000);
    ESP.restart();
  }
  algemeenVerbinden();
}

void loop() {
  for (int i = 0; i < 2; i++) uitVast[i] = uitBij[i] == TIJDENS_SPREKEN && spreekt;
  algemeenStap();                               // berichten, licht, monitor, leds en IN/UIT
  ontvangStap();
  ampStap();
  oledTonen();
  delay(20);
}
