#include "cekirdek.h"
#include "kripto.h"
#include "lisans.h"
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

using std::string;

// ---------------------------------------------------------------- yardımcılar
static CikisTip tipi(int i) {
  if (i < 10) return VANA;
  if (i < 12) return ISITICI;
  if (i < 14) return FAN;
  if (i == 14) return POMPA;
  if (i == 15) return SIREN;
  return MODUL;
}
static string bicim(const char* f, double a, double b = 0, double c = 0) { char t[160]; snprintf(t, sizeof t, f, a, b, c); return t; }
static bool gecti(uint32_t simdi, uint32_t hedef) { return (int32_t)(simdi - hedef) >= 0; }
static uint32_t sifirsiz(uint32_t v) { return v ? v : 1; }

struct Tarih { int y, a, g, sa, dk, hg; };           // hg: 0 = Pazartesi
static Tarih tarihe(uint32_t s) {
  int64_t gun = s / 86400, z = gun + 719468, era = z / 146097; unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe/1460 + doe/36524 - doe/146096) / 365, doy = doe - (365*yoe + yoe/4 - yoe/100), mp = (5*doy + 2)/153;
  Tarih t; t.g = doy - (153*mp + 2)/5 + 1; t.a = mp < 10 ? mp + 3 : mp - 9; t.y = (int)(yoe + era*400) + (t.a <= 2);
  t.sa = s % 86400 / 3600; t.dk = s % 3600 / 60; t.hg = (gun + 3) % 7; return t;
}
static uint32_t ymd(uint32_t s) { Tarih t = tarihe(s); return t.y * 10000u + t.a * 100u + t.g; }

