# Pico W BLE HID

Raspberry Pi Pico W'yi Bluetooth Low Energy üzerinden bilgisayara bağlanan standart bir **BLE HID klavyeye** dönüştüren proje.

> USB HID kullanılmaz. Klavye işlevi HID over GATT Profile (HOGP) üzerinden BLE ile sağlanır.

## Amaç ve çalışma akışı

1. Pico W açılır ve BLE HID Keyboard olarak reklam yayınlar.
2. Kullanıcı bilgisayarında cihazı ilk kez seçip eşleştirir.
3. Bilgisayar BLE bağlantısı kurar; güvenli bağlantı/şifreleme tamamlanır.
4. Bilgisayar HID input report bildirimlerine abone olur.
5. Firmware sabit ve zararsız test dizisini otomatik gönderir.
6. Bağlantı kesilince reklam yeniden başlar; sonraki bağlantıda akış tekrarlanır.

İlk eşleştirme bilgisayar sahibinin onayını gerektirir. Sonraki otomatik test dizisi için bilgisayarda ayrıca başlatma komutu istenmez.

## Donanım ve mimari

- **Donanım:** Raspberry Pi Pico W (RP2040 + CYW43439)
- **BLE yığını:** Raspberry Pi Pico SDK + BTstack
- **Profil:** HID over GATT Profile (HOGP)
- **Güvenlik:** LE Secure Connections, bonding ve Pico flash belleğinde kalıcı eşleştirme depolaması
- **İlk hedef platform:** CachyOS / Linux / BlueZ
- **USB HID:** Kapsam dışı

MicroPython RP2 BLE portunda bonding desteği sınırlı olduğundan, kalıcı eşleştirme gereksinimi için yerel Pico SDK firmware'i kullanılır. Kullanıcı derleyici veya SDK ile elle uğraşmaz; kurulum scripti bunları otomatik indirip firmware'i oluşturur.

## Otomatik test dizisi

İlk firmware şu sabit diziyi gönderir:

- `Ctrl+L`
- `example.com`
- `Enter`

Bu, aktif tarayıcı penceresinde adres çubuğunu açıp example.com adresine gitmek için tasarlanmış zararsız bir testtir. Firmware uzaktan keyfi makro veya komut kabul etmez; shell komutu çalıştırmaz ve kimlik bilgisi toplamaz.

## Kurulum

Pico W'yi BOOTSEL moduna al (BOOTSEL düğmesini basılı tutarken USB'ye bağla), ardından depoda:

```bash
chmod +x scripts/install.sh
./scripts/install.sh
```

Script CachyOS/Arch üzerinde gerekli araçları kontrol eder, Pico SDK v2.3.1 ve alt modüllerini indirir, firmware'i derler ve UF2 dosyasını BOOTSEL sürücüsüne kopyalar.

Ayrıntılar: [Kurulum belgesi](docs/INSTALLATION.md).

## Depo yapısı

- `firmware/` — Pico W C firmware'i, BTstack yapılandırması ve HOGP GATT tanımı.
- `scripts/install.sh` — BOOTSEL build + flash kurulum scripti.
- `tests/` — kaynak sözleşmesi kontrolleri.
- `docs/` — gereksinimler, teknik tasarım, otomasyon, güvenlik ve kurulum belgeleri.
- `.github/workflows/` — GitHub Actions firmware derleme kontrolü.

## Geliştirme ve test durumu

Firmware GitHub Actions üzerinde başarıyla derlendi; kurulum scriptinin sözdizimi ve kaynak sözleşmesi testleri de geçti. Bu, kaynak kodunun Pico W UF2 olarak derlenebildiğini doğrular; gerçek Pico W/BlueZ davranışını kanıtlamaz. Pairing, bonding, HID tuşları ve reconnect testleri gerçek donanımda hâlâ bekliyor. Bu testler tamamlanmadan firmware kararlı ilan edilmeyecek.

## Belgeler

- [Proje gereksinimleri](docs/PROJECT_REQUIREMENTS.md)
- [Teknik tasarım](docs/TECHNICAL_DESIGN.md)
- [Otomatik HID davranışı](docs/AUTOMATION.md)
- [Güvenli kullanım](docs/SAFETY.md)
- [Kurulum](docs/INSTALLATION.md)
- [Donanım test planı](docs/TESTING.md)
- [Yol haritası](docs/ROADMAP.md)

## Güvenli kullanım

Yalnızca sahibi olduğun veya test için açıkça yetkilendirildiğin bilgisayarlarda kullan. İlk eşleştirmeyi bilgisayarın Bluetooth arayüzünden onayla. Otomatik davranış görünür, sabit ve zararsız testle sınırlıdır.
