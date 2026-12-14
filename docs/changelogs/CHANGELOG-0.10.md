# Extreme Native 0.10.0

- **Görünmez Duvarlar Temizlendi (`assets/world.bin`)**:
  - Unity'nin yalnızca AI trafiği için kullandığı Layer-15 trafik ışığı durdurma kutuları (`1..13`, `TrafficLight`), kapalı garaj kapısı çarpışma kutuları (`Workshop_Gate_Bone_01/02`) ve Layer-26 `LampLight` kutularına ait 636 görünmez çarpışma üçgeni `world.bin` içinden temizlendi.
- **Üst HUD Siyah Şerit Kaldırıldı & Orijinal Yazı Tipi (`Syncopate-Bold`)**:
  - Hız/devir göstergesinin arkasındaki siyah üst bar (`upper_bar_bg`) kaldırıldı; devir barı ve hız değerleri gökyüzü üzerinde temiz şekilde duruyor.
  - `assets/ui_font.png` ve `src/font_metrics.hpp`, doğrudan `sharedassets0.assets` içinden çıkarılan orijinal `Syncopate-Bold.ttf` ile hücre-taşımsız olarak yeniden üretildi.
- **Tamir Butonu Düzeltmesi**:
  - Sürüş HUD'ındaki sol anahtar (wrench) butonu artık Ayarlar (`17`) yerine doğrudan anlık tamir (`48` -> `sim->repair_car`) aksiyonunu tetikliyor.
- **Ana Menü & Garaj Düzeltmeleri**:
  - Lobi (`Y = -0.187`) ve Garaj (`Y = -0.562`) döner platform yükseklikleri birebir eşleştirilerek aracın havada durması tamamen giderildi.
  - Ana menüdeki dağınık boya daireleri kaldırıldı; boya ve modifiye işlemleri Garaj içinde (hem ana menüden hem şehirdeki garaj girişlerine girerek) yapılıyor.
- **NPC Trafik Rotası, Mat Siyah Camlar ve Orijinal 10 Renkli `CarsColors` Paleti**:
  - NPC araçlar sağ şerit ofsetiyle (`+1.85m`) sürüyor, yol sonunda ortada U-dönüşü yapıp tıkanmak yerine temiz şekilde yeni rotaya aktarılıyor ve 3.2 sn sıkışma algılamasıyla kilitlenmeler önleniyor.
  - NPC camları (`Traffic_Car_Glass`) mat siyah (`{0.05, 0.05, 0.06}`), gövdeleri (`Traffic_Car1/2/3`) ise `level4`'ten çıkarılan orijinal `CarsColors::colorGroup0` 10 renk paletiyle boyanıyor.
- **Pürüzsüz Direksiyon Geri Dönüşü**:
  - 10 Hz basamaklı `Ramp` yerine sürekli kare-bazlı direksiyon yumuşatması ve orijinal geri dönüş hızı (`wheel_return_speed / wheel_angle_max = 7.14/s`) ile titreme tamamen kaldırıldı.
- **Araç Bazlı Motor & Drift Sesleri**:
  - Kamyon/SUV sınıfı 6 araç (`Monster Truck`, `Homer SUV`, `X-SUV`, `Traptor`, `Rubito`, `Porfist`) için orijinal `engine loop` sesi (`assets/engine_truck.pcm`) eklendi; her araç için özgün motor pitch karakteri ve sabit araç-bazlı drift sesi tonu tanımlandı.
