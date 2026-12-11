# Wi-Fi AP ve web paneli teknik inceleme

Tarih: 2026-12-11  
İncelenen dal: `fix/wifi-web-panel-and-hardware-validation`

## Kapsam ve sonuç

Pico W erişim noktası yayınlanıyor; ancak telefondan web paneline erişilemiyor. Telefonun DHCP adresi ve ağ geçidi henüz alınmadığı için tek bir donanım kök nedeni kesinleştirilemez. Kod incelemesi iki somut hata riski ve birkaç tanılama eksikliği ortaya çıkardı.

Bu rapor, kod incelemesinde doğrulanan kusurları donanımda henüz kanıtlanmamış kök nedenlerden ayırır.

## Bulgular

### 1. DHCP başlatma hataları sessizce yutuluyordu

`dhcp_server_init()` UDP PCB oluşturma başarısızlığında sessizce dönüyor, `udp_bind()` sonucu kontrol edilmiyordu. Çağıran HTTP/AP başlatma kodu DHCP'nin gerçekten hazır olup olmadığını öğrenemiyordu. Böylece AP yayında olsa bile DHCP servisi çalışmıyor olabilirdi.

**Düzeltme:** DHCP başlatma artık başarı/başarısızlık döndürüyor; UDP PCB oluşturma ve bind hataları kontrol ediliyor, hata durumunda kaynak temizleniyor ve firmware başlatması başarısız sayılıyor.

### 2. DHCP seçenek ayrıştırıcısı gerçek paket uzunluğuna bağlı değildi

Önceki kod sabit 308 baytlık seçenek alanını tarıyor ve paketten kopyalanmamış belleği okuyabiliyordu. DHCP seçenek uzunlukları ve seçenek bitiş işareti için yeterli sınır kontrolü yoktu. Ayrıca DHCP magic cookie ve mesaj türü uzunluğu doğrulanmıyordu.

**Düzeltme:** Paket boyutu doğrulanıyor, mesaj sıfırlanarak yalnızca gelen baytlar kopyalanıyor, magic cookie kontrol ediliyor ve seçenek araması yalnızca pakette mevcut seçenek baytları içinde yapılıyor. İstenen IP seçeneği de uzunluk ve adres bakımından doğrulanıyor.

### 3. HTTP istek tamponu mobil tarayıcılar için çok küçüktü

HTTP isteği için yalnızca 640 bayt ayrılmıştı. Mobil tarayıcıların User-Agent, Accept ve Sec-Fetch gibi başlıkları bu sınırı aşarsa sunucu isteği 413 ile reddediyordu. Bu, panelin hiç açılmaması için somut ve makul bir açıklamadır; fakat gerçek telefondan alınmış istek/log olmadan geçmişteki arızanın kesin nedeni olduğu söylenemez.

**Düzeltme:** İstek tamponu 1536 bayta çıkarıldı; sınır ve kopyalama kontrolleri güvenli hale getirildi, istek kabulü ve büyük istek reddi için seri tanılama mesajları eklendi.

### 4. HTTP sunucusu tek eşzamanlı istemciyle sınırlı

Sunucu aynı anda yalnızca bir istemci kabul ediyor; başka bağlantı gelirse bağlantıyı abort ediyor. Bazı tarayıcılar sayfa, favicon veya diğer istekleri yakın zamanlı açabilir. Bu tasarım kısıtı bağlantı kararlılığını etkileyebilir; ilk sayfa isteğinin neden başarısız olduğunu tek başına kanıtlamaz.

**Durum:** Bu değişiklik setinde tek istemci mimarisi korunuyor. Öncelik DHCP ve temel sayfa isteğini güvenilir hale getirmek. Gerekirse sonraki adımda sınırlı istemci havuzu eklenebilir.

### 5. Bilinen lwIP DHCP yapılandırma hatası bu projeye doğrudan uygulanmıyor

