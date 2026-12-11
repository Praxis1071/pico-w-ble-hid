# Mimari ve yol haritası

## Projenin amacı

Raspberry Pi Pico W, hedef bilgisayara BLE HID klavye olarak bağlanır. Kullanıcı girdileri iki ayrı kanaldan kontrol edilir; iki kanal da aynı BLE HID gönderim altyapısını kullanır.

```text
Bilgisayar ── USB Serial (CDC) ── picousb.py ──┐
                                               ├── Komut doğrulama/kuyruk ── BLE HID ── Hedef
Telefon ── Wi-Fi AP ── Web paneli ─────────────┘
```

USB HID arayüzü oluşturulmaz. USB yalnızca seri komut kanalıdır.

## Değişmez kurallar

- BLE HID, klavye girdisinin tek çıkışıdır.
- Eşleştirme ve bağlantı tek başına tuş gönderimini başlatmaz.
- Her tuş gönderimi kullanıcının açık eylemine dayanır.
- USB ve HTTP girdileri aynı doğrulama ve HID kuyruğundan geçer.
- Komutlar boyut ve hız bakımından sınırlandırılır; keyfi kod veya shell komutu çalıştırılmaz.
- BLE şifrelemesi ve HID rapor bildirimi hazır değilse giriş gönderilmez.
- Web sunucusu yalnızca Pico W'nin kendi AP ağına hizmet verir.

## USB Serial (CDC) + picousb.py

Bilgisayarda çalışan tek dosyalık Python aracı `pyserial` ile Pico W'nin CDC portunu otomatik bulur ve açar. `python picousb.py` interaktif terminali başlatır. `python picousb.py "Hello"` tek seferlik metin gönderir; `STATUS` ve `KEY ENTER` gibi protokol komutları da tek seferlik kullanılabilir. Port gerekirse `--port` ile seçilir.

Araç yalnızca izin verilen `TEXT`, `KEY` ve `STATUS` protokolünü seri porta yollar. USB HID arayüzü yoktur. Bağlantı açılması kendi başına hiçbir tuş göndermez. `pyserial` bağımlılığı kök dizindeki `install.sh` tarafından sistem paket yöneticisiyle kontrol edilir ve kurulur.

## Wi-Fi ve web paneli

Pico W WPA2 korumalı `PicoW-BLE-HID` erişim noktasını açar. Hafif DHCP sunucusu istemcilere adres verir; lwIP raw TCP API ile port 80 üzerinde küçük bir HTTP sunucusu çalışır. Harici web framework'ü, CDN, font veya görsel kullanılmaz. Panel metin girişi, temel tuşlar ve BLE hazır durumunu gösterir. HTTP POST istekleri ek panel parolası istemez; erişim WPA2 korumalı yerel Wi-Fi ağıyla sınırlandırılır. Ağa bağlanan her istemci panelden komut gönderebilir. Komutlar web callback içinde doğrudan BLE kuyruğuna eklenmez; bekleyen komut alanından BLE servis döngüsüne aktarılır.

Panel için ikinci parola yoktur; yalnızca WPA2 erişim noktası parolası (`pico-w-setup`) kullanılır. Bu varsayılan parola herkese açık kaynakta bulunduğundan gerçek kullanımda `firmware/web_server.c` içindeki `AP_PASSWORD` değerini değiştir.

## Teknik notlar

Pico SDK, Pico W için BTstack BLE ve CYW43/lwIP ağ bileşenlerini ayrı kütüphaneler olarak sunar. Aynı CYW43 donanımının BLE ve Wi-Fi yükü altındaki birlikte çalışma davranışı gerçek cihazda ölçülmelidir. CI derlemesi bu davranışı kanıtlamaz.

HTTP sunucusu lwIP raw TCP API ve flash içine gömülü küçük HTML ile uygulanmıştır. Bu tercih RAM kullanımını ve bağımlılıkları düşük tutar. Wi-Fi ve BLE aynı CYW43 yongasını kullandığı için eşzamanlı çalışma gerçek Pico W üzerinde stres testi gerektirir.

## Yol haritası

1. **BLE temelini güvenli hale getir:** Otomatik demo tuş dizisini kaldır; yalnızca açık komutla tuş gönder.
2. **Ortak HID komut kuyruğu:** Tuş basma/bırakma akışı, bağlantı/şifreleme kontrolü ve hız sınırları.
3. **USB Serial (CDC) + picousb.py:** USB HID açmadan seri komut protokolü, otomatik port bulma, interaktif ve tek komut kullanımı.
4. **Wi-Fi AP:** WPA2 erişim noktası ve yerel ağ yapılandırması.
5. **Web kontrol paneli:** Parola doğrulamalı, hafif yerel arayüz; metin ve temel tuşlar.
6. **Birleşik testler:** USB ve web girdilerinin aynı BLE HID çıkışını kullanması, eşzamanlılık ve yeniden bağlantı.
7. **Gerçek donanım doğrulaması:** Pico W üzerinde uzun süreli BLE + Wi-Fi kararlılık testleri.

Her aşama derleme ve uygun testlerle doğrulanmadan tamamlandı olarak işaretlenmemelidir.
