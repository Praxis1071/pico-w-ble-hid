# Wi-Fi → BLE HID: kök neden incelemesi ve düzeltme stratejisi

Tarih: 2026-12-13  
Dal: `fix/wifi-web-panel-and-hardware-validation`  
Kapsam: Yalnızca Wi-Fi web panelinden gönderilen komutların hedef cihaza BLE HID tuş girdisi olarak ulaşmaması.

## 1. Sorunun akışı

```text
Tarayıcı
  → POST /api
  → HTTP/form doğrulama
  → kilitli web komut posta kutusu
  → web_server_take_command()
  → service_timer_handler()
  → process_serial_command()
  → append_strokes()
  → ortak BLE HID kuyruğu
  → hids_device_request_can_send_now_event()
  → HIDS_SUBEVENT_CAN_SEND_NOW
  → hids_device_send_input_report() / boot report
  → ATT notification
  → hedef işletim sistemi
```

USB Serial komutları da `process_serial_command()` ve aynı BLE HID kuyruğunu kullanır. Bu nedenle USB'nin çalışıp Wi-Fi'nin çalışmaması, BLE HID'in genel olarak bozuk olmasından ziyade web isteğinin ayrıştırılması, posta kutusu, bağlamlar arası durum aktarımı veya Wi-Fi/BLE eşzamanlı çalışma noktalarına işaret eder.

## 2. Önceki kod incelemesinde bulunan sorunlar

### 2.1. “BLE HID hazır” göstergesi aktarım başarısını kanıtlamıyor

`hid_ready()` yalnızca geçerli BLE bağlantısını, şifrelemeyi ve seçili HID giriş raporu bildirim aboneliğini kontrol ediyor. CAN_SEND_NOW callback'inin geleceğini, ATT bildiriminin kabul edileceğini veya hedef işletim sisteminin tuşu işleyeceğini garanti etmiyor.

**Düzeltme stratejisi:** Hazır olma, komut kabulü, kuyrukta bekleme, callback, ATT gönderim sonucu ve tamamlanma durumlarını birbirinden ayır. Arayüzde yalnızca bağlantı durumunu “Hazır” olarak sun; komut sonucunu gerçek gönderim aşamasından üret.

### 2.2. Komut tamamlanma onayı uzaktaki tuş alımını kanıtlamıyor

Mevcut `web_server_command_complete(true)`, yerel kuyruk boşalıp TX durumu IDLE olduğunda veriliyor. ATT notification gönderiminin başarılı dönmesi, uygulama seviyesinde hedef işletim sisteminin tuşu işlediğine dair bir onay değildir.

**Düzeltme stratejisi:** ACK seviyelerini doğru isimlendir. Yerel kabul / BLE yığınına teslim / hedef uygulamada işlenme ayrımını belgele. BLE HID notification için uçtan uca uygulama ACK'si olmadığını açıkça belirt.

### 2.3. TX durum makinesi yeterince gözlemlenemiyor

`request_hid_send_now()`, `CAN_SEND_NOW` olayı, press/release geçişleri ve ATT sonucu başlangıçta yeterince gözlemlenemiyordu. Bu dalda web komutu başına ilk callback bir kez, callback kayıt hataları ve ATT notify hataları ise hata durumunda loglanıyor; böylece uzun metinlerde USB CDC logları gereksiz yere doldurulmuyor.

**Düzeltme stratejisi:** Her aşamada komut kimliği, kaynak, TX durumu, kuyruk uzunluğu, callback sonucu ve ATT hata kodunu kaydet. Hata koduna göre sınırlı ve güvenli retry uygula. Press ve release raporlarının ikisini de doğrula.

### 2.4. lwIP geri çağrısı ile BLE ana döngüsü arasında bağlam sınırı var

Proje `pico_cyw43_arch_lwip_threadsafe_background` kullanıyor. Raspberry Pi belgelerine göre lwIP callback'leri düşük öncelikli IRQ bağlamında çalışır. HTTP callback'inin BLE durumunu doğrudan okuması ve posta kutusu kilidini kullanması bu nedenle özel inceleme gerektiriyor.

