// BOZKURT BAHÇE SULAMA - Kablosuz sensör / ısıtıcı modülü yazılımı
// Kart: ESP32C3 Dev Module. Takılı sensörü kendisi tanır:
//   SHT3x veya AHT20 -> hava nemi+sıcaklık | RS485 prob veya kapasitif prob -> toprak | yalnız DS18B20 -> sıcaklık
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <Wire.h>
#include <OneWire.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include <esp_sleep.h>
#include "ayar_donanim.h"
#include "kripto.h"

#if !ARDUINO_USB_CDC_ON_BOOT
#error "Araçlar > USB CDC On Boot seçeneğini Enabled yapın. Yoksa Serial, RS485 probun GPIO20/21 bacaklarını kullanır."
#endif

#define DUGUM_SURUM "1.0.0"
static const char* FABRIKA_SSID = "BOZKURT BAHÇE SULAMA";
static const char* FABRIKA_SIFRE = "123456789";

struct Kimlik { String ssid, sifre; };
Preferences nvs;                                // pil çıkarılsa da silinmez
Kimlik kimlik[3];                               // 0: en yeni, 1: önceki, 2: fabrika
String anahtar, ip, srv; uint32_t wv; uint16_t aralik; std::string mac;
RTC_DATA_ATTR int8_t sonKimlik = 0; RTC_DATA_ATTR uint8_t kanal = 0, bssid[6], hata = 0, model = 0;   // derin uykuda korunur

enum Model : uint8_t { M_YOK, M_SHT3X, M_AHT20, M_DS18B20, M_KAPASITIF, M_RS485 };
static const char* MODEL_AD[] = {"Sensör bulunamadı", "SHT3x", "AHT20", "DS18B20", "Kapasitif + DS18B20", "RS485 nem+sıcaklık"};
struct Olcum { float t = NAN, h = NAN, s = NAN; uint16_t ham = 0, pil = 0; } olcum;
bool roleAcik = false;

// ---------------------------------------------------------------- ayarlar
static void ayarOku() {
  nvs.begin("bozkurt", false);
  kimlik[0] = {nvs.getString("s0", FABRIKA_SSID), nvs.getString("p0", FABRIKA_SIFRE)};
  kimlik[1] = {nvs.getString("s1", ""), nvs.getString("p1", "")}; kimlik[2] = {FABRIKA_SSID, FABRIKA_SIFRE};
  anahtar = nvs.getString("anahtar", ""); ip = nvs.getString("ip", ""); srv = nvs.getString("srv", "10.0.0.10");
  wv = nvs.getUInt("wv", 0); aralik = nvs.getUShort("aralik", DUGUM_ISITICI ? 10 : 900);
}
static void yazS(const char* k, String& hedef, const char* v) { if (v && hedef != v) { hedef = v; nvs.putString(k, hedef); } }

