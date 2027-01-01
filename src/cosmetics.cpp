#include "cosmetics.h"
#include "solid.h"
#include <algorithm>

static float Sat(float v) { return v < 0 ? 0.f : v > 1 ? 1.f : v; }
static float Noise(int n) { unsigned x = (unsigned)n * 374761393u + 668265263u; x = (x ^ x >> 13) * 1274126177u; return ((x ^ x >> 16) & 0xFFFF) / 65535.f; }

Rgb HsvRgb(float h, float s, float v) {
    h = fmodf(h, 360.f) / 60.f;
    float c = v * s, x = c * (1 - fabsf(fmodf(h, 2.f) - 1)), m = v - c, r = 0, g = 0, b = 0;
    if (h < 1) { r = c; g = x; } else if (h < 2) { r = x; g = c; } else if (h < 3) { g = c; b = x; }
    else if (h < 4) { g = x; b = c; } else if (h < 5) { r = x; b = c; } else { r = c; b = x; }
    return { (r + m) * 255.f, (g + m) * 255.f, (b + m) * 255.f };
}

Rgb TintAt(const LookTint& t, float k, double now) {
    if (t.src < kTintOwn) return Accent(t.src, k, (float)fmod(now, 6000.0), kPalettes[t.src].rainbow ? 1 : 0);
    return Mix(HsvRgb(t.h1 * 2.f, t.s1 / 100.f, t.v1 / 100.f), HsvRgb(t.h2 * 2.f, t.s2 / 100.f, t.v2 / 100.f), Sat(k));
}

// ---- Where the body is ----
void Place(Seen& s, const WorldView& v, float px, float py, float midY, float halfY, float scale, float raise) {
    float u = scale / 0.35f, half = kBodyHeight / 2 * u;
    // Running makes the body jump while its shadow stays, so the head is found by the upper edge of the sprite.
    float top = midY + halfY - 0.032f * u - py;            // the sprite has an empty margin
    if (top < 0.22f * u || top > 0.50f * u) top = half;     // some other animation
    float up = raise * kBodyHeight * u;
    s.h = kBodyHeight * u * v.ppu;
    s.wx = px; s.wy = py + top - half + up; s.gwy = py + up;
    s.x = v.px(s.wx); s.y = v.py(s.wy); s.gy = v.py(s.gwy);
}

// ---- Movement ----
static V2 PetHome(const Seen& p, float face) { return { -0.66f * face, 0.42f }; }   // world up, in body heights

void WearStep(WearState& s, const Look& l, const Seen& p, double now, float dt) {
    const float unit = kBodyHeight;
    float dx = p.wx - s.lastX, dy = p.gwy - s.lastY, moved = sqrtf(dx * dx + dy * dy);
    V2 home = PetHome(p, s.face);
    if (!s.started || moved > 2.5f || now - s.seen > 0.6) {   // first seen, moved by the game or seen again: no streak across the map
        s.started = true; s.speed = 0; s.face = p.dir; s.trail.clear();
        home = PetHome(p, s.face);
        s.petX = p.wx + home.x * unit; s.petY = p.gwy + home.y * unit;
        moved = 0;
    }
    s.lastX = p.wx; s.lastY = p.gwy; s.seen = now;
    if (dt <= 0) return;
    s.speed += ((std::min)(6.f, moved / dt) - s.speed) * Sat(dt * 8);
    s.face += (p.dir - s.face) * Sat(dt * 9);
    s.phase += dt * (2.4f + 1.6f * Sat(s.speed / 2.5f));
    float k = Sat(dt * 4.2f);
    s.petX += (p.wx + home.x * unit - s.petX) * k;
    s.petY += (p.gwy + home.y * unit - s.petY) * k;
    while (!s.trail.empty() && now - s.trail.front().born > 1.5) s.trail.pop_front();
    if (l.trail && moved > 0) {
        s.step += moved;
        if (s.step > 0.26) {
            s.step = 0;
            int n = (int)(now * 1000) & 0xFFFFF;
            s.trail.push_back({ p.wx - p.dir * 0.08f + (Noise(n) - 0.5f) * 0.22f, p.gwy - 0.32f + (Noise(n + 7) - 0.5f) * 0.10f,
                (float)now, 0.7f + 0.6f * Noise(n + 3), Noise(n + 5) * 6.28f, l.trail });
            if (s.trail.size() > 40) s.trail.pop_front();
        }
    }
}

// ---- Small shapes ----
static std::vector<V2> StarPath(float x, float y, float r, float inner, int points, float turn) {
    std::vector<V2> p;
    for (int i = 0; i < points * 2; i++) {
        float a = turn - kPi / 2 + i * kPi / points, k = i & 1 ? r * inner : r;
        p.push_back({ x + cosf(a) * k, y + sinf(a) * k });
    }
    return p;
}
static void Flake(const Pen& p, float x, float y, float r, float turn, Rgb c, float a) {
    unsigned k = p.C(c, a), e = p.C(c, a * 0.85f);
    for (int i = 0; i < 6; i++) {
        float t = turn + i * kPi / 3, cs = cosf(t), sn = sinf(t);
        p.Line({ { x, y }, { x + cs * r, y + sn * r } }, r * 0.17f, r * 0.12f, k, k);
        for (int q = -1; q <= 1; q += 2) {
            float b = t + q * 0.85f;
            V2 m{ x + cs * r * 0.55f, y + sn * r * 0.55f };
            p.Line({ m, { m.x + cosf(b) * r * 0.34f, m.y + sinf(b) * r * 0.34f } }, r * 0.12f, r * 0.08f, e, e);
        }
    }
    p.Disc(x, y, r * 0.15f, c, a);
}
static std::vector<V2> OvalPath(float x, float y, float rx, float ry, int n = 40) {
    std::vector<V2> p;
    for (int i = 0; i < n; i++) p.push_back({ x + cosf(i * 2 * kPi / n) * rx, y + sinf(i * 2 * kPi / n) * ry });
    return p;
}
// w = width, y = lower edge
static void Crown3(const Pen& p, const Turn& t, float y, float w, Rgb a, Rgb b, bool jewels) {
    const int n = 40, m = 5; Net g(n, m, true);
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        float u = 2 * kPi * i / n, spike = powf(fabsf(cosf(u * 2.5f + kPi / 2)), 1.6f), q = j / (float)(m - 1);
        float r = w / 2 * (1 + 0.16f * q), h = w * (0.24f + 0.38f * spike);
        g.P(i, j) = { cosf(u) * r, y - h * q, sinf(u) * r };
        g.C(i, j) = Mix(a, b, q);
    }
    {   // the inner side, seen over the front edge
        Net back(n + 1, m, false); for (int j = 0; j < m; j++) for (int i = 0; i <= n; i++) { P3 q = g.P(i % n, j); back.P(i, j) = { q.x * 0.96f, q.y, q.z * 0.96f }; back.C(i, j) = Mix(g.C(i % n, j), kNight, 0.45f); } Finish f; f.gloss = 0.1f; f.line = 0; f.tile = tVelvet; Draw(p, t, back, f);
        Net cap = Ball({ 0, y - w * 0.12f, 0 }, w * 0.46f, w * 0.30f, w * 0.46f, Mix(b, { 200, 30, 60 }, 0.55f), Mix(b, { 90, 10, 40 }, 0.6f), 20, 9);   // a velvet cap inside
        Finish soft; soft.gloss = 0.2f; soft.sharp = 6; soft.line = 0; soft.tile = tVelvet; Draw(p, t, cap, soft);
    }
    Finish gold; gold.gloss = 0.95f; gold.sharp = 16; gold.line = 0.011f; gold.tile = tMetal; gold.across = 10; gold.along = 4;
    Draw(p, t, g, gold);
    Net edge = Tube(Circle({ 0, y, 0 }, w * 0.505f, w * 0.505f, 40), [&](float) { return w * 0.038f; }, Mix(a, kWhite, 0.25f), Mix(a, kWhite, 0.25f), 8, true);
    Finish cord = gold; cord.tile = tRope; cord.across = 8; cord.along = 4; cord.line = 0.006f; cord.part = 2; Draw(p, t, edge, cord);
    Finish gem; gem.gloss = 1; gem.sharp = 12; gem.line = 0.006f;
    static const Rgb stones[5] = { { 235, 60, 96 }, { 80, 190, 255 }, { 120, 230, 140 }, { 235, 60, 96 }, { 80, 190, 255 } };
    if (!jewels) return;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 5; i++) {
        float u = 2 * kPi * i / 5 + kPi / 5; P3 dir{ cosf(u), 0, sinf(u) };
        bool near_ = t(dir).z - t(P3{ 0, 0, 0 }).z > 0;
        if (near_ != (pass == 1)) continue;
        P3 tip{ dir.x * w * 0.58f, y - w * 0.65f, dir.z * w * 0.58f }, stone{ dir.x * w * 0.53f, y - w * 0.15f, dir.z * w * 0.53f };
        if (near_) { Net s = Ball(stone, w * 0.065f, w * 0.065f, w * 0.065f, stones[i], stones[i], 8, 6); Draw(p, t, s, gem); }
        Net s = Ball(tip, w * 0.055f, w * 0.055f, w * 0.055f, Mix(a, kWhite, 0.5f), a, 8, 6); Draw(p, t, s, gem);
    }
}

