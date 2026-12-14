# Extreme Car Driving Simulator Comeback Edition — 0.24.0

## Summary of Changes
1. **Zero-Lag Client-Authoritative Local Multiplayer (`src/core.hpp`, `src/core.cpp`, `src/physics.hpp`, `src/physics.cpp`, `src/network.hpp`, `src/network.cpp`)**:
   - Every player (Host and Clients alike) simulates their own vehicle 100% locally via `Simulation::tick_local_mp` and `VehiclePhysics::step(dt, local_id)` with zero network rubberbanding or input lag.
   - Only remote players' poses, velocities, models, and paint colors are replicated and interpolated into each player's world.
2. **120 Hz Peer Sync & Packet-Loss-Resilient Smoothing (`src/network.hpp`, `src/network.cpp`, `src/android_main.cpp`, `src/renderer.cpp`)**:
   - Upgraded protocol to v5 with compact `ClientState` (~87 bytes) and `PlayerSync` (~297 bytes) packets running at **120 Hz** (`1/120 s`), pumped every display frame via `Network::pump_realtime`.
   - Added velocity + yaw-rate dead-reckoning with exponential damping (up to `0.28 s` packet-loss hold) and `1 - exp(-20 * dt)` exponential interpolation on both Host and Client.
3. **Host-Seeded Deterministic Local NPC Traffic (`src/network.cpp`)**:
   - Host broadcasts an initial `NpcSync` roster on join (and a lightweight 2.0 s drift/recycle check) carrying each NPC's exact `car_model`, `paint`, `route`, `node`, `position`, `yaw`, `speed`, and `stun_timer`.
   - Clients seed NPCs from Host and run the identical local `TSTrafficAI`/`TSSimpleCar` physics at native 60/120 FPS—same cars, same colors, same directions, zero network jitter.
4. **Headlight Button & Shader Optimization (`src/renderer.cpp`, `assets/world.frag`)**:
   - Replaced the 22 `line()` calls (which emitted ~5,632 UI triangles/frame via 64-segment endpoint circles) in the headlight icon (`action == 65`) with a 28-triangle quad-segment renderer (~200× fewer triangles).
   - Added a squared-distance early-out (`d2 < 9025.0`) before `sqrt(d2)` in `assets/world.frag` for the headlight spotlight cone.
5. **Gas & Brake Pedal Ergonomics (`src/ui.cpp`)**:
   - Shifted the Gas (`action 13`) and Brake (`action 12`) pedals 58 px to the left for comfortable right-edge thumb reach.
6. **Dual-ABI ARM64 + ARMv7a APK Build (`CMakeLists.txt`, `tools/build_android.py`, `.github/workflows/android.yml`)**:
   - Builds, strips, ELF-validates, and packs both `lib/arm64-v8a/libextremenative.so` (16 KiB aligned) and `lib/armeabi-v7a/libextremenative.so` (NEON enabled, 4 KiB aligned) into a single signed APK (`ExtremeNative-0.24.0-arm64-armv7a.apk`).
