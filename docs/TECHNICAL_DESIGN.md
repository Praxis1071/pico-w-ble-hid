# Teknik Tasarım ve Doğrulama

## Hedef mimari

Pico W, BLE peripheral rolünde çalışır. Bilgisayar BLE central rolündedir. Klavye işlevi HID over GATT Profile (HOGP) üzerinden sunulur.

Temel veri akışı:

```text
Raspberry Pi Pico W
  └── Bluetooth Low Energy peripheral
        └── HID over GATT (HOGP)
              └── Keyboard report characteristic
                    └── BLE bağlantısı olan bilgisayar
```

## Araştırılması ve doğrulanması gerekenler

Uygulama seçilmeden önce aşağıdaki noktalar Pico W üzerinde doğrulanmalıdır:

- Kullanılacak MicroPython firmware sürümünün Pico W Bluetooth LE desteği.
- `bluetooth.BLE` API'sinin RP2/Pico W portunda kullanılabilirliği.
- GATT servis kaydı ve HID servisinin gerektirdiği descriptor/characteristic desteği.
- Keyboard input report bildirimi (notification) gönderimi.
- BLE reklamı, bağlantı olayları ve yeniden bağlantı davranışı.
- Eşleştirme, bonding ve güvenlik özelliklerinin firmware tarafından desteklenme durumu.
- Bilgisayar tarafında Linux BlueZ ile HID uyumluluğu.

ESP32 için yazılmış bir MicroPython BLE HID kütüphanesi, yalnızca Python kullanıyor olması nedeniyle Pico W ile uyumlu sayılmaz. Her API ve davranış hedef firmware üzerinde test edilmelidir.

## HID klavye davranışı

HID uygulaması standart klavye raporlarını kullanmalıdır. Bir tuşun basılması ve bırakılması ayrı raporlar olarak gönderilmelidir. Tuş bırakma raporu gönderilmemesi, tuşun basılı kalmış gibi algılanmasına yol açabilir.

Bağlantı kurulduğunda:
1. BLE bağlantı olayı alınır.
2. HID bağlantı durumu hazırlanır.
3. Gerekli protokol/rapor durumu doğrulanır.
4. Proje yapılandırmasındaki otomatik test dizisi gönderilir.
5. Sonraki raporlar bağlantı durumu kontrol edilerek yönetilir.

## Uygulama tercihi

İlk tercih MicroPython ve Pico W'ye kopyalanabilir Python dosyalarıdır. Bu yol donanım üzerinde güvenilir biçimde çalışmazsa alternatif firmware/SDK yaklaşımı ayrıca değerlendirilir; ancak kullanıcıya tercih edilen kolay kurulum hedefinden sapıldığı açıkça bildirilir.

## Test matrisi

| Test | Beklenen sonuç |
|---|---|
| BLE reklamı | Bilgisayar Pico W'yi keşfedebilir |
| İlk eşleştirme | Kullanıcı eşleştirmeyi tamamlayabilir |
| BLE bağlantısı | Bağlantı olayı Pico W tarafından algılanır |
| HID raporu | Test bilgisayarında klavye girdisi oluşur |
| Tuş bırakma | Hiçbir tuş basılı kalmaz |
| Otomatik başlangıç | Bağlantı sonrası tanımlı test dizisi çalışır |
| Bağlantı kesilmesi | Cihaz bağlantı kaybını algılar |
| Yeniden bağlantı | HID işlevi ve otomatik davranış yeniden çalışır |
| Uzun süreli çalışma | Tekrarlı bağlantı/rapor gönderiminde kararlılık korunur |

## Doğrulama kuralı

Test edilmemiş kod, firmware, işletim sistemi uyumluluğu veya özellik destekleniyor olarak belgelenmemelidir. Test sonuçları mümkün olduğunda kullanılan Pico W modeli, firmware sürümü, bilgisayar işletim sistemi ve test adımlarıyla birlikte kaydedilmelidir.
