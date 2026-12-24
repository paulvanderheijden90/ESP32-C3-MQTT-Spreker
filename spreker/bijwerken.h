// ============================================================
// bijwerken.h - nieuwe versie ophalen van GitHub. In alle drie de projecten gelijk.
//
// Bij elke start en elke keer dat de wifi terugkomt kijkt het bordje eerst of er een nieuwere
// versie is. MQTT en ntfy wachten zo lang: drie beveiligde verbindingen tegelijk passen niet in
// het geheugen. Is er niets nieuws, dan duurt het een paar seconden.
//
// Veilig: de oude versie blijft in het andere deel van het flashgeheugen staan. Krijgt de nieuwe
// geen verbinding of loopt hij vast, dan start de oude vanzelf weer. Twee keer mislukt: overslaan.
// De instellingen blijven staan, want die zitten niet in de update.
// ============================================================
#pragma once
#include <HTTPClient.h>
#include <Update.h>
#include <esp_ota_ops.h>

#define UPDATE_ADRES "https://raw.githubusercontent.com/paulvanderheijden90/" UPDATE_REPO "/update/"

const uint32_t UPDATE_RUST_MS   = 600000;  // wifi valt steeds weg: hoogstens elke 10 minuten kijken
const uint32_t UPDATE_BEZIG_MS  = 300000;  // er loopt nog een melding: over 5 minuten opnieuw
const uint32_t UPDATE_PROEF_MS  = 600000;  // zo lang krijgt een nieuwe versie om verbinding te maken
const uint32_t UPDATE_MAX_MS    = 180000;  // ophalen duurt langer: stoppen
const int      UPDATE_POGINGEN  = 2;

// De bootloader houdt een nieuwe versie op proef tot updateProef() hem goedkeurt.
extern "C" bool verifyRollbackLater() { return true; }
extern const uint8_t caBundelStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t caBundelEind[]  asm("_binary_x509_crt_bundle_end");

bool updateOpProef = false;
uint32_t updateGekeken = 0, updateOpnieuw = 0;   // 0 = nog nooit, 0 = niet gepland
char updateUitslag[96] = "nog niet gekeken";

int versieGetal(const char* v) {                 // "1.2" of "1.2.3" -> 10203
  int a = 0, b = 0, c = 0;
  if (sscanf(v, "%d.%d.%d", &a, &b, &c) < 2) return 0;
  return a * 10000 + b * 100 + c;
}

void updateKlaar(const char* fmt, ...) {
  va_list a;
  va_start(a, fmt);
  vsnprintf(updateUitslag, sizeof(updateUitslag), fmt, a);
  va_end(a);
  logf("UPDATE", "%s", updateUitslag);
}

bool updateHaal(HTTPClient& http, WiFiClientSecure& net, const String& url) {
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  http.useHTTP10(true);                          // geen "chunked" antwoord
  int code = http.begin(net, url) ? http.GET() : 0;
  if (code == HTTP_CODE_OK) return true;
  updateKlaar(code == 404 ? "nog geen update op GitHub (404)" : "GitHub niet bereikbaar (code %d)", code);
  return false;
}

void updateToon() {                              // schrijven naar flash zet het beeld van Groot stil: alleen tonen in een pauze
  if (!UPDATE_PAUZE_MS) return;
  updatePauze = true;
  delay(UPDATE_PAUZE_MS);
  updatePauze = false;
  delay(300);                                    // tot het beeld zeker uit is
}

bool updateSchrijf(HTTPClient& http, int grootte, const char* md5) {
  uint8_t* blok = (uint8_t*)malloc(4096);
  if (!blok) return false;
  bool goed = Update.begin(grootte) && Update.setMD5(md5);
  NetworkClient* in = http.getStreamPtr();
  uint32_t begin = millis(), laatst = begin;
  int klaar = 0;
  while (goed && klaar < grootte) {
    int n = in->read(blok, min(4096, grootte - klaar));
    if (n > 0) {
      goed = (int)Update.write(blok, n) == n;
      klaar += n;
      int procent = klaar * 100LL / grootte;
      bool tien = procent / 10 != updateProcent / 10;
      updateProcent = procent;
      if (goed && tien) updateToon();
      laatst = millis();
    } else if ((!in->connected() && !in->available()) || millis() - laatst > 15000) goed = false;
    if (millis() - begin > UPDATE_MAX_MS) goed = false;
    delay(1);
  }
  free(blok);
  if (goed && Update.end()) return true;         // controleert ook het controlegetal (MD5)
  updateKlaar("ophalen mislukt bij %d%%: %s", (int)updateProcent, Update.hasError() ? Update.errorString() : "verbinding weg of te traag");
  Update.abort();
  return false;
}