template <class T> static void al(JsonObjectConst j, const char* k, T& v) { if (!j[k].isNull()) v = j[k].as<T>(); }
template <class T> static void alS(JsonObjectConst j, const char* k, T& v, double enaz, double encok) {
  if (j[k].is<double>()) { double x = j[k].as<double>(); v = (T)(x < enaz ? enaz : x > encok ? encok : x); }
}
static void alM(JsonObjectConst j, const char* k, string& v, size_t enuzun) {
  if (!j[k].is<const char*>()) return;
  string s = j[k].as<string>();
  if (s.size() > enuzun) { s.resize(enuzun); while (!s.empty() && ((uint8_t)s.back() & 0xC0) == 0x80) s.pop_back(); if (!s.empty() && (uint8_t)s.back() >= 0xC0) s.pop_back(); }
  v = s;
}
static void alNan(JsonObjectConst j, const char* k, float& v) {
  if (j[k].isUnbound()) return;
  v = j[k].is<float>() ? j[k].as<float>() : NAN;
}
static bool ipCoz(const string& s, uint8_t* o) {
  unsigned a, b, c, d; char x;
  if (sscanf(s.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &x) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return false;
  o[0] = a; o[1] = b; o[2] = c; o[3] = d; return true;
}
static string macDuzelt(const string& m) {
  string r; for (char ch : m) if (isxdigit((unsigned char)ch)) r += (char)toupper((unsigned char)ch);
  return r.size() == 12 ? r : "";
}
static string asciiyeCevir(const string& s) {          // SMS (GSM 7 bit) için
  static const char* t[][2] = {{"ç","c"},{"Ç","C"},{"ğ","g"},{"Ğ","G"},{"ı","i"},{"İ","I"},{"ö","o"},{"Ö","O"},{"ş","s"},{"Ş","S"},{"ü","u"},{"Ü","U"},{"°",""},{"–","-"}};
  string r;
  for (size_t i = 0; i < s.size();) {
    if ((uint8_t)s[i] < 0x80) { r += (uint8_t)s[i] < 32 ? ' ' : s[i]; i++; continue; }
    bool b = false;
    for (auto& p : t) { size_t n = strlen(p[0]); if (s.compare(i, n, p[0]) == 0) { r += p[1]; i += n; b = true; break; } }
    if (!b) { i++; while (i < s.size() && ((uint8_t)s[i] & 0xC0) == 0x80) i++; r += '?'; }
  }
  return r;
}

// ---------------------------------------------------------------- başlangıç / kayıt
void Sistem::basla() {
  for (int i = 0; i < CIKIS_SAYISI; i++) {
    Cikis& o = c[i]; char t[32];
    switch (tipi(i)) {
      case VANA: snprintf(t, sizeof t, "Vana %d", i + 1); o.maxDk = 120; break;
      case ISITICI: snprintf(t, sizeof t, "Isıtıcı %d", i - 9); break;
      case FAN: snprintf(t, sizeof t, "Fan %d", i - 11); break;
      case POMPA: strcpy(t, "Pompa"); break;
      case SIREN: strcpy(t, "Siren"); break;
      default: snprintf(t, sizeof t, "Isıtıcı modülü %d", i - 15); o.aktif = false;
    }
    o.ad = t; o.x = 4 + (i % 10) * 3.5f; o.y = i < 10 ? 12 : 20;
  }
  bolge = {{"Sera 1", 1, 1, 24, 22, 0}, {"Bahçe", 26, 1, 13, 22, 1}};
  string s;
  bool okundu = hal.dosyaOku("/ayar.json", s) && iceAktar(s, false);
  if (!okundu) {
    uint8_t r[16]; hal.rastgele(r, 16); gizli = kripto::hex(r, 16);
    parolaYaz("12345678");
    kaydet(true);
  }
  if (hal.dosyaOku("/alarm.json", s)) {
    JsonDocument j;
    if (!deserializeJson(j, s)) for (JsonObjectConst a : j.as<JsonArrayConst>()) {
      Alarm q; q.no = a["no"]; q.kod = a["k"].as<string>(); q.mesaj = a["m"].as<string>(); q.kaynak = a["kay"]; q.seviye = a["s"];
      q.bas = a["b"]; q.bit = a["e"]; q.aktif = false; q.onay = true; if (!q.bit) q.bit = q.bas;
      alarm.push_back(q); if (q.no >= alarmNo) alarmNo = q.no + 1;
    }
  }
  if (hal.dosyaOku("/sayac.json", s)) {
    JsonDocument j;
    if (!deserializeJson(j, s)) { bugun = j["gun"]; for (int i = 0; i < 10; i++) { c[i].litreBugun = j["b"][i]; c[i].litreToplam = j["t"][i]; } }
  }
  uint32_t m = hal.ms();
  for (auto& x : d) { x.son = m; x.ilk = m; }
  sonGecmis = sonSayac = m;
}

static void kosulYaz(JsonObject j, const Kosul& k) {
  if (!k.kul && k.alt == 0 && k.ust == 0) return;
  j["kul"] = k.kul; j["yon"] = k.yon; j["alt"] = k.alt; j["ust"] = k.ust; }

static void cikisJson(JsonObject j, const Cikis& o, int i) {
  j["i"] = i; j["tip"] = (int)tipi(i); j["ad"] = o.ad; j["aktif"] = o.aktif; j["x"] = o.x; j["y"] = o.y; j["maxDk"] = o.maxDk;
  j["debi"] = o.debi; j["debiMin"] = o.debiMin; j["debiMaks"] = o.debiMaks; j["mac"] = o.mac;
  for (int n = 0; n < 3; n++) j["sensor"][n] = o.sensor[n];
  JsonArray pa = j["p"].to<JsonArray>();
  int son = PROGRAM_SAYISI;                            // sondaki boş programlar yazılmaz (bellek tasarrufu)
  while (son && !o.p[son-1].aktif && !o.p[son-1].k[0].kul && !o.p[son-1].k[1].kul && !o.p[son-1].k[2].kul && o.p[son-1].bas == 360 && o.p[son-1].bit == 390) son--;
  for (int n = 0; n < son; n++) {
    const Program& p = o.p[n]; JsonObject q = pa.add<JsonObject>(); q["aktif"] = p.aktif; q["gunler"] = p.gunler; q["tarih1"] = p.tarih1; q["tarih2"] = p.tarih2;
    q["bas"] = p.bas; q["bit"] = p.bit; q["mantik"] = p.mantik; q["veriYoksaCalis"] = p.veriYoksaCalis;
    JsonArray ka = q["k"].to<JsonArray>(); for (auto& k : p.k) kosulYaz(ka.add<JsonObject>(), k);
  }
}
static void dugumJson(JsonObject j, const Dugum& n, int id, bool gizliDahil) {
  j["id"] = id; j["mac"] = n.mac; j["ad"] = n.ad; j["tip"] = n.tip; j["model"] = n.model; j["rol"] = n.rol; j["ip"] = n.ip;
  j["x"] = n.x; j["y"] = n.y; j["yedek"] = n.yedek; j["aralik"] = n.aralik; j["kuru"] = n.kuru; j["islak"] = n.islak;
  j["sicAlt"] = n.sicAlt; j["sicUst"] = n.sicUst; j["wv"] = n.wv;
  if (gizliDahil) j["anahtar"] = n.anahtar;
}
static void ayarYaz(JsonDocument& j, Sistem& s, bool gizliDahil) {
  JsonObject g = j["genel"].to<JsonObject>(); Genel& a = s.genel;
  g["ad"] = a.ad; g["planW"] = a.planW; g["planH"] = a.planH; g["akisGecikme"] = a.akisGecikme; g["akisKapat"] = a.akisKapat;
  g["kacakEsik"] = a.kacakEsik; g["darbeLitre"] = a.darbeLitre; g["donma"] = a.donma; g["asiri"] = a.asiri; g["pilDusuk"] = a.pilDusuk;
  g["pilBitti"] = a.pilBitti; g["izleSerbest"] = a.izleSerbest; g["netPaylas"] = a.netPaylas; g["roleTers"] = a.roleTers; g["siren"] = a.siren;
  JsonObject w = j["wifi"].to<JsonObject>(); WifiAyar& b = s.wifi;
  w["ssid"] = b.ssid; w["staSsid"] = b.staSsid; w["staDhcp"] = b.staDhcp; w["staIp"] = b.staIp; w["staMaske"] = b.staMaske; w["staGecit"] = b.staGecit; w["staDns"] = b.staDns;
  w["fabrikaSifre"] = b.sifre == FABRIKA_SIFRE;
  if (gizliDahil) {
    w["sifre"] = b.sifre; w["eskiSsid"] = b.eskiSsid; w["eskiSifre"] = b.eskiSifre; w["yeniSsid"] = b.yeniSsid; w["yeniSifre"] = b.yeniSifre;
    w["bekliyor"] = b.bekliyor; w["surum"] = b.surum; w["staSifre"] = b.staSifre;
  }
  JsonObject m = j["sms"].to<JsonObject>(); m["aktif"] = s.sms.aktif; m["seviye"] = s.sms.seviye; m["duzeldi"] = s.sms.duzeldi;
  for (int i = 0; i < SMS_NO_SAYISI; i++) m["no"][i] = s.sms.no[i];
  JsonArray z = j["bolge"].to<JsonArray>();
  for (auto& q : s.bolge) { JsonObject o = z.add<JsonObject>(); o["ad"] = q.ad; o["x"] = q.x; o["y"] = q.y; o["w"] = q.w; o["h"] = q.h; o["tur"] = q.tur; }
  JsonArray ca = j["cikis"].to<JsonArray>(); for (int i = 0; i < CIKIS_SAYISI; i++) cikisJson(ca.add<JsonObject>(), s.c[i], i);
  JsonArray da = j["dugum"].to<JsonArray>(); for (int i = 0; i < DUGUM_SAYISI; i++) if (s.d[i].var) dugumJson(da.add<JsonObject>(), s.d[i], i, gizliDahil);
}
static void genelOku(Genel& a, JsonObjectConst g) {
  alM(g, "ad", a.ad, 60); alS(g, "planW", a.planW, 2, 1000); alS(g, "planH", a.planH, 2, 1000); alS(g, "akisGecikme", a.akisGecikme, 5, 600);
  al(g, "akisKapat", a.akisKapat); alS(g, "kacakEsik", a.kacakEsik, 0.05, 100); alS(g, "darbeLitre", a.darbeLitre, 1, 100000);
  alS(g, "donma", a.donma, -40, 40); alS(g, "asiri", a.asiri, 0, 85); alS(g, "pilDusuk", a.pilDusuk, 3000, 14000); alS(g, "pilBitti", a.pilBitti, 2500, 13000);
  al(g, "izleSerbest", a.izleSerbest); al(g, "netPaylas", a.netPaylas); al(g, "roleTers", a.roleTers); al(g, "siren", a.siren);
}
static void smsOku(SmsAyar& s, JsonObjectConst m) {
  al(m, "aktif", s.aktif); alS(m, "seviye", s.seviye, 0, 2); al(m, "duzeldi", s.duzeldi);
  if (m["no"].is<JsonArrayConst>()) for (int i = 0; i < SMS_NO_SAYISI; i++) {
    string r; const char* v = m["no"][i] | "";
    for (; *v && r.size() < 16; v++) if ((*v >= '0' && *v <= '9') || (*v == '+' && r.empty())) r += *v;
    s.no[i] = r;
  }
}
static void bolgeOku(std::vector<Bolge>& v, JsonArrayConst z) {
  v.clear();
  for (JsonObjectConst o : z) {
    if ((int)v.size() >= BOLGE_SAYISI) break;
    Bolge q{"Bölge", 0, 0, 5, 5, 0}; alM(o, "ad", q.ad, 40); alS(o, "x", q.x, 0, 1000); alS(o, "y", q.y, 0, 1000);
    alS(o, "w", q.w, 0.5, 1000); alS(o, "h", q.h, 0.5, 1000); alS(o, "tur", q.tur, 0, 1); v.push_back(q);
  }
}
void Sistem::cikisYaz(int i, JsonObjectConst j) {
  Cikis& o = c[i];
  alM(j, "ad", o.ad, 40); al(j, "aktif", o.aktif); alS(j, "x", o.x, 0, 1000); alS(j, "y", o.y, 0, 1000); alS(j, "maxDk", o.maxDk, 0, 1440);
  alS(j, "debi", o.debi, -1, DEBI_SAYISI - 1); alS(j, "debiMin", o.debiMin, 0, 1000); alS(j, "debiMaks", o.debiMaks, 0, 1000);
  if (j["mac"].is<const char*>()) o.mac = macDuzelt(j["mac"].as<string>());
  if (j["sensor"].is<JsonArrayConst>()) for (int n = 0; n < 3; n++) { int v = j["sensor"][n] | -1; o.sensor[n] = v < 0 || v >= DUGUM_SAYISI ? -1 : v; }
  if (j["p"].is<JsonArrayConst>()) for (int n = 0; n < PROGRAM_SAYISI; n++) {
    Program p; JsonObjectConst q = j["p"][n];
    if (!q.isNull()) {
      al(q, "aktif", p.aktif); alS(q, "gunler", p.gunler, 0, 127); alS(q, "tarih1", p.tarih1, 0, 99991231); alS(q, "tarih2", p.tarih2, 0, 99991231);
      alS(q, "bas", p.bas, 0, 1439); alS(q, "bit", p.bit, 0, 1439); alS(q, "mantik", p.mantik, 0, 1); al(q, "veriYoksaCalis", p.veriYoksaCalis);
      for (int k = 0; k < 3; k++) {
        JsonObjectConst kj = q["k"][k]; if (kj.isNull()) continue; Kosul& ks = p.k[k];
        al(kj, "kul", ks.kul); alS(kj, "yon", ks.yon, 0, 1); alS(kj, "alt", ks.alt, -50, 100); alS(kj, "ust", ks.ust, -50, 100);
        if (ks.ust < ks.alt) std::swap(ks.alt, ks.ust);
      }
    }
    o.p[n] = p;
  }
}
void Sistem::dugumYaz(int i, JsonObjectConst j) {
  Dugum& n = d[i];
  alM(j, "ad", n.ad, 40); alM(j, "rol", n.rol, 20); alS(j, "x", n.x, 0, 1000); alS(j, "y", n.y, 0, 1000); alS(j, "yedek", n.yedek, -1, DUGUM_SAYISI - 1);
  if (n.yedek == i) n.yedek = -1;
  alS(j, "aralik", n.aralik, 5, 21600); alS(j, "kuru", n.kuru, 0, 5000); alS(j, "islak", n.islak, 0, 5000);
  alNan(j, "sicAlt", n.sicAlt); alNan(j, "sicUst", n.sicUst); alM(j, "model", n.model, 24); alS(j, "tip", n.tip, 0, 4);
}

string Sistem::disaAktar() {
  JsonDocument j; j["bicim"] = "bozkurt-bahce"; j["surum"] = BBS_SURUM; ayarYaz(j, *this, true);
  j["parolaTuz"] = parolaTuz; j["parolaOzet"] = parolaOzet; j["gizli"] = gizli; j["lisans"] = lisans; j["dur"] = durduruldu;
  string s; serializeJson(j, s); return s;
}
bool Sistem::iceAktar(const string& s, bool yedek) {
  JsonDocument j;
  if (deserializeJson(j, s) || j["bicim"] != "bozkurt-bahce") return false;
  genelOku(genel, j["genel"]); smsOku(sms, j["sms"]); bolgeOku(bolge, j["bolge"]);
  JsonObjectConst w = j["wifi"];
  alM(w, "ssid", wifi.ssid, 32); alM(w, "sifre", wifi.sifre, 63); alM(w, "eskiSsid", wifi.eskiSsid, 32); alM(w, "eskiSifre", wifi.eskiSifre, 63);
  alM(w, "yeniSsid", wifi.yeniSsid, 32); alM(w, "yeniSifre", wifi.yeniSifre, 63); al(w, "bekliyor", wifi.bekliyor); al(w, "surum", wifi.surum);
  alM(w, "staSsid", wifi.staSsid, 32); alM(w, "staSifre", wifi.staSifre, 63); al(w, "staDhcp", wifi.staDhcp); alM(w, "staIp", wifi.staIp, 15);
  alM(w, "staMaske", wifi.staMaske, 15); alM(w, "staGecit", wifi.staGecit, 15); alM(w, "staDns", wifi.staDns, 15);
  if (wifi.sifre.size() < 8 || wifi.ssid.empty()) { wifi.ssid = FABRIKA_SSID; wifi.sifre = FABRIKA_SIFRE; }
  for (JsonObjectConst o : j["cikis"].as<JsonArrayConst>()) { int i = o["i"] | -1; if (i >= 0 && i < CIKIS_SAYISI) cikisYaz(i, o); }
  for (auto& n : d) n = Dugum();
  for (JsonObjectConst o : j["dugum"].as<JsonArrayConst>()) {
    int i = o["id"] | -1; if (i < 0 || i >= DUGUM_SAYISI) continue;
    d[i].var = true; d[i].mac = macDuzelt(o["mac"] | ""); alM(o, "ip", d[i].ip, 15); alM(o, "anahtar", d[i].anahtar, 64); al(o, "wv", d[i].wv); dugumYaz(i, o);
    d[i].son = d[i].ilk = hal.ms();
  }
  alM(j.as<JsonObjectConst>(), "parolaTuz", parolaTuz, 64); alM(j.as<JsonObjectConst>(), "parolaOzet", parolaOzet, 64); alM(j.as<JsonObjectConst>(), "gizli", gizli, 64);
  if (!yedek) { lisans = j["lisans"] | false; }
  durduruldu = j["dur"] | false;
  rev++; wifiRev++;
  return !gizli.empty() && !parolaOzet.empty();
}
void Sistem::kaydet(bool hemen) {
  rev++;
  if (hemen) { hal.dosyaYaz("/ayar.json", disaAktar()); kayitZaman = 0; }
  else kayitZaman = sifirsiz(hal.ms() + 1500);       // peş peşe değişiklikler tek yazmada birleşir
}
void Sistem::sayacKaydet() {
  JsonDocument j; j["gun"] = bugun; for (int i = 0; i < 10; i++) { j["b"][i] = c[i].litreBugun; j["t"][i] = c[i].litreToplam; }
  string s; serializeJson(j, s); hal.dosyaYaz("/sayac.json", s); sonSayac = hal.ms();
}

// ---------------------------------------------------------------- konum
string Sistem::bolgeAdi(float x, float y) {
  for (auto& b : bolge) if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) return b.ad;
  return "Bölge dışı";
}
string Sistem::konum(int i) { return bolgeAdi(c[i].x, c[i].y) + bicim(" (x %.1f m, y %.1f m)", c[i].x, c[i].y); }

