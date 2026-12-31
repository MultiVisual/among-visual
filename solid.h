// Small 3D shapes for the wardrobe: turned, lit, sorted by depth and outlined on the processor, then drawn as the
// triangles of paint.h. Because of that the game and the menu preview show exactly the same models.
#pragma once
#include "paint.h"
#include <algorithm>

struct P3 { float x, y, z; };   // x right, y down, z towards the viewer, in body heights
inline P3 operator+(P3 a, P3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline P3 operator-(P3 a, P3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline P3 operator*(P3 a, float k) { return { a.x * k, a.y * k, a.z * k }; }
inline float Dot3(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline P3 Cross(P3 a, P3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline P3 Unit(P3 a) { float k = sqrtf(Dot3(a, a)); return k > 1e-7f ? a * (1 / k) : P3{ 0, 0, 0 }; }
inline P3 Curve(P3 a, P3 b, P3 c, float t) { float u = 1 - t; return a * (u * u) + b * (2 * u * t) + c * (t * t); }

// Turns a model around its own middle: yaw follows the character, pitch is the camera looking slightly from above.
struct Turn {
    P3 at{ 0, 0, 0 };
    float c = 1, s = 0, cp = 0.955f, sp = 0.296f, k = 1;
    static Turn Yaw(float angle, P3 at = { 0, 0, 0 }, float k = 1, float pitch = 0.30f) {
        Turn t; t.at = at; t.c = cosf(angle); t.s = sinf(angle); t.cp = cosf(pitch); t.sp = sinf(pitch); t.k = k; return t;
    }
    P3 operator()(P3 p) const {
        float x = p.x * c + p.z * s, z = p.z * c - p.x * s;
        return { at.x + x * k, at.y + (p.y * cp + z * sp) * k, at.z + (z * cp - p.y * sp) * k };
    }
};

// A surface is a net of points: n around (or across), m along.
struct Net {
    int n = 0, m = 0;
    bool round = false, loop = false;   // closed across, closed along
    std::vector<P3> p;
    std::vector<Rgb> c;
    Net(int n_, int m_, bool round_, bool loop_ = false) : n(n_), m(m_), round(round_), loop(loop_), p((size_t)n_ * m_), c((size_t)n_ * m_) {}
    P3& P(int i, int j) { return p[(size_t)j * n + i]; }
    Rgb& C(int i, int j) { return c[(size_t)j * n + i]; }
    void Paint(Rgb a, Rgb b) { for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) C(i, j) = Mix(a, b, m > 1 ? j / (float)(m - 1) : 0); }
};

struct Finish { float gloss = 0.5f, sharp = 24, glow = 0, line = 0.013f, alpha = 1; int tile = tSolid, across = 4, along = 4, part = 0; float cut = 0.05f; };   // across, along: cells of the net per tile. part: 1 = only the far half, 2 = only the near half (a hoop around something)

inline void Draw(const Pen& pen, const Turn& t, Net& g, Finish f = Finish()) {
    int n = g.n, m = g.m, N = (int)g.p.size();
    static thread_local std::vector<P3> v, nn, mid; static thread_local std::vector<unsigned> col; static thread_local std::vector<V2> q;
    v.resize(N); nn.resize(N); col.resize(N); q.resize(N); mid.assign(m, P3{ 0, 0, 0 });
    for (int i = 0; i < N; i++) { v[i] = t(g.p[i]); q[i] = { pen.ox + v[i].x * pen.s, pen.oy + v[i].y * pen.s }; }
    auto id = [&](int i, int j) {
        i = g.round ? (i + n) % n : (std::max)(0, (std::min)(n - 1, i));
        j = g.loop ? (j + m) % m : (std::max)(0, (std::min)(m - 1, j));
        return j * n + i;
    };
    for (int j = 0; j < m; j++) { for (int i = 0; i < n; i++) mid[j] = mid[j] + v[j * n + i]; mid[j] = mid[j] * (1.f / n); }
    float out = 0;
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        nn[j * n + i] = Unit(Cross(v[id(i + 1, j)] - v[id(i - 1, j)], v[id(i, j + 1)] - v[id(i, j - 1)]));
        if (g.round) out += Dot3(nn[j * n + i], v[j * n + i] - mid[j]);
    }
    static const P3 light = Unit({ -0.48f, -0.62f, 0.62f }), half = Unit(P3{ light.x, light.y, light.z + 1 });
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        int k = j * n + i; P3& a = nn[k];
        if (g.round) {
            if (out < 0) a = a * -1;
            if (Dot3(a, a) < 0.5f) a = Unit(v[k] - mid[j ? j - 1 : (std::min)(1, m - 1)]);   // the tip, where the ring has no size
        } else if (a.z < 0) a = a * -1;   // a thin sheet is lit from both sides
        float lit = 0.5f + 0.5f * Dot3(a, light); lit = lit * lit * (3 - 2 * lit);
        float spec = powf((std::max)(0.f, Dot3(a, half)), f.sharp) * f.gloss, rim = powf(1 - (std::min)(1.f, fabsf(a.z)), 3) * 0.22f;
        Rgb base = g.c[k], deep{ base.r * 0.36f, base.g * 0.33f, base.b * 0.46f };
        Rgb s = Mix(Mix(deep, base, 0.10f + 1.0f * (std::min)(0.9f, lit * 1.15f)), base, f.glow);
        if (f.tile != tSolid) s = { (std::min)(255.f, s.r * 1.24f), (std::min)(255.f, s.g * 1.24f), (std::min)(255.f, s.b * 1.24f) };   // the material takes some light away
        s = Mix(s, kWhite, (std::min)(1.f, spec + rim * (1 - f.glow) + (lit > 0.8f ? (lit - 0.8f) * 0.5f : 0)));
        col[k] = pen.C(s, f.alpha);
    }
    struct Cell { float z; int i, j; };
    static thread_local std::vector<Cell> order; static thread_local std::vector<char> front;
    order.clear();
    int cn = g.round ? n : n - 1, cm = g.loop ? m : m - 1;
    front.assign((size_t)cn * cm, 0);
    for (int j = 0; j < cm; j++) for (int i = 0; i < cn; i++) {
        int a = id(i, j), b = id(i + 1, j), c = id(i + 1, j + 1), d = id(i, j + 1);
        bool see = !g.round || Cross(v[c] - v[a], v[d] - v[b]).z * (out < 0 ? -1.f : 1.f) > 0;
        float z = (v[a].z + v[b].z + v[c].z + v[d].z) / 4 - t.at.z;
        if (f.part && (z > 0) != (f.part == 2)) see = false;
        front[j * cn + i] = see;
        if (see) order.push_back({ v[a].z + v[b].z + v[c].z + v[d].z, i, j });
    }
    std::sort(order.begin(), order.end(), [](const Cell& a, const Cell& b) { return a.z < b.z; });
    // Outline first: every edge between a visible and a hidden cell, moved outwards, with a one pixel soft border.
    float w = f.line * pen.s, soft = 1.f;
    for (const Cell& e : order) {
        auto seen = [&](int i, int j) {
            if (g.round) i = (i + cn) % cn; else if (i < 0 || i >= cn) return false;
            if (g.loop) j = (j + cm) % cm; else if (j < 0 || j >= cm) return false;
            return front[j * cn + i] != 0;
        };
        int k[4] = { id(e.i, e.j), id(e.i + 1, e.j), id(e.i + 1, e.j + 1), id(e.i, e.j + 1) };
        bool open[4] = { !seen(e.i, e.j - 1), !seen(e.i + 1, e.j), !seen(e.i, e.j + 1), !seen(e.i - 1, e.j) };
        V2 mc{ (q[k[0]].x + q[k[1]].x + q[k[2]].x + q[k[3]].x) / 4, (q[k[0]].y + q[k[1]].y + q[k[2]].y + q[k[3]].y) / 4 };
        if (f.part && fabsf((v[k[0]].z + v[k[1]].z + v[k[2]].z + v[k[3]].z) / 4 - t.at.z) < f.cut) open[0] = open[2] = false;   // no line where the hoop goes on behind
        for (int s = 0; s < 4; s++) if (open[s]) {
            int a = k[s], b = k[(s + 1) % 4];
            V2 A = q[a], B = q[b], d{ B.y - A.y, A.x - B.x }; float len = sqrtf(d.x * d.x + d.y * d.y);
            if (len < 0.01f) continue;
            d = { d.x / len, d.y / len };
            if (d.x * ((A.x + B.x) / 2 - mc.x) + d.y * ((A.y + B.y) / 2 - mc.y) < 0) d = { -d.x, -d.y };
            auto way = [&](int i) { float x = nn[i].x, y = nn[i].y, r = sqrtf(x * x + y * y); return g.round && r > 0.5f ? V2{ x / r, y / r } : d; };
            V2 da = way(a), db = way(b);
            unsigned ca = w > 0.3f ? pen.C({ 18, 16, 26 }, 0.92f * f.alpha) : col[a], cb = w > 0.3f ? ca : col[b];
            V2 a1{ A.x + da.x * w, A.y + da.y * w }, b1{ B.x + db.x * w, B.y + db.y * w };
            if (w > 0.3f) { V2 a0{ A.x - da.x * 0.7f, A.y - da.y * 0.7f }, b0{ B.x - db.x * 0.7f, B.y - db.y * 0.7f }; pen.Quad(a0, ca, b0, cb, b1, cb, a1, ca); }
            pen.Quad(a1, ca, b1, cb, { b1.x + db.x * soft, b1.y + db.y * soft }, Clear(cb), { a1.x + da.x * soft, a1.y + da.y * soft }, Clear(ca));
        }
    }
    for (const Cell& e : order) {
        int a = id(e.i, e.j), b = id(e.i + 1, e.j), c = id(e.i + 1, e.j + 1), d = id(e.i, e.j + 1);
        if (f.tile == tSolid) { pen.Quad(q[a], col[a], q[b], col[b], q[c], col[c], q[d], col[d]); continue; }
        int x = e.i % f.across, y = e.j % f.along;
        float u0 = TileU(f.tile, x / (float)f.across), u1 = TileU(f.tile, (x + 1) / (float)f.across), v0 = TileV(f.tile, y / (float)f.along), v1 = TileV(f.tile, (y + 1) / (float)f.along);
        pen.Put(q[a], col[a], u0, v0, kModeTile); pen.Put(q[b], col[b], u1, v0, kModeTile); pen.Put(q[c], col[c], u1, v1, kModeTile);
        pen.Put(q[a], col[a], u0, v0, kModeTile); pen.Put(q[c], col[c], u1, v1, kModeTile); pen.Put(q[d], col[d], u0, v1, kModeTile);
    }
}

// ---- Ready shapes ----
inline Net Ball(P3 at, float rx, float ry, float rz, Rgb a, Rgb b, int n = 12, int m = 8) {
    Net g(n, m, true);
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        float t = kPi * j / (m - 1), u = 2 * kPi * i / n;
        g.P(i, j) = { at.x + rx * sinf(t) * cosf(u), at.y - ry * cosf(t), at.z + rz * sinf(t) * sinf(u) };
    }
    g.Paint(a, b);
    return g;
}
template <class R> Net Tube(const std::vector<P3>& path, R radius, Rgb a, Rgb b, int n = 10, bool loop = false) {
    int m = (int)path.size(); Net g(n, m, true, loop);
    P3 first = Unit(path[1] - path[0]), side = fabsf(first.z) > 0.7f ? P3{ 0, 1, 0 } : P3{ 0, 0, 1 };
    for (int j = 0; j < m; j++) {
        P3 to = path[loop ? (j + 1) % m : (std::min)(m - 1, j + 1)], from = path[loop ? (j + m - 1) % m : (std::max)(0, j - 1)], t = Unit(to - from);
        side = Unit(side - t * Dot3(side, t));   // the ring keeps its direction along the path, so it never twists
        P3 up = Cross(t, side);
        float r = radius(m > 1 ? j / (float)(m - 1) : 0.f);
        for (int i = 0; i < n; i++) { float u = 2 * kPi * i / n; g.P(i, j) = path[j] + side * (cosf(u) * r) + up * (sinf(u) * r); }
    }
    g.Paint(a, b);
    return g;
}
inline std::vector<P3> Circle(P3 at, float rx, float rz, int n = 28) {
    std::vector<P3> p; for (int i = 0; i < n; i++) { float u = 2 * kPi * i / n; p.push_back({ at.x + cosf(u) * rx, at.y, at.z + sinf(u) * rz }); } return p;
}
// A flat outline blown up like a cushion: stars and hearts.
template <class F> Net Cushion(F edge, float thick, Rgb a, Rgb b, int n = 30, int m = 7) {
    Net g(n, m, true);
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        float t = kPi * j / (m - 1), r = sinf(t); V2 e = edge(i / (float)n);
        g.P(i, j) = { e.x * powf(r, 0.8f), e.y * powf(r, 0.8f), -thick * cosf(t) };
        g.C(i, j) = Mix(a, b, 0.5f + 0.5f * e.y * r);
    }
    return g;
}
