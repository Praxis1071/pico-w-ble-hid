# Güvenlik ve Kullanım Sınırları

## Eşleştirme ve otomatik çalışma

Bu projenin tasarımında bilgisayar kullanıcısı ilk eşleştirmeyi kendisi yapar. BLE bağlantısı kurulduktan sonra HID işlevi ve proje içinde tanımlanmış otomatik test tuş dizisi ayrıca bir bilgisayar onayı beklemeden çalışır. Bu, projenin bilinçli ve temel davranışıdır.

Bu nedenle cihaz yalnızca sahibinin kontrolündeki veya test için açıkça yetkilendirilmiş bilgisayarlarda eşleştirilmelidir.

## Güvenli varsayılanlar

- Örnek otomasyonlar zararsız test işlemleriyle sınırlı olmalıdır.
- Otomatik gönderilen tuş dizisi kaynak kodunda açıkça görülebilir ve düzenlenebilir olmalıdır.
- Gizli, şifrelenmiş veya kullanıcıdan saklanan tuş yükleri eklenmemelidir.
- Kimlik bilgisi, parola veya özel veri toplama işlevi bulunmamalıdır.
- İzinsiz komut çalıştırma, güvenlik önlemlerini aşma veya üçüncü taraf sistemleri kontrol etme amacı desteklenmez.
- Testler yalnızca yetkili test bilgisayarında yapılmalıdır.

## Örnek test

Tarayıcı adres çubuğunu açmak, sabit ve zararsız bir test URL'si yazmak ve Enter göndermek, kullanıcının kendi bilgisayarında doğrulanabilecek örnek bir otomasyondur.

## Sorumlu kullanım

BLE HID, bilgisayara klavye girdisi gönderebildiğinden güçlü bir arayüzdür. Cihazın otomatik davranışı kullanıcıya açıkça belgelenmeli; proje, beklenmedik veya gizli kullanım izlenimi yaratmamalıdır.
