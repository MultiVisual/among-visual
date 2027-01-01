// Liquid Glass settings menu: software-rendered into a WS_EX_LAYERED popup window
// so it stays sharp and smooth on any graphics API (DX11/DX12/Vulkan/OpenGL).
#include "look.h"
#include "brand.h"
#include "widgets.h"
#include "preview.h"
#include "skin.h"
#include "assets.h"
#include <windowsx.h>
#include <dwmapi.h>
#include <stdarg.h>

using namespace cv;

static const float WIN_W = 860, WIN_H = 640, SIDE = 234, HEAD = 100, MARGIN = 64, BELOW = 86;
static HWND g_wnd, g_owner;
static HINSTANCE g_inst;
static bool g_base, g_broken, g_lively, g_wipe;
static int g_waitKey;             // which hotkey is being rebound, 0 = none
static ULONGLONG g_keyAt;
static float g_fade, g_appear = 1.f;
static int g_x, g_y, g_tab;
static POINT g_grab;
static std::wstring g_sure, g_over;
static int g_from;
static Gdiplus::Bitmap* g_logo;
static HCURSOR g_cursor;
static std::vector<UINT> g_back, g_still;
static ui::State U;
static VisualSettings V;
static StyleSettings Y;
static RuntimeStatus G;

// ---- Tabs ----
static int g_sub[3];              // pages inside a tab
static int g_part[2];             // whose colour is being edited on the pages with several parts
static WearState g_wear;
enum { kKeyMenu = 1, kKeyPhoto, kKeyFire, kKeyShot };
static int VisualSettings::* const kBinds[] = { nullptr, &VisualSettings::menuKey, &VisualSettings::photoKey, &VisualSettings::fireKey, &VisualSettings::shotKey };

static void Grid(const char* id, const std::vector<const wchar_t*>& names, int& v, float x, float y, float w, int cols, float h = 36.f) {
    float one = (w - 8.f * (cols - 1)) / cols;
    for (int i = 0; i < (int)names.size(); i++) {
        std::string key = id + std::to_string(i);
        float cx = x + (i % cols) * (one + 8.f), cy = y + (i / cols) * (h + 8.f);
        if (ui::Click(U, key, cx, cy, one, h)) v = i;
        float on = ui::Anim(U, "grid " + key, v == i ? 1.f : 0.f), hot = ui::Hot(U, key, ui::Over(U, cx, cy, one, h));
        Round(cx, cy, one, h, h / 2.f, A(kWhite, 26.f + 22.f * hot));
        Rim(cx, cy, one, h, h / 2.f, 0.4f);
        ui::Candy(U, cx, cy, one, h, h / 2.f, on);
        TextCenter(15, cx + one / 2.f, cy + h / 2.f, Solid(Mix(kText, ui::InkOnAccent(U), on)), names[i]);
    }
}
static void Flag(const char* id, wchar_t icon, const wchar_t* label, int& v, float x, float y, float w, float h = 56.f) {   // half-width row without a hint
    std::string key = id;
    float hot = ui::Hot(U, key, ui::Over(U, x, y, w, h)), cy = y + h / 2.f;
    if (ui::Click(U, key, x, y, w, h)) v ^= 1;
    ui::Card(x, y, w, h, h / 2.f);
    ui::Badge(U, key, icon, x + 8.f + 21.f, cy, v != 0);
    TextMid(Bold + 15, x + 60.f, cy, Solid(Mix(kText, ui::Acc(U, 0.f), hot * 0.6f)), label);
    ui::Switch(U, key, x + w - 14.f - 58.f, cy - 14.f, v != 0, hot);
}
static void Bind(int which, const char* id, float x, float y, float w, float h = 34.f) {
    bool wait = g_waitKey == which;
    std::wstring name = wait ? L"нажми…" : ui::KeyName(V.*kBinds[which]);
    if (ui::Press(U, id, 0, name.c_str(), x, y, w, h, wait)) g_waitKey = wait ? 0 : which;
}

static void Preview(float x, float y, float w, float h, bool walk) {
    static std::vector<PV> tri;
    tri.clear();
    WorldView view; Seen p;
    p.id = 1; p.self = true; p.dir = 1;
    p.wx = walk ? (float)fmod(U.now, 600.0) * 1.5f : 0.f; p.wy = 0; p.gwy = 0;
    p.h = 90.f * K; p.x = (x + w * 0.52f + OX) * K; p.y = p.gy = (y + h * 0.64f + OY) * K;
    view.camX = p.wx; view.ppu = p.h / kBodyHeight; view.sx = p.x; view.sy = p.y;
    Look l = LookFrom(V, Y.palette);
    int skin = V.skin && SkinSheet(V.skin)->size ? V.skin : 0;
    WearStep(g_wear, l, p, U.now, U.dt);
    const Seen body = p; if (skin) SkinFit(p, view.ppu);
    const Seen fit = p;
    WearTrail(tri, g_wear, l, view, p.h, U.now, 1);
    WearBack(tri, g_wear, l, p, U.now);
    // The wings are cut by the silhouette in the game too, so here the stand-in simply goes on top of them.
    if (skin) {
        Triangles(tri, x, y, w, h); tri.clear();
        static SkinState acting; p.dir = 1; p.y = body.y; p.gy = body.gy; p.h = body.h;
        SkinShape(tri, SkinStep(acting, p, walk ? 2.5f : 0.f, U.now, U.dt), body, l.scale / 100.f);
        Triangles(tri, x, y, w, h, *SkinSheet(skin)); tri.clear();
        p = fit;
    } else DrawCrewmate(tri, p.x, p.y, p.h, 1, { 214, 52, 66 }, U.now, walk ? 1.f : 0.f);
    WearFront(tri, g_wear, l, p, view, U.now);
    Triangles(tri, x, y, w, h);
    g_lively = true;
}

static void Colours(Part part, const wchar_t* title, float x, float y, float w) {
    Tint& t = V.tint[part];
    std::string id = "tint" + std::to_string((int)part);
    float cell = (w - 28.f) / 17.f, cy = y + 60.f;
    TextMid(Bold + 17, x + ui::PAD, y + 25.f, Solid(kText), title);
    for (int i = 0; i < 17; i++) {
        int src = i == 0 ? kTintMenu : i == 16 ? kTintOwn : i - 1;
        float cx = x + 14.f + cell * (i + 0.5f);
        std::string key = id + " " + std::to_string(i);
        if (ui::Click(U, key, cx - cell / 2.f, cy - 17.f, cell, 34.f)) t.src = src;
        bool on = t.src == src;
        float hot = ui::Hot(U, key, ui::Over(U, cx - cell / 2.f, cy - 17.f, cell, 34.f));
        if (src < 15) { ui::Swatch(src, cx, cy, 10.f, on, hot); continue; }
        float r = 10.f + 1.5f * hot;
        if (on) Border(cx - r - 4.f, cy - r - 4.f, (r + 4.f) * 2.f, (r + 4.f) * 2.f, r + 4.f, Solid(kWhite), 2.f);
        Disc(cx, cy, r, A(kWhite, 40.f + 40.f * hot));
        Rim(cx - r, cy - r, r * 2.f, r * 2.f, r, 0.8f);
        IconAt(14, cx, cy, Solid(kWhite), src == kTintMenu ? ico::Palette : ico::Pen);
    }
    if (t.src != kTintOwn) {
        TextMid(15, x + ui::PAD, y + 104.f, Solid(kText), t.src == kTintMenu ? std::wstring(L"Как у меню: ") + kPalettes[Y.palette].name : std::wstring(L"Палитра: ") + kPalettes[t.src].name);
        TextMid(14, x + ui::PAD, y + 128.f, Solid(kMuted), L"Карандаш справа открывает свой градиент из двух цветов.");
        return;
    }
    float sw = (w - ui::PAD * 2.f - 34.f - 2 * 18.f) / 3.f;
    int* f[6] = { &t.h1, &t.s1, &t.v1, &t.h2, &t.s2, &t.v2 };
    static const wchar_t* names[3] = { L"Тон", L"Насыщенность", L"Яркость" };
    for (int i = 0; i < 6; i++) {
        float sx = x + ui::PAD + 34.f + (i % 3) * (sw + 18.f), sy = y + 77.f + (i / 3) * 44.f;
        ui::Slide(U, (id + "hsv" + std::to_string(i)).c_str(), names[i % 3], 0, i % 3 ? 100 : 359, 1, *f[i], ui::Num(i % 3 ? L"%d%%" : L"%d°", *f[i]), sx, sy, sw);
        if (i % 3 == 0) {
            Disc(x + ui::PAD + 9.f, sy + 23.f, 10.f, Solid(HsvRgb((float)*f[i], *f[i + 1] / 100.f, *f[i + 2] / 100.f)));
            Rim(x + ui::PAD - 1.f, sy + 13.f, 20.f, 20.f, 10.f, 0.9f);
        }
    }
}

