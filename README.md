# Pico W BLE HID

Raspberry Pi Pico W'yi **Bluetooth Low Energy (BLE) HID klavyeye** dönüştürür. Bilgisayar cihazı Bluetooth listesinde klavye olarak görür; sen eşleştirip bağlandıktan sonra sabit test tuş dizisi otomatik gönderilir.

> USB klavye değildir. Klavye bağlantısı BLE üzerinden kurulur.

## Nasıl çalışır?

1. Pico W açılır ve `PicoW BLE Keyboard` adıyla BLE klavye reklamı yayınlar.
2. Bilgisayarında Bluetooth cihazları arasında görünür.
3. Cihazı sen seçer ve ilk eşleştirmeyi onaylarsın.
4. BLE bağlantısı ve HID kanalı hazır olduğunda 5 saniye bekler.
5. Aktif pencerede `Ctrl+L`, `example.com`, `Enter` tuşlarını gönderir.
6. Bağlantı kesilirse yeniden reklam yayınlar. Tekrar bağlandığında test dizisi yeniden çalışır.

İlk eşleştirme kullanıcı onayı gerektirir. Sonraki bağlantılarda tekrar eşleştirme veya manuel başlatma beklenmez.

## Gerekenler

- Raspberry Pi Pico W
- Veri aktarımını destekleyen USB kablosu
- CachyOS / Arch Linux ve internet bağlantısı

Kurulum scripti eksik derleme araçlarını kontrol eder ve Arch tabanlı sistemlerde gerekli paketleri kurmak için senden onay ister. Pico SDK v2.3.1'i indirir, firmware'i derler ve cihaza yükler.

## 1. Pico W'yi BOOTSEL moduna al

<ol>
<li>Pico W'nin USB kablosunu bilgisayardan çıkar.</li>
<li>Pico W üzerindeki <b>BOOTSEL</b> düğmesine basılı tut.</li>
<li>Düğmeyi bırakmadan USB kablosunu bilgisayara tak.</li>
<li>Bilgisayarda <code>RPI-RP2</code> adlı taşınabilir sürücü göründüğünde BOOTSEL düğmesini bırak.</li>
</ol>

Bu işlem Pico W'yi firmware yüklemeye hazır hale getirir. Sürücü görünmüyorsa USB kablonun veri aktarabildiğinden emin ol ve adımları tekrarla.

## 2. Depoyu indir ve kur

Terminalde sırayla çalıştır:

```bash
git clone https://github.com/Praxis1071/pico-w-ble-hid.git
cd pico-w-ble-hid
bash scripts/install.sh
```

Script çalışırken Pico W BOOTSEL modunda ve bilgisayara bağlı kalmalı. Gerekli paketlerin kurulması sorulursa onay ver.

Script otomatik olarak:
- Pico SDK v2.3.1 ve gerekli alt modülleri indirir.
- Firmware'i derler.
- Oluşan UF2 dosyasını `RPI-RP2` sürücüsüne kopyalar.
- Pico W'nin yeniden başlamasını sağlar.

İlk derleme internet hızına ve bilgisayarına bağlı olarak biraz sürebilir. SDK ve derleme dosyaları `~/.cache/pico-w-ble-hid/` altında saklanır.

## 3. Bluetooth ile bağlan

1. Pico W yeniden başladıktan sonra bilgisayarının Bluetooth ayarlarını aç.
2. Cihaz listesinden **PicoW BLE Keyboard** öğesini bul.
3. İlk eşleştirme isteğini bilgisayarından onayla.
4. Bağlantı kurulduğunda HID kanalı hazır olur ve test tuşları otomatik gönderilir.

İlk bağlantıda demo o sırada aktif olan pencereye gidebilir. Kontrollü deneme için eşleştirmeden sonra bağlantıyı kes, tarayıcıyı öne getir ve Pico W'ye yeniden bağlan. Yaklaşık 5 saniye sonra `example.com` açılmalıdır.

## Sorun giderme

- **`RPI-RP2` görünmüyor:** BOOTSEL adımlarını tekrarla ve veri kablosu kullan.
- **Script cihazı bulamıyor:** Pico W'nin BOOTSEL modunda olduğunu ve sürücünün dosya yöneticisinde göründüğünü kontrol et.
- **Derleme başarısız:** Terminaldeki hata çıktısını sakla ve destek isterken tamamını paylaş.
- **Bluetooth listesinde görünmüyor:** Pico W'nin yükleme sonrası yeniden başladığını kontrol et.

## Test durumu

Firmware GitHub Actions üzerinde başarıyla derlenmiştir. Gerçek Pico W üzerinde BLE keşfi, eşleştirme, kalıcı bonding, HID tuşları ve yeniden bağlantı testleri henüz tamamlanmamıştır. Test adımları: [Donanım testleri](docs/TESTING.md).

## Güvenli kullanım

Yalnızca kendi bilgisayarında veya test için açıkça yetkilendirildiğin cihazlarda kullan. Firmware'in otomatik tuş dizisi sabit ve görünür bir tarayıcı testidir; uzaktan keyfi komut veya makro kabul etmez.

## Depo yapısı

- `firmware/` — Pico W BLE HID firmware kaynakları.
- `scripts/install.sh` — derleme ve yükleme scripti.
- `tests/` — kaynak kontrolleri.
- `.github/workflows/` — otomatik derleme kontrolü.
- `docs/TESTING.md` — donanım test adımları.

Lisans: GPL-3.0.