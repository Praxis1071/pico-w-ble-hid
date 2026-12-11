# Kalan işler ve doğrulama durumu

Bu belge, `main` dalında çalışan temel USB CDC + BLE HID yolunu koruyarak ayrı bir geliştirme dalında tamamlanacak işleri takip eder.

## Doğrulanmış çalışan özellikler

- [x] Pico W BLE HID klavye olarak eşleştirilebiliyor.
- [x] BLE bağlantısı şifreli ve HID rapor bildirimleri etkin olduğunda komut kabul ediyor.
- [x] USB CDC seri portu bilgisayarda görünüyor.
- [x] `picousb.py` seri porta bağlanıp `STATUS`, `KEY` ve `TEXT` komutlarını gönderebiliyor.
- [x] USB üzerinden gönderilen ASCII metin hedef bilgisayarda yazılıyor.
- [x] Bağlantı/eşleştirme tek başına tuş göndermiyor.
- [x] GitHub Actions firmware derlemesi ve mevcut otomatik kontroller başarılı.

## Açık işler

Kod incelemesinde bulunan sorunlar ve uygulanan düzeltmeler: [Wi-Fi / Web Paneli Teknik İncelemesi](WIFI_WEB_PANEL_ANALYSIS.md).

### 1. DHCP ve AP ağ yapılandırması

- [ ] Telefonun Pico W AP ağına bağlandığında beklenen DHCP adresini aldığını doğrula.
- [x] DHCP sunucusunda UDP PCB oluşturma/bind ve yanıt gönderme hatalarını görünür hale getir.
- [x] DHCP başlatma başarısızlığını ana firmware'e raporla.
- [x] DHCP tekliflerini kısa süreli ayır; REQUEST yenilemelerini `ciaddr` ile de işle, RELEASE paketlerini karşıla ve DECLINE adreslerini geçici karantinaya al.
- [x] Aynı istemci için yinelenen etkin IP kiralarını önle; süresi dolan kiraları temizle.
- [ ] Telefon IP ve gateway bilgileriyle gerçek cihaz testini tamamla.

**Şu anki bulgu:** Telefon Wi-Fi erişim noktasına bağlanabiliyor. DHCP ile IP alıp almadığı henüz doğrulanmadı.

### 2. HTTP web paneline erişim

- [x] HTTP sunucusunun başlatılma, TCP bind/listen ve bağlantı kabulü aşamalarına tanı günlükleri ekle.
- [ ] `http://192.168.4.1/` adresine telefondan erişim sorununu gerçek cihazda yeniden üret ve kök nedeni doğrula.
- [x] HTTP istek tamponunu 1536 bayta çıkar; başlık, Content-Length, gövde ve pbuf kopyalama sınırlarını doğrula.
- [x] Transfer-Encoding ve yinelenen/çelişkili başlıkları reddet; URLSearchParams tarafından gönderilen UTF-8 charset biçimini kabul et.
- [x] Web komutlarını izin listesiyle doğrula ve USB/Web ortak komut kuyruğunu kritik bölümle koru.
- [x] HTTP yanıtları için lwIP bellek havuzunu artır; TCP başlatma hatalarında PCB kaynaklarını temizle.
- [x] TCP listener backlog özelliğini etkinleştir ve her kabul edilen bağlantıda backlog sayacını güncelle.
- [ ] Panelin durum ve komut API uç noktalarını gerçek cihazda test et.
- [x] İkinci panel parolasını kaldır; erişimi WPA2 korumalı AP ağıyla sınırla ve cross-site form gönderimlerine karşı özel istek başlığı doğrula.

**Şu anki bulgu:** Önceki firmware ile telefon ağa bağlanabiliyor fakat panel açılmıyordu. Son kod düzeltmeleri henüz Pico W üzerinde denenmediği için yeni durum bilinmiyor.

### 3. Wi-Fi + BLE birlikte çalışma

- [ ] Wi-Fi AP ve BLE HID aynı anda çalışırken bağlantı kararlılığını test et.
- [ ] Web panelinden gönderilen komutların ortak BLE HID kuyruğuna ulaştığını doğrula.
- [ ] Wi-Fi trafiği altında BLE gecikmesi, kopma ve yeniden bağlanmayı test et.
- [ ] Uzun süreli donanım testi yap.

**Şu anki bulgu:** Henüz gerçek Pico W üzerinde doğrulanmadı.

### 4. Türkçe Q klavye desteği

- [x] USB ve web girdilerinde UTF-8 metin alımını destekle.
- [x] Türkçe Q fiziksel tuş eşlemelerini ve büyük/küçük Türkçe karakterleri ekle.
- [x] Temel ASCII karakterlerini Türkçe Q düzenine göre eşle.
- [x] USB ve web yollarında ortak firmware eşlemesini kullan.

**Şu anki bulgu:** Kod desteği eklendi; gerçek Pico W ve hedef bilgisayarda kullanıcı testi bekleniyor.

## Geliştirme ve birleştirme kuralı

- Bu işler yalnızca `fix/wifi-web-panel-and-hardware-validation` dalında geliştirilecek.
- `main` dalındaki çalışan USB CDC ve BLE HID davranışı gereksiz yere değiştirilmeyecek.
- Her düzeltmede firmware derlemesi ve ilgili otomatik testler çalıştırılacak.
- Wi-Fi/DHCP/HTTP ve Wi-Fi + BLE eşzamanlılığı için CI başarısı yeterli sayılmayacak; gerçek Pico W üzerinde test gereklidir.
- Bütün açık işler çözüldükten ve donanım testleri kullanıcı tarafından doğrulandıktan sonra dal `main` ile birleştirilecek.

## İlgili GitHub Issues

- DHCP/AP yapılandırması: [Issue #1](https://github.com/Praxis1071/pico-w-ble-hid/issues/1)
- HTTP web paneli: [Issue #2](https://github.com/Praxis1071/pico-w-ble-hid/issues/2)
- Wi-Fi + BLE eşzamanlılığı: [Issue #3](https://github.com/Praxis1071/pico-w-ble-hid/issues/3)
- Türkçe ve uluslararası klavye: [Issue #4](https://github.com/Praxis1071/pico-w-ble-hid/issues/4)

> Issue numaraları oluşturma sırasına göre atanır; bağlantılar GitHub tarafından verilen gerçek numaralarla güncellenmelidir.