static void Skins(float x, float y, float w, float h) {   // cards with the characters themselves
    static const wchar_t* names[kSkinCount] = { L"Без скина", L"Pudge", L"SF", L"Террор", L"Марси", L"Агнес", L"Леди Наган", L"Бруда" };
    static std::vector<PV> tri;
    const float one = (w - 24.f) / 4.f, top = y; h = (h - 8.f) / 2.f;
    for (int i = 0; i < kSkinCount; i++) {
        y = top + (i / 4) * (h + 8.f);
        std::string key = "skin" + std::to_string(i);
        float cx = x + (i % 4) * (one + 8.f);
        if (ui::Click(U, key, cx, y, one, h)) V.skin = i;
        float on = ui::Anim(U, "grid " + key, V.skin == i ? 1.f : 0.f), hot = ui::Hot(U, key, ui::Over(U, cx, y, one, h));
        Round(cx, y, one, h, 22.f, A(kWhite, 26.f + 22.f * hot));
        Rim(cx, y, one, h, 22.f, 0.4f);
        ui::Candy(U, cx, y, one, h, 22.f, on);
        tri.clear();
        Seen p; p.dir = 1; p.h = (i ? 42.f : 56.f) * K; p.x = (cx + one / 2.f + OX) * K; p.y = p.gy = (y + (i ? 53.f : 48.f) + OY) * K;
        if (!i) { DrawCrewmate(tri, p.x, p.y, p.h, 1, { 214, 52, 66 }, 0, 0); Triangles(tri, cx, y, one, h); }
        else if (SkinCards().size) { SkinCard(tri, i, p); Triangles(tri, cx, y, one, h, SkinCards()); }
        TextCenter(13, cx + one / 2.f, y + h - 16.f, Solid(Mix(kText, ui::InkOnAccent(U), on)), names[i]);
    }
}

static void TabLook(float x, float y, float w) {
    ui::Pick(U, "look page", { L"Голова", L"Спина", L"Следы", L"Аура", L"Питомец", L"Скины" }, g_sub[0], x, y, w, 34.f);
    y += 44.f;
    float pw = 214.f, h = 292.f, rx = x + pw + 10.f, rw = w - pw - 10.f, in = rx + ui::PAD, iw = rw - ui::PAD * 2.f;
    ui::Card(x, y, pw, h);
    Preview(x + 6.f, y + 6.f, pw - 12.f, 188.f, g_sub[0] == 2);
    ui::Slide(U, "scale", L"Размер", 70, 130, 5, V.scale, ui::Num(L"%d%%", V.scale), x + ui::PAD, y + 186.f, pw - ui::PAD * 2.f);
    ui::Slide(U, "raise", L"Высота в игре", 0, 40, 1, V.raise, V.raise == 20 ? std::wstring(L"0") : ui::Num(L"%+d", V.raise - 20), x + ui::PAD, y + 234.f, pw - ui::PAD * 2.f);
    ui::Card(rx, y, rw, h);
    Part part = kHat; const wchar_t* title = L"Цвет";
    float cy = y + h + 10.f;
    ui::Card(x, cy, w, 174.f);
    auto choose = [&](std::initializer_list<const wchar_t*> names, int& v, float width) { ui::Pick(U, "part", names, v, x + w - ui::PAD - width, cy + 11.f, width, 28.f); };
    switch (g_sub[0]) {
    case 0:
        TextMid(Bold + 17, in, y + 27.f, Solid(kText), L"Головной убор");
        Grid("hat", { L"Нет", L"Колпак", L"Корона", L"Кот", L"Лиса", L"Рожки" }, V.hat, in, y + 48.f, iw, 3);
        Flag("halo", ico::Magic, L"Нимб над головой", V.halo, in - 6.f, y + 148.f, iw + 12.f);
        Wrap(14, in, y + 232.f, iw, 20.f, Solid(kMuted), V.skin ? L"Со скином не видно. Снимешь скин, и всё вернётся, как было." : L"Нимб можно носить вместе с любым головным убором.");
        part = g_part[0] ? kHalo : kHat; title = g_part[0] ? L"Цвет нимба" : L"Цвет головного убора";
        choose({ L"Убор", L"Нимб" }, g_part[0], 180.f);
        break;
    case 1:
        TextMid(Bold + 17, in, y + 27.f, Solid(kText), L"За спиной");
        Grid("back", { L"Нет", L"Ангел", L"Демон", L"Кибер", L"Плащ", L"Ленты" }, V.back, in, y + 48.f, iw, 3);
        Wrap(14, in, y + 158.f, iw, 20.f, Solid(kMuted), V.skin ? L"Со скином не видно. Снимешь скин, и всё вернётся, как было." : L"Крылья машут быстрее на бегу, плащ и ленты развеваются.");
        part = kBack; title = L"Цвет за спиной";
        break;
    case 2:
        TextMid(Bold + 17, in, y + 27.f, Solid(kText), L"Следы на бегу");
        Grid("trail", { L"Нет", L"Снежинки", L"Искры", L"Звёзды" }, V.trail, in, y + 48.f, iw, 2);
        Wrap(14, in, y + 158.f, iw, 20.f, Solid(kMuted), L"Отпечатки остаются за персонажем и тают за полторы секунды.");
        part = kTrail; title = L"Цвет следов";
        break;
    case 3:
        TextMid(Bold + 17, in, y + 27.f, Solid(kText), L"Свечение");
        Flag("aura", ico::Sun, L"Мягкая аура", V.aura, in - 6.f, y + 48.f, iw + 12.f);
        Flag("visor", ico::Eye, V.skin ? L"Визор (скрыт скином)" : L"Перелив визора", V.visor, in - 6.f, y + 114.f, iw + 12.f);
        Flag("ring", ico::Target, L"Кольцо под ногами", V.ring, in - 6.f, y + 180.f, iw + 12.f);
        part = g_part[1] == 1 ? kVisor : g_part[1] == 2 ? kRing : kAura;
        title = g_part[1] == 1 ? L"Цвет визора" : g_part[1] == 2 ? L"Цвет кольца" : L"Цвет ауры и салюта";
        choose({ L"Аура", L"Визор", L"Кольцо" }, g_part[1], 264.f);
        break;
    case 5:
        TextMid(Bold + 17, in, y + 27.f, Solid(kText), L"Скин персонажа");
        Skins(in, y + 48.f, iw, h - 48.f - 14.f);
        TextMid(Bold + 17, x + ui::PAD, cy + 28.f, Solid(kText), V.skin ? L"Анимации скина" : L"Скин выключен");
        Wrap(14, x + ui::PAD, cy + 50.f, w - ui::PAD * 2.f, 20.f, Solid(kMuted), V.skin ? L"Бежит, бьёт, лезет в люк и по лестнице, летает призраком, играет твою роль в катсценах. Скин видишь только ты. Шапка, нимб, крылья и визор ждут под ним и вернутся без него." : L"Выбери героя, и он заменит твоего персонажа на экране и в катсценах. Вернуть обычного можно в любой момент.");
        return;
    default:
        TextMid(Bold + 17, in, y + 27.f, Solid(kText), L"Мини-питомец");
        Grid("pet", { L"Нет", L"Светлячок", L"Снежинка", L"Корона", L"Звезда", L"Сердце", L"Огонёк", L"Повар", L"Паучок", L"Тень" }, V.pet, in, y + 48.f, iw, 3);
        Wrap(14, in, y + 234.f, iw, 20.f, Solid(kMuted), L"Летит рядом и немного отстаёт. Это только картинка, игровой питомец остаётся на месте.");
        part = kPet; title = L"Цвет питомца";
    }
    Colours(part, title, x, cy, w);
}

