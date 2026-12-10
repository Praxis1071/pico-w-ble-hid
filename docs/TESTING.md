# Donanım Test Planı — CachyOS / BlueZ

Bu adımlar firmware derlenip Pico W'ye yüklendikten sonra uygulanır. Testleri yalnızca kendi bilgisayarında yap.

## 1. İlk BLE keşfi ve eşleştirme

Terminalde:

```bash
bluetoothctl
```

Bluetooth komut satırında:

```text
power on
agent on
default-agent
scan on
```

Listede `PicoW BLE Keyboard` göründüğünde MAC adresini not et. Ardından:

```text
pair MAC_ADRESI
trust MAC_ADRESI
connect MAC_ADRESI
info MAC_ADRESI
```

İlk eşleştirme isteğini bilgisayarın arayüzünden onayla. Cihaz bağlı ve eşleştirilmiş görünmeli.

## 2. Otomatik HID testi

1. İlk eşleştirme sonrasında `disconnect MAC_ADRESI` komutunu çalıştır.
2. Bir tarayıcı penceresi aç, ön plana getir ve adres çubuğuna tıklama; pencere aktif kalsın.
3. `bluetoothctl` içinde `connect MAC_ADRESI` komutunu çalıştır.
4. Güvenli bağlantı ve HID bildirimi hazır olduğunda firmware yaklaşık 5 saniye bekler.
5. Tarayıcı adres çubuğunda `example.com` açılmalı.

İlk eşleştirme işlemi otomatik bağlantı başlatırsa ilk demo o anda ön planda olan uygulamaya gidebilir. Kontrollü test için eşleştirmeden sonra bağlantıyı kesip tarayıcı ön plandayken yeniden bağlan.

Test sırasında beklenmeyen bir tuş girdisi olursa Pico W'nin USB bağlantısını veya gücünü keserek durdur.

## 3. Yeniden bağlantı

`bluetoothctl` içinde:

```text
disconnect MAC_ADRESI
connect MAC_ADRESI
```

Tarayıcı ön plandayken sabit demo tekrar çalışmalı. Bu test, her bağlantı oturumunda yalnızca bir kez gerçekleşmeli.

## 4. Kalıcı bonding testi

1. Pico W'nin gücünü kesip yeniden aç.
2. Bilgisayarda eşleştirilmiş cihaz kaydını silme.
3. `bluetoothctl connect MAC_ADRESI` ile yeniden bağlan.
4. Bilgisayar yeni eşleştirme istemeden bağlanmalı ve HID demosu çalışmalı.

## 5. Tanılama

Bluetooth olaylarını izlemek için ikinci bir terminalde:

```bash
sudo btmon
```

Bluetooth servisi günlükleri için:

```bash
journalctl -u bluetooth -f
```

Bağlantı ve eşleştirme sorunlarında şu bilgileri kaydet:

- `bluetoothctl info MAC_ADRESI` çıktısı
- `btmon` içindeki bağlantı/şifreleme olayları
- Kurulum scriptinin derleme çıktısı
- Pico W'nin yeniden başlatma sonrası davranışı

## 6. Başarılı test ölçütleri

- [ ] Bilgisayar PicoW BLE Keyboard cihazını keşfediyor.
- [ ] İlk eşleştirme kullanıcı onayıyla tamamlanıyor.
- [ ] Bağlantı şifreli hale geliyor.
- [ ] HID klavye olarak tanınıyor.
- [ ] example.com demosu doğru çalışıyor.
- [ ] Bağlantı kesilip yeniden kurulduğunda demo tekrarlanıyor.
- [ ] Pico yeniden başlatıldıktan sonra bonding korunuyor.