// ---------------------------------------------------------------- sensörler
static bool i2cYaz(uint8_t a, std::initializer_list<uint8_t> v) { Wire.beginTransmission(a); for (uint8_t b : v) Wire.write(b); return Wire.endTransmission() == 0; }
static uint8_t crcSht(const uint8_t* p) { uint8_t c = 0xFF; for (int i = 0; i < 2; i++) { c ^= p[i]; for (int b = 0; b < 8; b++) c = c & 0x80 ? c << 1 ^ 0x31 : c << 1; } return c; }
static bool shtOku(float& t, float& h) {
  uint8_t b[6]; if (!i2cYaz(0x44, {0x24, 0x00})) return false; delay(20);
  if (Wire.requestFrom(0x44, 6) != 6) return false; for (auto& x : b) x = Wire.read();
  if (crcSht(b) != b[2] || crcSht(b + 3) != b[5]) return false;
  t = -45 + 175.0f * (b[0] << 8 | b[1]) / 65535; h = 100.0f * (b[3] << 8 | b[4]) / 65535; return true;
}
static bool ahtOku(float& t, float& h) {
  uint8_t b[6]; if (!i2cYaz(0x38, {0xBE, 0x08, 0x00})) return false; delay(10); i2cYaz(0x38, {0xAC, 0x33, 0x00}); delay(85);
  if (Wire.requestFrom(0x38, 6) != 6) return false; for (auto& x : b) x = Wire.read();
  if (b[0] & 0x80) return false;
  h = ((uint32_t)b[1] << 12 | (uint32_t)b[2] << 4 | b[3] >> 4) * 100.0f / 1048576; t = (((uint32_t)b[3] & 15) << 16 | (uint32_t)b[4] << 8 | b[5]) * 200.0f / 1048576 - 50; return true;
}
static bool dsOku(float& t) {
  OneWire w(PIN_DS18); if (!w.reset()) return false;
  w.skip(); w.write(0x44); delay(760); if (!w.reset()) return false;
  w.skip(); w.write(0xBE); uint8_t b[9]; w.read_bytes(b, 9); if (OneWire::crc8(b, 8) != b[8]) return false;
  t = (int16_t)(b[1] << 8 | b[0]) / 16.0f; return t > -55 && t < 85;      // 85: ölçüm yapılmadan okunan açılış değeri
}
static uint16_t crcModbus(const uint8_t* p, int n) { uint16_t c = 0xFFFF; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c & 1 ? c >> 1 ^ 0xA001 : c >> 1; } return c; }
static bool rs485Oku(float& s, float& t, uint32_t sure) {                  // yazaç 0: nem x10, yazaç 1: sıcaklık x10
  static const uint32_t hiz[] = {9600, 4800}; static uint8_t secili = 0;
  uint8_t q[8] = {1, 3, 0, 0, 0, 2, 0, 0}; uint16_t c = crcModbus(q, 6); q[6] = c & 255; q[7] = c >> 8;
  pinMode(PIN_RS485_YON, OUTPUT); uint32_t bas = millis();
  while (millis() - bas < sure) {
    Serial1.begin(hiz[secili], SERIAL_8N1, PIN_RS485_RX, PIN_RS485_TX); while (Serial1.available()) Serial1.read();
    digitalWrite(PIN_RS485_YON, HIGH); Serial1.write(q, 8); Serial1.flush(); digitalWrite(PIN_RS485_YON, LOW);
    uint8_t r[9]; Serial1.setTimeout(250); size_t n = Serial1.readBytes(r, 9); Serial1.end();
    if (n == 9 && r[0] == 1 && r[1] == 3 && r[2] == 4 && crcModbus(r, 7) == (r[7] | r[8] << 8)) { s = (r[3] << 8 | r[4]) / 10.0f; t = (int16_t)(r[5] << 8 | r[6]) / 10.0f; return s >= 0 && s <= 100; }
    secili ^= 1;
  }
  return false;
}
static uint16_t mvOku(int bacak) { uint32_t v = 0; for (int i = 0; i < 16; i++) { v += analogReadMilliVolts(bacak); delay(1); } return v / 16; }

static void olc() {
  olcum = Olcum(); bool tani = model == M_YOK;                              // ilk açılışta sensör türü aranır
#if !DUGUM_ISITICI
  olcum.pil = (uint16_t)(mvOku(PIN_PIL) * PIL_CARPAN);
#endif
  pinMode(PIN_GUC33, OUTPUT); digitalWrite(PIN_GUC33, HIGH); delay(60);
  if (tani || model == M_SHT3X || model == M_AHT20) {
    Wire.begin(PIN_SDA, PIN_SCL); Wire.setTimeOut(50);
    if ((tani || model == M_SHT3X) && shtOku(olcum.t, olcum.h)) model = M_SHT3X;
    else if ((tani || model == M_AHT20) && ahtOku(olcum.t, olcum.h)) model = M_AHT20;
    Wire.end();
  }
#if !DUGUM_ISITICI
  if ((tani && model == M_YOK) || model == M_RS485) {
    pinMode(PIN_GUC9, OUTPUT); digitalWrite(PIN_GUC9, HIGH);
    if (rs485Oku(olcum.s, olcum.t, tani ? 3000 : 2500)) model = M_RS485;
    digitalWrite(PIN_GUC9, LOW);
  }
  if ((tani && model == M_YOK) || model == M_KAPASITIF) {
    delay(200); uint16_t v = mvOku(PIN_TOPRAK);
    if (v > 600 && v < 3100) { olcum.ham = v; model = M_KAPASITIF; }        // prob takılı değilse 1M direnç bacağı 0 V'ta tutar
  }
#endif
  if (model == M_KAPASITIF || model == M_DS18B20 || (tani && model == M_YOK)) if (dsOku(olcum.t) && model == M_YOK) model = M_DS18B20;
  digitalWrite(PIN_GUC33, LOW);
}

