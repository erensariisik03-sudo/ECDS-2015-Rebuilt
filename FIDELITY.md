# Kontrol ve his önceliği — 0.4.0

Kabul ölçütü, mümkün olduğunca çok menü/görev/multiplayer özelliği bitirmek değil,
orijinal oyunun giriş tepkisini, kamera davranışını ve araç hareketini korumaktır.
Görseller yerleşim ve kadraj referansıdır; tek başına fizik ölçümü değildir.
2015 görseli ile sağlanan 4.17.6 APK'nın farklı sürümler olduğu da dikkate alınmalıdır.

## Orijinal veriye dayanan parçalar

| Kaynak | Native karşılığı / durum |
| --- | --- |
| `GameLogic.Increment/DecrementGas`, fren ve direksiyon metotları | 0,075/0,1 sn; basma/bırakmada ilk adım hemen uygulanır |
| `GameLogic` el freni metotları | 0,085/0,1 sn |
| `CarMain.SendInput` | N/D/R ve freni bırakma kilidi; gaz/fren ayrı tutulur, birlikte basılabilir |
| `CarSteeringWheel` + serileştirilmiş `level1` bileşeni | 140 derece limit, 1000 derece/sn geri toplama; tek parmağa sahiplik verilir |
| `CarControl.CalculateSteerAngles` | İç/dış ön tekerlek için Ackermann ve ESP hız sınırı |
| `CarWheelFriction` | Orijinal 50+50 katsayı tablosu, eğim interpolasyonu ve Hermite tepe araması |
| `CarControl.ApplyTraction` | TC/ABS sınırları, ön/arka tahrik-fren dağılımı, arka el freni ve yuvarlanma komutu |
| `CarControl.FixedUpdate` | Aynı hava direnci kuvvet hesabı |
| `GameLogic.GetSpeed` | Gösterge fiziksel hızı ikiyle çarpar; bu davranış korunur |
| `GameLogic.Reset` | Mevcut x/z ve yaw korunur, y +3 m; hız sıfırlanmaz |
| `CarSound.Update` ve serileştirilmiş ses ayarları | 6 vites, 2000/5400/7600/9000 RPM, 13,6 aktarım oranı; ses perdesi/hacmi. Tekerlek dönüşü şimdilik gövde hızından tahmin edilir |
| `CamSmoothFollow` + `CarCameras` | 5 m mesafe, 1,7 m yükseklik; hız yönünü izleme, kare başına 0,1 açı/yükseklik interpolasyonu; üç sabit kamera dönüşümü |
| `Coche1` gövde / `AIMMobileCarPaint_MODE_B` | Özgün model; R metal, G plastik, B boya, A küp yansıma maskesi; basit native aydınlatmayla çizilir |
| `AIMMobile_DayNight_Terrain` | Ham UV ile RGBA katman maskesi, MainTex_ST ile dört gerçek zemin dokusu karışımı; ışık haritası yerine native aydınlatma |
| Unity `Mobile-Diffuse` ve `AIMMobile_DayNight` | Kaynak shader'ın kullanmadığı `_Color` malzeme alanı uygulanmaz; önceki yanlış renk çarpımı düzeltildi |

Ayarların kaynağı ve path ID bilgisi `assets/original_tuning.json` içindedir.
Üretilmiş `src/original_tuning.hpp` elle ayarlanmamalıdır. Fizik adımı APK'daki
`TimeManager.Fixed Timestep` gibi 0,02 saniyedir.

## Üç boyutlu fizik köprüsü ve kalan farklar

`src/physics.cpp` Bullet kullanır: dinamik kütle/atalet, yerçekimi, dört bağımsız
tekerlek teması, yay/damper, zemin üzerinde lastik kuvvetleri, gövde pitch/roll/yaw,
havalanma ve üç boyutlu temas darbesi. Araç yaw'ı artık kinematik atanmaz.
Dış simülasyon adımı 0,02 sn; temas/süspansiyon alt adımı 0,005 sn'dir.

Kaynak kütle, COM, tekerlek konumları/yarıçapları, yay/damper, kontrol komutları,
Ackermann, TC/ABS komut sınırları ve drag kullanılır. Bullet yay katsayıları kaynak
değerlerinin köşe kütlesine bölünmesiyle çevrilir; yay ön yükü düz zeminde sürüş
konumunu koruyacak biçimde ayarlanır. Gövde çarpışması yaklaşık kutudur
(0,93 × 0,34 × 2,15 m yarı boyut); kaynak detaylı collision mesh'i değildir.

**Bu PhysX WheelCollider eşdeğerliği değildir.** Bullet ray tekerleği, lastik
sürtünmesi, fren impulsu, süspansiyon ön yükü ve atalet farklıdır. Kaynak
CarWheelFriction tabloları/komutları kullanılsa da tam PhysX kayma eğrisi, tekerlek
ataleti/kilitlenme/patinaj, antiroll bar ve özgün lastik yük tepkisi korunmuş
sayılmaz. El freni arka tekerlek frenine ve yanal tutunmaya etki eder. Tam sürüş
benzerliği ancak aynı parkurda hızlanma, fren, dönüş ve süspansiyon karşılaştırmasıyla
ölçülebilir; bu sürüm için telefonda bu ölçüm yapılmadı.

## Hasar

Kaynak CarDamage ayarları çıkarıldı: 2,5 m/s alt sınır, 0,4 m etki yarıçapı,
0,2 m azami vertex kayması, kaynak multiplier/noise ve onarım hızı kullanılır.
Her fizik alt adımında temas öncesi hız ve temas impulsu yakalanır; darbe gövdenin
local koordinatına çevrilir. Etki merkezine uzaklığa göre vertex yer değiştirir,
normal vektörleri yeniden hesaplanır ve GPU gövde tamponu güncellenir.
Settings → REPAIR CAR kaynak hızına göre gövdeyi geri toplar.

