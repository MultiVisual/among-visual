// Whole-character skins: a sheet of ready pictures made by blender/skins.py from the 3D models, and the choice of the picture.
#pragma once
#include "common.h"
#include "paint.h"

enum { kSkinNone, kSkinPudge, kSkinFiend, kSkinCount };
struct SkinState { int clip = 0; double began = 0, seen = 0; float walk = 0, timer = -1; };

const TileSet& SkinSheet(int skin);           // 8 x 6 cells of 256 pixels, size = 0 if the picture is broken
int SkinStep(SkinState& s, const Seen& p, float speed, double now, float dt);   // the cell to show
void SkinShape(std::vector<PV>& out, int cell, const Seen& p, float k);         // p: the character of the game, k: own size
void SkinFit(Seen& p, int skin, float ppu);   // where the wardrobe sits on the skin
