# Pico W BLE HID

Raspberry Pi Pico W'yi **BLE HID klavyeye** dönüştüren, kullanıcı kontrollü bir projedir. Pico W, hedef bilgisayara yalnızca Bluetooth Low Energy üzerinden klavye girdisi gönderir.

**USB HID yoktur.** USB bağlantısı yalnızca bilgisayardan Pico W'ye komut gönderen USB Serial (CDC) kanalıdır. Bilgisayar tarafındaki `picoctl` aracı bu bağlantıyı kendisi açar; ayrıca picocom kullanman gerekmez.

## Hedef mimari

İki ayrı kontrol yolu aynı BLE HID klavye çıkışını kullanır:

1. **USB:** Bilgisayar → USB Serial (CDC) → Pico W → BLE HID → eşleştirilmiş bilgisayar.
2. **Wi-Fi:** Telefon/bilgisayar → Pico W Wi-Fi erişim noktası → yerel web paneli → BLE HID → eşleştirilmiş bilgisayar.

BLE klavye tek çıkıştır. USB üzerinden klavye emülasyonu yapılmaz. USB terminal aracı ve Wi-Fi paneli aynı kontrollü BLE HID kuyruğunu kullanır.

## Çalışma ilkeleri

- BLE cihazı `PicoW BLE Keyboard` adıyla görünür.
- İlk Bluetooth eşleştirmesini kullanıcı hedef bilgisayarda onaylar.
- Tuşlar yalnızca USB Serial veya web panelinden açıkça gönderilen komutlarla tetiklenir.
- Bağlantı kurulması, eşleştirme veya yeniden bağlanma kendi başına tuş göndermez.
- Gizli otomasyon, otomatik makro veya hedefte komut çalıştırma özelliği bulunmaz.
- BLE bağlantısı şifreli değilse veya HID rapor kanalı hazır değilse tuş gönderilmemelidir.

> **Geliştirme durumu:** USB Serial komutları, `picoctl` terminal aracı ve hafif Wi-Fi web paneli firmware'e eklendi. BLE + Wi-Fi birlikte çalışma gerçek Pico W üzerinde ayrıca doğrulanmalıdır.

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

## 3. USB terminal aracını kur

Depo klasöründe:

```bash
bash scripts/install-host-tool.sh
bash picoctl
```

Araç Pico W'nin USB seri portunu otomatik bulur. Birden fazla seri cihaz varsa seçim yaptırır. İstersen portu açıkça belirtebilirsin:

```bash
bash picoctl --port /dev/ttyACM0
```

Terminal komutları:

```text
STATUS
TEXT Hello from Pico W
KEY ENTER
KEY CTRL+L
HELP
QUIT
```

Araç Python sanal ortamını `.venv/` içinde tutar; sistem Python paketlerini değiştirmez. `picoctl` yalnızca USB CDC bağlantısını yönetir, USB HID oluşturmaz.

## 4. BLE eşleştirmesi

1. Pico W yeniden başladıktan sonra bilgisayarının Bluetooth ayarlarını aç.
2. Cihaz listesinden **PicoW BLE Keyboard** öğesini bul.
3. Eşleştirme isteğini bilgisayarından onayla.

**Tuş gönderimi için USB Serial komutu gerekir.** Bağlantı veya eşleştirme kendi başına tuş göndermez. Seri kullanım: [USB Serial komutları](docs/TESTING.md#usb-serial-komutları).

## Wi-Fi web paneli

Firmware başladıktan sonra telefonunu veya bilgisayarını şu ağa bağla:

- **SSID:** `PicoW-BLE-HID`
- **Wi-Fi WPA2 parolası:** `pico-w-setup`
- **Panel adresi:** `http://192.168.4.1/`
- **Panel parolası:** `1453`

Wi-Fi parolası ile panel parolası farklıdır. Panel parolası her API isteğinde doğrulanır; tarayıcıda kalıcı olarak saklanmaz. Web paneli yalnızca küçük gömülü HTML/CSS/JavaScript kullanır, harici kütüphane veya internet bağlantısı gerektirmez. Metin ve temel tuşlar açık kullanıcı eylemiyle gönderilir.

Bu değerler herkese açık kaynakta yer aldığı için üretim güvenliği sağlamaz. Kendi kullanımında `firmware/web_server.c` içindeki `AP_PASSWORD` ve `WEB_PASSWORD` sabitlerini değiştir.

## Sorun giderme

- **`RPI-RP2` görünmüyor:** BOOTSEL adımlarını tekrarla ve veri kablosu kullan.
- **Script cihazı bulamıyor:** Pico W'nin BOOTSEL modunda olduğunu kontrol et.
- **Derleme başarısız:** Terminaldeki hata çıktısını destek isterken paylaş.
- **Bluetooth listesinde görünmüyor:** Pico W'nin yükleme sonrası yeniden başladığını kontrol et.
- **`picoctl` seri portu açamıyor:** Başka bir seri terminalin portu kullanmadığından emin ol; gerekirse kullanıcı hesabını `uucp` grubuna ekleyip oturumu yeniden aç.

## Test durumu

Mevcut donanım testleri ve geliştirme hedefleri: [Donanım testleri](docs/TESTING.md) ve [mimari/yol haritası](docs/ARCHITECTURE.md). Wi-Fi ve BLE eşzamanlı çalışma, USB CDC komutları ve gerçek donanım doğrulaması tamamlanmadan bu özellikler hazır kabul edilmez.

## Güvenli kullanım

Yalnızca kendi cihazlarında veya açıkça yetkilendirildiğin sistemlerde kullan. Kullanıcı açıkça komut vermedikçe tuş gönderilmemelidir. Web kontrol paneli yalnızca Pico W'nin kendi yerel erişim noktasından erişilebilir olmalı ve kimlik doğrulaması gerektirmelidir.

Web paneli için istenen başlangıç parolası `1453`'tür. Depo herkese açık olduğundan kaynak kodda yer alan bu parola gizli değildir ve güçlü güvenlik sağlamaz. Üretim kullanımı için değiştirilebilir, daha güçlü bir parola ve ayrı WPA2 erişim noktası parolası gereklidir.

## Depo yapısı

- `firmware/` — Pico W BLE HID firmware kaynakları.
- `scripts/install.sh` — firmware derleme ve yükleme scripti.
- `scripts/install-host-tool.sh` ve `picoctl` — USB terminal aracı kurulumu ve başlatıcısı.
- `tools/picoctl.py` — bilgisayarda çalışan USB CDC terminali.
- `tests/` — kaynak kontrolleri.
- `.github/workflows/` — otomatik derleme kontrolü.
- `docs/TESTING.md` — donanım test adımları.
- `docs/ARCHITECTURE.md` — hedef mimari ve geliştirme yol haritası.

Lisans: GPL-3.0.