static void TabAir(float x, float y, float w) {
    ui::Pick(U, "air page", { L"Картинка", L"Погода", L"Салют и зум" }, g_sub[1], x, y, w, 34.f);
    y += 44.f;
    float left = x + ui::PAD, in = w - ui::PAD * 2.f, half = (in - 24.f) / 2.f, right = left + half + 24.f;
    if (g_sub[1] == 0) {
        ui::Card(x, y, w, 196.f);
        TextMid(Bold + 17, left, y + 26.f, Solid(kText), L"Вайб");
        std::vector<const wchar_t*> names; for (const Vibe& v : kVibes) names.push_back(v.name);
        Grid("vibe", names, V.vibe, left, y + 46.f, in, 3);
        ui::Slide(U, "vibe power", L"Сила вайба", 0, 100, 5, V.vibePower, ui::Num(L"%d%%", V.vibePower), left, y + 138.f, in, !V.vibe);
        y += 206.f;
        ui::Card(x, y, w, 176.f);
        ui::Slide(U, "bright", L"Яркость", 85, 115, 1, V.bright, ui::Num(L"%d%%", V.bright), left, y + 14.f, half);
        ui::Slide(U, "contrast", L"Контраст", 80, 130, 1, V.contrast, ui::Num(L"%d%%", V.contrast), right, y + 14.f, half);
        ui::Slide(U, "sat", L"Насыщенность", 40, 160, 5, V.saturation, ui::Num(L"%d%%", V.saturation), left, y + 66.f, half);
        ui::Slide(U, "bloom", L"Свечение", 0, 100, 5, V.bloom, V.bloom ? ui::Num(L"%d%%", V.bloom) : L"нет", right, y + 66.f, half);
        ui::Slide(U, "vig", L"Виньетка", 0, 100, 5, V.vignette, V.vignette ? ui::Num(L"%d%%", V.vignette) : L"нет", left, y + 118.f, half);
        if (ui::Press(U, "air reset", ico::Undo, L"Как в игре", right, y + 124.f, half, 36.f, false)) {
            VisualSettings d; V.vibe = d.vibe; V.vibePower = d.vibePower; V.bright = d.bright; V.contrast = d.contrast; V.saturation = d.saturation; V.bloom = d.bloom; V.vignette = d.vignette;
        }
        ui::Row(U, "snow", ico::Snow, L"Зимний декор", L"Гирлянда и снежные шапки на меню и HUD", Y.snow, x, y + 186.f, w);
    } else if (g_sub[1] == 1) {
        static const wchar_t* names[] = { L"Ясно", L"Снег", L"Звёзды", L"Лепестки", L"Искры" };
        static const wchar_t* hints[] = { L"без частиц", L"мягкие хлопья", L"мерцают", L"сакура", L"неон снизу" };
        static const wchar_t icons[] = { ico::Sun, ico::Snow, ico::Star, ico::Leaf, ico::Bolt };
        float tw = (w - 40.f) / 5.f;
        for (int i = 0; i < 5; i++) ui::Tile(U, "weather", i, V.weather, icons[i], names[i], hints[i], x + i * (tw + 10.f), y, tw, 118.f);
        y += 128.f;
        ui::Card(x, y, w, 128.f);
        ui::Slide(U, "wd", L"Густота", 0, 100, 5, V.weatherDensity, ui::Num(L"%d%%", V.weatherDensity), left, y + 14.f, in, !V.weather);
        ui::Slide(U, "ws", L"Скорость", 0, 100, 5, V.weatherSpeed, ui::Num(L"%d%%", V.weatherSpeed), left, y + 68.f, in, !V.weather);
        y += 138.f;
        ui::Card(x, y, w, 172.f);
        Flag("map snow", ico::Snow, L"Снег на карте", V.mapSnow, x + 14.f, y + 14.f, (w - 38.f) / 2.f);
        Flag("prints", ico::Shoe, L"Следы на снегу", V.prints, x + 24.f + (w - 38.f) / 2.f, y + 14.f, (w - 38.f) / 2.f);
        ui::Slide(U, "snow deep", L"Толщина снега", 20, 100, 5, V.mapSnowDeep, ui::Num(L"%d%%", V.mapSnowDeep), left, y + 78.f, half, !V.mapSnow);
        ui::Slide(U, "print life", L"Следы видны", 5, 60, 5, V.printLife, ui::Num(L"%d с", V.printLife), right, y + 78.f, half, !V.mapSnow || !V.prints);
        TextMid(14, left, y + 148.f, Solid(kMuted), L"В матче надолго остаются только твои следы, чужие тают за 1,5 с.");
    } else {
        ui::Card(x, y, w, 226.f);
        TextMid(Bold + 17, left, y + 28.f, Solid(kText), L"Салют");
        ui::Pick(U, "fire style", { L"Фейерверк", L"Конфетти" }, V.fireStyle, x + w - ui::PAD - 240.f, y + 13.f, 240.f, 30.f);
        Flag("fire win", ico::Star, L"За победу", V.fireWin, x + 14.f, y + 58.f, (w - 38.f) / 2.f);
        Flag("fire meet", ico::Bolt, L"На собрании", V.fireMeeting, x + 24.f + (w - 38.f) / 2.f, y + 58.f, (w - 38.f) / 2.f);
        if (ui::Press(U, "fire now", ico::Magic, L"Запустить сейчас", left, y + 128.f, in - 170.f, 40.f, true)) RequestFire();
        Bind(kKeyFire, "fire key", x + w - ui::PAD - 156.f, y + 128.f, 156.f, 40.f);
        TextMid(14, left, y + 198.f, Solid(kMuted), L"Не чаще раза в 2 секунды. Друзья с модом увидят его над тобой.");
        y += 236.f;
        ui::Card(x, y, w, 188.f);
        ui::Badge(U, "zoom", ico::Camera, left + 21.f, y + 40.f, V.zoomOn != 0);
        ui::Titles(left + 58.f, y + 40.f, Solid(kText), L"Зум камеры", L"Только в лобби / Freeplay");
        if (ui::Click(U, "zoom", x, y, w, 74.f)) V.zoomOn ^= 1;
        ui::Switch(U, "zoom", x + w - ui::PAD - 58.f, y + 26.f, V.zoomOn != 0, ui::Hot(U, "zoom", ui::Over(U, x, y, w, 74.f)));
        ui::Slide(U, "zoom v", L"Приближение", 60, 200, 5, V.zoom, ui::Num(L"%d%%", V.zoom), left, y + 78.f, in - 150.f, !V.zoomOn);
        if (ui::Press(U, "zoom reset", ico::Undo, L"100%", x + w - ui::PAD - 126.f, y + 88.f, 126.f, 34.f, false)) V.zoom = 100;
        TextMid(14, left, y + 158.f, Solid(kMuted), L"Меняется и колёсиком. На старте матча камера сама вернётся к обычной.");
    }
}

static void TabScreen(float x, float y, float w) {
    ui::Pick(U, "screen page", { L"Панель", L"Фоторежим", L"Прицел" }, g_sub[2], x, y, w, 34.f);
    y += 44.f;
    float left = x + ui::PAD, in = w - ui::PAD * 2.f, half = (w - 10.f) / 2.f;
    if (g_sub[2] == 0) {
        Flag("wm", ico::Panels, L"Водяной знак", V.watermark, x, y, half);
        Flag("fps", ico::Speed, L"Счётчик FPS", V.fps, x + half + 10.f, y, half);
        Flag("clock", ico::Clock, L"Часы", V.clock, x, y + 66.f, half);
        Flag("timer", ico::Play, L"Таймер лобби", V.timer, x + half + 10.f, y + 66.f, half);
        Flag("netpill", ico::Friends, L"Статус обмена", V.netPill, x, y + 132.f, half);
        y += 198.f;
        ui::Card(x, y, w, 158.f);
        TextMid(Bold + 17, left, y + 27.f, Solid(kText), L"Где стоит панель");
        ui::Pick(U, "corner", { L"Слева сверху", L"Сверху", L"Слева снизу", L"Справа снизу" }, V.hudCorner, left, y + 48.f, in, 34.f);
        ui::Slide(U, "hopa", L"Плотность панели", 20, 100, 5, V.hudOpacity, ui::Num(L"%d%%", V.hudOpacity), left, y + 96.f, in);
        y += 168.f;
        ui::Card(x, y, w, 86.f);
        ui::Titles(left, y + 43.f, Solid(kText), L"Таймер считает лобби или матч", L"Он показывает только время и ничего не сообщает о ходе игры.");
    } else if (g_sub[2] == 1) {
        ui::Card(x, y, w, 150.f);
        TextMid(Bold + 17, left, y + 28.f, Solid(kText), L"Чистый кадр");
        TextMid(14, left, y + 52.f, Solid(kMuted), L"Прячет это меню, панель мода и интерфейс игры.");
        if (ui::Press(U, "photo now", ico::Camera, L"Включить фоторежим", left, y + 88.f, in - 170.f, 40.f, true)) RequestPhoto();
        Bind(kKeyPhoto, "photo key", x + w - ui::PAD - 156.f, y + 88.f, 156.f, 40.f);
        y += 160.f;
        ui::Row(U, "bars", ico::Film, L"Полосы 21:9", L"Кинематографичные поля сверху и снизу", V.photoBars, x, y, w);
        ui::Row(U, "game hud", ico::Eye, L"Прятать интерфейс игры", L"На собрании он вернётся сам, чтобы можно было голосовать", V.photoGameHud, x, y + 84.f, w);
        y += 168.f;
        ui::Card(x, y, w, 108.f);
        TextMid(14, left, y + 26.f, Solid(kMuted), L"Кадр без панели и тегов попадает в буфер обмена.");
        if (ui::Press(U, "shot now", ico::Image, L"Скопировать кадр", left, y + 50.f, in - 170.f, 40.f, false)) RequestShot();
        Bind(kKeyShot, "shot key", x + w - ui::PAD - 156.f, y + 50.f, 156.f, 40.f);
    } else {
        static const wchar_t* names[] = { L"Нет", L"Точка", L"Крестик", L"Кольцо" };
        static const wchar_t* hints[] = { L"как в игре", L"самая тихая", L"четыре штриха", L"с точкой внутри" };
        static const wchar_t icons[] = { ico::Close, ico::Sun, ico::Target, ico::Compass };
        float tw = (w - 30.f) / 4.f;
        for (int i = 0; i < 4; i++) ui::Tile(U, "cross", i, V.crosshair, icons[i], names[i], hints[i], x + i * (tw + 10.f), y, tw, 118.f);
        y += 128.f;
        ui::Card(x, y, w, 76.f);
        ui::Slide(U, "csize", L"Размер", 4, 28, 1, V.crosshairSize, ui::Num(L"%d px", V.crosshairSize), left, y + 14.f, in, !V.crosshair);
        y += 86.f;
        ui::Card(x, y, w, 86.f);
        ui::Titles(left, y + 43.f, Solid(kText), L"Украшение в центре экрана", L"Ни на кого не наводится и ничего не подсказывает.");
    }
}

