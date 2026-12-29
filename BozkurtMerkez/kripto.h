// SHA-256 / HMAC / PBKDF2 - harici kütüphane gerektirmez.
// Bu dosya BozkurtMerkez ve BozkurtDugum klasörlerinde birebir aynı olmalıdır.
#pragma once
#include <stdint.h>
#include <string.h>
#include <string>

namespace kripto {

struct Sha256 {
  uint32_t h[8]; uint8_t blok[64]; uint64_t boy; size_t dolu;
  Sha256() { basla(); }
  void basla() {
    static const uint32_t ilk[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    memcpy(h, ilk, sizeof h); boy = 0; dolu = 0;
  }
  static uint32_t r(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
  void isle(const uint8_t* p) {
    static const uint32_t k[64] = {
      0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
      0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
      0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
      0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i*4] << 24 | (uint32_t)p[i*4+1] << 16 | (uint32_t)p[i*4+2] << 8 | p[i*4+3];
    for (int i = 16; i < 64; i++) {
      uint32_t s0 = r(w[i-15],7) ^ r(w[i-15],18) ^ (w[i-15] >> 3), s1 = r(w[i-2],17) ^ r(w[i-2],19) ^ (w[i-2] >> 10);
      w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
    for (int i = 0; i < 64; i++) {
      uint32_t t1 = hh + (r(e,6)^r(e,11)^r(e,25)) + ((e&f)^(~e&g)) + k[i] + w[i];
      uint32_t t2 = (r(a,2)^r(a,13)^r(a,22)) + ((a&b)^(a&c)^(b&c));
      hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
  }
  void ekle(const void* v, size_t n) {
    const uint8_t* p = (const uint8_t*)v; boy += n;
    while (n) {
      size_t m = 64 - dolu; if (m > n) m = n;
      memcpy(blok + dolu, p, m); dolu += m; p += m; n -= m;
      if (dolu == 64) { isle(blok); dolu = 0; }
    }
  }
  void bitir(uint8_t* c) {
    uint64_t bit = boy * 8; uint8_t x = 0x80; ekle(&x, 1); x = 0;
    while (dolu != 56) ekle(&x, 1);
    uint8_t l[8]; for (int i = 0; i < 8; i++) l[i] = (uint8_t)(bit >> (56 - 8*i));
    ekle(l, 8);
    for (int i = 0; i < 8; i++) for (int j = 0; j < 4; j++) c[i*4+j] = (uint8_t)(h[i] >> (24 - 8*j));
  }
};

struct Hmac {
  Sha256 ic0, dis0;   // anahtar emdirilmiş başlangıç durumları (PBKDF2'yi hızlandırır)
  explicit Hmac(const std::string& a) {
    uint8_t k[64] = {0};
    if (a.size() > 64) { Sha256 s; s.ekle(a.data(), a.size()); s.bitir(k); } else memcpy(k, a.data(), a.size());
    uint8_t p[64];
    for (int i = 0; i < 64; i++) p[i] = k[i] ^ 0x36;
    ic0.ekle(p, 64);
    for (int i = 0; i < 64; i++) p[i] = k[i] ^ 0x5c;
    dis0.ekle(p, 64);
  }
  void hesapla(const void* v, size_t n, uint8_t* c) const {
    uint8_t t[32]; Sha256 a = ic0; a.ekle(v, n); a.bitir(t);
    Sha256 b = dis0; b.ekle(t, 32); b.bitir(c);
  }
};

inline std::string hex(const uint8_t* p, size_t n) {
  static const char* h = "0123456789abcdef"; std::string s;
  for (size_t i = 0; i < n; i++) { s += h[p[i] >> 4]; s += h[p[i] & 15]; }
  return s;
}
inline std::string sha256Hex(const std::string& v) { uint8_t c[32]; Sha256 s; s.ekle(v.data(), v.size()); s.bitir(c); return hex(c, 32); }
inline std::string hmacHex(const std::string& a, const std::string& v) { uint8_t c[32]; Hmac(a).hesapla(v.data(), v.size(), c); return hex(c, 32); }
inline void pbkdf2(const std::string& parola, const std::string& tuz, uint32_t tur, uint8_t* c) {
  Hmac h(parola); std::string s = tuz; s += std::string("\0\0\0\1", 4);
  uint8_t u[32]; h.hesapla(s.data(), s.size(), u); memcpy(c, u, 32);
  for (uint32_t i = 1; i < tur; i++) { h.hesapla(u, 32, u); for (int j = 0; j < 32; j++) c[j] ^= u[j]; }
}
inline bool esit(const std::string& a, const std::string& b) {   // sabit zamanlı karşılaştırma
  if (a.size() != b.size()) return false;
  uint8_t f = 0; for (size_t i = 0; i < a.size(); i++) f |= (uint8_t)(a[i] ^ b[i]);
  return f == 0;
}
}  // namespace kripto
