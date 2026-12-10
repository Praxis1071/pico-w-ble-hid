# Proje Gereksinimleri

## 1. Amaç

Raspberry Pi Pico W'yi Bluetooth Low Energy üzerinden bilgisayara bağlanan standart bir HID klavyeye dönüştürmek. USB HID kullanılmaz; klavye işlevi BLE HOGP ile sağlanır.

## 2. Kullanıcı akışı

1. Pico W açılır ve BLE HID Keyboard hizmetini reklam eder.
2. Kullanıcı bilgisayarında cihazı ilk kez seçip eşleştirir.
3. BLE bağlantısı kurulur ve güvenli bağlantı/şifreleme tamamlanır.
4. Bilgisayar HID input report bildirimlerine abone olur.
5. Firmware proje içinde tanımlı sabit test dizisini otomatik gönderir; eşleştirme sonrasında manuel başlatma gerekmez.
6. Bağlantı kesilince cihaz yeniden reklam yayınlar.
7. Yeniden bağlantıda şifreleme ve HID aboneliği tekrar doğrulanır; test dizisi yeniden çalışır.

## 3. İşlevsel gereksinimler

- BLE reklamı klavye/HID cihazı keşfini desteklemeli.
- HOGP HID servisi ve standart klavye raporları sunulmalı.
- Tuş basma ve bırakma raporları ayrı gönderilmeli.
- İlk eşleştirme bilgisayar sahibi tarafından onaylanmalı.
- BLE bonding anahtarları Pico W flash belleğinde kalıcı saklanmalı.
- HID raporları yalnızca şifreli bağlantı ve etkin input-report aboneliği varken gönderilmeli.
- Bağlantı ve bağlantı kesilme olayları algılanmalı.
- Yeniden bağlantı sonrası otomatik davranış tutarlı olmalı.

## 4. Donanım ve yazılım

- Hedef donanım yalnızca Raspberry Pi Pico W (RP2040/CYW43439).
- BLE yığını Raspberry Pi Pico SDK + BTstack.
- İlk hedef işletim sistemi CachyOS/Linux/BlueZ.
- Kurulum scripti SDK/derleyici bağımlılıklarını yönetmeli, firmware'i derlemeli ve BOOTSEL sürücüsüne yüklemeli.
- USB HID ve ESP32'ye özel doğrulanmamış kod kapsam dışıdır.

## 5. İlk otomatik test

İlk sürümün sabit ve zararsız otomasyonu: Ctrl+L, example.com, Enter. Uzaktan keyfi komut veya makro kanalı yoktur.

## 6. Kabul ölçütleri

Aşağıdakiler gerçek Pico W donanımında doğrulanmadan proje tamamlanmış sayılmaz:

- Cihaz BLE klavye olarak keşfediliyor.
- İlk eşleştirme tamamlanıyor ve bonding yeniden başlatma sonrasında korunuyor.
- BLE bağlantısı ve şifreleme kuruluyor.
- HID input report bildirimi etkinleşiyor.
- Test bilgisayarında doğru tuşlar basılıp bırakılıyor.
- Sabit otomatik test dizisi bir kez çalışıyor.
- Bağlantı kesilip yeniden kurulduğunda reklam ve otomasyon yeniden çalışıyor.
- Kurulum scripti temiz CachyOS ortamında tamamlanıyor.
