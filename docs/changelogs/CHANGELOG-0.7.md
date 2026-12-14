# Extreme Native 0.7.0 Changelog

## Highlights (Original Unity Assets Integration + Physics & Audio Overhaul)

- **Suspension Stuck-Lean Bug Fixed (`src/physics.cpp`)**:
  - Corrected the inverted anti-roll bar (ARB) force sign that previously created positive feedback and locked the car tilted to one side after leaning.
  - Added active roll/pitch angular velocity damping and lowered `m_rollInfluence` to `0.14` so the chassis self-levels smoothly after hard cornering.
- **Authentic Vehicle Physics & Calibrated Speedometer (`src/physics.cpp`, `src/renderer.cpp`)**:
  - Replaced the inflated `2x` HUD km/h readout with realistic calibrated speed (`speed * 3.6 * 1.38`).
  - Refined drift angle stabilization (`max_drift_angle`, restoring torque, and momentum carry) for controlled, smooth slides without spinning out backwards.
  - Added per-supercar torque and top-speed profiles across all 6 playable vehicles.
- **Instant 9000 RPM Neutral Revving (`src/physics.cpp`)**:
  - Holding gas in neutral / with handbrake or brake at rest now snaps straight to `9000 RPM` with crisp rev-limiter bounce, matching the original game, plus launch clutch-slip RPM surge from standstill.
- **6 Original Unity Audio Clips (`assets/*.pcm`, `src/android_main.cpp`)**:
  - Extracted and wired real 24 kHz mono PCM clips from the original Unity `assets.zip` into the low-latency AAudio mixer:
    - `skid.pcm` (`skid loop 4`) — real tire screech / drift audio driven by grounded slip, handbrake, and ABS-off lockup.
    - `garage_door.pcm` (`Workshop_Gate_Opening_01`) — real 2.06s workshop gate opening sound.
    - `npc_engine.pcm` (`engine loop`) — spatial stereo-panned + Doppler NPC traffic engine voice.
    - `horn.pcm` (`carHorn`) — NPC horn when cutting closely in front of or colliding with traffic.
    - `crash.pcm` (`CarCrash`) — real collision impact sound.
    - `checkpoint.pcm` (`checkpoint_done`) — real mission checkpoint chime.
- **6 Playable Supercars & 4 Distinct Optimized NPC Traffic Models (`assets/cars/*.bin`, `assets/npc/*.bin`, `src/renderer.cpp`, `src/ui.cpp`)**:
  - Added 5 additional original playable supercars selectable in the Garage (`CAR: <NAME>` button, persisted in `controls.bin`): **Reventin**, **LaFerroti**, **Hurraca**, **Baylon**, **Aligera**, and **Nisun**, all supporting 8-color metallic paint and mesh denting.
  - Added 4 distinct LOD-optimized original NPC traffic vehicles (**Masting**, **Camaron**, **Treseteta**, **Homer**) with `210m` distance culling for mobile FPS.
- **Real 3D Garage Door (`assets/garage_gate.bin`, `src/renderer.cpp`)**:
  - Extracted the original `Workshop_Gate` SkinnedMeshRenderer from `level2` and animated it rising cleanly in the Garage synced to `garage_door.pcm`.
- **45 Authentic Original AI Traffic Routes & Smooth Rotations (`src/original_traffic_routes.hpp`, `src/core.cpp`)**:
  - Extracted all 16 original Airport (`level4`) and 9 original Forest (`level14`) Unity `TrafficWaypoint` routes alongside City's 20 routes, with smooth road-slope pitch and cornering body-roll rotations.
- **Verification**:
  - All 5 host C++ test suites pass (`307/307` checks) + clean `renderer.cpp` syntax check with `-Wall -Wextra`.
