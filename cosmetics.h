// Draws the wardrobe of one character from the 256-byte look. Knows nothing about the game or the network.
#pragma once
#include "look.h"
#include "paint.h"
#include <deque>

// Measured in Among Us (Unity 2022.3.44f1) from its own sprites and frames, in world units at the usual sprite scale of 0.35.
static const float kBodyHeight = 0.65f;    // from the top of the head to the soles
static const float kNameHeight = 0.70f;    // the nickname above the character's position
// px, py: position of the player. midY, halfY: bounds of the body sprite. raise: own fine tuning, 0 = none.
void Place(Seen& s, const WorldView& v, float px, float py, float midY, float halfY, float scale, float raise);

struct Salute { bool on = false; double began = 0; BYTE style = 0, seed = 0; float wx = 0, wy = 0; };

struct WearState {              // what has to be remembered between frames for one character
    float lastX = 0, lastY = 0, speed = 0, face = 1;
    float petX = 0, petY = 0;
    double phase = 0, step = 0, seen = 0;
    bool started = false;
    float badge = 0;
    struct Mark { float x, y, born, size, turn; BYTE kind; };
    std::deque<Mark> trail;
};

Rgb TintAt(const LookTint& t, float k, double now);
Rgb HsvRgb(float h, float s, float v);

void WearStep(WearState& s, const Look& l, const Seen& p, double now, float dt);
void WearTrail(std::vector<PV>& out, const WearState& s, const Look& l, const WorldView& w, float h, double now, float alpha);
void WearBack(std::vector<PV>& out, const WearState& s, const Look& l, const Seen& p, double now);
void WearFront(std::vector<PV>& out, const WearState& s, const Look& l, const Seen& p, const WorldView& w, double now);
void DrawSalute(std::vector<PV>& out, float x, float y, float size, const Look& l, BYTE style, BYTE seed, float t);   // t in seconds, 0..3.2
void DrawCrewmate(std::vector<PV>& out, float x, float y, float h, float dir, Rgb body, double now, float walk);      // stand-in for the preview and the tests
void PetShape(const Pen& p, int kind, float x, float y, float r, const LookTint& t, double now);
