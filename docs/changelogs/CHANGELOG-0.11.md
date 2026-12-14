# Extreme Native 0.11.0

## Orijinal Garaj Sıralaması, Fabrika Renkleri ve Tüm Araçlarda Boya Sistemi
- 26 oynanabilir aracın tamamı orijinal `sharedassets0.assets` `InfoCar.id` sıralamasına göre düzenlendi (`REVENTIN`, `TUNGSTEN`, `NISUN GTR`, `LAFERROTI`, `BAYLON`, `MONSTER TRUCK`, `X-SUV`, `BUHAIRA`, `HURRACA`, ... `HOMER SUV`).
- Tüm araçların `InfoCar.defaultColor` fabrika çıkış RGB renkleri ve `paintable` bayrakları oyuna birebir eklendi.
- `renderer.cpp` içinde tüm boyanabilir `*_Body` / `*_body` materyalleri için `uPaint` aktif edildi — ham yeşil/kırmızı maske renkleri tamamen giderildi ve boyanabilir tüm araçlar artık sorunsuz boyanabiliyor.

## Oyun İçi AUTO PAINT SHOP (Açılan 3B Garaj Kapısı) & Oyun Öncesi Garaj Ayrımı
- Haritadaki 4 orijinal `AUTO PAINT SHOP` (`Workshop_Gate`: Havaalanı, Orman, Şehir 1, Şehir 2) noktasına animasyonlu 3B `garage_gate.bin` kapıları eklendi.
- Oyuncu 22 m yaklaştığında kapı hidrolik ses (`garage_door.pcm`) eşliğinde yukarı açılıyor; içeri girildiğinde **AUTO PAINT SHOP** boya ve performans menüsü açılıyor.
- Oyun öncesi Ana Menü / Garaj ekranı orijinal oyundaki gibi yalnızca araç seçimine ayrıldı; renk değişimi oyun içi Auto Paint Shop atölyelerine girilerek yapılıyor.

## Gecikmesiz Kontroller, Gerçek Drift İzleri, ABS / TC / ESP, Trafik ve Eşitlenmiş Devir Sesi
- Gaz, fren, el freni ve sağ/sol direksiyon butonlarındaki 10 Hz basamaklı gecikme kaldırılarak anlık, kesintisiz tepkiye geçildi (orijinal direksiyon geri toplama hızı korundu).
- Drift teker izleri artık aktif aracın gerçek arka teker (`part == 3`) pivot koordinatlarına tam hizalanıyor.
- **ABS**, **TC** ve **ESP** kapalı/açık farkları belirginleştirildi (ABS OFF: sert frende teker kilitlenmesi ve kayma; TC OFF: patinajlı kalkış ve arka savurma; ESP OFF: rahat uzun driftler vs ESP ON: aktif dengeleme).
- NPC trafik araçları oyuncunun 95 m yakınındayken artık asla yeniden konumlandırılıp kaybolmuyor.
- Trafik kornası yakınlık tetikleyicisinden çıkarılarak yalnızca NPC araçla gerçek çarpışma anında çalacak şekilde düzenlendi.
- Tüm araçların boşta 9000 RPM bağırma frekansı orijinal `CarSound::Update()` eğrisiyle eşitlendi.
