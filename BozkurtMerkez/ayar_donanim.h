// Merkez kartı (ESP32-WROOM-32 DevKit) bacak bağlantıları
#pragma once
#define PIN_SDA 21
#define PIN_SCL 22
#define PIN_GSM_RX 16          // GSM modülünün TX ucu
#define PIN_GSM_TX 17          // GSM modülünün RX ucu
#define PIN_LED 2
#define PIN_DUGME 0            // BOOT düğmesi: 10 sn basılı tutunca şifreler fabrika ayarına döner
static const uint8_t PIN_DEBI[10] = {13, 14, 18, 19, 23, 25, 26, 27, 32, 33};
#define ADR_MCP 0x20           // MCP23017 (A0=A1=A2=GND)
#define ADR_RTC 0x68           // DS3231
#define SAAT_DILIMI 10800      // Türkiye, UTC+3
