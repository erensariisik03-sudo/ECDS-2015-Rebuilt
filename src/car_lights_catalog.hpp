#pragma once
#include <array>
namespace extreme::original {
struct CarLightLayout {
 float head_x, head_y, head_z; // Front headlights (left/right symmetric ±head_x, -Z is forward)
 float tail_x, tail_y, tail_z; // Rear taillights (left/right symmetric ±tail_x, +Z is rear)
};

// Exact original Unity Flare1/Flare2 (headlights) and BrakeLight (taillights) positions
// extracted from unity_raw_assets/assets/bin/Data for all 26 playable cars (native -Z forward).
inline constexpr std::array<CarLightLayout, 26> playable_car_lights = {{
 {0.685f, 0.60f, -2.13f,  0.600f, 0.78f, 2.04f}, //  0 REVENTIN (Coche1)
 {0.720f, 0.74f, -2.11f,  0.590f, 0.87f, 2.43f}, //  1 TUNGSTEN (Coche20)
 {0.695f, 0.74f, -1.96f,  0.580f, 0.88f, 2.24f}, //  2 NISUN GTR (Coche18)
 {0.745f, 0.61f, -1.85f,  0.770f, 0.73f, 2.28f}, //  3 LAFERROTI (Coche17)
 {0.700f, 0.65f, -2.15f,  0.640f, 0.80f, 2.34f}, //  4 BAYLON (Coche21)
 {0.680f, 1.02f, -2.35f,  0.760f, 1.18f, 2.50f}, //  5 MONSTER TRUCK (Coche4)
 {0.745f, 1.15f, -2.42f,  0.800f, 1.20f, 2.54f}, //  6 X-SUV (Coche8)
 {0.695f, 0.65f, -1.96f,  0.800f, 0.75f, 2.05f}, //  7 BUHAIRA (Coche22)
 {0.630f, 0.59f, -1.90f,  0.680f, 0.72f, 2.18f}, //  8 HURRACA (Coche23)
 {0.710f, 1.08f, -2.62f,  0.910f, 1.25f, 2.73f}, //  9 TRAPTOR (Coche24)
 {0.710f, 0.62f, -1.93f,  0.620f, 0.77f, 2.11f}, // 10 PIPER (Coche25)
 {0.480f, 1.05f, -1.62f,  0.720f, 1.14f, 1.99f}, // 11 RUBITO (Coche26)
 {0.710f, 0.61f, -1.95f,  0.690f, 0.78f, 1.98f}, // 12 ALIGERA (Coche27)
 {0.655f, 0.52f, -2.26f,  0.520f, 0.63f, 2.34f}, // 13 CAMARON (Coche28)
 {0.575f, 0.68f, -2.20f,  0.550f, 0.89f, 1.97f}, // 14 LIMPEZA (Coche30)
 {0.760f, 0.68f, -1.96f,  0.690f, 0.74f, 2.15f}, // 15 MEVEN (Coche31)
 {0.640f, 0.53f, -1.97f,  0.600f, 0.77f, 2.05f}, // 16 RECHO (Coche35)
 {0.640f, 0.72f, -1.84f,  0.610f, 0.81f, 1.98f}, // 17 TRESETETA (Coche36)
 {0.665f, 0.61f, -1.84f,  0.600f, 0.80f, 2.00f}, // 18 QUATTRO (Coche37)
 {0.625f, 0.56f, -2.09f,  0.580f, 0.85f, 2.21f}, // 19 GRUMERATI (Coche38)
 {0.675f, 0.79f, -2.23f,  0.520f, 1.04f, 2.31f}, // 20 PORFIST (Coche42)
 {0.685f, 0.62f, -2.17f,  0.540f, 0.65f, 2.26f}, // 21 PROTEUS (Coche45)
 {0.595f, 0.65f, -2.08f,  0.650f, 0.81f, 2.27f}, // 22 SKIMAL (Coche46)
 {0.670f, 0.59f, -2.19f,  0.590f, 0.77f, 1.98f}, // 23 ZACAB (Coche47)
 {0.680f, 0.65f, -1.86f,  0.660f, 0.79f, 2.24f}, // 24 SORVETE (Coche48)
 {0.550f, 1.00f, -2.38f,  0.800f, 1.31f, 2.35f}, // 25 HOMER SUV (Coche7)
}};

// Exact per-model headlight & taillight positions for the 3 moving NPC traffic cars.
inline constexpr std::array<CarLightLayout, 3> npc_car_lights = {{
 {0.78f, 0.88f, -2.54f,  0.84f, 1.02f, 2.54f}, // 0 npc/dispatch.bin (Van)
 {0.64f, 0.72f, -1.87f,  0.68f, 0.94f, 1.88f}, // 1 npc/lumpi.bin (Hatchback)
 {0.72f, 0.74f, -2.41f,  0.76f, 0.92f, 2.42f}, // 2 npc/passena.bin (Sedan)
}};
}