static void TagDone() {
    if (U.field != L"tag") return;
    std::wstring t = TagClean(U.text.c_str(), U.text.size());
    memset(V.tag, 0, sizeof V.tag); memcpy(V.tag, t.data(), t.size() * sizeof(wchar_t));
    U.field.clear();
}
static void TabFriends(float x, float y, float w) {
    float left = x + ui::PAD, in = w - ui::PAD * 2.f, half = (w - 10.f) / 2.f;
    ui::Card(x, y, w, 124.f);
    if (ui::Click(U, "net", x, y, w, 72.f)) V.net ^= 1;
    ui::Badge(U, "net", ico::Friends, left + 21.f, y + 38.f, V.net != 0);
    ui::Titles(left + 58.f, y + 38.f, Solid(kText), L"Обмен образами", L"Друзья с Among Visual в твоём лобби видят украшения друг друга");
    ui::Switch(U, "net", x + w - ui::PAD - 58.f, y + 24.f, V.net != 0, ui::Hot(U, "net", ui::Over(U, x, y, w, 72.f)));
    Round(left, y + 74.f, in, 1.f, 0.5f, A(kWhite, 30.f));
    Rgb c = !V.net ? kMuted : G.lines ? Rgb{ 150, 214, 110 } : Rgb{ 255, 190, 90 };
    if (V.net) Glow(left + 8.f, y + 99.f, 11.f, A(c, 120.f));
    Disc(left + 8.f, y + 99.f, 5.f, Solid(c));
    TextMid(Bold + 15, left + 26.f, y + 99.f, Solid(kText), Fit(Bold + 15, V.net && G.net.empty() ? L"Подключаюсь…" : V.net ? G.net : L"Выключено", in - 30.f));

    y += 134.f;
    ui::Card(x, y, w, 194.f);
    TextMid(Bold + 17, left, y + 28.f, Solid(kText), L"Твоя подпись");
    float fw = 250.f, fx = x + w - ui::PAD - fw, fy = y + 10.f;
    bool over = ui::Over(U, fx, fy, fw, 38.f);
    if (U.field == L"tag" && (U.done || (U.clicked && !over))) TagDone();
    else if (U.field != L"tag" && ((U.clicked && over) || U.press == "tag")) ui::OpenField(U, L"tag", V.tag);
    ui::Field(U, "tag", L"tag", fx, fy, fw, 38.f, V.tag[0] ? V.tag : L"Клановый тег, до 12 знаков");
    std::vector<const wchar_t*> names(kStatuses, kStatuses + kStatusCount);
    Grid("status", names, V.status, left, y + 62.f, in, 4);
    TextMid(14, left, y + 168.f, Solid(kMuted), L"Буквы, цифры и знаки _ - . ! + * #. Статусы только из списка.");

    y += 204.f;
    Flag("looks", ico::Person, L"Чужие образы", V.showLooks, x, y, half, 52.f);
    Flag("fires", ico::Magic, L"Чужие салюты", V.showFires, x + half + 10.f, y, half, 52.f);
    Flag("tags", ico::Note, L"Теги и статусы", V.showTags, x, y + 60.f, half, 52.f);
    Flag("badges", ico::Star, L"Значок мода", V.showBadge, x + half + 10.f, y + 60.f, half, 52.f);
    y += 124.f;
    Wrap(14, left, y + 12.f, in, 20.f, Solid(kMuted), L"Уходит только внешний вид и хеш номера в лобби. Чат, роли, координаты, ник и код друга никуда не передаются.");
}

static void TabStyle(float x, float y, float w) {
    ui::Card(x, y, w, 176.f);
    TextMid(Bold + 17, x + ui::PAD, y + 26.f, Solid(kText), L"Цвет меню и панелей");
    float cell = (w - 28.f) / 8.f;
    for (int i = 0; i < kPaletteCount; i++) {
        float cx = x + 14.f + cell * (i % 8 + 0.5f), cy = y + 66.f + (i / 8) * 58.f;
        std::string key = "theme" + std::to_string(i);
        if (ui::Click(U, key, cx - cell / 2.f, cy - 20.f, cell, 56.f)) Y.palette = i;
        ui::Swatch(i, cx, cy, 13.f, Y.palette == i, ui::Hot(U, key, ui::Over(U, cx - cell / 2.f, cy - 20.f, cell, 56.f)));
        TextCenter(14, cx, cy + 28.f, Solid(Y.palette == i ? kWhite : kMuted), kPalettes[i].name);
    }
    y += 186.f;
    ui::Card(x, y, w, 146.f);
    TextMid(14, x + ui::PAD, y + 22.f, Solid(kMuted), L"Движение цвета");
    ui::Pick(U, "move", { L"Стоит", L"Перелив", L"Дышит" }, Y.move, x + 20.f, y + 36.f, w - 40.f, 32.f);
    float sw = (w - 64.f) / 2.f;
    ui::Slide(U, "dark", L"Плотность стекла", 0, 100, 5, Y.dark, ui::Num(L"%d%%", Y.dark), x + 20.f, y + 84.f, sw);
    ui::Slide(U, "size", L"Размер меню", 80, 125, 5, Y.size, ui::Num(L"%d%%", Y.size), x + 44.f + sw, y + 84.f, sw);
    y += 156.f;
    ui::Card(x, y, w, 68.f);
    ui::Titles(x + ui::PAD, y + 34.f, Solid(kText), L"Клавиша меню", L"Короткое нажатие открывает и закрывает его");
    Bind(kKeyMenu, "menu key", x + w - ui::PAD - 170.f, y + 15.f, 170.f, 38.f);
    y += 78.f;
    ui::Card(x, y, w, 68.f);
    ui::Titles(x + ui::PAD, y + 34.f, Solid(kText), L"Вычистить мод из игры", g_wipe ? L"Нажми ещё раз, и всё вернётся как было" : L"Возвращает камеру и интерфейс, файлы игры не тронуты");
    if (ui::Press(U, "wipe", ico::Broom, g_wipe ? L"Точно?" : L"Вычистить", x + w - ui::PAD - 170.f, y + 15.f, 170.f, 38.f, g_wipe)) { if (g_wipe) RequestUnload(); g_wipe = !g_wipe; }
    if (!G.note.empty()) TextMid(14, x + ui::PAD, y + 82.f, Solid({ 255, 200, 130 }), Fit(14, L"Не работает в этой версии игры: " + G.note, w - ui::PAD * 2.f));
}

