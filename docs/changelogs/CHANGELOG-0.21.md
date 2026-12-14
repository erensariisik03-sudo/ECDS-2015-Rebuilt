# Extreme Native 0.21.0

## Rebuilt NPC Traffic AI, Routes & Physics (Original ECDS Style)
- Replaced the twitchy bicycle-steering / lateral-shove NPC controller with clean **on-rails `TrafficWaypoint` polyline following**: NPCs follow exact road segments smoothly with zero lateral drift, zero curb snagging, zero wall collisions, and zero suspension bounce.
- Filtered elevated multi-story parking deck waypoints (`y > 5.0m`) out of active ground traffic routes.
- Replaced intersection deadlock logic with a longitudinal-only spacing sensor + strict antisymmetric intersection priority (`id > j` yields, `id < j` goes; oncoming opposite-lane traffic never blocks), while preserving full dynamic 3D Bullet rigidbody knockback, tumble, and smooth road-snap recovery whenever the player hits an NPC.

## Ruthless Mobile GPU / CPU FPS Optimization (Older Devices)
- Added **90m × 90m spatial chunk batching** for static non-prop world meshes inside `Scene::load()`, drastically cutting per-frame draw calls on buildings, streets, and sidewalks.
- Disabled the expensive Pass 1 directional shadow-map FBO render pass and 5-tap PCF shader sampling (keeping crisp grounded contact shadow blobs under all visible cars).
- Switched `assets/world.frag` to `mediump` precision and capped nighttime streetlamp evaluation to the 4 nearest lamps.
- Tightened frustum & distance culling tiers for world buildings/props (`58m–360m`), NPC vehicles (`125m`), and collectibles (`150m`) while keeping all off-screen NPC vehicles simulated in the world so they never disappear when looking away.

## Single Consistent Steering Wheel Across All 26 Cars
- Hid the baked static steering wheel sub-meshes (`part == 4 && radius < 0.45m`) present on 12 of the 26 `.bin` cars so our single smooth rotating 3D sports steering wheel renders cleanly and consistently across all 26 cars without double-wheel overlap.

## Authentic City First Spawn Point
- Updated City initial spawn (`Scene::spawn` and `original::zone_spawns[2]`) to the exact original Unity `FirstSpawnPoint` (`-315.741, -0.95, 279.684`, `yaw = -0.0021`).

## Solid, Dark Shipping Containers (Zero Breaking & Zero Night Glow)
- Excluded flat shipping container wall panels in `Props_01/02/03` from both `street_lamps` extraction and `build_breakable_props()` so containers never emit light at night and never break on impact (while keeping real streetlamps glowing and airport entry barriers breakable).

## Pixel-Perfect Nighttime Building Windows (Zero Lit Walls)
- Replaced heuristic nighttime building illumination with the exact artist-painted `sampled.a` window mask in `City_01_Atlas` (`uBuilding = 1.0`) and pure glass in `Glass_01`/`Glass_02` (`uBuilding = 2.0`), and removed `Bulding01` (Offroad barn) so only real building windows glow at night.