void PetShape(const Pen& p, int kind, float x, float y, float r, const LookTint& t, double now) {
    float ph = (float)fmod(now, 600.0);
    Rgb a = TintAt(t, 0, now), b = TintAt(t, 1, now), m = TintAt(t, 0.5f, now);
    float pulse = 0.5f + 0.5f * sinf(ph * 3.1f);
    p.Glow(x, y, r * (2.3f + 0.3f * pulse), m, 0.34f + 0.12f * pulse);
    Pen at = p; at.ox = p.ox + p.dir * x * p.s; at.oy = p.oy + y * p.s; at.s = p.s * r; at.dir = 1;   // from here one unit is the size of the pet
    float sway = 0.55f * sinf(ph * 1.1f);
    Turn view = Turn::Yaw(sway);
    Finish f; f.line = 0.10f; f.gloss = 0.7f; f.sharp = 18;
    Finish eye; eye.line = 0; eye.gloss = 0.9f;
    auto eyes = [&](float ex, float ey, float ez, float rx, float ry) {
        for (int q = -1; q <= 1; q += 2) { Net e = Ball({ q * ex, ey, ez }, rx, ry, rx * 0.6f, { 40, 30, 46 }, { 40, 30, 46 }, 8, 6); Draw(at, view, e, eye); }
    };
    switch (kind) {
    case 1: {   // firefly
        float beat = 0.5f + 0.9f * fabsf(sinf(ph * 17));
        for (int q = -1; q <= 1; q += 2) {
            Net w(5, 6, false);
            for (int j = 0; j < 6; j++) for (int i = 0; i < 5; i++) { float u = j / 5.f, a2 = (i / 4.f - 0.5f) * 2; w.P(i, j) = { q * u * cosf(beat) * 1.15f, -0.35f - u * sinf(beat) * 1.15f, a2 * 0.42f * sinf(powf(u, 0.6f) * kPi * 0.92f) - 0.1f }; w.C(i, j) = { 214, 236, 255 }; }
            Finish wing; wing.alpha = 0.66f; wing.line = 0.03f; wing.tile = tFeather; wing.across = 4; wing.along = 5; Draw(at, view, w, wing);
        }
        Net tail = Ball({ 0, 0.36f, -0.05f }, 0.40f, 0.50f, 0.40f, Mix(a, kWhite, 0.5f), a); Finish g = f; g.glow = 0.75f; g.tile = tHorn; g.across = 6; g.along = 7; Draw(at, view, tail, g);
        p.Glow(x, y + r * 0.35f, r * 1.2f, a, 0.45f + 0.4f * pulse);
        Net head = Ball({ 0, -0.30f, 0.05f }, 0.40f, 0.38f, 0.40f, { 96, 80, 104 }, { 58, 46, 66 }); Finish fuzz = f; fuzz.tile = tFur; Draw(at, view, head, fuzz);
        for (int q = -1; q <= 1; q += 2) {   // feelers with a little lamp at the end
            Net feel = Tube(std::vector<P3>{ { q * 0.12f, -0.60f, 0.05f }, { q * 0.22f, -0.86f, 0.10f }, { q * 0.42f, -0.98f, 0.10f } }, [](float) { return 0.035f; }, { 70, 58, 80 }, { 70, 58, 80 }, 6);
            Finish thin = f; thin.line = 0.02f; Draw(at, view, feel, thin);
            Net dot = Ball({ q * 0.45f, -1.0f, 0.10f }, 0.075f, 0.075f, 0.075f, Mix(a, kWhite, 0.4f), a, 8, 6); thin.glow = 0.6f; Draw(at, view, dot, thin);
        }
        for (int q = -1; q <= 1; q += 2) { Net e = Ball({ q * 0.17f, -0.32f, 0.38f }, 0.10f, 0.13f, 0.06f, kWhite, kWhite, 8, 6); Draw(at, view, e, eye); }
        break;
    }
    case 2: {   // a snowflake of ice sticks, slowly turning
        Turn w = Turn::Yaw(0.7f * sinf(ph * 0.9f), { 0, 0, 0 }, 1, 0.12f);
        Finish ice; ice.gloss = 0.8f; ice.sharp = 10; ice.line = 0.022f; ice.glow = 0.45f;
        for (int i = 0; i < 6; i++) {
            float q = i * kPi / 3 + ph * 0.12f; P3 d{ cosf(q), sinf(q), 0 }, s{ -d.y, d.x, 0 };
            Net arm = Tube(std::vector<P3>{ { 0, 0, 0 }, d * 0.5f, d * 1.05f }, [](float u) { return 0.17f - 0.06f * u; }, Mix(a, kWhite, 0.7f), Mix(a, kWhite, 0.35f), 6); Draw(at, w, arm, ice);
            for (int e = -1; e <= 1; e += 2) { Net twig = Tube(std::vector<P3>{ d * 0.55f, d * 0.85f + s * (0.30f * e) }, [](float) { return 0.105f; }, Mix(a, kWhite, 0.6f), Mix(b, kWhite, 0.4f), 6); Draw(at, w, twig, ice); }
        }
        break;
    }
    case 3: at.s = p.s; Crown3(at, Turn::Yaw(ph * 0.8f), r * 0.5f, r * 1.7f, a, b, true); break;
    case 4: {   // star with a face
        Net s = Cushion([](float q) { float u = q * 2 * kPi - kPi / 2, w = 0.5f + 0.5f * cosf(5 * q * 2 * kPi); float k = 0.62f + 0.55f * powf(w, 1.3f); return V2{ cosf(u) * k, sinf(u) * k }; }, 0.40f, Mix(a, kWhite, 0.3f), b, 40);
        Finish plush = f; plush.gloss = 0.45f; plush.sharp = 10; plush.tile = tVelvet; plush.across = 10; plush.along = 6; Draw(at, view, s, plush);
        eyes(0.20f, 0.02f, 0.40f, 0.08f, 0.13f);
        for (int q = -1; q <= 1; q += 2) { Net c = Ball({ q * 0.40f, 0.20f, 0.34f }, 0.10f, 0.06f, 0.03f, { 255, 128, 150 }, { 255, 128, 150 }, 8, 6); Draw(at, view, c, eye); }
        break;
    }
    case 5: {   // heart
        at.s *= 1 + 0.09f * (std::max)(0.f, sinf(ph * 5));
        Net s = Cushion([](float q) { float u = q * 2 * kPi, sn = sinf(u); return V2{ 16 * sn * sn * sn / 15.f, -(13 * cosf(u) - 5 * cosf(2 * u) - 2 * cosf(3 * u) - cosf(4 * u)) / 15.f }; }, 0.48f, Mix(a, kWhite, 0.15f), b, 36);
        f.gloss = 0.95f; f.tile = tSatin; f.across = 12; f.along = 6; Draw(at, view, s, f);
        break;
    }
    case 6: {   // ghost
        const int n = 20, m = 9; Net g(n, m, true);
        for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
            float q = j / (float)(m - 1), u = 2 * kPi * i / n, k = q < 0.45f ? sinf(q / 0.45f * kPi / 2) * 0.78f : 0.78f + 0.10f * (q - 0.45f), low = q > 0.8f ? (q - 0.8f) * 0.9f * sinf(u * 5 + ph * 4) : 0;
            g.P(i, j) = { cosf(u) * k, -0.92f + 1.75f * (q < 0.45f ? 0.45f * (1 - cosf(q / 0.45f * kPi / 2)) : q) + low, sinf(u) * k * 0.85f };
            g.C(i, j) = Mix(Mix(a, kWhite, 0.65f), Mix(b, kWhite, 0.3f), q);
        }
        f.alpha = 0.94f; f.tile = tVelvet; f.across = 10; f.along = 4; Draw(at, view, g, f);
        eyes(0.27f, -0.18f, 0.66f, 0.12f, 0.17f);
        Net o = Ball({ 0, 0.16f, 0.72f }, 0.10f, 0.08f, 0.05f, { 40, 30, 46 }, { 40, 30, 46 }, 8, 6); Draw(at, view, o, eye);
        break;
    }
    case 7: {   // Cook: a round troll in a tall hat, stirring with a ladle
        float step = sinf(ph * 4), puff = 1 + 0.03f * sinf(ph * 2.2f);
        Rgb skin = Mix(a, { 178, 150, 214 }, 0.45f), dark = Mix(skin, kNight, 0.25f), cloth{ 250, 246, 236 };
        Finish hide = f; hide.line = 0.05f; hide.gloss = 0.35f; hide.tile = tVelvet; hide.across = 8; hide.along = 5;
        Finish plain = f; plain.line = 0.045f; plain.gloss = 0.3f;
        for (int q = -1; q <= 1; q += 2) { Net s = Ball({ q * 0.34f, 0.92f - 0.05f * (std::max)(0.f, q * step), 0.12f }, 0.24f, 0.13f, 0.30f, { 150, 98, 62 }, { 98, 60, 42 }, 10, 6); Draw(at, view, s, plain); }
        Net arm = Tube(std::vector<P3>{ { -0.66f, 0.10f, 0.10f }, { -0.90f, 0.34f, 0.24f }, { -0.72f, 0.52f, 0.52f } }, [](float u) { return 0.17f - 0.02f * u; }, skin, dark, 9); Draw(at, view, arm, hide);
        Net belly = Ball({ 0, 0.30f, 0 }, 0.80f * puff, 0.64f, 0.70f * puff, skin, dark, 20, 12); Draw(at, view, belly, hide);
        Net apron(9, 7, false);   // lies on the belly
        for (int j = 0; j < 7; j++) for (int i = 0; i < 9; i++) { float u = (i / 8.f - 0.5f) * 1.5f, w = -0.35f + 1.15f * j / 6.f; apron.P(i, j) = { sinf(u) * cosf(w) * 0.83f * puff, 0.30f + sinf(w) * 0.67f, cosf(u) * cosf(w) * 0.74f * puff }; apron.C(i, j) = j == 5 ? b : cloth; }
        Finish linen; linen.gloss = 0.1f; linen.line = 0.03f; linen.tile = tKnit; linen.across = 4; linen.along = 3; Draw(at, view, apron, linen);
        Net head = Ball({ 0, -0.38f, 0.08f }, 0.48f, 0.40f, 0.44f, Mix(skin, kWhite, 0.15f), skin, 16, 10);
        for (int q = -1; q <= 1; q += 2) { Net ear = Tube(std::vector<P3>{ { q * 0.38f, -0.36f, 0 }, { q * 0.62f, -0.42f, 0 }, { q * 0.80f, -0.34f, 0 } }, [](float u) { return 0.13f * (1 - u) + 0.02f; }, skin, dark, 8); Draw(at, view, ear, hide); }
        Draw(at, view, head, hide);
        for (int q = -1; q <= 1; q += 2) {
            Net w = Ball({ q * 0.18f, -0.42f, 0.47f }, 0.115f, 0.135f, 0.06f, kWhite, kWhite, 10, 7); Finish lid = eye; lid.line = 0.02f; Draw(at, view, w, lid);
            Net e = Ball({ q * 0.165f, -0.40f, 0.53f }, 0.055f, 0.075f, 0.03f, { 40, 30, 46 }, { 40, 30, 46 }, 8, 6); Draw(at, view, e, eye);
        }
        Net nose = Ball({ 0, -0.27f, 0.54f }, 0.13f, 0.10f, 0.11f, Mix(skin, { 255, 130, 150 }, 0.5f), skin, 10, 7); plain.line = 0.025f; Draw(at, view, nose, plain);
        Net smile = Tube(std::vector<P3>{ { -0.18f, -0.14f, 0.47f }, { 0, -0.08f, 0.51f }, { 0.18f, -0.14f, 0.47f } }, [](float) { return 0.022f; }, { 62, 36, 62 }, { 62, 36, 62 }, 6); Draw(at, view, smile, eye);
        Finish hat; hat.gloss = 0.2f; hat.line = 0.045f; hat.tile = tSatin; hat.across = 6; hat.along = 4;
        Net tall = Tube(std::vector<P3>{ { 0, -0.66f, 0.04f }, { 0, -0.90f, 0.02f }, { 0.02f, -1.02f, 0 }, { 0.05f, -1.18f, 0 }, { 0.06f, -1.30f, 0 }, { 0.06f, -1.33f, 0 } }, [](float u) { return u < 0.3f ? 0.33f : u < 0.9f ? 0.33f + 0.17f * sinf((u - 0.3f) / 0.6f * kPi * 0.75f) : 0.02f; }, kWhite, cloth, 16); Draw(at, view, tall, hat);
        Net band = Tube(Circle({ 0, -0.68f, 0.04f }, 0.36f, 0.35f, 24), [](float) { return 0.06f; }, b, b, 7, true); hat.part = 2; Draw(at, view, band, hat);
        float sw = 0.12f * sinf(ph * 3); P3 grip{ 0.72f, 0.42f, 0.50f }, end{ 0.86f + sw, -0.42f, 0.56f };
        Finish steel; steel.gloss = 0.9f; steel.sharp = 14; steel.line = 0.035f; steel.tile = tMetal; steel.across = 5; steel.along = 3;
        Net rod = Tube(std::vector<P3>{ grip + (grip - end) * 0.25f, grip, end }, [](float) { return 0.045f; }, { 170, 112, 66 }, { 206, 212, 226 }, 7); Draw(at, view, rod, steel);
        Net cup = Ball(end + P3{ 0, -0.10f, 0 }, 0.21f, 0.17f, 0.21f, { 236, 240, 250 }, { 150, 158, 180 }, 12, 7); Draw(at, view, cup, steel);
        Net soup = Ball(end + P3{ 0, -0.17f, 0.05f }, 0.16f, 0.09f, 0.16f, Mix(b, kWhite, 0.3f), b, 10, 6); Finish hot = eye; hot.glow = 0.6f; Draw(at, view, soup, hot);
        Net arm2 = Tube(std::vector<P3>{ { 0.64f, 0.10f, 0.12f }, { 0.88f, 0.26f, 0.30f }, { 0.73f, 0.40f, 0.55f } }, [](float u) { return 0.17f - 0.02f * u; }, skin, dark, 9); hide.across = 9; Draw(at, view, arm2, hide);
        break;
    }
    case 8: {   // Fluffy spider in a scarf, hanging on its own thread
        Rgb fur = Mix(a, kWhite, 0.25f), deep = Mix(b, kNight, 0.25f);
        Net thread = Tube(std::vector<P3>{ { 0, -0.55f, -0.10f }, { 0.02f, -1.1f, -0.10f }, { 0, -1.75f, -0.10f } }, [](float) { return 0.014f; }, kWhite, kWhite, 5); Finish silk = eye; silk.alpha = 0.6f; Draw(at, view, thread, silk);
        Finish hair = f; hair.line = 0.05f; hair.gloss = 0.2f; hair.tile = tFur; hair.across = 5; hair.along = 3;
        auto leg = [&](int q, int i) {
            float w = 0.10f * sinf(ph * 5 + i * 1.7f + q), z = 0.36f - i * 0.24f, wide = 0.95f + 0.10f * (i == 1 || i == 2);
            std::vector<P3> path; for (int e = 0; e <= 7; e++) path.push_back(Curve({ q * 0.42f, 0.12f, z * 0.8f }, { q * wide, -0.62f + 0.10f * i + w, z * 1.5f }, { q * (wide + 0.16f), 0.74f - 0.12f * i + w * 0.4f, z * 1.9f }, e / 7.f));
            Net l = Tube(path, [](float u) { return 0.095f - 0.055f * u; }, fur, deep, 8); Finish h = hair; h.line = 0.04f; Draw(at, view, l, h);
            Net sock = Ball(path.back(), 0.085f, 0.075f, 0.085f, kWhite, Mix(b, kWhite, 0.6f), 8, 6); h.tile = tSolid; Draw(at, view, sock, h);
        };
        for (int i = 3; i >= 2; i--) for (int q = -1; q <= 1; q += 2) leg(q, i);
        Net back = Ball({ 0, -0.12f, -0.42f }, 0.60f, 0.56f, 0.56f, fur, deep, 18, 11); Draw(at, view, back, hair);
        for (int q = -1; q <= 1; q++) { Net spot = Ball({ q * 0.27f, -0.55f + 0.05f * q * q, -0.22f }, 0.10f, 0.07f, 0.09f, Mix(b, kWhite, 0.5f), b, 8, 6); Finish s = eye; s.glow = 0.4f; Draw(at, view, spot, s); }
        for (int i = 1; i >= 0; i--) for (int q = -1; q <= 1; q += 2) leg(q, i);
        Net head = Ball({ 0, 0.12f, 0.22f }, 0.54f, 0.47f, 0.46f, Mix(fur, kWhite, 0.2f), fur, 18, 11); Draw(at, view, head, hair);
        static const float ex[6] = { -0.19f, 0.19f, -0.38f, 0.38f, -0.13f, 0.13f }, ey[6] = { 0.12f, 0.12f, -0.06f, -0.06f, -0.17f, -0.17f }, er[6] = { 0.165f, 0.165f, 0.075f, 0.075f, 0.06f, 0.06f }, ez[6] = { 0.62f, 0.62f, 0.50f, 0.50f, 0.58f, 0.58f };
        for (int i = 5; i >= 0; i--) {
            Net e = Ball({ ex[i], ey[i], ez[i] }, er[i], er[i] * 1.12f, er[i] * 0.55f, { 52, 40, 66 }, { 28, 22, 38 }, 10, 7); Draw(at, view, e, eye);
            Net g = Ball({ ex[i] - er[i] * 0.3f, ey[i] - er[i] * 0.4f, ez[i] + er[i] * 0.55f }, er[i] * 0.32f, er[i] * 0.32f, er[i] * 0.15f, kWhite, kWhite, 7, 5); Draw(at, view, g, eye);
        }
        for (int q = -1; q <= 1; q += 2) { Net c = Ball({ q * 0.37f, 0.28f, 0.54f }, 0.085f, 0.05f, 0.03f, { 255, 128, 150 }, { 255, 128, 150 }, 8, 6); Draw(at, view, c, eye); }
        Net smile = Tube(std::vector<P3>{ { -0.08f, 0.33f, 0.64f }, { 0, 0.37f, 0.66f }, { 0.08f, 0.33f, 0.64f } }, [](float) { return 0.018f; }, { 40, 30, 46 }, { 40, 30, 46 }, 6); Draw(at, view, smile, eye);
        Finish wool; wool.gloss = 0.1f; wool.line = 0.035f; wool.tile = tKnit; wool.across = 4; wool.along = 3; wool.part = 2;
        Net scarf = Tube(Circle({ 0, 0.50f, 0.18f }, 0.43f, 0.42f, 24), [](float) { return 0.10f; }, b, Mix(b, kWhite, 0.4f), 8, true); Draw(at, view, scarf, wool); wool.part = 0;
        Net tail = Tube(std::vector<P3>{ { 0.24f, 0.52f, 0.58f }, { 0.30f, 0.72f, 0.62f }, { 0.27f + 0.05f * sinf(ph * 3), 0.94f, 0.60f } }, [](float) { return 0.09f; }, b, Mix(b, kWhite, 0.4f), 8); Draw(at, view, tail, wool);
        break;
    }
    case 9: {   // Shade: a hooded wisp of smoke that carries a lantern
        Rgb smoke = Mix({ 46, 42, 78 }, b, 0.28f), pale = Mix(smoke, a, 0.55f);
        for (int i = 0; i < 5; i++) { float q = (float)fmod(ph * 0.45f + i * 0.2f, 1.0); p.Glow(x + p.dir * r * 0.35f * sinf(i * 2.4f + ph), y + r * (0.55f + 0.95f * q), r * (0.42f - 0.22f * q), pale, 0.5f * (1 - q)); }
        const int n = 20, m = 12; Net g(n, m, true);   // the cloak thins out into a curling tail
        for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
            float q = j / (float)(m - 1), u = 2 * kPi * i / n, k = q < 0.4f ? 0.62f * sinf(q / 0.4f * kPi / 2) : 0.62f * powf((1 - q) / 0.6f, 0.75f) + 0.01f, fold = 1 + 0.08f * q * sinf(u * 6 + ph * 2), bend = q * q * 0.42f * sinf(ph * 1.8f - q * 3);
            g.P(i, j) = { cosf(u) * k * fold + bend, -0.95f + 2.15f * q, sinf(u) * k * fold * 0.9f };
            g.C(i, j) = Mix(smoke, pale, powf(q, 1.5f));
        }
        Finish robe = f; robe.line = 0.05f; robe.gloss = 0.25f; robe.sharp = 8; robe.tile = tVelvet; robe.across = 10; robe.along = 5; Draw(at, view, g, robe);
        Net face = Ball({ 0, -0.42f, 0.42f }, 0.36f, 0.33f, 0.20f, { 20, 16, 34 }, { 30, 24, 50 }, 16, 9); Draw(at, view, face, eye);
        std::vector<P3> rim; for (int i = 0; i < 26; i++) { float u = 2 * kPi * i / 26; rim.push_back({ cosf(u) * 0.38f, -0.43f + sinf(u) * 0.36f, 0.50f - 0.05f * cosf(u) * cosf(u) }); }
        Net hem = Tube(rim, [](float) { return 0.055f; }, a, b, 7, true); Finish cord; cord.gloss = 0.5f; cord.line = 0.03f; cord.tile = tRope; cord.across = 7; cord.along = 3; Draw(at, view, hem, cord);
        float blink = fmodf(ph, 3.7f) < 0.14f ? 0.15f : 1.f; Finish lamp; lamp.line = 0; lamp.glow = 0.9f;
        for (int q = -1; q <= 1; q += 2) { Net e = Ball({ q * 0.145f, -0.42f, 0.61f }, 0.075f, 0.115f * blink, 0.03f, Mix(a, kWhite, 0.8f), Mix(a, kWhite, 0.5f), 9, 6); Draw(at, view, e, lamp); }
        P3 hand{ 0.62f, 0.02f, 0.50f }, low = hand + P3{ 0.07f * sinf(ph * 2.3f), 0.52f, 0 };
        Net sleeve = Tube(std::vector<P3>{ { 0.38f, 0.02f, 0.30f }, { 0.54f, 0.10f, 0.44f }, hand }, [](float u) { return 0.15f - 0.05f * u; }, smoke, pale, 9); Draw(at, view, sleeve, robe);
        Finish brass; brass.gloss = 0.9f; brass.sharp = 14; brass.line = 0.03f; brass.tile = tMetal; brass.across = 5; brass.along = 3; Rgb gold{ 238, 190, 98 }, old{ 164, 112, 50 };
        Net chain = Tube(std::vector<P3>{ hand, low + P3{ 0, -0.24f, 0 } }, [](float) { return 0.026f; }, gold, old, 6); Draw(at, view, chain, brass);
        V2 spot; { P3 l = view(low); spot = { x + p.dir * l.x * r, y + l.y * r }; } p.Glow(spot.x, spot.y, r * (0.85f + 0.15f * pulse), { 255, 196, 104 }, 0.7f);
        Net fire = Ball(low, 0.16f, 0.19f, 0.16f, { 255, 246, 206 }, { 255, 176, 84 }, 10, 7); Draw(at, view, fire, lamp);
        for (int i = 0; i < 4; i++) { float u = i * kPi / 2 + 0.6f; P3 d{ cosf(u) * 0.17f, 0, sinf(u) * 0.17f }; if (view(low + d).z < view(low).z) continue; Net bar = Tube(std::vector<P3>{ low + d + P3{ 0, -0.18f, 0 }, low + d + P3{ 0, 0.18f, 0 } }, [](float) { return 0.02f; }, gold, old, 5); Draw(at, view, bar, brass); }
        Net foot = Ball(low + P3{ 0, 0.20f, 0 }, 0.20f, 0.05f, 0.20f, gold, old, 10, 6), cap = Ball(low + P3{ 0, -0.20f, 0 }, 0.20f, 0.08f, 0.20f, gold, old, 10, 6); Draw(at, view, foot, brass); Draw(at, view, cap, brass);
        break;
    }
    }
}