// ---------------------------------------------------------------- WiFi
static bool baglanBekle(uint32_t sure) { uint32_t b = millis(); while (millis() - b < sure) { if (WiFi.status() == WL_CONNECTED) return true; delay(20); } return false; }
static void ipKur(bool sabit) {
  IPAddress a, g; if (sabit && a.fromString(ip) && g.fromString(srv)) WiFi.config(a, g, IPAddress(255, 255, 0, 0), g);
  else WiFi.config(IPAddress((uint32_t)0), IPAddress((uint32_t)0), IPAddress((uint32_t)0));
}
static bool baglan(bool sabit) {
  WiFi.persistent(false); WiFi.mode(WIFI_STA); ipKur(sabit);
  if (kanal && sonKimlik >= 0) { WiFi.begin(kimlik[sonKimlik].ssid.c_str(), kimlik[sonKimlik].sifre.c_str(), kanal, bssid); if (baglanBekle(sabit ? 3000 : 6000)) return true; WiFi.disconnect(); kanal = 0; }
  for (int n = 0; n < 4; n++) {                                              // son çalışan, yeni, önceki, fabrika
    int i = n == 0 ? sonKimlik : n - 1; if (i < 0 || (n > 0 && i == sonKimlik) || kimlik[i].ssid.isEmpty()) continue;
    if (i == 2 && kimlik[0].ssid == kimlik[2].ssid && kimlik[0].sifre == kimlik[2].sifre) continue;
    ipKur(sabit); WiFi.begin(kimlik[i].ssid.c_str(), kimlik[i].sifre.c_str());
    if (baglanBekle(9000)) { sonKimlik = i; kanal = WiFi.channel(); memcpy(bssid, WiFi.BSSID(), 6); return true; }
    WiFi.disconnect(); delay(50);
  }
  return false;
}