// ---------------------------------------------------------------- sensör okuma ve yedekleme
bool Sistem::gecerli(int i, int nic) {
  const Dugum& n = d[i];
  if (!n.var || !n.gorulmus || isnan(n.v[nic])) return false;
  if (hal.ms() - n.son > (n.aralik * 3u + 60) * 1000u) return false;
  return !(n.pil && n.pil < genel.pilBitti);
}
static bool ayniSinif(uint8_t a, uint8_t b) { return (a == D_TOPRAK) == (b == D_TOPRAK); }   // toprak sıcaklığı hava sıcaklığının yerine geçmez
float Sistem::oku(int cik, int nic, int* kullanilan) {
  int id = c[cik].sensor[nic]; if (kullanilan) *kullanilan = -1;
  float x = c[cik].x, y = c[cik].y; uint8_t tip = nic == TOPRAK_NEM ? D_TOPRAK : D_HAVA;
  if (id >= 0 && d[id].var) {
    if (gecerli(id, nic)) { if (kullanilan) *kullanilan = id; return d[id].v[nic]; }
    int y1 = d[id].yedek;
    if (y1 >= 0 && gecerli(y1, nic)) { if (kullanilan) *kullanilan = y1; return d[y1].v[nic]; }
    x = d[id].x; y = d[id].y; tip = d[id].tip;
  }
  int en = -1; float enU = 0;
  for (int i = 0; i < DUGUM_SAYISI; i++) {
    if (!gecerli(i, nic) || d[i].tip == D_ISITICI || !ayniSinif(d[i].tip, tip)) continue;
    float u = (d[i].x - x)*(d[i].x - x) + (d[i].y - y)*(d[i].y - y);
    if (en < 0 || u < enU) { en = i; enU = u; }
  }
  if (en < 0) return NAN;
  if (kullanilan) *kullanilan = en;
  return d[en].v[nic];
}

// ---------------------------------------------------------------- program değerlendirme
bool Sistem::pencerede(const Program& p, uint32_t saat) {
  Tarih t = tarihe(saat); int dk = t.sa * 60 + t.dk; uint32_t gun = saat; int hg = t.hg;
  if (p.bas < p.bit) { if (dk < p.bas || dk >= p.bit) return false; }
  else if (p.bas > p.bit) {
    if (dk < p.bit) { gun = saat - 86400; hg = (t.hg + 6) % 7; }    // dün akşam başlayan pencere
    else if (dk < p.bas) return false;
  }
  if (!(p.gunler >> hg & 1)) return false;
  uint32_t g = ymd(gun);
  return !(p.tarih1 && g < p.tarih1) && !(p.tarih2 && g > p.tarih2);
}
bool Sistem::otomatik(Cikis& o, int i, uint32_t saat, string* neden) {
  bool sonuc = false; o.veriYok = false;
  if (!saat) return false;
  for (int n = 0; n < PROGRAM_SAYISI; n++) {
    Program& p = o.p[n];
    if (!p.aktif || !pencerede(p, saat)) { p.mandal = 0; continue; }
    int kosul = 0, tamam = 0, eksikSay = 0;
    for (int k = 0; k < 3; k++) {
      if (!p.k[k].kul) continue;
      kosul++; float v = oku(i, k);
      if (isnan(v)) { eksikSay++; p.mandal &= ~(1 << k); continue; }
      bool m = p.mandal >> k & 1;
      if (p.k[k].yon == 0) { if (v < p.k[k].alt) m = true; else if (v >= p.k[k].ust) m = false; }
      else                 { if (v > p.k[k].ust) m = true; else if (v <= p.k[k].alt) m = false; }
      p.mandal = m ? p.mandal | 1 << k : p.mandal & ~(1 << k);
      tamam += m;
    }
    bool ist;
    if (eksikSay) o.veriYok = true;
    if (!kosul) ist = true;
    else if (p.mantik == 1) ist = tamam > 0 || (eksikSay && p.veriYoksaCalis);
    else ist = tamam + (p.veriYoksaCalis ? eksikSay : 0) == kosul;      // izin verildiyse eksik koşul sağlanmış sayılır
    if (ist && !sonuc) { sonuc = true; if (neden) *neden = "Program " + std::to_string(n + 1); }
  }
  return sonuc;
}
void Sistem::ac(int i, bool durum) {
  Cikis& o = c[i]; if (o.acik == durum) return;
  o.acik = durum; o.acilis = hal.ms(); o.akissiz = 0; o.sicBas = durum ? oku(i, SICAKLIK) : NAN;
}

