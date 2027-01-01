// Whole-character skins: a sheet of ready pictures made by blender/skins.py from the 3D models, and the choice of the picture.
#pragma once
#include "common.h"
#include "paint.h"
#include <memory>

enum { kSkinNone, kSkinPudge, kSkinFiend, kSkinTerror, kSkinMarci, kSkinAgnes, kSkinNagant, kSkinBrood, kSkinCount };
enum { cIdle, cWalk, cKill, cVentIn, cGhost, cClimb, cWin, cFly, cDeath, cVentOut };   // the same order as in blender/skins.py
struct SkinState { int clip = 0; double began = 0, seen = 0; float walk = 0, timer = -1; };

std::shared_ptr<const TileSet> SkinSheet(int skin);   // 8 x 10 cells of 384 pixels, size = 0 if the picture is broken. Only the last one stays in memory
const TileSet& SkinCards();                   // one row: every skin standing, in the cell of its number
int SkinStep(SkinState& s, const Seen& p, float speed, double now, float dt);   // the cell to show
void SkinShape(std::vector<PV>& out, int cell, const Seen& p, float k);         // p: the character of the game, k: own size
void SkinCard(std::vector<PV>& out, int skin, const Seen& p);
int SkinPlay(int clip, double sec);           // a clip on its own, for the cutscenes
void SkinFit(Seen& p, float ppu);             // the aura, the ring and the pet follow the taller skin
