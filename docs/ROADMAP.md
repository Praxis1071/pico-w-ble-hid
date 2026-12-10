# Geliştirme Yol Haritası

Bu yol haritası hedeflenen işleri tanımlar. Bir aşama, yalnızca gerçek Pico W donanımında doğrulandıktan sonra tamamlanmış kabul edilir.

## Aşama 1 — Pico W BLE temelini doğrulama

- Pico W için uygun MicroPython firmware ve BLE API desteğini belirle.
- BLE reklamı ve bağlantı olaylarını küçük bir test uygulamasıyla doğrula.
- Kullanılan firmware sürümünü ve kurulum adımlarını belgele.

## Aşama 2 — BLE HID klavye

- HOGP HID servisini ve klavye raporlarını uygula.
- Bilgisayarda cihazın BLE klavye olarak keşfedilmesini doğrula.
- Eşleştirme ve bağlantıyı test et.
- Tuş basma/bırakma raporlarını doğrula.

## Aşama 3 — Bağlantıda otomatik HID

- BLE bağlantı olayında HID işlevini otomatik etkinleştir.
- Yapılandırılmış zararsız test tuş dizisini otomatik gönder.
- Bilgisayarda ek başlatma veya eşleştirme sonrası onay gerekmeyen akışı doğrula.
- Bağlantı kesilmesi ve yeniden bağlantı senaryolarını test et.

## Aşama 4 — Kurulum ve kullanım kolaylığı

- [x] Linux/CachyOS için BOOTSEL tabanlı ilk firmware kurulum scriptinin başlangıç sürümünü ekle.
- [x] Resmî MicroPython UF2 indirme ve BLE API ön kontrolünü script akışına ekle.
- [x] Kurulum ve sorun giderme belgesini ekle.
- [ ] Scripti gerçek Pico W donanımında test et.
- [ ] HID uygulaması hazır olduğunda Python dosyalarını otomatik yükleme adımını ekle.
- Gerekli Python dosyalarını ve klasör yapısını düzenle.
- Pico W'ye dosya kopyalama ve çalıştırma adımlarını yaz.
- İlk kurulumdan temiz başlangıca kadar süreci tekrar test et.
- Sorun giderme belgesi ekle.

## Aşama 5 — Kararlılık ve uyumluluk

- Uzun süreli bağlantı ve tekrarlı yeniden bağlantı testleri yap.
- Linux/BlueZ üzerinde temel uyumluluğu doğrula.
- Uygun donanım ve test imkânı olduğunda diğer işletim sistemlerini değerlendir.
- Sürüm ve test sonuçlarını yayımla.

## Öncelik

Öncelik, Pico W üzerinde çalışan en küçük ve güvenilir BLE HID klavye uygulamasıdır. Ek özellikler temel bağlantı, HID raporlama ve otomatik bağlantı davranışı kararlı hale gelmeden eklenmemelidir.