void Sistem::tik() {
  uint32_t m = hal.ms(), saat = hal.saat();
  gunDenetle(saat);
  bool vanaAcik = false;
  for (int i = 0; i < CIKIS_SAYISI; i++) {
    CikisTip t = tipi(i); if (t == POMPA || t == SIREN) continue;
    Cikis& o = c[i]; string neden;
    bool ist = otomatik(o, i, saat, &neden);
    if (!ist) { o.kesildi = false; if (o.manuel == 2) o.manuel = 0; }
    if (o.manuel == 1 && gecti(m, o.manuelBit)) o.manuel = 0;
    bool hedef = o.manuel == 1 || (ist && o.manuel != 2 && !o.kesildi);
    if (!o.aktif || durduruldu || o.kilit) hedef = false;
    if (hedef && o.acik && o.manuel != 1 && o.maxDk && m - o.acilis >= o.maxDk * 60000u) {
      o.kesildi = true; hedef = false;
      alarmKur("AZAMI_SURE", i, 1, o.ad + " azami çalışma süresini (" + std::to_string(o.maxDk) + " dk) doldurdu ve kapatıldı. Konum: " + konum(i));
    }
    if (!ist) alarmKaldir("AZAMI_SURE", i);
    ac(i, hedef);
    if (t == VANA && o.acik) vanaAcik = true;
    if (o.aktif && o.veriYok) alarmKur("VERI_YOK", i, 1, o.ad + " programı için geçerli sensör verisi yok (yedek sensör de bulunamadı).");
    else alarmKaldir("VERI_YOK", i);
  }
  ac(14, c[14].aktif && vanaAcik);
  alarmDenetle();
  bool kritik = false; for (auto& a : alarm) if (a.aktif && !a.onay && a.seviye == 2) kritik = true;
  ac(15, c[15].aktif && genel.siren && kritik);
  sifreDenetle();
  if (geciciBit && gecti(m, geciciBit)) { geciciBit = 0; wifiRev++; }
  if (araBit && gecti(m, araBit)) araBit = 0;
  bulunan.erase(std::remove_if(bulunan.begin(), bulunan.end(), [&](const Bulunan& b) { return m - b.son > 1800000u; }), bulunan.end());
  if (m - sonGecmis >= 900000u) {
    sonGecmis = m;
    for (int i = 0; i < DUGUM_SAYISI; i++) if (d[i].var && d[i].tip != D_ISITICI) {
      Nokta n; for (int k = 0; k < 3; k++) n.v[k] = gecerli(i, k) ? (int16_t)lroundf(d[i].v[k] * 10) : INT16_MIN;
      if ((int)d[i].gecmis.size() >= GECMIS_NOKTA) d[i].gecmis.erase(d[i].gecmis.begin());
      d[i].gecmis.push_back(n);
    }
  }
  if (kayitZaman && gecti(m, kayitZaman)) { hal.dosyaYaz("/ayar.json", disaAktar()); kayitZaman = 0; }
  if (alarmKayit && gecti(m, alarmKayit)) {
    alarmKayit = 0; JsonDocument j; JsonArray a = j.to<JsonArray>();
    for (auto& q : alarm) { JsonObject o = a.add<JsonObject>(); o["no"] = q.no; o["k"] = q.kod; o["m"] = q.mesaj; o["kay"] = q.kaynak; o["s"] = q.seviye; o["b"] = q.bas; o["e"] = q.bit; }
    string s; serializeJson(j, s); hal.dosyaYaz("/alarm.json", s);
  }
  if (m - sonSayac >= 3600000u) sayacKaydet();
}
void Sistem::gunDenetle(uint32_t saat) {
  if (!saat) return;
  uint32_t g = ymd(saat); if (g == bugun) return;
  if (bugun) for (auto& o : c) o.litreBugun = 0;
  bugun = g; sayacKaydet();
}
uint32_t Sistem::roleMaskesi() const { uint32_t r = 0; for (int i = 0; i < KABLOLU_CIKIS; i++) if (c[i].acik) r |= 1u << i; return r; }

// ---------------------------------------------------------------- debimetre
void Sistem::akis(const uint32_t darbe[DEBI_SAYISI], uint32_t gecen) {
  if (!gecen) return;
  uint32_t m = hal.ms();
  for (int k = 0; k < DEBI_SAYISI; k++) {
    float litre = darbe[k] / genel.darbeLitre, an = litre * 60000.0f / gecen;
    debi[k] += (an - debi[k]) * 0.5f; if (debi[k] < 0.02f) debi[k] = 0;
    int acik = 0; bool bagli = false, yeniKapandi = false;
    for (int i = 0; i < VANA_SAYISI; i++) if (c[i].debi == k && c[i].aktif) {
      bagli = true; if (c[i].acik) acik++; else if (c[i].acilis && m - c[i].acilis < 30000u) yeniKapandi = true;
    }
    if (acik) for (int i = 0; i < VANA_SAYISI; i++) if (c[i].debi == k && c[i].acik) { c[i].litreBugun += litre / acik; c[i].litreToplam += litre / acik; }
    // kaçak: bu sayaca bağlı hiçbir vana açık değilken su geçiyor
    if (bagli && !acik && !yeniKapandi && debi[k] > genel.kacakEsik) {
      if (!kacakBas[k]) kacakBas[k] = sifirsiz(m);
      else if (m - kacakBas[k] > 60000u) alarmKur("KACAK", k, 2, "Su kaçağı olabilir: bütün vanalar kapalıyken debimetre " + std::to_string(k + 1) + bicim(" %.1f L/dk ölçüyor.", debi[k]));
    } else { kacakBas[k] = 0; if (debi[k] <= genel.kacakEsik || acik) alarmKaldir("KACAK", k); }
  }
  for (int i = 0; i < VANA_SAYISI; i++) {
    Cikis& o = c[i]; if (o.debi < 0 || !o.acik || m - o.acilis < genel.akisGecikme * 1000u) { o.akissiz = 0; continue; }
    float q = debi[o.debi];
    if (q >= o.debiMin && q > 0) { o.akissiz = 0; alarmKaldir("AKIS_YOK", i); }
    else if (!o.akissiz) o.akissiz = sifirsiz(m);
    else if (m - o.akissiz >= 8000u) {
      alarmKur("AKIS_YOK", i, 2, o.ad + " açık ama su akmıyor" + bicim(" (%.1f L/dk, en az %.1f). ", q, o.debiMin) + "Konum: " + konum(i) + (genel.akisKapat ? ". Vana kapatılıp kilitlendi." : "."));
      if (genel.akisKapat) { o.kilit = true; o.manuel = 0; ac(i, false); continue; }
    }
    if (o.debiMaks > 0 && q > o.debiMaks) alarmKur("DEBI_YUKSEK", i, 2, o.ad + bicim(" debisi çok yüksek: %.1f L/dk (sınır %.1f). Boru patlamış olabilir. ", q, o.debiMaks) + "Konum: " + konum(i));
    else if (q < o.debiMaks * 0.9f) alarmKaldir("DEBI_YUKSEK", i);
  }
}

