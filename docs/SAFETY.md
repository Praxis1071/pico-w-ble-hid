# Güvenlik ve Kullanım Sınırları

## Eşleştirme ve otomatik çalışma

Bilgisayar kullanıcısı ilk eşleştirmeyi Bluetooth ayarlarından kendisi onaylar. BLE bağlantısı kurulduktan sonra cihazın güvenli bağlantısı/şifrelemesi ve HID input report aboneliği tamamlanınca sabit test dizisi otomatik çalışır. Her bağlantıda ayrıca bilgisayarda başlatma komutu istenmez.

Pico W'de ekran veya fiziksel tuş takımı bulunmadığından cihaz Just Works eşleştirmesini onaylar; bilgisayar tarafındaki ilk eşleştirme onayı kullanıcıya aittir. Bonding anahtarları flash bellekte saklanır.

Cihaz yalnızca sahibinin kontrolündeki veya test için açıkça yetkilendirilmiş bilgisayarlarda eşleştirilmelidir.

## Güvenli varsayılanlar

- İlk otomasyon sabit ve zararsız tarayıcı testidir: Ctrl+L, example.com, Enter.
- Otomasyon kaynak kodunda açıkça görülebilir.
- Firmware uzaktan keyfi makro veya komut yükü kabul etmez.
- Shell/terminal komutu çalıştırma, kimlik bilgisi veya özel veri toplama işlevi bulunmaz.
- Gizli, şifrelenmiş veya kullanıcıdan saklanan tuş yükleri eklenmemelidir.
- İzinsiz komut çalıştırma, güvenlik önlemlerini aşma veya üçüncü taraf sistemleri kontrol etme amacı desteklenmez.
- Testler yalnızca yetkili test bilgisayarında yapılmalıdır.

## Örnek test

Aktif tarayıcı penceresinde adres çubuğunu açmak, example.com yazmak ve Enter göndermek, kullanıcının kendi bilgisayarında doğrulayabileceği ilk otomasyondur.

## Sorumlu kullanım

BLE HID, bilgisayara klavye girdisi gönderebildiğinden güçlü bir arayüzdür. Cihazın otomatik davranışı kullanıcıya açıkça belgelenmeli; proje yalnızca yetkili, görünür ve zararsız testler için kullanılmalıdır.
