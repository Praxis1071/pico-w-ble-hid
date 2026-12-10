# Donanım testleri

Testleri yalnızca kendi Pico W cihazında ve yetkili olduğun hedef bilgisayarda uygula.

## 1. Firmware'i yükle ve BLE'yi eşleştir

1. Pico W'yi BOOTSEL modunda bağla.
2. Depodaki kurulum scriptini çalıştır.
3. Bluetooth ayarlarından `PicoW BLE Keyboard` cihazını bul.
4. Eşleştirme isteğini hedef bilgisayardan onayla.
5. BLE bağlantısı kurulduğunda kendiliğinden tuş yazılmadığını doğrula.

## 2. USB terminal aracı

Depo kökünde bir kez kur:

```bash
bash scripts/install-host-tool.sh
```

Pico W'yi USB veri kablosuyla bilgisayara bağla ve aracı başlat:

```bash
bash picoctl
```

Birden fazla seri cihaz varsa listeden Pico W'yi seç. Gerekirse portu belirt:

```bash
bash picoctl --port /dev/ttyACM0
```

Araç USB CDC bağlantısını kendisi açar ve Pico W günlüklerini terminalde gösterir. Komutları `pico>` istemine yaz:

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
```

- `STATUS`: BLE HID bağlantısının komut almaya hazır olup olmadığını gösterir.
- `TEXT`: US-ASCII karakterlerini BLE klavye girdisi olarak gönderir.
- `KEY`: izin verilen temel tuşlardan birini gönderir.
- Türkçe karakterler ve tüm uluslararası klavye düzenleri henüz desteklenmez. Metin eşlemesi US klavye düzenine göredir.
- Komutlar yalnızca BLE bağlantısı şifreliyse ve hedef HID bildirimlerine abone olmuşsa kuyruğa alınır.
- Metin komutları ve kuyruk boyutu sınırlıdır; geçersiz karakterler reddedilir.

USB terminalinden çıkmak için `QUIT` yaz veya `Ctrl+C` kullan. Eski yöntemle test etmek istersen picocom da kullanılabilir.

## 3. Beklenen güvenlik davranışı

- Eşleştirme, bağlanma veya yeniden bağlanma otomatik tuş göndermez.
- BLE şifrelemesi yoksa komut reddedilir.
- HID bildirimleri etkin değilse komut reddedilir.
- Geçersiz komutlar ve US-ASCII dışı karakterler reddedilir.
- Kuyruk doluysa yeni komut reddedilir.
- USB bağlantısı yalnızca CDC seri arayüzüdür; USB HID klavye arayüzü oluşturulmaz.

## 4. BLE günlükleri

CachyOS üzerinde:

```bash
sudo btmon
```

```bash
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

## 5. Wi-Fi paneli testleri

1. Telefonda/ikinci bilgisayarda `PicoW-BLE-HID` ağına bağlan; WPA2 parolası `pico-w-setup`.
2. Tarayıcıda `http://192.168.4.1/` adresini aç.
3. Panel parolası `1453` ile giriş yap.
4. BLE klavye hedef bilgisayara bağlı ve hazır değilken metin/tuş komutlarının reddedildiğini doğrula.
5. BLE hazır olduğunda kısa bir metni ve birkaç temel tuşu açıkça gönder.
6. Yanlış panel parolasıyla API isteğinin reddedildiğini doğrula.

AP ve panel parolaları kaynak kodda varsayılan değer olarak yer alır; gerçek cihazında bunları değiştir. Wi-Fi ve BLE'nin aynı anda çalışması gerçek cihazda doğrulanmalıdır.

## 6. Sonraki aşamada test edilecekler

- WPA2 korumalı Wi-Fi AP'nin açılması.
- Web panelinin parola doğrulaması olmadan komut kabul etmemesi.
- Web ve USB girdilerinin aynı BLE HID kuyruğunu kullanması.
- Wi-Fi trafiği sırasında BLE bağlantısının kararlılığı.
- Gerçek Pico W üzerinde uzun süreli çalışma ve yeniden bağlantı.

GitHub Actions derlemesi başarılı olsa bile Wi-Fi/BLE birlikte çalışma ve gerçek donanım testleri ayrıca yapılmalıdır.
