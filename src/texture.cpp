#include "texture.h"
#include <algorithm>
#include <cmath>

static float Clamp(float v) { return v < 0 ? 0.f : v > 1 ? 1.f : v; }
static float Rnd(int x, int y, int s) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u; h = (h ^ h >> 13) * 1274126177u; return ((h ^ h >> 16) & 0xFFFF) / 65535.f; }
static int Wrap(int a, int n) { a %= n; return a < 0 ? a + n : a; }
static float Smooth(float a, float b, float v) { v = Clamp((v - a) / (b - a)); return v * v * (3 - 2 * v); }

// Repeating value noise with nx by ny cells.
static float Value(float u, float v, int nx, int ny, int s) {
    float x = u * nx, y = v * ny; int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto at = [&](int a, int b) { return Rnd(Wrap(a, nx), Wrap(b, ny), s); };
    float a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * fx, b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
}
// Repeating cells: distance to the nearest edge and the number of the cell.
static float Cells(float u, float v, int n, int s, float& id) {
    float x = u * n, y = v * n, d1 = 9, d2 = 9; int ix = (int)floorf(x), iy = (int)floorf(y);
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        int a = Wrap(ix + i, n), b = Wrap(iy + j, n);
        float dx = ix + i + 0.15f + 0.7f * Rnd(a, b, s) - x, dy = iy + j + 0.15f + 0.7f * Rnd(a, b, s + 1) - y, d = sqrtf(dx * dx + dy * dy);
        if (d < d1) { d2 = d1; d1 = d; id = Rnd(a, b, s + 2); } else if (d < d2) d2 = d;
    }
    return d2 - d1;
}
static float Fr(float v) { return v - floorf(v); }

static float Height(int tile, float u, float v) {
    switch (tile) {
    case tKnit: {   // rows of V-shaped stitches
        float c = Fr(u * 6), side = fabsf(c - 0.5f) * 2, r = Fr(v * 8 + side * 0.55f), across = sinf(c < 0.5f ? c * 2 * 3.1416f : (c - 0.5f) * 2 * 3.1416f);
        return powf(Clamp(sinf(r * 3.1416f)), 0.7f) * powf(Clamp(across), 0.6f);
    }
    case tFur: return 0.55f * Value(u + 0.05f * sinf(v * 6.283f), v, 26, 5, 3) + 0.30f * Value(u + 0.04f * sinf(v * 12.566f), v, 46, 9, 5) + 0.35f * Value(u, v, 6, 5, 9);
    case tFeather: {   // barbs run from the shaft outwards; v goes along the feather
        float d = fabsf(u - 0.5f) * 2, line = 0.5f + 0.5f * sinf((v * 11 - d * 1.6f) * 6.283f), gap = Value(u, v, 2, 7, 4) > 0.80f ? 0.35f : 0.f;
        return d < 0.10f ? 1.15f - d * 2 : 0.35f + 0.55f * line * (1 - 0.3f * d) - gap * d;
    }
    case tLeather: { float id, e = Cells(u, v, 7, 11, id), f = Cells(u, v, 17, 21, id); return 0.65f * Smooth(0, 0.30f, e) + 0.35f * Smooth(0, 0.35f, f); }
    case tMetal: {   // an engraved band of diamonds between two grooves
        float d = fabsf(Fr(u * 4) - 0.5f) + fabsf(v - 0.5f) * 1.6f, groove = Smooth(0.02f, 0.05f, fabsf(v - 0.12f)) * Smooth(0.02f, 0.05f, fabsf(v - 0.88f));
        return 0.55f * groove + 0.38f * Smooth(0.30f, 0.24f, d) - 0.18f * Smooth(0.12f, 0.07f, d) + 0.10f * Value(u, v, 4, 64, 8);
    }
    case tHorn: return 0.6f * powf(0.5f + 0.5f * sinf(v * 7 * 6.283f + Value(u, v, 5, 5, 2) * 1.6f), 0.6f) + 0.3f * Value(u, v, 24, 3, 6);
    case tIce: { float id = 0, e = Cells(u, v, 5, 31, id); return 0.55f * id + 0.45f * Smooth(0, 0.10f, e); }
    case tSatin: return 0.5f + 0.32f * sinf((u + v) * 6.283f) + 0.13f * sinf((u * 2 - v) * 6.283f + 1) + 0.06f * Value(u, v, 60, 4, 7);
    case tRope: { float r = Fr(u * 5 + v * 1.0f); return powf(Clamp(sinf(r * 3.1416f)), 0.6f) * 0.8f + 0.2f * Value(u, v, 30, 30, 3); }
    case tVelvet: return 0.6f * Value(u, v, 5, 5, 15) + 0.4f * Value(u, v, 40, 40, 16);
    }
    return 1;
}
struct Feel { float mean, wide, relief; };   // average light, contrast of the height itself, strength of the slopes
static Feel FeelOf(int t) {
    switch (t) {
    case tKnit: return { 0.74f, 0.26f, 1.3f }; case tFur: return { 0.70f, 0.40f, 1.7f }; case tFeather: return { 0.70f, 0.30f, 1.1f };
    case tLeather: return { 0.68f, 0.30f, 1.4f }; case tMetal: return { 0.72f, 0.26f, 2.2f }; case tHorn: return { 0.62f, 0.38f, 1.2f };
    case tIce: return { 0.70f, 0.30f, 1.0f }; case tSatin: return { 0.66f, 0.38f, 0.8f }; case tRope: return { 0.60f, 0.40f, 1.2f }; case tVelvet: return { 0.78f, 0.22f, 1.0f };
    }
    return { 1, 0, 0 };
}