Raspberry Pi Pico örnekleriyle ilgili bir upstream issue, `LWIP_DHCP=0` yapılandırmasında DHCPDISCOVER paketinin lwIP tarafından uygulamaya ulaşmadan düşürülebilmesini anlatıyor. Bu projede `firmware/lwipopts.h` açıkça `LWIP_DHCP=1` tanımladığı için söz konusu özel hata mevcut yapılandırmanın açıklaması değildir.

### 6. HTTP gövdesi, kimlik doğrulama ve ortak komut kuyruğu

Önceki HTTP katmanı istek başlıklarını genel metin aramasıyla buluyor, `Content-Length` değerini `atoi()` ile yorumluyor ve form gövdesini uzunluk sınırı olmadan tarıyordu. Ayrıca `URLSearchParams` kullanan tarayıcıların gönderebildiği `charset=UTF-8` parametresi tam içerik türü eşleşmesiyle reddedilebilirdi. Web ve USB girişleri ortak komut kuyruğuna yazarken açık bir kilit de yoktu.

**Düzeltme:** Başlık adları satır sınırlarında ve büyük/küçük harften bağımsız ayrıştırılıyor; yinelenen Content-Length/Content-Type başlıkları reddediliyor. Panel parolası kaldırıldı; POST API yalnızca yerel panelin gönderdiği özel `X-Pico-Request` başlığını kabul eder. Content-Length yalnızca rakamlardan okunuyor, Transfer-Encoding reddediliyor, gövde uzunluğu tam eşleşmeli ve form kod çözümü gövde sınırları içinde yapılıyor. `application/x-www-form-urlencoded` için isteğe bağlı UTF-8 charset destekleniyor. Tuş isimleri izin listesiyle kontrol ediliyor; ortak komut posta kutusu kritik bölümle korunuyor. TCP gönderim belleği artırıldı, başarısız TCP kurulumlarında PCB temizliği yapılıyor. Listener backlog etkinleştirildi ve kabul edilen her bağlantıda backlog sayacı güncelleniyor.

### 7. DHCP kiralama yaşam döngüsü

Önceki ek düzeltmelerden sonra da aktif bir istemcinin DISCOVER paketi mevcut kirayı yanlışlıkla kısa teklif süresine indirebilirdi. Aynı istemci farklı bir adres talep ettiğinde ikinci etkin kira da oluşabilirdi. DECLINE mesajında adresin hemen tekrar dağıtılması riski vardı.

**Düzeltme:** Mevcut kira süresi korunuyor, istemci başına tek etkin kira tutuluyor ve DECLINE edilen adres 10 dakika karantinaya alınıyor. Yeni teklifler 60 saniye süreyle ayrılıyor.

## Henüz donanımda doğrulanması gerekenler

- Telefonun AP'den `192.168.4.16–192.168.4.23` aralığında IP alması ve gateway olarak `192.168.4.1` göstermesi.
- `http://192.168.4.1/` sayfasının telefondan açılması.
- İkinci parola istemeyen yerel panel, durum API'si ve kullanıcı tarafından tetiklenen HID komutları. WPA2 parolası ağa erişimi korur; ağa bağlanan istemciler panel komutlarına erişebilir.
- Wi-Fi AP ve BLE HID'in eşzamanlı ve uzun süreli çalışması.

DHCP adresi alınmıyorsa DHCP logları; adres ve gateway doğruysa HTTP accept/request logları izlenmelidir. CI derlemesi gerçek radyo, DHCP istemcisi veya mobil tarayıcı davranışını doğrulamaz.

## Kaynaklar

- Raspberry Pi Pico SDK ağ mimarisi: https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html
- Resmî Pico AP örneği: https://github.com/raspberrypi/pico-examples/tree/master/pico_w/wifi/access_point
- Pico örneklerinde DHCP ile ilgili upstream issue: https://github.com/raspberrypi/pico-examples/issues/783
- lwIP `pbuf_copy_partial` API'si: https://www.nongnu.org/lwip/2_1_x/group__pbuf.html
- lwIP raw TCP API: https://www.nongnu.org/lwip/2_1_x/group__tcp__raw.html
