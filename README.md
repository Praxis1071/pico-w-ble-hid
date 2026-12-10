# Pico W BLE HID

Raspberry Pi Pico W'yi **BLE HID klavyeye** dönüştüren, kullanıcı kontrollü bir projedir. Pico W, hedef bilgisayara yalnızca Bluetooth Low Energy üzerinden klavye girdisi gönderir.

**USB HID yoktur.** USB bağlantısı yalnızca bilgisayardan Pico W'ye komut göndermek için USB Serial (CDC) kanalı olarak kullanılacaktır.

## Hedef mimari

İki ayrı kontrol yolu aynı BLE HID klavye çıkışını kullanır:

1. **USB:** Bilgisayar → USB Serial (CDC) → Pico W → BLE HID → eşleştirilmiş bilgisayar.
2. **Wi-Fi:** Telefon/bilgisayar → Pico W Wi-Fi erişim noktası → yerel web paneli → BLE HID → eşleştirilmiş bilgisayar.

BLE klavye tek çıkıştır. USB üzerinden klavye emülasyonu yapılmaz. Wi-Fi paneli ve USB seri komutları aynı kontrollü tuş gönderim altyapısını kullanacaktır.

## Çalışma ilkeleri

- BLE cihazı `PicoW BLE Keyboard` adıyla görünür.
- İlk Bluetooth eşleştirmesini kullanıcı hedef bilgisayarda onaylar.
- Tuşlar yalnızca USB Serial veya web panelinden açıkça gönderilen komutlarla tetiklenir.
- Bağlantı kurulması, eşleştirme veya yeniden bağlanma kendi başına tuş göndermez.
- Gizli otomasyon, otomatik makro veya hedefte komut çalıştırma özelliği bulunmaz.
- BLE bağlantısı şifreli değilse veya HID rapor kanalı hazır değilse tuş gönderilmemelidir.

> **Geliştirme durumu:** Mevcut firmware'de otomatik `example.com` demo tuş dizisi devre dışı bırakıldı. USB Serial komut protokolü ve Wi-Fi web paneli sonraki geliştirme adımlarıdır; henüz kullanılabilir özellik olarak sunulmaz. Ayrıntı: [Mimari ve yol haritası](docs/ARCHITECTURE.md).

## Gerekenler

- Raspberry Pi Pico W
- Veri aktarımını destekleyen USB kablosu
- CachyOS / Arch Linux ve internet bağlantısı

Kurulum scripti Pico SDK v2.3.1'i indirir, firmware'i derler ve UF2 dosyasını cihaza yükler.

## 1. Pico W'yi BOOTSEL moduna al

1. Pico W'nin USB kablosunu bilgisayardan çıkar.
2. Pico W üzerindeki **BOOTSEL** düğmesine basılı tut.
3. Düğmeyi bırakmadan USB kablosunu bilgisayara tak.
4. Bilgisayarda `RPI-RP2` adlı taşınabilir sürücü göründüğünde BOOTSEL düğmesini bırak.

Sürücü görünmüyorsa veri aktarabilen başka bir USB kablosu dene.

## 2. Depoyu indir ve kur

Terminalde sırayla çalıştır:

```bash
git clone https://github.com/Praxis1071/pico-w-ble-hid.git
cd pico-w-ble-hid
bash scripts/install.sh
```

Script çalışırken Pico W BOOTSEL modunda ve bilgisayara bağlı olmalı. Gerekli paketlerin kurulması sorulursa onay ver.

Script Pico SDK v2.3.1'i indirir, firmware'i derler ve oluşan UF2 dosyasını `RPI-RP2` sürücüsüne kopyalar.

## 3. BLE eşleştirmesi

1. Pico W yeniden başladıktan sonra bilgisayarının Bluetooth ayarlarını aç.
2. Cihaz listesinden **PicoW BLE Keyboard** öğesini bul.
3. Eşleştirme isteğini bilgisayarından onayla.

**Şu anki firmware otomatik tuş göndermez.** USB Serial ve web paneli geliştirmeleri tamamlanana kadar eşleştirme yalnızca BLE bağlantısını doğrular.

## Sorun giderme

- **`RPI-RP2` görünmüyor:** BOOTSEL adımlarını tekrarla ve veri kablosu kullan.
- **Script cihazı bulamıyor:** Pico W'nin BOOTSEL modunda olduğunu kontrol et.
- **Derleme başarısız:** Terminaldeki hata çıktısını destek isterken paylaş.
- **Bluetooth listesinde görünmüyor:** Pico W'nin yükleme sonrası yeniden başladığını kontrol et.

## Test durumu

Mevcut donanım testleri ve geliştirme hedefleri: [Donanım testleri](docs/TESTING.md) ve [mimari/yol haritası](docs/ARCHITECTURE.md). Wi-Fi ve BLE eşzamanlı çalışma, USB CDC komutları ve gerçek donanım doğrulaması tamamlanmadan bu özellikler hazır kabul edilmez.

## Güvenli kullanım

Yalnızca kendi cihazlarında veya açıkça yetkilendirildiğin sistemlerde kullan. Kullanıcı açıkça komut vermedikçe tuş gönderilmemelidir. Web kontrol paneli yalnızca Pico W'nin kendi yerel erişim noktasından erişilebilir olmalı ve kimlik doğrulaması gerektirmelidir.

Web paneli için istenen başlangıç parolası `1453`'tür. Depo herkese açık olduğundan kaynak kodda yer alan bu parola gizli değildir ve güçlü güvenlik sağlamaz. Üretim kullanımı için değiştirilebilir, daha güçlü bir parola ve ayrı WPA2 erişim noktası parolası gereklidir.

## Depo yapısı

- `firmware/` — Pico W BLE HID firmware kaynakları.
- `scripts/install.sh` — derleme ve yükleme scripti.
- `tests/` — kaynak kontrolleri.
- `.github/workflows/` — otomatik derleme kontrolü.
- `docs/TESTING.md` — donanım test adımları.
- `docs/ARCHITECTURE.md` — hedef mimari ve geliştirme yol haritası.

Lisans: GPL-3.0.
