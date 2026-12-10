# Geliştirme Yol Haritası

Aşamalar kaynak kodu, otomatik derleme ve gerçek donanım doğrulamasını birbirinden ayırır. Kodun depoya eklenmesi, donanımda çalıştığı anlamına gelmez.

## Aşama 1 — Platform ve BLE yığını

MicroPython RP2 bonding sınırlaması nedeniyle yerel Pico SDK + BTstack mimarisine geçildi.

- [x] Pico W için resmî BLE/HOGP örneklerini ve SDK kabiliyetlerini araştır.
- [x] Pico SDK + BTstack tabanlı firmware iskeletini oluştur.
- [x] Firmware'i GitHub Actions üzerinde başarıyla derle (Pico W UF2 build başarılı).
- [ ] Gerçek Pico W üzerinde BLE reklamını doğrula.

## Aşama 2 — BLE HID klavye

- [x] HOGP GATT tanımını ekle.
- [x] Klavye HID report descriptor ve basma/bırakma akışını ekle.
- [x] BLE Secure Connections + bonding yapılandırmasını ekle.
- [x] Flash tabanlı bonding depolamasını Pico SDK BTstack entegrasyonuna bağla.
- [ ] Linux/BlueZ üzerinde ilk pairing ve HID klavye tanımayı doğrula.
- [ ] Gerçek tuş raporlarını doğrula.

## Aşama 3 — Bağlantıda otomatik HID

- [x] Şifreleme ve HID report aboneliği koşullarını birlikte kontrol et.
- [x] Sabit, zararsız example.com test dizisini ekle.
- [x] Tuş basma/bırakma zamanlamasını ve disconnect temizliğini ekle.
- [ ] Gerçek bilgisayarda otomatik demo ve reconnect davranışını doğrula.

## Aşama 4 — Kurulum

- [x] CachyOS/Arch için BOOTSEL build + flash scriptini ekle.
- [x] Pico SDK v2.3.0 indirme ve CMake derleme adımlarını ekle.
- [x] Kurulum ve sorun giderme belgesini ekle.
- [x] GitHub Actions firmware build iş akışını ekle.
- [ ] Temiz CachyOS ortamında scripti ve UF2 yüklemesini doğrula.

## Aşama 5 — Kararlılık ve uyumluluk

- [ ] Uzun süreli bağlantı ve tekrarlı yeniden bağlantı testleri.
- [ ] Linux/BlueZ uyumluluk testi.
- [ ] Windows uyumluluğu (Linux testleri başarılı olduktan sonra).
- [ ] Sürüm ve test raporu yayımlama.

## Tamamlanma ölçütü

Proje, GitHub Actions derlemesi ve gerçek Pico W donanımında BLE pairing, kalıcı bonding, HOGP input report, otomatik test ve reconnect doğrulanmadan tamamlanmış sayılmaz.
