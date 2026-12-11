# Pico W BLE HID

Raspberry Pi Pico W'yi **BLE HID klavyeye** dönüştüren, kullanıcı kontrollü bir projedir. Pico W, hedef bilgisayara yalnızca Bluetooth Low Energy üzerinden klavye girdisi gönderir.

**USB HID yoktur.** USB bağlantısı yalnızca bilgisayardan Pico W'ye komut gönderen USB Serial (CDC) kanalıdır. Bilgisayardaki `picousb.py` aracı bu seri bağlantıyı yönetir.

## Hedef mimari

İki kontrol yolu aynı BLE HID klavye çıkışını kullanır:

1. **USB:** Bilgisayar → USB Serial (CDC) → `picousb.py` → Pico W → BLE HID → hedef bilgisayar.
2. **Wi-Fi:** Telefon/bilgisayar → Pico W Wi-Fi erişim noktası → yerel web paneli → Pico W → BLE HID → hedef bilgisayar.

USB üzerinden klavye emülasyonu yapılmaz. USB aracı ve Wi-Fi paneli aynı kontrollü BLE HID komut kuyruğunu kullanır.

## Çalışma ilkeleri

- BLE cihazı `PicoW BLE Keyboard` adıyla görünür.
- İlk Bluetooth eşleştirmesini kullanıcı hedef bilgisayarda onaylar.
- Tuşlar yalnızca USB Serial veya web panelinden açıkça gönderilen komutlarla tetiklenir.
- Bağlantı, eşleştirme veya yeniden bağlanma kendi başına tuş göndermez.
- Gizli otomasyon, otomatik makro veya hedefte komut çalıştırma özelliği bulunmaz.
- BLE bağlantısı şifreli değilse veya HID rapor kanalı hazır değilse tuş gönderilmez.

## Mevcut durum

### Çalışıyor ve donanımda doğrulandı

- BLE HID eşleştirmesi ve şifreli bağlantı.
- USB CDC seri bağlantısı ve `picousb.py` ile komut gönderimi.
- `STATUS`, `KEY` ve `TEXT` komutları.
- USB üzerinden gönderilen metnin hedef bilgisayarda yazılması.
- Kullanıcı açıkça komut vermedikçe otomatik tuş gönderilmemesi.

### Henüz çalışmıyor veya doğrulanmadı

- Önceki firmware sürümünde telefon Pico W'nin `PicoW-BLE-HID` ağına bağlanabiliyor ancak web paneli açılmıyordu. Geliştirme dalında DHCP/HTTP düzeltmeleri yapıldı; yeni firmware henüz donanımda doğrulanmadı.
- DHCP adres dağıtımı ve HTTP sunucusunun istemciden erişilebilirliği henüz doğrulanmadı.
- Wi-Fi ve BLE'nin aynı anda kararlı çalışması gerçek donanımda test edilmedi.
- Türkçe Q klavye düzenindeki `ç, ğ, ı, İ, ö, ş, ü` karakterleri ve temel ASCII metin desteklenir. Hedef bilgisayarın klavye düzeni Türkçe Q olmalıdır; diğer uluslararası düzenler desteklenmez.