Farklar: temas kuvveti Bullet impulsundan yaklaşık çıkarılır; rasgele gürültü
tekrarlanabilir native hash kullanır. Son 16 darbe tutulur. Gövde görsel olarak
bükülür, fizik collision kutusu bükülmez; node/tekerlek kopması ve parça açısı
hasarı aktarılmadı. Direkler/tabelalar çarpışmada gövdeyi durdurur/iter; devrilme,
kırılma veya serbest hareket eden prop sistemi bulunmaz.

## Dünya aktarımı

| Dosya | Bölge |
| --- | --- |
| `level1` | Kalıcı sahnedeki üç bölgeyi bağlayan tünel/yol grupları |
| `level8` | Şehir ana sahnesi |
| `level23..26` | Şehir alt bölgeleri 0..3 |
| `level4` | Havaalanı ana sahnesi |
| `level5..7` | Havaalanı alt bölgeleri 0..2 |
| `level14` | Orman ana sahnesi |

11 sahne aynı koordinatlarla birleştirilir. `level9` alternatif şehir kopyası
üst üste eklenmez. Ana sahne `level1` ile tüneller eklenirken UI/görev simgeleri
harita geometrisi olarak aktarılmaz. Gündüzde kapalı ışık flare'leri çizilmez.
LOD0 korunur; statik birleşik mesh'lere dünya dönüşümü ikinci kez uygulanmaz.

Harita aktarıldı diye tüm yolların eksiksiz doğrulandığı varsayılmamalı:
8 havaalanı duvarının kaynak collision mesh'inde okunabilir vertex yok ve
atlanıyor; adları `asset_manifest.json` uyarılarındadır. Sphere/capsule collider
şekilleri bu sürümde statik üçgenlere çevrilir; dünya toplamı 250.320 üçgendir. Trial/Radar/Crashable görev sahneleri dahil değil.
Alt bölgeler şu an hep bellekte; orijinal LevelZone yükle/boşalt davranışı yok.
NPC'ler ilk şehir rotalarını kullanır; orijinal trafik ve kavşak mantığı değildir.

## Görsel/ses farkları

0.4.0, orijinal NGUI atlasından seçilmiş sprite görsellerini kullanır. Menü/garaj
sahneleri de orijinal veriden alınır; yerleşim ve etkileşim native olarak yeniden
yazılmıştır. Tüm NGUI uygulaması veya tüm garaj işlevleri aktarılmış değildir.
Eski ışık haritaları, tüm shader varyantları, gerçek zamanlı gölge, duman,
tekerlek izi, dinamik spoiler, tüm ses katmanları ve gece geçişi eksik.
Motorun gerçek örneği kullanılır; sürtünme, turbo ve çevre sesleri eklenmedi.
Dış kameranın kaynak layer maskesinde olmayan layer 17 kokpit ayrı tutulur.
Gri yol tıkanıklığı yapan `_Collider` çizimleri ve yalnızca gölge yardımcıları
çizilmez; fizik temasları korunur. Alpha atlası artık transparan çizilir ve
z tamponuna opak yazılmaz. Tüm havaalanı yüzeyleri tamamlanmış sayılmaz.
Gökyüzünün özgün 256 px yüzleri 1024 px Lanczos ile büyütülüp mipmap/linear
filtrelenir; bu yeni HD detay üretmez. Özgün Fifth_Street_Parade_Jam müziği
24 kHz mono PCM olarak motor sesiyle karıştırılır (kaynak tam parça, yaklaşık 96 sn).
Müzik döngüye alınır; ayarlardan kapatılabilir. Eğim kontrolünün eksen/işaret tepkisi cihazda
kontrol edilmelidir. LAN tahmini, dokunma yaşam döngüsü ve ses karışımı da
gerçek cihazlarda karşılaştırılmayı bekler.

## Doğrulama ve sonraki ölçümler

Otomatik kontroller: pedal adım zamanlaması, geri vites için bırakma kuralı,
Ackermann simetrisi/ESP sınırı, sürtünme tablosu, TC/ABS komutları, hız göstergesi,
yuvarlanma/hava direnci, direksiyon jesti, RPM/vites; ayrıca gerçek varlık okuma,
zemin/duvar, iki istemcili LAN ve kötü biçimli paket/bağlantı kopması.
Masaüstü EGL testinde aynı C++ çizici şehir, havaalanı, orman ve kamera modlarını çizer.

Cihazda gerekli karşılaştırmalar: 1) aynı araçla 0–100 ve gaz bırakma,
2) düz yolda tam sağ/sola basma/bırakma, 3) 50/100 gösterge hızında dönüş çapı,
4) fren duruş mesafesi ve tekrar basarak geri vites, 5) el freni kayması,
6) kaldırım/rampa, tekerlek teması ve takla, 7) kamera gecikmesi/kadraj.
Orijinal ve native aynı rota, cihaz, FPS, kontrol modu ve ABS/TC/ESP ayarlarında
kaydedilmeli. Bu karşılaştırma yapılmadan “aynı hissiyat” tamamlandı sayılmaz.

## LAN sınırı

Multiplayer bu sürümün önceliği değildir. Önceki sürüm 3 protokolü korunur;
oda/boya/konum paylaşılır, yeni tam 3D gövde dönüşümü, süspansiyon ve ezilmeler
henüz ağda çoğaltılmaz. Çevrimiçi fizik uyumu iddia edilmez. Karşılaştırma
çalışmalarını önce tek oyuncuda yapmak gerekir.