// ---- At the back: aura, ring, wings, cape ----
static Pen PenFor(std::vector<PV>& out, const WearState& s, const Look& l, const Seen& p) {
    Pen n; n.out = &out; n.ox = p.x; n.oy = p.y; n.s = p.h; n.dir = n.face = p.dir; n.alpha = p.alpha;
    return n;
}

// The wardrobe turns with the character: 0 looks right, pi looks left, everything between is the turn itself.
static float YawOf(const WearState& s) { return acosf((std::max)(-1.f, (std::min)(1.f, s.face))); }

static void Angel(const Pen& p, const LookTint& t, float flap, float k, double now) {
    for (int side = -1; side <= 1; side += 2) {
        float fold = 0.42f + 0.38f * flap;   // the wing swings to the viewer and back, so its width changes like a real one
        for (int layer = 0; layer < 3; layer++) {   // long feathers, the second row and the small ones at the shoulder
            int n = layer == 2 ? 4 : layer ? 6 : 9;
            for (int i = n - 1; i >= 0; i--) {
                float q = i / (float)(n - 1), ang = -1.12f + q * 1.55f + flap * (0.26f - 0.10f * q);
                float len = (layer == 2 ? 0.24f : layer ? 0.45f : 0.72f) * (1 - 0.45f * q) * k, wide = (layer == 2 ? 0.060f : layer ? 0.066f : 0.074f) * k, bz = layer * 0.045f;
                Rgb c0 = Mix(TintAt(t, q, now), kWhite, layer ? 0.90f : 0.80f), c1 = Mix(TintAt(t, q, now), kWhite, layer ? 0.55f : 0.25f);
                Net f(5, 8, false);   // four cells across and seven along: one feather is exactly one tile
                for (int e = 0; e < 8; e++) for (int a = 0; a < 5; a++) {
                    float u = e / 7.f, v = (a / 4.f - 0.5f) * 2, w = wide * sinf(powf(0.04f + 0.95f * u, 0.7f) * kPi) + 0.004f;
                    float x = len * u * cosf(ang) - v * w * sinf(ang), y = len * u * sinf(ang) + v * w * cosf(ang), z = bz + 0.030f * (1 - v * v) * k - 0.10f * u * u * k;
                    f.P(a, e) = { side * (0.14f + x * cosf(fold) + z * sinf(fold)), -0.06f + q * 0.13f + y, z * cosf(fold) - x * sinf(fold) * 0.6f };
                    f.C(a, e) = Mix(c0, c1, u);
                }
                Finish s; s.gloss = 0.22f; s.line = 0.007f; s.tile = tFeather; s.across = 4; s.along = 7; Draw(p, Turn::Yaw(0, { 0, 0, 0 }, 1, 0.12f), f, s);
            }
        }
    }
}

