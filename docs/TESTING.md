# Donanım testleri

Testleri yalnızca kendi Pico W cihazında ve yetkili olduğun hedef bilgisayarda uygula.

## 1. Firmware'i yükle ve BLE'yi eşleştir

1. Pico W'yi BOOTSEL modunda bağla.
2. Depo kökünde bash install.sh komutunu çalıştır.
3. Bluetooth ayarlarından PicoW BLE Keyboard cihazını bul.
4. Eşleştirme isteğini hedef bilgisayardan onayla.
5. BLE bağlantısı kurulduğunda kendiliğinden tuş yazılmadığını doğrula.

## 2. USB aracı: picousb.py

CachyOS/Arch'ta python-pyserial, Debian/Ubuntu'da python3-serial paketi kullanılır. Pico W'yi USB veri kablosuyla bağla.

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

Birden fazla seri cihaz varsa listeden Pico W'yi seç. Portu elle belirtebilirsin:

~~~bash
python3 picousb.py --port /dev/ttyACM0
python3 picousb.py --port /dev/ttyACM0 "Hello"
~~~

İnteraktif mod komutları:

~~~text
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
~~~

- STATUS: BLE HID bağlantısının komut almaya hazır olup olmadığını gösterir.
- TEXT: Temel ASCII ve Türkçe Q üzerindeki ç, ğ, ı, İ, ö, ş, ü karakterlerini gönderir. Hedef bilgisayarın klavye düzeni Türkçe Q olmalıdır.
- KEY: İzin verilen temel tuşlardan birini gönderir.
- Komutlar yalnızca BLE bağlantısı şifreliyse ve hedef HID bildirimlerine abone olmuşsa kuyruğa alınır.
- Metin komutları ve kuyruk boyutu sınırlıdır; geçersiz karakterler reddedilir.
- USB aracı yalnızca CDC seri bağlantısı kullanır; USB HID klavye arayüzü oluşturmaz.

İnteraktif terminalden çıkmak için QUIT yaz veya Ctrl+C kullan.

## 3. CachyOS/Arch: USB seri port izin hatası

Permission denied: /dev/ttyACM0 hatası, kullanıcı hesabının seri portu açma izni olmadığında görülür.

~~~bash
sudo usermod -aG uucp "$USER"
newgrp uucp
python3 picousb.py
~~~

newgrp uucp yeni bir kabuk açar; aracı bu yeni kabukta başlat. Kalıcı oturum geçişi için masaüstünden çıkış yapıp yeniden giriş yap.

İzinleri doğrula:

~~~bash
stat -c '%A %U:%G %n' /dev/ttyACM0
id -nG
~~~

Seri cihazın sahibi/grubu root:uucp olmalı ve id -nG çıktısında uucp bulunmalı. sudo python3 picousb.py kullanma.

## 4. Beklenen güvenlik davranışı

- Eşleştirme, bağlanma veya yeniden bağlanma otomatik tuş göndermez.
- BLE şifrelemesi yoksa komut reddedilir.
- HID bildirimleri etkin değilse komut reddedilir.
- Geçersiz komutlar ve desteklenmeyen Unicode karakterleri reddedilir.
- Kuyruk doluysa yeni komut reddedilir.
- USB bağlantısı yalnızca CDC seri arayüzüdür; USB HID klavye arayüzü oluşturulmaz.

## 5. BLE günlükleri

CachyOS üzerinde:

~~~bash
sudo btmon
journalctl -u bluetooth -f
~~~

Bluetooth bağlantısını kontrol etmek için bluetoothctl komutunu çalıştır:

~~~text
power on
agent on
default-agent
scan on
pair MAC_ADRESI
trust MAC_ADRESI
connect MAC_ADRESI
info MAC_ADRESI
~~~

## 6. Sonraki aşamada test edilecekler

- BLE eşleştirme, şifreleme ve yeniden bağlanma.
- USB CDC komutlarının BLE HID kuyruğuna aktarılması.
- Türkçe Q metin ve temel tuş eşlemeleri.
- Uzun süreli BLE HID gönderimi ve hata sonrası toparlanma.

GitHub Actions derlemesi gerçek Pico W donanımındaki radyo ve hedef işletim sistemi davranışını tek başına doğrulamaz.
