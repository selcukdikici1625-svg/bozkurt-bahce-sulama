// Simülatör: gerçek merkez çekirdeği + sahte sera. Arayüzü kart olmadan denemek için.
//   ./sim [port]   ->  http://localhost:8080   (--acik: seri anahtarını atla)
#include "sahte.h"
#include <arpa/inet.h>
#include <chrono>
#include <fstream>
#include <netinet/in.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>
using std::string;
struct Sensor { string mac, key; int tip; const char* model; float s, h, t; int pil; int wv = 0; uint32_t son = 0; bool role = false; };
int main(int ac, char** av) {
  int port = 8080; bool acik = false; for (int i = 1; i < ac; i++) { if (string(av[i]) == "--acik") acik = true; else port = atoi(av[i]); }
  Sahte h; auto t0 = std::chrono::steady_clock::now(); h.epok = time(nullptr) + 10800;
  Sistem s(h); s.basla(); s.dd.gsm = s.dd.gsmKayit = true; s.dd.gsmSinyal = 68; s.dd.saatKaynak = "DS3231"; s.dd.apIstemci = 2; s.dd.bosBellek = 142000; if (acik) s.lisans = true;
  std::vector<Sensor> v;
  for (int i = 0; i < 10; i++) v.push_back({"A0B1C200010" + std::to_string(i), "", 1, "DS18B20", 0, 0, 21.f + i % 4, 8800 - i * 60});
  for (int i = 0; i < 3; i++) v.push_back({"A0B1C200020" + std::to_string(i), "", 2, "SHT3x", 0, 58.f + i * 9, 23.f + i, 8600});
  for (int i = 0; i < 4; i++) v.push_back({"A0B1C200030" + std::to_string(i), "", 3, i % 2 ? "Kapasitif + DS18B20" : "RS485 nem+sıcaklık", 34.f + i * 11, 0, 17.5f + i / 2.f, i == 3 ? 6500 : 8400});
  v.push_back({"A0B1C2000400", "", 4, "Röle modülü", 0, 0, 0, 0});
  int f = socket(AF_INET, SOCK_STREAM, 0), bir = 1; setsockopt(f, SOL_SOCKET, SO_REUSEADDR, &bir, sizeof bir);
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons(port);
  if (bind(f, (sockaddr*)&a, sizeof a) || listen(f, 16)) { perror("port"); return 1; }
  printf("http://localhost:%d\n", port); fflush(stdout);
  uint32_t son = 0;
  for (;;) {
    h.t = 1000 + std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    h.epok = time(nullptr) + 10800 - h.t / 1000;
    if (h.t - son >= 1000) {
      uint32_t gec = h.t - son; son = h.t; uint32_t d[10] = {0};
      for (int i = 0; i < 9; i++) if (s.c[i].acik && s.c[i].debi >= 0) d[s.c[i].debi] = 60 + h.r() % 10;     // vana 10'da su yok: akış alarmını denemek için
      s.akis(d, gec); s.tik(); if (!s.smsKuyruk.empty()) { printf("SMS -> %s: %s\n", s.smsKuyruk[0].no.c_str(), s.smsKuyruk[0].metin.c_str()); fflush(stdout); s.smsSonuc(true); }
      for (auto& q : v) if (h.t - q.son > (q.tip == 4 ? 5000u : 8000u)) {
        q.son = h.t; q.t += ((int)(h.r() % 5) - 2) * 0.1f; std::ostringstream g; g << "{\"mac\":\"" << q.mac << "\",\"tip\":" << q.tip << ",\"model\":\"" << q.model << "\",\"fw\":\"sim\",\"wv\":" << q.wv << ",\"rssi\":-" << 45 + h.r() % 30 << ",\"n\":\"1\"";
        if (q.pil) g << ",\"bat\":" << q.pil; if (q.tip < 4) g << ",\"t\":" << q.t; if (q.tip == 2) g << ",\"h\":" << q.h; if (q.tip == 3) { if (string(q.model)[0] == 'K') g << ",\"raw\":" << 2600 - (int)(q.s * 15); else g << ",\"s\":" << q.s; }
        if (q.tip == 4) g << ",\"role\":" << (q.role ? "true" : "false"); g << "}";
        Yanit y = s.api({"POST", "/api/dugum/rapor", "", g.str(), "", q.key.empty() ? "" : kripto::hmacHex(q.key, g.str())}); JsonDocument j; deserializeJson(j, y.govde);
        if (!j["anahtar"].isNull()) q.key = j["anahtar"].as<string>(); if (!j["wifi"].isNull()) q.wv = j["wifi"]["v"]; q.role = j["role"] | false;
      }
    }
    pollfd p{f, POLLIN, 0}; if (poll(&p, 1, 100) <= 0) continue;
    int c = accept(f, nullptr, nullptr); if (c < 0) continue; timeval tv{1, 0}; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    string r; char b[4096]; ssize_t n; size_t uz = 0, bas = string::npos;
    while ((n = read(c, b, sizeof b)) > 0) { r.append(b, n); if (bas == string::npos && (bas = r.find("\r\n\r\n")) != string::npos) { bas += 4; for (size_t k = 0; (k = r.find("\r\n", k)) < bas - 2;) { k += 2; if (strncasecmp(r.c_str() + k, "content-length:", 15) == 0) uz = atoi(r.c_str() + k + 15); } } if (bas != string::npos && r.size() >= bas + uz) break; }
    if (bas == string::npos) { close(c); continue; }
    Istek q; std::istringstream is(r); is >> q.yontem >> q.yol; size_t so = q.yol.find('?'); if (so != string::npos) { q.sorgu = q.yol.substr(so + 1); q.yol.resize(so); }
    for (size_t k = 0; (k = r.find("\r\n", k)) < bas - 2;) { k += 2; size_t e = r.find("\r\n", k); if (strncasecmp(r.c_str() + k, "authorization: ", 15) == 0) q.yetki = r.substr(k + 15, e - k - 15); }
    q.govde = r.substr(bas); string govde, tur = "application/json"; int kod = 200;
    if (q.yol.compare(0, 5, "/api/") == 0) { Yanit y = s.api(q); govde = y.govde; kod = y.kod; }
    else { std::ifstream d("../web/index.html"); govde.assign(std::istreambuf_iterator<char>(d), {}); tur = "text/html; charset=utf-8"; }
    string y = "HTTP/1.1 " + std::to_string(kod) + " X\r\nContent-Type: " + tur + "\r\nContent-Length: " + std::to_string(govde.size()) + "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + govde;
    for (size_t g = 0; g < y.size();) { ssize_t w = send(c, y.data() + g, y.size() - g, MSG_NOSIGNAL); if (w <= 0) break; g += w; }
    close(c);
  }
}
