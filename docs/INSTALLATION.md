# Kurulum — Raspberry Pi Pico W

## Yöntem

Proje MicroPython yerine **Raspberry Pi Pico SDK + BTstack** ile derlenen yerel firmware kullanır. Bunun nedeni Pico W'nin resmî MicroPython RP2 BLE portunda bonding desteğinin sınırlı olması; projenin ise eşleştirme anahtarlarını kalıcı saklaması gerekliliğidir.

Pico SDK'nın BTstack entegrasyonu CYW43 BLE desteği ve flash tabanlı Bluetooth depolamasını sağlar.

## Gereksinimler

- Raspberry Pi Pico W (RP2040 + CYW43439)
- Veri aktarabilen USB kablosu
- CachyOS / Arch Linux
- İnternet bağlantısı (Pico SDK ve alt modülleri ilk kurulumda indirilir)

Script gerekli komutları kontrol eder. ARM derleyicisi eksikse Arch tabanlı sistemlerde paketleri kurmak için onay ister.

## Kurulum

Depoyu klonla:

```bash
git clone https://github.com/Praxis1071/pico-w-ble-hid.git
cd pico-w-ble-hid
```

Pico W'yi BOOTSEL moduna al:

1. USB bağlantısını çıkar.
2. BOOTSEL düğmesini basılı tut.
3. USB kablosunu bağla.
4. `RPI-RP2` sürücüsü görününce düğmeyi bırak.

Scripti çalıştır:

```bash
chmod +x scripts/install.sh
./scripts/install.sh
```

Script şu işlemleri yapar:

1. Gerekli derleme araçlarını kontrol eder.
2. Raspberry Pi Pico SDK v2.3.0 ve alt modüllerini indirir.
3. BLE/HOGP firmware'ini yerel olarak derler.
4. UF2 dosyasını BOOTSEL sürücüsüne kopyalar.
5. Pico W otomatik yeniden başlar.

SDK ve derleme dosyaları `~/.cache/pico-w-ble-hid/` altında saklanır.

## İlk eşleştirme

1. Pico W yeniden başladıktan sonra bilgisayarın Bluetooth ayarlarını aç.
2. `PicoW BLE Keyboard` cihazını bul.
3. İlk eşleştirme isteğini bilgisayarından onayla.
4. Eşleştirme anahtarları Pico W'nin flash belleğinde saklanır.
5. Sonraki bağlantılarda yeniden eşleştirme gerekmemelidir.

Pico W'de ekran veya tuş takımı bulunmadığından cihaz tarafı Just Works eşleştirme onayını verir; bilgisayar tarafındaki ilk eşleştirme onayı kullanıcıya aittir.

## Otomatik demo

Şifreli BLE bağlantısı kurulduktan ve bilgisayar HID bildirimlerine abone olduktan sonra firmware yalnızca şu sabit, zararsız testi gönderir:

- `Ctrl+L`
- `example.com`
- `Enter`

Bu test aktif bir tarayıcı penceresinde adres çubuğunu açıp example.com adresine gitmeyi amaçlar. Tuş kodları bilgisayarın klavye düzenine göre yorumlanır. Demo komut çalıştırmaz, kabuk açmaz, kimlik bilgisi toplamaz ve uzaktan keyfi makro kabul etmez.

## Güncelleme

`git pull` sonrasında Pico W'yi BOOTSEL moduna getir ve `./scripts/install.sh` komutunu yeniden çalıştır.

## Sorun giderme

- **RPI-RP2 bulunamıyor:** BOOTSEL düğmesini basılı tutarak USB'ye yeniden bağlan; veri kablosu kullan.
- **Sürücü bağlanmıyor:** Dosya yöneticisinden RPI-RP2 sürücüsünü bağla ve Enter'a bas.
- **ARM derleyicisi bulunamıyor:** Scriptin paket kurulum isteğini onayla veya Arch paketlerini elle kur.
- **CMake/derleme hatası:** Hata çıktısının tamamını kaydet; SDK sürümü v2.3.0 olmalı.
- **Bluetooth cihazı görünmüyor:** Pico W'nin yeniden başladığını kontrol et.
- **Eşleştirme sonrası bağlantı kurulamıyor:** Bilgisayardaki eski PicoW BLE Keyboard kaydını kaldırıp yeniden eşleştir.
- **Otomatik demo çalışmıyor:** Bilgisayarda cihazın bağlı ve eşleştirilmiş olduğunu, HID bildirimlerinin etkin olduğunu ve aktif bir tarayıcı penceresi açık olduğunu kontrol et.

## Kaynaklar

- [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [Pico Bluetooth örnekleri](https://github.com/raspberrypi/pico-examples/tree/master/bluetooth)
- [BTstack HOG Keyboard LE örneği](https://github.com/bluekitchen/btstack/blob/master/example/hog_keyboard_demo.c)
- [Pico SDK BTstack dokümantasyonu](https://www.raspberrypi.com/documentation/pico-sdk/networking.html)

BTstack ve Pico SDK bileşenleri kendi lisansları altında dağıtılır.
