# Extreme Native 0.20.0 Changelog

- **High-FPS Mobile Optimization (No Visual Quality Loss, Off-Screen NPCs Kept Alive)**:
  - Cached all OpenGL ES 3 uniform locations and static texture unit bindings once at startup (eliminating ~16,000+ `glGetUniformLocation` string lookups per frame).
  - Precomputed per-material flags and texture IDs, and pre-split world geometry into opaque, transparent, and shadow-caster lists.
  - Precomputed 6 normalized frustum planes once per frame with smart radius-based draw distances and frustum-culled NPC rendering (all NPCs remain simulated off-screen so turning around preserves traffic).
  - Optimized daytime shadow map to 512x512 nearby frustum (`±42m`) with fast 5-tap PCF.
- **NPC Offroad Flow, Curb Clearance & No Suspension Bounce**:
  - Removed NPC suspension pitch/roll bounce (`npc_accel_pitch`, `knock_pitch`, `knock_roll`, `roll` zeroed) and raised NPC ground/wall clearance to stop curb underside snagging.
  - Tightened Offroad oncoming yield corridor with gentle right-steer anti-deadlock and clean stuck-NPC recycling to open waypoints.
- **Container Doors Solid**: Restricted `Airport_Atlas_03` breakable props strictly to low thin airport entry barrier arms/posts; shipping container doors and booths remain solid.
- **Floating Sky Tree Removed**: Stripped the stray hovering tree (`Arbol_tronco_01` / `Arbol_hojas_01` at `y ≈ 95m`).
- **Nighttime Streetlamps & Lit Building Windows**:
  - Fixed inverted streetlamp cone vector in `world.frag`, expanded lamp radius to 34m, and boosted warm road illumination pools directly beneath bulbs.
  - Added procedural nighttime lit office/apartment windows on city buildings (`City_01_Atlas`, `Glass_01`, `Glass_02`, `Bulding01`).
- **Blue-Striped Curved Airport Ramp Boost**: Added the giant curved blue-striped airport ramp next to the bowl (`Airport_Atlas_01` `[625]` / `[630]`) to `stunt_ramps`.
- **Original Collectible Pickup Sound**: Exported and wired original `collectable_collected` sound (`assets/collect.pcm`) on miniature supercar pickup.
- **Per-Car Non-Chase Camera Angles (All 26 Cars)**: Generated exact Hood, Bumper, and Cockpit camera positions for all 26 playable cars (external chase camera unchanged).
- **3D Rotating Cockpit Steering Wheel**: Added a 3D sports steering wheel with a 12-o'clock red marker inside every car's cockpit, rotating smoothly with steering input.
