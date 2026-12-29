# Bozkurt Bahçe Sulama

ESP32 tabanlı, tabletten yönetilen bahçe ve sera otomasyonu. Merkez kendi WiFi ağını kurar, pilli sensörlerden veri toplar, 10 vanayı, ısıtıcıları ve fanları programlara göre çalıştırır, sorun olunca ekranda, sirenle ve SMS ile uyarır. İnternet olmadan da çalışır.

![Canlı plan](belgeler/gorsel/canli.png)

## Neler yapar

- **10 vana**, 2 kablolu ısıtıcı, 2 fan, pompa ve siren çıkışı; ayrıca 4 adede kadar kablosuz ısıtıcı modülü.
- Her çıkış için 4 ayrı program: gün, tarih aralığı, saat, toprak nemi, hava nemi, sıcaklık.
- 9 V pilli kablosuz sensörler (toplam 32 cihaz): sıcaklık, hava nemi, toprak nemi ve aynı probdan toprak sıcaklığı.
- Sensörler MAC adresiyle tanınır, IP adresleri merkezden değiştirilir, pil değişince ayar kaybolmaz.
- Pili biten sensörün yerine plan üzerinde en yakın veya sizin seçtiğiniz sensör kullanılır.
- Vana açıkken debimetre akış ölçmezse vana kapatılıp kilitlenir, konumuyla birlikte SMS gönderilir.
- Monitör için tam ekran izleme görünümü: hangi vana açık, bahçenin neresinde.
- WiFi şifresi değişirken önce bütün sensörlere gönderilir, merkez en son geçer.

## Hızlı başlangıç

1. Donanımı [DONANIM.md](belgeler/DONANIM.md) belgesindeki tabloya göre bağlayın.
2. Yazılımı yükleyin ([kurulum adımları](belgeler/KULLANIM_KILAVUZU.md#1-yazılımı-yükleme)).
3. Tabletten `BOZKURT BAHÇE SULAMA` ağına bağlanın (şifre `123456789`) ve `http://10.0.0.10` adresini açın.
4. Seri anahtarını girin, ardından `admin` / `12345678` ile oturum açın ve iki şifreyi de değiştirin.

Resimli anlatım: **[Kurulum, cihaz tanıtma ve alarm kılavuzu (PDF)](belgeler/Bozkurt-Kurulum-ve-Alarm-Kilavuzu.pdf)**

Ayrıntılar: **[Kullanım kılavuzu](belgeler/KULLANIM_KILAVUZU.md)**

## Klasörler

| Klasör | İçerik |
|---|---|
| `BozkurtMerkez/` | Merkez yazılımı (Arduino IDE ile açılır) |
| `BozkurtDugum/` | Pilli sensör ve ısıtıcı modülü yazılımı |
| `web/` | Web arayüzü; değiştirince `python3 araclar/gom.py` çalıştırın |
| `test/` | Birim testleri, bilgisayarda çalışan simülatör, tarayıcı testi |
| `belgeler/` | Kılavuz ve donanım belgesi |

## Kart olmadan denemek

```sh
git clone --depth 1 -b v7.4.2 https://github.com/bblanchon/ArduinoJson test/ArduinoJson
cd test && make && ./test_c        # birim testleri
./sim --acik                       # http://localhost:8080, admin / 12345678
```

Simülatör merkezin gerçek çekirdeğini 18 sanal cihazla çalıştırır.

## Makale (ön baskı)

Selçuk Dikici, *A Fail-Safe, Internet-Independent Irrigation and Greenhouse Controller Based on ESP32*, 30 Aralık 2026: [PDF, İngilizce](belgeler/preprint-irrigation-controller.pdf) · DOI: [10.5281/zenodo.25772465](https://doi.org/10.5281/zenodo.25772465)

Hakem değerlendirmesinden geçmemiştir. Claude (Anthropic) desteğiyle hazırlanmıştır.
