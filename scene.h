// One frame of the game as the drawing code needs it. Built on the main thread, consumed by the render thread.
#pragma once
#include "look.h"

struct Actor {
    Seen p;
    Look look{};
    bool badge = false;             // also runs Among Visual
    bool wear = true, tag = true;   // what the player chose to see
    ULONGLONG fireAt = 0;           // GetTickCount64 of the salute, 0 = none
};

struct Scene {
    int state = kStateMenu;
    WorldView view;
    bool worldVisible = false;      // no meeting, map, minigame, chat or menu above the world
    bool solid = false;             // the game itself draws the wardrobe, at the depth of the character
    std::vector<Actor> actors;
    bool photo = false;
    bool chat = false;              // letters belong to the chat, so letter hotkeys rest
    ULONGLONG celebrate = 0;        // screen-wide salute: victory or the start of a meeting
};

struct IDXGISwapChain;
void OverlayDraw(IDXGISwapChain* sc, const Scene& s, const VisualSettings& v, const StyleSettings& y, const RuntimeStatus& st, double now, float dt);
void OverlayReset();
void SceneSet(Scene&& s);
bool OverlayInstall();
bool OverlayRemove();     // false = somebody else hooked on top, the module has to stay
void OverlayShot();       // copy the next frame without the HUD to the clipboard
extern volatile LONG g_shotDone;   // 1 copied, -1 failed

// others.cpp: matches the people heard over the network with the people on the screen
struct RoomInfo { std::wstring code; std::vector<UINT64> people; UINT64 me = 0; };   // the code is hashed at once and dropped
void OthersTick(const RoomInfo& room, const std::vector<Seen>& seen, Scene& out);
void OthersStop();
void OthersMinimised(bool yes);
bool SaluteNow();         // false = still cooling down
