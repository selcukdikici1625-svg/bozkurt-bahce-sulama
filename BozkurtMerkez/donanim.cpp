#include "donanim.h"
#include "ayar_donanim.h"
#include <Wire.h>
#include <time.h>

bool i2cVar(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

// ---------------- MCP23017
bool RoleKarti::yazac(uint8_t r, uint8_t a, uint8_t b) { Wire.beginTransmission(ADR_MCP); Wire.write(r); Wire.write(a); Wire.write(b); return Wire.endTransmission() == 0; }
bool RoleKarti::oku(uint8_t r, uint8_t& a, uint8_t& b) {
  Wire.beginTransmission(ADR_MCP); Wire.write(r); if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)ADR_MCP, 2) != 2) return false;
  a = Wire.read(); b = Wire.read(); return true;
}
bool RoleKarti::basla(bool ters) {
  uint8_t kapali = ters ? 0xFF : 0;
  tamam = yazac(0x14, kapali, kapali) && yazac(0x00, 0, 0);   // önce OLAT=kapalı, sonra çıkış yönü: röleler açılışta çekmez
  return tamam;
}
bool RoleKarti::yaz(uint16_t m, bool ters) {
  uint16_t v = ters ? ~m : m; uint8_t a, b;
  if (!oku(0x00, a, b)) { tamam = false; return false; }
  if ((a || b) && !basla(ters)) return false;                 // yön yazacı değişmişse çip sıfırlanmıştır
  tamam = yazac(0x14, v & 0xFF, v >> 8) && oku(0x14, a, b) && a == (v & 0xFF) && b == (v >> 8);
  return tamam;
}

// ---------------- DS3231
static uint8_t bcd(uint8_t v) { return v / 10 << 4 | v % 10; }
static uint8_t cozBcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
uint32_t SaatCipi::oku() {
  Wire.beginTransmission(ADR_RTC); Wire.write(0x0F);
  tamam = Wire.endTransmission(false) == 0 && Wire.requestFrom(ADR_RTC, 1) == 1; if (!tamam) return 0;
  if (Wire.read() & 0x80) return 0;                           // pil bitmiş, saat durmuş
  Wire.beginTransmission(ADR_RTC); Wire.write(0); Wire.endTransmission(false);
  if (Wire.requestFrom(ADR_RTC, 7) != 7) return 0;
  uint8_t r[7]; for (auto& x : r) x = Wire.read();
  struct tm t = {}; t.tm_sec = cozBcd(r[0] & 0x7F); t.tm_min = cozBcd(r[1]); t.tm_hour = cozBcd(r[2] & 0x3F);
  t.tm_mday = cozBcd(r[4]); t.tm_mon = cozBcd(r[5] & 0x1F) - 1; t.tm_year = cozBcd(r[6]) + 100;
  time_t s = mktime(&t);                                      // sistem saat dilimi UTC'dir, yerel saat düz sayılır
  return s > 1735689600 ? (uint32_t)s : 0;
}
bool SaatCipi::yaz(uint32_t yerel) {
  time_t z = yerel; struct tm t; gmtime_r(&z, &t);
  Wire.beginTransmission(ADR_RTC); Wire.write(0);
  Wire.write(bcd(t.tm_sec)); Wire.write(bcd(t.tm_min)); Wire.write(bcd(t.tm_hour)); Wire.write(t.tm_wday ? t.tm_wday : 7);
  Wire.write(bcd(t.tm_mday)); Wire.write(bcd(t.tm_mon + 1)); Wire.write(bcd(t.tm_year % 100));
  if (Wire.endTransmission() != 0) return false;
  Wire.beginTransmission(ADR_RTC); Wire.write(0x0E); Wire.write(0x1C); Wire.write(0x00); return Wire.endTransmission() == 0;   // "saat durdu" bayrağını sil
}

