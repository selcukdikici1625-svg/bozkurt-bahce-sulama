#include "sahte.h"
#include <cstdio>
#include <cstdlib>
using std::string;
static int gecen = 0, kalan = 0;
#define T(x) do { if (x) gecen++; else { kalan++; printf("BAŞARISIZ %d: %s\n", __LINE__, #x); } } while (0)
struct Ort {
  Sahte h; Sistem s{h}; string jeton; uint32_t darbe[10] = {0};
  Ort() { h.epok = 1798441200 - 1; s.basla(); s.lisans = true; JsonDocument j = post("/api/giris", "{\"kullanici\":\"admin\",\"sifre\":\"12345678\"}"); jeton = j["jeton"].as<string>(); }   // 2026-12-28 Pazartesi 07:00
  int kod = 0;
  JsonDocument iste(const char* y, const string& yol, const string& g) { Istek q{y, yol, "", g, "Bearer " + jeton, ""}; Yanit r = s.api(q); kod = r.kod; JsonDocument j; deserializeJson(j, r.govde); return j; }
  JsonDocument post(const string& y, const string& g = "{}") { return iste("POST", y, g); }
  JsonDocument get(const string& y) { return iste("GET", y, ""); }
  void ilerle(int sn) { while (sn--) { h.t += 1000; s.akis(darbe, 1000); s.tik(); } }
};
struct Dg {   // sahte sensör düğümü: gerçek düğümle aynı protokol
  string mac, key; int tip, wv = 0; string ip, ssid, sifre; bool role = false, imzaTamam = true;
  JsonDocument rapor(Ort& o, const string& ek) {
    string g = "{\"mac\":\"" + mac + "\",\"tip\":" + std::to_string(tip) + ",\"model\":\"SAHTE\",\"n\":\"abc\",\"wv\":" + std::to_string(wv) + (ek.empty() ? "" : "," + ek) + "}";
    Yanit y = o.s.api({"POST", "/api/dugum/rapor", "", g, "", key.empty() ? "" : kripto::hmacHex(key, g)}); JsonDocument j; deserializeJson(j, y.govde); o.kod = y.kod;
    if (!j["anahtar"].isNull()) key = j["anahtar"].as<string>();
    if (j["esli"] == true) { imzaTamam = y.imza == kripto::hmacHex(key, y.govde); if (!j["wifi"].isNull()) { wv = j["wifi"]["v"]; ssid = j["wifi"]["s"].as<string>(); sifre = j["wifi"]["p"].as<string>(); } ip = j["ip"].as<string>(); role = j["role"] | false; }
    return j;
  }
};
int main() {
  { // kripto standart vektörler
    T(kripto::sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    T(kripto::hmacHex("Jefe", "what do ya want for nothing?") == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    uint8_t o[32]; kripto::pbkdf2("password", "salt", 4096, o); T(kripto::hex(o, 32) == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
  }
  { // lisans ve giriş
    Ort o; o.s.lisans = false;
    o.get("/api/durum"); T(o.kod == 403);
    o.post("/api/etkinlestir", "{\"anahtar\":\"BZK-AAAAA-AAAAA-AAAAA-AAAAA-AAAAA\"}"); T(o.kod == 401);
    o.post("/api/anahtar-uret", "{\"kullanici\":\"selcukdikici\",\"sifre\":\"yanlis\"}"); T(o.kod == 401);
    if (const char* p = getenv("BBS_URETICI_SIFRE")) {   // şifre depoda tutulmaz; yalnızca ortamdan verilirse sınanır
      JsonDocument j; j["kullanici"] = "selcukdikici"; j["sifre"] = p; string g; serializeJson(j, g);
      string a = o.post("/api/anahtar-uret", g)["anahtar"].as<string>(); T(o.kod == 200); T(a.size() == 33);
      Ort b; b.s.lisans = false; b.post("/api/etkinlestir", "{\"anahtar\":\"" + a + "\"}"); T(b.kod == 200 && b.s.lisans);   // başka cihazda da geçerli
      Sistem yeniden(b.h); yeniden.basla(); T(yeniden.lisans);
    }
    o.s.lisans = true; string j = o.jeton; o.jeton = "123.abc"; o.get("/api/durum"); T(o.kod == 401); o.jeton = j; o.get("/api/durum"); T(o.kod == 200);
    for (int i = 0; i < 6; i++) o.post("/api/giris", "{\"kullanici\":\"admin\",\"sifre\":\"x\"}"); T(o.kod == 429);
    o.ilerle(61); o.post("/api/giris", "{\"kullanici\":\"admin\",\"sifre\":\"12345678\"}"); T(o.kod == 200);
    o.post("/api/parola", "{\"eski\":\"12345678\",\"yeni\":\"yeniparola1\"}"); T(o.kod == 200); o.get("/api/durum"); T(o.kod == 401);   // eski oturum düşer
    T(o.h.dosya["/ayar.json"].find("yeniparola1") == string::npos);
  }
  { // zaman programı: gün, tarih, gece yarısı
    Ort o; o.post("/api/cikis-ayar", "{\"i\":2,\"p\":[{\"aktif\":true,\"gunler\":1,\"bas\":425,\"bit\":430}]}");
    o.ilerle(299); T(!o.s.c[2].acik); T(!o.s.c[14].acik); o.ilerle(2); T(o.s.c[2].acik); T(o.s.c[14].acik); T(o.s.roleMaskesi() == ((1u << 2) | (1u << 14)));
    o.ilerle(300); T(!o.s.c[2].acik); T(!o.s.c[14].acik);
    o.ilerle(86400); o.ilerle(0); T(!o.s.c[2].acik);
    Ort g; g.h.saatAyarla(1798441200 + 16 * 3600 - 120);  // Pzt 22:58
    g.post("/api/cikis-ayar", "{\"i\":0,\"maxDk\":0,\"p\":[{\"aktif\":true,\"gunler\":1,\"bas\":1380,\"bit\":60}]}");
    g.ilerle(130); T(g.s.c[0].acik); g.ilerle(3600); T(g.s.c[0].acik);  // Salı 00:00 sonrası, Pazartesi penceresi sürüyor
    g.ilerle(3700); T(!g.s.c[0].acik); g.ilerle(22 * 3600); T(!g.s.c[0].acik);
    Ort t; t.post("/api/cikis-ayar", "{\"i\":0,\"p\":[{\"aktif\":true,\"bas\":0,\"bit\":0,\"tarih1\":20261229,\"tarih2\":20261230}],\"maxDk\":0}");
    t.ilerle(5); T(!t.s.c[0].acik); t.ilerle(86400); T(t.s.c[0].acik); t.ilerle(86400); T(t.s.c[0].acik); t.ilerle(86400); T(!t.s.c[0].acik);
    Ort n; n.h.saatVar = false; n.post("/api/cikis-ayar", "{\"i\":0,\"p\":[{\"aktif\":true,\"bas\":0,\"bit\":0}]}"); n.ilerle(5); T(!n.s.c[0].acik); T(n.s.alarmAktif("SAAT", 0));
  }
  { // azami süre ve elle kontrol
    Ort o; o.post("/api/cikis-ayar", "{\"i\":0,\"maxDk\":10,\"p\":[{\"aktif\":true,\"bas\":0,\"bit\":0}]}"); o.ilerle(599); T(o.s.c[0].acik); o.ilerle(5); T(!o.s.c[0].acik); T(o.s.alarmAktif("AZAMI_SURE", 0));
    o.post("/api/cikis", "{\"i\":1,\"islem\":\"ac\",\"dk\":5}"); T(o.s.c[1].acik); o.ilerle(301); T(!o.s.c[1].acik);
    o.post("/api/cikis", "{\"i\":0,\"islem\":\"oto\"}"); T(o.s.c[0].acik); o.post("/api/cikis", "{\"i\":0,\"islem\":\"kapat\"}"); T(!o.s.c[0].acik); o.ilerle(60); T(!o.s.c[0].acik);
    o.post("/api/durdur", "{\"dur\":true}"); o.post("/api/cikis", "{\"i\":1,\"islem\":\"ac\"}"); T(o.kod == 409);
    Sistem y(o.h); y.basla(); T(y.durduruldu);
  }
  { // eşleştirme, imza, toprak nemi, yedek sensör, pil
    Ort o; Dg a{"AABBCC000001", "", D_TOPRAK}, b{"AABBCC000002", "", D_TOPRAK}, c{"AABBCC000003", "", D_TOPRAK};
    T(a.rapor(o, "\"s\":50")["esli"] == false); T(o.get("/api/durum")["bulunan"].size() == 1);
    o.post("/api/esle", "{\"mac\":\"AABBCC000001\"}"); T(a.rapor(o, "\"s\":50,\"t\":18.5")["esli"] == true); T(a.imzaTamam); T(a.ip == "10.0.1.1"); T(a.sifre == FABRIKA_SIFRE);
    o.post("/api/ara", "{\"oto\":true,\"sn\":600}"); b.rapor(o, "\"s\":20"); c.rapor(o, "\"s\":80"); T(o.s.d[1].var && o.s.d[2].var);
    o.post("/api/ara", "{\"sn\":0}");
    string iyi = a.key; a.key = "yanlis"; a.rapor(o, "\"s\":1"); o.ilerle(1); T(o.s.alarmAktif("IMZA", 0)); T(o.s.d[0].v[0] == 50); a.key = iyi; a.rapor(o, "\"s\":50"); o.ilerle(1); T(!o.s.alarmAktif("IMZA", 0));
    o.post("/api/plan", "{\"dugum\":[{\"id\":0,\"x\":5,\"y\":5},{\"id\":1,\"x\":30,\"y\":5},{\"id\":2,\"x\":7,\"y\":5}],\"cikis\":[{\"i\":0,\"x\":5,\"y\":6}]}");
    o.post("/api/cikis-ayar", "{\"i\":0,\"maxDk\":0,\"sensor\":[0,-1,-1],\"p\":[{\"aktif\":true,\"bas\":0,\"bit\":0,\"k\":[{\"kul\":true,\"yon\":0,\"alt\":35,\"ust\":60}]}]}");
    o.ilerle(2); T(!o.s.c[0].acik); a.rapor(o, "\"s\":30"); o.ilerle(1); T(o.s.c[0].acik); a.rapor(o, "\"s\":50"); o.ilerle(1); T(o.s.c[0].acik); a.rapor(o, "\"s\":61"); o.ilerle(1); T(!o.s.c[0].acik); a.rapor(o, "\"s\":50"); o.ilerle(1); T(!o.s.c[0].acik);
    int u; a.rapor(o, "\"s\":61,\"bat\":5500"); o.ilerle(1); T(o.s.alarmAktif("PIL_BITTI", 0)); T(o.s.oku(0, 0, &u) == 80 && u == 2);       // haritada en yakın
    o.post("/api/dugum-ayar", "{\"id\":0,\"yedek\":1}"); T(o.s.oku(0, 0, &u) == 20 && u == 1); o.ilerle(1); T(o.s.c[0].acik);                  // elle seçilen yedek
    a.rapor(o, "\"s\":61,\"bat\":9200"); o.ilerle(1); T(!o.s.alarmAktif("PIL_BITTI", 0)); T(o.s.oku(0, 0, &u) == 61 && u == 0);              // pil değişince kendiliğinden döner
    T(a.ip == "10.0.1.1");
    o.ilerle(2820); T(o.s.alarmAktif("SENSOR_YOK", 0)); T(isnan(o.s.oku(0, 0))); T(o.s.alarmAktif("VERI_YOK", 0)); T(!o.s.c[0].acik);
    o.post("/api/dugum-ayar", "{\"id\":0,\"ip\":\"10.0.1.2\"}"); T(o.kod == 409); o.post("/api/dugum-ayar", "{\"id\":0,\"ip\":\"10.0.0.10\"}"); T(o.kod == 400);
    o.post("/api/dugum-ayar", "{\"id\":0,\"ip\":\"10.0.5.77\"}"); T(o.kod == 200); a.rapor(o, "\"s\":50"); T(a.ip == "10.0.5.77");
    a.rapor(o, "\"raw\":2600"); T(o.s.d[0].v[0] == 0); a.rapor(o, "\"raw\":1100"); T(o.s.d[0].v[0] == 100); a.rapor(o, "\"raw\":2000"); o.post("/api/dugum-ayar", "{\"id\":0,\"kalibre\":\"kuru\"}"); T(o.s.d[0].kuru == 2000);
  }
  { // VE / VEYA koşulları, hava nemi ve sıcaklık
    Ort o; o.post("/api/ara", "{}"); Dg h{"AABBCC000010", "", D_HAVA}; h.rapor(o, "\"h\":90,\"t\":20");
    o.post("/api/cikis-ayar", "{\"i\":12,\"p\":[{\"aktif\":true,\"bas\":0,\"bit\":0,\"mantik\":1,\"k\":[{},{\"kul\":true,\"yon\":1,\"alt\":70,\"ust\":85},{\"kul\":true,\"yon\":1,\"alt\":26,\"ust\":30}]}]}");
    o.ilerle(1); T(o.s.c[12].acik); h.rapor(o, "\"h\":60,\"t\":20"); o.ilerle(1); T(!o.s.c[12].acik); h.rapor(o, "\"h\":60,\"t\":31"); o.ilerle(1); T(o.s.c[12].acik);
    o.post("/api/cikis-ayar", "{\"i\":12,\"p\":[{\"aktif\":true,\"bas\":0,\"bit\":0,\"mantik\":0,\"k\":[{},{\"kul\":true,\"yon\":1,\"alt\":70,\"ust\":85},{\"kul\":true,\"yon\":1,\"alt\":26,\"ust\":30}]}]}"); o.ilerle(1); T(!o.s.c[12].acik);
    h.rapor(o, "\"h\":60,\"t\":-3"); o.ilerle(1); T(o.s.alarmAktif("DON", 0)); T(o.s.c[15].acik); o.post("/api/alarm", "{}"); T(!o.s.c[15].acik); h.rapor(o, "\"h\":60,\"t\":10"); o.ilerle(1); T(!o.s.alarmAktif("DON", 0));
    h.rapor(o, "\"h\":140,\"t\":-127"); T(isnan(o.s.d[0].v[1]) && isnan(o.s.d[0].v[2]));
  }
  { // akış yok, kaçak, SMS
    Ort o; o.post("/api/sms", "{\"aktif\":true,\"seviye\":2,\"no\":[\"+90 555 111 22 33\",\"\",\"\",\"\",\"\"]}"); T(o.s.sms.no[0] == "+905551112233");
    o.post("/api/cikis-ayar", "{\"i\":3,\"ad\":\"Domates şerit\",\"debi\":3,\"debiMin\":2}"); o.post("/api/cikis", "{\"i\":3,\"islem\":\"ac\",\"dk\":30}");
    o.darbe[3] = 75; o.ilerle(60); T(o.s.c[3].acik); T(fabs(o.s.debi[3] - 10) < 0.1); T(o.s.c[3].litreBugun > 9 && o.s.c[3].litreBugun < 11);
    o.darbe[3] = 0; o.ilerle(20); T(!o.s.c[3].acik && o.s.c[3].kilit); T(o.s.alarmAktif("AKIS_YOK", 3)); T(o.s.smsKuyruk.size() == 1);
    T(o.s.smsKuyruk[0].metin.find("Domates serit acik ama su akmiyor") != string::npos); T(o.s.smsKuyruk[0].metin.size() <= 160);
    o.post("/api/cikis", "{\"i\":3,\"islem\":\"ac\"}"); T(o.kod == 409); o.post("/api/cikis", "{\"i\":3,\"islem\":\"kilit\"}"); T(!o.s.alarmAktif("AKIS_YOK", 3)); T(!o.s.c[3].acik);
    o.s.smsSonuc(true); o.ilerle(60); o.darbe[3] = 20; o.ilerle(80); T(o.s.alarmAktif("KACAK", 3)); o.darbe[3] = 0; o.ilerle(15); T(!o.s.alarmAktif("KACAK", 3));
    Ort k; k.post("/api/cikis-ayar", "{\"i\":3,\"debi\":3,\"debiMin\":2}"); k.post("/api/cikis", "{\"i\":3,\"islem\":\"ac\"}"); k.ilerle(24); T(k.s.c[3].acik); k.ilerle(15); T(k.s.c[3].kilit);  // hiç su gelmezse
  }
  { // şifre: önce sensörler, en son merkez
    Ort o; o.post("/api/ara", "{}"); Dg a{"AABBCC000001", "", D_TOPRAK}, b{"AABBCC000002", "", D_HAVA}; a.rapor(o, ""); b.rapor(o, "");
    a.rapor(o, ""); b.rapor(o, ""); T(a.wv == 1 && b.wv == 1);
    o.post("/api/ap-sifre", "{\"sifre\":\"kisa\"}"); T(o.kod == 400);
    o.post("/api/ap-sifre", "{\"ssid\":\"\",\"sifre\":\"yenisifre99\"}"); o.ilerle(30); T(o.s.apSifre() == FABRIKA_SIFRE);
    a.rapor(o, ""); T(a.sifre == "yenisifre99"); a.rapor(o, ""); o.ilerle(30); T(o.s.apSifre() == FABRIKA_SIFRE);        // b henüz almadı
    b.rapor(o, ""); o.ilerle(30); T(o.s.apSifre() == FABRIKA_SIFRE); b.rapor(o, ""); o.ilerle(10); T(o.s.apSifre() == "yenisifre99"); T(o.s.wifi.eskiSifre == FABRIKA_SIFRE);
    T(o.get("/api/ayar")["wifi"]["sifre"].isNull());
    o.post("/api/kurtarma", "{\"mod\":\"fabrika\"}"); T(o.s.apSifre() == FABRIKA_SIFRE); o.ilerle(901); T(o.s.apSifre() == "yenisifre99");
    o.post("/api/ap-sifre", "{\"sifre\":\"ucuncu1234\"}"); a.rapor(o, ""); a.rapor(o, ""); o.post("/api/ap-iptal"); a.rapor(o, ""); T(a.sifre == "yenisifre99"); a.rapor(o, ""); T((uint32_t)a.wv == o.s.wifi.surum);
  }
  { // kablosuz ısıtıcı modülü
    Ort o; o.post("/api/ara", "{}"); Dg m{"AABBCC0000F1", "", D_ISITICI}; m.rapor(o, "\"role\":false"); T(o.s.c[16].mac == m.mac); T(!m.role);
    o.post("/api/cikis", "{\"i\":16,\"islem\":\"ac\",\"dk\":60}"); T(o.s.c[16].acik); m.rapor(o, "\"role\":false"); T(m.role); T(m.imzaTamam);
    for (int i = 0; i < 8; i++) { o.ilerle(10); m.rapor(o, "\"role\":false"); o.ilerle(1); } T(o.s.alarmAktif("MODUL_ROLE", 0)); m.rapor(o, "\"role\":true"); o.ilerle(1); T(!o.s.alarmAktif("MODUL_ROLE", 0));
    o.ilerle(100); T(o.s.alarmAktif("SENSOR_YOK", 0));
    o.post("/api/dugum-sil", "{\"id\":0}"); T(o.s.c[16].mac.empty()); o.ilerle(1); T(!o.s.alarmAktif("SENSOR_YOK", 0));
  }
  { // yedek, izleme, bozuk girdi
    Ort o; string y = o.s.disaAktar(); Ort p; Yanit r = p.s.api({"POST", "/api/yedek", "", y, "Bearer " + p.jeton, ""}); T(r.kod == 200);
    p.jeton = "x"; p.get("/api/durum"); T(p.kod == 401); p.s.genel.izleSerbest = true; p.get("/api/durum"); T(p.kod == 200); JsonDocument a = p.get("/api/ayar"); T(a["sms"].isNull() && a["wifi"].isNull()); p.post("/api/cikis", "{\"i\":1,\"islem\":\"ac\"}"); T(p.kod == 401); p.get("/api/yedek"); T(p.kod == 401);
    o.post("/api/cikis", "{bozuk"); T(o.kod == 400); o.post("/api/cikis", "{\"i\":99,\"islem\":\"ac\"}"); T(o.kod == 400); o.post("/api/cikis", "{\"i\":14,\"islem\":\"ac\"}"); T(o.kod == 400);
    o.post("/api/cikis-ayar", "{\"i\":0,\"p\":[{\"bas\":99999,\"gunler\":-4}],\"sensor\":[77,-9,3]}"); T(o.s.c[0].p[0].bas == 1439 && o.s.c[0].sensor[0] == -1);
    o.h.t = 0xFFFFFFFFu - 5000; o.s.c[0].manuel = 1; o.s.c[0].manuelBit = o.h.t + 60000; o.s.tik(); T(o.s.c[0].acik); o.ilerle(30); T(o.s.c[0].acik); o.ilerle(40); T(!o.s.c[0].acik);   // 49 günlük sayaç taşması
  }
  printf("%d geçti, %d başarısız\n", gecen, kalan); return kalan != 0;
}