static void Demon(const Pen& p, const LookTint& t, float flap, float k, double now) {
    Rgb a = TintAt(t, 0, now), b = TintAt(t, 1, now), skin = Mix(kNight, b, 0.55f), edge = Mix(kNight, b, 0.95f);
    Turn view = Turn::Yaw(0, { 0, 0, 0 }, 1, 0.12f);
    for (int side = -1; side <= 1; side += 2) {
        float fold = 0.35f + 0.35f * flap;
        static const float angs[4] = { -0.98f, -0.42f, 0.10f, 0.58f }, lens[4] = { 0.86f, 0.82f, 0.64f, 0.44f };
        auto at = [&](float finger, float u, float bulge) {   // finger 0..3, u from the root to the tip
            int i = (std::min)(2, (int)finger); float q = finger - i, s = q * q * (3 - 2 * q);
            float ang = angs[i] + (angs[i + 1] - angs[i]) * q + flap * 0.24f, len = (lens[i] + (lens[i + 1] - lens[i]) * s) * (1 - 0.30f * sinf(q * kPi)) * k;
            float x = cosf(ang) * len * u, y = sinf(ang) * len * u - 0.06f * k * sinf(u * kPi), z = -bulge * sinf(q * kPi) * sinf(u * kPi * 0.8f) * 0.16f * k + 0.05f * sinf(u * kPi) * k;
            return P3{ side * (0.13f + x * cosf(fold) + z * sinf(fold)), -0.02f + y, z * cosf(fold) - x * sinf(fold) * 0.5f };
        };
        Net w(25, 8, false);
        for (int j = 0; j < 8; j++) for (int i = 0; i < 25; i++) { float u = j / 7.f; w.P(i, j) = at(i / 8.f, u, 1); w.C(i, j) = Mix(skin, edge, u); }
        Finish s; s.gloss = 0.40f; s.sharp = 10; s.tile = tLeather; s.across = 6; s.along = 4; Draw(p, view, w, s);
        for (int i = 0; i < 3; i++) for (int v = 1; v < 4; v++) {   // veins between the fingers
            std::vector<P3> vein; for (int q = 0; q <= 4; q++) { P3 o = at(i + 0.5f + (v - 2) * 0.10f * q, 0.22f + 0.17f * q, 1); o.z += 0.012f; vein.push_back(o); }
            Net g = Tube(vein, [&](float u) { return (0.0060f - 0.004f * u) * k; }, Mix(edge, a, 0.4f), Mix(edge, a, 0.15f), 5);
            Finish h; h.gloss = 0.4f; h.line = 0; Draw(p, view, g, h);
        }
        for (int i = 3; i >= 0; i--) {
            std::vector<P3> bone; for (int q = 0; q <= 8; q++) { P3 o = at((float)i, q / 8.f, 0); o.z += 0.02f; bone.push_back(o); }
            Net g = Tube(bone, [&](float u) { return (0.021f - 0.013f * u) * k; }, Mix(edge, a, 0.5f), Mix(a, kWhite, 0.2f), 7);
            Finish h; h.gloss = 0.7f; h.line = 0.005f; h.tile = tHorn; h.across = 4; h.along = 3; Draw(p, view, g, h);
            P3 tip = at((float)i, 1, 0), way = Unit(tip - at((float)i, 0.86f, 0));   // a claw
            Net claw = Tube(std::vector<P3>{ tip, tip + way * (0.035f * k), tip + way * (0.065f * k) + P3{ 0, 0.022f * k, 0 } }, [&](float u) { return (0.014f * (1 - u) + 0.001f) * k; }, { 250, 240, 220 }, { 190, 176, 160 }, 7);
            h.tile = tSolid; Draw(p, view, claw, h);
        }
        P3 claw = view(at(0, 1, 0));
        p.Glow(claw.x * p.dir, claw.y, 0.08f, a, 0.55f);
    }
}

