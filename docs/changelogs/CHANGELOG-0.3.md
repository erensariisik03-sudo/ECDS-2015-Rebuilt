# 0.3.0 — dokunma, orijinal menü/garaj ve multiplayer oda

## Hareket etmeme hatası

0.2.0, `LOOPER_ID_USER` ivmeölçer olaylarını ALooper döngüsünden çıktıktan sonra
okuyordu. Okunmamış sensör FD'si hazır kaldığı için döngü tekrar aynı olayı
alabiliyor, simülasyon ve çizim güncellemesine dönemiyordu. Kullanıcının gördüğü
ilk görüntünün kalması ve hiçbir kontrolün tepki vermemesiyle tutarlı bir hatadır.
Cihaz logu alınmadığından kullanıcının cihazındaki tek neden olduğu iddia edilmez.

`event_pump.hpp` artık sensörü olay tesliminde boşaltır; her turda en çok 64 olay
işlenir. Ok/direksiyon modunda sensör gereksiz yere etkinleştirilmez.
Başlangıçta doğru ekran boyutu girilir. Yeni `TouchInput`, Android callback ile
aynı kod yolunda parmak kimliğini ve basılan düğmeyi yakalar; parmak kayınca gaz
kaybolmaz, farklı parmağı kaldırmak kalan gazı bırakmaz. CANCEL/fokus kaybı temizler.

## Açılış ve garaj

- Açılış `level0` içindeki orijinal menü/showroom geometrisini kullanır.
- Garaj `level2` içindeki orijinal atölye geometrisini kullanır.
- Kaynak kamera dönüşümleri/FOV ve araç yerleştirme noktaları çıkarılmıştır.
- Ana menü: Drive, Garage, Multiplayer, Settings.
- Harita seçimi: City, Airport, Forest; trafik açma/kapama; Drive.
- Garaj: mevcut ilk araç için beş ücretsiz boya rengi ve dönen araç önizlemesi.
- Boya, kontrol modu, bölge, trafik ve ABS/TC/ESP ayarları yerelde saklanır.

Bu, tüm orijinal araçların, yükseltmelerin ve özelleştirme parçalarının bitmiş
portu değildir. İlk araç korunur; başka araç seçimi ve performans modifikasyonu
henüz uygulanmadı. Orijinal sahne ve görseller kullanılır, menü yerleşimi native
olarak yeniden kurulmuştur; NGUI kodu çalıştırılmaz.

## Butonlar

`AtlasMenu`, `AtlasComun`, `AtlasCarsIcons_Extreme` içinden yalnızca kullanılan
kontrol/başlık görselleri seçildi. Gaz, fren, oklar, direksiyon, kamera,
el freni, sıfırlama, ayarlar ve ABS/TC/ESP orijinal sprite'ları kullanır.
Basma rengi görünür; hit alanları aynı düzen verisinden türetilir. Dairesel
butonların şeffaf köşeleri etkin değildir. ABS/TC/ESP durum yazısı da dokunulabilir.
NGUI `white_button` kenarları dokuz parçalı çizilir; köşeler uzun butonda gerilmez.

Promosyon/mağaza/ödeme/para simgeleri atlas beyaz listesine alınmadı.
Native APK reklam, Google Play Billing, hesap, mağaza veya satın alma SDK'sı,
DEX ya da C# DLL içermez. Hiçbir boya gerçek para veya reklam izleme gerektirmez.

## Multiplayer oda

Aynı Wi-Fi, IPv4/UDP 45444; host dahil en çok dört oyuncu. Host seçilen bölgede
oda açar. İstemci hostun IPv4 adresini girer. Oyuncu yuvaları anlık durumdan
çizilir. Oda beklerken gaz hareket üretmez; host START'a basınca `started` durumu
snapshot ile istemcilere gider ve Android uygulaması sürüş ekranına otomatik geçer.
Geç katılan oyuncu hostun bölgesine yakın doğar ve başlamış oturuma girer.
Garaj boya rengi oda/sürüşte diğer oyunculara iletilir.

Bu yerel ağ lobisidir. İnternet oda listesi, otomatik keşif, NAT geçişi, sohbet,
oyuncu adları veya hesap sistemi eklenmedi. Oyuncular PLAYER 1..4 olarak görünür.
Sürüm 3 protokolü önceki APK'larla uyumlu değildir; tüm cihazlar aynı sürüm olmalı.

## Test kapsamı

- Orijinal kontrol denklemleri ve mevcut sürüş/ağ kontrolleri.
- Yeni dokunma/sensör regresyonu: sürekli hazır sensör FD'si, 1536×709 dahil dört
  ekran boyutu, aynı anda gaz+direksiyon/gaz+fren, parmak kaldırma/kaydırma,
  dairesel hit alanı, direksiyon jesti; bu girişle gerçek şehirde araç ivmelenmesi.
- İki istemcili oda: yuvalar, beklerken hareketsizlik, host START yayını, boya,
  geç katılma ve odadan ayrılma.
- Aynı native GLES çizicisiyle menü, garaj, sürüş ve oda önizlemeleri.
- AArch64 derleme, APK imzası ve 16 KB ELF/ZIP hizalaması.

Android cihazda otomasyon veya iki fiziksel telefonla Wi-Fi denemesi yapılmadı.
Bu nedenle gerçek cihaz dokunması ve LAN gecikmesi yeniden sınanmalıdır.
Süspansiyon/drift/çarpışma eşdeğerliği hâlâ açık; `FIDELITY.md` ayrıntılarını korur.
