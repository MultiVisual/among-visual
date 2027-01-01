// Direct3D 11 layer: cosmetics and weather, then the colour filter, then the HUD. Hooked before Present.
#include "scene.h"
#include "brand.h"
#include "assets.h"
#include "cosmetics.h"
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <algorithm>
#include <map>
#include "out/overlay_vs.h"
#include "out/overlay_ps.h"
#include "out/filter_vs.h"
#include "out/filter_ps.h"

template <class T> static void Release(T*& p) { if (p) { p->Release(); p = nullptr; } }

const Vibe kVibes[6] = {
    { L"Оригинал", 1.00f, 1.00f, 1.00f, 0.00f, 0.00f, 1, 1, 1, 1, 1, 1 },
    { L"Зима",     1.03f, 1.05f, 0.92f, 0.35f, 0.30f, 0.80f, 0.92f, 1.18f, 0.94f, 1.00f, 1.10f },
    { L"Закат",    1.02f, 1.08f, 1.15f, 0.40f, 0.35f, 1.02f, 0.80f, 1.02f, 1.14f, 0.98f, 0.80f },
    { L"Кибер",    1.00f, 1.14f, 1.25f, 0.55f, 0.40f, 0.86f, 0.82f, 1.24f, 0.92f, 1.06f, 1.08f },
    { L"Космос",   1.00f, 1.10f, 1.35f, 0.70f, 0.45f, 1.06f, 0.78f, 1.28f, 1.06f, 0.92f, 1.10f },
    { L"Уют",      1.03f, 0.98f, 1.05f, 0.25f, 0.30f, 1.08f, 0.96f, 0.84f, 1.10f, 1.02f, 0.88f },
};

// ---- Geometry ----
static std::vector<PV> g_v;
static float g_sw = 1280.f, g_sh = 720.f;
static const int A = 1024;
struct Glyph { short x, y, w, h; float adv; };
struct FontData { Glyph g[0x500]; float line, mid, cap; };
static FontData g_font[2];
static const wchar_t kIcons[] = { 0xf0c0, 0xf017, 0xf2dc, 0xf005, 0xf2f2, 0xf1eb, 0xf0e7 };
enum { icoFriends, icoClock, icoSnow, icoStar, icoTimer, icoWifi, icoBolt, kIconCount };
static Glyph g_icon[kIconCount];
static StyleSettings g_look;
static float g_phase;

static Rgb Acc(float t) { return Accent(g_look.palette, t, g_phase, g_look.move); }
static void Vert(float x, float y, float u, float v, unsigned c) { g_v.push_back({ x, y, u / A, v / A, c, 1000, 0, kModeAtlas }); }
static void Tex(float x, float y, float w, float h, const Glyph& g, unsigned c) {
    float u = g.x, v = g.y, uw = g.w, vh = g.h;
    Vert(x, y, u, v, c); Vert(x + w, y, u + uw, v, c); Vert(x, y + h, u, v + vh, c);
    Vert(x + w, y, u + uw, v, c); Vert(x + w, y + h, u + uw, v + vh, c); Vert(x, y + h, u, v + vh, c);
}
static Pen Px() { Pen p; p.out = &g_v; return p; }   // plain pixels
static void Bar(float x, float y, float w, float h, unsigned c) {
    Pen p = Px();
    p.Quad({ x, y }, c, { x + w, y }, c, { x + w, y + h }, c, { x, y + h }, c);
}
static std::vector<V2> RoundPath(float x, float y, float w, float h, float r) {
    std::vector<V2> v;
    r = (std::min)(r, (std::min)(w, h) / 2);
    for (int c = 0; c < 4; c++) for (int i = 0; i <= 8; i++) {
        float a = kPi + c * kPi / 2 + i * kPi / 16, cx = c == 1 || c == 2 ? x + w - r : x + r, cy = c < 2 ? y + r : y + h - r;
        v.push_back({ cx + cosf(a) * r, cy + sinf(a) * r });
    }
    return v;
}
static void Panel(float x, float y, float w, float h, float r, float dense) {
    dense *= 0.6f + g_look.dark / 125.f;
    dense = (std::min)(dense, 0.96f);
    Pen p = Px();
    auto mix = [](float t, float sh) { return Mix(kNight, Acc(t), sh); };
    for (int i = 3; i > 0; i--) {
        std::vector<V2> s = RoundPath(x - i * 1.5f, y - i * 1.5f + 2, w + i * 3.f, h + i * 3.f, r + i * 1.5f);
        p.Fan({ x + w / 2, y + h / 2 }, s, Pack(kBlack, 0.08f), Pack(kBlack, 0.08f));
    }
    std::vector<V2> f = RoundPath(x, y, w, h, r);
    std::vector<unsigned> c, e;
    for (V2 q : f) {
        float u = (q.x - x) / w, v = (q.y - y) / h;
        c.push_back(Pack(Mix(Mix(mix(0, 0.30f), mix(1, 0.10f), u), Mix(kNight, mix(1, 0.34f), u), v), dense));
        e.push_back(Pack(kWhite, u + v < 0.9f ? 0.62f - 0.30f * (u + v) : 0.16f + 0.14f * (u + v - 0.9f)));
    }
    p.Fan({ x + w / 2, y + h / 2 }, Pack(Mix(kNight, Acc(0.5f), 0.18f), dense), f.data(), c.data(), (int)f.size());
    for (size_t i = 0; i < f.size(); i++) {   // rim light, brighter at the top left
        size_t j = (i + 1) % f.size();
        p.Line({ f[i], f[j] }, 1.2f, 1.2f, e[i], e[j]);
    }
}

static float TextW(const std::wstring& t, int f, float k = 1) {
    float w = 0;
    for (wchar_t c : t) if (c < 0x500) w += g_font[f].g[c].adv;
    return w * k;
}
static void Run(const std::wstring& t, float x, float y, int f, unsigned c, float k) {
    for (wchar_t ch : t) {
        if (ch >= 0x500) continue;
        const Glyph& g = g_font[f].g[ch];
        if (g.w) Tex(x - 2 * k, y, g.w * k, g.h * k, g, c);
        x += g.adv * k;
    }
}
static void Text(const std::wstring& t, float x, float cy, int f, Rgb rgb, float a, int align = 0, float k = 1) {
    float y = cy - g_font[f].mid * k;
    if (align == 1) x -= TextW(t, f, k) / 2; else if (align == 2) x -= TextW(t, f, k);
    if (k == 1) { x = floorf(x + 0.5f); y = floorf(y + 0.5f); }
    unsigned sh = Pack({ 11, 12, 16 }, a * 0.6f);
    Run(t, x - 1, y, f, sh, k); Run(t, x + 1, y, f, sh, k); Run(t, x, y - 1, f, sh, k); Run(t, x, y + 1, f, sh, k);
    Run(t, x, y, f, Pack(rgb, a), k);
}
static void Icon(int i, float cx, float cy, Rgb c, float a, float k = 1) {   // the glyph box is tight, so its middle is the middle of the ink
    const Glyph& g = g_icon[i];
    if (g.w) Tex(cx - g.w * k / 2, cy - g.h * k / 2, g.w * k, g.h * k, g, Pack(c, a));
}

