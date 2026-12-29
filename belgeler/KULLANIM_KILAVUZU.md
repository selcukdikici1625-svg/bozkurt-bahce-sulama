# Kullanım kılavuzu

1. [Yazılımı yükleme](#1-yazılımı-yükleme)
2. [İlk açılış](#2-ilk-açılış)
3. [Güvenli deneme](#3-güvenli-deneme)
4. [Sensör ekleme](#4-sensör-ekleme)
5. [Planı yerleştirme](#5-planı-yerleştirme)
6. [Vana, fan ve ısıtıcı programlama](#6-vana-fan-ve-ısıtıcı-programlama)
7. [Alarmlar ve SMS](#7-alarmlar-ve-sms)
8. [Monitörden izleme](#8-monitörden-izleme)
9. [İnternet bağlantısı ve IP adresleri](#9-internet-bağlantısı-ve-ip-adresleri)
10. [WiFi şifresini değiştirme](#10-wifi-şifresini-değiştirme)
11. [Pil değiştirme](#11-pil-değiştirme)
12. [Sorun giderme](#12-sorun-giderme)

## 1. Yazılımı yükleme

### Hazır dosyayla (kolay yol)

1. Deponun **Releases** sayfasından dosyaları indirin. Orada sürüm yoksa **Actions** sekmesinde en üstteki yeşil derlemeyi açıp en alttaki **yazilim** paketini indirin:
   - merkez: `merkez-ilk-kurulum.bin`
   - pilli sensör: `sensor-ilk-kurulum.bin`
   - kablosuz ısıtıcı modülü: `isitici-modulu-ilk-kurulum.bin`
2. Kartı USB kabloyla bilgisayara takın.
3. Chrome veya Edge ile Espressif'in yükleyicisini açın: <https://espressif.github.io/esptool-js/>. **Connect** deyip kartı seçin.
4. Adrese `0x0` yazın, dosyayı seçin, **Program** deyin.
5. Bitince kartın RST/EN düğmesine basın.

### Arduino IDE ile

1. *Tercihler > Ek devre kartı yöneticisi adresleri*: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. Kart yöneticisinden **esp32 (Espressif) 3.3.5** sürümünü, kütüphane yöneticisinden **ArduinoJson** ve **OneWire** kütüphanelerini kurun.
3. Merkez için `BozkurtMerkez/BozkurtMerkez.ino` dosyasını açın. Kart: *ESP32 Dev Module*, Partition Scheme: *Minimal SPIFFS (1.9MB APP with OTA)*.
4. Sensör için `BozkurtDugum/BozkurtDugum.ino` dosyasını açın. Kart: *ESP32C3 Dev Module*, USB CDC On Boot: *Enabled*. Isıtıcı modülü yapıyorsanız önce `ayar_donanim.h` içinde `DUGUM_ISITICI` değerini `1` yapın.

## 2. İlk açılış

1. Tabletten WiFi ağına bağlanın: **BOZKURT BAHÇE SULAMA**, şifre **123456789**. Tablet "internet yok" uyarısı verirse bağlı kalmayı seçin.
2. Tarayıcıda **http://10.0.0.10** adresini açın.
3. **Seri anahtarını** girin. Yetkili kurulumcu anahtarı aynı ekrandaki *Seri anahtarı üret* bölümünden kendi kullanıcı adı ve şifresiyle üretir. Aynı anahtar bütün merkezlerde geçerlidir ve bir kez girilir.
4. Kullanıcı adı **admin**, şifre **12345678** ile giriş yapın.
5. *Ayarlar > Yönetici şifresi* ve *Ayarlar > Sistem WiFi adı ve şifresi* bölümlerinden iki şifreyi de değiştirin. WiFi şifresini sensörleri ekledikten sonra değiştirmek daha kolaydır.
6. *Ayarlar > Saat > Bu cihazın saatini gönder* deyin. Saat bilinmeden zaman programları çalışmaz.

## 3. Güvenli deneme

Vanaları suya, ısıtıcıları şebekeye bağlamadan önce:

1. *Ayarlar* sayfasının üstünde röle kartı ve saat modülü "çalışıyor" görünmeli.
2. *Vanalar* sayfasından her çıkışı 1 dakika açın, doğru rölenin çektiğini dinleyin. Röleler ters çalışıyorsa (kapalıyken çekiyorsa) *Ayarlar > Debimetre, alarm ve çalışma sınırları > Röle kartı LOW sinyalle çekiyor* seçeneğini değiştirin.
3. Bir vana açıkken **Tümünü durdur** düğmesinin hepsini kapattığını görün, sonra *Sistemi devam ettir* deyin.
4. Merkezin elektriğini kesip verin: röleler kapalı başlamalı, ayarlar yerinde durmalı.
5. Suyu bağladıktan sonra ana musluğu kapatıp debimetreli bir vanayı açın. Yaklaşık 35 saniye içinde akış alarmı gelmeli ve vana kilitlenmeli.

**Debimetre katsayısı:** 10 litrelik kovayı doldurup ekrandaki litreyle karşılaştırın. Yeni katsayı = eski katsayı × ekrandaki litre ÷ gerçek litre.

## 4. Sensör ekleme

1. *Sensörler > Yeni cihaz ara* deyin. Arama 15 dakika sürer.
2. *Bulunan cihazları otomatik eşleştir* işaretliyse sensörün pilini takmanız yeter. İşaretli değilse bulunan cihaz listelenir, *Eşleştir* deyin.
3. Merkez cihazı MAC adresiyle kaydeder, 10.0.1.x aralığından bir IP adresi verir.
4. *Ayarla* düğmesinden ad, görev (sera içi, havalandırma girişi, havalandırma çıkışı, dış ortam), IP adresi, ölçüm aralığı ve yedek sensörü belirleyin. IP adresi 10.0.1.1 – 10.0.255.254 arasında olabilir.

Pil takılınca kartın LED'i 2,5 saniye hızlı yanıp söner. Ölçümü merkeze ulaştırınca iki kısa yanar. Yanıp sönerken BOOT düğmesi 5 saniye basılı tutulursa cihaz eşleşmesini unutur.

**WiFi şifresini değiştirdikten sonra yeni sensör:** Yeni sensör yalnızca fabrika şifresini bilir. *WiFi şifresini bilmeyen cihaz ekle* deyin; merkez 15 dakika fabrika ağına döner. Tableti `123456789` şifresiyle yeniden bağlayın, sensörün pilini takın, sonra *Aramayı bitir* deyin.

**Kapasitif prob kalibrasyonu:** Prob kuruyken bir ölçüm gelmesini bekleyip *Bu değer kuru*, suya batırıp yeni ölçümden sonra *Bu değer ıslak* deyin. Kalibrasyon sırasında ölçüm aralığını 1 dakika yapmak işi hızlandırır. RS485 probda kalibrasyon gerekmez.

## 5. Planı yerleştirme

*Canlı > Yerleşimi düzenle* deyin. *Bölgeleri düzenle* ile alanın metre ölçüsünü, sera ve bahçe bölgelerini girin. Sonra vanaları ve sensörleri parmağınızla gerçek yerlerine sürükleyip *Yerleşimi kaydet* deyin.

Bu konumlar yalnızca görüntü için değildir: "haritada en yakın" sensör ve alarmdaki konum bilgisi buradan gelir.

## 6. Vana, fan ve ısıtıcı programlama

*Vanalar* sayfasında çıkışın *Programla* düğmesine basın. Her çıkışın 4 programı vardır.

![Program penceresi](gorsel/program.png)

- **Gün, saat, tarih:** Bitiş saati başlangıçtan küçükse program ertesi güne sarkar. İkisi aynıysa 24 saat geçerlidir. Tarih boş bırakılırsa sınırsızdır.
- **Koşul yoksa** çıkış bu saatler arasında sürekli açık kalır.
- **Koşul varsa** çıkış saat aralığı içinde sensöre göre açılıp kapanır. Birden çok koşulda "hepsi" veya "biri yeterli" seçilir.
- Açılma ve kapanma sınırları arasında fark bırakın, yoksa röle sık sık açılıp kapanır.
- **En uzun kesintisiz çalışma** dolunca çıkış kapanır ve uyarı verilir. Yeni çalışma, bir sonraki program zamanında veya *Otomatiğe dön* deyince başlar.

| İstek | Ayar |
|---|---|
| Her sabah 06:00-06:30 sulama | 06:00 – 06:30, koşul yok |
| Toprak kuruyunca sabah sulama | 05:00 – 09:00, toprak nemi düşünce, açılma %35, kapanma %60 |
| Nemli havada fan | Fan, 24 saat, hava nemi yükselince, açılma %85, kapanma %70 |
| Gece ısıtma | Isıtıcı, 18:00 – 08:00, sıcaklık düşünce, açılma 8 °C, kapanma 12 °C |

**Elle kontrol:** Süre seçip *Aç* deyin, süre dolunca kapanır. *Kapat* derseniz o anki program bitene kadar kapalı kalır, sonraki programda kendiliğinden çalışır. **Tümünü durdur** vanaları, ısıtıcıları, fanları ve pompayı kapatır; siz *devam ettir* diyene kadar, elektrik kesilip gelse bile kapalı kalır. Siren bundan etkilenmez.

**Sensör veri vermezse** sırayla şunlar denenir: seçtiğiniz yedek, planda en yakın aynı tür sensör. Hiçbiri yoksa çıkış açılmaz ve uyarı verilir. Programda "yalnızca saate göre çalış" seçeneğini işaretlediyseniz saatine göre çalışır. Hava sıcaklığının yerine toprak sıcaklığı kendiliğinden kullanılmaz.

## 7. Alarmlar ve SMS

| Seviye | Alarmlar |
|---|---|
| Kritik | Vana açık ama akış yok, su kaçağı, debi çok yüksek, don, aşırı sıcaklık, röle kartı yanıt vermiyor, saat yok, ısıtıcı modülü kayıp veya komuta uymuyor |
| Uyarı | Pil azaldı, pil bitti, sensör veri göndermiyor, program için veri yok, azami süre doldu, ısıtıcı çalışıyor ama ısıtmıyor, saat modülü yok, GSM şebekesi yok, SMS gönderilemedi, sensör kimliği doğrulanamadı |
| Bilgi | Ev ağına bağlanılamıyor, WiFi şifresi değişti |

Kritik alarmda siren çalar, *Gördüm* deyince susar.

**Akış alarmı** için çıkış penceresinden vanaya debimetre girişini ve en az debiyi (L/dk) girin. Alarmda vana kilitlenir. Arızayı giderip *Arızayı giderdim, kilidi kaldır* deyin. Bir ana sayaç birden çok vanaya atanabilir, ama bu durumda aynı anda açık iki vanadan hangisinin tıkandığı ayırt edilemez.

**SMS:** *Ayarlar > SMS bildirimi* bölümüne en çok 5 numara yazın (`+905...`), hangi seviyelerin gönderileceğini seçin, *Deneme SMS'i gönder* ile sınayın. Aynı arıza 30 dakika içinde yinelenirse yeniden SMS gitmez.

## 8. Monitörden izleme

Monitöre bağlı bir bilgisayarı, TV kutusunu veya akıllı TV'yi sulama ağına bağlayıp **http://10.0.0.10/#izle** adresini açın. Şifre sorulmasın istiyorsanız *Ayarlar > Debimetre, alarm ve çalışma sınırları > Monitör görünümü şifresiz açılsın* seçeneğini işaretleyin. Bu görünümden hiçbir çıkış değiştirilemez.

![Monitör görünümü](gorsel/izle.png)

## 9. İnternet bağlantısı ve IP adresleri

*Ayarlar > İnternet bağlantısı > WiFi ağlarını tara* deyip ev ağınızı seçin, şifresini girin. İnternet yalnızca saatin otomatik düzeltilmesi ve isterseniz bağlı cihazlarla paylaşım için kullanılır; sulama internetsiz de çalışır. Ev ağındayken arayüze `http://bozkurt.local` adresinden de girebilirsiniz.

| | Adres |
|---|---|
| Merkez | 10.0.0.10 |
| Alt ağ maskesi | 255.255.0.0 |
| Ağ geçidi | 10.0.0.1 (internet paylaşımı açıkken 10.0.0.10) |
| Tablet ve telefonlar | 10.0.0.11 – 10.0.0.110, otomatik |
| Sensörler | 10.0.1.1 ve sonrası, merkezden değiştirilir |

**Modeminiz de 10.0.0.1 ise** *Sabit IP* seçin, 10.0.0.10 / 255.255.0.0 / 10.0.0.1 hazır gelir. İki ağ aynı adresleri kullanamayacağı için merkezin kendi ağı bu durumda **10.10.0.10** adresine kayar. Ev ağından 10.0.0.10 ile, sulama ağından 10.10.0.10 ile girersiniz. Sensörler yeni adresi kendileri bulur.

Merkezi modemden internete açmayın (port yönlendirme yapmayın). Arayüz şifresiz HTTP ile çalışır, yalnızca yerel ağ için tasarlandı. Uzaktan erişim gerekiyorsa modeminizin VPN özelliğini kullanın.

## 10. WiFi şifresini değiştirme

1. *Ayarlar > Sistem WiFi adı ve şifresi* bölümüne yeni şifreyi yazıp *Şifreyi değiştir* deyin.
2. Her sensör uyandığında yeni şifreyi alır ve aldığını bildirir. Kaç sensörün kaldığı ekranda yazar.
3. Hepsi alınca merkez kendi şifresini değiştirir. Tableti yeni şifreyle bağlayın.

Pili bitmiş bir sensör yüzünden bekliyorsa pilini değiştirin veya *Beklemeden değiştir* deyin. Şifreyi kaçıran sensör için sonradan *eski şifreyi 15 dk aç* düğmesini kullanın; sensör bağlanıp yeni şifreyi alır.

## 11. Pil değiştirme

Yalnızca pili değiştirin. Sensör MAC adresi, IP adresi ve anahtarı kartın kalıcı belleğinde kaldığı için eşleştirme gerekmez. İlk ölçümle birlikte alarm kalkar ve çıkışlar yeniden kendi sensörünü kullanır.

## 12. Sorun giderme

| Sorun | Çözüm |
|---|---|
| Yönetici veya WiFi şifresi unutuldu | Merkez çalışırken BOOT düğmesini 10 saniye basılı tutun. Yönetici şifresi 12345678'e, WiFi adı ve şifresi fabrika ayarına döner; programlar ve sensörler kalır. |
| 10.0.0.10 açılmıyor | Tabletin mobil verisini kapatın, adresi `http://` ile yazın. Merkez kaydırıldıysa 10.10.0.10 adresini deneyin. |
| Sensör bulunmuyor | Pili çıkarıp takın, merkeze yaklaştırın. WiFi şifresi değiştiyse *WiFi şifresini bilmeyen cihaz ekle* yolunu kullanın. |
| "Yeniden eşleştirin" yazıyor | *Yeni cihaz ara* deyip pili çıkarıp takın. Isıtıcı modülünde ayrıca açılışta BOOT'u 5 saniye basılı tutun. |
| Toprak nemi hep %0 veya %100 | Kapasitif probu kalibre edin. |
| SMS gitmiyor | SIM PIN sorgusu kapalı mı, *Ayarlar* üstünde GSM "şebekede" yazıyor mu, bakın. |
| Yazılım güncelleme | Yeni sürümün `merkez-guncelleme.bin` dosyasını *Ayarlar > Yazılım güncelle* ile yükleyin. Önce *Yedek indir* deyin. |