static void Cyber(const Pen& p, const LookTint& t, float flap, float k, double now) {
    Turn view = Turn::Yaw(0, { 0, 0, 0 }, 1, 0.12f);
    for (int side = -1; side <= 1; side += 2) {
        float fold = 0.35f + 0.25f * flap;
        for (int i = 3; i >= 0; i--) {
            float q = i / 3.f, ang = -0.92f + q * 1.30f + flap * (0.20f - 0.05f * i), len = (0.72f - 0.12f * i) * k;
            Rgb c = TintAt(t, q, now);
            auto put = [&](float x, float y, float z) {   // x along the blade
                float X = x * cosf(ang) - y * sinf(ang), Y = x * sinf(ang) + y * cosf(ang);
                return P3{ side * (0.12f + X * cosf(fold) + z * sinf(fold)), -0.08f + 0.055f * i + Y, z * cosf(fold) - X * sinf(fold) * 0.5f };
            };
            static const float along[5] = { 0.12f, 0.20f, 0.60f, 0.90f, 1.06f }, wide[5] = { 0.010f, 0.036f, 0.052f, 0.034f, 0.002f };
            for (int face = 0; face < 2; face++) {   // two flat faces with a hard edge between them
                Net g(2, 5, false);
                for (int j = 0; j < 5; j++) {
                    g.P(0, j) = put(along[j] * len, 0, 0.055f * k * (wide[j] / 0.05f)); g.P(1, j) = put(along[j] * len, (face ? 1 : -1) * wide[j] * k, 0);
                    g.C(0, j) = Mix(kNight, c, 0.85f); g.C(1, j) = Mix(kNight, c, face ? 0.45f : 0.72f);
                }
                Finish s; s.gloss = 0.9f; s.sharp = 8; s.line = 0.008f; s.tile = tMetal; s.across = 1; s.along = 1; Draw(p, view, g, s);
            }
            P3 r0 = view(put(along[1] * len, 0, 0.05f)), r1 = view(put(along[4] * len, 0, 0.02f));
            float run = fmodf((float)fmod(now, 600.0) * 0.9f + i * 0.23f, 1.f);
            p.Line({ { r0.x * p.dir, r0.y }, { r1.x * p.dir, r1.y } }, 0.012f, 0.004f, p.C(Mix(c, kWhite, 0.5f), 0.95f), p.C(c, 0.8f));
            p.Glow((r0.x + (r1.x - r0.x) * run) * p.dir, r0.y + (r1.y - r0.y) * run, 0.075f, Mix(c, kWhite, 0.5f), 0.9f * sinf(run * kPi));
        }
    }
}

static void Cape(const Pen& p, const LookTint& t, float yaw, float run, double now) {
    float ph = (float)fmod(now, 600.0);
    const int n = 26, m = 10; Net g(n, m, false);
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        float q = j / (float)(m - 1), u = i / (float)(n - 1), wave = sinf(ph * 3.2f - q * 4.2f) * 0.035f * q * (1 + run);
        float l = -0.27f - powf(q, 0.6f) * (0.31f + 0.20f * run) + wave, r = 0.22f + powf(q, 0.7f) * 0.24f * (1 - 0.7f * run) + wave * 0.7f;
        g.P(i, j) = { l + (r - l) * u, -0.20f + q * (0.68f - 0.10f * run * (1 - u)) + 0.012f * sinf(u * 31 + ph * 2) * q, -0.18f + 0.050f * q * sinf(u * 24 + ph * 1.3f + q * 2) };
        g.C(i, j) = TintAt(t, q, now);
    }
    Finish f; f.gloss = 0.30f; f.sharp = 8;
    float c = cosf(yaw); for (P3& v : g.p) v.x *= fabsf(c) < 0.25f ? (c < 0 ? -0.25f : 0.25f) : c;   // stays flat behind the back while turning
    Turn flat = Turn::Yaw(0, { 0, 0, 0 }, 1, 0);
    f.tile = tVelvet; f.across = 5; f.along = 3; Draw(p, flat, g, f);
    std::vector<P3> hem;   // a golden cord along the edge
    for (int j = 1; j < m; j++) hem.push_back(g.P(0, j) + P3{ 0, 0, 0.012f });
    for (int i = 1; i < n; i++) hem.push_back(g.P(i, m - 1) + P3{ 0, 0, 0.012f });
    for (int j = m - 2; j > 0; j--) hem.push_back(g.P(n - 1, j) + P3{ 0, 0, 0.012f });
    Net cord = Tube(hem, [](float) { return 0.0135f; }, { 255, 214, 120 }, { 255, 196, 90 }, 7);
    Finish h; h.gloss = 0.7f; h.sharp = 10; h.line = 0.004f; h.tile = tRope; h.across = 7; h.along = 2; Draw(p, flat, cord, h);
}

static void Ribbons(const Pen& p, const LookTint& t, float yaw, float run, double now) {
    float ph = (float)fmod(now, 600.0), c = cosf(yaw);
    for (int n = 0; n < 2; n++) {
        const int m = 20; Net g(3, m, false);
        for (int j = 0; j < m; j++) for (int i = 0; i < 3; i++) {
            float q = j / (float)(m - 1), twist = sinf(ph * 2.6f - q * 7 + n * 1.7f) * 0.9f * q, w = (0.046f - 0.014f * q) * (i - 1);
            g.P(i, j) = { (-0.20f - q * (0.52f + 0.14f * run - 0.08f * n)) * c, -0.02f + n * 0.05f + q * (0.30f - 0.24f * run + 0.10f * n) + sinf(ph * 4 - q * 6 + n * 1.3f) * 0.055f * q + w * cosf(twist), w * sinf(twist) * 2 - 0.1f };
            g.C(i, j) = TintAt(t, q, now);
        }
        Finish f; f.gloss = 0.7f; f.sharp = 10; f.tile = tSatin; f.across = 2; f.along = 4; Draw(p, Turn::Yaw(0, { 0, 0, 0 }, 1, 0), g, f);
    }
}

// A skin is a whole outfit: what is worn on the body rests under it, the pet and the effects stay. The settings are not touched, so it all returns with the character.
static Look Worn(Look l, const Seen& p) {
    if (p.skinned) { l.hat = l.back = 0; l.flags &= ~(1 | 4); }   // halo and visor
    return l;
}

