#include "skin.h"
#include "cosmetics.h"
#include "assets.h"
#include <objidl.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>

// The same order and speeds as in blender/skins.py
static const struct { int first, count; float fps; } kClips[] = { { 0, 8, 8 }, { 8, 12, 16 }, { 20, 10, 15 }, { 30, 8, 16 }, { 38, 8, 8 },
    { 46, 8, 10 }, { 54, 8, 10 }, { 62, 8, 10 }, { 70, 10, 12 }, { 30, 8, 16 } };
static const int kCols = 8, kRows = 10, kCell = 384;
static const float kCellUnits = 3.2f, kModelTall = 1.72f, kFloorLine = 0.166f;   // the camera of the sheet: units across a cell, height of the model, the floor from below
static const float kTall = 1.15f;             // a skin against the game's character

static TileSet Load(int id, int rows) {
    TileSet t;
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&Load, &self);
    HRSRC r = FindResourceW(self, MAKEINTRESOURCEW(id), RT_RCDATA);
    HGLOBAL data = r ? LoadResource(self, r) : nullptr;
    DWORD n = r ? SizeofResource(self, r) : 0;
    HGLOBAL copy = data ? GlobalAlloc(GMEM_MOVEABLE, n) : nullptr;
    if (!copy) return t;
    memcpy(GlobalLock(copy), LockResource(data), n); GlobalUnlock(copy);
    ULONG_PTR token = 0; Gdiplus::GdiplusStartupInput in;
    if (Gdiplus::GdiplusStartup(&token, &in, nullptr) != Gdiplus::Ok) { GlobalFree(copy); return t; }
    IStream* s = nullptr;
    if (SUCCEEDED(CreateStreamOnHGlobal(copy, TRUE, &s))) {
        Gdiplus::Bitmap pic(s); Gdiplus::BitmapData d{};
        int w = pic.GetWidth(), h = pic.GetHeight(); Gdiplus::Rect all(0, 0, w, h);
        if (w == kCols * kCell && h == rows * kCell && pic.LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d) == Gdiplus::Ok) {
            std::vector<unsigned> px((size_t)w * h);
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { unsigned c = ((unsigned*)((BYTE*)d.Scan0 + (ptrdiff_t)y * d.Stride))[x]; px[(size_t)y * w + x] = (c & 0xFF00FF00) | (c >> 16 & 255) | (c & 255) << 16; }
            pic.UnlockBits(&d);
            t.size = w; t.high = h; t.level.push_back(std::move(px));
        }
        s->Release();
    } else GlobalFree(copy);
    Gdiplus::GdiplusShutdown(token);
    for (int w = t.size, h = t.high; w > 1 || h > 1;) {   // smaller copies, weighted by alpha so the edge keeps its colour
        const std::vector<unsigned>& a = t.level.back(); int nw = (std::max)(1, w / 2), nh = (std::max)(1, h / 2);
        std::vector<unsigned> b((size_t)nw * nh);
        for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) {
            unsigned sum[4] = {};
            for (int k = 0; k < 4; k++) {
                unsigned c = a[(size_t)(std::min)(h - 1, y * 2 + (k >> 1)) * w + (std::min)(w - 1, x * 2 + (k & 1))], al = c >> 24;
                sum[3] += al; for (int i = 0; i < 3; i++) sum[i] += (c >> i * 8 & 255) * al;
            }
            unsigned al = sum[3], o = (al + 2) / 4 << 24;
            if (al) for (int i = 0; i < 3; i++) o |= (sum[i] + al / 2) / al << i * 8;
            b[(size_t)y * nw + x] = o;
        }
        t.level.push_back(std::move(b)); w = nw; h = nh;
    }
    return t;
}
std::shared_ptr<const TileSet> SkinSheet(int skin) {   // asked for by the menu and by the game's thread
    static std::mutex lock; static std::shared_ptr<const TileSet> none = std::make_shared<TileSet>(), last = none; static int have = kSkinNone;
    if (skin <= kSkinNone || skin >= kSkinCount) return none;
    std::lock_guard<std::mutex> hold(lock);
    if (have != skin) { last = none; last = std::make_shared<TileSet>(Load(RES_SKIN + skin, kRows)); have = skin; if (!last->size) Log("skin %d: the picture did not open", skin); }
    return last;
}
const TileSet& SkinCards() { static const TileSet t = Load(RES_SKIN, 1); return t; }