// ---- World layer ----
static std::map<UINT64, WearState> g_wear;

static void BuildActors(const Scene& s, double now, float dt) {
    for (auto i = g_wear.begin(); i != g_wear.end();) if (now - i->second.seen > 5) i = g_wear.erase(i); else ++i;
    if (!s.worldVisible || s.solid) return;
    std::vector<const Actor*> order;
    for (const Actor& a : s.actors) order.push_back(&a);
    std::sort(order.begin(), order.end(), [](const Actor* a, const Actor* b) { return a->p.y < b->p.y; });
    std::map<const Actor*, UINT64> key; std::map<UINT64, int> twins;   // a shapeshifter next to the original: same identity, own movement
    for (const Actor* a : order) key[a] = a->p.id + 0x9E3779B97F4A7C15ull * twins[a->p.id]++;
    for (const Actor* a : order) if (a->wear) {
        WearState& w = g_wear[key[a]];
        WearStep(w, a->look, a->p, now, dt);
        WearTrail(g_v, w, a->look, s.view, a->p.h, now, a->p.alpha);
    }
    for (const Actor* a : order) if (a->wear) {
        const WearState& w = g_wear[key[a]];
        WearBack(g_v, w, a->look, a->p, now);
        WearFront(g_v, w, a->look, a->p, s.view, now);
    }
}

static void BuildSalutes(const Scene& s) {
    ULONGLONG t = GetTickCount64();
    if (s.worldVisible)
        for (const Actor& a : s.actors)
            if (a.fireAt && t >= a.fireAt && t - a.fireAt < 3200)
                DrawSalute(g_v, a.p.x, a.p.y - a.p.h * 0.5f, a.p.h * 1.35f, a.look, a.look.fireStyle, a.look.fireSeed, (t - a.fireAt) / 1000.f);
    if (s.celebrate && t >= s.celebrate && t - s.celebrate < 5200) {
        Look l{}; l.tint[kAura].src = (BYTE)g_look.palette;
        float e = (t - s.celebrate) / 1000.f;
        for (int i = 0; i < 3; i++)
            DrawSalute(g_v, g_sw * (0.2f + 0.3f * i), g_sh * (i == 1 ? 0.86f : 0.78f), g_sh * 0.26f, l, (BYTE)(i == 1), (BYTE)(s.celebrate / 100 + i * 7), e - i * 0.55f);
    }
}

static float Rand(int n) { unsigned x = (unsigned)n * 2654435761u; x ^= x >> 15; x *= 2246822519u; return ((x ^ x >> 13) & 0xFFFF) / 65535.f; }
static void BuildWeather(const VisualSettings& v, const WorldView& w, float u, double now) {
    if (!v.weather) return;
    int n = 20 + v.weatherDensity * 2;
    float speed = 0.35f + v.weatherSpeed / 50.f, t = (float)fmod(now, 3600.0);
    Pen p = Px();
    for (int i = 0; i < n; i++) {
        float depth = 0.35f + 0.65f * Rand(i * 3 + 1), a = 0.25f + 0.55f * depth, sway = sinf(t * (0.5f + Rand(i)) + i) * 16 * u * depth;
        float px = w.ppu > 0 ? w.camX * w.ppu * 0.35f * depth : 0, py = w.ppu > 0 ? w.camY * w.ppu * 0.35f * depth : 0;   // near flakes move more than far ones
        auto wrap = [](float q, float m) { q = fmodf(q, m); return q < 0 ? q + m : q; };
        float W = g_sw + 80 * u, H = g_sh + 80 * u, bx = Rand(i + 1000) * W, by = Rand(i + 2000) * H;
        if (v.weather == 1) {
            float x = wrap(bx + sway + t * 9 * u * speed - px, W) - 40 * u, y = wrap(by + t * (34 + 58 * depth) * u * speed + py, H) - 40 * u, r = (1.4f + 3.1f * depth) * u;
            p.Glow(x, y, r * 2.4f, { 226, 238, 255 }, a * 0.55f);
            p.Disc(x, y, r, kWhite, a);
        } else if (v.weather == 2) {
            float x = wrap(bx - t * 5 * depth * u * speed - px, W) - 40 * u, y = wrap(by + py, H) - 40 * u;
            float tw = powf(0.5f + 0.5f * sinf(t * (0.8f + 2 * Rand(i + 9)) * speed + i * 2.1f), 2), r = (0.9f + 1.9f * depth) * u;
            Rgb c = Mix(kWhite, i % 3 ? Rgb{ 150, 190, 255 } : Rgb{ 255, 180, 240 }, 0.45f);
            p.Glow(x, y, r * 4.5f, c, 0.5f * tw * a);
            p.Disc(x, y, r, kWhite, tw * a);
            if (i % 9 == 0) { float s = r * 6 * tw; p.Line({ { x - s, y }, { x + s, y } }, 1.1f * u, 1.1f * u, Pack(c, 0.5f * tw), Pack(c, 0.5f * tw)); p.Line({ { x, y - s }, { x, y + s } }, 1.1f * u, 1.1f * u, Pack(c, 0.5f * tw), Pack(c, 0.5f * tw)); }
        } else if (v.weather == 3) {
            if (i > n * 2 / 3) break;
            float x = wrap(bx + sway * 2.2f + t * 20 * u * speed - px, W) - 40 * u, y = wrap(by + t * (24 + 34 * depth) * u * speed + py, H) - 40 * u, r = (3.4f + 5.0f * depth) * u;
            Pen q = p; q.px = x; q.py = y; q.turn = t * (0.6f + Rand(i + 4)) * (i & 1 ? 1 : -1) + i;
            float flip = 0.35f + 0.55f * fabsf(sinf(t * 1.3f + i));
            q.Oval(x, y, r, r * flip * 0.72f, Mix({ 255, 214, 232 }, { 255, 128, 180 }, Rand(i + 5)), a);
            q.Oval(x - r * 0.35f, y, r * 0.42f, r * flip * 0.3f, { 255, 240, 247 }, a * 0.7f);
        } else {
            float x = wrap(bx + sway * 1.4f - px, W) - 40 * u, y = H - 40 * u - wrap(by + t * (26 + 64 * depth) * u * speed - py, H), r = (1.1f + 1.7f * depth) * u, k = 0.5f + 0.5f * sinf(t * 3 + i);
            Rgb c = Accent(g_look.palette == 0 ? 10 : g_look.palette, Rand(i + 6));
            p.Glow(x, y, r * 5, c, 0.55f * a * k);
            p.Line({ { x, y + r * 6 }, { x, y } }, r * 0.4f, r * 1.4f, Pack(c, 0), Pack(Mix(c, kWhite, 0.4f), a));
        }
    }
}

