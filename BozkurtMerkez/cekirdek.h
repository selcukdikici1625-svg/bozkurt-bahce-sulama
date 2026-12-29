// Bozkurt Bahçe Sulama - merkez çekirdeği.
// Donanımdan bağımsızdır: aynı kod ESP32'de ve bilgisayardaki testlerde çalışır.
#pragma once
#include <ArduinoJson.h>
#include <math.h>
#include <stdint.h>
#include <string>
#include <vector>

#define BBS_SURUM "1.0.0"
#define FABRIKA_SSID "BOZKURT BAHÇE SULAMA"
#define FABRIKA_SIFRE "123456789"

enum CikisTip : uint8_t { VANA, ISITICI, FAN, POMPA, SIREN, MODUL };
constexpr int VANA_SAYISI = 10, CIKIS_SAYISI = 20, KABLOLU_CIKIS = 16, PROGRAM_SAYISI = 4;
constexpr int DUGUM_SAYISI = 32, DEBI_SAYISI = 10, BOLGE_SAYISI = 8, SMS_NO_SAYISI = 5, GECMIS_NOKTA = 96;
// Çıkışlar: 0-9 vana, 10-11 ısıtıcı, 12-13 fan, 14 pompa, 15 siren, 16-19 kablosuz ısıtıcı modülü

enum Nicelik : uint8_t { TOPRAK_NEM, HAVA_NEM, SICAKLIK };
enum DugumTip : uint8_t { D_BILINMEZ, D_SICAKLIK, D_HAVA, D_TOPRAK, D_ISITICI };

struct Kosul { bool kul = false; uint8_t yon = 0; float alt = 0, ust = 0; };  // yon 0: altına inince aç, 1: üstüne çıkınca aç
struct Program {
  bool aktif = false;
  uint8_t gunler = 127;                 // bit0 = Pazartesi
  uint32_t tarih1 = 0, tarih2 = 0;      // yyyyaagg, 0 = sınırsız
  uint16_t bas = 360, bit = 390;        // gün içi dakika; bas > bit ise gece yarısını aşar, eşitse tüm gün
  Kosul k[3];                           // Nicelik sırasıyla
  uint8_t mantik = 0;                   // 0: hepsi (VE), 1: herhangi biri (VEYA)
  bool veriYoksaCalis = false;
  uint8_t mandal = 0;                   // çalışma anı: histerezis durumu
};
struct Cikis {
  std::string ad;
  bool aktif = true;
  float x = 0, y = 0;                   // plan üzerindeki konum (m)
  int8_t sensor[3] = {-1, -1, -1};      // Nicelik başına düğüm, -1 = en yakın
  uint16_t maxDk = 0;                   // 0 = sınırsız
  int8_t debi = -1;                     // debimetre girişi 0-9, -1 yok
  float debiMin = 1, debiMaks = 0;
  std::string mac;                      // kablosuz modül
  Program p[PROGRAM_SAYISI];
  // çalışma anı
  bool acik = false, kilit = false, veriYok = false, kesildi = false;
  uint8_t manuel = 0;                   // 1: elle açık, 2: elle kapalı (otomatik istek bitene dek)
  uint32_t manuelBit = 0, acilis = 0, akissiz = 0;
  float sicBas = NAN;
  double litreBugun = 0, litreToplam = 0;
};
struct Nokta { int16_t v[3]; };         // x10, INT16_MIN = yok
struct Dugum {
  bool var = false;
  std::string mac, ad, model, rol, ip, anahtar;
  uint8_t tip = 0;
  float x = 0, y = 0;
  int8_t yedek = -1;                    // elle seçilen yedek sensör, -1 = haritada en yakın
  uint16_t aralik = 900;
  uint16_t kuru = 2600, islak = 1100;   // kapasitif prob kalibrasyonu (mV)
  float sicAlt = NAN, sicUst = NAN;     // düğüme özel alarm sınırı; NAN = genel ayar
  uint32_t wv = 0;                      // düğümün kaydettiği wifi sürümü
  // çalışma anı
  float v[3] = {NAN, NAN, NAN};
  uint16_t ham = 0, pil = 0;
  int8_t rssi = 0;
  bool gorulmus = false, imzaHata = false, role = false;
  uint32_t son = 0, ilk = 0;
  std::string surum;
  std::vector<Nokta> gecmis;
};
struct Bulunan { std::string mac, model, surum; uint8_t tip; uint32_t son; int8_t rssi; bool secildi; };
struct Bolge { std::string ad; float x, y, w, h; uint8_t tur; };  // tur 0: sera, 1: bahçe
struct Alarm {
  uint32_t no; std::string kod, mesaj; int16_t kaynak; uint8_t seviye;  // 0 bilgi 1 uyarı 2 kritik
  uint32_t bas, bit; bool aktif, onay;
};
struct Sms { std::string no, metin; uint8_t deneme; };

