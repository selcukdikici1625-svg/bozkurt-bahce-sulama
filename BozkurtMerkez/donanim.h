// Merkez kartındaki parçaların sürücüleri: röle genişletici, saat, LCD, GSM
#pragma once
#include <Arduino.h>
#include <string>

bool i2cVar(uint8_t adres);

struct RoleKarti {                       // MCP23017, 16 çıkış
  bool tamam = false;
  bool basla(bool ters);
  bool yaz(uint16_t maske, bool ters);   // çip kendi kendine sıfırlandıysa yeniden kurar
 private:
  bool yazac(uint8_t r, uint8_t a, uint8_t b);
  bool oku(uint8_t r, uint8_t& a, uint8_t& b);
};

struct SaatCipi {                        // DS3231, yerel saat tutar
  bool tamam = false;
  uint32_t oku();                        // 0 = geçersiz
  bool yaz(uint32_t yerel);
};

struct Lcd {                             // PCF8574'lü 20x4 LCD (isteğe bağlı)
  uint8_t adr = 0;
  void basla();
  void satir(uint8_t n, std::string metin);
 private:
  void yarim(uint8_t v, bool rs);
  void bayt(uint8_t v, bool rs);
};

struct Gsm {                             // AT komutlu modem: SIM A7670E, SIM800C vb.
  bool var = false, kayitli = false; int sinyal = 0;
  void basla(int rx, int tx);
  // Her döngüde çağrılır. Gönderim biterse 1 (başarılı) veya -1 (hata), aksi hâlde 0 döner.
  int dongu(const std::string* no, const std::string* metin);
 private:
  enum { YOKLA, KUR, BOSTA, NUMARA, METIN } durum = YOKLA;
  uint32_t zaman = 0, sonYoklama = 0; int adim = 0; String tampon;
  void komut(const char* k);
  bool bekle(const char* s) { return tampon.indexOf(s) >= 0; }
};