static const int ROWS = 5;
static void TabConfigs(float x, float y, float w) {
    float bh = 42.f, gap = 10.f, rh = 50.f, left = x + ui::PAD, by = y + 44.f;
    ui::Card(x, y, w, 106.f);
    TextMid(Bold + 17, left, y + 25.f, Solid(kText), L"Сохранить то, что настроено сейчас");
    ui::Field(U, "new", L"new", left, by, w - ui::PAD * 2.f - 160.f, bh, L"Нажми и напиши название");
    bool typed = U.field == L"new";
    if (ui::Press(U, "config save", ico::Disk, L"Сохранить", x + w - ui::PAD - 150.f, by, 150.f, bh, true) || (typed && U.done)) {
        ConfigSave(typed ? U.text : L"", V, Y, false);
        U.field.clear();
        g_from = 0;
        for (int i = 0; i < (int)g_configs.size(); i++) if (g_configs[i] == g_configName) g_from = i;
    }

    y += 116.f;
    ui::Card(x, y, w, 24.f + ROWS * rh);
    int count = (int)g_configs.size();
    g_from = (std::max)(0, (std::min)(g_from, count - ROWS));
    float mid = y + 12.f + ROWS * rh / 2.f;
    if (!count) {
        TextCenter(Bold + 17, x + w / 2.f, mid - 26.f, Solid(kText), L"Пока ничего не сохранено");
        TextCenter(14, x + w / 2.f, mid, Solid(kMuted), L"Настрой всё под себя, напиши название и нажми «Сохранить».");
        TextCenter(14, x + w / 2.f, mid + 22.f, Solid(kMuted), L"Файл конфига можно отдать другу: он кладёт его в configs.");
    }
    for (int i = 0; i < ROWS && g_from + i < count; i++) {
        std::wstring name = g_configs[g_from + i], field = L"name " + name;
        std::string n = std::to_string(i);
        float h = rh - 6.f, ry = y + 15.f + i * rh, cy = ry + h / 2.f, rx = left;
        float bin = x + w - ui::PAD - 16.f - (count > ROWS ? 44.f : 0.f);
        float pen = bin - 38.f, disk = pen - 38.f, room = disk - 28.f - rx;
        if (U.field == field) {
            ui::Field(U, ("config" + n).c_str(), field, rx, ry, room, h, L"");
            if (U.done || (U.clicked && !ui::Over(U, rx, ry, room, h))) {
                std::wstring to = U.text;
                U.field.clear();
                ConfigRename(name, to);
                U.clicked = false;
                break;
            }
        } else {
            bool mine = g_configName == name;
            std::string key = "config" + n;
            if (ui::Click(U, key, rx, ry, room, h)) { ConfigLoad(name, V, Y); g_sure.clear(); g_over.clear(); break; }
            float on = ui::Anim(U, "mine " + key, mine ? 1.f : 0.f);
            float hot = ui::Hot(U, key, ui::Over(U, rx, ry, room, h));
            Round(rx, ry, room, h, h / 2.f, A(kWhite, 12.f + 26.f * hot));
            ui::Candy(U, rx, ry, room, h, h / 2.f, on);
            Rgb c = Mix(kText, ui::InkOnAccent(U), on);
            const wchar_t* state = g_sure == name ? L"Удалить? Ещё раз" : g_over == name ? L"Перезаписать? Ещё раз" : mine ? L"Загружен" : hot > 0.5f ? L"Загрузить" : L"";
            IconAt(16, rx + 24.f, cy, Solid(c), ico::Sliders);
            TextMid(Bold + 15, rx + 46.f, cy, Solid(c), Fit(Bold + 15, name, room - 76.f - Width(14, state)));
            TextRight(14, rx + room - 18.f, cy,
                Solid(mine ? c : g_sure == name ? Rgb{ 255, 120, 110 } : g_over == name ? Rgb{ 255, 206, 90 } : c), state);
        }
        if (ui::SmallBtn(U, "disk" + n, ico::Disk, disk, cy, g_over == name ? Rgb{ 255, 176, 58 } : kWhite)) {
            g_sure.clear();
            if (g_over != name) g_over = name;
            else { g_over.clear(); ConfigSave(name, V, Y, true); break; }
        }
        if (ui::SmallBtn(U, "pen" + n, ico::Pen, pen, cy, kWhite)) {
            g_sure.clear(); g_over.clear(); ui::OpenField(U, field, name);
        }
        if (ui::SmallBtn(U, "bin" + n, ico::Bin, bin, cy, g_sure == name ? Rgb{ 255, 60, 60 } : kWhite)) {
            g_over.clear();
            if (g_sure != name) g_sure = name;
            else { g_sure.clear(); ConfigDelete(name); break; }
        }
    }
    if (count > ROWS) {
        for (int i = 0; i < 2; i++) {
            if (ui::SmallBtn(U, i ? "cfg down" : "cfg up", i ? ico::Down : ico::Up,
                x + w - ui::PAD - 16.f, y + 15.f + (i ? ROWS - 1 : 0) * rh + (rh - 6.f) / 2.f, kWhite))
                g_from = (std::max)(0, (std::min)(count - ROWS, g_from + (i ? ROWS : -ROWS)));
        }
    }
    y += 34.f + ROWS * rh;
    ui::Card(x, y, w, 56.f, 28.f);
    float cw = (w - 28.f - 8.f) / 2.f;
    if (ui::Press(U, "code out", ico::Copy, L"Скопировать код образа", x + 14.f, y + 9.f, cw, 38.f, false)) {
        std::string c = CodePack(V);
        g_configNote = ClipboardPut(std::wstring(c.begin(), c.end())) ? L"Код скопирован" : L"Буфер обмена занят";
    }
    if (ui::Press(U, "code in", ico::Paste, L"Вставить код из буфера", x + 22.f + cw, y + 9.f, cw, 38.f, false)) {
        VisualSettings n = V; std::wstring e;
        if (!CodeUnpack(ClipboardGet(), n, e)) g_configNote = e;
        else {   // the look that was there before stays in the list
            std::wstring name = L"До кода";
            for (int i = 2; std::find(g_configs.begin(), g_configs.end(), name) != g_configs.end(); i++) name = L"До кода " + std::to_wstring(i);
            size_t had = g_configs.size();
            ConfigSave(name, V, Y, false);
            if (g_configs.size() > had) { V = n; g_configName.clear(); g_configNote = L"Готово, прежнее: «" + name + L"»"; }
        }
    }
    y += 66.f;
    float bw = (w - 260.f - gap * 2.f) / 2.f;
    if (ui::Press(U, "config folder", ico::Folder, L"Открыть папку", x, y, bw, bh, false)) ConfigFolder();
    if (ui::Press(U, "config scan", ico::Again, L"Обновить", x + bw + gap, y, bw, bh, false)) { g_configNote.clear(); ConfigScan(); }
    TextMid(14, x + (bw + gap) * 2.f + 6.f, y + bh / 2.f, Solid(Mix(ui::Acc(U, 0.2f), kWhite, 0.2f)), Fit(14, g_configNote, 250.f));
}

// ---- Window chrome ----
static float Bump(float t) { return 0.5f + 0.27f * sinf(t * 1.7f + 1.f) + 0.23f * sinf(t * 4.1f); }
static float Arc(float dx, float w, float r) {
    dx = (std::min)(dx, w - dx);
    return dx >= r ? 0.f : r - sqrtf((std::max)(0.f, r * r - (r - dx) * (r - dx)));
}

static void Base() {
    memset(px, 0, (size_t)W * H * 4);
    float before = Alpha, d = Y.dark / 50.f, r = 44.f;
    Alpha = 1.f;
    auto mixed = [](float t, float sh) { return Mix(kNight, Accent(Y.palette, t), sh); };
    Shadow(0, 0, WIN_W, WIN_H, r, 60.f, 22.f, A(kBlack, 120.f));
    Glass(0, 0, WIN_W, WIN_H, r, 34.f, g_x, g_y);
    Round(0, 0, WIN_W, WIN_H, r,
        A(mixed(0, 0.34f), 112.f * d), A(mixed(1, 0.12f), 124.f * d),
        A(mixed(1, 0.42f), 128.f * d), A(kNight, 136.f * d));
    Rim(0, 0, WIN_W, WIN_H, r, 1.f);
    if (Y.snow) {
        Snow(r * 0.3f, WIN_W - r * 0.3f, { 244, 249, 255 }, 215, { 186, 208, 242 }, 150, [&](float x, float& t, float& e) {
            float q = (x - r * 0.3f) / (WIN_W - r * 0.6f) * 70.f;
            e = WIN_H - Arc(x, WIN_W, r) - 1.f;
            t = e - (5.f + 11.f * Bump(x / 70.f)) * sqrtf((std::min)(1.f, (std::max)(0.f, (std::min)(q, 70.f - q)) / 8.f));
        });
        float from = r * 0.35f, span = WIN_W - from * 2.f;
        Snow(from, WIN_W - from, kWhite, 250, { 198, 218, 246 }, 240, [&](float x, float& t, float& e) {
            float q = ui::Clamp((x - from) / span);
            float end = sqrtf((std::min)(1.f, (std::min)(q, 1.f - q) * 7.f));
            float edge = Arc(x, WIN_W, r), h = 13.f * end * (0.45f + 0.75f * Bump(x / 26.f));
            t = edge - h;
            e = edge + h * (0.25f + 0.55f * Bump(x / 11.f + 3.f));
        });
    }
    RoundV(12.f, 12.f, 200.f, WIN_H - 24.f, 33.f, A(kWhite, 24.f), A(kWhite, 10.f));
    Rim(12.f, 12.f, 200.f, WIN_H - 24.f, 33.f, 0.5f);
    g_back.assign(px, px + (size_t)W * H);
    Alpha = before;
    g_base = false;
}

