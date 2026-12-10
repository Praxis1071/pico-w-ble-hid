# Kurulum (Linux / CachyOS)

## Mevcut durum

`scripts/install.sh`, ilk kurulum için resmî Raspberry Pi Pico W MicroPython firmware'ini yükler ve firmware'in BLE API'sini başlatabildiğini kontrol eder.

**Bu henüz BLE HID klavye kurulumunun tamamı değildir.** HID/HOGP uygulaması gerçek Pico W üzerinde doğrulandıktan sonra aynı kurulum akışına otomatik dosya yükleme adımı eklenecektir. Script şu anda HID uygulaması varmış gibi davranmaz.

## Gereksinimler

- Raspberry Pi Pico W (RP2040)
- Veri aktarabilen USB kablosu
- CachyOS veya başka bir Linux dağıtımı
- `bash`, `curl`, `python3`, `lsblk`
- BOOTSEL sürücüsünü otomatik bağlamak için KDE/udisks2 önerilir

Script `mpremote` aracını sistem Python'una dokunmadan `~/.cache/pico-w-ble-hid/venv` içine kurar.

## Kurulum

Depoyu klonla:

```bash
git clone https://github.com/Praxis1071/pico-w-ble-hid.git
cd pico-w-ble-hid
```

Scripti çalıştır:

```bash
chmod +x scripts/install.sh
./scripts/install.sh
```

Script firmware'i indirir, UF2 yapısını kontrol eder, BOOTSEL sürücüsünü bulur, firmware'i karta kopyalar ve yeniden başladıktan sonra MicroPython BLE API'sini test eder.

## BOOTSEL adımları

1. Pico W'nin USB bağlantısını çıkar.
2. BOOTSEL düğmesini basılı tut.
3. Düğmeyi basılı tutarken USB kablosunu bilgisayara bağla.
4. Bilgisayarda `RPI-RP2` sürücüsü göründüğünde düğmeyi bırak.
5. Scriptin sorusuna onay ver.

Firmware kopyalandıktan sonra Pico W otomatik yeniden başlar; RPI-RP2 sürücüsünün kaybolması normaldir.

## Sorun giderme

- **RPI-RP2 bulunamıyor:** BOOTSEL düğmesini basılı tutarak yeniden bağla; farklı ve veri aktarabilen USB kablosu dene.
- **Sürücü bağlanamıyor:** KDE dosya yöneticisinden RPI-RP2 sürücüsünü bağla ve scripti yeniden çalıştır.
- **`/dev/ttyACM*` bulunamıyor:** USB kablosunu, bağlantı noktasını ve kartın yeniden başladığını kontrol et.
- **Seri porta erişim reddedildi:** Seri cihaz erişim izinlerini kontrol et. CachyOS/Arch sistemlerinde çoğunlukla `uucp` grubuna üyelik gerekir; grup değişikliğinden sonra oturumu kapatıp aç.
- **BLE testi başarısız:** Hata çıktısını ve firmware sürümünü kaydet; HID aşamasına geçme.

## Firmware kaynağı

- Resmî sayfa: https://www.micropython.org/download/RPI_PICO_W/
- Sürüm: v1.29.0