void updateKijk() {
  for (uint32_t t = millis(); !(mqttRust && ntfyRust); delay(50))
    if (millis() - t > 30000) return updateKlaar("overgeslagen, MQTT of ntfy was nog bezig");

  WiFiClientSecure net;
  net.setCACertBundle(caBundelStart, caBundelEind - caBundelStart);   // alleen de echte GitHub
  net.setHandshakeTimeout(10);
  JsonDocument info;
  {
    HTTPClient http;
    if (!updateHaal(http, net, UPDATE_ADRES "versie.json")) return;
    if (deserializeJson(info, http.getString())) return updateKlaar("versie.json is onleesbaar");
    http.end();
  }
  String versie = info["versie"] | "";
  String md5 = info["md5"] | "";
  int grootte = info["grootte"] | 0;
  if (!versieGetal(versie.c_str()) || md5.length() != 32 || grootte < 100000) return updateKlaar("versie.json klopt niet");
  if (versieGetal(versie.c_str()) <= versieGetal(VERSIE)) return updateKlaar("geen nieuwere versie (GitHub heeft %s)", versie.c_str());

  const esp_partition_t* doel = esp_ota_get_next_update_partition(nullptr);
  if (!doel || (int)doel->size < grootte) return updateKlaar("%s past niet, upload 1 keer via USB met partitions.csv in de map", versie.c_str());
  Preferences p;
  p.begin("update", false);
  int keer = p.getString("versie", "") == versie ? p.getInt("keer", 0) : 0;
  if (keer >= UPDATE_POGINGEN) return updateKlaar("%s is al %d keer mislukt, overgeslagen", versie.c_str(), keer);
  if (eigenBezig()) {                            // niet midden in een melding
    updateOpnieuw = millis() + UPDATE_BEZIG_MS;
    return updateKlaar("%s staat klaar, wacht op het einde van de melding", versie.c_str());
  }

  logf("UPDATE", "versie %s ophalen, %d bytes", versie.c_str(), grootte);
  strlcpy(updateNieuw, versie.c_str(), sizeof(updateNieuw));
  updateProcent = 0;                             // vanaf nu staat de update op het scherm
  delay(300);
  updateToon();
  HTTPClient http;
  if (!updateHaal(http, net, UPDATE_ADRES + versie + ".bin")) return;
  if (http.getSize() != grootte) return updateKlaar("%s.bin heeft de verkeerde grootte", versie.c_str());
  if (!updateSchrijf(http, grootte, md5.c_str())) return;
  p.putString("versie", versie);
  p.putInt("keer", keer + 1);
  p.end();
  herstart(("versie " + versie + " staat klaar").c_str());
}

void updateTaak(void*) {
  updateKijk();
  updateProcent = -1;
  updateBezig = false;                           // MQTT en ntfy mogen weer
  vTaskDelete(nullptr);
}

void updateStart() {                             // in loop()
  if (WiFi.status() != WL_CONNECTED) return;
  updateWens = false;
  updateOpnieuw = 0;
  updateGekeken = max(millis(), (uint32_t)1);
  updateBezig = true;
  if (xTaskCreate(updateTaak, "update", 10240, nullptr, 1, nullptr) == pdPASS) return;
  updateBezig = false;
  updateKlaar("te weinig geheugen om te kijken");
}

// Een nieuwe versie is goed als hij 30 s draait en verbinding heeft.
void updateProef() {
  if (!updateOpProef) return;
  bool verbonden = mqttOk || ntfyOk || (!mqttAan && !ntfyAan && WiFi.status() == WL_CONNECTED);
  if (verbonden && millis() > 30000) {
    updateOpProef = false;
    esp_ota_mark_app_valid_cancel_rollback();
    Preferences p;
    p.begin("update", false);
    p.clear();
    logf("UPDATE", "versie " VERSIE " werkt en blijft staan");
  } else if (millis() > UPDATE_PROEF_MS) herstart("nieuwe versie krijgt geen verbinding, terug naar de vorige");
}

void updateStap() {                              // in loop()
  static uint32_t vorigeIp = 0;
  updateProef();
  if (nIp != vorigeIp) {                         // wifi is er (weer)
    vorigeIp = nIp;
    if (updateAan && (!updateGekeken || millis() - updateGekeken > UPDATE_RUST_MS)) updateWens = true;
  }
  if (updateOpnieuw && !nogBezig(updateOpnieuw)) updateWens = true;
  if (updateWens && !(updateBezig && updateGekeken)) updateStart();
}

void updateBegin() {                             // in setup()
  esp_ota_img_states_t staat;
  updateOpProef = esp_ota_get_state_partition(esp_ota_get_running_partition(), &staat) == ESP_OK
               && staat == ESP_OTA_IMG_PENDING_VERIFY;
  if (updateOpProef) logf("UPDATE", "versie " VERSIE " is nieuw en draait op proef");
  updateBezig = updateAan;                       // eerst kijken, dan pas MQTT en ntfy
  if (!updateAan) updateKlaar("staat uit in config.h");
}