// ---------------- LCD (HD44780, 4 bit, PCF8574)
void Lcd::yarim(uint8_t v, bool rs) {
  uint8_t b = (v & 0xF0) | 0x08 | (rs ? 1 : 0);
  Wire.beginTransmission(adr); Wire.write(b | 4); Wire.write(b); Wire.endTransmission();
}
void Lcd::bayt(uint8_t v, bool rs) { yarim(v, rs); yarim(v << 4, rs); }
void Lcd::basla() {
  adr = i2cVar(0x27) ? 0x27 : i2cVar(0x3F) ? 0x3F : 0; if (!adr) return;
  delay(50); yarim(0x30, false); delay(5); yarim(0x30, false); delay(1); yarim(0x30, false); delay(1); yarim(0x20, false);
  for (uint8_t k : {0x28, 0x0C, 0x06, 0x01}) { bayt(k, false); delay(2); }
}
void Lcd::satir(uint8_t n, std::string m) {
  if (!adr) return;
  static const uint8_t bas[4] = {0x00, 0x40, 0x14, 0x54};
  m.resize(20, ' '); bayt(0x80 | bas[n & 3], false); for (char c : m) bayt((uint8_t)c, true);
}

// ---------------- GSM
void Gsm::basla(int rx, int tx) { Serial2.setRxBufferSize(512); Serial2.begin(115200, SERIAL_8N1, rx, tx); }
void Gsm::komut(const char* k) { tampon = ""; Serial2.print(k); Serial2.print("\r"); zaman = millis(); }
int Gsm::dongu(const std::string* no, const std::string* metin) {
  while (Serial2.available()) { tampon += (char)Serial2.read(); if (tampon.length() > 400) tampon.remove(0, 200); }
  uint32_t gecen = millis() - zaman;
  switch (durum) {
    case YOKLA:
      if (bekle("OK")) { var = true; durum = KUR; adim = 0; komut("ATE0"); }
      else if (gecen > (var ? 3000u : 10000u)) { komut("AT"); if (var && ++adim > 5) { var = kayitli = false; adim = 0; } }
      break;
    case KUR: {
      static const char* k[] = {"AT+CMGF=1", "AT+CSCS=\"GSM\"", "AT+CNMI=0,0,0,0,0"};
      if (bekle("OK") || bekle("ERROR") || gecen > 3000) { if (adim < 3) komut(k[adim++]); else { durum = BOSTA; tampon = ""; sonYoklama = 0; adim = 0; } }
      break; }
    case BOSTA: {
      int p;
      if ((p = tampon.indexOf("+CSQ:")) >= 0 && bekle("OK")) { int q = tampon.substring(p + 5).toInt(); sinyal = q == 99 ? 0 : q * 100 / 31; komut("AT+CREG?"); adim = 1; break; }
      if ((p = tampon.indexOf("+CREG:")) >= 0 && bekle("OK")) { int v = tampon.indexOf(',', p); int d = v > 0 ? tampon.substring(v + 1).toInt() : 0; kayitli = d == 1 || d == 5; if (!kayitli && adim == 1) { komut("AT+CEREG?"); adim = 2; } else { tampon = ""; adim = 0; } break; }
      if ((p = tampon.indexOf("+CEREG:")) >= 0 && bekle("OK")) { int v = tampon.indexOf(',', p); int d = v > 0 ? tampon.substring(v + 1).toInt() : 0; kayitli = d == 1 || d == 5; tampon = ""; adim = 0; break; }
      if (adim && gecen < 5000) break;                       // yoklama yanıtı bekleniyor
      if (adim) { adim = 0; durum = YOKLA; komut("AT"); break; }
      if (no && kayitli) { String s = String("AT+CMGS=\"") + no->c_str() + "\""; komut(s.c_str()); durum = NUMARA; break; }
      if (!sonYoklama || millis() - sonYoklama > 30000) { sonYoklama = millis() | 1; komut("AT+CSQ"); adim = 3; }
      break; }
    case NUMARA:
      if (bekle(">") && metin) { tampon = ""; Serial2.print(metin->c_str()); Serial2.write(0x1A); zaman = millis(); durum = METIN; }
      else if (bekle("ERROR") || gecen > 10000) { Serial2.write(0x1B); durum = BOSTA; tampon = ""; return -1; }
      break;
    case METIN:
      if (bekle("+CMGS:")) { durum = BOSTA; tampon = ""; return 1; }
      if (bekle("ERROR") || gecen > 60000) { durum = BOSTA; tampon = ""; return -1; }
      break;
  }
  return 0;
}