void WearBack(std::vector<PV>& out, const WearState& s, const Look& own, const Seen& p, double now) {
    const Look l = Worn(own, p);
    float ph = (float)fmod(now, 600.0), k = l.scale / 100.f, run = Sat(s.speed / 2.5f);
    Pen n = PenFor(out, s, l, p);
    n.behind = !p.skinned;   // a skin has another outline and simply covers the glow
    if (l.flags & 2) {
        const LookTint& t = l.tint[kAura];
        float b = 0.5f + 0.5f * sinf(ph * 1.8f);
        n.GlowOval(0, 0, (0.86f + 0.05f * b) * k, (0.98f + 0.05f * b) * k, TintAt(t, 1, now), 0.50f);
        n.GlowOval(0, 0.02f, 0.62f * k, 0.76f * k, TintAt(t, 0, now), 0.60f + 0.15f * b);
        for (int i = 0; i < 9; i++) {
            float q = fmodf(ph * 0.32f + Noise(i) + i * 0.13f, 1.f), x = (Noise(i + 20) - 0.5f) * 1.2f * k + 0.05f * sinf(ph * 2 + i);
            float r = (0.012f + 0.014f * Noise(i + 40)) * k, a = sinf(q * kPi);
            n.Glow(x, 0.48f - q * 1.1f * k, r * 3.2f, TintAt(t, Noise(i + 9), now), 0.6f * a);
            n.Disc(x, 0.48f - q * 1.1f * k, r, kWhite, 0.85f * a);
        }
    }
    if (l.flags & 8) {
        const LookTint& t = l.tint[kRing];
        float body = n.oy; n.oy = p.gy;   // the ring lies on the floor
        for (int i = 0; i < 2; i++) {
            float q = fmodf(ph * 0.55f + i * 0.5f, 1.f), r = (0.30f + 0.26f * q) * k, a = sinf(q * kPi);
            n.Line(OvalPath(0.02f, 0.49f, r, r * 0.30f), 0.022f, 0.022f, n.C(TintAt(t, 0, now), 0.9f * a), n.C(TintAt(t, 1, now), 0.9f * a), true);
        }
        n.GlowOval(0.02f, 0.49f, 0.52f * k, 0.17f * k, TintAt(t, 0.5f, now), 0.55f);
        Net hoop = Tube(Circle({ 0, 0, 0 }, 0.38f * k, 0.38f * k, 36), [](float) { return 0.020f; }, TintAt(t, 0, now), TintAt(t, 1, now), 8, true);
        for (int j = 0; j < hoop.m; j++) for (int i = 0; i < hoop.n; i++) hoop.C(i, j) = TintAt(t, 0.5f + 0.5f * sinf(j * 2 * kPi / hoop.m + ph), now);
        Finish f; f.gloss = 0.9f; f.sharp = 10; f.glow = 0.35f; f.line = 0.007f; f.tile = tMetal; f.across = 4; f.along = 3;
        Turn floor = Turn::Yaw(ph * 0.5f, { 0.02f, 0.49f, 0 }, 1, 0.31f);
        Draw(n, floor, hoop, f);
        for (int i = 0; i < 6; i++) {   // stones ride along the hoop
            float a = i * kPi / 3; Net stone = Ball({ cosf(a) * 0.38f * k, -0.012f, sinf(a) * 0.38f * k }, 0.032f, 0.032f, 0.032f, Mix(TintAt(t, i / 6.f, now), kWhite, 0.55f), TintAt(t, i / 6.f, now), 8, 6);
            Finish gem; gem.gloss = 1; gem.sharp = 10; gem.glow = 0.3f; gem.line = 0.005f; Draw(n, floor, stone, gem);
        }
        n.oy = body;
    }
    float flap = sinf((float)fmod(s.phase, 600.0) * 1.15f);
    const LookTint& t = l.tint[kBack];
    switch (l.back) {
    case 1: Angel(n, t, flap, k, now); break;
    case 2: Demon(n, t, flap, k, now); break;
    case 3: Cyber(n, t, flap, k, now); break;
    case 4: Cape(n, t, YawOf(s), run, now); break;
    case 5: Ribbons(n, t, YawOf(s), run, now); break;
    }
}

// ---- In front: visor, hats, halo, scarf ----
static void Santa(const Pen& p, float yaw, const LookTint& t, float sway, double now) {
    Rgb red = TintAt(t, 1, now), hot = TintAt(t, 0, now);
    Turn v = Turn::Yaw(yaw, { 0.03f * cosf(yaw), -0.40f, 0 });
    std::vector<P3> path;
    for (int i = 0; i <= 14; i++) path.push_back(Curve({ 0, -0.02f, 0 }, { 0.06f, -0.50f, 0.02f }, { -0.46f + sway, -0.24f, 0.10f }, i / 14.f));
    Net cone = Tube(path, [](float u) { return 0.265f * powf(1 - u, 0.85f) + 0.022f; }, Mix(hot, red, 0.2f), red, 18);
    for (int j = 0; j < cone.m; j++) for (int i = 0; i < cone.n; i++) {
        if (j == 5 || j == 6 || j == 10) cone.C(i, j) = Mix(cone.C(i, j), kWhite, 0.80f);                       // knitted stripes
        P3 c{ 0, 0, 0 }; for (int q = 0; q < cone.n; q++) c = c + cone.P(q, j) * (1.f / cone.n);
        cone.P(i, j) = c + (cone.P(i, j) - c) * (1 + 0.05f * sinf(j * 1.9f + i * 0.7f) * sinf(j / 14.f * kPi));   // the cloth is a little crumpled
    }
    Finish cloth; cloth.gloss = 0.20f; cloth.sharp = 6; cloth.tile = tKnit; cloth.across = 3; cloth.along = 3; Draw(p, v, cone, cloth);
    // the brim is a fluffy roll
    Net fur = Tube(Circle({ 0, 0, 0 }, 0.268f, 0.262f, 40), [](float) { return 0.052f; }, kWhite, { 236, 242, 252 }, 9, true);
    for (int j = 0; j < fur.m; j++) for (int i = 0; i < fur.n; i++) { P3& q = fur.P(i, j); float b = 1 + 0.045f * sinf(j * 2 * kPi / 40 * 10) * cosf(i * 1.4f); q = { q.x * b, q.y * (1 + 0.22f * sinf(j * 2 * kPi / 40 * 10)), q.z * b }; }
    Finish soft; soft.gloss = 0.10f; soft.sharp = 6; soft.tile = tFur; soft.across = 5; soft.along = 4; soft.part = 2; Draw(p, v, fur, soft); soft.part = 0;
    Net bob = Ball({ -0.475f + sway, -0.225f, 0.11f }, 0.076f, 0.076f, 0.076f, kWhite, { 232, 240, 252 }, 14, 9); soft.across = 7; Draw(p, v, bob, soft);
    Finish leaf; leaf.gloss = 0.6f; leaf.sharp = 12; leaf.line = 0.006f;   // holly on the brim
    for (int q = -1; q <= 1; q += 2) {
        Net g(5, 8, false);
        for (int j = 0; j < 8; j++) for (int i = 0; i < 5; i++) { float u = j / 7.f, s = (i / 4.f - 0.5f) * 2, w = 0.040f * sinf(powf(u, 0.8f) * kPi) * (1 + 0.35f * sinf(u * 22)) + 0.002f; g.P(i, j) = { 0.10f + q * (0.02f + 0.115f * u), 0.005f - 0.045f * u + s * w, 0.285f + 0.014f * (1 - s * s) }; g.C(i, j) = Mix({ 40, 150, 70 }, { 20, 96, 50 }, fabsf(s)); }
        Draw(p, v, g, leaf);
    }
    for (int q = 0; q < 3; q++) { Net g = Ball({ 0.10f + (q - 1) * 0.030f, q == 1 ? -0.022f : 0.012f, 0.31f }, 0.024f, 0.024f, 0.024f, { 255, 70, 70 }, { 190, 20, 40 }, 9, 7); leaf.gloss = 1; Draw(p, v, g, leaf); }
}

