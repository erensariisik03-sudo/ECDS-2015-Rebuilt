#pragma once
#include <cstddef>
#include <cstdint>
namespace extreme::original {
struct PlayableCarSpec {
 const char* file;
 const char* name;
 float force_mult;
 float top_mult;
 uint8_t engine_sound;   // 0 = supercar (8000-clickfix), 1 = truck/SUV (engine loop)
 float skid_pitch;       // constant per-car tire squeal pitch
 float default_color[3]; // exact InfoCar.defaultColor RGB from sharedassets0.assets
 bool paintable;         // exact InfoCar.paintable flag
};
// Exact original garage order sorted by InfoCar.id from sharedassets0.assets,
// with authentic ECDS top speed tiers (REVENTIN ~337 KM/H, BAYLON ~415 KM/H, ALIGERA ~405 KM/H, trucks ~255-295 KM/H).
inline constexpr PlayableCarSpec playable_cars[] = {
 {"",                    "REVENTIN",      1.06f, 1.04f, 0, 0.50f, {0.545f, 0.545f, 0.545f}, true},  // id=1
 {"cars/tungsten.bin",   "TUNGSTEN",      1.10f, 1.10f, 0, 0.49f, {0.000f, 0.243f, 0.831f}, true},  // id=2
 {"cars/nisun.bin",      "NISUN GTR",     1.08f, 1.06f, 0, 0.50f, {0.000f, 0.635f, 0.000f}, true},  // id=3
 {"cars/laferroti.bin",  "LAFERROTI",     1.16f, 1.18f, 0, 0.52f, {0.996f, 0.000f, 0.031f}, true},  // id=5
 {"cars/baylon.bin",     "BAYLON",        1.25f, 1.28f, 0, 0.48f, {0.957f, 0.322f, 0.000f}, true},  // id=6
 {"cars/buggy.bin",      "MONSTER TRUCK", 1.02f, 0.84f, 1, 0.42f, {0.000f, 0.000f, 0.000f}, false}, // id=7
 {"cars/suv2.bin",       "X-SUV",         1.02f, 0.88f, 1, 0.45f, {0.545f, 0.545f, 0.545f}, true},  // id=9
 {"cars/buhaira.bin",    "BUHAIRA",       1.18f, 1.20f, 0, 0.51f, {0.486f, 0.458f, 0.421f}, true},  // id=10
 {"cars/hurraca.bin",    "HURRACA",       1.12f, 1.12f, 0, 0.51f, {1.000f, 0.669f, 0.000f}, true},  // id=11
 {"cars/traptor.bin",    "TRAPTOR",       1.04f, 0.86f, 1, 0.43f, {1.000f, 0.167f, 0.000f}, true},  // id=12
 {"cars/piper.bin",      "PIPER",         1.06f, 1.04f, 0, 0.48f, {0.502f, 0.000f, 0.000f}, true},  // id=13
 {"cars/rubito.bin",     "RUBITO",        1.00f, 0.82f, 1, 0.44f, {0.448f, 1.000f, 0.000f}, true},  // id=14
 {"cars/aligera.bin",    "ALIGERA",       1.22f, 1.25f, 0, 0.49f, {0.000f, 0.332f, 0.890f}, true},  // id=15
 {"cars/camaron.bin",    "CAMARON",       1.04f, 1.00f, 0, 0.47f, {0.056f, 0.242f, 0.494f}, true},  // id=16
 {"cars/limpeza.bin",    "LIMPEZA",       1.00f, 0.96f, 0, 0.51f, {0.000f, 0.129f, 0.502f}, true},  // id=18
 {"cars/meven.bin",      "MEVEN",         1.14f, 1.14f, 0, 0.51f, {0.753f, 0.753f, 0.753f}, true},  // id=19
 {"cars/recho.bin",      "RECHO",         1.00f, 0.96f, 0, 0.50f, {0.502f, 0.502f, 0.502f}, true},  // id=23
 {"cars/treseteta.bin",  "TRESETETA",     1.04f, 1.02f, 0, 0.50f, {0.808f, 0.472f, 0.086f}, true},  // id=24
 {"cars/quattro.bin",    "QUATTRO",       1.06f, 1.04f, 0, 0.50f, {0.753f, 0.201f, 0.000f}, true},  // id=25
 {"cars/grumerati.bin",  "GRUMERATI",     1.08f, 1.06f, 0, 0.49f, {1.000f, 1.000f, 1.000f}, true},  // id=38
 {"cars/porfist.bin",    "PORFIST",       1.06f, 0.92f, 1, 0.46f, {0.000f, 0.153f, 0.451f}, true},  // id=42
 {"cars/proteus.bin",    "PROTEUS",       1.15f, 1.16f, 0, 0.52f, {0.141f, 0.141f, 0.141f}, true},  // id=45
 {"cars/skimal.bin",     "SKIMAL",        1.10f, 1.10f, 0, 0.50f, {0.047f, 0.419f, 1.000f}, true},  // id=46
 {"cars/zacab.bin",      "ZACAB",         1.14f, 1.14f, 0, 0.50f, {1.000f, 1.000f, 1.000f}, true},  // id=47
 {"cars/sorvete.bin",    "SORVETE",       1.08f, 1.08f, 0, 0.48f, {1.000f, 0.708f, 0.020f}, true},  // id=48
 {"cars/homer.bin",      "HOMER SUV",     0.98f, 0.78f, 1, 0.42f, {1.000f, 0.852f, 0.000f}, true},  // id=111
};
inline constexpr int playable_car_count = 26;
inline constexpr const char* npc_car_files[] = {
 "npc/dispatch.bin",
 "npc/lumpi.bin",
 "npc/passena.bin",
};
inline constexpr int npc_car_count = 3;
// Exact CarsColors::colorGroup0 palette extracted from original level4.
inline constexpr float npc_colors[10][3] = {
 {0.676f, 0.075f, 0.075f}, // Crimson Red
 {0.794f, 0.693f, 0.269f}, // Warm Gold
 {0.247f, 0.159f, 0.471f}, // Indigo Blue
 {0.221f, 0.164f, 0.164f}, // Dark Maroon
 {0.456f, 0.721f, 0.710f}, // Ice Cyan
 {0.064f, 0.302f, 0.113f}, // Forest Green
 {0.500f, 0.288f, 0.125f}, // Copper Brown
 {0.199f, 0.188f, 0.188f}, // Dark Graphite
 {0.537f, 0.537f, 0.537f}, // Metallic Silver
 {1.000f, 1.000f, 1.000f}, // Pure White
};
inline constexpr int npc_color_count = 10;
}
