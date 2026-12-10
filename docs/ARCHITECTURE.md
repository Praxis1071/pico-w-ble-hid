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

### USB Serial (CDC)

USB kablosu üzerinden bilgisayar Pico W'ye metin/tuş komutları gönderir. Bu arayüz USB HID değildir. Seri protokol satır tabanlı, uzunluğu sınırlı ve izin verilen tuş/karakter kümesiyle kısıtlı olmalıdır. Hatalı veya aşırı uzun komutlar reddedilmelidir.

### Wi-Fi ve web paneli

Pico W kendi Wi-Fi erişim noktasını açar. Telefon veya bilgisayar bu ağa bağlanıp yerel web paneline erişir. Panel metin girişi ve temel tuş kontrolleri sağlar; durum bilgisi BLE bağlantısının hazır olup olmadığını gösterir.

İstenen başlangıç web parolası `1453`'tür. Bu değer herkese açık depoda gizli sayılamaz; yalnızca ilk kurulum kolaylığıdır. AP için bundan ayrı bir WPA2 parolası kullanılmalı ve panel parolası değiştirilebilir olmalıdır. Kimlik doğrulama olmadan HTTP üzerinden tuş gönderilmemelidir.

## Teknik notlar

Pico SDK, Pico W için BTstack BLE ve CYW43/lwIP ağ bileşenlerini ayrı kütüphaneler olarak sunar. SDK dokümantasyonunda AP modu ve lwIP HTTP sunucu kütüphanesi bulunur. Ancak aynı CYW43 donanımının BLE ve Wi-Fi yükü altındaki birlikte çalışma davranışı bu projede gerçek cihazda ölçülmelidir. Bu nedenle AP + BLE birlikte çalışması doğrulanmadan destekleniyor ilan edilmeyecektir.

HTTP sunucusu için lwIP raw API ve küçük, flash içine gömülü statik HTML tercih edilmelidir. Büyük web framework'leri veya gereksiz bağımlılıklar eklenmemelidir.

## Yol haritası

1. **BLE temelini güvenli hale getir:** Otomatik demo tuş dizisini kaldır; yalnızca açık komutla tuş gönder.
2. **Ortak HID komut kuyruğu:** Tuş basma/bırakma akışı, bağlantı/şifreleme kontrolü ve hız sınırları.
3. **USB Serial (CDC):** USB HID açmadan seri komut protokolü ve küçük bir bilgisayar tarafı CLI.
4. **Wi-Fi AP:** WPA2 erişim noktası ve yerel ağ yapılandırması.
5. **Web kontrol paneli:** Parola doğrulamalı, hafif yerel arayüz; metin ve temel tuşlar.
6. **Birleşik testler:** USB ve web girdilerinin aynı BLE HID çıkışını kullanması, eşzamanlılık ve yeniden bağlantı.
7. **Gerçek donanım doğrulaması:** Pico W üzerinde uzun süreli BLE + Wi-Fi kararlılık testleri.

Her aşama derleme ve uygun testlerle doğrulanmadan tamamlandı olarak işaretlenmemelidir.
