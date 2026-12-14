# Extreme Native 0.14.0

Final polish and consolidation release matching *Extreme Car Driving Simulator* (2015):

- **Authentic Headlights & Taillights**: Replaced flat translucent quad planes with camera-facing additive radial starburst lens-flare coronas and warm ground projection beams.
- **All Streetlamps & Signs Breakable + Dissolve & Auto-Respawn**: Split Unity statically-batched prop meshes (`Props_01`, `Props_02`, `Props_03`, `CurvaSign`, `Banner_*`) into 600+ individual breakable props with accurate collision hitboxes. Knocked-down poles and signs now dissolve cleanly after a few seconds and automatically respawn upright once the player drives out of sight (`>= 105 m`).
- **Impact Debris & Sparks**: Car-to-wall, car-to-NPC, and car-to-prop impacts emit paint/metal shards and sparks directly from the exact impact point.
- **Nighttime Streetlamp Illumination**: Extracted 110+ tall streetlamps with warm glowing night bulbs and dynamic shader point-light pools illuminating roads and nearby vehicles at night.
- **Suspension & Climbing Physics Overhaul**: Removed exaggerated vertical wall-climbing, tuned per-class suspension travel/stiffness/damping across all 26 cars, and removed artificial `STOCK / PERFORMANCE / EXTREME` tiers so every car preserves its authentic original top speed.
- **NPC Traffic & Shadows**: Added active NPC unstuck and post-stun nearest-waypoint recovery, widened shadow frustum (`±52 m`), disabled backface culling in the shadow pass for car bodies, and added crisp ground contact shadows beneath every player and NPC vehicle.
- **Authentic Original Pre-Game Garage & Car Paint Workshop**:
  - Pre-game **GARAGE** uses the original showroom (`lobby.bin`) with the bottom 5-car thumbnail carousel (`assets/car_icons.png`, all 26 original car icons), `< / >` arrows, and `DRIVE IT!` tile (no ads or IAP).
  - In-game **CAR PAINT WORKSHOP** uses the Auto Paint Shop interior (`garage.bin`) with the left vertical icon bar (Drive, Reset Paint, Camera Angle) and right-side interactive **2D rainbow color spectrum + grayscale bar** with free `APPLY PAINT JOB`.
