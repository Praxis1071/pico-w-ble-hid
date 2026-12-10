# Donanım testleri

Bu testleri yalnızca kendi bilgisayarında uygula. Firmware yüklendikten ve Pico W yeniden başladıktan sonra başla.

## 1. BLE keşfi ve eşleştirme

Terminalde:

```bash
bluetoothctl
```

Açılan ekranda:

```text
power on
agent on
default-agent
scan on
```

Listede `PicoW BLE Keyboard` göründüğünde MAC adresini not et:

```text
pair MAC_ADRESI
trust MAC_ADRESI
connect MAC_ADRESI
info MAC_ADRESI
```

İlk eşleştirme isteğini bilgisayarından onayla.

## 2. HID tuş testi

1. İlk eşleştirmeden sonra `disconnect MAC_ADRESI` yaz.
2. Tarayıcıyı aç ve ön plana getir.
3. `connect MAC_ADRESI` ile yeniden bağlan.
4. Yaklaşık 5 saniye sonra `example.com` açılmalı.

## 3. Yeniden bağlantı ve kalıcı eşleştirme

- Bağlantıyı kesip tekrar bağla: test dizisi yeniden çalışmalı.
- Pico W'nin gücünü kesip yeniden aç.
- Bilgisayardaki eşleştirme kaydını silmeden tekrar bağlan.
- Yeni eşleştirme istemeden bağlanması beklenir.

## 4. Sorun olursa

Ayrı terminallerde şu komutlarla Bluetooth olaylarını ve günlükleri izle:

```bash
sudo btmon
journalctl -u bluetooth -f
```

Sorun yaşarsan `bluetoothctl info MAC_ADRESI`, `btmon` ve kurulum çıktısını paylaş.