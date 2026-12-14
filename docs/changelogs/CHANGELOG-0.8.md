# Extreme Native 0.8.0 Changelog

## Tüm 26 Oynanabilir Araç + 7 Gerçek Orijinal NPC Trafik Aracı
- `assets.zip` içindeki tüm 26 oynanabilir araç (`Coche1..Coche48`: Reventin, Buggy, Homer SUV, X-SUV, LaFerroti, Nisun GTR, Tungsten, Baylon, Buhaira, Hurraca, Traptor, Piper, Masting, Aligera, Camaron, Limpeza, Meven, Recho, Treseteta, Quattro, Grumerati, Porfist, Proteus, Skimal, Zacab, Sorvete) çıkarıldı ve bellek dostu anlık (lazy-load) yükleme sistemi eklendi.
- **Ana Menüden Araç & Renk Seçimi**: Ana menüdeki (Home) `< PREV` / `NEXT >` ve boya renk butonları ile oyuna girmeden doğrudan araç ve renk seçilebilir.
- **Harita İçi Garaj Girişleri**: Şehirdeki orijinal iki Garaj girişine (`(-325.4, 0.5, 182.6)` ve `(163.5, 0.5, 413.0)`) sürerek girdiğinde kepenk sesiyle doğrudan Garaj açılır; `DRIVE`/`BACK` ile şehre kaldığın yerden dönersin.
- **Gerçek Orijinal NPC Trafik Araçları**: Oynanabilir araçlar trafikte kullanılmıyor; `sharedassets5.assets` içindeki 7 orijinal trafik aracı (`traffic_a..e`, polis ve ambulans) doğru eksen dönüşümü ve `Mobile_Car_Parabole_A.png` dokusuyla eklendi.

## Güneşli Gündüz Aydınlatması, Gökyüzünde Güneş & Gerçek Zamanlı Gölge
- Gündüz gökyüzüne parlak güneş diski ve sıcak hale eklendi (`assets/world.frag`).
- 1024×1024 gerçek zamanlı yönlü gölge haritası (3×3 PCF soft shadow) ile gündüzleri güneş açısına göre araçlarda ve binalarda gerçek gölgeler oluşuyor.

## Orijinal 2015 HUD Tasarımı
- Üst HUD arkasındaki koyu kutu kaldırıldı; yerine orijinal oyundaki ikonik beyazdan kırmızıya yükselen yatay **RPM devir çubuğu** ve hemen altında net beyaz `N GEAR`, `0 KMH`, `0.00 KM` göstergeleri eklendi.

## Fizik, Hasar, Drift İzleri, Ses & Kırılabilir Direkler
- **Kırılabilir Direk & Tabelalar**: Şehirdeki küçük direk/tabela/prop nesneleri çarpınca kırılarak fiziksel olarak savrulur.
- **Tüm 26 Araçta Görünür Yamulma**: `damage.cpp` deformasyon yarıçapı ve çarpma itkisi güçlendirilerek yeni eklenen uzun süper araçların tampon/gövdelerinde de net çarpışma yamulması sağlandı.
- **Boşa Dönen Tekerde 9000 RPM**: Havada gaz verildiğinde, burnout/patinajda ve boşta gazda devir doğrudan 9000 RPM kesiciye dayanır.
- **3D Drift Lastik İzleri & Sabit Frekanslı Drift Sesi**: Drift sırasında asfalta 3D lastik izleri bırakılır; drift sesinin frekansı/perdesi artık değişmez (`0.5f` sabit), yalnızca drift şiddetine göre ses düzeyi artıp azalır.
- **Kesintisiz Geri Vites**: Freni basılı tutarak durulduğunda aracın bazen geri vitese geçmeme sorunu giderildi.