// ---------------------------------------------------------------- alarmlar
bool Sistem::alarmAktif(const char* kod, int kay) { for (auto& a : alarm) if (a.aktif && a.kaynak == kay && a.kod == kod) return true; return false; }
void Sistem::alarmKur(const char* kod, int kay, int sev, const string& msj) {
  if (alarmAktif(kod, kay)) return;
  if (alarm.size() >= 60) {
    auto it = std::find_if(alarm.begin(), alarm.end(), [](const Alarm& a) { return !a.aktif; });
    alarm.erase(it == alarm.end() ? alarm.begin() : it);
  }
  alarm.push_back({alarmNo++, kod, msj, (int16_t)kay, (uint8_t)sev, hal.saat(), 0, true, false});
  alarmKayit = sifirsiz(hal.ms() + 5000);
  if (!sms.aktif || sev < sms.seviye) return;
  string anahtar = string(kod) + "/" + std::to_string(kay); uint32_t m = hal.ms();
  for (auto& s : smsSon) if (s.first == anahtar) { if (m - s.second < 1800000u) return; s.second = m; smsEkle("ALARM: " + msj); return; }
  if (smsSon.size() > 40) smsSon.erase(smsSon.begin());
  smsSon.push_back({anahtar, m}); smsEkle("ALARM: " + msj);
}
void Sistem::alarmKaldir(const char* kod, int kay) {
  for (auto& a : alarm) if (a.aktif && a.kaynak == kay && a.kod == kod) {
    a.aktif = false; a.bit = hal.saat(); alarmKayit = sifirsiz(hal.ms() + 5000);
    if (sms.aktif && sms.duzeldi && a.seviye >= sms.seviye) smsEkle("DUZELDI: " + a.mesaj);
  }
}
void Sistem::smsEkle(const string& metin) {
  string t = asciiyeCevir(genel.ad + ": " + metin); if (t.size() > 160) t.resize(160);
  for (auto& n : sms.no) if (n.size() >= 7 && smsKuyruk.size() < 30) smsKuyruk.push_back({n, t, 0});
}
bool Sistem::smsSonuc(bool tamam) {                    // kuyruğun başındaki SMS için
  if (smsKuyruk.empty()) return false;
  if (tamam) { smsKuyruk.erase(smsKuyruk.begin()); alarmKaldir("SMS_HATA", 0); return true; }
  if (++smsKuyruk[0].deneme >= 3) { smsKuyruk.erase(smsKuyruk.begin()); alarmKur("SMS_HATA", 0, 1, "SMS gönderilemedi. SIM kartı, kontörü ve anteni kontrol edin."); }
  return false;
}
void Sistem::alarmDenetle() {
  uint32_t m = hal.ms();
  if (!dd.roleKart) alarmKur("ROLE_KART", 0, 2, "Röle genişletme kartı (MCP23017) yanıt vermiyor. Vanalar kontrol edilemiyor!"); else alarmKaldir("ROLE_KART", 0);
  if (!hal.saat()) alarmKur("SAAT", 0, 2, "Saat bilgisi yok, zaman programları çalışmıyor. Ayarlardan saati ayarlayın."); else alarmKaldir("SAAT", 0);
  if (!dd.rtc) alarmKur("RTC", 0, 1, "DS3231 saat modülü bulunamadı. Elektrik kesilirse saat kaybolur."); else alarmKaldir("RTC", 0);
  if (sms.aktif && !dd.gsmKayit && m > 120000u) alarmKur("GSM", 0, 1, "GSM modülü şebekeye bağlı değil, SMS gönderilemez."); else alarmKaldir("GSM", 0);
  if (!wifi.staSsid.empty() && !dd.sta && m > 180000u) alarmKur("INTERNET", 0, 0, "Ev/işyeri WiFi ağına (" + wifi.staSsid + ") bağlanılamıyor."); else alarmKaldir("INTERNET", 0);
  for (int i = 0; i < DUGUM_SAYISI; i++) {
    Dugum& n = d[i];
    if (!n.var) { for (const char* k : {"SENSOR_YOK", "PIL_DUSUK", "PIL_BITTI", "DON", "SICAK", "MODUL_ROLE", "IMZA"}) alarmKaldir(k, i); continue; }
    string yer = " (" + bolgeAdi(n.x, n.y) + ")";
    bool sessiz = m - n.son > (n.aralik * 3u + 60) * 1000u;
    bool bitti = n.pil && n.pil < genel.pilBitti;
    if (sessiz) alarmKur("SENSOR_YOK", i, n.tip == D_ISITICI ? 2 : 1, n.ad + yer + " veri göndermiyor. Pili bitmiş veya kapsama dışında olabilir."); else alarmKaldir("SENSOR_YOK", i);
    if (bitti) alarmKur("PIL_BITTI", i, 1, n.ad + yer + bicim(" pili bitti (%.1f V). En yakın sensörün verisi kullanılıyor.", n.pil / 1000.0));
    else if (!n.pil || n.pil > genel.pilBitti + 200) alarmKaldir("PIL_BITTI", i);
    if (n.pil && n.pil < genel.pilDusuk && !bitti) alarmKur("PIL_DUSUK", i, 1, n.ad + yer + bicim(" pili azaldı (%.1f V).", n.pil / 1000.0));
    else if (bitti || !n.pil || n.pil > genel.pilDusuk + 200) alarmKaldir("PIL_DUSUK", i);
    if (n.imzaHata) alarmKur("IMZA", i, 1, n.ad + yer + " kimliği doğrulanamadı. Eşleştirme modunu açıp yeniden eşleştirin."); else alarmKaldir("IMZA", i);
    if (gecerli(i, SICAKLIK) && n.tip != D_ISITICI) {
      float t = n.v[SICAKLIK], alt = isnan(n.sicAlt) ? genel.donma : n.sicAlt, ust = isnan(n.sicUst) ? genel.asiri : n.sicUst;
      if (t <= alt) alarmKur("DON", i, 2, n.ad + yer + bicim(" sıcaklığı çok düşük: %.1f °C (sınır %.1f). Don riski!", t, alt)); else if (t > alt + 1) alarmKaldir("DON", i);
      if (t >= ust) alarmKur("SICAK", i, 2, n.ad + yer + bicim(" sıcaklığı çok yüksek: %.1f °C (sınır %.1f).", t, ust)); else if (t < ust - 1) alarmKaldir("SICAK", i);
    }
  }
  for (int i = 0; i < CIKIS_SAYISI; i++) {
    CikisTip t = tipi(i); Cikis& o = c[i];
    if (t != ISITICI && t != MODUL) continue;
    if (t == MODUL && o.aktif) {                       // modülün bildirdiği röle durumu istekle uyuşmalı
      int n = dugumBul(o.mac);
      if (n >= 0 && d[n].gorulmus && d[n].role != o.acik && m - o.acilis > 60000u && m - d[n].son < 60000u) alarmKur("MODUL_ROLE", n, 2, o.ad + " rölesi komuta uymuyor.");
      else if (n >= 0) alarmKaldir("MODUL_ROLE", n);
    }
    float s = oku(i, SICAKLIK);
    if (o.acik && m - o.acilis > 3600000u && !isnan(o.sicBas) && !isnan(s) && s < o.sicBas + 0.5f) alarmKur("ISITMIYOR", i, 1, o.ad + bicim(" 1 saattir çalışıyor ama sıcaklık artmadı (%.1f °C). Konum: ", s) + konum(i));
    else if (!o.acik || (!isnan(s) && s >= o.sicBas + 0.5f)) alarmKaldir("ISITMIYOR", i);
  }
}

// ---------------------------------------------------------------- WiFi adı/şifresi
string Sistem::apSsid() { return !geciciBit ? wifi.ssid : geciciFabrika ? string(FABRIKA_SSID) : wifi.eskiSsid; }
string Sistem::apSifre() { return !geciciBit ? wifi.sifre : geciciFabrika ? string(FABRIKA_SIFRE) : wifi.eskiSifre; }
void Sistem::sifreDenetle() {
  if (!wifi.bekliyor) return;
  for (auto& n : d) if (n.var && n.wv < wifi.surum + 1) { uygulaZaman = 0; return; }   // merkez kendi şifresini EN SON değiştirir
  if (!uygulaZaman) { uygulaZaman = sifirsiz(hal.ms() + 5000); return; }
  if (!gecti(hal.ms(), uygulaZaman)) return;
  wifi.eskiSsid = wifi.ssid; wifi.eskiSifre = wifi.sifre; wifi.ssid = wifi.yeniSsid; wifi.sifre = wifi.yeniSifre;
  wifi.yeniSsid.clear(); wifi.yeniSifre.clear(); wifi.bekliyor = false; wifi.surum++; uygulaZaman = 0; wifiRev++;
  alarmKur("BILGI_SIFRE", 0, 0, "WiFi adı/şifresi değiştirildi. Tablet ve telefonları yeni şifreyle bağlayın."); alarmKaldir("BILGI_SIFRE", 0);
  kaydet(true);
}

void Sistem::sifreSifirla() {                         // merkezdeki BOOT düğmesine 10 sn basılınca
  parolaYaz("12345678"); wifi.eskiSsid = wifi.ssid; wifi.eskiSifre = wifi.sifre;
  wifi.ssid = FABRIKA_SSID; wifi.sifre = FABRIKA_SIFRE; wifi.surum += wifi.bekliyor ? 2 : 1; wifi.bekliyor = false; geciciBit = 0; wifiRev++; kaydet(true);
}