static void Ears(const Pen& p, float yaw, bool fox, const LookTint& t, double now) {
    float ph = (float)fmod(now, 600.0), twitch = powf((std::max)(0.f, sinf(ph * 0.9f)), 24.f) * 0.18f;
    Rgb a = TintAt(t, 0, now), b = TintAt(t, 1, now);
    float h = fox ? 0.32f : 0.25f, w = fox ? 0.115f : 0.118f;
    auto one = [&](int i) {   // the ears stand left and right on the head; the pair turns together with it
        float side = i ? 1.f : -1.f, c = cosf(yaw), lean = side * 0.20f + (i ? twitch : -twitch * 0.5f);
        P3 root{ 0.03f * c + side * 0.158f, -0.405f, 0 };
        auto cone = [&](float k, float depth, float lift, Rgb low, Rgb top) {
            const int n = 14, m = 9; Net g(n, m, true);
            for (int j = 0; j < m; j++) for (int q = 0; q < n; q++) {
                float u = j / (float)(m - 1), r = (1 - u * u * 0.55f - u * 0.45f) + 0.02f, ang = 2 * kPi * q / n;
                float x = cosf(ang) * r * w * k, y = -h * k * u - lift, z = sinf(ang) * r * w * 0.55f * k + depth * (1 - 0.6f * u);
                g.P(q, j) = { root.x + x * cosf(lean) - y * sinf(lean), root.y + x * sinf(lean) + y * cosf(lean), z };
                g.C(q, j) = Mix(low, top, u);
            }
            return g;
        };
        Turn v = Turn::Yaw(0.30f * c, { 0, 0, 0 }, 1, 0.10f);
        Net out = cone(1, 0, 0, a, fox ? Mix(b, kNight, 0.55f) : Mix(a, b, 0.6f)); Finish f; f.gloss = 0.18f; f.sharp = 8; f.tile = tFur; f.across = 7; f.along = 8; Draw(p, v, out, f);
        Net in = cone(0.60f, 0.050f, 0.012f, fox ? Rgb{ 255, 236, 220 } : Rgb{ 255, 196, 214 }, fox ? Rgb{ 255, 222, 200 } : Rgb{ 255, 158, 188 });
        Finish g; g.gloss = 0.12f; g.line = 0; g.tile = fox ? tFur : tVelvet; g.across = 7; g.along = 8; Draw(p, v, in, g);
        if (!fox && i) { Net hoop = Tube(Circle({ 0, 0, 0 }, 0.026f, 0.026f, 16), [](float) { return 0.007f; }, { 255, 220, 130 }, { 255, 190, 80 }, 6, true); Finish h; h.gloss = 1; h.sharp = 8; h.line = 0.004f; Draw(p, Turn::Yaw(0, { root.x + 0.105f, root.y - 0.10f, 0.05f }, 1, 1.3f), hoop, h); }
    };
    one(0); one(1);
}

static void Horns(const Pen& p, float yaw, const LookTint& t, double now) {
    for (int i = 0; i < 2; i++) {
        float d = i ? 1.f : -1.f, cx = 0.03f * cosf(yaw) + d * 0.165f;
        std::vector<P3> path;
        for (int q = 0; q <= 14; q++) path.push_back(Curve({ cx, -0.415f, 0.02f }, { cx + d * 0.19f, -0.54f, 0.10f }, { cx + d * 0.05f, -0.76f, 0.02f }, q / 14.f));
        Net g = Tube(path, [](float u) { return 0.064f * (1 - u) + 0.005f + 0.005f * fabsf(sinf(u * 20)) * (1 - u); }, Mix(TintAt(t, 1, now), kNight, 0.25f), TintAt(t, 0, now), 12);
        Finish f; f.gloss = 0.6f; f.sharp = 12; f.tile = tHorn; f.across = 6; f.along = 7; Turn v = Turn::Yaw(0.25f * cosf(yaw), { 0, 0, 0 }, 1, 0.10f); Draw(p, v, g, f);
        Net band = Tube(Circle({ cx + d * 0.004f, -0.414f, 0.02f }, 0.068f, 0.060f, 24), [](float) { return 0.015f; }, { 255, 220, 130 }, { 255, 186, 80 }, 7, true);   // a golden band at the root
        f.gloss = 1; f.line = 0.005f; f.tile = tRope; f.across = 7; f.along = 4; f.part = 2; f.cut = 0.03f; Draw(p, v, band, f);
        p.Glow((cx + d * 0.05f) * p.dir, -0.76f, 0.06f, TintAt(t, 0, now), 0.45f);
    }
}

static float HaloLift(const Look& l) { static const float up[6] = { 0, 0.18f, 0.16f, 0.08f, 0.14f, 0.14f }; return up[l.hat]; }

static void HaloRing(const Pen& p, const Look& l, float k, float ceiling, double now) {   // ceiling: the lower edge of the nickname on the screen
    float ph = (float)fmod(now, 600.0), r = 0.235f * k, y = -0.66f - HaloLift(l);
    y = (std::max)(y, (ceiling - p.oy) / p.s + r * 0.30f + 0.045f) + 0.015f * sinf(ph * 1.9f);
    const LookTint& t = l.tint[kHalo];
    Pen h = p; h.px = 0.02f; h.py = y; h.turn = 0.05f * sinf(ph * 1.3f);
    h.GlowOval(0.02f, y, r * 1.75f, r * 1.05f, TintAt(t, 0.5f, now), 0.50f + 0.12f * sinf(ph * 2.6f));
    Net g = Tube(Circle({ 0, 0, 0 }, r, r, 36), [](float) { return 0.024f; }, kWhite, kWhite, 9, true);
    for (int j = 0; j < g.m; j++) for (int i = 0; i < g.n; i++) g.C(i, j) = Mix(TintAt(t, 0.5f + 0.5f * sinf(j * 2 * kPi / g.m + ph * 0.8f), now), kWhite, 0.12f);
    Finish f; f.gloss = 1; f.sharp = 9; f.glow = 0.5f; f.line = 0.006f; f.tile = tMetal; f.across = 3; f.along = 3;
    Turn view = Turn::Yaw(ph * 0.6f, { 0.02f * p.dir, y, 0 }, 1, 0.30f + 0.06f * sinf(ph * 1.3f));
    Draw(h, view, g, f);
    for (int i = 0; i < 8; i++) {   // small lights on the hoop
        float a = i * kPi / 4; P3 at{ cosf(a) * r, -0.018f, sinf(a) * r }, on = view(at);
        Net bead = Ball(at, 0.018f, 0.018f, 0.018f, kWhite, Mix(TintAt(t, i / 8.f, now), kWhite, 0.4f), 8, 6);
        Finish b; b.gloss = 1; b.glow = 0.7f; b.line = 0.003f; if (on.z > -r * 0.2f) Draw(h, view, bead, b);
    }
}

void WearFront(std::vector<PV>& out, const WearState& s, const Look& own, const Seen& p, const WorldView& w, double now) {
    const Look l = Worn(own, p);
    float ph = (float)fmod(now, 600.0), k = l.scale / 100.f, run = Sat(s.speed / 2.5f);
    Pen n = PenFor(out, s, l, p);
    if (l.back == 5 || l.back == 4) {   // a collar ties the cape or the ribbons to the body
        const LookTint& t = l.tint[kBack];
        std::vector<P3> c;
        for (int i = 0; i <= 14; i++) { float q = i / 14.f; c.push_back({ (-0.262f + q * 0.584f) * p.dir, -0.055f + 0.052f * sinf(q * kPi), 0.20f * sinf(q * kPi) }); }
        Net g = Tube(c, [](float u) { return 0.034f * (0.75f + 0.25f * sinf(u * kPi)); }, TintAt(t, 0, now), TintAt(t, 1, now), 9);
        Finish f; f.gloss = 0.35f; f.sharp = 8; f.line = 0.009f; f.tile = l.back == 4 ? tFur : tSatin; f.across = 3; f.along = 2; Draw(n, Turn::Yaw(0, { 0, 0, 0 }, 1, 0), g, f);
        if (l.back == 4) { Net pin = Ball({ 0.10f * p.dir, -0.004f, 0.24f }, 0.040f, 0.040f, 0.025f, Mix(TintAt(t, 0, now), kWhite, 0.6f), TintAt(t, 1, now), 10, 7); f.gloss = 1; f.tile = tMetal; f.across = 5; f.along = 6; Draw(n, Turn::Yaw(0, { 0, 0, 0 }, 1, 0), pin, f); }
    }
    if (l.flags & 4) {
        const LookTint& t = l.tint[kVisor];
        const float vx = 0.145f, vy = -0.205f, rx = 0.185f, ry = 0.105f;
        n.GlowOval(vx, vy, rx * 1.9f, ry * 2.4f, TintAt(t, 0.5f, now), 0.55f + 0.12f * sinf(ph * 2.2f));
        std::vector<V2> v; std::vector<unsigned> c;
        for (int i = 0; i < 32; i++) {   // rounded lens
            float a = i * 2 * kPi / 32, cs = cosf(a), sn = sinf(a);
            v.push_back({ vx + rx * (cs < 0 ? -1 : 1) * powf(fabsf(cs), 0.72f), vy + ry * (sn < 0 ? -1 : 1) * powf(fabsf(sn), 0.72f) });
            float q = 0.5f + 0.5f * sinf(ph * 1.6f + v.back().x * 9);
            c.push_back(n.C(TintAt(t, q, now), 0.62f));
        }
        n.Fan({ vx, vy }, n.C(Mix(TintAt(t, 0.5f + 0.5f * sinf(ph * 1.6f + vx * 9), now), kWhite, 0.2f), 0.55f), v.data(), c.data(), (int)v.size());
        float go = fmodf(ph * 0.45f, 1.6f);
        if (go < 1) n.GlowOval(vx - rx * 0.7f + go * rx * 1.4f, vy - ry * 0.1f, 0.06f, ry * 0.85f, kWhite, 0.75f * sinf(go * kPi));
        n.Oval(vx + rx * 0.38f, vy - ry * 0.42f, rx * 0.34f, ry * 0.20f, kWhite, 0.55f);
    }
    // the hat grows from the top of the head, not from the middle of the body
    Pen h = n; h.oy += p.h * -0.44f * (1 - k); h.s *= k;
    float sway = 0.018f * sinf(ph * 2.1f) - 0.05f * run, yaw = YawOf(s);
    const LookTint& ht = l.tint[kHat];
    switch (l.hat) {
    case 1: Santa(h, yaw, ht, sway, now); break;
    case 2: Crown3(h, Turn::Yaw(yaw, { 0.03f * cosf(yaw), -0.40f, 0 }), 0, 0.42f, TintAt(ht, 0, now), TintAt(ht, 1, now), true); break;
    case 3: Ears(h, yaw, false, ht, now); break;
    case 4: Ears(h, yaw, true, ht, now); break;
    case 5: Horns(h, yaw, ht, now); break;
    }
    if (l.flags & 1) HaloRing(h, l, 1, p.named ? p.ny + p.h * 0.13f : -1e6f, now);
    if (l.pet) {
        Pen q; q.out = &out; q.s = p.h; q.alpha = p.alpha; q.dir = 1;
        q.ox = w.ppu > 0 ? w.px(s.petX) : p.x + (s.petX - p.wx) / kBodyHeight * p.h;
        q.oy = w.ppu > 0 ? w.py(s.petY) : p.gy - (s.petY - p.gwy) / kBodyHeight * p.h;
        PetShape(q, l.pet, 0.02f * sinf(ph * 1.3f), 0.045f * sinf(ph * 2.0f), (l.pet >= 7 ? 0.185f : 0.145f) * k, l.tint[kPet], now);
    }
}

