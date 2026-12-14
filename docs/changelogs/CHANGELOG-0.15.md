# Extreme Native 0.15.0

Real-device polish & bugfix release:

- **Fixed Contact & Sun Shadows**: Fixed `world.frag` alpha override (`uCutoff=0.0`) that rendered car contact shadows as solid black rectangles; contact shadows now render as soft, elliptical per-car shadows matching each vehicle's exact footprint, paired with tuned daytime PCF sun shadows.
- **Restored Strong Stunt-Ramp Climbing (Without Wall Climbing)**: Expanded drivable ramp assist to 3°–44° upright slopes (`u.y > 0.62`, `f.y < 0.70`) with low-speed ramp push so cars climb every stunt ramp effortlessly without bogging down, while vertical walls remain non-climbable.
- **Auto Paint Shop Doors, Closed Interior & Aligned Exit**:
  - Fixed `gate_yaw` on all 4 Auto Paint Shop bays so `"NO PARKING"` faces strictly outward.
  - Kept the garage door closed inside the Car Paint Workshop so no empty sky gap appears behind the car.
  - Exiting the Car Paint Workshop now places the player car neatly aligned right outside the garage door facing outward.
  - Removed the workshop camera button and enabled smooth automatic turntable rotation in both Pre-Game Garage and Car Paint Workshop.
- **Per-Car Headlights & Taillights**: Automatically computed per-vehicle headlight and taillight coordinates from each playable car's and NPC car's actual body mesh bounds.
- **NPC Hitboxes & Anti-Pileup Traffic Physics**: Added model-accurate Bullet collision boxes (Hatchback, Van, Sedan), earlier forward headway braking, and full car-length NPC-to-NPC separation so NPCs no longer overlap or pile up.
- **Breakable Offroad Fences, Airport Barriers, Solid Parked Cars & Grounded Prop Knockback**: Added `Mat_Crash_Forest_Atlas_01` (offroad fences) and `Airport_Atlas_03` (airport entrance barriers) to breakable props, added all `Mobile_Car_Parabole_A` static parked cars into solid Bullet collision, and scaled prop knockback by height/mass so tall poles and large signs topple realistically instead of flying skyward.
