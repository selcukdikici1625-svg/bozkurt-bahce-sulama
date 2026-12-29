// Bilgisayarda çalışan sahte donanım (test ve simülatör için)
#pragma once
#include "../BozkurtMerkez/cekirdek.h"
#include "../BozkurtMerkez/kripto.h"
#include <map>
#include <random>
struct Sahte : Donanim {
  uint32_t t = 1000, epok = 1798441200; bool saatVar = true, yeniden = false; std::map<std::string, std::string> dosya; std::mt19937 r{42};
  uint32_t ms() override { return t; }
  uint32_t saat() override { return saatVar ? epok + t / 1000 : 0; }
  void saatAyarla(uint32_t s) override { epok = s - t / 1000; saatVar = true; }
  void rastgele(uint8_t* p, size_t n) override { while (n--) *p++ = r(); }
  bool dosyaOku(const char* a, std::string& s) override { auto i = dosya.find(a); if (i == dosya.end()) return false; s = i->second; return true; }
  bool dosyaYaz(const char* a, const std::string& s) override { dosya[a] = s; return true; }
  std::string seriNo() override { return "BBS-TEST01"; }
  std::string wifiTara() override { return "{\"suruyor\":false,\"ag\":[{\"ssid\":\"Ev Agi\",\"rssi\":-48,\"sifreli\":true},{\"ssid\":\"Komsu\",\"rssi\":-77,\"sifreli\":true}]}"; }
  void yenidenBaslat() override { yeniden = true; }
};
