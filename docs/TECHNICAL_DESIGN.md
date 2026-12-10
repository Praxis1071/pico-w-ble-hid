# Teknik Tasarım ve Doğrulama

## Mimari

Pico W (RP2040 + CYW43439), BLE peripheral rolünde; bilgisayar BLE central rolünde çalışır. HOGP klavye hizmeti BTstack'in HIDS device server API'si ile sunulur.

```text
Raspberry Pi Pico W
  └── CYW43439 / BLE peripheral
        └── BTstack + Security Manager
              └── HOGP / HID Service (0x1812)
                    └── Keyboard Input Report
                          └── Linux / BlueZ host
```

## Neden MicroPython değil?

MicroPython'un genel `bluetooth.BLE` API'si RP2 üzerinde BLE peripheral/GATT işlemleri sunar. Ancak resmî dokümantasyon pairing/bonding desteğinin portlara göre değiştiğini, bonding'in tüm portlarda bulunmadığını belirtir. Pico W'nin MicroPython yapılandırması BTstack tabanlıdır; projenin kalıcı bonding gereksinimi için Pico SDK'nın BTstack entegrasyonunu kullanıyoruz.

Pico SDK, CYW43 BTstack entegrasyonu ve flash tabanlı Bluetooth TLV depolaması sağlar. Bu depolama LE bonding anahtarlarının yeniden başlatma sonrasında korunması için kullanılır.

## BLE ve güvenlik

- BLE advertising: HID service UUID 0x1812, keyboard appearance 0x03C1.
- Pairing: LE Secure Connections + bonding.
- I/O capability: No Input/No Output (Pico W üzerinde ekran/tuş takımı bulunmadığı için).
- Just Works isteği Pico tarafında onaylanır; bilgisayar tarafındaki ilk eşleştirme kullanıcı tarafından onaylanır.
- HOGP report characteristic BTstack'in HIDS GATT tanımındaki encryption gereksinimine tabidir.
- Otomatik tuş dizisi yalnızca bağlantı şifreli ve input report bildirimi etkinse başlar.

## HID raporu

Klavye raporu 8 bayttır: modifier, reserved, altı keycode alanı. Her tuş için basma ve bırakma ayrı rapor olarak gönderilir. Bu, tuşun basılı kalmasını önler.

## Bağlantı yaşam döngüsü

1. HCI çalışma durumunda BLE reklamı başlatılır.
2. BLE bağlantı tamamlanınca Security Manager eşleştirme/şifreleme ister.
3. HIDS input report aboneliği algılanır.
4. Şifreleme ve abonelik birlikte hazırsa sabit demo timer ile başlar.
5. Tuş basma/bırakma raporları BTstack CAN_SEND_NOW olayıyla sırayla gönderilir.
6. Bağlantı kesilince timer ve durum temizlenir, reklam yeniden başlar.

## İlk otomatik test

Ctrl+L, example.com, Enter. Bu sabit demo aktif tarayıcı penceresinde adres çubuğunu kullanmayı hedefler; shell komutu, keyfi uzaktan makro veya veri toplama işlevi yoktur.

## Derleme

`firmware/CMakeLists.txt`, Raspberry Pi Pico SDK v2.3.1 ve BTstack alt modüllerini kullanır. `scripts/install.sh` SDK'yı indirir, CMake ile `pico_w` hedefi için derler ve UF2'yi BOOTSEL sürücüsüne kopyalar.

## Test matrisi

| Test | Beklenen sonuç |
|---|---|
| Derleme | GitHub Actions ve yerel CMake build başarılı |
| BLE reklamı | Bilgisayar PicoW BLE Keyboard cihazını keşfeder |
| İlk pairing | Bilgisayar onayıyla eşleştirme tamamlanır |
| Bond persistence | Pico yeniden başladıktan sonra anahtarlar korunur |
| Encryption | Bağlantı şifreli duruma geçer |
| HOGP | Host input report bildirimlerini açar |
| Key report | Tuş basma/bırakma doğru algılanır |
| Auto demo | example.com testi bir kez çalışır |
| Reconnect | Reklam, encryption ve demo tekrar işler |

## Doğrulama kuralı

Kaynak kodunun depoya eklenmesi tek başına tamamlanma kanıtı değildir. GitHub Actions derlemesi, ardından gerçek Pico W ve BlueZ testleri gerekir. Donanım testleri kullanıcı tarafından yapılacak; sonuçlar test raporuna kaydedilecektir.
