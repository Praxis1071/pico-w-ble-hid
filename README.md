# Pico W BLE HID

Raspberry Pi Pico W'yi Bluetooth Low Energy üzerinden bilgisayara bağlanan, standart **BLE HID klavye** olarak çalıştırmayı amaçlayan açık kaynaklı proje.

> Projenin hedefi USB HID değil, doğrudan BLE HID (HID over GATT Profile / HOGP) klavye davranışıdır.

## Amaç

Pico W, BLE üzerinden klavye olarak görünür. Kullanıcı bilgisayarında cihazı bir kez seçip eşleştirir. Bilgisayar Pico W'ye BLE bağlantısı kurduğunda cihaz otomatik olarak HID klavye işlevini etkinleştirir. Tanımlanmış otomatik tuş dizisi, bağlantı kurulduğunda ek bir bilgisayar onayı veya başlatma komutu beklemeden gönderilebilir.

Örnek test senaryosu: eşleştirilmiş test bilgisayarında tarayıcı adres çubuğunu açmak, önceden belirlenmiş bir URL yazmak ve Enter göndermek.

## Hedef davranış

1. Pico W açılır ve BLE HID Keyboard servisini sunar.
2. Bilgisayarın Bluetooth cihaz listesinde klavye olarak keşfedilebilir.
3. Kullanıcı ilk eşleştirmeyi bilgisayarından gerçekleştirir.
4. Bilgisayar BLE bağlantısı kurduğunda HID klavye işlevi otomatik etkinleşir.
5. Projede yapılandırılan tuş dizisi, bağlantı sonrası otomatik gönderilir.
6. Bağlantı kesilip yeniden kurulduğunda otomatik bağlantı davranışı yeniden uygulanır.

Eşleştirme, bilgisayar sahibinin ilk kez verdiği onaydır. Eşleştirmeden sonra hedeflenen otomasyon için ayrıca bir onay penceresi veya bilgisayarda manuel başlatma adımı bulunmaz.

## Donanım ve yazılım hedefleri

- **Donanım:** Raspberry Pi Pico W (RP2040 + kablosuz modül).
- **Kablosuz bağlantı:** Bluetooth Low Energy.
- **Profil:** HID over GATT Profile (HOGP).
- **Cihaz rolü:** BLE peripheral / HID keyboard.
- **İlk hedef işletim sistemi:** Linux (özellikle CachyOS).
- **Diğer hedefler:** BLE HID desteği olan Windows ve diğer işletim sistemleri.
- **Tercih edilen geliştirme deneyimi:** Pico'ya dosya kopyalayarak kurulabilen MicroPython çözümü.
- **USB HID:** Proje kapsamı dışındadır.

## Geliştirme ilkeleri

- Pico W üzerinde çalıştığı doğrulanmamış ESP32 kodu, uyumlu kabul edilmeyecek.
- Önce Pico W'nin MicroPython BLE API ve HID gereksinimleri doğrulanacak.
- Kullanıcı için mümkün olan en basit kurulum yolu tercih edilecek.
- Her özellik gerçek donanım üzerinde test edilmeden tamamlandı olarak işaretlenmeyecek.
- Gereksiz özellikler eklenmeyecek; öncelik kararlı BLE HID klavye işlevi.

## Güvenli kullanım sınırı

Otomatik tuş gönderimi, yalnızca kullanıcının sahibi olduğu veya test için açıkça yetkilendirildiği ve eşleştirdiği bilgisayarlarda kullanılmalıdır. Proje, gizli kullanım, izinsiz cihaz kontrolü, kimlik bilgisi toplama veya zararlı komut çalıştırma amacı taşımaz. Örnek tuş dizileri zararsız ve kullanıcı tarafından belirlenmiş test işlemleriyle sınırlı tutulur.

## Belgeler

- [Proje gereksinimleri](docs/PROJECT_REQUIREMENTS.md)
- [Teknik mimari ve araştırma](docs/TECHNICAL_DESIGN.md)
- [Güvenlik ve kullanım sınırları](docs/SAFETY.md)
- [Geliştirme yol haritası](docs/ROADMAP.md)
- [Kurulum (Linux / CachyOS)](docs/INSTALLATION.md)

## İlk kurulum (Linux / CachyOS)

İlk firmware kurulumu için depodaki script kullanılabilir:

```bash
chmod +x scripts/install.sh
./scripts/install.sh
```

Script BOOTSEL modundaki Pico W'ye resmî MicroPython firmware'ini yükler ve BLE API'sini kontrol eder. Ayrıntılar: [Kurulum belgesi](docs/INSTALLATION.md). HID uygulaması henüz hazır olmadığı için bu script şu an yalnızca firmware/BLE ön kontrolünü yapar.

## Geliştirme durumu

Bu depo başlangıç aşamasındadır. Pico W üzerinde doğrulanmış bir BLE HID uygulaması henüz mevcut değil. Donanım ve firmware uyumluluğu doğrulanmadan çalışan sürüm veya kurulum kolaylığı iddiasında bulunulmayacaktır.