static const struct { const wchar_t* name; const wchar_t* about; wchar_t icon; void (*paint)(float, float, float); } kTabs[] = {
    { L"Образ",     L"Украшения персонажа, их увидят друзья с модом",  ico::Person,  TabLook    },
    { L"Атмосфера", L"Вайбы, погода, салют и зум в лобби",             ico::Moon,    TabAir     },
    { L"Экран",     L"Панель, фоторежим и прицел",                     ico::Panels,  TabScreen  },
    { L"Друзья",    L"Обмен образами, тег и статус",                   ico::Friends, TabFriends },
    { L"Конфиги",   L"Наборы настроек и коды образов",                 ico::Folder,  TabConfigs },
    { L"Стиль",     L"Палитра, стекло, размер и выход",                ico::Palette, TabStyle   },
};
static const int TABS = (int)(sizeof kTabs / sizeof *kTabs), STYLE_TAB = 5, CONFIGS_TAB = 4;

static void OpenTab(int i) {
    if (i != g_tab) {
        TagDone(); g_wipe = false;
        g_tab = i; g_appear = 0.f; g_waitKey = 0;
        U.field.clear(); g_sure.clear(); g_over.clear(); g_configNote.clear();
        if (i == CONFIGS_TAB) ConfigScan();
    }
}

static void Sidebar() {
    float x = 12.f, y = 12.f, w = 200.f;
    Glow(x + 48.f, y + 46.f, 46.f, A(ui::Acc(U, 0.4f), 60.f));
    Pair(Bold + 22, 15, x + 98.f, 59.f, 24.f, Solid(kWhite), APP_SHORT, Solid(Mix(ui::Acc(U, 0.f), kWhite, 0.35f)), APP_TAG);
    float top = 112.f, step = 55.f, tx = x + 12.f, tw = w - 24.f, th = 46.f;
    ui::Candy(U, tx, top + ui::Anim(U, "tab", (float)g_tab) * step, tw, th, th / 2.f, 1.f);
    for (int i = 0; i < TABS; i++) {
        float ty = top + i * step;
        std::string key = "tab" + std::to_string(i);
        if (ui::Click(U, key, tx, ty, tw, th)) OpenTab(i);
        bool on = g_tab == i;
        float hot = ui::Hot(U, key, !on && ui::Over(U, tx, ty, tw, th));
        if (hot > 0.01f) Round(tx, ty, tw, th, th / 2.f, A(kWhite, 34.f * hot));
        Ink c = Solid(on ? ui::InkOnAccent(U) : Mix(kMuted, kWhite, hot));
        IconAt(16, tx + 25.f, ty + th / 2.f, c, kTabs[i].icon);
        TextMid(on ? Bold + 15 : 15, tx + 47.f, ty + th / 2.f, c, kTabs[i].name);
    }
    float ly = 536.f, sx = x + w / 2.f - 72.f;
    std::wstring name = std::wstring(L"Цвет: ") + kPalettes[Y.palette].name;
    float more = ui::Hot(U, "colors", ui::Over(U, x, ly - 6.f, w, 26.f));
    if (U.clicked && ui::Over(U, x, ly - 6.f, w, 26.f)) OpenTab(STYLE_TAB);
    TextCenter(14, x + w / 2.f, ly + 8.f, Solid(Mix(kMuted, kWhite, more)), name);
    for (int q = 0; q < 5; q++, sx += 36.f) {
        int i = q == 4 && Y.palette > 4 ? Y.palette : q;
        bool over = ui::Over(U, sx - 16.f, 582.f - 16.f, 32.f, 32.f);
        if (U.clicked && over) Y.palette = i;
        ui::Swatch(i, sx, 582.f, 11.f, Y.palette == i, ui::Hot(U, "quick" + std::to_string(q), over));
    }
}

static void Alive() {
    if (g_logo) {
        float lh = 84.f, lw = lh * g_logo->GetWidth() / (float)g_logo->GetHeight();
        float bob = (Y.snow || Y.move) ? 1.5f * sinf((float)fmod(U.now, 6000.0) * 1.6f) : 0.f;
        gfx->DrawImage(g_logo, Gdiplus::RectF((62.f - lw / 2.f + OX) * K, (59.f - lh / 2.f + bob + OY) * K, lw * K, lh * K));
    }
    if (Y.snow) {
        for (int i = 0; i < 60; i++) {
            float speed = 16.f + (i * 37 % 26), size = 1.f + (i * 13 % 17) / 8.f;
            float dx = fmodf(i * 97.3f + 14.f * sinf((float)fmod(U.now, 6000.0) * 0.7f + i) + WIN_W, WIN_W);
            float dy = (float)fmod(i * 61.7 + U.now * speed, WIN_H);
            if (dy < Arc(dx, WIN_W, 44.f) + 4.f || dy > WIN_H - Arc(dx, WIN_W, 44.f) - 4.f || (dx < 110.f && dy < 106.f)) continue;
            float a = 70.f + (i * 29 % 90);
            Edge(Place(dx - size, dy - size, size * 2.f, size * 2.f, size, 1.f), 1e6f, 0.5f,
                [&](UINT* p, int, int, float d, float, float) {
                    size_t n = p - px;
                    UINT u = g_still[n], v = g_back[n];
                    int diff = 0;
                    for (int b = 0; b < 24; b += 8) diff += abs((int)(u >> b & 255) - (int)(v >> b & 255));
                    float q = ui::Clamp((130.f - diff) / 60.f);
                    if (q > 0) Dot(p, A(kWhite, a).c, q * (std::min)(1.f, 0.5f - d));
                });
        }
    }
}

static void Paint() {
    U.stops.clear();
    U.moving = false; g_lively = false;
    U.palette = Y.palette;
    U.move = Y.move;
    OX = OY = MARGIN;
    if (g_base) Base();
    memcpy(px, g_back.data(), (size_t)W * H * 4);
    float hot = ui::Hot(U, "close", ui::Over(U, WIN_W - 64.f, 22.f, 42.f, 42.f)), cx = WIN_W - 43.f;
    Round(cx - 21.f, 22.f, 42.f, 42.f, 21.f, A(kWhite, 26.f + 40.f * hot));
    Rim(cx - 21.f, 22.f, 42.f, 42.f, 21.f, 0.6f + 0.4f * hot);
    IconAt(16, cx, 43.f, A(kWhite, 215.f + 40.f * hot), ico::Close);
    if (G.ready && G.fps > 0.f) {
        std::wstring f = ui::Num(L"%d FPS", (int)(G.fps + 0.5f));
        float fw = Width(Bold + 17, f) + 30.f;
        Round(cx - 33.f - fw, 25.f, fw, 36.f, 18.f, A(kWhite, 22.f));
        Rim(cx - 33.f - fw, 25.f, fw, 36.f, 18.f, 0.4f);
        TextMid(Bold + 17, cx - 18.f - fw, 43.f, Solid(Mix(ui::Acc(U, 0.f), kWhite, 0.3f)), f);
    }
    Sidebar();
    g_appear += (1.f - g_appear) * (std::min)(1.f, U.dt * 11.f);
    if (g_appear > 0.995f) g_appear = 1.f; else U.moving = true;
    TextMid(Bold + 34, SIDE + 4.f, 43.f, Solid(kWhite), kTabs[g_tab].name);
    TextMid(15, SIDE + 6.f, 75.f, g_waitKey ? Solid(Mix(ui::Acc(U, 0.f), kWhite, 0.2f)) : A(kWhite, 215.f),
        g_waitKey ? L"Нажми новую клавишу. Esc: отменить" : kTabs[g_tab].about);
    Alpha = g_appear;
    OY = MARGIN + (1.f - g_appear) * 16.f;
    kTabs[g_tab].paint(SIDE, HEAD, WIN_W - SIDE - 22.f);
    Alpha = 1.f;
    OY = MARGIN;
    for (const ui::Stop& s : U.stops)
        if (s.key == U.focus) Border(s.x - 2.f, s.y - 2.f, s.w + 4.f, s.h + 4.f, (std::min)(s.h / 2.f + 2.f, 24.f), Solid(kWhite), 1.8f);
    if (Y.move) g_lively = true;
    g_still.assign(px, px + (size_t)W * H);
    Alive();
}

