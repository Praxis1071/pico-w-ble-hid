# Otomatik HID davranışı

## Tetikleme koşulu

Otomatik tuş dizisi yalnızca şu koşulların tamamı sağlandığında başlar. HID kanalı hazır olduktan sonra bilgisayar kullanıcısının doğru pencereye geçebilmesi için 5 saniyelik kısa bir bekleme uygulanır:

1. Bilgisayar BLE bağlantısı kurar.
2. BLE güvenlik eşleştirmesi/encryption tamamlanır.
3. Bilgisayar HID input report bildirimlerine abone olur.
4. HID kanalı hazır olduktan sonra 5 saniyelik pencere geçişi süresi tamamlanır.

Yalnızca BLE bağlantısının kurulması, HID raporları göndermek için yeterli kabul edilmez.

## Sabit demo

İlk sürümde değiştirilebilir uzaktan makro veya komut kanalı bulunmaz. Gömülü test dizisi:

1. `Ctrl+L`
2. `example.com`
3. `Enter`

Bu, aktif tarayıcıda adres çubuğuna zararsız bir alan adı yazma testidir. Shell, terminal komutu, kimlik bilgisi, dosya erişimi veya ayrıcalık yükseltme adımı içermez.

## Yeniden bağlantı

Bağlantı kesildiğinde timer durumu temizlenir ve BLE reklamı yeniden başlatılır. Yeniden bağlantıda şifreleme ve HID aboneliği tekrar doğrulanır; sabit test dizisi bir kez yeniden çalışır.

## Değişiklik politikası

Yeni otomasyon örnekleri yalnızca açıkça yetkilendirilmiş test bilgisayarında, görünür ve zararsız etkileşimler olacak şekilde eklenmelidir.