**Düzeltme stratejisi:** lwIP callback'i yalnızca HTTP doğrulaması ve küçük bir komut mesajının güvenli posta kutusuna bırakılmasıyla sınırlı tut. BLE durum makinesi ve tüm BLE işlemleri BTstack/run-loop bağlamında yürüsün. Paylaşılan alanların sahipliğini ve kilit sınırlarını açıkça tanımla; IRQ bağlamında beklemeli kilitlenme veya uzun işlem yapma.

### 2.5. lwIP IRQ bağlamı BLE durumunu doğrudan okuyordu

İlk kaynak incelemesinde `web_server.c` içindeki HTTP callback'lerinin `firmware_hid_ready()` çağırdığı görüldü. Bu fonksiyon BTstack run-loop bağlamında değişen bağlantı, şifreleme ve HID abonelik değişkenlerini doğrudan okuyordu. lwIP callback'leri ise Pico SDK'nın `threadsafe_background` mimarisinde IRQ bağlamında çalışır. Bu, farklı yürütme bağlamları arasında kilitsiz BLE durum erişimiydi.

**Düzeltme:** BLE hazır durumu artık BTstack servis döngüsünden `web_server_set_hid_ready()` ile yayımlanan `volatile` tek baytlık bir snapshot üzerinden okunuyor. HTTP POST callback'i artık BLE hazır durumuna göre erken karar vermiyor; komut BTstack run-loop'e aktarılıyor ve `process_serial_command()` gerçek durumu kendi bağlamında doğruluyor. Böylece lwIP callback'i BTstack'e ait mutable durum alanlarını doğrudan okumuyor.

### 2.6. Otomatik testler uçtan uca davranışı kanıtlamıyor

`tests/test_firmware_contract.py` kaynak metnindeki sözleşmeleri kontrol ediyor. HTTP isteğinden gerçek BTstack callback'ine kadar çalışan bir runtime entegrasyon testi değil.

**Düzeltme stratejisi:** Form/HTTP ayrıştırma testleri, posta kutusu testleri ve TX durum makinesi testleri ekle. Firmware derlemesini ve statik testleri gerçek donanım testinden ayrı raporla.


### 2.7. HIDS input-report abonelik olayında yanlış alan okunuyordu

BTstack'in HIDS uygulaması HIDS_SUBEVENT_INPUT_REPORT_ENABLE olayını iki ek alanla üretir: packet[5] report ID, packet[6] ise CCCD bildirim değeridir. Firmware önceki sürümde tek değerli olay erişicisiyle enable okumaya çalışıyordu. Report ID sabit olarak 1 olduğu için bu okuma, CCCD kapalı olsa bile aboneliği etkin sanabilirdi. Sonuç olarak /status ve hid_ready() gerçekte bildirim aboneliği yokken BLE HID'i hazır gösterebilirdi.

**Düzeltme:** Olay uzunluğu en az 7 bayt olarak doğrulanıyor; report ID packet[5], bildirim/CCCD değeri packet[6] konumundan okunuyor. Yalnızca report ID 1 ve sıfırdan farklı CCCD değeri, Report Protocol modunda giriş kanalını etkin kabul ediyor. Geçersiz/kısa olayda kuyruk güvenli biçimde temizleniyor. Seri log abonelik değerini açıkça yazıyor.

Bu, hazır olma kontrolünde doğrulanmış ikinci kaynak kodu kusurudur. Gerçek hedefte Wi-Fi komutunun yazıldığını kanıtlamak için donanım testi hâlâ gereklidir.

## 3. Derin araştırma sonucu

### 3.1. BTstack HIDS API davranışı

BTstack HIDS kaynak kodunda:

- `hids_device_request_can_send_now_event()`, bağlantı için ATT can-send callback'i kaydeder.
- `ERROR_CODE_COMMAND_DISALLOWED`, callback'in zaten kayıtlı olduğu durumda görülebilir; tek başına gönderim başarısızlığı sayılmamalıdır.
- `hids_device_send_input_report()` ve boot keyboard gönderim fonksiyonu, `att_server_notify()` sonucunu döndürür.
- HIDS `CAN_SEND_NOW` olayı, kayıtlı callback üzerinden uygulamanın packet handler'ına iletilir.
- BTstack API belgesi, can-send callback'inin istek fonksiyonu çağrısı sırasında bile tetiklenebileceğini ve `ERROR_CODE_COMMAND_DISALLOWED` sonucunun callback'in zaten kayıtlı olması anlamına geldiğini açıkça belirtiyor. Bu nedenle uygulama callback durumunu API çağrısından önce ayarlamalı ve bu dönüş kodunu bekleyen callback olarak ele almalıdır.

