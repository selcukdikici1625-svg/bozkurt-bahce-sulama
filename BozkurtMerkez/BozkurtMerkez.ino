// BOZKURT BAHÇE SULAMA - Merkez yazılımı
// Kart: ESP32 Dev Module | Bölüm düzeni: Minimal SPIFFS (1.9MB APP with OTA)
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Update.h>
#include <Wire.h>
#include <dhcpserver/dhcpserver.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_sntp.h>
#include <esp_task_wdt.h>
#include <time.h>
#include <sys/time.h>
#include "ayar_donanim.h"
#include "cekirdek.h"
#include "donanim.h"
#include "web_arayuz.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

RoleKarti role; SaatCipi rtc; Lcd lcd; Gsm gsm;
volatile bool ntpGeldi = false;
volatile uint32_t baslatZaman = 0;

struct Esp32 : Donanim {
  uint32_t ms() override { return millis(); }
  uint32_t saat() override { time_t t = time(nullptr); return t > 1735689600 ? (uint32_t)t + SAAT_DILIMI : 0; }
  void saatKur(uint32_t yerel) { struct timeval tv = {(time_t)(yerel - SAAT_DILIMI), 0}; settimeofday(&tv, nullptr); }
  void saatAyarla(uint32_t yerel) override;
  void rastgele(uint8_t* p, size_t n) override { esp_fill_random(p, n); }
  bool dosyaOku(const char* ad, std::string& s) override {
    File f = LittleFS.open(ad, "r"); if (!f) return false;
    s.resize(f.size()); size_t n = f.read((uint8_t*)&s[0], s.size()); f.close(); return n == s.size() && n > 0;
  }
  bool dosyaYaz(const char* ad, const std::string& s) override {   // önce geçici dosya: elektrik kesilirse eski ayar bozulmaz
    String g = String(ad) + ".yeni"; File f = LittleFS.open(g, "w"); if (!f) return false;
    size_t n = f.write((const uint8_t*)s.data(), s.size()); f.close();
    return n == s.size() && LittleFS.rename(g, ad);
  }
  std::string seriNo() override { uint8_t m[6]; esp_efuse_mac_get_default(m); char t[20]; snprintf(t, sizeof t, "BBS-%02X%02X%02X", m[3], m[4], m[5]); return t; }
  std::string wifiTara() override {
    int n = WiFi.scanComplete(); JsonDocument j; JsonArray a = j["ag"].to<JsonArray>();
    if (n >= 0) {
      for (int i = 0; i < n && i < 20; i++) { JsonObject o = a.add<JsonObject>(); o["ssid"] = std::string(WiFi.SSID(i).c_str()); o["rssi"] = WiFi.RSSI(i); o["sifreli"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN; }
      WiFi.scanDelete(); j["suruyor"] = false;
    } else { if (n == WIFI_SCAN_FAILED) WiFi.scanNetworks(true); j["suruyor"] = true; }
    std::string s; serializeJson(j, s); return s;
  }
  void yenidenBaslat() override { baslatZaman = millis() | 1; }
} esp;

Sistem sistem(esp);
WebServer sunucu(80); DNSServer dns;
SemaphoreHandle_t kilit;
struct Kilitle { Kilitle() { xSemaphoreTakeRecursive(kilit, portMAX_DELAY); } ~Kilitle() { xSemaphoreGiveRecursive(kilit); } };

void Esp32::saatAyarla(uint32_t yerel) { saatKur(yerel); rtc.yaz(yerel); sistem.dd.saatKaynak = "elle"; }

// ---------------------------------------------------------------- debimetre
volatile uint32_t darbe[DEBI_SAYISI]; volatile uint32_t sonDarbe[DEBI_SAYISI];
void IRAM_ATTR debiKesme(void* a) { int i = (int)(intptr_t)a; uint32_t t = micros(); if (t - sonDarbe[i] > 400) { darbe[i] = darbe[i] + 1; sonDarbe[i] = t; } }

// ---------------------------------------------------------------- WiFi
static uint32_t uygulananRev = 0, apDegisim = 0, staDeneme = 0; static int staHata = 0; static bool dnsAcik = false;
static std::string apImza, staImza;
static const IPAddress AP_NORMAL(10, 0, 0, 10), AP_KAYIK(10, 10, 0, 10);

// Arduino'nun softAPConfig'i yalnızca /24-/28 maske kabul eder; 255.255.0.0 için ESP-IDF doğrudan kullanılır.
static bool apAgKur(IPAddress ip, bool paylas) {
  esp_netif_t* n = WiFi.AP.netif(); if (!n) return false;
  esp_netif_dhcps_stop(n);
  esp_netif_ip_info_t b = {}; b.ip.addr = (uint32_t)ip; b.netmask.addr = (uint32_t)IPAddress(255, 255, 0, 0);
  b.gw.addr = (uint32_t)(paylas ? ip : IPAddress(ip[0], ip[1], 0, 1));
  if (esp_netif_set_ip_info(n, &b) != ESP_OK) return false;
  dhcps_lease_t k = {}; k.enable = true; k.start_ip.addr = (uint32_t)IPAddress(ip[0], ip[1], 0, 11); k.end_ip.addr = (uint32_t)IPAddress(ip[0], ip[1], 0, 110);
  if (esp_netif_dhcps_option(n, ESP_NETIF_OP_SET, ESP_NETIF_REQUESTED_IP_ADDRESS, &k, sizeof k) != ESP_OK) return false;
  esp_netif_dns_info_t d = {}; d.ip.type = ESP_IPADDR_TYPE_V4; d.ip.u_addr.ip4.addr = (uint32_t)(paylas ? IPAddress(8, 8, 8, 8) : ip);
  esp_netif_set_dns_info(n, ESP_NETIF_DNS_MAIN, &d);
  uint8_t ver = 2; esp_netif_dhcps_option(n, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &ver, sizeof ver);   // 2 = DNS adresini dağıt
  return esp_netif_dhcps_start(n) == ESP_OK;
}
static bool onSayili(IPAddress a) { return a[0] == 10 && a[1] == 0; }
static void apUygula() {
  bool kayik = sistem.dd.cakisma; IPAddress ip = kayik ? AP_KAYIK : AP_NORMAL; bool paylas = sistem.genel.netPaylas;
  std::string imza = sistem.apSsid() + "\n" + sistem.apSifre() + (kayik ? "\n1" : "\n0") + (paylas ? "1" : "0");
  if (imza == apImza) return;
  apImza = imza; if (dnsAcik) { dns.stop(); dnsAcik = false; }
  WiFi.softAP(sistem.apSsid().c_str(), sistem.apSifre().c_str(), 6, 0, 10);
  bool ok = false; for (int i = 0; i < 5 && !ok; i++) { delay(100); ok = apAgKur(ip, paylas); }   // ağ açılış olayı DHCP'yi araya girip başlatabilir
  if (paylas) WiFi.AP.enableNAPT(true); else { dns.setErrorReplyCode(DNSReplyCode::NoError); dnsAcik = dns.start(53, "*", ip); }
  sistem.dd.apIp = ip.toString().c_str();
  Serial.printf("AP: %s  IP: %s  %s\n", sistem.apSsid().c_str(), sistem.dd.apIp.c_str(), ok ? "tamam" : "AG HATASI");
}
static void staBaslat() {
  staDeneme = millis() | 1;
  const WifiAyar& w = sistem.wifi; if (w.staSsid.empty()) return;
  IPAddress ip, m, g, d;
  if (!w.staDhcp && ip.fromString(w.staIp.c_str()) && m.fromString(w.staMaske.c_str()) && g.fromString(w.staGecit.c_str())) { if (!d.fromString(w.staDns.c_str())) d = g; WiFi.config(ip, g, m, d); }
  else WiFi.config(IPAddress((uint32_t)0), IPAddress((uint32_t)0), IPAddress((uint32_t)0));
  WiFi.begin(w.staSsid.c_str(), w.staSifre.empty() ? nullptr : w.staSifre.c_str());
}
static void wifiDongu() {
  uint32_t m = millis();
  if (uygulananRev != sistem.wifiRev) {                      // yanıtın tarayıcıya ulaşması için kısa gecikme
    if (!apDegisim) apDegisim = m | 1;
    if (m - apDegisim > 1500 || !uygulananRev) {
      uygulananRev = sistem.wifiRev; apDegisim = 0; const WifiAyar& w = sistem.wifi;
      std::string imza = w.staSsid + "\n" + w.staSifre + (w.staDhcp ? "\nD" : "\n" + w.staIp + w.staMaske + w.staGecit + w.staDns);
      bool staDegisti = imza != staImza;
      if (staDegisti) { staImza = imza; WiFi.disconnect(); staHata = 0; IPAddress ip; sistem.dd.cakisma = !w.staSsid.empty() && !w.staDhcp && ip.fromString(w.staIp.c_str()) && onSayili(ip); }
      apUygula(); if (staDegisti) staBaslat();
    }
  }
  bool bagli = WiFi.status() == WL_CONNECTED;
  if (bagli) {
    staHata = 0;
    if (!sistem.dd.sta) { configTime(0, 0, "pool.ntp.org", "time.google.com"); Serial.printf("Ev ağı IP: %s\n", WiFi.localIP().toString().c_str()); }
    if (onSayili(WiFi.localIP()) && !sistem.dd.cakisma) { sistem.dd.cakisma = true; apUygula(); }   // ev ağı da 10.0.x.x ise yerel ağ 10.10.0.x'e kayar
  } else if (!sistem.wifi.staSsid.empty() && m - staDeneme > (staHata < 5 ? 45000u : 300000u) && WiFi.scanComplete() != WIFI_SCAN_RUNNING) { staHata++; staBaslat(); }
  sistem.dd.sta = bagli; sistem.dd.staIp = bagli ? WiFi.localIP().toString().c_str() : ""; sistem.dd.staRssi = bagli ? WiFi.RSSI() : 0; sistem.dd.apIstemci = WiFi.softAPgetStationNum();
}

// ---------------------------------------------------------------- web sunucusu (ayrı görevde çalışır, kontrol döngüsünü bekletmez)
static bool otaYetki = false;
static void sayfa() {
  sunucu.sendHeader("Content-Encoding", "gzip"); sunucu.sendHeader("Cache-Control", "no-cache");
  sunucu.send_P(200, "text/html; charset=utf-8", (PGM_P)WEB_ARAYUZ, WEB_ARAYUZ_BOY);
}
static void istek() {
  String yol = sunucu.uri();
  if (yol == "/" || yol == "/index.html") { sayfa(); return; }
  if (!yol.startsWith("/api/")) { sunucu.sendHeader("Location", String("http://") + sunucu.client().localIP().toString() + "/"); sunucu.send(302, "text/plain", ""); return; }
  Istek q; q.yontem = sunucu.method() == HTTP_POST ? "POST" : "GET"; q.yol = yol.c_str(); q.govde = sunucu.arg("plain").c_str();
  if (sunucu.hasArg("id")) q.sorgu = std::string("id=") + sunucu.arg("id").c_str();
  q.yetki = sunucu.header("Authorization").c_str(); q.imza = sunucu.header("X-Imza").c_str();
  Yanit y; { Kilitle k; y = sistem.api(q); }
  if (!y.imza.empty()) sunucu.sendHeader("X-Imza", y.imza.c_str());
  sunucu.sendHeader("Cache-Control", "no-store"); sunucu.send_P(y.kod, "application/json", y.govde.data(), y.govde.size());
}
static void otaBitti() {
  bool ok = otaYetki && !Update.hasError() && Update.isFinished();
  sunucu.send(!otaYetki ? 401 : ok ? 200 : 500, "application/json", ok ? "{\"tamam\":true}" : "{\"hata\":\"Güncelleme yüklenemedi. Doğru .bin dosyasını seçin.\"}");
  if (ok) esp.yenidenBaslat();
}
static void otaParca() {
  HTTPUpload& u = sunucu.upload();
  if (u.status == UPLOAD_FILE_START) {
    { Kilitle k; otaYetki = sistem.lisans && sistem.girisGecerli(sunucu.header("Authorization").c_str()); }
    if (otaYetki) Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (!otaYetki) return;
  else if (u.status == UPLOAD_FILE_WRITE) Update.write(u.buf, u.currentSize);
  else if (u.status == UPLOAD_FILE_END) Update.end(true);
  else if (u.status == UPLOAD_FILE_ABORTED) Update.abort();
}
static void webGorevi(void*) {
  const char* b[] = {"Authorization", "X-Imza"}; sunucu.collectHeaders(b, 2);
  sunucu.on("/api/guncelle", HTTP_POST, otaBitti, otaParca);
  sunucu.onNotFound(istek); sunucu.begin();
  for (;;) { sunucu.handleClient(); { Kilitle k; if (dnsAcik) dns.processNextRequest(); } vTaskDelay(pdMS_TO_TICKS(2)); }
}

// ---------------------------------------------------------------- LCD
static std::string sade(const std::string& s) {              // LCD Türkçe harf göstermez
  static const char* t[][2] = {{"ç","c"},{"Ç","C"},{"ğ","g"},{"Ğ","G"},{"ı","i"},{"İ","I"},{"ö","o"},{"Ö","O"},{"ş","s"},{"Ş","S"},{"ü","u"},{"Ü","U"}};
  std::string r = s; for (auto& p : t) for (size_t k; (k = r.find(p[0])) != std::string::npos;) r.replace(k, 2, p[1]); return r;
}
static void lcdCiz() {
  if (!lcd.adr) return;
  char t[32]; uint32_t s = esp.saat(); time_t z = s; struct tm g; gmtime_r(&z, &g);
  if (s) snprintf(t, sizeof t, "%02d.%02d.%04d  %02d:%02d", g.tm_mday, g.tm_mon + 1, g.tm_year + 1900, g.tm_hour, g.tm_min); else strcpy(t, "SAAT AYARLANMADI");
  lcd.satir(0, t);
  std::string v = "Vana:"; for (int i = 0; i < VANA_SAYISI; i++) if (sistem.c[i].acik) v += " " + std::to_string(i + 1);
  lcd.satir(1, sistem.durduruldu ? "ACIL DURDURMA" : v.size() > 5 ? v : "Vanalar kapali");
  std::string a = "Alarm yok"; for (auto& x : sistem.alarm) if (x.aktif) a = sade(x.mesaj);
  lcd.satir(2, a); lcd.satir(3, sistem.lisans ? "IP: " + sistem.dd.apIp : "Seri anahtari girin");
}

// ---------------------------------------------------------------- kurulum ve döngü
void ntpOldu(struct timeval*) { ntpGeldi = true; }

void setup() {
  Serial.begin(115200); pinMode(PIN_LED, OUTPUT); pinMode(PIN_DUGME, INPUT_PULLUP);
  kilit = xSemaphoreCreateRecursiveMutex();
  Wire.begin(PIN_SDA, PIN_SCL, 100000); Wire.setTimeOut(50);
  role.basla(true);                                          // ayarlar okunmadan önce röleler güvenli konumda
  if (!LittleFS.begin(true)) Serial.println("Dosya sistemi açılamadı!");
  uint32_t s = rtc.oku(); if (s) { esp.saatKur(s); sistem.dd.saatKaynak = "DS3231"; }
  sistem.basla(); role.basla(sistem.genel.roleTers);
  lcd.basla(); gsm.basla(PIN_GSM_RX, PIN_GSM_TX);
  for (int i = 0; i < DEBI_SAYISI; i++) { pinMode(PIN_DEBI[i], INPUT_PULLUP); attachInterruptArg(PIN_DEBI[i], debiKesme, (void*)(intptr_t)i, FALLING); }
  WiFi.persistent(false); WiFi.mode(WIFI_AP_STA); WiFi.setAutoReconnect(false); WiFi.setSleep(false);
  sntp_set_time_sync_notification_cb(ntpOldu);
  wifiDongu();
  if (MDNS.begin("bozkurt")) MDNS.addService("http", "tcp", 80);
  xTaskCreatePinnedToCore(webGorevi, "web", 12288, nullptr, 1, nullptr, 1);
  esp_task_wdt_config_t wd = {}; wd.timeout_ms = 30000; wd.trigger_panic = true;   // yazılım takılırsa 30 sn'de yeniden başlar
  if (esp_task_wdt_reconfigure(&wd) != ESP_OK) esp_task_wdt_init(&wd);
  esp_task_wdt_add(nullptr);
  Serial.printf("Bozkurt Bahçe Sulama %s hazır. Seri no: %s\n", BBS_SURUM, esp.seriNo().c_str());
}

void loop() {
  static uint32_t sonTik = millis(), sonRtc = 0, dugme = 0; static uint32_t onceki[DEBI_SAYISI] = {0}; static uint8_t sayac = 0;
  uint32_t m = millis(); esp_task_wdt_reset();
  if (m - sonTik >= 1000) {
    uint32_t gecen = m - sonTik; sonTik = m; Kilitle k;
    uint32_t fark[DEBI_SAYISI]; for (int i = 0; i < DEBI_SAYISI; i++) { uint32_t d = darbe[i]; fark[i] = d - onceki[i]; onceki[i] = d; }
    sistem.dd.roleKart = role.tamam; sistem.dd.gsm = gsm.var; sistem.dd.gsmKayit = gsm.kayitli; sistem.dd.gsmSinyal = gsm.sinyal; sistem.dd.bosBellek = ESP.getFreeHeap();
    if (!sonRtc || m - sonRtc > 60000) { sonRtc = m | 1; rtc.oku(); sistem.dd.rtc = rtc.tamam; }
    if (ntpGeldi) { ntpGeldi = false; rtc.yaz(esp.saat()); sistem.dd.saatKaynak = "internet"; }
    sistem.akis(fark, gecen); sistem.tik(); wifiDongu();
    if (++sayac % 2 == 0) lcdCiz();
    bool alarmVar = false; for (auto& a : sistem.alarm) if (a.aktif) alarmVar = true;
    digitalWrite(PIN_LED, alarmVar ? sayac % 2 : HIGH);
  }
  { Kilitle k;                                               // röleler her döngüde güncellenir: komut anında uygulanır
    static uint32_t sonYaz = 0, sonMaske = ~0u; uint32_t r = sistem.roleMaskesi();
    if (r != sonMaske || m - sonYaz > 1000) { sonYaz = m; sonMaske = r; role.yaz((uint16_t)r, sistem.genel.roleTers); }
    bool kuyruk = !sistem.smsKuyruk.empty();
    int g = gsm.dongu(kuyruk ? &sistem.smsKuyruk[0].no : nullptr, kuyruk ? &sistem.smsKuyruk[0].metin : nullptr);
    if (g) sistem.smsSonuc(g > 0);
  }
  if (digitalRead(PIN_DUGME) == LOW) { if (!dugme) dugme = m | 1; else if (dugme != 1 && m - dugme > 10000) { dugme = 1; Kilitle k; sistem.sifreSifirla(); Serial.println("Şifreler fabrika ayarına döndü."); } } else dugme = 0;
  if (baslatZaman && m - baslatZaman > 1500) { role.yaz(0, sistem.genel.roleTers); ESP.restart(); }
  delay(20);
}
