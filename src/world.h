// Things that live inside the game's own scene: the wardrobe at the depth of its owner, snow on the floor, footprints.
// They are ordinary temporary Unity objects. Crates, walls, darkness and fog cover them exactly like they cover the game's own pictures.
#pragma once
#include "scene.h"
#include "il2cpp.h"

bool WorldSymbols();                          // looks the classes and methods up; false = the overlay draws the wardrobe instead
bool WorldReady();
// place: the lobby or the map that is loaded right now, null = none. seen: every player the game is drawing.
// The local player in a cutscene: a picture of the game that our skin stands in for.
struct Act {
    Obj* body = nullptr; std::vector<Obj*> parts;   // parts: everything that has to rest, the body included
    int clip = 0; float delay = 0;                  // delay: stands for so long before the clip begins
    float x = 0, feet = 0, h = 0, alpha = 1;        // in the units of the body's own transform
    bool left = false, still = false;               // still: the last picture of the clip at once
};
struct WorldTick { const std::vector<Act>* acts = nullptr; Obj* place = nullptr; int state = kStateMenu; bool meetsWorld = false; const std::vector<Seen>* seen = nullptr; double now = 0; float dt = 0; };
void WorldFrame(const WorldTick& t, const VisualSettings& v, Scene& out);
const std::vector<void*>& WorldSkinned();     // whose own picture has to rest, because a skin was drawn instead in this frame
const std::vector<void*>& WorldRested();      // the same for the cutscenes: the pictures themselves
void WorldClear();                            // destroys everything that was created
bool EngineBlocked(float ax, float ay, float bx, float by);   // engine.cpp: a wall or an object a player cannot walk through
