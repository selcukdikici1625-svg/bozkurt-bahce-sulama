#!/usr/bin/env python3
"""web/index.html dosyasını sıkıştırıp BozkurtMerkez/web_arayuz.h içine gömer."""
import gzip, pathlib
kok = pathlib.Path(__file__).resolve().parent.parent
v = gzip.compress((kok / "web/index.html").read_bytes(), 9, mtime=0)
s = "// araclar/gom.py tarafından üretildi. Elle değiştirmeyin; web/index.html dosyasını düzenleyin.\n#pragma once\n#include <Arduino.h>\n"
s += f"static const size_t WEB_ARAYUZ_BOY = {len(v)};\nstatic const uint8_t WEB_ARAYUZ[] PROGMEM = {{\n"
s += "\n".join(",".join(str(b) for b in v[i:i+32]) + "," for i in range(0, len(v), 32)) + "\n};\n"
(kok / "BozkurtMerkez/web_arayuz.h").write_text(s, encoding="utf-8")
print(f"web_arayuz.h: {len(v)} bayt")