// ---------------------------------------------------------------- düğümler
int Sistem::dugumBul(const string& mac) { if (!mac.empty()) for (int i = 0; i < DUGUM_SAYISI; i++) if (d[i].var && d[i].mac == mac) return i; return -1; }
static const char* tipAd(int t) { static const char* a[] = {"Sensör", "Sıcaklık", "Hava nemi", "Toprak", "Isıtıcı modülü"}; return a[t >= 0 && t < 5 ? t : 0]; }
int Sistem::esle(const string& mac, uint8_t tip, const string& model) {
  int i = dugumBul(mac);
  if (i < 0) {
    for (i = 0; i < DUGUM_SAYISI && d[i].var; i++) {}
    if (i == DUGUM_SAYISI) return -1;
    d[i] = Dugum(); d[i].var = true; d[i].mac = mac; d[i].tip = tip; d[i].model = model;
    int say = 1; for (int k = 0; k < DUGUM_SAYISI; k++) if (k != i && d[k].var && d[k].tip == tip) say++;
    d[i].ad = string(tipAd(tip)) + " " + std::to_string(say);
    d[i].rol = tip == D_ISITICI ? "modul" : "ic"; d[i].aralik = tip == D_ISITICI ? 10 : 900;
    d[i].x = 2 + (i % 8) * genel.planW / 9; d[i].y = 3 + (i / 8) * 3;
    char ip[16]; bool dolu = true;
    for (int h = i + 1; h < 255 && dolu; h++) { snprintf(ip, sizeof ip, "10.0.1.%d", h); dolu = false; for (int k = 0; k < DUGUM_SAYISI; k++) if (k != i && d[k].var && d[k].ip == ip) dolu = true; }
    d[i].ip = ip;
    if (tip == D_ISITICI) for (int k = 16; k < CIKIS_SAYISI; k++) if (c[k].mac.empty()) { c[k].mac = mac; c[k].aktif = true; c[k].x = d[i].x; c[k].y = d[i].y; break; }
  }
  uint8_t r[16]; hal.rastgele(r, 16); d[i].anahtar = kripto::hex(r, 16);
  d[i].wv = 0; d[i].imzaHata = false; d[i].son = d[i].ilk = hal.ms();
  kaydet(); return i;
}
Yanit Sistem::dugumRapor(const Istek& q) {
  Yanit y; JsonDocument j, c1;
  string mac;
  if (deserializeJson(j, q.govde) || (mac = macDuzelt(j["mac"] | "")).empty()) { y.kod = 400; y.govde = "{\"hata\":\"bozuk istek\"}"; return y; }
  uint32_t m = hal.ms(); uint8_t tip = j["tip"] | 0; if (tip > 4) tip = 0;
  int i = dugumBul(mac); bool yeniAnahtar = false, dogru = i >= 0 && !d[i].anahtar.empty() && kripto::esit(q.imza, kripto::hmacHex(d[i].anahtar, q.govde));
  if (!lisans) { y.kod = 403; y.govde = "{\"esli\":false,\"bekle\":300}"; return y; }
  if (!dogru) {
    auto b = std::find_if(bulunan.begin(), bulunan.end(), [&](const Bulunan& x) { return x.mac == mac; });
    bool secili = b != bulunan.end() && b->secildi;
    if (secili || (araBit && otoEsle)) {
      i = esle(mac, tip, j["model"] | ""); if (b != bulunan.end()) bulunan.erase(b);
      if (i < 0) { y.kod = 507; y.govde = "{\"esli\":false,\"bekle\":3600}"; return y; }
      yeniAnahtar = true;
    } else {
      if (i >= 0) d[i].imzaHata = true;
      if (b == bulunan.end()) { if (bulunan.size() >= 16) bulunan.erase(bulunan.begin()); bulunan.push_back({}); b = bulunan.end() - 1; b->secildi = false; }
      b->mac = mac; b->tip = tip; b->model = j["model"] | ""; b->surum = j["fw"] | ""; b->son = m; b->rssi = j["rssi"] | 0;
      y.govde = araBit ? "{\"esli\":false,\"bekle\":10}" : "{\"esli\":false,\"bekle\":60}"; return y;
    }
  }
  Dugum& n = d[i];
  n.imzaHata = false; n.gorulmus = true; n.son = m; n.rssi = j["rssi"] | 0; n.surum = j["fw"] | ""; n.pil = j["bat"] | 0; n.role = j["role"] | false;
  if (tip && n.tip != tip) { n.tip = tip; kaydet(); }
  if (j["model"].is<const char*>() && n.model != j["model"].as<string>()) { n.model = j["model"].as<string>(); kaydet(); }
  auto deger = [&](const char* k, float enaz, float encok) { float v = j[k].is<float>() ? j[k].as<float>() : NAN; return v < enaz || v > encok ? NAN : v; };
  n.v[SICAKLIK] = deger("t", -40, 85); n.v[HAVA_NEM] = deger("h", 0, 100); n.v[TOPRAK_NEM] = deger("s", 0, 100);
  n.ham = j["raw"] | 0;
  if (n.ham && n.kuru != n.islak) { float s = 100.0f * ((float)n.kuru - n.ham) / ((float)n.kuru - n.islak); n.v[TOPRAK_NEM] = s < 0 ? 0 : s > 100 ? 100 : roundf(s * 10) / 10; }
  uint32_t wv = j["wv"] | 0u; if (wv != n.wv) { n.wv = wv; kaydet(); }
  c1["esli"] = true; c1["n"] = j["n"]; c1["aralik"] = n.aralik; c1["ad"] = n.ad;
  string ip = n.ip; if (dd.cakisma && ip.compare(0, 5, "10.0.") == 0) ip = "10.10." + ip.substr(5);   // STA ağı da 10.0.x.x ise yerel ağ kaydırılır
  c1["ip"] = ip; c1["srv"] = dd.apIp;
  uint32_t hedef = wifi.bekliyor ? wifi.surum + 1 : wifi.surum;
  if (n.wv != hedef) { JsonObject w = c1["wifi"].to<JsonObject>(); w["v"] = hedef; w["s"] = wifi.bekliyor ? wifi.yeniSsid : wifi.ssid; w["p"] = wifi.bekliyor ? wifi.yeniSifre : wifi.sifre; }
  if (yeniAnahtar) c1["anahtar"] = n.anahtar;
  if (n.tip == D_ISITICI) { bool r = false; for (int k = 16; k < CIKIS_SAYISI; k++) if (c[k].mac == mac && c[k].acik) r = true; c1["role"] = r; }
  serializeJson(c1, y.govde); y.imza = kripto::hmacHex(n.anahtar, y.govde);
  return y;
}

// ---------------------------------------------------------------- oturum ve lisans
void Sistem::parolaYaz(const string& p) {
  uint8_t r[8], o[32]; hal.rastgele(r, 8); parolaTuz = kripto::hex(r, 8);
  kripto::pbkdf2(p, parolaTuz, 1500, o); parolaOzet = kripto::hex(o, 32);
  uint8_t g[16]; hal.rastgele(g, 16); gizli = kripto::hex(g, 16);      // eski oturumları düşürür
}
bool Sistem::parolaDogru(const string& p) { uint8_t o[32]; kripto::pbkdf2(p, parolaTuz, 1500, o); return kripto::esit(kripto::hex(o, 32), parolaOzet); }
static string jetonUret(const string& gizli, uint32_t saat) { string b = std::to_string(saat ? saat + 30u * 86400u : 0); return b + "." + kripto::hmacHex(gizli, "oturum" + b); }
bool Sistem::girisGecerli(const string& y) {
  if (y.compare(0, 7, "Bearer ") != 0) return false;
  string t = y.substr(7); size_t n = t.find('.'); if (n == string::npos) return false;
  string b = t.substr(0, n);
  if (!kripto::esit(t.substr(n + 1), kripto::hmacHex(gizli, "oturum" + b))) return false;
  uint32_t bit = strtoul(b.c_str(), nullptr, 10), s = hal.saat();
  return !bit || !s || s < bit;
}
static string anahtarUret(const string& kul, const string& sifre) {
  static const char* A = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; uint8_t o[32];
  kripto::pbkdf2(sifre, "bozkurt-bahce|" + kul, LISANS_TUR, o);
  string s = "BZK"; for (int i = 0; i < 25; i++) { if (i % 5 == 0) s += '-'; int b = i * 5; s += A[((o[b/8] << 8 | o[b/8 + 1]) >> (11 - b % 8)) & 31]; }
  return s;
}
static bool anahtarDogru(const string& a) {
  string s; for (char ch : a) if (isalnum((unsigned char)ch)) s += (char)toupper((unsigned char)ch);
  return kripto::esit(kripto::sha256Hex(s), LISANS_OZET);
}

