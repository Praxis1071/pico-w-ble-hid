# Pico W BLE HID

Raspberry Pi Pico W'yi **BLE HID klavyeye** dönüştüren, yalnızca kullanıcının açık komutlarıyla çalışan bir projedir. Pico W, hedef bilgisayara Bluetooth Low Energy üzerinden klavye girdisi gönderir.

**USB HID yoktur.** USB bağlantısı yalnızca bilgisayardan Pico W'ye komut gönderen USB Serial (CDC) kanalıdır. Bilgisayardaki picousb.py aracı bu seri bağlantıyı yönetir.

## Mimari

~~~text
Bilgisayar ── USB Serial (CDC) ── picousb.py ── Pico W ── BLE HID ── Hedef bilgisayar
~~~

Pico W'nin CYW43 donanım sürücüsü Bluetooth taşıması için gereklidir. Wi-Fi erişim noktası, DHCP sunucusu, lwIP ağ yığını, HTTP sunucusu ve web paneli projede bulunmaz.

## Çalışma ilkeleri

- BLE cihazı PicoW BLE Keyboard adıyla görünür.
- İlk Bluetooth eşleştirmesini kullanıcı hedef bilgisayarda onaylar.
- Tuşlar yalnızca USB Serial üzerinden açıkça gönderilen komutlarla tetiklenir.
- Bağlantı, eşleştirme veya yeniden bağlanma kendi başına tuş göndermez.
- Gizli otomasyon, otomatik makro veya hedefte komut çalıştırma özelliği bulunmaz.
- BLE bağlantısı şifreli değilse veya HID rapor kanalı hazır değilse tuş gönderilmez.
- USB yalnızca CDC seri arayüzüdür; USB HID klavye arayüzü oluşturulmaz.

## Donanımda doğrulanan temel özellikler

- BLE HID eşleştirmesi ve şifreli bağlantı.
- USB CDC seri bağlantısı ve picousb.py ile komut gönderimi.
- STATUS, KEY ve TEXT komutları.
- USB üzerinden gönderilen metnin hedef bilgisayarda yazılması.
- Türkçe Q klavye düzeni için temel ASCII ve Türkçe karakter eşlemeleri.

## Gerekenler

- Raspberry Pi Pico W
- Veri aktarımını destekleyen USB kablosu
- Linux bilgisayar, Python 3
- Firmware derlemesi için Pico SDK araçları ve ARM toolchain

## 1. Pico W'yi BOOTSEL moduna al

1. Pico W'nin USB kablosunu bilgisayardan çıkar.
2. Pico W üzerindeki **BOOTSEL** düğmesine basılı tut.
3. Düğmeyi bırakmadan USB kablosunu bilgisayara tak.
4. Bilgisayarda RPI-RP2 adlı taşınabilir sürücü göründüğünde BOOTSEL düğmesini bırak.

## 2. Depoyu indir ve firmware'i yükle

~~~bash
git clone https://github.com/Praxis1071/pico-w-ble-hid.git
cd pico-w-ble-hid
git switch fix/wifi-web-panel-and-hardware-validation
bash install.sh
~~~

Script Pico SDK v2.3.1'i indirir, firmware'i derler ve UF2 dosyasını BOOTSEL sürücüsüne kopyalar. Pico W BOOTSEL modunda ve bilgisayara bağlı olmalıdır.

## 3. USB aracını kullan: picousb.py

CachyOS/Arch Linux üzerinde bağımlılığı kur:

~~~bash
sudo pacman -S python-pyserial
~~~

İnteraktif terminal:

~~~bash
python3 picousb.py
~~~

Tek komut:

~~~bash
python3 picousb.py "Hello from Pico W"
python3 picousb.py STATUS
python3 picousb.py KEY ENTER
~~~

Portu elle belirtebilirsin:

~~~bash
python3 picousb.py --port /dev/ttyACM0
python3 picousb.py --port /dev/ttyACM0 "Hello"
~~~

İnteraktif modda metni doğrudan yazıp Enter'a basabilirsin. Komutlar:

~~~text
Merhaba Pico W
TEXT "Hello from Pico W"
KEY ENTER
KEY CTRL+L
STATUS
HELP
QUIT
~~~

TEXT 1–90 karakter kabul eder; temel ASCII ve Türkçe Q üzerindeki ç, ğ, ı, İ, ö, ş, ü karakterleri desteklenir. Hedef bilgisayarın klavye düzenini **Türkçe Q** olarak ayarla. Desteklenmeyen karakterler reddedilir.

Linux seri port izni reddedilirse CachyOS/Arch üzerinde komutları sırayla çalıştır:

~~~bash
sudo usermod -aG uucp "$USER"
newgrp uucp
python3 picousb.py
~~~

newgrp uucp yeni bir kabuk açar; aracı bu yeni kabukta başlat. Alternatif olarak masaüstü oturumundan çıkış yapıp tekrar giriş yapabilirsin. Aracı sudo ile çalıştırma.

İzinleri kontrol etmek için:

~~~bash
stat -c '%A %U:%G %n' /dev/ttyACM0
id -nG
~~~

## 4. BLE eşleştirmesi

1. Pico W yeniden başladıktan sonra hedef bilgisayarının Bluetooth ayarlarını aç.
2. Cihaz listesinden **PicoW BLE Keyboard** öğesini bul.
3. Eşleştirme isteğini bilgisayarından onayla.
4. picousb.py aracından STATUS komutuyla BLE durumunu kontrol et.

## Sorun giderme

- **RPI-RP2 görünmüyor:** BOOTSEL adımlarını tekrarla ve veri kablosu kullan.
- **Derleme başarısız:** Terminaldeki hata çıktısını destek isterken paylaş.
- **Bluetooth listesinde görünmüyor:** Pico W'nin yükleme sonrası yeniden başladığını kontrol et.
- **picousb.py pyserial bulamıyor:** CachyOS/Arch'ta sudo pacman -S python-pyserial çalıştır.
- **Seri port açılamıyor:** Kullanıcıyı uucp grubuna ekle ve yeni kabukta aracı çalıştır.

## Güvenli kullanım

Yalnızca kendi cihazlarında veya açıkça yetkilendirildiğin sistemlerde kullan. Kullanıcı açıkça komut vermedikçe tuş gönderilmemelidir.

## Depo yapısı

- firmware/ — Pico W BLE HID firmware kaynakları.
- install.sh — bağımlılık kontrolü, firmware derleme ve yükleme scripti.
- picousb.py — USB CDC terminali ve tek komut aracı.
- tests/ — kaynak sözleşme ve Python birim testleri.
- .github/workflows/ — otomatik derleme kontrolü.
- docs/ — mimari ve donanım test belgeleri.

Lisans: MIT license