static bool g_dirty = true;
static float Scale() {
    RECT r; GetWindowRect(g_owner, &r);
    float h = float(r.bottom - r.top), w = float(r.right - r.left);
    float k = (std::max)(0.8f, h / 1080.f) * Y.size / 100.f;
    float fit = (std::min)(h * 0.97f / (WIN_H + 20.f), w * 0.98f / WIN_W);
    return (std::max)(0.55f, (std::min)(k, fit));
}

static void Show() {
    POINT at{ g_x, g_y + (int)((1.f - g_fade) * 18.f * K) }, from{};
    SIZE sz{ W, H };
    BLENDFUNCTION b{ AC_SRC_OVER, 0, (BYTE)(255.f * g_fade), AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wnd, nullptr, &at, &sz, dc, &from, 0, &b, ULW_ALPHA);
}

static void Render() {
    static LARGE_INTEGER fr, last;
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    if (!fr.QuadPart) QueryPerformanceFrequency(&fr);
    U.dt = last.QuadPart ? (std::min)(0.05f, float(t.QuadPart - last.QuadPart) / fr.QuadPart) : 0.016f;
    last = t;
    U.now += U.dt;
    { std::lock_guard<std::mutex> l(g_lock); V = g_visuals; Y = g_style; G = g_status; }
    VisualSettings v0 = V; StyleSettings y0 = Y;
    Paint();
    g_dirty = false;
    bool vc = memcmp(&V, &v0, sizeof V) != 0, yc = memcmp(&Y, &y0, sizeof Y) != 0;
    if (vc || yc) {
        { std::lock_guard<std::mutex> l(g_lock); if (vc) g_visuals = V; if (yc) g_style = Y; }
        MenuSettingsChanged();
        g_dirty = true;
        if (yc) g_base = true;
    }
}

static void Resize() {
    float k = Scale();
    int cx = g_x + W / 2, cy = g_y + H / 2;
    if (k == K && px) return;
    if (!Open(k, WIN_W + MARGIN * 2.f, WIN_H + MARGIN + BELOW)) return;
    g_x = cx - W / 2; g_y = cy - H / 2;
    g_base = g_dirty = true;
}

static void Quit() {
    if (!U.shown) return;
    if (U.field == L"tag") { TagDone(); { std::lock_guard<std::mutex> l(g_lock); memcpy(g_visuals.tag, V.tag, sizeof V.tag); } MenuSettingsChanged(); }
    U.shown = false; U.active.clear(); U.field.clear(); g_sure.clear(); g_over.clear();
    g_waitKey = 0; g_wipe = false; U.dragging = U.down = false;
    if (GetCapture() == g_wnd) ReleaseCapture();
    SetWindowLongPtrW(g_wnd, GWL_EXSTYLE, GetWindowLongPtrW(g_wnd, GWL_EXSTYLE) | WS_EX_TRANSPARENT);
    MenuClosed(g_owner);
}

void MenuFrame() {
    static ULONGLONG at;
    if (g_broken || !px || (!U.shown && g_fade <= 0.f)) return;
    ULONGLONG now = GetTickCount64();
    bool fading = g_fade != (U.shown ? 1.f : 0.f);
    if (!U.field.empty()) {
        static bool blink;
        bool b = ui::Caret();
        if (b != blink) { blink = b; g_dirty = true; }
        if (!U.shown) U.field.clear();
    }
    bool full = g_dirty || U.moving || fading || g_lively;
    if (!full && !(Y.snow && now - at >= 40)) return;
    if (now - at < (U.active.empty() && !U.dragging && !U.moving && !fading && !g_dirty ? 33u : 12u)) return;
    if (!full) {
        U.now += (now - at) / 1000.0;
        at = now;
        memcpy(px, g_still.data(), (size_t)W * H * 4);
        Alive();
        Show();
        return;
    }
    at = now;
    if (U.active != "size") Resize();
    Render();
    if (fading) {
        g_fade += U.shown ? U.dt * 7.f : -U.dt * 9.f;
        g_fade = ui::Clamp(g_fade);
        if (!U.shown && g_fade < 0.03f) { g_fade = 0.f; ShowWindow(g_wnd, SW_HIDE); return; }
        if (g_fade > 0.98f && U.shown) g_fade = 1.f;
    }
    Show();
}

static void TakeKey(int k) {
    if (k == VK_SHIFT) k = GetKeyState(VK_RSHIFT) < 0 ? VK_RSHIFT : VK_LSHIFT;
    if (k == VK_CONTROL) k = GetKeyState(VK_RCONTROL) < 0 ? VK_RCONTROL : VK_LCONTROL;
    if (k == VK_MENU) k = GetKeyState(VK_RMENU) < 0 ? VK_RMENU : VK_LMENU;
    {
        std::lock_guard<std::mutex> l(g_lock);
        int was = g_visuals.*kBinds[g_waitKey];
        for (int i = kKeyMenu; i <= kKeyShot; i++) if (g_visuals.*kBinds[i] == k) g_visuals.*kBinds[i] = was;   // two actions never share a key
        g_visuals.*kBinds[g_waitKey] = k;
    }
    g_waitKey = 0; g_keyAt = GetTickCount64();
    MenuSettingsChanged();
    g_dirty = true;
}

static void Now() {
    Render();
    U.clicked = U.done = false;
    U.press.clear();
    U.step = 0;
    g_dirty = true;
}

static void Move(int d) {
    if (U.stops.empty()) return;
    int n = (int)U.stops.size(), i = -1;
    for (int q = 0; q < n; q++) if (U.stops[q].key == U.focus) i = q;
    if (i < 0) for (int q = 0; q < n; q++) if (U.stops[q].key == "tab" + std::to_string(g_tab)) i = q - d;
    U.focus = U.stops[((i + d) % n + n) % n].key;
    g_dirty = true;
}

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP) {
        U.mx = GET_X_LPARAM(l) / K - MARGIN;
        U.my = GET_Y_LPARAM(l) / K - MARGIN;
        g_dirty = true;
    }
    switch (m) {
    case WM_SETCURSOR: SetCursor(g_cursor ? g_cursor : LoadCursor(nullptr, IDC_ARROW)); return TRUE;
    case WM_MOUSEMOVE:
        if (U.dragging) {
            POINT p; GetCursorPos(&p);
            g_x += p.x - g_grab.x; g_y += p.y - g_grab.y;
            g_grab = p; g_base = true;
        }
        { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); }
        return 0;
    case WM_MOUSELEAVE: if (!U.down) { U.mx = U.my = -1000.f; g_dirty = true; } return 0;
    case WM_LBUTTONDOWN:
        if (!U.shown) return 0;
        U.focus.clear(); U.down = true; SetCapture(h);
        if (U.mx >= WIN_W - 64 && U.mx < WIN_W - 22 && U.my >= 22 && U.my < 64) {
            ReleaseCapture(); U.down = false; MenuToggle(g_owner); return 0;
        }
        if (U.my >= 0 && U.my < 92 && U.mx >= 0 && U.mx < WIN_W) {
            U.dragging = true; GetCursorPos(&g_grab); return 0;
        }
        U.clicked = true; Now(); return 0;
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (U.down) { U.down = U.dragging = false; U.active.clear(); if (m == WM_LBUTTONUP) ReleaseCapture(); g_dirty = true; }
        return 0;
    case WM_MBUTTONDOWN: if (g_waitKey) TakeKey(VK_MBUTTON); return 0;
    case WM_XBUTTONDOWN: if (g_waitKey) TakeKey(HIWORD(w) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2); return TRUE;
    case WM_SYSKEYDOWN:  if (g_waitKey) { TakeKey((int)w); return 0; } break;
    case WM_SYSCOMMAND:  if ((w & 0xFFF0) == SC_KEYMENU) return 0; break;
    case WM_KEYDOWN:
        if (!U.shown) return 0;
        if (g_waitKey) { if (w == VK_ESCAPE) { g_waitKey = 0; g_dirty = true; } else if (!(l & 1 << 30)) TakeKey((int)w); return 0; }
        if (!U.field.empty()) { if (w == VK_ESCAPE) { U.field.clear(); g_dirty = true; } else if (w == VK_RETURN) { U.done = true; Now(); } return 0; }
        if (w == VK_ESCAPE) { MenuToggle(g_owner); return 0; }
        if (w == VK_DOWN || w == VK_TAB) Move(1);
        else if (w == VK_UP) Move(-1);
        else if (w == VK_LEFT || w == VK_RIGHT) {
            bool sl = false;
            for (auto& q : U.stops) if (q.key == U.focus) sl = q.slider;
            if (sl) { U.step = w == VK_RIGHT ? 1 : -1; Now(); }
            else Move(w == VK_RIGHT ? 1 : -1);
        }
        else if ((w == VK_RETURN || w == VK_SPACE) && !U.focus.empty()) { U.press = U.focus; Now(); }
        return 0;
    case WM_CHAR:
        if (U.field.empty() || !U.shown) return 0;
        if (w == 8) { if (!U.text.empty()) U.text.pop_back(); }
        else if (U.field == L"tag") { if (TagLetter((wchar_t)w) && U.text.size() < (size_t)kTagMax) U.text += (wchar_t)w; }
        else if (ConfigLetter((wchar_t)w) && U.text.size() < 28 && !(w == L' ' && U.text.empty())) U.text += (wchar_t)w;
        g_dirty = true;
        return 0;
    case WM_MOUSEWHEEL:
        if (U.shown && g_tab == CONFIGS_TAB && U.field.empty()) {
            g_from += GET_WHEEL_DELTA_WPARAM(w) < 0 ? 1 : -1;
            g_sure.clear(); g_over.clear(); g_dirty = true;
        }
        return 0;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) Quit(); return 0;
    case WM_CLOSE: return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static HGLOBAL Resource(int id, void** data, DWORD* size) {
    HRSRC r = FindResourceW(g_inst, MAKEINTRESOURCEW(id), RT_RCDATA);
    HGLOBAL h = r ? LoadResource(g_inst, r) : nullptr;
    *data = h ? LockResource(h) : nullptr;
    *size = r ? SizeofResource(g_inst, r) : 0;
    return h;
}