// ---------------------------------------------------------------- API
string Sistem::ayarJson() { JsonDocument j; ayarYaz(j, *this, false); j["rev"] = rev; string s; serializeJson(j, s); return s; }
string Sistem::durumJson() {
  JsonDocument j; uint32_t m = hal.ms();
  j["rev"] = rev; j["saat"] = hal.saat(); j["ms"] = m; j["dur"] = durduruldu; j["surum"] = BBS_SURUM;
  JsonObject g = j["donanim"].to<JsonObject>();
  g["role"] = dd.roleKart; g["rtc"] = dd.rtc; g["gsm"] = dd.gsm; g["gsmKayit"] = dd.gsmKayit; g["gsmSinyal"] = dd.gsmSinyal; g["sta"] = dd.sta; g["staIp"] = dd.staIp;
  g["staRssi"] = dd.staRssi; g["apIp"] = dd.apIp; g["apIstemci"] = dd.apIstemci; g["cakisma"] = dd.cakisma; g["bellek"] = dd.bosBellek; g["saatKaynak"] = dd.saatKaynak; g["smsKuyruk"] = smsKuyruk.size();
  JsonArray ca = j["cikis"].to<JsonArray>();
  for (int i = 0; i < CIKIS_SAYISI; i++) {
    Cikis& o = c[i]; if (tipi(i) == MODUL && o.mac.empty()) continue;
    JsonObject q = ca.add<JsonObject>(); q["i"] = i; q["ac"] = o.acik; q["man"] = o.manuel; q["kilit"] = o.kilit; q["veriYok"] = o.veriYok;
    if (o.acilis) q["sure"] = (m - o.acilis) / 1000;
    if (o.manuel == 1) q["kal"] = gecti(m, o.manuelBit) ? 0 : (o.manuelBit - m) / 1000;
    string ned; if (o.acik && o.manuel != 1 && i != 14 && i != 15) otomatik(o, i, hal.saat(), &ned);
    q["neden"] = o.kilit ? "Arıza kilidi" : !o.aktif ? "Devre dışı" : durduruldu ? "Acil durdurma" : o.manuel == 1 ? "Elle açıldı" : o.manuel == 2 ? "Elle kapatıldı" : o.kesildi ? "Azami süre doldu" : ned;
    if (i < 10) { if (o.debi >= 0) q["debi"] = roundf(debi[o.debi] * 10) / 10; q["lt"] = round(o.litreBugun * 10) / 10; q["ltT"] = round(o.litreToplam); }
    for (int k = 0; k < 3; k++) { int u; float v = oku(i, k, &u); if (u >= 0) { q["s"][k]["id"] = u; q["s"][k]["v"] = v; q["s"][k]["yedek"] = o.sensor[k] >= 0 && u != o.sensor[k]; } else q["s"][k] = nullptr; }
  }
  JsonArray da = j["dugum"].to<JsonArray>();
  for (int i = 0; i < DUGUM_SAYISI; i++) if (d[i].var) {
    Dugum& n = d[i]; JsonObject q = da.add<JsonObject>(); q["id"] = i; q["s"] = n.v[0]; q["h"] = n.v[1]; q["t"] = n.v[2]; q["bat"] = n.pil; q["rssi"] = n.rssi; q["ham"] = n.ham; q["role"] = n.role;
    q["fw"] = n.surum; q["yas"] = n.gorulmus ? (int32_t)((m - n.son) / 1000) : -1;
    q["durum"] = !n.gorulmus ? "bekliyor" : n.imzaHata ? "imza" : m - n.son > (n.aralik * 3u + 60) * 1000u ? "yok" : n.pil && n.pil < genel.pilBitti ? "pilbitti" : n.pil && n.pil < genel.pilDusuk ? "pildusuk" : "iyi";
    q["sifre"] = n.wv >= (wifi.bekliyor ? wifi.surum + 1 : wifi.surum);
  }
  JsonArray al1 = j["alarm"].to<JsonArray>();
  for (int i = (int)alarm.size() - 1; i >= 0; i--) { Alarm& a = alarm[i]; JsonObject q = al1.add<JsonObject>(); q["no"] = a.no; q["kod"] = a.kod; q["m"] = a.mesaj; q["kay"] = a.kaynak; q["sev"] = a.seviye; q["bas"] = a.bas; q["bit"] = a.bit; q["aktif"] = a.aktif; q["onay"] = a.onay; }
  JsonArray bu = j["bulunan"].to<JsonArray>();
  for (auto& b : bulunan) { JsonObject q = bu.add<JsonObject>(); q["mac"] = b.mac; q["tip"] = b.tip; q["model"] = b.model; q["rssi"] = b.rssi; q["yas"] = (m - b.son) / 1000; q["secildi"] = b.secildi; }
  j["ara"] = araBit ? (araBit - m) / 1000 : 0; j["otoEsle"] = otoEsle; j["bekliyor"] = wifi.bekliyor; j["gecici"] = geciciBit ? (geciciBit - m) / 1000 : 0;
  j["eskiVar"] = !wifi.eskiSsid.empty();
  string s; serializeJson(j, s); return s;
}

static Yanit hata(int kod, const string& m) { JsonDocument j; j["hata"] = m; Yanit y; y.kod = kod; serializeJson(j, y.govde); return y; }
static Yanit tamam() { Yanit y; y.govde = "{\"tamam\":true}"; return y; }

