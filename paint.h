// Vector shapes as triangles with soft edges. The same list is drawn by Direct3D in the game
// and by a small software rasteriser in the menu preview, so both always look alike.
#pragma once
#include "theme.h"
#include "texture.h"
#include <vector>
#include <cmath>

enum { kModeAtlas, kModeSolid, kModeDisc, kModeGlow, kModeTile };
struct PV { float x, y, u, v; unsigned c; float mx, my, mode; };   // kModeTile: u, v point into Materials(). c = RGBA bytes, mx/my = body space (mx > 900: no mask)
struct V2 { float x, y; };

static const float kPi = 3.14159265f;

inline unsigned Pack(Rgb c, float a) {
    auto b = [](float v) { return (unsigned)(v < 0 ? 0 : v > 255 ? 255 : v); };
    return b(c.r) | b(c.g) << 8 | b(c.b) << 16 | b(a * 255.f + 0.5f) << 24;
}
inline unsigned Clear(unsigned c) { return c & 0xFFFFFF; }

// How far a point is outside the crewmate silhouette, in body heights. Negative = inside.
inline float BodyDistance(float x, float y) {
    auto box = [&](float cx, float cy, float hx, float hy, float r) {
        float qx = fabsf(x - cx) - hx + r, qy = fabsf(y - cy) - hy + r;
        float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0, in = qx > qy ? qx : qy;
        return sqrtf(ox * ox + oy * oy) + (in < 0 ? in : 0) - r;
    };
    float a = box(0.04f, -0.06f, 0.305f, 0.44f, 0.27f), b = box(0.04f, 0.30f, 0.305f, 0.20f, 0.08f), c = box(-0.31f, 0.01f, 0.10f, 0.28f, 0.09f);
    return a < b ? (a < c ? a : c) : (b < c ? b : c);
}

struct Pen {
    std::vector<PV>* out = nullptr;
    float ox = 0, oy = 0, s = 1, dir = 1, alpha = 1;
    float face = 1;        // where the character looks; dir also mirrors single wings
    bool behind = false;   // cut by the body silhouette, so wings and capes look like they are at the back
    float turn = 0;        // rotation around px, py (body units)
    float px = 0, py = 0;

    V2 At(V2 p) const {
        if (turn != 0) {
            float k = cosf(turn), n = sinf(turn), x = p.x - px, y = p.y - py;
            p = { px + x * k - y * n, py + x * n + y * k };
        }
        return { ox + dir * p.x * s, oy + p.y * s };
    }
    unsigned C(Rgb c, float a) const { return Pack(c, a * alpha); }
    void Put(V2 q, unsigned c, float u = 0, float v = 0, int mode = kModeSolid) const {
        float mx = 1000, my = 0;
        if (behind) { mx = (q.x - ox) / s * face; my = (q.y - oy) / s; }
        out->push_back({ q.x, q.y, u, v, c, mx, my, (float)mode });
    }
    void Tri(V2 a, unsigned ca, V2 b, unsigned cb, V2 c, unsigned cc) const { Put(a, ca); Put(b, cb); Put(c, cc); }
    void Quad(V2 a, unsigned ca, V2 b, unsigned cb, V2 c, unsigned cc, V2 d, unsigned cd) const { Tri(a, ca, b, cb, c, cc); Tri(a, ca, c, cc, d, cd); }

    void Round(float x, float y, float rx, float ry, unsigned c, int mode) const {
        V2 q[4] = { At({ x - rx, y - ry }), At({ x + rx, y - ry }), At({ x + rx, y + ry }), At({ x - rx, y + ry }) };
        static const float U[4] = { -1, 1, 1, -1 }, W[4] = { -1, -1, 1, 1 };
        for (int i : { 0, 1, 2, 0, 2, 3 }) Put(q[i], c, U[i], W[i], mode);
    }
    void Disc(float x, float y, float r, Rgb c, float a) const { Round(x, y, r, r, C(c, a), kModeDisc); }
    void Oval(float x, float y, float rx, float ry, Rgb c, float a) const { Round(x, y, rx, ry, C(c, a), kModeDisc); }
    void Glow(float x, float y, float r, Rgb c, float a) const { Round(x, y, r, r, C(c, a), kModeGlow); }
    void GlowOval(float x, float y, float rx, float ry, Rgb c, float a) const { Round(x, y, rx, ry, C(c, a), kModeGlow); }