static void MakeCursor(float k) {
    if (g_cursor) { DestroyCursor(g_cursor); g_cursor = nullptr; }
    int n = 40;
    Gdiplus::Bitmap b(n, n, PixelFormat32bppARGB);
    {
        Gdiplus::Graphics g(&b);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.TranslateTransform(4.f, 4.f);
        g.ScaleTransform(k, k);
        Gdiplus::PointF p[] = { { 0, 0 }, { 0, 20 }, { 5.2f, 15.4f }, { 14.6f, 14.6f } };
        Rgb a = Accent(Y.palette, 0.5f);
        for (int i = 4; i > 0; i--) {
            Gdiplus::Pen glow(Gdiplus::Color(26, (BYTE)a.r, (BYTE)a.g, (BYTE)a.b), i * 2.2f);
            glow.SetLineJoin(Gdiplus::LineJoinRound);
            g.DrawPolygon(&glow, p, 4);
        }
        Gdiplus::SolidBrush f(Gdiplus::Color(255, 255, 255, 255));
        g.FillPolygon(&f, p, 4);
        Gdiplus::Pen e(Gdiplus::Color(255, 13, 14, 18), 1.6f);
        e.SetLineJoin(Gdiplus::LineJoinRound);
        g.DrawPolygon(&e, p, 4);
    }
    HICON ic = nullptr;
    if (b.GetHICON(&ic) != Gdiplus::Ok) return;
    ICONINFO ii; GetIconInfo(ic, &ii);
    ii.fIcon = FALSE; ii.xHotspot = ii.yHotspot = 4;
    g_cursor = (HCURSOR)CreateIconIndirect(&ii);
    DeleteObject(ii.hbmColor); DeleteObject(ii.hbmMask); DestroyIcon(ic);
}

static ULONG_PTR g_gdip;
void MenuDestroy(HINSTANCE inst) {
    U.shown = false; g_fade = 0.f;
    if (g_wnd) DestroyWindow(g_wnd);
    g_wnd = nullptr;
    delete g_logo; g_logo = nullptr;
    Shutdown();
    if (g_cursor) DestroyCursor(g_cursor);
    g_cursor = nullptr;
    g_back.clear(); g_still.clear(); U.anims.clear(); U.stops.clear();
    UnregisterClassW(APP_WINDOW_CLASS, inst);
    if (g_gdip) Gdiplus::GdiplusShutdown(g_gdip);
    g_gdip = 0;
}

void MenuCreate(HINSTANCE inst) {
    g_inst = inst; g_broken = false;
    Gdiplus::GdiplusStartupInput in;
    Gdiplus::GdiplusStartup(&g_gdip, &in, nullptr);
    void* p = nullptr; DWORD n = 0;
    if (Resource(RES_ICONS, &p, &n), p) {
        icons = new Gdiplus::PrivateFontCollection;
        icons->AddMemoryFont(p, n);
    }
    if (Resource(RES_LOGO, &p, &n), p) {
        if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n)) {
            memcpy(GlobalLock(h), p, n); GlobalUnlock(h);
            IStream* s = nullptr;
            if (SUCCEEDED(CreateStreamOnHGlobal(h, TRUE, &s))) {
                Gdiplus::Bitmap full(s);
                int lh = 168, lw = full.GetHeight() ? (int)(lh * full.GetWidth() / full.GetHeight()) : 0;
                if (lw) {
                    g_logo = new Gdiplus::Bitmap(lw, lh, PixelFormat32bppPARGB);
                    Gdiplus::Graphics g(g_logo);
                    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
                    g.DrawImage(&full, Gdiplus::RectF(0, 0, (float)lw, (float)lh));
                }
                s->Release();
            }
        }
    }
    WNDCLASSW c{};
    c.lpfnWndProc = Proc; c.hInstance = inst; c.lpszClassName = APP_WINDOW_CLASS;
    RegisterClassW(&c);
    g_wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
        c.lpszClassName, APP_NAME, WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, inst, nullptr);
}

bool MenuVisible() { return U.shown; }
HWND MenuWindow() { return g_wnd; }
bool MenuTyping() { return U.shown && (g_waitKey || !U.field.empty() || GetTickCount64() - g_keyAt < 600); }
void MenuRefresh() { g_dirty = true; }

static bool Prepare(HWND owner) {
    g_owner = owner;
    { std::lock_guard<std::mutex> l(g_lock); Y = g_style; }
    RECT r; GetWindowRect(owner, &r);
    if (!Open(Scale(), WIN_W + MARGIN * 2.f, WIN_H + MARGIN + BELOW)) return false;
    g_x = (r.left + r.right - (int)(WIN_W * K)) / 2 - (int)(MARGIN * K);
    g_y = (r.top + r.bottom - (int)(WIN_H * K)) / 2 - (int)(MARGIN * K);
    g_base = g_dirty = true; U.focus.clear(); U.mx = U.my = -1000.f; g_appear = 0.f;
    if (g_tab == CONFIGS_TAB) ConfigScan();
    return true;
}

void MenuToggle(HWND owner) {
    if (U.shown) { SetForegroundWindow(owner); Quit(); return; }
    if (g_broken) return;
    RECT r; GetWindowRect(owner, &r);
    if (g_fade <= 0.f) Capture(r);
    if (!Prepare(owner)) return;
    MakeCursor((std::max)(1.f, K));
    MenuOpened(owner);
    SetWindowLongPtrW(g_wnd, GWL_EXSTYLE, GetWindowLongPtrW(g_wnd, GWL_EXSTYLE) & ~WS_EX_TRANSPARENT);
    U.shown = true;
    g_fade = (std::max)(g_fade, 0.05f);
    Now();
    Show();
    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(g_wnd);
    SetFocus(g_wnd);
}

#ifdef MENU_TEST
void MenuShot(HWND owner, const UINT* picture, int w, int h, int tab, int sub, float mx, float my, bool click,
              std::vector<UINT>& out, int& ow, int& oh) {
    GetWindowRect(owner, &shot);
    if (picture) SetPicture(picture, w, h);
    if (!px) { Prepare(owner); U.shown = true; g_fade = 1.f; }
    if (tab >= 0) OpenTab(tab);
    if (sub >= 0 && tab >= 0 && tab < 3) g_sub[tab] = sub;
    U.mx = mx; U.my = my; U.clicked = click;
    Render(); U.clicked = false;
    for (int i = 0; i < 40; i++) { Sleep(10); Render(); }
    out.assign(px, px + (size_t)W * H);
    ow = W; oh = H;
}
double MenuCost(bool idle) {
    LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    for (int i = 0; i < 30; i++) {
        if (idle) { memcpy(px, g_still.data(), (size_t)W * H * 4); Alive(); }
        else Render();
    }
    QueryPerformanceCounter(&b);
    return double(b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart / 30.0;
}
#endif