Yanit Sistem::api(const Istek& q) {
  const string& yol = q.yol; bool post = q.yontem == "POST"; Yanit y; uint32_t m = hal.ms();
  if (yol == "/api/dugum/rapor" && post) return dugumRapor(q);
  if (yol == "/api/bilgi") {
    JsonDocument j; j["ad"] = genel.ad; j["seri"] = hal.seriNo(); j["lisans"] = lisans; j["surum"] = BBS_SURUM; j["izle"] = lisans && genel.izleSerbest;
    j["giris"] = lisans && girisGecerli(q.yetki); serializeJson(j, y.govde); return y;
  }
  JsonDocument j;
  if (post && !q.govde.empty() && deserializeJson(j, q.govde)) return hata(400, "Gönderilen veri okunamadı.");
  JsonObjectConst b = j.as<JsonObjectConst>();
  bool girisYolu = yol == "/api/anahtar-uret" || yol == "/api/etkinlestir" || yol == "/api/giris";
  if (girisYolu && post) {
    if (girisKilit) { if (!gecti(m, girisKilit)) return hata(429, "Çok fazla hatalı deneme. 1 dakika sonra tekrar deneyin."); girisKilit = 0; hataliGiris = 0; }
    auto yanlis = [&](const char* s) { if (++hataliGiris >= 5) girisKilit = sifirsiz(m + 60000); return hata(401, s); };
    if (yol == "/api/anahtar-uret") {
      string a = anahtarUret(b["kullanici"] | "", b["sifre"] | "");
      if (!anahtarDogru(a)) return yanlis("Kullanıcı adı veya şifre hatalı.");
      hataliGiris = 0; JsonDocument o; o["anahtar"] = a; serializeJson(o, y.govde); return y;
    }
    if (yol == "/api/etkinlestir") {
      if (!anahtarDogru(b["anahtar"] | "")) return yanlis("Seri anahtarı geçersiz.");
      hataliGiris = 0; lisans = true; kaydet(true); return tamam();
    }
    if (!lisans) return hata(403, "Önce seri anahtarı girilmeli.");
    if (string(b["kullanici"] | "") != "admin" || !parolaDogru(b["sifre"] | "")) return yanlis("Kullanıcı adı veya şifre hatalı.");
    hataliGiris = 0; JsonDocument o; o["jeton"] = jetonUret(gizli, hal.saat()); o["varsayilan"] = parolaDogru("12345678"); serializeJson(o, y.govde); return y;
  }
  if (!lisans) return hata(403, "Önce seri anahtarı girilmeli.");
  bool giris = girisGecerli(q.yetki);
  if (!giris && !(genel.izleSerbest && !post && (yol == "/api/durum" || yol == "/api/ayar"))) return hata(401, "Oturum açın.");
  if (yol == "/api/durum") { y.govde = durumJson(); return y; }
  if (yol == "/api/ayar") {
    if (!giris) { JsonDocument o; ayarYaz(o, *this, false); o.remove("sms"); o.remove("wifi"); o["rev"] = rev; serializeJson(o, y.govde); } else y.govde = ayarJson();
    return y;
  }
  if (yol == "/api/wifi-tara") { y.govde = hal.wifiTara(); return y; }
  if (yol == "/api/yedek" && !post) { y.govde = disaAktar(); return y; }
  if (yol == "/api/gecmis") {
    int id = atoi(q.sorgu.c_str() + (q.sorgu.compare(0, 3, "id=") == 0 ? 3 : 0)); if (id < 0 || id >= DUGUM_SAYISI || !d[id].var) return hata(404, "Sensör yok.");
    JsonDocument o; o["adim"] = 900; o["yas"] = (m - sonGecmis) / 1000; JsonArray a[3]; const char* ad[] = {"s", "h", "t"};
    for (int k = 0; k < 3; k++) { a[k] = o[ad[k]].to<JsonArray>(); for (auto& n : d[id].gecmis) { if (n.v[k] == INT16_MIN) a[k].add(nullptr); else a[k].add(n.v[k] / 10.0); } }
    serializeJson(o, y.govde); return y;
  }
  if (!post) return hata(404, "Böyle bir adres yok.");

  if (yol == "/api/cikis") {
    int i = b["i"] | -1; string is = b["islem"] | ""; if (i < 0 || i >= CIKIS_SAYISI || i == 14 || i == 15) return hata(400, "Geçersiz çıkış.");
    Cikis& o = c[i];
    if (is == "ac") {
      if (durduruldu) return hata(409, "Acil durdurma etkin. Önce sistemi devam ettirin.");
      if (o.kilit) return hata(409, "Bu çıkış arıza nedeniyle kilitli. Önce kilidi kaldırın.");
      if (!o.aktif) return hata(409, "Bu çıkış devre dışı.");
      int dk = b["dk"] | 10; if (dk < 1) dk = 1; if (dk > 1440) dk = 1440; if (o.maxDk && dk > o.maxDk) dk = o.maxDk;
      o.manuel = 1; o.manuelBit = m + dk * 60000u;
    } else if (is == "kapat") o.manuel = 2;
    else if (is == "oto") { o.manuel = 0; o.kesildi = false; }
    else if (is == "kilit") { o.kilit = false; alarmKaldir("AKIS_YOK", i); }
    else return hata(400, "Bilinmeyen işlem.");
    tik(); return tamam();
  }
  if (yol == "/api/durdur") {
    durduruldu = b["dur"] | true; if (durduruldu) for (auto& o : c) if (o.manuel == 1) o.manuel = 0;
    tik(); kaydet(true); return tamam();
  }
  if (yol == "/api/cikis-ayar") { int i = b["i"] | -1; if (i < 0 || i >= CIKIS_SAYISI) return hata(400, "Geçersiz çıkış."); cikisYaz(i, b); kaydet(); return tamam(); }
  if (yol == "/api/dugum-ayar") {
    int i = b["id"] | -1; if (i < 0 || i >= DUGUM_SAYISI || !d[i].var) return hata(404, "Sensör yok.");
    if (b["ip"].is<const char*>() && d[i].ip != b["ip"].as<string>()) {
      uint8_t p[4]; string ip = b["ip"].as<string>();
      if (!ipCoz(ip, p) || p[0] != 10 || p[1] != 0 || p[3] == 0 || p[3] == 255) return hata(400, "IP adresi 10.0.x.x biçiminde olmalı.");
      if (p[2] == 0) return hata(400, "10.0.0.x adresleri merkeze ve tabletlere ayrılmıştır. 10.0.1.x veya üstünü kullanın.");
      for (int k = 0; k < DUGUM_SAYISI; k++) if (k != i && d[k].var && d[k].ip == ip) return hata(409, "Bu IP adresini " + d[k].ad + " kullanıyor.");
      char t[16]; snprintf(t, sizeof t, "10.0.%d.%d", p[2], p[3]); d[i].ip = t;
    }
    if (b["kalibre"].is<const char*>()) { if (!d[i].ham) return hata(409, "Bu prob ham değer bildirmiyor, kalibrasyon gerekmez."); (b["kalibre"] == "kuru" ? d[i].kuru : d[i].islak) = d[i].ham; }
    dugumYaz(i, b); kaydet(); return tamam();
  }
  if (yol == "/api/dugum-sil") {
    int i = b["id"] | -1; if (i < 0 || i >= DUGUM_SAYISI || !d[i].var) return hata(404, "Sensör yok.");
    for (auto& o : c) { for (auto& s : o.sensor) if (s == i) s = -1; if (o.mac == d[i].mac) { o.mac.clear(); o.aktif = false; o.manuel = 0; } }
    for (auto& n : d) if (n.yedek == i) n.yedek = -1;
    d[i] = Dugum(); kaydet(); return tamam();
  }
  if (yol == "/api/ara") { otoEsle = b["oto"] | true; int sn = b["sn"] | 900; araBit = sn > 0 ? sifirsiz(m + (sn > 3600 ? 3600 : sn) * 1000u) : 0; return tamam(); }
  if (yol == "/api/esle") { string mac = macDuzelt(b["mac"] | ""); for (auto& x : bulunan) if (x.mac == mac) { x.secildi = true; return tamam(); } return hata(404, "Cihaz listede yok."); }
  if (yol == "/api/genel") { genelOku(genel, b); kaydet(); wifiRev += b["netPaylas"].isNull() ? 0 : 1; return tamam(); }
  if (yol == "/api/plan") {
    genelOku(genel, b); if (b["bolge"].is<JsonArrayConst>()) bolgeOku(bolge, b["bolge"]);
    for (JsonObjectConst o : b["cikis"].as<JsonArrayConst>()) { int i = o["i"] | -1; if (i >= 0 && i < CIKIS_SAYISI) { alS(o, "x", c[i].x, 0, 1000); alS(o, "y", c[i].y, 0, 1000); } }
    for (JsonObjectConst o : b["dugum"].as<JsonArrayConst>()) { int i = o["id"] | -1; if (i >= 0 && i < DUGUM_SAYISI && d[i].var) { alS(o, "x", d[i].x, 0, 1000); alS(o, "y", d[i].y, 0, 1000); } }
    kaydet(); return tamam();
  }
  if (yol == "/api/sms") { smsOku(sms, b); kaydet(); return tamam(); }
  if (yol == "/api/sms-test") { if (!dd.gsm) return hata(409, "GSM modülü bulunamadı."); bool var = false; for (auto& n : sms.no) if (n.size() >= 7) var = true; if (!var) return hata(400, "Önce telefon numarası kaydedin."); smsEkle("Deneme mesajı. SMS sistemi çalışıyor."); return tamam(); }
  if (yol == "/api/wifi-bagla") {
    string s = b["ssid"] | "", p = b["sifre"] | ""; bool dhcp = b["dhcp"] | true; uint8_t t[4];
    if (s.size() > 32 || p.size() > 63 || (!p.empty() && p.size() < 8)) return hata(400, "Ağ adı veya şifre uzunluğu geçersiz.");
    if (!dhcp) for (const char* k : {"ip", "maske", "gecit", "dns"}) if (!ipCoz(b[k] | "", t)) return hata(400, "Sabit IP bilgileri eksik veya hatalı.");
    wifi.staSsid = s; wifi.staSifre = p; wifi.staDhcp = dhcp;
    alM(b, "ip", wifi.staIp, 15); alM(b, "maske", wifi.staMaske, 15); alM(b, "gecit", wifi.staGecit, 15); alM(b, "dns", wifi.staDns, 15);
    wifiRev++; kaydet(); return tamam();
  }
  if (yol == "/api/ap-sifre") {
    string s = b["ssid"] | "", p = b["sifre"] | ""; if (s.empty()) s = wifi.ssid;
    if (s.size() > 32) return hata(400, "WiFi adı çok uzun (Türkçe harfler 2 karakter sayılır, en çok 32).");
    if (p.size() < 8 || p.size() > 63) return hata(400, "WiFi şifresi 8-63 karakter olmalı.");
    if (wifi.bekliyor) wifi.surum += 1;                 // yarım kalan önceki değişikliğin sürümünü atla
    wifi.yeniSsid = s; wifi.yeniSifre = p; wifi.bekliyor = true; uygulaZaman = 0; kaydet(true); return tamam();
  }
  if (yol == "/api/ap-iptal") { if (wifi.bekliyor) { wifi.bekliyor = false; wifi.yeniSsid.clear(); wifi.yeniSifre.clear(); wifi.surum += 2; kaydet(true); } return tamam(); }
  if (yol == "/api/ap-zorla") { if (!wifi.bekliyor) return hata(409, "Bekleyen şifre değişikliği yok."); for (auto& n : d) if (n.var && n.wv < wifi.surum + 1) n.wv = wifi.surum + 1; return tamam(); }
  if (yol == "/api/kurtarma") {
    string k = b["mod"] | "";
    if (k == "bitir") { geciciBit = 0; araBit = 0; }
    else { geciciFabrika = k != "eski"; if (!geciciFabrika && wifi.eskiSsid.empty()) return hata(409, "Kayıtlı eski şifre yok."); geciciBit = sifirsiz(m + 900000u); araBit = geciciBit; otoEsle = true; }
    wifiRev++; return tamam();
  }
  if (yol == "/api/parola") {
    string yeni = b["yeni"] | ""; if (!parolaDogru(b["eski"] | "")) return hata(403, "Mevcut şifre hatalı.");
    if (yeni.size() < 8 || yeni.size() > 64) return hata(400, "Yeni şifre 8-64 karakter olmalı.");
    parolaYaz(yeni); kaydet(true); JsonDocument o; o["jeton"] = jetonUret(gizli, hal.saat()); serializeJson(o, y.govde); return y;
  }
  if (yol == "/api/saat") { uint32_t s = b["saat"] | 0u; if (s < 1735689600u) return hata(400, "Geçersiz saat."); hal.saatAyarla(s); return tamam(); }
  if (yol == "/api/alarm") {
    uint32_t no = b["no"] | 0u; string is = b["islem"] | "onay";
    if (is == "temizle") alarm.erase(std::remove_if(alarm.begin(), alarm.end(), [](const Alarm& a) { return !a.aktif; }), alarm.end());
    else for (auto& a : alarm) if (!no || a.no == no) a.onay = true;
    alarmKayit = sifirsiz(m + 2000); tik(); return tamam();
  }
  if (yol == "/api/yedek") { if (!iceAktar(q.govde, true)) return hata(400, "Yedek dosyası geçersiz."); kaydet(true); return tamam(); }
  if (yol == "/api/yeniden-baslat") { kaydet(true); sayacKaydet(); hal.yenidenBaslat(); return tamam(); }
  return hata(404, "Böyle bir adres yok.");
}