struct Genel {
  std::string ad = "Bozkurt Bahçe Sulama";
  float planW = 40, planH = 24;
  uint16_t akisGecikme = 25;            // sn: vana açıldıktan sonra akış beklenir
  bool akisKapat = true;                // akış yoksa vanayı kapat ve kilitle
  float kacakEsik = 0.5f;               // L/dk
  float darbeLitre = 450;               // debimetre darbe/litre
  float donma = 2, asiri = 45;          // genel sıcaklık alarmı
  uint16_t pilDusuk = 6900, pilBitti = 6000;  // mV
  bool izleSerbest = false;             // izleme ekranı girişsiz açılsın mı
  bool netPaylas = false;               // interneti yerel ağa paylaş
  bool roleTers = true;                 // röle kartı LOW ile çeker
  bool siren = true;
};
struct WifiAyar {
  std::string ssid = FABRIKA_SSID, sifre = FABRIKA_SIFRE, eskiSsid, eskiSifre;
  std::string yeniSsid, yeniSifre; bool bekliyor = false;
  uint32_t surum = 1;
  std::string staSsid, staSifre; bool staDhcp = true;
  std::string staIp = "10.0.0.10", staMaske = "255.255.0.0", staGecit = "10.0.0.1", staDns = "8.8.8.8";
};
struct SmsAyar { bool aktif = false; uint8_t seviye = 2; bool duzeldi = true; std::string no[SMS_NO_SAYISI]; };

struct DonanimDurum {                   // donanım katmanının doldurduğu bilgiler
  bool roleKart = true, rtc = true, gsm = false, gsmKayit = false, sta = false, cakisma = false;
  int gsmSinyal = 0, staRssi = 0, apIstemci = 0;
  uint32_t bosBellek = 0;
  std::string staIp, apIp = "10.0.0.10", saatKaynak = "yok";
};

struct Donanim {                        // çekirdeğin donanımdan istedikleri
  virtual ~Donanim() {}
  virtual uint32_t ms() = 0;
  virtual uint32_t saat() = 0;          // yerel saat (1970'ten beri sn), 0 = bilinmiyor
  virtual void saatAyarla(uint32_t) = 0;
  virtual void rastgele(uint8_t*, size_t) = 0;
  virtual bool dosyaOku(const char*, std::string&) = 0;
  virtual bool dosyaYaz(const char*, const std::string&) = 0;
  virtual std::string seriNo() = 0;
  virtual std::string wifiTara() = 0;   // JSON; tarama arka planda sürer
  virtual void yenidenBaslat() = 0;
};

struct Istek { std::string yontem, yol, sorgu, govde, yetki, imza; };
struct Yanit { int kod = 200; std::string govde, imza; };

class Sistem {
 public:
  explicit Sistem(Donanim& d) : hal(d) {}
  void basla();
  void tik();                                     // saniyede bir
  void akis(const uint32_t darbe[DEBI_SAYISI], uint32_t gecenMs);
  Yanit api(const Istek&);
  uint32_t roleMaskesi() const;                   // bit i = kablolu çıkış i açık
  bool girisGecerli(const std::string& yetki);

  // WiFi katmanı için
  std::string apSsid(), apSifre();                // geçici kurtarma modu dahil etkin değerler
  // SMS katmanı için
  std::vector<Sms> smsKuyruk; bool smsSonuc(bool tamam);

  float oku(int cikis, int nic, int* kullanilan = nullptr);
  bool gecerli(int d, int nic);
  void alarmKur(const char* kod, int kaynak, int seviye, const std::string& mesaj);
  void alarmKaldir(const char* kod, int kaynak);
  bool alarmAktif(const char* kod, int kaynak);
  void kaydet(bool hemen = false);
  void sifreSifirla();
  std::string disaAktar();
  bool iceAktar(const std::string&, bool yedek);

  Donanim& hal; DonanimDurum dd;
  Genel genel; WifiAyar wifi; SmsAyar sms;
  Cikis c[CIKIS_SAYISI]; Dugum d[DUGUM_SAYISI];
  std::vector<Bolge> bolge; std::vector<Alarm> alarm; std::vector<Bulunan> bulunan;
  float debi[DEBI_SAYISI] = {0};
  bool durduruldu = false, lisans = false; uint32_t rev = 1, wifiRev = 1;
  uint32_t araBit = 0; bool otoEsle = true;       // eşleştirme penceresi
  uint32_t geciciBit = 0; bool geciciFabrika = false;

 private:
  std::string parolaTuz, parolaOzet, gizli;
  uint32_t kayitZaman = 0, alarmKayit = 0, alarmNo = 1, sonGecmis = 0, sonSayac = 0, uygulaZaman = 0;
  uint32_t kacakBas[DEBI_SAYISI] = {0}; uint32_t bugun = 0;
  uint8_t hataliGiris = 0; uint32_t girisKilit = 0;
  std::vector<std::pair<std::string, uint32_t>> smsSon;

  bool otomatik(Cikis&, int i, uint32_t saat, std::string* neden);
  bool pencerede(const Program&, uint32_t saat);
  void ac(int i, bool durum);
  void alarmDenetle(); void sifreDenetle(); void gunDenetle(uint32_t saat);
  void parolaYaz(const std::string&); bool parolaDogru(const std::string&);
  void smsEkle(const std::string&);
  int dugumBul(const std::string& mac);
  int esle(const std::string& mac, uint8_t tip, const std::string& model);
  Yanit dugumRapor(const Istek&);
  std::string durumJson(); std::string ayarJson();
  void cikisYaz(int i, JsonObjectConst); void dugumYaz(int i, JsonObjectConst);
  void sayacKaydet();
  std::string bolgeAdi(float x, float y);
  std::string konum(int cikis);
};