Mevcut kod önceki düzeltmede COMMAND_DISALLOWED durumunu bekleyen callback olarak ele alıyor. Bu davranış korunmalı; yeni değişiklik bu düzeltmeyi geri almamalı.

### 3.2. Pico SDK / CYW43 / lwIP

- Depodaki kurulum belgesi Pico SDK 2.3.1 kullanıldığını belirtiyor.
- Pico SDK 2.3.1, BTstack'i `eb0bb8b5e` sürümüne güncelliyor. Release notları, önceki bir CYW43 taşıma gerilemesinin `hci_run` çağrısının çalışmamasına yol açabildiğini ve bu sürümde düzeltildiğini söylüyor. Bu bilinen eski hata mevcut SDK sürümünde varsayılan kök neden olarak kabul edilmemeli.
- `threadsafe_background` mimarisinde lwIP callback'leri IRQ bağlamında çalışır. Callback içinde uzun işlem, bekleme veya BLE durum makinesine doğrudan müdahale edilmemeli.
- Raspberry Pi'nin Pico W dokümantasyonu CYW43 sürücüsü ve BTstack entegrasyonunu aynı kablosuz yonga üzerinde destekler. Bu, gerçek AP + BLE eşzamanlılık testinin gereksiz olduğu anlamına gelmez.

### 3.3. Şu an kesinleşmeyen noktalar

Kaynak kodu tek başına, kullanıcının fiziksel cihazında hangi aşamanın başarısız olduğunu kanıtlamaz. Özellikle şu veriler henüz yok:

1. Tarayıcı POST isteğinin firmware tarafından kabul edildiğine dair cihaz logu.
2. Web posta kutusundan komutun alındığına dair cihaz logu.
3. Komutun ortak HID kuyruğuna eklendiğine dair cihaz logu.
4. CAN_SEND_NOW callback'inin geldiğine dair cihaz logu.
5. Press ve release ATT bildirimlerinin gerçek dönüş kodları.
6. Aynı bağlantı açıkken Wi-Fi ve USB kaynaklı komutların karşılaştırmalı sonucu.

Bu nedenle rapor, olası riskleri kesinleşmiş kök neden gibi sunmaz. 2.5 numaralı bağlamlar arası doğrudan BLE durumu okuma kusuru ise kaynak kodunda doğrulanmış ve bu dalda giderilmiştir.

## 4. Uygulanacak düzeltme stratejisi

1. **Bağlamlar arası BLE durum erişimini kaldır:** HTTP callback'leri yalnızca BTstack run-loop tarafından yayımlanan snapshot'ı okusun; komut kabulü ve gerçek readiness doğrulaması BTstack bağlamında yapılsın.
2. **Önce kanıt üret:** HTTP kabulü, mailbox, ortak kuyruk, callback, ATT notify ve kuyruk tüketimini komut kimliğiyle izle.
3. **Bağlamları ayır:** HTTP/lwIP callback'inde BLE durum makinesi çalıştırma. HTTP callback yalnızca doğrulanmış komutu posta kutusuna bıraksın. BLE komut işleme tek bir run-loop bağlamında kalsın.
4. **Tek TX sahibi kullan:** HID kuyruğu, TX durumu ve bağlantı durumu tek bağlamdan yönetilsin. Diğer bağlamlar mesaj/olay bıraksın.
5. **Durum makinesini kesinleştir:** Her karakter için press → release sırası; callback kaydı ve notify dönüş kodu kontrolü; kopma/abonelik kaybında kuyruğu güvenli temizleme; sonsuz retry olmaması.
6. **HTTP sonucunu düzelt:** 202 yalnızca komutun kabul edildiğini ifade etsin. İşlem sonucu, ilgili komut kimliğine ait gerçek firmware durumundan dönsün. Eski bir komutun sonucu yeni komuta karışmasın.
7. **Regresyonları koru:** USB → BLE HID yolunu, Türkçe Q eşlemesini, kullanıcı onayı olmadan tuş gönderilmemesini ve tek komut/90 karakter sınırını koru.
8. **Testleri katmanlandır:** HTTP/form parser, mailbox, TX state machine, firmware derlemesi ve gerçek donanım testlerini ayrı ayrı raporla.
9. **Donanım doğrulaması:** Aynı BLE bağlantısı açıkken önce USB komutu, sonra Wi-Fi komutu gönder; seri loglardan her aşamayı karşılaştır. Bu test yapılmadan fiziksel çözüm tamamlandı denmeyecek.