// ---- Tags ----
static void BuildTags(const Scene& s, const VisualSettings& v, float u, float dt) {
    if (!s.worldVisible) return;
    for (const Actor& a : s.actors) {
        bool badge = a.badge && v.showBadge;
        std::wstring tag, status;
        if (a.tag && a.look.version) {
            tag = TagClean(a.look.tag, kTagMax);
            if (a.look.status) status = kStatuses[a.look.status];
        }
        if (!a.p.named || (!badge && tag.empty() && status.empty())) continue;
        float k = (std::max)(0.62f, (std::min)(1.15f, a.p.h / (96 * u))), al = a.p.alpha;
        float h = 25 * u * k, pad = 9 * u * k, gap = 7 * u * k, disc = badge ? h * 0.72f : 0;
        float tk = k * 0.84f, wt = TextW(tag, 0, tk), ws = TextW(status, 0, tk);
        bool only = tag.empty() && status.empty();
        float w = only ? h : pad * 2 + disc + (badge ? gap : 0) + wt + (wt && ws ? gap * 2 : 0) + ws;
        if (badge && !only) w -= pad * 0.45f;
        float x = a.p.nx - w / 2, y = a.p.ny - 0.17f * a.p.h - h, cy = y + h / 2;
        size_t from = g_v.size();
        Panel(x, y, w, h, h / 2, 0.80f);
        float at = only ? x + h / 2 - disc / 2 : x + pad * (badge ? 0.55f : 1);
        if (badge) {
            Pen p = Px();
            Rgb c0 = Accent(a.look.version ? (a.look.tint[kHalo].src < 15 ? a.look.tint[kHalo].src : 0) : 0, 0), c1 = Accent(a.look.version ? (a.look.tint[kHalo].src < 15 ? a.look.tint[kHalo].src : 0) : 0, 1);
            p.FanV({ at + disc / 2, cy }, RoundPath(at, cy - disc / 2, disc, disc, disc / 2), c0, c1, 1);
            Icon(icoStar, at + disc / 2, cy, ContrastInk(Mix(c0, c1, 0.5f)), 1, disc / 30.f / (std::max)(0.72f, u) * 1.0f);
            at += disc + gap;
        }
        if (wt) { Text(tag, at, cy, 0, Mix(TintAt(a.look.tint[kHalo], 0, g_phase), kWhite, 0.35f), 1, 0, tk); at += wt; }
        if (wt && ws) { Bar(at + gap - 0.5f, cy - h * 0.22f, 1, h * 0.44f, Pack(kWhite, 0.3f)); at += gap * 2; }
        if (ws) Text(status, at, cy, 0, kMuted, 1, 0, tk);
        if (al < 1) for (size_t i = from; i < g_v.size(); i++) g_v[i].c = (g_v[i].c & 0xFFFFFF) | (unsigned)((g_v[i].c >> 24) * al) << 24;
    }
}

// ---- HUD ----
static void WinterEdge(float x, float y, float w, float h, float u) {
    Pen p = Px();
    float from = x + h * 0.32f, span = w - h * 0.64f;
    std::vector<V2> top, low; std::vector<unsigned> c;
    int n = (int)(span / (5 * u)) + 2;
    for (int i = 0; i <= n; i++) {   // a snow cap with soft drips
        float q = i / (float)n, e = sqrtf((std::min)(1.f, (std::min)(q, 1 - q) * 9)), b = 0.5f + 0.27f * sinf(q * w / (15 * u) + 1) + 0.23f * sinf(q * w / (6 * u));
        top.push_back({ from + q * span, y - 5.5f * u * e * (0.55f + 0.5f * b) });
        low.push_back({ from + q * span, y + 4.5f * u * e * (0.2f + 0.8f * b) });
        c.push_back(Pack({ 246, 250, 255 }, 0.96f));
    }
    p.Strip(top, low, c);
    static const Rgb lamp[4] = { { 255, 92, 92 }, { 255, 208, 92 }, { 112, 224, 150 }, { 112, 178, 255 } };
    std::vector<V2> wire;
    int bulbs = (int)(span / (26 * u));
    for (int i = 0; i <= bulbs * 6; i++) { float q = i / (float)(bulbs * 6), d = fabsf(sinf(q * bulbs * kPi)); wire.push_back({ from + q * span, y + h + d * 5 * u }); }
    if (bulbs > 0) p.Line(wire, 1.2f * u, 1.2f * u, Pack({ 40, 70, 52 }, 0.9f), Pack({ 40, 70, 52 }, 0.9f));
    for (int i = 0; i < bulbs; i++) {
        float bx = from + (i + 0.5f) / bulbs * span, by = y + h + 6.5f * u, on = 0.55f + 0.45f * sinf(g_phase * 2.4f + i * 1.7f);
        p.Glow(bx, by, 9 * u, lamp[i & 3], 0.75f * on);
        p.Disc(bx, by, 2.8f * u, Mix(lamp[i & 3], kWhite, 0.3f * on), 1);
    }
}

