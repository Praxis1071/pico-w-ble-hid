# Donanım testleri

Testleri yalnızca kendi Pico W cihazında ve yetkili olduğun hedef bilgisayarda uygula.

## 1. Firmware'i yükle ve BLE'yi eşleştir

1. Pico W'yi BOOTSEL modunda bağla.
2. Güncel Wi-Fi düzeltmelerini test etmek için geliştirme dalına geç: `git switch fix/wifi-web-panel-and-hardware-validation`.
3. Depo kökündeki firmware kurulum scriptini çalıştır: `bash install.sh`.
4. Bluetooth ayarlarından `PicoW BLE Keyboard` cihazını bul.
5. Eşleştirme isteğini hedef bilgisayardan onayla.
6. BLE bağlantısı kurulduğunda kendiliğinden tuş yazılmadığını doğrula.

## 2. USB aracı: picousb.py

`install.sh` çalıştırıldığında `pyserial` bağımlılığı da kontrol edilir. CachyOS/Arch'ta `python-pyserial`, Debian/Ubuntu'da `python3-serial` paketi kullanılır.

Pico W'yi USB veri kablosuyla bağla.

İnteraktif terminal:

```bash
python picousb.py
```

Tek komut:

```bash
python picousb.py "Hello from Pico W"
python picousb.py STATUS
python picousb.py KEY ENTER
```

Birden fazla seri cihaz varsa listeden Pico W'yi seç. Portu elle belirtebilirsin:

```bash
python picousb.py --port /dev/ttyACM0
python picousb.py --port /dev/ttyACM0 "Hello"
```

İnteraktif mod komutları:

```text
STATUS
TEXT Hello from Pico W
KEY ENTER
KEY CTRL+L
KEY TAB
KEY ESC
KEY BACKSPACE
KEY SPACE
KEY UP
KEY DOWN
KEY LEFT
KEY RIGHT
HELP
QUIT
```

- `STATUS`: BLE HID bağlantısının komut almaya hazır olup olmadığını gösterir.
- `TEXT`: Temel ASCII ve Türkçe Q üzerindeki `ç, ğ, ı, İ, ö, ş, ü` karakterlerini BLE klavye girdisi olarak gönderir. Hedef bilgisayarın klavye düzeni Türkçe Q olmalıdır.
- `KEY`: izin verilen temel tuşlardan birini gönderir.
- Türkçe Q dışındaki uluslararası klavye düzenleri desteklenmez; hedef bilgisayarda Türkçe Q seçili olmalıdır.
- Komutlar yalnızca BLE bağlantısı şifreliyse ve hedef HID bildirimlerine abone olmuşsa kuyruğa alınır.
- Metin komutları ve kuyruk boyutu sınırlıdır; geçersiz karakterler reddedilir.
- USB aracı yalnızca CDC seri bağlantısı kullanır; USB HID klavye arayüzü oluşturmaz.

İnteraktif terminalden çıkmak için `QUIT` yaz veya `Ctrl+C` kullan.

## 3. CachyOS/Arch: USB seri port izin hatası

`[Errno 13] Permission denied: '/dev/ttyACM0'` hatası, kullanıcı hesabının Pico W'nin seri portunu açma izni olmadığında görülür.

1. Kullanıcını `uucp` grubuna ekle:

   ```bash
   sudo usermod -aG uucp $USER
   ```

2. Değişikliğin etkinleşmesi için masaüstü oturumundan tamamen çıkıp tekrar giriş yap. Oturumu kapatmadan geçici olarak denemek istersen:

   ```bash
   newgrp uucp
   python picousb.py
   ```

   `newgrp uucp` yeni bir kabuk açar; `python picousb.py` komutunu bu yeni kabuğun içinde çalıştır.

3. Gerekirse izinleri doğrula:

   ```bash
   stat -c '%A %U:%G %n' /dev/ttyACM0
   id -nG
   ```

   Seri cihazın sahibi/grubu `root:uucp` olmalı ve `id -nG` çıktısında `uucp` bulunmalı.

