# Kapsam ve doğrulama durumu

## Karar

Wi-Fi üzerinden kontrol yolu projeden tamamen çıkarıldı. Projenin tek komut giriş kanalı USB CDC seri bağlantısıdır. BLE HID klavye çıkışı korunmuştur.

## Korunan özellikler

- Pico W BLE HID klavye.
- Bluetooth eşleştirme, bonding ve şifreli bağlantı.
- HID input report ve boot keyboard report desteği.
- USB CDC seri komut protokolü.
- picousb.py interaktif terminali ve tek komut modu.
- STATUS, TEXT ve izin listeli KEY komutları.
- Türkçe Q karakter eşlemeleri ve sınırlı BLE TX kuyruğu.
- Kullanıcı açıkça komut vermedikçe otomatik tuş gönderilmemesi.

## Tamamen kaldırılan Wi-Fi özellikleri

- Pico W Wi-Fi erişim noktası ve SSID/parola yapılandırması.
- DHCP sunucusu ve kiralama yönetimi.
- lwIP/TCP-IP ağ yığını ve özel lwIP yapılandırması.
- HTTP sunucusu, web paneli, API ve durum polling kodu.
- Web komut posta kutusu ve Wi-Fi'ye özel firmware durum değişkenleri.
- Wi-Fi'ye özel kaynak testleri ve dokümantasyon.

## Mimari kısıt

Pico W'nin CYW43 sürücüsü ve pico_btstack_cyw43 bağımlılığı Bluetooth donanım taşıması için gereklidir. Bu nedenle CYW43 Bluetooth desteği korunur; yalnızca ağ katmanı pico_cyw43_arch_none ile devre dışı bırakılır.

## Doğrulama

- Otomatik kaynak sözleşme testleri ve Python birim testleri çalıştırılmalı.
- Pico SDK 2.3.1 ile Pico W firmware derlemesi yapılmalı.
- Gerçek cihazda USB CDC → BLE HID metin/tuş gönderimi ve yeniden bağlantı kullanıcı tarafından test edilmelidir.
- Otomatik test ve CI başarısı, fiziksel donanım testinin yerine geçmez.

## Çalışma kuralları

- Yalnızca fix/wifi-web-panel-and-hardware-validation dalında çalış.
- main dalına dokunma ve kullanıcı açıkça istemeden merge etme.
- USB CDC ve BLE HID işlevlerini koru.