static void BuildHud(const VisualSettings& v, const RuntimeStatus& st, float u) {
    const float cx = g_sw / 2, cy = g_sh / 2;
    struct Cell { int icon; std::wstring text; Rgb c; };
    std::vector<Cell> cells;
    Rgb a0 = Acc(0);
    wchar_t b[48];
    if (v.watermark) cells.push_back({ -2, APP_NAME, kText });
    if (v.fps && st.fps > 0) { swprintf_s(b, L"%.0f FPS", st.fps); cells.push_back({ -1, b, Mix(a0, kWhite, 0.3f) }); }
    if (v.clock) { SYSTEMTIME t; GetLocalTime(&t); swprintf_s(b, L"%02d:%02d", t.wHour, t.wMinute); cells.push_back({ icoClock, b, kText }); }
    if (v.timer && st.since && st.state >= kStateLobby && st.state <= kStateMeeting) {
        ULONGLONG s = (GetTickCount64() - st.since) / 1000;
        if (s >= 3600) swprintf_s(b, L"%llu:%02llu:%02llu", s / 3600, s / 60 % 60, s % 60); else swprintf_s(b, L"%02llu:%02llu", s / 60, s % 60);
        cells.push_back({ icoTimer, std::wstring(st.state == kStateLobby ? L"Лобби " : st.state == kStateFreeplay ? L"Freeplay " : L"Матч ") + b, kText });
    }
    if (v.netPill && v.net) {
        if (st.lines) { swprintf_s(b, L"%d", st.friends); cells.push_back({ icoFriends, b, st.friends ? Rgb{ 150, 230, 130 } : kText }); }
        else cells.push_back({ icoWifi, L"нет связи", { 255, 190, 120 } });
    }
    if (!cells.empty()) {
        float h = 38 * u, pad = 17 * u, gap = 26 * u, w = pad * 2 - gap, ico = 22 * u;
        for (Cell& c : cells) w += TextW(c.text, 0) + (c.icon >= 0 ? ico : c.icon == -2 ? 12 * u : 0) + gap;
        float x = v.hudCorner == 1 ? cx - w / 2 : v.hudCorner == 3 ? g_sw - 18 * u - w : 18 * u;
        float y = v.hudCorner < 2 ? 18 * u : g_sh - (g_look.snow ? 30 : 18) * u - h;
        x = floorf(x); y = floorf(y);
        Panel(x, y, w, h, h / 2, v.hudOpacity / 100.f * 1.08f);
        if (g_look.snow) WinterEdge(x, y, w, h, u);
        float at = x + pad;
        for (size_t i = 0; i < cells.size(); i++) {
            Cell& c = cells[i];
            if (c.icon == -2) { Px().FanV({ at + 1.5f * u, y + h / 2 }, RoundPath(at, y + 11 * u, 3 * u, h - 22 * u, 1.5f * u), a0, Acc(1), 1); at += 12 * u; }
            else if (c.icon >= 0) { Icon(c.icon, at + 7 * u, y + h / 2, Mix(a0, kWhite, 0.25f), 1); at += ico; }
            Text(c.text, at, y + h / 2, 0, c.c, 1);
            at += TextW(c.text, 0);
            if (i + 1 < cells.size()) Bar(floorf(at + gap / 2), y + 12 * u, 1, h - 24 * u, Pack(kWhite, 0.24f));
            at += gap;
        }
    }
    ULONGLONG age = GetTickCount64() - st.toastAt;
    if (st.toastAt && age < 2600) {
        float w = TextW(st.toast, 0) + 40 * u, h = 40 * u, x = floorf(cx - w / 2), y = floorf(g_sh - 120 * u), in = (std::min)(1.f, (std::min)(age / 160.f, (2600 - age) / 300.f));
        size_t from = g_v.size();
        Panel(x, y, w, h, h / 2, 0.85f);
        Text(st.toast, cx, y + h / 2, 0, kText, 1, 1);
        for (size_t i = from; i < g_v.size(); i++) g_v[i].c = (g_v[i].c & 0xFFFFFF) | (unsigned)((g_v[i].c >> 24) * in) << 24;
    }
    if (v.crosshair) {
        Pen p = Px();
        float sz = v.crosshairSize * u, t = (std::max)(1.6f, 2 * u), gap = 3.5f * u;
        unsigned bg = Pack({ 11, 12, 16 }, 0.6f), fg = Pack(a0, 0.95f);
        if (v.crosshair == 1) { p.Disc(cx, cy, sz * 0.34f + 1.4f * u, { 11, 12, 16 }, 0.6f); p.Disc(cx, cy, sz * 0.34f, a0, 1); }
        if (v.crosshair == 2) for (int k = 0; k < 2; k++) for (int q = 0; q < 4; q++) {
            float dx = q == 0 ? 1.f : q == 1 ? -1.f : 0, dy = q == 2 ? 1.f : q == 3 ? -1.f : 0, o = k ? 0 : 1.2f * u;
            p.Line({ { cx + dx * (gap - o), cy + dy * (gap - o) }, { cx + dx * (gap + sz + o), cy + dy * (gap + sz + o) } }, t + o * 2, t + o * 2, k ? fg : bg, k ? fg : bg);
        }
        if (v.crosshair == 3) {
            std::vector<V2> o;
            for (int i = 0; i < 48; i++) o.push_back({ cx + cosf(i * kPi / 24) * sz, cy + sinf(i * kPi / 24) * sz });
            p.Line(o, t + 2.4f * u, t + 2.4f * u, bg, bg, true); p.Line(o, t, t, fg, fg, true);
            p.Disc(cx, cy, 1.8f * u, a0, 1);
        }
    }
}

// ---- Device objects ----
struct FilterData { float tone[4], more[4], low[4], high[4]; };
struct Dev {
    ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr; ID3D11DeviceContext1* ctx1 = nullptr;
    ID3DDeviceContextState* state = nullptr;
    ID3D11VertexShader *vs = nullptr, *fvs = nullptr; ID3D11PixelShader *ps = nullptr, *fps = nullptr;
    ID3D11InputLayout* layout = nullptr; ID3D11Buffer *vb = nullptr, *cb = nullptr;
    ID3D11Texture2D *atlas = nullptr, *copy = nullptr; ID3D11ShaderResourceView *srv = nullptr, *copySrv = nullptr, *tiles = nullptr;
    ID3D11SamplerState* smp = nullptr; ID3D11BlendState *blend = nullptr, *opaque = nullptr;
    ID3D11RasterizerState* rast = nullptr; ID3D11DepthStencilState* ds = nullptr;
    UINT height = 0, vbCap = 0, copyW = 0, copyH = 0; DXGI_FORMAT copyF = DXGI_FORMAT_UNKNOWN;
};
static Dev D;

void OverlayReset() {
    Release(D.ds); Release(D.rast); Release(D.blend); Release(D.opaque); Release(D.smp);
    Release(D.copySrv); Release(D.copy); Release(D.tiles); Release(D.srv); Release(D.atlas); Release(D.vb); Release(D.cb); Release(D.layout);
    Release(D.ps); Release(D.fps); Release(D.vs); Release(D.fvs); Release(D.state); Release(D.ctx1); Release(D.ctx); Release(D.dev);
    D = Dev();
    g_wear.clear();
}

