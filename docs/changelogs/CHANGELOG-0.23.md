# Extreme Native 0.23.0 Changelog

- **LAN Auto-Discovery (Same-WiFi Room Browser)**:
  - Host broadcasts lightweight UDP discovery beacons on port `45445` (global + local subnet broadcast) advertising IP, player count, host car model, and live status.
  - Clients on the **MULTIPLAYER** screen automatically discover nearby rooms on the same Wi-Fi and join with a single tap (`JOIN`), while keeping `MANUAL IP` as an optional fallback.
- **Per-Player Chosen Car Sync & Multi-Car Cache**:
  - Upgraded multiplayer protocol (`v4`) to replicate each player's chosen `car_model` (`0..25`) and `paint` (`0..7`) in both lobby and driving sessions.
  - Replaced single-car GPU cache in `Renderer` with a per-model cache (`car_cache_`) so all 4 players render their real chosen vehicles simultaneously.
- **Anti-Jitter Multiplayer Smoothing**:
  - Raised host snapshot rate to 30 Hz, added velocity-assisted dead-reckoning + exponential pose smoothing on clients, and softened local-player reconciliation so cars glide smoothly without vibrating or rubber-banding.
- **Multiplayer Chat (English UI)**:
  - Added UDP multiplayer chat with a compact auto-fading HUD feed, unread indicator, 6 one-tap Quick Chat buttons (`HELLO!`, `RACE?`, `FOLLOW ME`, `NICE CAR!`, `WAIT UP!`, `GG!`), and an on-screen English QWERTY keyboard in both lobby and driving.
- **App Icon & Comeback Edition Branding**:
  - Bundled the new cover artwork across all Android `mipmap-*` icon densities (`mdpi` through `xxxhdpi`) with `aapt2` resource compilation in `tools/build_android.py`.
  - Updated app label to **Extreme Car Driving Simulator Comeback Edition** and added the `COMEBACK EDITION` subtitle on the Home screen.