Geliştirme dalında kaynak testleri ve firmware derlemesi başarılıdır. CI başarısı, Wi-Fi panelinin veya Wi-Fi/BLE eşzamanlılığının donanımda çalıştığını kanıtlamaz. Kalan işler [takip belgesinde](docs/REMAINING_WORK.md) ve [GitHub Issues](https://github.com/Praxis1071/pico-w-ble-hid/issues) bölümünde izlenir.

## Gerekenler

- Raspberry Pi Pico W
- Veri aktarımını destekleyen USB kablosu
- Linux bilgisayar, Python 3
- Firmware derlemesi için Pico SDK araçları ve ARM toolchain

## 1. Pico W'yi BOOTSEL moduna al

1. Pico W'nin USB kablosunu bilgisayardan çıkar.
2. Pico W üzerindeki **BOOTSEL** düğmesine basılı tut.
3. Düğmeyi bırakmadan USB kablosunu bilgisayara tak.
4. Bilgisayarda `RPI-RP2` adlı taşınabilir sürücü göründüğünde BOOTSEL düğmesini bırak.

Sürücü görünmüyorsa veri aktarabilen başka bir USB kablosu dene.

## 2. Depoyu indir ve firmware'i yükle

```bash
git clone https://github.com/Praxis1071/pico-w-ble-hid.git
cd pico-w-ble-hid
git switch fix/wifi-web-panel-and-hardware-validation
bash install.sh
```

Script çalışırken Pico W BOOTSEL modunda ve bilgisayara bağlı olmalı. Gerekli derleme paketlerinin kurulması sorulursa onay ver. Script Pico SDK v2.3.1'i indirir, firmware'i derler ve UF2 dosyasını cihaza kopyalar.

## 3. USB aracını kullan: picousb.py

CachyOS/Arch Linux üzerinde bağımlılığı paket yöneticisiyle kur:

```bash
sudo pacman -S python-pyserial
```

Diğer dağıtımlarda `pyserial` paketini sistem paket yöneticinle kur. Firmware kurulum scripti CachyOS/Arch ve Debian/Ubuntu üzerinde bu bağımlılığı otomatik kontrol eder ve eksikse kurar.

**İnteraktif terminal:**

```bash
python picousb.py
```

**Tek komut:**

```bash
python picousb.py "Hello from Pico W"
python picousb.py STATUS
python picousb.py KEY ENTER
```

Araç Pico W'nin USB seri portunu otomatik bulur. Birden fazla seri cihaz varsa seçim yaptırır. Portu elle belirtebilirsin:

```bash
python picousb.py --port /dev/ttyACM0
python picousb.py --port /dev/ttyACM0 "Hello"
```

İnteraktif modda metni doğrudan yazıp Enter'a basabilirsin; `TEXT` yazmak zorunlu değildir. Komutlar:

```text
Merhaba Pico W
TEXT "Hello from Pico W"
KEY ENTER
KEY CTRL+L
STATUS
HELP
QUIT
```

Tırnaklar metin sınırlarını belirtmek için isteğe bağlıdır. `TEXT` 1–90 karakter kabul eder; temel ASCII ve Türkçe Q üzerindeki `ç, ğ, ı, İ, ö, ş, ü` karakterleri desteklenir. Hedef bilgisayarın klavye düzenini **Türkçe Q** olarak ayarla. Araç desteklenmeyen karakterleri açıkça bildirir. Araç USB CDC kullanır; USB HID oluşturmaz ve bağlantı kurulduğunda otomatik tuş göndermez.

Linux seri port izni reddedilirse CachyOS/Arch üzerinde komutları **bu sırayla** çalıştır:

```bash
sudo usermod -aG uucp "$USER"
newgrp uucp
python3 picousb.py
```

Önemli: Önce `usermod`, hemen ardından `newgrp uucp` çalıştırılmalı. `newgrp uucp` yeni bir kabuk açarak grup üyeliğini o terminalde etkinleştirir; aracı bu yeni kabuğun içinden başlat. Alternatif olarak masaüstü oturumundan tamamen çıkış yapıp tekrar giriş yapabilirsin. Aracı `sudo` ile çalıştırma.

İzinleri kontrol etmek için:

```bash
stat -c '%A %U:%G %n' /dev/ttyACM0
id -nG
```

Beklenen cihaz sahibi/grubu `root:uucp`, kullanıcı grupları arasında da `uucp` olmalıdır. `picousb.py` aracını `sudo` ile çalıştırmak yerine kullanıcı/grup izinlerini düzelt.

## 4. BLE eşleştirmesi

1. Pico W yeniden başladıktan sonra hedef bilgisayarının Bluetooth ayarlarını aç.
2. Cihaz listesinden **PicoW BLE Keyboard** öğesini bul.
3. Eşleştirme isteğini bilgisayarından onayla.

Tuş göndermek için USB Serial komutu veya web panelinde açık kullanıcı eylemi gerekir.

## Wi-Fi web paneli

Firmware başladıktan sonra telefonunu veya bilgisayarını şu ağa bağla:

- **SSID:** `PicoW-BLE-HID`
- **Wi-Fi WPA2 parolası:** `pico-w-setup`
- **Panel adresi:** `http://192.168.4.1/`
- **Panel parolası:** Yok; Wi-Fi WPA2 parolası tek erişim korumasıdır.

**Güvenlik:** Panelde ikinci bir parola yoktur. WPA2 korumalı Wi-Fi ağına bağlanabilen herkes web panelinden açıkça komut gönderebilir. Ağ parolasını yalnızca güvendiğin kişilerle paylaş.

## Sorun giderme

- **`RPI-RP2` görünmüyor:** BOOTSEL adımlarını tekrarla ve veri kablosu kullan.
- **Derleme başarısız:** Terminaldeki hata çıktısını destek isterken paylaş.
- **Bluetooth listesinde görünmüyor:** Pico W'nin yükleme sonrası yeniden başladığını kontrol et.
- **`picousb.py` pyserial bulamıyor:** CachyOS/Arch'ta `sudo pacman -S python-pyserial` çalıştır.
- **Seri port açılamıyor:** CachyOS/Arch için kullanıcıyı `uucp` grubuna ekle ve yeni kabukta aracı çalıştır.
- **Wi-Fi paneli açılmıyor:** İstemcinin aldığı IP adresini ve ağ geçidini not et; test ayrıntıları için [donanım testleri](docs/TESTING.md) belgesine bak.

## Güvenli kullanım

Yalnızca kendi cihazlarında veya açıkça yetkilendirildiğin sistemlerde kullan. Kullanıcı açıkça komut vermedikçe tuş gönderilmemelidir. Web kontrol paneli yalnızca Pico W'nin WPA2 korumalı yerel erişim noktasından erişilebilir olmalıdır. Panel ayrıca parola istemez; ağa erişimi olan herkes komut gönderebilir.

## Depo yapısı

- `firmware/` — Pico W BLE HID firmware kaynakları.
- `install.sh` — bağımlılık kontrolü, firmware derleme ve yükleme scripti.
- `picousb.py` — bilgisayarda çalışan USB CDC terminali ve tek komut aracı.
- `tests/` — kaynak sözleşme testleri.
- `.github/workflows/` — otomatik derleme kontrolü.
- `docs/` — mimari, donanım testleri ve kalan işler.

Lisans: GPL-3.0.