static unsigned Rgba(float r, float g, float b, float a) { auto q = [](float v) { return (unsigned)(Clamp(v) * 255 + 0.5f); }; return q(r) | q(g) << 8 | q(b) << 16 | q(a) << 24; }

static unsigned Foot(float u, float v) {   // a sole pressed into snow: dark inside, a bright rim where the snow was pushed up. The toe points to v = 0
    auto dist = [](float x, float y) {   // sole and heel
        float ax = (x - 0.5f) / 0.215f, ay = (y - 0.36f) / 0.255f, bx = (x - 0.5f) / 0.170f, by = (y - 0.745f) / 0.150f;
        return (std::min)((sqrtf(ax * ax + ay * ay) - 1) * 0.22f, (sqrtf(bx * bx + by * by) - 1) * 0.16f);
    };
    float d = dist(u, v), in = Smooth(0.012f, -0.022f, d), rim = Smooth(0.0f, 0.02f, d) * Smooth(0.105f, 0.03f, d);
    float gx = dist(u + 0.01f, v) - dist(u - 0.01f, v), gy = dist(u, v + 0.01f) - dist(u, v - 0.01f), g = sqrtf(gx * gx + gy * gy) + 1e-5f;
    float lit = (gx * -0.6f + gy * -0.8f) / g;                  // light comes from the top left
    float wall = in * Smooth(-0.085f, -0.01f, d);               // the inner wall: shaded at the top left, bright opposite
    float tread = 0.5f + 0.5f * sinf(v * 62);
    float s = 0.60f - 0.24f * wall * lit - 0.07f * tread * (1 - wall);
    float a = in * 0.88f, r = s * 0.90f, gr = s * 0.99f, b = s * 1.20f;
    if (rim > 0 && in < 0.5f) { float w = lit > 0 ? 1.f : 0.66f; r = w * 0.97f; gr = w * 0.99f; b = w < 1 ? 0.84f : 1.f; a = rim * (lit > 0 ? 0.85f : 0.55f); }
    return Rgba(r, gr, b, a);
}

static void Mips(TileSet& p) {
    for (int n = p.size / 2; n >= 1; n /= 2) {
        const std::vector<unsigned>& f = p.level.back(); std::vector<unsigned> t((size_t)n * n);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            unsigned q[4] = { f[(size_t)y * 2 * n * 2 + x * 2], f[(size_t)y * 2 * n * 2 + x * 2 + 1], f[((size_t)y * 2 + 1) * n * 2 + x * 2], f[((size_t)y * 2 + 1) * n * 2 + x * 2 + 1] };
            unsigned a = 0, o = 0; for (unsigned c : q) a += c >> 24;
            for (int s = 0; s < 24; s += 8) { unsigned k = 0; for (unsigned c : q) k += (c >> s & 255) * (a ? c >> 24 : 1); o |= (a ? k / a : k / 4) << s; }   // colour of clear pixels does not count
            t[(size_t)y * n + x] = o | (a + 2) / 4 << 24;
        }
        p.level.push_back(std::move(t));
    }
}

