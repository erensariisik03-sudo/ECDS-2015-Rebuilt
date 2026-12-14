#pragma once
#include <array>

namespace extreme::original {

struct ExtraCollectible {
 float x, y, z;
 int model_idx; // 0=MiniLimpeza, 1=MiniBaylon, 2=MiniHomer
};

// All 25 additional collectible miniature toy cars extracted from original Unity
// level1 (MiniLimpeza x5), level8 (MiniBaylon x10), and level14 (MiniHomer x10),
// aligned into world.bin coordinate space via the verified (-388.77, +4.60, +175.08) offset.
// Combined with the 10 MiniBuhaira meshes baked into world.bin, all 35 collectibles are present!
inline constexpr ExtraCollectible extra_collectibles[] = {
 // level1 — MiniLimpeza (5)
 { 164.53f,  0.61f, 377.98f, 0},
 {-431.35f,  8.13f, 643.40f, 0},
 { 434.16f,  2.75f, 750.81f, 0},
 {-172.26f,  5.04f, 191.67f, 0},
 { 586.53f, 12.93f, 902.68f, 0},

 // level8 — MiniBaylon (10, City)
 { 138.46f,  9.94f, 253.99f, 1},
 {-125.92f, 10.09f, 144.51f, 1},
 { 228.66f, 15.57f, 148.27f, 1},
 {  89.78f, 20.69f,  10.07f, 1},
 {-243.29f,  7.09f, 206.08f, 1},
 { 189.93f, 10.85f, 225.30f, 1},
 { -67.50f, -0.03f,   3.68f, 1},
 {  -0.44f, 23.68f,  89.37f, 1},
 {-180.43f, 12.88f, 116.30f, 1},
 {  28.33f,  6.25f, 177.15f, 1},

 // level14 — MiniHomer (10, Offroad/Forest)
 {-625.87f, 18.93f, 804.67f, 2},
 {-658.57f, 37.49f, 623.75f, 2},
 {-668.12f,  8.48f, 477.66f, 2},
 {-563.17f, -1.00f, 767.08f, 2},
 {-630.53f, 69.49f, 517.08f, 2},
 {-808.67f,  2.08f, 988.63f, 2},
 {-683.75f, 43.35f, 875.42f, 2},
 {-289.54f, 26.20f, 663.57f, 2},
 {-533.24f, 32.94f, 883.57f, 2},
 {-706.59f, 15.07f, 775.14f, 2},
};
inline constexpr int extra_collectible_count = int(sizeof(extra_collectibles) / sizeof(extra_collectibles[0]));

} // namespace extreme::original