static bool MakeAtlas(UINT h) {
    Release(D.srv); Release(D.atlas);
    std::vector<BYTE> px((size_t)A * A, 0);
    float u = (std::max)(0.72f, h / 1080.f);
    int sizes[2] = { (int)(18 * u + 0.5f), (int)(26 * u + 0.5f) };
    int cx = 4, cy = 4, rowH = 0;
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&MakeAtlas, &self);
    HRSRC res = FindResourceW(self, MAKEINTRESOURCEW(RES_ICONS), RT_RCDATA);
    HGLOBAL data = res ? LoadResource(self, res) : nullptr;
    DWORD got = 0;
    HANDLE font = data ? AddFontMemResourceEx(LockResource(data), SizeofResource(self, res), nullptr, &got) : nullptr;

    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), A, -A, 1, 32, BI_RGB };
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ oldBm = SelectObject(dc, bm);
    SetTextColor(dc, RGB(255, 255, 255)); SetBkMode(dc, TRANSPARENT);
    auto place = [&](int gw, int gh) {
        if (cx + gw + 2 >= A) { cx = 4; cy += rowH + 2; rowH = 0; }
        return cy + gh < A;
    };
    auto take = [&](int gw, int gh) {
        GdiFlush();
        for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) if (BYTE q = (BYTE)((UINT*)bits)[(cy + y) * A + cx + x]) px[(size_t)(cy + y) * A + cx + x] = q;
    };
    for (int f = 0; f < 2; f++) {
        memset(&g_font[f], 0, sizeof(FontData));
        HFONT hf = CreateFontW(-sizes[f], 0, 0, 0, f ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Bahnschrift");
        HGDIOBJ oldF = SelectObject(dc, hf);
        TEXTMETRICW tm{}; GetTextMetricsW(dc, &tm);
        g_font[f].line = (float)tm.tmHeight;
        for (int c = 0x20; c < 0x500; c++) {
            if (c >= 0x7F && c < 0x400 && c != 0xAB && c != 0xBB && c != 0xD7) continue;   // only what we ever print
            wchar_t ch = (wchar_t)c;
            SIZE sz{}; GetTextExtentPoint32W(dc, &ch, 1, &sz);
            int gw = sz.cx + 4, gh = sz.cy + 2;
            if (!place(gw, gh)) break;
            TextOutW(dc, cx + 2, cy, &ch, 1);
            take(gw, gh);
            g_font[f].g[c] = { (short)cx, (short)cy, (short)gw, (short)gh, (float)sz.cx };
            cx += gw + 2; rowH = (std::max)(rowH, gh);
        }
        const Glyph& H = g_font[f].g[L'Н'];   // optical middle of the Cyrillic capital
        int top = -1, bot = 0;
        for (int y = 0; y < H.h; y++) for (int x = 0; x < H.w; x++) if (px[(size_t)(H.y + y) * A + H.x + x] > 100) { if (top < 0) top = y; bot = y + 1; break; }
        g_font[f].mid = top >= 0 ? (top + bot) / 2.f : g_font[f].line * 0.5f;
        g_font[f].cap = top >= 0 ? (float)(bot - top) : g_font[f].line * 0.7f;
        SelectObject(dc, oldF); DeleteObject(hf);
    }
    memset(g_icon, 0, sizeof g_icon);
    if (font && got) {
        int is = (int)(16 * u + 0.5f), box = is * 2;
        HFONT hf = CreateFontW(-is, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Font Awesome 5 Free Solid");
        HGDIOBJ oldF = SelectObject(dc, hf);
        for (int i = 0; i < kIconCount; i++) {
            if (!place(box, box)) break;
            TextOutW(dc, cx + 3, cy + 3, &kIcons[i], 1);
            take(box, box);
            int l = box, r = -1, t = box, b = -1;
            for (int y = 0; y < box; y++) for (int x = 0; x < box; x++) if (px[(size_t)(cy + y) * A + cx + x] > 8) { l = (std::min)(l, x); r = (std::max)(r, x); t = (std::min)(t, y); b = (std::max)(b, y); }
            if (r >= 0) g_icon[i] = { (short)(cx + l), (short)(cy + t), (short)(r - l + 1), (short)(b - t + 1), 0 };
            cx += box + 2; rowH = (std::max)(rowH, box);
        }
        SelectObject(dc, oldF); DeleteObject(hf);
    }
    if (font) RemoveFontMemResourceEx(font);
    SelectObject(dc, oldBm); DeleteObject(bm); DeleteDC(dc);

    D3D11_TEXTURE2D_DESC td{};
    td.Width = td.Height = A; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{ px.data(), (UINT)A, 0 };
    D.height = h;
    return SUCCEEDED(D.dev->CreateTexture2D(&td, &init, &D.atlas)) && SUCCEEDED(D.dev->CreateShaderResourceView(D.atlas, nullptr, &D.srv));
}

static bool InitDev(ID3D11Device* dev, UINT h) {
    OverlayReset();
    D.dev = dev; dev->AddRef();
    dev->GetImmediateContext(&D.ctx);
    D.ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), (void**)&D.ctx1);
    D3D_FEATURE_LEVEL fl = dev->GetFeatureLevel();
    ID3D11Device1* d1 = nullptr;
    if (SUCCEEDED(dev->QueryInterface(__uuidof(ID3D11Device1), (void**)&d1))) {
        UINT flags = dev->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED : 0;
        d1->CreateDeviceContextState(flags, &fl, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device), nullptr, &D.state);
        d1->Release();
    }
    if (!D.ctx1 || !D.state) { Log("overlay: this device cannot keep the game's state apart, drawing is off"); return false; }
    if (FAILED(dev->CreateVertexShader(g_vs, sizeof g_vs, nullptr, &D.vs)) || FAILED(dev->CreatePixelShader(g_ps, sizeof g_ps, nullptr, &D.ps))) return false;
    if (FAILED(dev->CreateVertexShader(g_fvs, sizeof g_fvs, nullptr, &D.fvs)) || FAILED(dev->CreatePixelShader(g_fps, sizeof g_fps, nullptr, &D.fps))) return false;
    D3D11_INPUT_ELEMENT_DESC il[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    if (FAILED(dev->CreateInputLayout(il, 4, g_vs, sizeof g_vs, &D.layout))) return false;
    D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.MaxLOD = D3D11_FLOAT32_MAX;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    dev->CreateSamplerState(&sd, &D.smp);
    D3D11_BLEND_DESC bd{};
    auto& r = bd.RenderTarget[0];
    r.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    dev->CreateBlendState(&bd, &D.opaque);
    r.BlendEnable = TRUE; r.SrcBlend = D3D11_BLEND_SRC_ALPHA; r.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; r.BlendOp = D3D11_BLEND_OP_ADD;
    r.SrcBlendAlpha = D3D11_BLEND_ONE; r.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; r.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    dev->CreateBlendState(&bd, &D.blend);
    D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE;
    dev->CreateRasterizerState(&rd, &D.rast);
    D3D11_DEPTH_STENCIL_DESC dd{};
    dev->CreateDepthStencilState(&dd, &D.ds);
    D3D11_BUFFER_DESC cb{ sizeof(FilterData), D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0 };
    if (FAILED(dev->CreateBuffer(&cb, nullptr, &D.cb))) return false;
    const TileSet& pic = Materials();
    D3D11_TEXTURE2D_DESC td{};
    td.Width = td.Height = kAtlas; td.MipLevels = 5; td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;   // below 8 pixels a tile would mix with its neighbours
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init[5]; for (int i = 0; i < 5; i++) init[i] = { pic.level[i].data(), (UINT)(kAtlas >> i) * 4, 0 };
    ID3D11Texture2D* tex = nullptr;
    if (FAILED(dev->CreateTexture2D(&td, init, &tex))) return false;
    HRESULT made = dev->CreateShaderResourceView(tex, nullptr, &D.tiles); tex->Release();
    return SUCCEEDED(made) && MakeAtlas(h);
}

