// Düğüm kartı (ESP32-C3) bacak bağlantıları
#pragma once
// 0: pilli sensör, 1: röleli ısıtıcı modülü (şebekeden beslenir)
#ifndef DUGUM_ISITICI
#define DUGUM_ISITICI 0
#endif
#define PIN_PIL 0              // 9V -> 1M -> bacak -> 300k -> GND (100 nF paralel)
#define PIN_TOPRAK 1           // kapasitif prob analog çıkışı
#define PIN_GUC33 3            // 3,3 V sensörlerin beslemesi doğrudan bu bacaktan (en çok ~20 mA)
#define PIN_DS18 4             // DS18B20 veri (4,7k ile PIN_GUC33'e çekilir)
#define PIN_SDA 5
#define PIN_SCL 6
#define PIN_RS485_YON 7        // MAX3485 DE+RE
#define PIN_LED 8
#define PIN_DUGME 9            // BOOT
#define PIN_GUC9 10            // RS485 probun 9 V beslemesini açan MOSFET; ısıtıcı modülünde RÖLE çıkışı
#define PIN_RS485_RX 20
#define PIN_RS485_TX 21
#define PIL_CARPAN 4.3333f     // (1000k + 300k) / 300k; ölçü aletiyle farklıysa düzeltin
#define ROLE_TERS 1            // ısıtıcı modülü rölesi LOW ile çeker
