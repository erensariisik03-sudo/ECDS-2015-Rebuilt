# Extreme Native 0.13.0

- **Orijinal Araç Düzeltme (`GameLogic::Reset`) + Anında Kamera Işınlaması**: Araç düzeltme butonuna basıldığında orijinal oyundaki gibi ivme/hız korunuyor (`velocity.y` ve açısal hız sıfırlanıyor), araç zeminden `+3.0 m` yukarı alınıp düzeltiliyor ve `reset_version` tetikleyicisiyle kamera gecikmeden anında araçla birlikte ışınlanıyor.
- **Gerçek Dinamik NPC Çarpışma Fiziği (1150 kg Bullet RigidBody)**: Trafikteki NPC araçları artık sabit duvar (`CF_KINEMATIC_OBJECT`) yerine 1150 kg gerçek dinamik Bullet rigidbody olarak simüle ediliyor; çarpışmalarda momentum aktarımı, 3D savrulma, takla ve duvar sekmesi orijinal ECDS hissiyatında çalışıyor.
- **Dik Rampa ve Arazi Tırmanışı**: Şasi ön/arka alt pahı yükseltildi, şasi sürtünmesi düşürüldü (`0.10`) ve tek teker temasında bile aktif olan eğim destek kuvvetiyle rampalarda ve dik arazi tepelerinde aracın bayılması giderildi.
- **Orijinal Boşa Dönen Teker & Devir Düşüşü (`WheelCollider` + `CarSound`)**: Tekerlek açısal hızı (`wheel_spin`) gerçek ataletle modelleniyor; havada veya boşta gaza basıldığında 9000 RPM kesiciye çıkıyor, gaz bırakıldığında vites/devir kademeli düşüyor, frenle anında kesiliyor ve yere inildiğinde yol hızına oturuyor.
- **Bükülen 2 Panelli Garaj Kapısı (`Workshop_Gate_01`)**: `garage_gate.bin` içindeki 3 Y-katmanı (`-0.717 / 1.625 / 3.041`) orta menteşeden bükülecek şekilde dinamik olarak animasyonlandı; kapı açılırken ortadan kırılıp tavana doğru katlanıyor.
- **Orijinal Ekran Görüntülerine Birebir Menüler, HUD & Gölgelendirme (Reklamsız / Satın Almasız)**:
  - Üst koyu şeffaf başlık çubuğu + beyaz alt çizgi + kilometre sayacı, koyu şeffaf kare/geniş menü kartları (`DRIVE!`, `GARAGE`, `FREE MODE`, `CHECKPOINT MODE`, `TRAFFIC MODE`, `CAR PAINT WORKSHOP`, `PAUSED`).
  - Sürüş HUD'ında sol tarafa `ESP` altına **Far butonu** (gündüz de farları açıp kapatır), sağ tarafa `Respawn` yanına **Tamir (anahtar)** butonu yerleştirildi.
  - `world.frag` araç boyasında Fresnel yansıma + keskin güneş parlaması ve daha zengin güneş/gölge kontrastı eklendi.
