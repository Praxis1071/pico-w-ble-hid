# Mimari ve yol haritası

## Projenin amacı

Raspberry Pi Pico W, hedef bilgisayara BLE HID klavye olarak bağlanır. Tek kontrol kanalı USB CDC seri bağlantısıdır.

~~~text
Bilgisayar ── USB Serial (CDC) ── picousb.py ── Pico W ── BLE HID ── Hedef
~~~

USB HID arayüzü oluşturulmaz. USB yalnızca seri komut kanalıdır.

## Değişmez kurallar

- BLE HID, klavye girdisinin tek çıkışıdır.
- Eşleştirme ve bağlantı tek başına tuş gönderimini başlatmaz.
- Her tuş gönderimi kullanıcının açık eylemine dayanır.
- Komutlar boyut ve hız bakımından sınırlandırılır; keyfi kod veya shell komutu çalıştırılmaz.
- BLE şifrelemesi ve HID rapor bildirimi hazır değilse giriş gönderilmez.
- Wi-Fi AP, DHCP, lwIP, HTTP sunucusu ve web paneli firmware'e dahil değildir.
- Pico W'nin CYW43 sürücüsü ve BTstack bağlantısı Bluetooth donanımı için gereklidir; bu, Wi-Fi ağ özelliklerinin etkin olduğu anlamına gelmez.

## USB Serial (CDC) + picousb.py

Bilgisayarda çalışan tek dosyalık Python aracı pyserial ile Pico W'nin CDC portunu otomatik bulur ve açar. python3 picousb.py interaktif terminali başlatır. python3 picousb.py "Hello" tek seferlik metin gönderir; STATUS ve KEY ENTER gibi protokol komutları da tek seferlik kullanılabilir. Port gerekirse --port ile seçilir.

Araç yalnızca izin verilen TEXT, KEY ve STATUS protokolünü seri porta yollar. USB HID arayüzü yoktur. Bağlantı açılması kendi başına hiçbir tuş göndermez. pyserial bağımlılığı kök dizindeki install.sh tarafından sistem paket yöneticisiyle kontrol edilir ve kurulur.

## BLE HID ve Pico W radyo taşıması

Pico W Bluetooth donanımı CYW43 yongası üzerinden çalışır. Bu nedenle pico_btstack_cyw43 ve pico_cyw43_arch_none bağımlılıkları korunur. pico_cyw43_arch_none, lwIP/TCP-IP ağ katmanını devre dışı bırakırken Bluetooth taşımasının gerektirdiği CYW43 sürücü mimarisini sağlar.

BLE bağlantısı şifreli ve HID bildirimleri etkin olmadan komutlar kuyruğa alınmaz. Tuş basma/bırakma raporları BTstack CAN_SEND_NOW callback'i üzerinden gönderilir; servis zamanlayıcısı USB CDC komutlarını okur ve tuş basma süresini yönetir.

## Yol haritası

1. **BLE güvenliği:** Yalnızca açık kullanıcı komutuyla tuş gönderimi.
2. **BLE HID gönderim kuyruğu:** Tuş basma/bırakma akışı, bağlantı/şifreleme kontrolü ve hata yönetimi.
3. **USB Serial (CDC) + picousb.py:** Otomatik port bulma, interaktif ve tek komut kullanımı.
4. **Otomatik doğrulama:** USB protokolü, klavye eşlemeleri, BLE kuyruk sözleşmeleri ve firmware derlemesi.
5. **Gerçek donanım doğrulaması:** Pico W üzerinde uzun süreli BLE kararlılığı ve yeniden bağlantı testleri.

Her aşama derleme ve uygun testlerle doğrulanmadan tamamlandı olarak işaretlenmemelidir.