const TileSet& Materials() {
    static const TileSet made = [] {
        TileSet p; p.size = kAtlas; p.level.emplace_back((size_t)kAtlas * kAtlas, 0xFFFFFFFFu);
        for (int t = 0; t < 16; t++) for (int y = 0; y < kTile; y++) for (int x = 0; x < kTile; x++) {
            // The border repeats the opposite side a little, the same 3 percent TileU leaves out.
            float u = ((x + 0.5f) / kTile - 0.03f) / 0.94f, v = ((y + 0.5f) / kTile - 0.03f) / 0.94f;
            unsigned c = 0xFFFFFFFFu;
            if (t == tDisc || t == tGlow) {
                float dx = u * 2 - 1, dy = v * 2 - 1, r = sqrtf(dx * dx + dy * dy);
                c = Rgba(1, 1, 1, t == tDisc ? Clamp((1 - r) * 30) : Clamp(1 - r) * Clamp(1 - r));
            } else if (t == tFoot) c = Foot(u, v);
            else if (t >= tKnit && t <= tVelvet) {
                const float e = 1.f / kTile; Feel f = FeelOf(t);
                float h = Height(t, u, v), hx = Height(t, u + e, v) - Height(t, u - e, v), hy = Height(t, u, v + e) - Height(t, u, v - e);
                float s = f.mean + f.wide * (h - 0.35f) + f.relief * 0.35f * (hx * 0.6f + hy * 0.8f);
                float cool = (0.8f - s) * 0.10f;   // shadows lean to blue, like in a painting
                c = Rgba(s - cool * 0.6f, s - cool * 0.3f, s + cool, 1);
            }
            p.level[0][((size_t)(t >> 2) * kTile + y) * kAtlas + (size_t)(t & 3) * kTile + x] = c;
        }
        Mips(p);
        return p;
    }();
    return made;
}

const TileSet& SnowPicture() {
    static const TileSet made = [] {
        const int n = 512; TileSet p; p.size = n; p.level.emplace_back((size_t)n * n);
        auto h = [](float u, float v) {
            float w = 0.06f * sinf(v * 6.283f) + 0.03f * sinf(u * 12.566f);
            float drift = 0.5f + 0.5f * sinf((v * 5 + u * 1.0f + 0.9f * Value(u, v, 3, 3, 40)) * 6.283f);
            return 1.10f * Value(u + w, v, 4, 4, 41) + 0.55f * Value(u, v, 9, 9, 42) + 0.16f * drift + 0.10f * Value(u, v, 40, 40, 43) + 0.045f * Value(u, v, 150, 150, 44);
        };
        std::vector<float> f((size_t)n * n);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) f[(size_t)y * n + x] = h((x + 0.5f) / n, (y + 0.5f) / n);
        auto at = [&](int x, int y) { return f[(size_t)Wrap(y, n) * n + Wrap(x, n)]; };
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            float gx = at(x + 2, y) - at(x - 2, y), gy = at(x, y + 2) - at(x, y - 2);   // row 0 is the bottom in the game, so up is +y
            float s = 0.89f + 0.065f * (at(x, y) - 0.9f) + 1.05f * (gx * 0.55f - gy * 0.8f);
            float spark = Rnd(x, y, 77) > 0.9975f ? 0.14f : 0;
            s = (std::max)(0.70f, (std::min)(1.f, s + spark));
            float cool = 1 - s;
            p.level[0][(size_t)y * n + x] = Rgba(s - cool * 0.42f, s - cool * 0.10f, s + cool * 0.45f, 1);
        }
        Mips(p);
        return p;
    }();
    return made;
}
