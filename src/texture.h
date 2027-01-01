// Materials drawn by code: one 512 x 512 atlas of sixteen tiles, shared by the game, the overlay and the menu preview.
#pragma once
#include <vector>

enum Tile { tSolid, tDisc, tGlow, tFoot, tKnit, tFur, tFeather, tLeather, tMetal, tHorn, tIce, tSatin, tRope, tVelvet };
static const int kAtlas = 512, kTile = 128;

struct TileSet { int size = 0, high = 0; std::vector<std::vector<unsigned>> level; };   // RGBA bytes, all mip levels; high = 0: a square
const TileSet& Materials();
const TileSet& SnowPicture();   // 512 x 512, repeats without a seam

inline float TileU(int tile, float u) { return ((tile & 3) + 0.03f + 0.94f * u) / 4; }   // u, v inside the tile, 0..1
inline float TileV(int tile, float v) { return ((tile >> 2) + 0.03f + 0.94f * v) / 4; }
