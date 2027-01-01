// The only part that reads the game. Everything runs on Unity's main thread.
#pragma once
#include "scene.h"
#include "il2cpp.h"

struct Feature { const wchar_t* name; bool ok; };

bool EngineSymbols(HMODULE game);           // resolves classes, methods and fields; false = the mod cannot work at all
extern const char* const kIcalls[];         // Unity's native functions, resolved separately because they need a running engine
extern const int kIcallCount;
std::vector<Feature> EngineFeatures();
bool EngineInit(HMODULE game);
struct EngineWish { VisualSettings v; bool photo = false; };
void EngineFrame(const EngineWish& w, Scene& out, RoomInfo& room);
void EngineShutdown();                      // puts back the camera size and the game's UI camera
bool EngineZoomAllowed();
