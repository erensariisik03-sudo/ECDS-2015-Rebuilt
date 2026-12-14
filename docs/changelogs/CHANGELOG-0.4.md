# 0.4.0 — sürüş, yol ve hasar

Bu paket tek oyunculu özgün deneyime odaklanır. Reklam/Billing SDK yoktur.
Unity editörü ve Unity çalışma zamanı gerekmez; ARM64 C++17/GLES3 uygulamasıdır.

## Değişiklikler

- Önceki düzlemsel yaw/zemin fiziği yerine Bullet dinamik gövde, dört tekerlek
  ray teması ve yay/damper. Yerçekimi, havalanma, pitch/roll ve gövde çarpışması.
- Kaynak sürüş komutları, kütle/COM/tekerlek ayarları ve kamera korunur.
  Spring/damper/lastik köprüsü yaklaşık; PhysX ile eşitliği kanıtlanmadı.
- Sphere ve capsule collider aktarımı; toplam 250.320 statik temas üçgeni.
  Direk/tabela temasları devrede; prop kırılma/devrilme sistemi henüz yok.
- Darbe temasına göre gövde vertex deformasyonu, normal güncelleme ve onarım.
  Kaynak yarıçap/azami kayma kullanılır; fizik kutusu ve tekerlekler bükülmez.
- Yol helper/collider ve yalnızca gölge modelleri çizimden çıkarılır; dokulu
  özgün yol/tünel geometri korunur. Particle-alpha atlası doğru alpha ile çizilir.
- Dış kameradaki kokpit katmanı ayrılır; araç üstündeki siyah çıkıntı giderilir.
- Özgün Fifth_Street_Parade_Jam müziği; MUSIC ON/OFF ayarı.
- Özgün gökyüzüne Lanczos büyütme + mipmap filtreleme. Kaynak düşük çözünürlük
  sınırı devam eder; gerçek yeni HD doku değildir.

## Doğrulama

Host CMake/CTest: 5/5 grup geçti (kontrol, dokunma/olay döngüsü, LAN, sürüş,
rijit gövde/hasar). Fizik kontrolleri: dört temasla denge, gazla ivmelenme,
temasla yaw/roll, havada direksiyonun döndürmemesi, ince engelde durma,
darbe kaydı, vertex ezilme sınırı ve onarım. Test sahnesi ince direği temsil
eder; haritadaki her bir tabelanın cihazda ayrı çarpılması test edilmedi.

Gerçek C++ çizici masaüstü GLES üzerinde görüntülendi. Havaalanı/orman bağlantı
koordinatı (-230, -0,9, 880), yaw π üzerinden eski/yeni dünya verisiyle aynı
kadraj alındı: gri helper duvarlar ve bozuk alpha bitkiler eski veride yeniden
üretildi; yeni veride dokulu duvar ve transparan atlas doğrulandı. Kokpit çıkıntısı
aynı karşılaştırmada giderildi. Fizik testi gerçek araç mesh'inde de deformasyonu
doğrular. ARM64 APK derlemesi,
v2/v3 imza ve 16 KB yükleme/ZIP hizalaması kontrol edildi.
Android cihaz çalışma/performance testi ve GitHub uzak workflow çalıştırması
yapılmadı. Telefon sürüş hissi henüz orijinal oyunla sayısal olarak kıyaslanmadı.

Özgün 4.17.6 APK verileri referanstır; 2015 ekran görüntüleri aynı sürüm değildir.
Açık farklar ve sonraki çalışma kapsamı FIDELITY.md içindedir.