static DXGI_FORMAT Plain(DXGI_FORMAT f) {
    return f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_R8G8B8A8_TYPELESS ? DXGI_FORMAT_R8G8B8A8_UNORM
        : f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_TYPELESS ? DXGI_FORMAT_B8G8R8A8_UNORM : f;
}

static void Flush(ID3D11RenderTargetView* rtv) {   // everything collected so far, in one draw call
    if (g_v.empty()) return;
    UINT need = (UINT)(g_v.size() * sizeof(PV));
    if (need > D.vbCap) {
        Release(D.vb);
        D.vbCap = need * 3 / 2 + 65536;
        D3D11_BUFFER_DESC bd{ D.vbCap, D3D11_USAGE_DYNAMIC, D3D11_BIND_VERTEX_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0 };
        if (FAILED(D.dev->CreateBuffer(&bd, nullptr, &D.vb))) { D.vbCap = 0; g_v.clear(); return; }
    }
    D3D11_MAPPED_SUBRESOURCE m{};
    if (SUCCEEDED(D.ctx->Map(D.vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        PV* to = (PV*)m.pData;
        float kx = 2 / g_sw, ky = 2 / g_sh;
        for (size_t i = 0; i < g_v.size(); i++) { PV q = g_v[i]; q.x = q.x * kx - 1; q.y = 1 - q.y * ky; to[i] = q; }
        D.ctx->Unmap(D.vb, 0);
        UINT stride = sizeof(PV), off = 0;
        D.ctx->OMSetRenderTargets(1, &rtv, nullptr);
        D.ctx->OMSetBlendState(D.blend, nullptr, ~0u);
        D.ctx->IASetInputLayout(D.layout);
        D.ctx->IASetVertexBuffers(0, 1, &D.vb, &stride, &off);
        D.ctx->VSSetShader(D.vs, nullptr, 0);
        D.ctx->PSSetShader(D.ps, nullptr, 0);
        ID3D11ShaderResourceView* both[] = { D.srv, D.tiles };
        D.ctx->PSSetShaderResources(0, 2, both);
        D.ctx->Draw((UINT)g_v.size(), 0);
    }
    g_v.clear();
}

static bool FilterNeeded(const VisualSettings& v) {
    return (v.vibe && v.vibePower) || v.bright != 100 || v.contrast != 100 || v.saturation != 100 || v.bloom || v.vignette;
}
static void Filter(ID3D11Texture2D* bb, const D3D11_TEXTURE2D_DESC& td, ID3D11RenderTargetView* rtv, const VisualSettings& v) {
    DXGI_FORMAT f = Plain(td.Format);
    if (!D.copy || D.copyW != td.Width || D.copyH != td.Height || D.copyF != f) {
        Release(D.copySrv); Release(D.copy);
        D3D11_TEXTURE2D_DESC c{};
        c.Width = td.Width; c.Height = td.Height; c.MipLevels = 5; c.ArraySize = 1; c.Format = f; c.SampleDesc.Count = 1;
        c.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; c.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        D.copyW = td.Width; D.copyH = td.Height; D.copyF = f;
        if (FAILED(D.dev->CreateTexture2D(&c, nullptr, &D.copy)) || FAILED(D.dev->CreateShaderResourceView(D.copy, nullptr, &D.copySrv))) { Release(D.copy); return; }
    }
    ID3D11RenderTargetView* none = nullptr;
    ID3D11ShaderResourceView* no = nullptr;
    D.ctx->OMSetRenderTargets(1, &none, nullptr);
    D.ctx->PSSetShaderResources(0, 1, &no);
    if (td.SampleDesc.Count > 1) D.ctx->ResolveSubresource(D.copy, 0, bb, 0, f);
    else D.ctx->CopySubresourceRegion(D.copy, 0, 0, 0, 0, bb, 0, nullptr);

    const Vibe& b = kVibes[v.vibe];
    float k = v.vibe ? v.vibePower / 100.f : 0;
    auto mix = [&](float to) { return 1 + (to - 1) * k; };
    FilterData c{};
    c.tone[0] = (std::min)(1.2f, v.bright / 100.f * mix(b.bright));
    c.tone[1] = v.contrast / 100.f * mix(b.contrast);
    c.tone[2] = v.saturation / 100.f * mix(b.saturation);
    c.tone[3] = (std::min)(1.2f, v.bloom / 100.f + b.bloom * k);
    c.more[0] = (std::min)(1.f, v.vignette / 100.f + b.vignette * k);
    c.more[1] = k; c.more[2] = g_sw / g_sh;
    c.low[0] = b.lowR; c.low[1] = b.lowG; c.low[2] = b.lowB;
    c.high[0] = b.highR; c.high[1] = b.highG; c.high[2] = b.highB;
    D3D11_MAPPED_SUBRESOURCE m{};
    if (FAILED(D.ctx->Map(D.cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    memcpy(m.pData, &c, sizeof c);
    D.ctx->Unmap(D.cb, 0);
    if (c.tone[3] > 0.001f) D.ctx->GenerateMips(D.copySrv);
    D.ctx->OMSetRenderTargets(1, &rtv, nullptr);
    D.ctx->OMSetBlendState(D.opaque, nullptr, ~0u);
    D.ctx->IASetInputLayout(nullptr);
    D.ctx->VSSetShader(D.fvs, nullptr, 0);
    D.ctx->PSSetShader(D.fps, nullptr, 0);
    D.ctx->PSSetConstantBuffers(0, 1, &D.cb);
    D.ctx->PSSetShaderResources(0, 1, &D.copySrv);
    D.ctx->Draw(3, 0);
    D.ctx->PSSetShaderResources(0, 1, &no);
}

// ---- Copying a frame ----
static volatile LONG g_shot; volatile LONG g_shotDone;
void OverlayShot() { InterlockedExchange(&g_shot, 1); }

static DWORD WINAPI PutPicture(void* p) {   // the clipboard can be busy, so it never holds up the game
    Inside guard;
    HGLOBAL h = (HGLOBAL)p;
    bool ok = false;
    for (int i = 0; i < 20 && !ok; i++) {
        if (OpenClipboard(nullptr)) { EmptyClipboard(); ok = SetClipboardData(CF_DIB, h) != nullptr; CloseClipboard(); break; }
        Sleep(50);
    }
    if (!ok) GlobalFree(h);
    InterlockedExchange(&g_shotDone, ok ? 1 : -1);
    return 0;
}
static bool Shoot(ID3D11Texture2D* bb, D3D11_TEXTURE2D_DESC t) {
    DXGI_FORMAT f = Plain(t.Format);
    bool rgba = f == DXGI_FORMAT_R8G8B8A8_UNORM, ten = f == DXGI_FORMAT_R10G10B10A2_UNORM;
    if (!rgba && !ten && f != DXGI_FORMAT_B8G8R8A8_UNORM) return false;
    ID3D11Texture2D *one = nullptr, *st = nullptr;
    D3D11_TEXTURE2D_DESC d = t;
    d.SampleDesc = { 1, 0 }; d.MiscFlags = 0; d.BindFlags = 0; d.MipLevels = 1; d.Format = f;
    if (t.SampleDesc.Count > 1) {
        d.Usage = D3D11_USAGE_DEFAULT; d.CPUAccessFlags = 0;
        if (FAILED(D.dev->CreateTexture2D(&d, nullptr, &one))) return false;
        D.ctx->ResolveSubresource(one, 0, bb, 0, f);
    }
    d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    bool ok = false;
    if (SUCCEEDED(D.dev->CreateTexture2D(&d, nullptr, &st))) {
        D.ctx->CopyResource(st, one ? one : bb);
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(D.ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            size_t row = (size_t)t.Width * 4;
            if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + row * t.Height)) {
                BYTE* to = (BYTE*)GlobalLock(h);
                *(BITMAPINFOHEADER*)to = { sizeof(BITMAPINFOHEADER), (LONG)t.Width, (LONG)t.Height, 1, 32, BI_RGB };
                for (UINT y = 0; y < t.Height; y++) {
                    const UINT* s = (const UINT*)((BYTE*)m.pData + (size_t)(t.Height - 1 - y) * m.RowPitch);
                    UINT* o = (UINT*)(to + sizeof(BITMAPINFOHEADER) + row * y);
                    for (UINT x = 0; x < t.Width; x++) {
                        UINT c = s[x];
                        if (rgba) c = (c & 0xFF00) | (c >> 16 & 255) | (c & 255) << 16;
                        else if (ten) c = (c >> 22 & 255) | (c >> 12 & 255) << 8 | (c >> 2 & 255) << 16;
                        o[x] = c | 0xFF000000;
                    }
                }
                GlobalUnlock(h);
                HANDLE th = CreateThread(nullptr, 0, PutPicture, h, 0, nullptr);
                if (th) { CloseHandle(th); ok = true; } else GlobalFree(h);
            }
            D.ctx->Unmap(st, 0);
        }
    }
    Release(st); Release(one);
    return ok;
}

// ---- The frame ----
#ifdef MENU_TEST
std::vector<PV>* g_testExtra;   // stand-in characters for the pictures
#endif
void OverlayDraw(IDXGISwapChain* sc, const Scene& s, const VisualSettings& v, const StyleSettings& y, const RuntimeStatus& st, double now, float dt) {
    static ID3D11Device* refused;
    ID3D11Texture2D* bb = nullptr;
    if (!sc || FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb))) return;
    D3D11_TEXTURE2D_DESC td{}; bb->GetDesc(&td);
    ID3D11Device* dev = nullptr; bb->GetDevice(&dev);
    bool ok = dev != refused;
    if (ok && D.dev != dev && !InitDev(dev, td.Height)) { OverlayReset(); refused = dev; ok = false; }
    if (ok && D.height != td.Height) ok = MakeAtlas(td.Height);
    ID3D11RenderTargetView* rtv = nullptr;
    if (ok) {
        D3D11_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = Plain(td.Format);
        rd.ViewDimension = td.SampleDesc.Count > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D;
        if (FAILED(dev->CreateRenderTargetView(bb, &rd, &rtv))) dev->CreateRenderTargetView(bb, nullptr, &rtv);
    }
    if (rtv) {
        bool shot = InterlockedExchange(&g_shot, 0) != 0;
        g_look = y; g_phase = (float)fmod(now, 6000.0);
        g_sw = (float)td.Width; g_sh = (float)td.Height;
        float u = (std::max)(0.72f, g_sh / 1080.f);
        ID3DDeviceContextState* theirs = nullptr;
        D.ctx1->SwapDeviceContextState(D.state, &theirs);   // the game's own pipeline state is put back untouched
        D3D11_VIEWPORT vp{ 0, 0, g_sw, g_sh, 0, 1 };
        D.ctx->RSSetViewports(1, &vp); D.ctx->RSSetState(D.rast); D.ctx->OMSetDepthStencilState(D.ds, 0);
        D.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        D.ctx->PSSetSamplers(0, 1, &D.smp);

        g_v.clear();
#ifdef MENU_TEST
        if (g_testExtra) g_v = *g_testExtra;
#endif
        BuildActors(s, now, dt);
        BuildWeather(v, s.view, u, now);
        BuildSalutes(s);
        Flush(rtv);
        if (FilterNeeded(v)) Filter(bb, td, rtv, v);
        if (!s.photo && !shot) { BuildTags(s, v, u, dt); BuildHud(v, st, u); }
        if (s.photo && v.photoBars) {
            float bar = (g_sh - g_sw * 9 / 21) / 2;
            if (bar > 1) { Bar(0, 0, g_sw, bar, Pack(kBlack, 1)); Bar(0, g_sh - bar, g_sw, bar, Pack(kBlack, 1)); }
        }
        Flush(rtv);
        ID3D11RenderTargetView* none = nullptr;
        D.ctx->OMSetRenderTargets(1, &none, nullptr);
        if (shot && !Shoot(bb, td)) InterlockedExchange(&g_shotDone, -1);
        D.ctx1->SwapDeviceContextState(theirs, nullptr);
        Release(theirs); Release(rtv);
    }
    dev->Release(); bb->Release();
}

// ---- Hook: the "show this picture" entries of DXGI's own function table ----
#ifndef MENU_TEST
typedef HRESULT (STDMETHODCALLTYPE* PresentFn)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* Present1Fn)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
static PresentFn g_present; static Present1Fn g_present1;
static thread_local bool t_inside;
static volatile bool g_draw, g_bad;
static std::mutex g_sceneLock; static Scene g_scene; static ULONGLONG g_sceneAt;
void FrameWanted();   // main.cpp

