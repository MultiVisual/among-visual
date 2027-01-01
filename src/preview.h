// Draws the triangles of paint.h into the menu surface, so the wardrobe can be tried on without the game.
#pragma once
#include "canvas.h"
#include "cosmetics.h"

namespace cv {
static void Triangles(const std::vector<PV>& v, float x, float y, float w, float h, const TileSet& m = Materials()) {   // clip rectangle in menu units
    int cx0 = (std::max)(0, (int)((x + OX) * K)), cy0 = (std::max)(0, (int)((y + OY) * K));
    int cx1 = (std::min)(W, (int)((x + w + OX) * K)), cy1 = (std::min)(H, (int)((y + h + OY) * K));
    for (size_t t = 0; t + 2 < v.size(); t += 3) {
        const PV *a = &v[t], *b = &v[t + 1], *c = &v[t + 2];
        float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
        if (fabsf(area) < 1e-6f || !((a->c | b->c | c->c) >> 24)) continue;
        if (area < 0) { std::swap(b, c); area = -area; }
        int x0 = (std::max)(cx0, (int)floorf((std::min)({ a->x, b->x, c->x }))), x1 = (std::min)(cx1, (int)ceilf((std::max)({ a->x, b->x, c->x })) + 1);
        int y0 = (std::max)(cy0, (int)floorf((std::min)({ a->y, b->y, c->y }))), y1 = (std::min)(cy1, (int)ceilf((std::max)({ a->y, b->y, c->y })) + 1);
        // Shared edges belong to one triangle only (top-left rule), otherwise seams show through.
        auto first = [](const PV* p, const PV* q) { float dx = q->x - p->x, dy = q->y - p->y; return dy < 0 || (dy == 0 && dx > 0); };
        bool ta = first(b, c), tb = first(c, a), tc = first(a, b);
        float inv = 1 / area, dudx = 0, dudy = 0, texu = 0, texv = 0;
        if (a->mode > 1.5f) {
            float ax = (b->y - c->y) * inv, bx = (c->y - a->y) * inv, qx = (a->y - b->y) * inv, ay = (c->x - b->x) * inv, by = (a->x - c->x) * inv, qy = (b->x - a->x) * inv;
            float ux = a->u * ax + b->u * bx + c->u * qx, uy = a->u * ay + b->u * by + c->u * qy, vx = a->v * ax + b->v * bx + c->v * qx, vy = a->v * ay + b->v * by + c->v * qy;
            dudx = sqrtf(ux * ux + vx * vx); dudy = sqrtf(uy * uy + vy * vy);
            texu = sqrtf(ux * ux + uy * uy); texv = sqrtf(vx * vx + vy * vy);
        }
        for (int py = y0; py < y1; py++) for (int px_ = x0; px_ < x1; px_++) {
            float fx = px_ + 0.5f, fy = py + 0.5f;
            float wa = (c->x - b->x) * (fy - b->y) - (c->y - b->y) * (fx - b->x);
            float wb = (a->x - c->x) * (fy - c->y) - (a->y - c->y) * (fx - c->x);
            float wc = (b->x - a->x) * (fy - a->y) - (b->y - a->y) * (fx - a->x);
            if (wa < 0 || wb < 0 || wc < 0 || (wa == 0 && !ta) || (wb == 0 && !tb) || (wc == 0 && !tc)) continue;
            wa *= inv; wb *= inv; wc *= inv;
            auto mix = [&](int s) { return (a->c >> s & 255) * wa + (b->c >> s & 255) * wb + (c->c >> s & 255) * wc; };
            float al = mix(24), tr = 1, tg = 1, tb = 1;
            if (a->mode > 3.5f) {
                int high = m.high ? m.high : m.size; float px1 = (std::max)(texu * m.size, texv * high); int lv = 0;
                while (px1 > 1.4f && lv < 4) { px1 /= 2; lv++; }
                int n = m.size >> lv, nh = high >> lv; float tu = (a->u * wa + b->u * wb + c->u * wc) * n - 0.5f, tv = (a->v * wa + b->v * wb + c->v * wc) * nh - 0.5f;
                int ix = (int)floorf(tu), iy = (int)floorf(tv); float qx = tu - ix, qy = tv - iy;
                auto at = [&](int xx, int yy) { return m.level[lv][(size_t)(std::max)(0, (std::min)(nh - 1, yy)) * n + (std::max)(0, (std::min)(n - 1, xx))]; };
                unsigned t0 = at(ix, iy), t1 = at(ix + 1, iy), t2 = at(ix, iy + 1), t3 = at(ix + 1, iy + 1);
                auto ch = [&](int s) { return (((t0 >> s & 255) * (1 - qx) + (t1 >> s & 255) * qx) * (1 - qy) + ((t2 >> s & 255) * (1 - qx) + (t3 >> s & 255) * qx) * qy) / 255.f; };
                tr = ch(0); tg = ch(8); tb = ch(16); al *= ch(24);
            } else if (a->mode > 1.5f) {
                float u = a->u * wa + b->u * wb + c->u * wc, q = a->v * wa + b->v * wb + c->v * wc, r = sqrtf(u * u + q * q);
                if (r >= 1) continue;
                if (a->mode > 2.5f) al *= (1 - r) * (1 - r);
                else al *= (std::min)(1.f, (1 - r) / (std::max)(1e-4f, (dudx + dudy) * 0.6f));
            }
            if (a->mx < 900) {
                float d = BodyDistance(a->mx * wa + b->mx * wb + c->mx * wc, a->my * wa + b->my * wb + c->my * wc);
                float s = (std::max)(0.f, (std::min)(1.f, (d + 0.012f) / 0.024f));
                al *= s * s * (3 - 2 * s);
            }
            if (al < 0.5f) continue;
            Dot(px + (size_t)py * W + px_, A({ mix(0) * tr, mix(8) * tg, mix(16) * tb }, al).c, Alpha);
        }
    }
}
}