// ---------------------------------------------------------------- merkezle konuşma
// 1: eşleşmiş ve yanıt doğrulandı, 0: ulaşıldı ama eşleşmedi, -1: ulaşılamadı
static int rapor(const String& adres, int& bekle, bool& yenidenGonder) {
  JsonDocument j; char nonce[17]; snprintf(nonce, sizeof nonce, "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
  uint8_t tip = DUGUM_ISITICI ? 4 : model == M_DS18B20 ? 1 : model == M_SHT3X || model == M_AHT20 ? 2 : model == M_KAPASITIF || model == M_RS485 ? 3 : 0;
  j["mac"] = mac; j["tip"] = tip; j["model"] = DUGUM_ISITICI ? "Röle modülü" : MODEL_AD[model]; j["fw"] = DUGUM_SURUM; j["wv"] = wv; j["rssi"] = WiFi.RSSI(); j["n"] = nonce;
  if (!isnan(olcum.t)) j["t"] = roundf(olcum.t * 10) / 10; if (!isnan(olcum.h)) j["h"] = roundf(olcum.h * 10) / 10; if (!isnan(olcum.s)) j["s"] = olcum.s;
  if (olcum.ham) j["raw"] = olcum.ham; if (olcum.pil > 2000) j["bat"] = olcum.pil;     // USB'den çalışırken pil bildirilmez
  if (DUGUM_ISITICI) j["role"] = roleAcik;
  std::string g; serializeJson(j, g);
  HTTPClient h; h.setConnectTimeout(3000); h.setTimeout(6000); if (!h.begin(String("http://") + adres + "/api/dugum/rapor")) return -1;
  const char* bas[] = {"X-Imza"}; h.collectHeaders(bas, 1); h.addHeader("Content-Type", "application/json");
  if (anahtar.length()) h.addHeader("X-Imza", kripto::hmacHex(anahtar.c_str(), g).c_str());
  int kod = h.POST((uint8_t*)g.data(), g.size()); if (kod <= 0) { h.end(); return -1; }
  std::string y = h.getString().c_str(); std::string imza = h.header("X-Imza").c_str(); h.end();
  JsonDocument c; if (deserializeJson(c, y)) return -1;
  if (!(c["esli"] | false)) { bekle = c["bekle"] | 60; return 0; }
  std::string key = anahtar.c_str(); bool yeni = c["anahtar"].is<const char*>() && (!DUGUM_ISITICI || anahtar.isEmpty());
  if (yeni) key = c["anahtar"].as<std::string>();
  if (!kripto::esit(imza, kripto::hmacHex(key, y)) || c["n"] != nonce) return -1;       // yanıt gerçekten merkezden mi?
  if (yeni) { yazS("anahtar", anahtar, key.c_str()); }
  yazS("ip", ip, c["ip"] | ""); yazS("srv", srv, c["srv"] | "10.0.0.10");
  uint16_t a = c["aralik"] | aralik; if (a != aralik) { aralik = a; nvs.putUShort("aralik", a); }
  if (c["wifi"].is<JsonObject>()) {
    String s = c["wifi"]["s"] | "", p = c["wifi"]["p"] | "";
    if (s.length() && p.length() >= 8) {
      if (s != kimlik[0].ssid || p != kimlik[0].sifre) {                                  // eski kimlik korunur: merkez geçene dek onunla bağlanılır
        Kimlik simdiki = kimlik[sonKimlik]; kimlik[1] = simdiki; kimlik[0] = {s, p}; sonKimlik = 1;
        nvs.putString("s1", simdiki.ssid); nvs.putString("p1", simdiki.sifre); nvs.putString("s0", s); nvs.putString("p0", p);
      }
      wv = c["wifi"]["v"] | wv; nvs.putUInt("wv", wv); yenidenGonder = true;               // merkeze "aldım" bilgisi
    }
  }
#if DUGUM_ISITICI
  roleAcik = c["role"] | false;
#endif
  return 1;
}
static int merkezeRapor(int& bekle) {
  bool sabit = ip.length() > 0; if (!baglan(sabit)) return -1;
  bool tekrar = false; int r = rapor(srv, bekle, tekrar);
  if (r < 0) {                                                                // merkezin adresi değişmiş olabilir: DHCP ile bul
    if (sabit) { WiFi.disconnect(); delay(50); if (!baglan(false)) return -1; }
    for (IPAddress a : {WiFi.dnsIP(), WiFi.gatewayIP()}) if (r < 0 && a[0] == 10) r = rapor(a.toString(), bekle, tekrar);
  }
  if (r == 1 && tekrar) { bool t = false; rapor(srv, bekle, t); }
  return r;
}

// ---------------------------------------------------------------- çalışma
static void led(bool y) { digitalWrite(PIN_LED, y ? LOW : HIGH); }
static void acilisDugmesi() {                                                 // LED yanıp sönerken BOOT 5 sn basılı tutulursa eşleştirme silinir
  pinMode(PIN_DUGME, INPUT_PULLUP); uint32_t b = millis(), basili = 0;
  while (millis() - b < 2500 || basili) {
    led(millis() / 100 % 2);
    if (digitalRead(PIN_DUGME) == LOW) { if (!basili) basili = millis(); if (millis() - basili > 5000) { nvs.clear(); led(true); delay(1000); ESP.restart(); } } else basili = 0;
    delay(10);
  }
  led(false);
}
static void uyu(uint32_t sn) {
  WiFi.disconnect(true); WiFi.mode(WIFI_OFF); pinMode(PIN_GUC33, INPUT); pinMode(PIN_LED, INPUT);
  esp_sleep_enable_timer_wakeup((uint64_t)sn * 1000000ULL + esp_random() % 3000000);     // rastgele kayma: sensörler aynı anda bağlanmasın
  esp_deep_sleep_start();
}
#if DUGUM_ISITICI
static void roleYaz(bool a) { digitalWrite(PIN_GUC9, a != (ROLE_TERS == 1) ? HIGH : LOW); }
#endif

void setup() {
#if DUGUM_ISITICI
  roleYaz(false); pinMode(PIN_GUC9, OUTPUT); roleYaz(false);
#else
  pinMode(PIN_GUC9, OUTPUT); digitalWrite(PIN_GUC9, LOW);
#endif
  Serial.begin(115200); Serial.setTxTimeoutMs(0); pinMode(PIN_LED, OUTPUT); led(false); ayarOku();
  uint64_t m = ESP.getEfuseMac(); char t[13]; for (int i = 0; i < 6; i++) snprintf(t + i * 2, 3, "%02X", (unsigned)(m >> (8 * i) & 0xFF)); mac = t;
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) { model = M_YOK; hata = 0; kanal = 0; sonKimlik = 0; acilisDugmesi(); }
#if !DUGUM_ISITICI
  setCpuFrequencyMhz(80); olc();
  int bekle = 60, r = merkezeRapor(bekle);
  Serial.printf("%s model=%s sonuc=%d pil=%u mV\n", mac.c_str(), MODEL_AD[model], r, olcum.pil);
  if (r == 1) { hata = 0; for (int i = 0; i < 2; i++) { led(true); delay(30); led(false); delay(80); } uyu(aralik); }
  if (r == 0) { if (hata < 200) hata++; uyu(hata > 30 ? 300 : bekle); }                    // eşleşme bekliyor: ilk yarım saat sık dene
  if (hata < 200) hata++;
  uyu(hata < 3 ? 60 : hata < 10 ? 600 : 3600);                                            // merkez yok: pili koru
#endif
}

void loop() {
#if DUGUM_ISITICI
  static uint32_t sonIyi = millis(), sonRapor = 0; uint32_t m = millis();
  if (!sonRapor || m - sonRapor > aralik * 1000UL) {
    sonRapor = m | 1; int bekle = 60; bool tekrar = false; int r;
    if (WiFi.status() == WL_CONNECTED) { r = rapor(srv, bekle, tekrar); if (r == 1 && tekrar) rapor(srv, bekle, tekrar); if (r < 0) { WiFi.disconnect(); kanal = 0; } }
    else r = merkezeRapor(bekle);
    if (r == 1) { sonIyi = millis(); roleYaz(roleAcik); }
    led(r == 1);
  }
  if (millis() - sonIyi > 180000UL && roleAcik) { roleAcik = false; roleYaz(false); }       // merkezle bağ 3 dk koparsa ısıtıcı kapanır
  delay(50);
#endif
}