void WearTrail(std::vector<PV>& out, const WearState& s, const Look& l, const WorldView& w, float size, double now, float alpha) {
    for (const WearState::Mark& m : s.trail) {
        float q = (float)(now - m.born) / 1.5f;
        if (q < 0 || q >= 1 || w.ppu <= 0) continue;
        Pen p; p.out = &out; p.ox = w.px(m.x); p.oy = w.py(m.y); p.s = size; p.alpha = alpha * (1 - q) * Sat(q * 12);
        Rgb c = TintAt(l.tint[kTrail], fmodf(m.turn, 1.f), now);
        float r = 0.052f * m.size * (1 - 0.35f * q);
        p.Glow(0, 0, r * 2.6f, c, 0.55f);
        if (m.kind == 1) Flake(p, 0, 0, r * 1.25f, m.turn + q, Mix(c, kWhite, 0.55f), 1);
        else if (m.kind == 2) { p.Disc(0, -q * 0.10f, r * 0.42f, Mix(c, kWhite, 0.5f), 1); p.Disc(r * sinf(m.turn), -q * 0.17f - r * 0.6f, r * 0.24f, c, 1); p.Disc(-r * cosf(m.turn), -q * 0.13f, r * 0.2f, c, 1); }
        else p.FanV({ 0, 0 }, StarPath(0, 0, r * 1.15f, 0.48f, 5, m.turn + q * 1.5f), Mix(c, kWhite, 0.45f), c, 1);
    }
}

// ---- Salute ----
void DrawSalute(std::vector<PV>& out, float x, float y, float size, const Look& l, BYTE style, BYTE seed, float t) {
    if (t < 0 || t > 3.2f) return;
    Pen p; p.out = &out; p.ox = x; p.oy = y; p.s = size;
    LookTint any = l.tint[kAura];
    if (style == 1) {
        for (int i = 0; i < 90; i++) {
            int n = seed * 131 + i;
            float ang = -kPi / 2 + (Noise(n) - 0.5f) * 1.9f, v = 1.6f + 1.7f * Noise(n + 500), drag = (1 - expf(-2.2f * t)) / 2.2f;
            float cx = cosf(ang) * v * drag + 0.10f * sinf(t * 3 + i), cy = sinf(ang) * v * drag * 1.35f + 0.32f * t * t, a = Sat((3.2f - t) * 1.2f);
            float spin = t * (3 + 6 * Noise(n + 900)) + i, w = 0.040f, h = 0.022f * fabsf(cosf(spin));
            Rgb c = i % 3 ? HsvRgb(360.f * Noise(n + 77), 0.72f, 1) : TintAt(any, Noise(n + 5), 0);
            Pen q = p; q.px = cx; q.py = cy; q.turn = spin * 0.6f; q.alpha = a;
            unsigned k = q.C(c, 1);
            q.Fan({ cx, cy }, { { cx - w, cy - h }, { cx + w, cy - h }, { cx + w, cy + h }, { cx - w, cy + h } }, k, k);
        }
        return;
    }
    for (int b = 0; b < 5; b++) {
        int n = seed * 17 + b * 101;
        float start = b * 0.34f, up = 0.45f, bx = (Noise(n) - 0.5f) * 2.0f, by = -1.0f - 0.9f * Noise(n + 1), local = t - start;
        Rgb c0 = b & 1 ? HsvRgb(360.f * Noise(n + 2), 0.65f, 1) : TintAt(any, 0, 0), c1 = b & 1 ? HsvRgb(360.f * Noise(n + 3), 0.7f, 1) : TintAt(any, 1, 0);
        if (local < 0) continue;
        if (local < up) {
            float q = local / up, e = 1 - (1 - q) * (1 - q);
            p.Line({ { bx * e * 0.9f, by * e * 0.9f }, { bx * e, by * e } }, 0.004f, 0.022f, p.C(c0, 0), p.C(kWhite, 0.95f));
            p.Glow(bx * e, by * e, 0.09f, c0, 0.9f);
            continue;
        }
        float q = (local - up) / 1.35f;
        if (q >= 1) continue;
        float spread = 0.62f * (1 - expf(-3.6f * q)), fade = (1 - q) * (1 - q * 0.4f);
        if (q < 0.16f) p.Glow(bx, by, 0.55f, Mix(c0, kWhite, 0.6f), 1 - q / 0.16f);
        for (int i = 0; i < 26; i++) {
            float a = i * 2 * kPi / 26 + Noise(n + 9), v = spread * (i & 1 ? 1.f : 0.62f), dx = cosf(a), dy = sinf(a), g = 0.26f * q * q;
            Rgb c = Mix(c0, c1, i & 1 ? 1.f : 0.f);
            p.Line({ { bx + dx * v * 0.72f, by + dy * v * 0.72f + g * 0.8f }, { bx + dx * v, by + dy * v + g } }, 0.004f, 0.017f, p.C(c, 0), p.C(Mix(c, kWhite, 0.35f), fade));
            p.Glow(bx + dx * v, by + dy * v + g, 0.055f, c, 0.85f * fade * (0.6f + 0.4f * sinf(q * 40 + i)));
        }
    }
}

// ---- Stand-in for the preview and the tests ----
void DrawCrewmate(std::vector<PV>& out, float x, float y, float h, float dir, Rgb body, double now, float walk) {
    Pen p; p.out = &out; p.ox = x; p.oy = y; p.s = h; p.dir = dir;
    Rgb dark = Mix(body, { 20, 16, 40 }, 0.30f);
    float step = walk * sinf((float)fmod(now, 600.0) * 9) * 0.05f;
    p.GlowOval(0.02f, 0.50f, 0.42f, 0.09f, kBlack, 0.55f);
    Turn v = Turn::Yaw(0, { 0, 0, 0 }, 1, 0.08f);
    Finish f; f.gloss = 0.35f; f.sharp = 14; f.line = 0.026f;
    auto pill = [&](float cx, float top, float low, float rx, float rz, float cz, Rgb a, Rgb b) {
        const int n = 20, m = 13; Net g(n, m, true);
        for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
            float q = j / (float)(m - 1), u = 2 * kPi * i / n, cap = rx * 0.95f, len = low - top, yy, r;
            if (q < 0.4f) { float t = q / 0.4f * kPi / 2; yy = top + cap * (1 - cosf(t)); r = sinf(t); }
            else if (q > 0.75f) { float t = (q - 0.75f) / 0.25f * kPi / 2; yy = low - cap * 0.35f * (1 - sinf(t)); r = 0.72f + 0.28f * cosf(t); if (j == m - 1) r = 0.001f; }
            else { yy = top + cap + (len - cap * 1.35f) * (q - 0.4f) / 0.35f; r = 1; }
            g.P(i, j) = { (cx + cosf(u) * r * rx) * dir, yy, cz + sinf(u) * r * rz };
        }
        g.Paint(a, b); return g;
    };
    Net pack = pill(-0.30f, -0.24f, 0.26f, 0.115f, 0.15f, -0.05f, body, dark); Draw(p, v, pack, f);
    Net l1 = pill(-0.12f, 0.02f, 0.49f + step, 0.128f, 0.14f, -0.02f, dark, dark), l2 = pill(0.175f, 0.02f, 0.49f - step, 0.128f, 0.14f, 0.02f, dark, dark);
    Draw(p, v, l1, f); Draw(p, v, l2, f);
    Net trunk = pill(0.03f, -0.475f, 0.36f, 0.282f, 0.26f, 0.02f, body, dark); Draw(p, v, trunk, f);
    Finish glass; glass.gloss = 1; glass.sharp = 16; glass.line = 0.022f;
    Net visor = Ball({ 0.145f * dir, -0.205f, 0.26f }, 0.185f, 0.105f, 0.10f, { 176, 224, 238 }, { 86, 134, 156 }, 24, 10);
    for (P3& q : visor.p) { float r = (q.x - 0.145f * dir) / 0.185f; q.y = -0.205f + (q.y + 0.205f) * (1 + 0.22f * r * r); }
    Draw(p, Turn::Yaw(0, { 0, 0, 0 }, 1, 0), visor, glass);
    p.Oval(0.20f, -0.245f, 0.070f, 0.022f, kWhite, 0.80f);
}
