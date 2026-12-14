# Extreme Native 0.5.0

## Değişiklikler

- **Titreme giderme (Fizik + Interpolasyon + Kamera):**
  - 50 Hz sabit fizik adımı ile 60/90/120 Hz çizim kareleri arasına tam konum/dönüş/süspansiyon interpolasyonu (`alpha = accumulator / 0.02`) eklendi; araç gövdesi ile kamera aynı interpolasyonlu pozdan hesaplanır.
  - Takip kamerasında kare-hızına bağlı titreyen sonlu fark hızı kaldırıldı; doğrudan fizik hızı ve kare-hızından bağımsız üstel yumuşatma (`1 - exp(-k * dt)`) kullanılır.
  - Bullet süspansiyon sönümlemesi kritik sönüm oranına (~0,46 sıkışma / ~0,60 geri açılma) çekildi, `m_rollInfluence` dengelendi ve ön/arka akslara gerçek viraj denge çubuğu (anti-roll bar) kuvveti eklendi.
  - Aerodinamik direnç, yere basma kuvveti ve drift kuvvetleri artık her 0,005 sn fizik alt adımında (`pre_tick`) sürekli uygulanır.
- **Hızlanma ve Drift Fiziği:**
  - `TC ON` iken oluşan 15 m/s hız duvarı ve aşırı düşük itiş gücü düzeltildi; araç 6 vites boyunca akıcı şekilde ~290–300+ gösterge km/s hızlarına ulaşır (`0–100` gösterge km/s ~2,3 sn).
  - El freni + direksiyon veya `ESP OFF` / `TC OFF` gazlı kaymalarda arka tutunma kontrollü biçimde düşürülür; hız koruma, kontra-direksiyon tepkisi ve aşırı savrulma dengelemesiyle 180° ters dönmeden akıcı drift atılabilir.
- **İç Kamera ve Sabit Kameralar:**
  - Sabit kameralara `world.bin` ile uyumlu `-visual_shift` Z ofseti ve tam 3B şasi dönüşü (`Quat`) uygulandı.
  - İç kamera sürücü göz hizasına `(-0.375, 0.935, -0.265)`, 66° FOV ile direksiyon ve ön camı net görecek şekilde hizalandı; iç kamerada dış kabuk kokpiti (`Common_Interior`) gizlenerek çakışma engellendi.
- **Trafik ve Diğer Araçlar:**
  - Aktif NPC trafik sayısı 8'den 14'e çıkarıldı; Havaalanı ve Orman bölgeleri için zemin yüksekliğine hizalı trafik rotaları eklendi.
  - Bölge seçiminde ve sürüş sırasında uzaklaşan araçlar oyuncunun çevresindeki yollara dinamik olarak yeniden yerleştirilir; 8 farklı metalik boya rengi ve eğime uyumlu gövde açısıyla çizilir.
- **HD Gökyüzü ve Yansıma Küp Haritası:**
  - Eski bulanık 256 px gökyüzü dokuları, 1024×1024 çözünürlüklü dikişsiz 3B atmosferik gökyüzü ve bulut küp haritasıyla (`assets/sky/0..5.png`) değiştirildi; araç boya yansıma küp haritası (`assets/paint/0..5.png`) 256×256 olarak güncellendi.

## Doğrulama

- Tüm 5 C++ test grubu (286 kontrol) ve `renderer.cpp` `-Wall -Wextra` derleme kontrolü geçti.
