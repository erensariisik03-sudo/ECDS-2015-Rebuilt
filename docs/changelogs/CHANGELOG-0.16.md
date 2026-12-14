# Extreme Native 0.16.0

Real-device polish & fidelity release:

- **Eliminated NPC Self-Damage**: Cruising NPC traffic cars no longer take dent damage from road curbs or surface seams; NPCs only deform on player impacts or while stunned.
- **Night Headlights Freely Toggleable**: Removed the forced-on night headlight override; entering night mode switches headlights on automatically once, and the HUD headlight button can toggle them OFF or ON anytime at night or day.
- **Exact Unity-Extracted Headlights & Taillights (All 26 Playable Cars + 3 NPC Cars)**: Added `src/car_lights_catalog.hpp` with exact per-vehicle `Flare1/Flare2` and `BrakeLight` coordinates extracted directly from the original Unity assets so headlights and brake/taillights sit precisely on every car's lamp housings.
- **Top-Speed Proportional 6-Speed Gearbox & RPM**: Scaled `EngineState::update` transmission ratio per car by its authentic `top_mult` so gear 6 hits redline (9000 RPM) right at each vehicle's own authentic top speed.
- **Rotating Garage Turntable Platform**: Both Pre-Game Garage (`Plataforma_01`/`Plataforma_02`) and Car Paint Workshop (`Asfalto_03` circular pad) now rotate smoothly together with the car.
- **Closer Garage Exit Alignment**: Exiting the Car Paint Workshop now positions the car closer inside the doorway threshold (`3.8 m`), aligned facing outward with the door open.
- **Authentic Original Loading Screen**: Added the bright frosted-white `LOADING...` transition overlay matching the original game when starting a mode, entering the garage/workshop, and exiting back to the map.
- **Sparkle Beacon Moved to Collectible Miniature Toy Cars**: Removed the floating starburst from streetlamp centers (keeping nighttime road illumination pools) and placed the pulsing sparkle beacon on every scattered `MiniBuhaira` collectible toy car across the map.
