# Donanım ve bağlantılar

> **230 V uyarısı:** Isıtıcı, pompa ve şebeke bağlantılarını yetkili bir elektrikçi yapmalıdır. Seradaki nemli ortam nedeniyle 30 mA kaçak akım rölesi, sigorta, IP65 pano ve topraklama şarttır. Isıtıcıya, yazılımdan bağımsız çalışan mekanik bir aşırı sıcaklık termostatı seri bağlayın.

Eski sistemdeki Arduino Mega'nın WiFi'ı olmadığı için merkez ESP32'ye taşındı. Eldeki DS3231 saat modülü ve 20x4 I2C LCD aynen kullanılabilir. Düğmelere gerek kalmadı.

## Merkez için malzemeler

| Parça | Adet | Not |
|---|---|---|
| ESP32 DevKit (ESP32-WROOM-32, 4 MB) | 1 | |
| MCP23017 I2C genişletici modülü | 1 | Adres 0x20 (A0, A1, A2 GND'ye) |
| 16 kanallı röle kartı, optokuplörlü, LOW tetiklemeli | 1 | 3,3 V sinyalle çeken model seçin. Eldeki 8 kanallı 12 V kart ilk 8 çıkış için kullanılabilir. |
| DS3231 saat modülü ve CR2032 pil | 1 | |
| SIM A7670E 4G modem kartı, anten, SIM kart | 1 | SMS için. IMEI'si Türkiye'de kayıtlı bir ürün alın, SIM kartın PIN sorgusunu kapatın. |
| Debimetre (YF-S201, YF-B10 vb.) | 1-10 | Tek ana sayaç veya vana başına bir sayaç |
| 12 V 5 A güç kaynağı, 5 V 3 A çevirici | 1+1 | Vanalar 24 V AC ise onlara ayrıca trafo gerekir |
| 20x4 I2C LCD | 1 | İsteğe bağlı |

### Merkez bağlantı tablosu

| ESP32 | Bağlanan |
|---|---|
| GPIO21 (SDA), GPIO22 (SCL) | MCP23017, DS3231, LCD (LCD 5 V ile çalışıyorsa araya seviye çevirici koyun) |
| GPIO16 | Modem TX |
| GPIO17 | Modem RX |
| GPIO13, 14, 18, 19, 23, 25, 26, 27, 32, 33 | Debimetre D1, D2, D3 … D10 (sırayla) |
| EN | MCP23017 RESET (kart sıfırlanınca röleler bırakır) |
| 3V3 | MCP23017 ve DS3231 beslemesi |
| 5V (VIN), GND | 5 V çevirici. Bütün GND uçları ortak olmalı. |

Debimetre 5 V ile beslenir ve 5 V darbe üretir. Sinyali ESP32'ye doğrudan vermeyin: sinyal ucundan 10 kΩ ile GPIO'ya, GPIO'dan 20 kΩ ile GND'ye bağlayın.

| MCP23017 | Röle | Görev |
|---|---|---|
| GPA0 – GPA7 | 1 – 8 | Vana 1 – 8 |
| GPB0, GPB1 | 9, 10 | Vana 9, 10 |
| GPB2, GPB3 | 11, 12 | Isıtıcı 1, 2 |
| GPB4, GPB5 | 13, 14 | Fan 1, 2 |
| GPB6 | 15 | Pompa (bir vana açılınca kendiliğinden çalışır) |
| GPB7 | 16 | Siren |

Vananın bir ucu güç kaynağının eksisine, diğer ucu rölenin NO ucuna; rölenin COM ucu güç kaynağının artısına bağlanır. DC vanalarda bobine ters 1N4007 diyot ekleyin. Isıtıcı ve pompayı röle kartından doğrudan beslemeyin: röle, akıma uygun bir kontaktörü çeksin.

## Pilli sensör

Yazılım, takılı sensörü ilk açılışta kendisi tanır.

| Tür | Sensör | Bağlantı |
|---|---|---|
| Sıcaklık | DS18B20 | Veri GPIO4, GPIO4 ile GPIO3 arasına 4,7 kΩ, besleme GPIO3 |
| Hava nemi + sıcaklık (iç, havalandırma girişi ve çıkışı) | SHT31 veya AHT20 | SDA GPIO5, SCL GPIO6, besleme GPIO3 |
| Toprak nemi + sıcaklığı, **önerilen** | RS485 Modbus nem+sıcaklık probu (5-30 V, adres 1, 9600 veya 4800 baud) | MAX3485: RO GPIO20, DI GPIO21, DE+RE GPIO7, besleme GPIO3. Prob artısı MOSFET üzerinden 9 V |
| Toprak nemi + sıcaklığı, ekonomik | Kapasitif prob v2.0 ve ona sabitlenmiş su geçirmez DS18B20 | Analog çıkış GPIO1, GPIO1 ile GND arasına 1 MΩ, DS18B20 yukarıdaki gibi, besleme GPIO3 |

Ortak parçalar:

- ESP32-C3 SuperMini. Kartın güç LED'ini sökün, yoksa pili o bitirir.
- 9 V'tan 3,3 V'a, bekleme akımı 20 µA altında olan bir çevirici (TPS62172 veya eşdeğeri), kartın **3V3** ucuna. MP2307 gibi genel amaçlı küçük çeviriciler boşta birkaç mA çeker ve pili günler içinde bitirir.
- 3V3 ile GND arasına 470 µF kondansatör.
- Pil ölçümü: 9 V'tan 1 MΩ ile GPIO0'a, GPIO0'dan 300 kΩ ve 100 nF ile GND'ye.
- RS485 prob beslemesi: GPIO10 yüksek olunca 9 V'u açan P-kanal MOSFET (AO3401) ve NPN sürücü. NPN'in bazı ile GND arasına 100 kΩ koyun, uykuda besleme kapalı kalsın.

RS485 probunuz 0 numaralı yazaçta nem, 1 numaralıda sıcaklık vermelidir (değer x10). Yaygın problar böyledir; farklıysa `BozkurtDugum.ino` içindeki `rs485Oku` düzenlenir.

### Pil ömrü

Hesaba dayalı tahmindir, ölçülmemiştir. Ölçüm aralığı 15 dakika kabul edilmiştir.

| Pil | Sıcaklık, nem, kapasitif prob | RS485 prob |
|---|---|---|
| 9 V blok pil (yaklaşık 500 mAh) | yaklaşık 3 ay | yaklaşık 2 ay |
| 6 adet AA (yine 9 V, yaklaşık 2500 mAh) | 1 yıldan uzun | yaklaşık 10 ay |

6'lı AA yuvası aynı uçlara bağlanır, yazılımda değişiklik gerekmez.

## Kablosuz ısıtıcı modülü

ESP32-C3, 230 V'tan 5 V güç kaynağı ve tek kanallı röle. Röle girişi GPIO10. Röle bir kontaktörü, kontaktör ısıtıcıyı çeker. `isitici-modulu` yazılımı yüklenir. Merkezle bağlantı yaklaşık 3 dakika koparsa röle kendiliğinden bırakır.

## Kapsama

Merkezi seranın ortasına yakın ve yüksek bir yere koyun, metal pano içindeyse dış antenli ESP32-WROOM-32U kullanın. Merkeze aynı anda en çok 10 cihaz bağlanabilir. Sensörler yalnızca birkaç saniye bağlı kaldığından 32 cihaz sorun olmaz, ama tablet, telefon, monitör ve ısıtıcı modülleri sürekli yer tutar.
