# Proje Gereksinimleri

## 1. Projenin amacı

Raspberry Pi Pico W'yi bilgisayara Bluetooth Low Energy üzerinden bağlanan standart bir HID klavyeye dönüştürmek. Cihaz USB kablosuyla klavye gibi davranmayacak; klavye işlevi tamamen BLE üzerinden sağlanacak.

## 2. Kullanıcı akışı

1. Pico W açılır.
2. BLE HID Keyboard hizmetini yayınlar ve eşleştirme/bağlantı için keşfedilebilir olur.
3. Kullanıcı bilgisayarının Bluetooth arayüzünden Pico W'yi seçer ve ilk eşleştirmeyi onaylar.
4. Bilgisayar Pico W ile BLE bağlantısı kurar.
5. Bağlantı olayı algılanır algılanmaz HID klavye işlevi otomatik etkinleşir.
6. Önceden proje içinde tanımlanmış tuş dizisi otomatik gönderilir. Bu işlem için eşleştirme sonrasında bilgisayarda ayrıca onay veya manuel başlatma istenmez.
7. Bağlantı kesilirse cihaz tekrar bağlantı bekler. Yeniden bağlantıda otomatik HID davranışı yeniden çalışır.

## 3. İşlevsel gereksinimler

- BLE reklamı klavye/HID cihazı keşfini desteklemeli.
- HID GATT hizmeti ve gerekli klavye raporları sunulmalı.
- Klavye tuş basma ve tuş bırakma raporları doğru gönderilmeli.
- Bağlantı ve bağlantı kesilme olayları algılanmalı.
- HID işlevi bağlantı kurulunca otomatik hazır hale gelmeli.
- Yapılandırılmış otomatik tuş dizisi bağlantı sonrasında çalışabilmeli.
- Yeniden bağlantı davranışı tutarlı olmalı.
- Tuş dizisi ve davranışlar kaynak kodunda anlaşılır biçimde yapılandırılabilmeli.

## 4. Donanım ve platform gereksinimleri

- Hedef donanım Raspberry Pi Pico W'dir.
- Harici Bluetooth adaptörü veya ek mikrodenetleyici gerekmemelidir.
- Öncelik MicroPython'dır; kullanıcı deneyimi mümkün olduğunca dosyaları Pico W'ye kopyalamak kadar basit olmalıdır.
- Bu kolaylık, gerçek donanım uyumluluğu ve kararlılık pahasına sağlanmamalıdır.
- İlk doğrulama platformu CachyOS/Linux bilgisayardır.

## 5. Kapsam dışı

- USB HID klavye emülasyonu.
- ESP32'ye özel ve Pico W'de doğrulanmamış uygulamanın doğrudan hedef çözüm kabul edilmesi.
- Fare, joystick veya genel amaçlı BLE cihazı özellikleri.
- İzinsiz bilgisayar kontrolü, gizli komut yürütme veya veri toplama.

## 6. Kabul ölçütleri

Proje ancak aşağıdaki koşullar gerçek Pico W donanımında test edildiğinde temel hedefe ulaşmış sayılır:

- Bilgisayar cihazı BLE klavye olarak keşfedebiliyor.
- İlk eşleştirme tamamlanabiliyor.
- BLE bağlantısı kurulabiliyor.
- HID raporları bilgisayarda gerçek klavye girdisi olarak algılanıyor.
- Bağlantı sonrası yapılandırılmış test tuş dizisi otomatik gönderiliyor.
- Bağlantı kesme ve yeniden bağlanma senaryosu çalışıyor.
- Kurulum adımları temiz bir MicroPython kurulumunda tekrarlanabiliyor.