void SceneSet(Scene&& s) { std::lock_guard<std::mutex> l(g_sceneLock); g_scene = std::move(s); g_sceneAt = GetTickCount64(); }

static void BeforePresent(IDXGISwapChain* sc, UINT flags) {
    if (!g_draw || g_bad || flags & DXGI_PRESENT_TEST) return;
    DXGI_SWAP_CHAIN_DESC d;
    if (FAILED(sc->GetDesc(&d)) || d.OutputWindow != g_game) return;
    static LARGE_INTEGER fr, first, last, half; static int n;
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    if (!fr.QuadPart) { QueryPerformanceFrequency(&fr); first = last = half = t; }
    double now = double(t.QuadPart - first.QuadPart) / fr.QuadPart;
    float dt = (std::min)(0.1f, float(t.QuadPart - last.QuadPart) / fr.QuadPart);
    last = t; n++;
    double s = double(t.QuadPart - half.QuadPart) / fr.QuadPart;
    Scene scene; VisualSettings v; StyleSettings y; RuntimeStatus st;
    {
        std::lock_guard<std::mutex> l(g_lock);
        if (s >= 0.5) { g_status.fps = float(n / s); n = 0; half = t; }
        v = g_visuals; y = g_style; st = g_status;
    }
    { std::lock_guard<std::mutex> l(g_sceneLock); scene = g_scene; if (GetTickCount64() - g_sceneAt > 150) scene.worldVisible = false; }   // stale positions are never shown
    try { OverlayDraw(sc, scene, v, y, st, now, dt); } catch (...) { g_bad = true; Log("overlay stopped after an error"); }
    FrameWanted();
}
static HRESULT STDMETHODCALLTYPE HookPresent(IDXGISwapChain* sc, UINT sync, UINT flags) {
    Inside guard;
    if (t_inside) return g_present(sc, sync, flags);
    t_inside = true; BeforePresent(sc, flags); HRESULT h = g_present(sc, sync, flags); t_inside = false;
    return h;
}
static HRESULT STDMETHODCALLTYPE HookPresent1(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* p) {
    Inside guard;
    if (t_inside) return g_present1(sc, sync, flags, p);
    t_inside = true; BeforePresent(sc, flags); HRESULT h = g_present1(sc, sync, flags, p); t_inside = false;
    return h;
}
static void **g_slot, **g_slot1;
static void Swap(void** slot, void* mine, void** orig) {
    DWORD p;
    if (*slot == mine || !VirtualProtect(slot, 8, PAGE_READWRITE, &p)) return;
    *orig = *slot;
    InterlockedExchangePointer(slot, mine);
    VirtualProtect(slot, 8, p, &p);
}
bool OverlayRemove() {
    g_draw = false;
    auto undo = [](void** slot, void* mine, void* orig) {
        if (!slot) return true;
        if (*slot != mine) return false;   // another overlay chained onto us: leaving would crash it
        DWORD p;
        if (!VirtualProtect(slot, 8, PAGE_READWRITE, &p)) return false;
        InterlockedExchangePointer(slot, orig);
        VirtualProtect(slot, 8, p, &p);
        return true;
    };
    bool a = undo(g_slot, (void*)HookPresent, (void*)g_present), b = undo(g_slot1, (void*)HookPresent1, (void*)g_present1);
    if (a) g_slot = nullptr;
    if (b) g_slot1 = nullptr;
    for (int i = 0; i < 200 && g_inside; i++) Sleep(10);   // the render thread may still be drawing our last frame
    if (!g_inside) OverlayReset();
    return a && b;
}
bool OverlayInstall() {   // a throwaway swap chain is only needed to find the table
    g_bad = false;
    if (g_slot || g_slot1) { g_draw = true; return true; }
    HMODULE m = LoadLibraryW(L"d3d11.dll");
    auto create = m ? (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)GetProcAddress(m, "D3D11CreateDeviceAndSwapChain") : nullptr;
    if (!create) return false;
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
    DXGI_SWAP_CHAIN_DESC d{};
    d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferDesc.Width = d.BufferDesc.Height = 16; d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 1; d.OutputWindow = w; d.Windowed = TRUE;
    IDXGISwapChain* sc = nullptr; ID3D11Device* dev = nullptr;
    HRESULT h = E_FAIL;
    for (auto t : { D3D_DRIVER_TYPE_WARP, D3D_DRIVER_TYPE_HARDWARE })
        if (FAILED(h)) h = create(nullptr, t, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &sc, &dev, nullptr, nullptr);
    if (SUCCEEDED(h)) {
        g_slot = *(void***)sc + 8;
        Swap(g_slot, (void*)HookPresent, (void**)&g_present);
        IDXGISwapChain1* s1 = nullptr;
        if (SUCCEEDED(sc->QueryInterface(&s1))) { g_slot1 = *(void***)s1 + 22; Swap(g_slot1, (void*)HookPresent1, (void**)&g_present1); s1->Release(); }
    }
    g_draw = SUCCEEDED(h);
    Release(sc); Release(dev); DestroyWindow(w);
    Log("overlay hook: %s", g_draw ? "ok" : "failed");
    return g_draw;
}
#endif