Bu ayarları yaptıktan sonra araç normal kullanıcı olarak çalışmalıdır. `sudo python picousb.py` kullanmak gerekli değildir ve önerilmez.

## 4. Beklenen güvenlik davranışı

- Eşleştirme, bağlanma veya yeniden bağlanma otomatik tuş göndermez.
- BLE şifrelemesi yoksa komut reddedilir.
- HID bildirimleri etkin değilse komut reddedilir.
- Geçersiz komutlar ve desteklenmeyen Unicode karakterleri reddedilir.
- Kuyruk doluysa yeni komut reddedilir.
- USB bağlantısı yalnızca CDC seri arayüzüdür; USB HID klavye arayüzü oluşturulmaz.

## 5. BLE günlükleri

CachyOS üzerinde:

```bash
sudo btmon
journalctl -u bluetooth -f
```

Bluetooth bağlantısını kontrol etmek için:

```bash
bluetoothctl
```

```text
power on
agent on
default-agent
scan on
pair MAC_ADRESI
trust MAC_ADRESI
connect MAC_ADRESI
info MAC_ADRESI
```

## 5.1. USB izin değişikliğini hemen etkinleştirme

`sudo usermod -aG uucp $USER` mevcut terminal oturumunun grup listesini değiştirmez. Bu nedenle komutu çalıştırır çalıştırmaz `python picousb.py` denemek hâlâ `Permission denied` verebilir.

Aynı terminalde geçici olarak etkinleştirmek için:

```bash
newgrp uucp
python picousb.py
```

İkinci komutu `newgrp` tarafından açılan yeni kabukta çalıştır. Kalıcı oturum geçişi için masaüstünden çıkış yapıp yeniden giriş yap.

## 6. Wi-Fi paneli testleri

1. Telefonda/ikinci bilgisayarda `PicoW-BLE-HID` ağına bağlan; WPA2 parolası `pico-w-setup`.
2. İstemcinin DHCP ile `192.168.4.16`–`192.168.4.23` aralığında adres aldığını ve ağ geçidinin `192.168.4.1` olduğunu kontrol et.
3. Tarayıcıda `http://192.168.4.1/` adresini aç. Bu yerel panel için internet bağlantısı gerekmez; cihazın Wi-Fi ağına bağlı kal.
4. Panel doğrudan açılır; ikinci parola istenmez. WPA2 Wi-Fi parolası tek erişim korumasıdır.
5. BLE klavye hedef bilgisayara bağlı ve hazır değilken metin/tuş komutlarının reddedildiğini doğrula.
6. BLE hazır olduğunda kısa bir metni ve birkaç temel tuşu açıkça gönder. `&`, `%`, `+` gibi URL kodlaması gerektiren karakterleri de dene.
7. Wi-Fi ağına bağlanan istemcilerin paneli kullanabildiğini doğrula.
8. Sayfa açılmıyorsa istemcinin aldığı IP adresini, ağ geçidinin `192.168.4.1` olduğunu ve seri günlükte HTTP sunucusunun başlatıldığını kontrol et.

Yalnızca AP WPA2 parolası kaynak kodda varsayılandır; gerçek kullanımda `firmware/web_server.c` içindeki `AP_PASSWORD` değerini değiştir. Panelde ikinci parola yoktur; ağa bağlanan tüm istemciler komut gönderebilir. Wi-Fi ve BLE'nin aynı anda çalışması gerçek cihazda doğrulanmalıdır.

## 7. Sonraki aşamada test edilecekler

- WPA2 korumalı Wi-Fi AP'nin açılması.
- Web panelinin yalnızca WPA2 korumalı yerel AP üzerinden erişilebilir olması.
- Web ve USB girdilerinin aynı BLE HID kuyruğunu kullanması.
- Wi-Fi trafiği sırasında BLE bağlantısının kararlılığı.
- Gerçek Pico W üzerinde uzun süreli çalışma ve yeniden bağlantı.

GitHub Actions derlemesi başarılı olsa bile Wi-Fi/BLE birlikte çalışma ve gerçek donanım testleri ayrıca yapılmalıdır.