    // Fills everything visible from the middle point, with a one pixel soft edge.
    void Fan(V2 mid, unsigned cm, const V2* p, const unsigned* c, int n) const {
        std::vector<V2> q(n), in(n), ex(n);
        for (int i = 0; i < n; i++) q[i] = At(p[i]);
        float area = 0;
        for (int i = 0; i < n; i++) { V2 a = q[i], b = q[(i + 1) % n]; area += a.x * b.y - a.y * b.x; }
        float side = area > 0 ? 1.f : -1.f;
        for (int i = 0; i < n; i++) {
            V2 a = q[(i + n - 1) % n], b = q[i], d = q[(i + 1) % n];
            V2 e{ b.x - a.x, b.y - a.y }, f{ d.x - b.x, d.y - b.y };
            float le = sqrtf(e.x * e.x + e.y * e.y) + 1e-5f, lf = sqrtf(f.x * f.x + f.y * f.y) + 1e-5f;
            V2 m{ (e.y / le + f.y / lf) * side, -(e.x / le + f.x / lf) * side };
            float lm = sqrtf(m.x * m.x + m.y * m.y) + 1e-5f;
            m.x /= lm; m.y /= lm;
            in[i] = { b.x - m.x * 0.5f, b.y - m.y * 0.5f };
            ex[i] = { b.x + m.x * 0.7f, b.y + m.y * 0.7f };
        }
        V2 o = At(mid);
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            Tri(o, cm, in[i], c[i], in[j], c[j]);
            Quad(in[i], c[i], in[j], c[j], ex[j], Clear(c[j]), ex[i], Clear(c[i]));
        }
    }
    void Fan(V2 mid, const std::vector<V2>& p, unsigned cm, unsigned edge) const {
        std::vector<unsigned> c(p.size(), edge);
        Fan(mid, cm, p.data(), c.data(), (int)p.size());
    }
    // Top to bottom gradient.
    void FanV(V2 mid, const std::vector<V2>& p, Rgb top, Rgb low, float a) const {
        float y0 = 1e9f, y1 = -1e9f;
        for (V2 q : p) { y0 = (std::min)(y0, q.y); y1 = (std::max)(y1, q.y); }
        auto at = [&](float y) { return C(Mix(top, low, (y - y0) / (y1 - y0 + 1e-5f)), a); };
        std::vector<unsigned> c;
        for (V2 q : p) c.push_back(at(q.y));
        Fan(mid, at(mid.y), p.data(), c.data(), (int)p.size());
    }

    // The space between two lines: horns, capes, ribbons.
    void Strip(const std::vector<V2>& l, const std::vector<V2>& r, const std::vector<unsigned>& c) const {
        int n = (int)l.size();
        std::vector<V2> a(n), b(n), xa(n), xb(n);
        for (int i = 0; i < n; i++) {
            a[i] = At(l[i]); b[i] = At(r[i]);
            V2 d{ b[i].x - a[i].x, b[i].y - a[i].y };
            float k = sqrtf(d.x * d.x + d.y * d.y) + 1e-5f;
            d.x /= k; d.y /= k;
            xa[i] = { a[i].x - d.x, a[i].y - d.y }; xb[i] = { b[i].x + d.x, b[i].y + d.y };
        }
        for (int i = 0; i + 1 < n; i++) {
            Quad(a[i], c[i], b[i], c[i], b[i + 1], c[i + 1], a[i + 1], c[i + 1]);
            Quad(xa[i], Clear(c[i]), a[i], c[i], a[i + 1], c[i + 1], xa[i + 1], Clear(c[i + 1]));
            Quad(b[i], c[i], xb[i], Clear(c[i]), xb[i + 1], Clear(c[i + 1]), b[i + 1], c[i + 1]);
        }
    }
    void Line(const std::vector<V2>& p, float w0, float w1, unsigned c0, unsigned c1, bool closed = false) const {
        int n = (int)p.size(), m = closed ? n + 1 : n;
        if (n < 2) return;
        std::vector<V2> l(m), r(m);
        std::vector<unsigned> c(m);
        for (int i = 0; i < m; i++) {
            V2 q = p[i % n], a = closed ? p[(i + n - 1) % n] : p[i ? i - 1 : 0], b = closed ? p[(i + 1) % n] : p[i + 1 < n ? i + 1 : n - 1];
            float dx = b.x - a.x, dy = b.y - a.y, k = sqrtf(dx * dx + dy * dy) + 1e-6f, t = m > 1 ? i / (float)(m - 1) : 0;
            float w = (w0 + (w1 - w0) * t) / 2;
            l[i] = { q.x + dy / k * w, q.y - dx / k * w };
            r[i] = { q.x - dy / k * w, q.y + dx / k * w };
            unsigned o = 0;
            for (int s = 0; s < 32; s += 8) o |= (unsigned)((c0 >> s & 255) * (1 - t) + (c1 >> s & 255) * t) << s;
            c[i] = o;
        }
        Strip(l, r, c);
    }
};

inline V2 Bezier(V2 a, V2 b, V2 c, float t) {
    float u = 1 - t;
    return { u * u * a.x + 2 * u * t * b.x + t * t * c.x, u * u * a.y + 2 * u * t * b.y + t * t * c.y };
}
