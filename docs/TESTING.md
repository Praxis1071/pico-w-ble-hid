# Donanım testleri

Testleri yalnızca kendi Pico W cihazında ve yetkili olduğun hedef bilgisayarda uygula.

## Mevcut firmware

1. Pico W'yi BOOTSEL modunda bağla.
2. Depodaki kurulum scriptini çalıştır.
3. Yükleme tamamlanınca bilgisayarın Bluetooth ayarlarından `PicoW BLE Keyboard` cihazını bul.
4. Eşleştirme isteğini bilgisayardan onayla.
5. Bağlantıyı kesip yeniden bağlanmayı ve güç döngüsünden sonra bonding kaydını kontrol et.

**Beklenen davranış:** Bağlantı veya eşleştirme sonrasında otomatik tuş gönderilmez. Otomatik demo tuş dizisi devre dışıdır.

## BLE günlükleri

CachyOS üzerinde ayrı terminallerde:

```bash
sudo btmon
```

```bash
journalctl -u bluetooth -f
```

Bluetooth bağlantı bilgisi:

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

## Henüz uygulanmayan testler

Aşağıdaki testler ilgili özellikler depoya eklendikten sonra yapılacaktır:

- USB CDC seri portunun USB HID arayüzü oluşturmadan açılması.
- Seri komutların sınırlandırılmış protokolle alınması ve geçersiz girdilerin reddedilmesi.
- BLE bağlantısı şifreli ve HID bildirimleri etkin değilken komutların gönderilmemesi.
- WPA2 korumalı Wi-Fi AP'nin açılması.
- Web panelinin parola doğrulaması olmadan komut kabul etmemesi.
- USB Serial ve web paneli komutlarının aynı BLE HID kuyruğunu kullanması.
- Tuş basma/bırakma raporlarının doğru sırada gönderilmesi.
- Wi-Fi trafiği sırasında BLE bağlantısının kararlılığı ve yeniden bağlantı.

Bu özellikler gerçek Pico W üzerinde doğrulanmadan tamamlandı olarak işaretlenmemelidir.