static bool Loops(int c) { return c == cIdle || c == cWalk || c == cGhost || c == cClimb || c == cWin || c == cFly; }
int SkinPlay(int clip, double sec) {
    const auto& c = kClips[clip];
    int i = (std::max)(0, (int)(sec * c.fps));
    i = Loops(clip) ? i % c.count : (std::min)(c.count - 1, i);
    return c.first + (clip == cVentOut ? c.count - 1 - i : i);
}

int SkinStep(SkinState& s, const Seen& p, float speed, double now, float dt) {
    bool gap = s.seen > 0 && now - s.seen > 0.25;
    bool struck = !gap && s.timer >= 0 && s.timer < 0.05f && p.killTimer > s.timer + 2;   // the cooldown starts over: that was a hit
    auto play = [&](int c) { s.clip = c; s.began = now; };
    auto over = [&] { return now - s.began >= kClips[s.clip].count / kClips[s.clip].fps; };
    s.walk += (std::min)(speed, 6.f) * dt / 1.9f; s.walk -= floorf(s.walk);   // a full pair of steps every 1.9 units
    if (p.ghost) { if (s.clip != cGhost) play(cGhost); }
    else if (p.venting) { if (s.clip != cVentIn) play(cVentIn); }
    else if (s.clip == cVentIn && gap) play(cVentOut);
    else if (p.climbing) { if (s.clip != cClimb) play(cClimb); }
    else if (p.landing) { if (s.clip != cWin) play(cWin); }
    else if (struck) play(cKill);
    else if ((s.clip != cKill && s.clip != cVentOut) || over()) { int c = speed > 0.25f ? cWalk : cIdle; if (s.clip != c) play(c); }
    s.seen = now; s.timer = p.killTimer;
    const auto& c = kClips[s.clip];
    return s.clip == cWalk ? c.first + (int)(s.walk * c.count) % c.count : SkinPlay(s.clip, now - s.began);
}

static void Shape(std::vector<PV>& out, int cell, int rows, const Seen& p, float k) {
    float size = p.h * kTall * k * kCellUnits / kModelTall, feet = p.gy + p.h * 0.5f;
    float x0 = p.x - size / 2, x1 = p.x + size / 2, y1 = feet + size * kFloorLine, y0 = y1 - size;
    const float e = 0.5f / kCell;               // half a pixel inside, so the neighbours stay away
    float u0 = (cell % kCols + e) / kCols, u1 = (cell % kCols + 1 - e) / kCols, v0 = (cell / kCols + e) / rows, v1 = (cell / kCols + 1 - e) / rows;
    if (p.dir < 0) std::swap(u0, u1);
    Pen n; n.out = &out; unsigned c = Pack(kWhite, p.alpha);
    n.Put({ x0, y0 }, c, u0, v0, kModeTile); n.Put({ x1, y0 }, c, u1, v0, kModeTile); n.Put({ x1, y1 }, c, u1, v1, kModeTile);
    n.Put({ x0, y0 }, c, u0, v0, kModeTile); n.Put({ x1, y1 }, c, u1, v1, kModeTile); n.Put({ x0, y1 }, c, u0, v1, kModeTile);
}

void SkinShape(std::vector<PV>& out, int cell, const Seen& p, float k) { Shape(out, cell, kRows, p, k); }
void SkinCard(std::vector<PV>& out, int skin, const Seen& p) { Shape(out, skin, 1, p, 1); }

void SkinFit(Seen& p, float ppu) {
    float up = p.h * (kTall - 1) / 2;
    p.y = p.gy - up; p.gy -= up; p.h *= kTall;   // the skin does not jump with the hidden sprite
    if (ppu > 0) { p.gwy += up / ppu; p.wy = p.gwy; }
    p.skinned = true;
}