## 5. Bu dalda uygulanan değişiklikler

- HTTP/lwIP callback'lerinin BTstack değişkenlerini doğrudan okuması kaldırıldı; readiness snapshot BTstack servis döngüsünden güncelleniyor.
- POST isteği artık IRQ bağlamındaki readiness okumasına göre reddedilmiyor. Gerçek bağlantı/abonelik kontrolü komutu alan BTstack run-loop içinde yapılıyor.
- Web komutunun BTstack döngüsüne ulaştığı, ilk CAN_SEND_NOW callback'inin geldiği, ATT notify hatası oluştuğu ve kuyruğun yerel olarak tamamlandığı aşamalar sınırlı seri kayıtlarla izlenebiliyor.
- Arayüzde “Hazır” ifadesi, bağlantı durumunu gönderim başarısından ayıracak şekilde değiştirildi. Tamamlanma mesajı da hedef işletim sisteminin tuşu işlediğini iddia etmiyor.
- HTTP POST hatalarında arayüz artık yanıtı JSON olarak zorla ayrıştırmıyor; HTTP durum kodunu ve firmware hata metnini doğrudan gösteriyor. Böylece 400/403/415/429 gibi reddedilmeler genel “Bağlantı hatası” mesajı arkasına gizlenmiyor.
- Sözleşme testleri, lwIP/BTstack durum sınırını ve yeni arayüz metnini koruyacak şekilde güncellendi.

Bu değişiklikler kaynak kodunda doğrulanan IRQ/run-loop veri erişimi kusurunu giderir ve fiziksel testte kalan aşamayı saptamak için iz bırakır. Bunlar tek başına Wi-Fi üzerinden fiziksel klavye çıktısının çalıştığını kanıtlamaz.

## 6. Değişiklik kuralları

- Yalnızca `fix/wifi-web-panel-and-hardware-validation` dalında çalış.
- `main` dalına dokunma ve kullanıcı açıkça istemeden merge etme.
- Çalıştığı bilinen USB gönderim yolunu bozma.
- Bu rapordaki olası riskleri, ölçüm olmadan kesin kök neden diye sunma.
- CI başarısını fiziksel Pico W doğrulaması olarak gösterme.

## 7. Kaynaklar

- Pico SDK 2.3.1 release notes (BTstack güncellemesi ve CYW43 transport düzeltmesi): https://github.com/raspberrypi/pico-sdk/releases
- Raspberry Pi Pico SDK networking documentation (threadsafe background ve IRQ callback bağlamı): https://www.raspberrypi.com/documentation/pico-sdk/networking.html
- Pico SDK CYW43 architecture header: https://github.com/raspberrypi/pico-sdk/blob/master/src/rp2_common/pico_cyw43_arch/include/pico/cyw43_arch.h
- BTstack HIDS device implementation: https://github.com/bluekitchen/btstack/blob/master/src/ble/gatt-service/hids_device.c
- BTstack API reference (callback timing and return codes): https://bluekitchen-gmbh.com/btstack/develop/appendix/apis/
- BTstack HOG keyboard demo: https://github.com/bluekitchen/btstack/blob/master/example/hog_keyboard_demo.c
- Raspberry Pi Pico W connectivity documentation: https://pip-assets.raspberrypi.com/categories/686-raspberry-pi-pico-w/documents/RP-008257-DS-4-connecting-to-the-internet-with-pico-w.pdf
