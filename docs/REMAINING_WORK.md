# Kalan işler ve doğrulama durumu

Güncel durum: USB üzerinden BLE HID gönderimi ve diğer temel özellikler tamamlandı. **Tek açık sorun, Wi-Fi web panelinden gönderilen komutların BLE HID üzerinden hedef cihaza ulaşmaması.**

## Tamamlananlar

- [x] Pico W BLE HID eşleştirme, şifreleme ve HID bildirimleri.
- [x] USB CDC seri bağlantısı ve `picousb.py` komut gönderimi.
- [x] USB üzerinden BLE HID tuş/metin gönderimi.
- [x] Türkçe Q karakter eşlemeleri.
- [x] Wi-Fi erişim noktası ve HTTP web paneline erişim.
- [x] DHCP/AP ve HTTP istek işleme düzeltmeleri.
- [x] Web isteklerinin sıralanması ve komut tamamlanma durumunun izlenmesi.
- [x] USB ve Wi-Fi girişleri için ortak BLE HID komut kuyruğu.
- [x] BTstack `ERROR_CODE_COMMAND_DISALLOWED` callback durumunun yanlış hata sayılmasına yönelik düzeltme.
- [x] Firmware CI derlemesi ve mevcut otomatik testler.

## Tek açık sorun: Wi-Fi → BLE HID gönderimi

Web paneli açılıyor ve BLE HID hazır görünmesine rağmen panelden gönderilen metin/tuş komutu hedef cihaza yazılmıyor.

İnceleme ve düzeltmeler bu soruna odaklanacak:

- [ ] Web API'den gelen komutun firmware komut kuyruğuna doğru aktarıldığını doğrula.
- [ ] Wi-Fi komutunun ortak BLE HID kuyruğuna eklenmesini ve TX durum makinesine ulaşmasını uçtan uca izle.
- [ ] BLE can-send callback, kuyruk tüketimi ve komut tamamlanma ACK akışını Wi-Fi kaynaklı komutla doğrula.
- [ ] Kök nedeni düzelt ve USB gönderim yolunda gerileme olmadığını otomatik testlerle koru.
- [ ] Gerçek Pico W üzerinde Wi-Fi panelinden metin ve tuş gönderimini doğrula.

## Çalışma kuralları

- Yalnızca `fix/wifi-web-panel-and-hardware-validation` dalında çalış.
- `main` dalına dokunma ve kullanıcı açıkça istemeden merge etme.
- Çalışan USB → BLE HID yolunu bozma; Wi-Fi ve USB ortak altyapısını dikkatle koru.
- Her değişiklikte ilgili regresyon testlerini ve firmware CI derlemesini kontrol et.
- Sorun tamamen çözülmüş sayılmadan görevi kapatma.

## İlgili issue

- [Issue #3 — Wi-Fi web panelinden BLE HID gönderiminin düzeltilmesi](https://github.com/Praxis1071/pico-w-ble-hid/issues/3)
