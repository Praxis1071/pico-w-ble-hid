# Mimari ve yol haritası

## Projenin amacı

Raspberry Pi Pico W, hedef bilgisayara BLE HID klavye olarak bağlanır. Kullanıcı tuş girdilerini iki ayrı kanaldan kontrol eder; iki kanal da aynı BLE HID gönderim altyapısını kullanır.

```text
Bilgisayar ── USB Serial (CDC) ──┐
                                 ├── Komut doğrulama/kuyruk ── BLE HID ── Hedef
Telefon ── Wi-Fi AP ── Web UI ───┘
```

USB HID arayüzü kesinlikle oluşturulmayacaktır. USB yalnızca seri komut kanalıdır.

## Değişmez kurallar

- BLE HID, klavye girdisinin tek çıkışıdır.
- Eşleştirme ve bağlantı tek başına tuş gönderimini başlatmaz.
- Her tuş gönderimi kullanıcının açık eylemine dayanır.
- USB ve HTTP girdileri aynı doğrulama ve HID kuyruğundan geçer.
- Komutlar boyut ve hız bakımından sınırlandırılır; keyfi kod veya shell komutu çalıştırılmaz.
- BLE şifrelemesi ve HID rapor bildirimi hazır değilse giriş gönderilmez.
- Web sunucusu yalnızca Pico W'nin kendi AP ağına hizmet verir.

## Kontrol kanalları

### USB Serial (CDC) + picoctl

Bilgisayarda çalışan küçük Python terminal aracı `pyserial` ile Pico W'nin CDC portunu otomatik bulur ve açar. Kullanıcı `TEXT`, `KEY`, `STATUS` komutlarını terminale yazar; araç yalnızca izinli protokolü seri porta yollar ve cihaz günlüklerini gösterir. Bağımlılık proje içindeki `.venv` içine kurulur; sistem Python ortamı değiştirilmez. USB HID arayüzü yoktur.

### Wi-Fi ve web paneli

Pico W WPA2 korumalı `PicoW-BLE-HID` erişim noktasını açar. Hafif DHCP sunucusu istemcilere adres verir; lwIP raw TCP API ile port 80 üzerinde küçük bir HTTP sunucusu çalışır. Harici web framework'ü, CDN, font veya görsel kullanılmaz. Panel metin girişi, temel tuşlar ve BLE hazır durumunu gösterir. HTTP POST istekleri panel parolasını `X-Pico-Auth` başlığında doğrular; URL/query string içine parola yazılmaz. Komutlar web callback içinde doğrudan BLE kuyruğuna eklenmez; kısa bir bekleyen-komut alanından BLE servis döngüsüne aktarılır.

İstenen başlangıç web parolası `1453`'tür. AP parolası ayrıdır (`pico-w-setup`). Her iki değer de herkese açık kaynakta bulunduğundan özel/üretim parolası değildir; kullanıcı bunları `firmware/web_server.c` içinde değiştirmelidir. Panel parolası hiçbir zaman URL'ye eklenmez ve kimlik doğrulama olmadan HTTP üzerinden tuş gönderilmez.

## Teknik notlar

Pico SDK, Pico W için BTstack BLE ve CYW43/lwIP ağ bileşenlerini ayrı kütüphaneler olarak sunar. SDK dokümantasyonunda AP modu ve lwIP HTTP sunucu kütüphanesi bulunur. Ancak aynı CYW43 donanımının BLE ve Wi-Fi yükü altındaki birlikte çalışma davranışı bu projede gerçek cihazda ölçülmelidir. Bu nedenle AP + BLE birlikte çalışması doğrulanmadan destekleniyor ilan edilmeyecektir.

HTTP sunucusu lwIP raw TCP API ve flash içine gömülü küçük HTML ile uygulanmıştır. Bu tercih RAM kullanımını ve bağımlılıkları düşük tutar. Wi-Fi ve BLE aynı CYW43 yongasını kullandığı için eşzamanlı çalışma CI derlemesiyle kanıtlanamaz; gerçek Pico W üzerinde stres testi gerekir.

## Yol haritası

1. **BLE temelini güvenli hale getir:** Otomatik demo tuş dizisini kaldır; yalnızca açık komutla tuş gönder.
2. **Ortak HID komut kuyruğu:** Tuş basma/bırakma akışı, bağlantı/şifreleme kontrolü ve hız sınırları.
3. **USB Serial (CDC) + picoctl:** USB HID açmadan seri komut protokolü ve otomatik port bulan bilgisayar terminali. Firmware derlemesi ve host aracı eklendi.
4. **Wi-Fi AP:** WPA2 erişim noktası ve yerel ağ yapılandırması.
5. **Web kontrol paneli:** Parola doğrulamalı, hafif yerel arayüz; metin ve temel tuşlar.
6. **Birleşik testler:** USB ve web girdilerinin aynı BLE HID çıkışını kullanması, eşzamanlılık ve yeniden bağlantı.
7. **Gerçek donanım doğrulaması:** Pico W üzerinde uzun süreli BLE + Wi-Fi kararlılık testleri.

Her aşama derleme ve uygun testlerle doğrulanmadan tamamlandı olarak işaretlenmemelidir.
