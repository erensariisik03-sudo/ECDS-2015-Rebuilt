# Extreme Native 0.9.0

- **26 Oynanabilir Araç Yeniden Çıkarıldı (`tools/extract_cars_v2.py`)**:
  - Tüm `Coche*` prefabları kök `m_LocalScale` (ör. `Coche4` `0.55` ölçeği), tam özyinelemeli Unity `Transform` hiyerarşisi (`T * R * S`) ve negatif determinant sargı düzeltmesiyle yeniden dışa aktarıldı; dev ölçekli veya kayık parçalı araçlar tamamen düzeltildi.
  - `Interior` / `Steering_Wheel` (Layer 17) temiz biçimde `part = 4` (sadece kokpit kamerası) olarak ayrıldı; `LOD1/LOD2`, `Quad`, `Shadow`, `Collider`, `Flare`, `Projector` düğümleri elendi.
  - `Coche26` (`Rubito`, `Common_Whee_*` yazım hatası) dahil tüm 25 harici oynanabilir araçta tam 4 döner tekerlek (`2 ön + 2 arka`) ve gerçekçi boyut (`W < 3.0m`, `H < 2.6m`, `L < 6.5m`) doğrulandı.
  - `Coche23` (`Hurraca`) / `Coche24` (`Traptor`) isim eşleşmesi düzeltildi ve ikonik süper arabalar (`REVENTIN`, `BAYLON / Bugatti`, `LAFERROTI`, `HURRACA`, `ALIGERA`, `NISUN GTR`, `BUHAIRA`) kataloğun başına alındı.
- **Gerçek Hareketli NPC Trafik Araçları (`sharedassets5.assets`)**:
  - Harita içi sabit prop olan `Mobile_Car_*` dosyaları silindi; yerine oyunun gerçek hareketli trafik prefabları `Dispatch`, `Lumpi` ve `Passena` (her biri boyanabilir gövde, cam ve 4 ayrı tekerlekli) eklendi.
- **Orijinal HUD Devir Göstergesi ve Hız Paneli (`AtlasMenu` + `Assembly-CSharp.dll`)**:
  - Orijinal `AtlasMenu` içinden `revs` (`476×54`) ve `upper_bar_bg` (`8×116`) sprite'ları çıkarılıp `ui_controls.png` ve `ui_sprites.hpp` içine eklendi.
  - `Renderer::sprite_fill` ile `GameLogic::GetRevs01Range()` formülüne göre soldan sağa dolan orijinal devir barı ve `GameLogic::GetSpeed()` (`original::displayed_speed`) hız göstergesi eklendi.
- **Sabit Dururken Zemin Gölge Izgarası (Shadow Acne) Giderildi**:
  - Gölge geçişinde `GL_CULL_FACE` (`GL_FRONT`) ve `GL_POLYGON_OFFSET_FILL` (`2.8f, 5.0f`), `world.vert` içinde normal-offset (`+vNormal * 0.08`) ve `world.frag` içinde eğime duyarlı sapma (`max(0.0055 * (1.0 - ndotl), 0.0022)`) eklendi.
- **Orijinal `Assembly-CSharp.dll` Kurtarma & Kontrol Uyumu**:
  - `Simulation::upright_car` (`GameLogic::Reset`) aracı `+3m` yükseltip pitch/roll'u sıfırlarken yaw açısını korur, açısal hızı sıfırlar (orijinal oyundaki gibi momentumu korur) ve `brake_release` durumunu temizler.
