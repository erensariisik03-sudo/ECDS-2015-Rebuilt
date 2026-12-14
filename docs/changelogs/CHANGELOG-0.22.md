# Extreme Native 0.22.0 Changelog

- **Authentic Original NPC Traffic AI (`TSTrafficAI` + `TSSimpleCar`)**:
  - Replaced rigid segment-snapping with pure-pursuit lookahead steering (`lookahead = 2.2 + 0.33 * speed`) and bicycle kinematics (`yaw_rate = (speed / 2.65) * tan(steer)`) so NPC cars carve natural, rounded arcs through corners with visibly turning front wheels, smooth acceleration (`5.4 m/s²`), natural cruise speeds (`~40–51 km/h`), and automatic cornering deceleration.
  - Added true mid-route intersection chaining across all routes and non-terminal nodes within 36m with heading alignment checks, eliminating dead-end jumps across buildings.
- **100% Lit Nighttime Building Windows**:
  - Removed the random 42% dark-window cutoff in `assets/world.frag` so every building window (`City_01_Atlas`, `Glass_01`, `Glass_02`) glows warmly at night while walls, roofs, and trim stay completely unlit.
- **Zero Double Steering Wheels Across All 26 Cars**:
  - Stripped the baked 272-vertex (1182-index) static steering wheel from `Interior_01` in `Scene::load()` on all 25 extra playable cars (`assets/cars/*.bin`), leaving only one clean rotating 3D steering wheel in cockpit view on every vehicle.
- **Zero Self-Damage on Boosted Stunt Ramps**:
  - Added `stunt_ramp_grace` in `src/physics.cpp` to suppress static-world chassis denting while entering, climbing, or launching off boosted stunt ramps and vertical quarter-pipes, while preserving full collision damage against walls, buildings, and traffic elsewhere.
