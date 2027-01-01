#include "world.h"
#include "cosmetics.h"
#include "skin.h"
#include <algorithm>
#include <map>
#include <cmath>

struct F2 { float x, y; }; struct F3 { float x, y, z; };
static const int kArray = 0x20;   // the first element of a managed array

static struct {
    Class *object, *filter, *render, *mesh, *material, *texture, *vec3, *vec2, *color, *number;
    Method *newObject, *add, *layer, *active, *transform, *transformOf, *parent, *setPos, *getPos, *setScale, *getScale, *setMesh, *setMaterial;
    Method *newMesh, *index32, *clear, *verts, *uvs, *colors, *tris, *bounds, *dynamic, *layerOf, *objectOf, *order, *setOrder, *sorting, *setSorting, *newMaterial, *mainTexture, *newTexture, *loadRaw, *apply, *filterMode, *wrapMode, *hide, *destroy, *findShader;
} M;
static bool g_ok;

bool WorldSymbols() {
    memset(&M, 0, sizeof M);
    int before = g_missing;
    const char* E = "UnityEngine";
    M.object = FindClass(E, "GameObject"); M.filter = FindClass(E, "MeshFilter"); M.render = FindClass(E, "MeshRenderer"); M.mesh = FindClass(E, "Mesh");
    M.material = FindClass(E, "Material"); M.texture = FindClass(E, "Texture2D");
    M.vec3 = FindClass(E, "Vector3"); M.vec2 = FindClass(E, "Vector2"); M.color = FindClass(E, "Color32"); M.number = FindClass("System", "Int32");
    Class *transform = FindClass(E, "Transform"), *any = FindClass(E, "Object"), *shader = FindClass(E, "Shader");
    if (g_missing != before) return g_ok = false;
    M.newObject = FindMethod(M.object, "GameObject", ".ctor", { "System.String" });
    M.add = FindMethod(M.object, "GameObject", "AddComponent", { "System.Type" });
    M.layer = FindMethod(M.object, "GameObject", "set_layer", { "System.Int32" });
    M.layerOf = FindMethod(M.object, "GameObject", "get_layer");
    M.objectOf = FindMethod(FindClass(E, "Component"), "Component", "get_gameObject");
    M.order = FindMethod(M.render, "Renderer", "get_sortingOrder"); M.setOrder = FindMethod(M.render, "Renderer", "set_sortingOrder", { "System.Int32" });
    M.sorting = FindMethod(M.render, "Renderer", "get_sortingLayerID"); M.setSorting = FindMethod(M.render, "Renderer", "set_sortingLayerID", { "System.Int32" });
    M.active = FindMethod(M.object, "GameObject", "SetActive", { "System.Boolean" });
    M.transform = FindMethod(M.object, "GameObject", "get_transform");
    M.transformOf = FindMethod(FindClass(E, "Component"), "Component", "get_transform");
    M.parent = FindMethod(transform, "Transform", "SetParent", { "UnityEngine.Transform", "System.Boolean" });
    M.setPos = FindMethod(transform, "Transform", "set_position", { "UnityEngine.Vector3" });
    M.getPos = FindMethod(transform, "Transform", "get_position");
    M.setScale = FindMethod(transform, "Transform", "set_localScale", { "UnityEngine.Vector3" });
    M.getScale = FindMethod(transform, "Transform", "get_lossyScale");
    M.setMesh = FindMethod(M.filter, "MeshFilter", "set_sharedMesh", { "UnityEngine.Mesh" });
    M.setMaterial = FindMethod(M.render, "Renderer", "set_sharedMaterial", { "UnityEngine.Material" });
    M.newMesh = FindMethod(M.mesh, "Mesh", ".ctor");
    M.index32 = FindMethod(M.mesh, "Mesh", "set_indexFormat", { "UnityEngine.Rendering.IndexFormat" });
    M.clear = FindMethod(M.mesh, "Mesh", "Clear", { "System.Boolean" });
    M.dynamic = FindMethod(M.mesh, "Mesh", "MarkDynamic");
    M.verts = FindMethod(M.mesh, "Mesh", "SetVertices", { "UnityEngine.Vector3[]", "System.Int32", "System.Int32" });
    M.uvs = FindMethod(M.mesh, "Mesh", "SetUVs", { "System.Int32", "UnityEngine.Vector2[]", "System.Int32", "System.Int32" });
    M.colors = FindMethod(M.mesh, "Mesh", "SetColors", { "UnityEngine.Color32[]", "System.Int32", "System.Int32" });
    M.tris = FindMethod(M.mesh, "Mesh", "SetTriangles", { "System.Int32[]", "System.Int32", "System.Int32", "System.Int32", "System.Boolean", "System.Int32" });
    M.bounds = FindMethod(M.mesh, "Mesh", "set_bounds", { "UnityEngine.Bounds" });
    M.newMaterial = FindMethod(M.material, "Material", ".ctor", { "UnityEngine.Shader" });
    M.mainTexture = FindMethod(M.material, "Material", "set_mainTexture", { "UnityEngine.Texture" });
    M.newTexture = FindMethod(M.texture, "Texture2D", ".ctor", { "System.Int32", "System.Int32", "UnityEngine.TextureFormat", "System.Boolean" });
    M.loadRaw = FindMethod(M.texture, "Texture2D", "LoadRawTextureData", { "System.IntPtr", "System.Int32" });
    M.apply = FindMethod(M.texture, "Texture2D", "Apply", { "System.Boolean" });
    M.filterMode = FindMethod(M.texture, "Texture", "set_filterMode", { "UnityEngine.FilterMode" });
    M.wrapMode = FindMethod(M.texture, "Texture", "set_wrapMode", { "UnityEngine.TextureWrapMode" });
    M.hide = FindMethod(any, "Object", "set_hideFlags", { "UnityEngine.HideFlags" });
    M.destroy = FindMethod(any, "Object", "DestroyImmediate", { "UnityEngine.Object" });
    M.findShader = FindMethod(shader, "Shader", "Find", { "System.String" });
    return g_ok = g_missing == before;
}
bool WorldReady() { return g_ok; }

// ---- Unity objects ----
template <class... T> static Obj* Call(Method* m, Obj* self, T... a) { void* args[] = { (void*)a..., nullptr }; return Invoke(m, self, args); }

struct Held { Obj* o = nullptr; unsigned h = 0; };   // the handle keeps the managed half alive between frames
static Held Hold(Obj* o) { return { o, o ? il2cpp_gchandle_new(o, true) : 0 }; }
static void Drop(Held& h) {
    if (Alive(h.o)) Call(M.destroy, nullptr, h.o);
    if (h.h) il2cpp_gchandle_free(h.h);
    h = Held();
}
static Obj* New(Class* k) { return il2cpp_object_new(k); }
static void Hide(Obj* o) { int f = 61; Call(M.hide, o, &f); }   // HideAndDontSave: scene changes and memory clean-ups leave it alone, we destroy it ourselves

static Held g_atlas, g_snow, g_paint, g_snowPaint;
static Held Texture(const TileSet& p, bool repeat, int levels, float bias = 0) {   // bias below zero: larger copies are used for longer, the picture is crisper
    Obj* t = New(M.texture); int n = p.size, high = p.high ? p.high : n, rgba = 4; bool mips = true;
    Held held = Hold(t);
    Call(M.newTexture, t, &n, &high, &rgba, &mips);
    if (!Alive(t)) { Drop(held); return held; }
    std::vector<unsigned> raw;
    for (size_t i = 0; i < p.level.size(); i++) {
        if ((int)i < levels) { raw.insert(raw.end(), p.level[i].begin(), p.level[i].end()); continue; }
        // Below eight pixels the tiles of the atlas would run into each other: repeat the last good level instead.
        int s = p.size >> i, from = p.size >> (levels - 1);
        for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) raw.push_back(p.level[levels - 1][(size_t)(y * from / s) * from + x * from / s]);
    }
    void* data = raw.data(); int bytes = (int)raw.size() * 4; bool no = false; int smooth = 2, wrap = repeat ? 0 : 1;
    Call(M.loadRaw, t, &data, &bytes);
    Call(M.apply, t, &no);
    Call(M.filterMode, t, &smooth); Call(M.wrapMode, t, &wrap); 
    static auto sharp = (void (*)(Obj*, float))il2cpp_resolve_icall("UnityEngine.Texture::set_mipMapBias");   // the managed half was cut out of the game
    if (bias && sharp) sharp(t, bias);
    Hide(t);
    return held;
}
static Held Paint(Obj* texture) {
    static const char* names[] = { "Sprites/Default", "UI/Default", "Unlit/Transparent" };
    for (const char* n : names) {
        Obj* s = Call(M.findShader, nullptr, il2cpp_string_new(n));
        if (!Alive(s)) continue;
        Obj* m = New(M.material); Held held = Hold(m);
        Call(M.newMaterial, m, s);
        if (!Alive(m)) { Drop(held); continue; }
        Call(M.mainTexture, m, texture);
        Hide(m);
        static bool told; if (!told) { told = true; Log("world: drawing with %s", n); }
        return held;
    }
    return Held();
}
static bool Shop() {   // textures and materials, made once
    if (Alive(g_atlas.o) && Alive(g_paint.o) && Alive(g_snow.o) && Alive(g_snowPaint.o)) return true;
    Drop(g_paint); Drop(g_snowPaint); Drop(g_atlas); Drop(g_snow);
    g_atlas = Texture(Materials(), false, 5); g_snow = Texture(SnowPicture(), true, 10);
    if (g_atlas.o) g_paint = Paint(g_atlas.o);
    if (g_snow.o) g_snowPaint = Paint(g_snow.o);
    return Alive(g_paint.o) && Alive(g_snowPaint.o);
}

struct Point { float x, y, u, v; unsigned c; };
static std::vector<Point> g_pts;

// Managed arrays the mesh is filled from. They grow and are never given back piece by piece, so the game's memory cleaner has nothing to do.
static struct { Held v, u, c, i; int cap = 0; } g_pool;
static bool Pool(int n) {
    if (n <= g_pool.cap) return true;
    int cap = (std::max)(6144, n * 3 / 2) / 3 * 3;
    for (Held* h : { &g_pool.v, &g_pool.u, &g_pool.c, &g_pool.i }) { if (h->h) il2cpp_gchandle_free(h->h); *h = Held(); }
    g_pool.v = Hold(il2cpp_array_new(M.vec3, cap)); g_pool.u = Hold(il2cpp_array_new(M.vec2, cap));
    g_pool.c = Hold(il2cpp_array_new(M.color, cap)); g_pool.i = Hold(il2cpp_array_new(M.number, cap));
    if (!g_pool.v.o || !g_pool.u.o || !g_pool.c.o || !g_pool.i.o) { g_pool.cap = 0; return false; }
    int* idx = (int*)((char*)g_pool.i.o + kArray);
    for (int i = 0; i < cap; i++) idx[i] = i;
    g_pool.cap = cap;
    return true;
}

struct Sheet {
    Held go, mesh; Obj* tr = nullptr; bool on = false, filled = false;
    bool Make(int layer, Obj* paint, Obj* parent, Obj* like = nullptr) {   // like: a renderer whose place in the drawing order is taken over
        if (!Alive(go.o)) {
            if (go.h) il2cpp_gchandle_free(go.h);
            Obj* o = New(M.object); go = Hold(o);
            Call(M.newObject, o, il2cpp_string_new("AmongVisual"));
            Obj* filter = Call(M.add, o, il2cpp_type_get_object(il2cpp_class_get_type(M.filter)));
            Obj* render = Call(M.add, o, il2cpp_type_get_object(il2cpp_class_get_type(M.render)));
            tr = Call(M.transform, o);
            if (!Alive(mesh.o)) {
                if (mesh.h) il2cpp_gchandle_free(mesh.h);
                Obj* m = New(M.mesh); mesh = Hold(m); int wide = 1;
                Call(M.newMesh, m); Call(M.index32, m, &wide); Call(M.dynamic, m); Hide(m);
            }
            if (!Alive(o) || !Alive(filter) || !Alive(render) || !Alive(mesh.o) || !Alive(tr)) return false;
            Call(M.setMesh, filter, mesh.o); Call(M.setMaterial, render, paint);
            Call(M.layer, o, &layer);
            if (like) { int a = Unbox<int>(Invoke(M.sorting, like), 0), b = Unbox<int>(Invoke(M.order, like), 0); Call(M.setSorting, render, &a); Call(M.setOrder, render, &b); }
            if (parent) { bool keep = false; Call(M.parent, tr, parent, &keep); } else Hide(o);   // a child leaves together with its owner
            on = true; filled = false;
        }
        return true;
    }
    void Show(bool yes) { if (yes != on && Alive(go.o)) { on = yes; Call(M.active, go.o, &yes); } }
    void Fill(const std::vector<Point>& p, float reach) {
        int n = (int)p.size() / 3 * 3, zero = 0; bool keep = true, no = false;
        if (!Alive(mesh.o) || !Pool(n)) return;
        F3* v = (F3*)((char*)g_pool.v.o + kArray); F2* u = (F2*)((char*)g_pool.u.o + kArray); unsigned* c = (unsigned*)((char*)g_pool.c.o + kArray);
        for (int i = 0; i < n; i++) { v[i] = { p[i].x, p[i].y, 0 }; u[i] = { p[i].u, p[i].v }; c[i] = p[i].c; }
        Call(M.clear, mesh.o, &keep);
        if (n) {
            Call(M.verts, mesh.o, g_pool.v.o, &zero, &n);
            Call(M.uvs, mesh.o, &zero, g_pool.u.o, &zero, &n);
            Call(M.colors, mesh.o, g_pool.c.o, &zero, &n);
            Call(M.tris, mesh.o, g_pool.i.o, &zero, &n, &zero, &no, &zero);
            struct { F3 mid, half; } b{ { 0, 0, 0 }, { reach, reach, 0.001f } };   // the middle decides what is in front, so it stays at the depth of the object
            Call(M.bounds, mesh.o, &b);
        }
        filled = n > 0;
    }
    void At(F3 p) { if (Alive(tr)) Call(M.setPos, tr, &p); }
    void Free() { Drop(go); Drop(mesh); tr = nullptr; on = false; }
};

// From the triangles of paint.h, in pixels, to points around (ox, oy) in the world.
static void FromPaint(const std::vector<PV>& in, const WorldView& w, float ox, float oy) {
    g_pts.clear();
    float k = 1 / w.ppu;
    for (const PV& q : in) {
        Point p; p.x = w.camX + (q.x - w.sx) * k - ox; p.y = w.camY - (q.y - w.sy) * k - oy; p.c = q.c;
        int m = (int)(q.mode + 0.5f);
        if (m == kModeTile) { p.u = q.u; p.v = q.v; }
        else if (m == kModeDisc || m == kModeGlow) { int t = m == kModeDisc ? tDisc : tGlow; p.u = TileU(t, 0.5f + 0.5f * q.u); p.v = TileV(t, 0.5f + 0.5f * q.v); }
        else { p.u = TileU(tSolid, 0.5f); p.v = TileV(tSolid, 0.5f); }
        g_pts.push_back(p);
    }
}
static F3 Read(Method* m, Obj* o) { return Unbox<F3>(Invoke(m, o), F3{ 0, 0, 0 }); }

// ---- The wardrobe ----
struct Dress { Sheet back, front, skin; WearState wear; double used = 0; UINT64 id = 0; };
static std::map<void*, Dress> g_dress;
static Sheet g_trails;

// ---- Skins ----
static struct { int kind = 0; bool bad = false; Held sheet, paint; } g_skin;   // only the chosen one is kept in video memory
static std::map<void*, SkinState> g_acting;      // the address is only a name here. Kept while somebody sits in a vent
static std::vector<void*> g_skinned, g_rested;
struct Stage { Sheet sheet; double began = 0, used = 0; float x = 0, feet = 0, h = 0; };
static std::map<void*, Stage> g_stage;           // the cutscenes, by the body that rests
static bool SkinShop(int kind) {
    if (g_skin.kind == kind && (g_skin.bad || (Alive(g_skin.sheet.o) && Alive(g_skin.paint.o)))) return !g_skin.bad;
    for (auto& d : g_dress) d.second.skin.Free();
    for (auto& d : g_stage) d.second.sheet.Free();
    Drop(g_skin.paint); Drop(g_skin.sheet); g_skin.kind = kind; g_skin.bad = false;
    if (!kind) return false;
    auto pic = SkinSheet(kind);
    if (pic->size) g_skin.sheet = Texture(*pic, false, (int)pic->level.size(), -0.6f);
    if (g_skin.sheet.o) g_skin.paint = Paint(g_skin.sheet.o);
    g_skin.bad = !Alive(g_skin.paint.o);
    if (g_skin.bad) Log("world: skin %d could not be made", kind);
    return !g_skin.bad;
}
const std::vector<void*>& WorldSkinned() { return g_skinned; }
const std::vector<void*>& WorldRested() { return g_rested; }

// The skin becomes a child of the body it replaces, so it flies, turns, grows and disappears together with it.
static void Acts(const WorldTick& t, int skin, float size) {
    if (t.acts && !t.acts->empty() && SkinShop(skin)) for (const Act& a : *t.acts) {
        Obj *owner = Invoke(M.transformOf, a.body), *go = Invoke(M.objectOf, a.body);
        if (!Alive(owner) || !Alive(go) || a.h <= 0) continue;
        Stage& s = g_stage[a.body];
        if (!s.used || t.now - s.used > 0.5) { s.began = t.now; s.x = a.x; s.feet = a.feet; s.h = a.h; }   // the game changes the pictures of a kill while it runs, ours keeps its place
        if (a.clip != cDeath) { s.x = a.x; s.feet = a.feet; s.h = a.h; }
        s.used = t.now;
        if (!s.sheet.Make(Unbox<int>(Invoke(M.layerOf, go), 8), g_skin.paint.o, owner, a.body)) continue;
        double sec = a.still ? 99 : t.now - s.began;
        Seen p; p.h = s.h; p.x = s.x; p.gy = -(s.feet + s.h / 2); p.dir = a.left ? -1.f : 1.f; p.alpha = a.alpha;
        static std::vector<PV> tri; tri.clear();
        SkinShape(tri, sec < a.delay ? SkinPlay(cIdle, sec) : SkinPlay(a.clip, sec - a.delay), p, size);
        g_pts.clear();
        for (const PV& q : tri) g_pts.push_back({ q.x, -q.y, q.u, q.v, q.c });
        s.sheet.Fill(g_pts, s.h * 3); s.sheet.Show(true);
        for (Obj* o : a.parts) g_rested.push_back(o);
    }
    for (auto i = g_stage.begin(); i != g_stage.end();) if (i->second.used == t.now) ++i; else { i->second.sheet.Free(); i = g_stage.erase(i); }
}

static void Dresses(const WorldTick& t, int skin, Scene& out) {
    std::vector<PV> tri, trail;
    skin = SkinShop(skin) ? skin : 0;
    for (Actor& a : out.actors) {
        Obj* pc = (Obj*)a.p.who;
        if (!Alive(pc)) continue;
        bool mine = skin && a.p.self;      // whoever is shown as me: a shapeshifter in my clothes is not given away
        if (!a.wear && !mine) continue;
        Dress& d = g_dress[a.p.who];
        if (d.id != a.p.id) { d.wear = WearState(); d.id = a.p.id; }   // somebody else's look: new movement as well
        d.used = t.now;
        WearStep(d.wear, a.look, a.p, t.now, t.dt);
        WearTrail(trail, d.wear, a.look, out.view, a.p.h, t.now, a.p.alpha);
        Obj* owner = Invoke(M.transformOf, pc);
        if (!Alive(owner)) continue;
        F3 scale = Read(M.getScale, owner);
        if (fabsf(scale.x) < 0.01f || fabsf(scale.y) < 0.01f) continue;
        F3 own{ 1 / scale.x, 1 / scale.y, 1 };
        bool drawn = false;
        if (mine && d.skin.Make(8, g_skin.paint.o, owner)) {
            int frame = SkinStep(g_acting[a.p.who], a.p, d.wear.speed, t.now, t.dt);
            tri.clear();
            SkinShape(tri, frame, a.p, a.look.scale / 100.f);
            FromPaint(tri, out.view, a.p.ax, a.p.ay);
            d.skin.Fill(g_pts, 3);
            Call(M.setScale, d.skin.tr, &own);
            d.skin.At({ a.p.ax, a.p.ay, (a.p.zNear + a.p.zFar) / 2 });
            SkinFit(a.p, out.view.ppu);
            g_skinned.push_back(a.p.who); drawn = true;
        }
        d.skin.Show(drawn);
        for (int side = 0; side < 2; side++) {
            Sheet& s = side ? d.front : d.back;
            tri.clear();
            if (side) WearFront(tri, d.wear, a.look, a.p, out.view, t.now); else WearBack(tri, d.wear, a.look, a.p, t.now);
            if (tri.empty()) { s.Show(false); continue; }
            if (!s.Make(8, g_paint.o, owner)) continue;   // 8 = the layer of the players
            FromPaint(tri, out.view, a.p.ax, a.p.ay);
            s.Fill(g_pts, 3);
            Call(M.setScale, s.tr, &own);
            s.At({ a.p.ax, a.p.ay, side ? a.p.zNear - 0.00003f : a.p.zFar + 0.00003f });
            s.Show(true);
        }
    }
    for (auto i = g_dress.begin(); i != g_dress.end();) {
        Dress& d = i->second;
        if (d.used == t.now) { ++i; continue; }
        d.back.Show(false); d.front.Show(false); d.skin.Show(false);
        if (t.now - d.used > 3 || !Alive((Obj*)i->first)) { d.back.Free(); d.front.Free(); d.skin.Free(); i = g_dress.erase(i); } else ++i;
    }
    if (trail.empty()) { g_trails.Show(false); return; }
    if (!g_trails.Make(8, g_paint.o, nullptr)) return;
    FromPaint(trail, out.view, out.view.camX, out.view.camY);
    g_trails.Fill(g_pts, 40);
    g_trails.At({ out.view.camX, out.view.camY, 0.3f });       // behind everything that stands, in front of every floor
    g_trails.Show(true);
}

// ---- Snow on the floor ----
// It lies where a player can walk: a fill from the place the local player stands on, stopped by the same walls and objects that stop a walking player.
// So it shows nothing the player could not find out by walking, and it never covers vents, consoles or bodies, they are all in front of it.
static const int kSide = 512; static const float kCell = 0.2f;
struct Floor { const char* type; float depth; };   // from the root of the map: behind the furniture and the vents, in front of the floor. Read from the maps themselves
static const Floor kFloors[] = { { "LobbyBehaviour", 0.9f }, { "SkeldShipStatus", -0.55f }, { "MiraShipStatus", 4.03f }, { "PolusShipStatus", 9.5f }, { "AirshipStatus", 4.5f }, { "FungleShipStatus", 0.05f } };
static struct {
    Obj* place = nullptr; float x0 = 0, y0 = 0, depth = 0; bool known = false;
    std::vector<BYTE> cell; std::vector<float> thick; std::vector<int> edge; size_t at = 0;
    int lo[2] = { 0, 0 }, hi[2] = { 0, 0 }; double built = 0; bool dirty = false; int deep = -1, count = 0;
    Sheet sheet, prints;
} S;
struct Print { float x, y, dx, dy; double born; float life; bool left; };
static std::vector<Print> g_prints;
struct Step { float x = 0, y = 0, went = 0; bool left = false; double seen = 0; };
static std::map<void*, Step> g_steps;

static void SnowOff() { S.sheet.Free(); S.prints.Free(); S.cell.clear(); S.thick.clear(); S.edge.clear(); S.at = 0; S.place = nullptr; S.count = 0; g_prints.clear(); g_steps.clear(); }

static void Place(Obj* place) {
    SnowOff();
    S.place = place; S.known = false; S.deep = -1; S.built = 0; S.dirty = false;
    const char* name = "";
    for (Class* k = il2cpp_object_get_class(place); k && !S.known; k = il2cpp_class_get_parent(k)) {
        if (!*name) name = il2cpp_class_get_name(k);
        for (const Floor& f : kFloors) if (!strcmp(il2cpp_class_get_name(k), f.type)) { S.depth = f.depth; S.known = true; }
    }
    F3 root = Read(M.getPos, Invoke(M.transformOf, place));
    if (!S.known && !strcmp(name, "ShipStatus") && fabsf(root.z - 8) < 0.5f) { S.depth = -0.55f; S.known = true; }   // The Skeld and its mirrored twin use the common class
    S.depth += root.z;
    S.x0 = root.x - kSide * kCell / 2; S.y0 = root.y - kSide * kCell / 2;
    Log("world: %s, root at depth %.2f, snow %s", name, root.z, S.known ? "ready" : "is off, this map is unknown");
    if (S.known) S.cell.assign((size_t)kSide * kSide, 0);
}
static float CellX(int i) { return S.x0 + (i + 0.5f) * kCell; }
static float CellY(int j) { return S.y0 + (j + 0.5f) * kCell; }
static int CellAt(float x, float y) {
    int i = (int)floorf((x - S.x0) / kCell), j = (int)floorf((y - S.y0) / kCell);
    return i < 4 || j < 4 || i >= kSide - 4 || j >= kSide - 4 ? -1 : j * kSide + i;
}
static void Mark(int c) {
    int i = c % kSide, j = c / kSide;
    if (!S.count) { S.lo[0] = S.hi[0] = i; S.lo[1] = S.hi[1] = j; }
    S.lo[0] = (std::min)(S.lo[0], i); S.hi[0] = (std::max)(S.hi[0], i); S.lo[1] = (std::min)(S.lo[1], j); S.hi[1] = (std::max)(S.hi[1], j);
    S.cell[c] = 1; S.edge.push_back(c); S.count++; S.dirty = true;
}
static void Spread(int budget) {
    while (S.at < S.edge.size() && budget > 0 && S.count < 60000) {
        int c = S.edge[S.at++], i = c % kSide, j = c / kSide;
        static const int step[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (auto& s : step) {
            int a = i + s[0], b = j + s[1], n = b * kSide + a;
            if (a < 4 || b < 4 || a >= kSide - 4 || b >= kSide - 4 || S.cell[n]) continue;
            budget--;
            if (!EngineBlocked(CellX(i), CellY(j), CellX(a), CellY(b))) Mark(n);
        }
    }
    if (S.at > 4096 && S.at == S.edge.size()) { S.edge.clear(); S.at = 0; }
}
static float Ease(float a, float b, float v) { v = (std::max)(0.f, (std::min)(1.f, (v - a) / (b - a))); return v * v * (3 - 2 * v); }
static float Jitter(int i, int j) { unsigned h = (unsigned)i * 374761393u + (unsigned)j * 668265263u; h = (h ^ h >> 13) * 1274126177u; return ((h ^ h >> 16) & 0xFFFF) / 65535.f; }

static void SnowShape(int deep) {   // thickness from the walkable cells: soft towards every wall, lit from the top left
    int x0 = S.lo[0] - 3, x1 = S.hi[0] + 3, y0 = S.lo[1] - 3, y1 = S.hi[1] + 3;
    static std::vector<float> row;
    if (S.thick.empty()) S.thick.assign((size_t)kSide * kSide, 0);
    row.assign((size_t)kSide * kSide, 0);
    static const float w[5] = { 0.10f, 0.24f, 0.32f, 0.24f, 0.10f };
    auto in = [](int i, int j) { return i >= 0 && j >= 0 && i < kSide && j < kSide; };
    for (int j = y0; j <= y1; j++) for (int i = x0; i <= x1; i++) if (in(i, j)) { float v = 0; for (int k = -2; k <= 2; k++) if (in(i + k, j)) v += w[k + 2] * S.cell[(size_t)j * kSide + i + k]; row[(size_t)j * kSide + i] = v; }
    for (int j = y0; j <= y1; j++) for (int i = x0; i <= x1; i++) if (in(i, j)) { float v = 0; for (int k = -2; k <= 2; k++) if (in(i, j + k)) v += w[k + 2] * row[(size_t)(j + k) * kSide + i]; S.thick[(size_t)j * kSide + i] = v; }
    auto t = [&](int i, int j) { return in(i, j) ? S.thick[(size_t)j * kSide + i] : 0.f; };
    g_pts.clear();
    float full = deep / 100.f;
    auto corner = [&](int i, int j) {
        Point p; p.x = CellX(i); p.y = CellY(j); p.u = p.x / 2.6f; p.v = p.y / 2.6f;
        float v = t(i, j) + (Jitter(i, j) - 0.5f) * 0.16f, a = Ease(0.34f, 0.72f, v) * (0.35f + 0.65f * full);
        float gx = t(i + 1, j) - t(i - 1, j), gy = t(i, j + 1) - t(i, j - 1);
        float lit = (gx * 0.6f - gy * 0.8f) * 0.55f;                       // the slope of the bank
        float s = (std::max)(0.72f, (std::min)(1.f, 0.965f + lit));
        p.c = Pack({ 255 * (s - (1 - s) * 0.45f), 255 * (s - (1 - s) * 0.12f), 255 * (s + (1 - s) * 0.5f) }, a);
        return p;
    };
    for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
        if (t(i, j) + t(i + 1, j) + t(i, j + 1) + t(i + 1, j + 1) < 0.9f) continue;
        Point a = corner(i, j), b = corner(i + 1, j), c = corner(i + 1, j + 1), d = corner(i, j + 1);
        if (!((a.c | b.c | c.c | d.c) >> 24)) continue;
        for (const Point& p : { a, b, c, a, c, d }) g_pts.push_back(p);
    }
}

static void Prints(const WorldTick& t, const VisualSettings& v) {
    bool match = t.state == kStateInGame;
    for (const Seen& p : *t.seen) {
        Step& s = g_steps[p.who];
        float dx = p.ax - s.x, dy = p.ay - s.y, d = sqrtf(dx * dx + dy * dy);
        bool jumped = t.now - s.seen > 0.25 || d > 0.8f;     // was out of sight, came out of a vent or was moved: no line in between
        s.x = p.ax; s.y = p.ay; s.seen = t.now;
        if (p.ghost || p.alpha < 0.9f || jumped) { s.went = 0; continue; }
        if (d < 0.0005f) continue;
        s.went += d;
        if (s.went < 0.21f) continue;
        s.went = 0; s.left = !s.left;
        dx /= d; dy /= d;
        float side = s.left ? 0.075f : -0.075f, x = p.ax - dy * side, y = p.ay - 0.315f + dx * side * 0.7f;
        int c = CellAt(x, y);
        if (c < 0 || S.thick.empty() || S.thick[c] < 0.62f) continue;
        // Fair play: during a match other people's prints fade almost at once and exist only while those people are in plain sight anyway.
        g_prints.push_back({ x, y, dx, dy, t.now, !match || p.self ? (float)v.printLife : 1.5f, s.left });
        if (g_prints.size() > 900) g_prints.erase(g_prints.begin(), g_prints.begin() + 100);
    }
    for (auto i = g_steps.begin(); i != g_steps.end();) if (t.now - i->second.seen > 5) i = g_steps.erase(i); else ++i;
    g_prints.erase(std::remove_if(g_prints.begin(), g_prints.end(), [&](const Print& p) { return t.now - p.born >= p.life || p.born > t.now; }), g_prints.end());
}
static void PrintShape(double now, float ox, float oy, int deep) {
    g_pts.clear();
    for (const Print& p : g_prints) {
        float age = (float)(now - p.born), q = age / p.life, a = (0.55f + 0.45f * deep / 100.f) * (1 - Ease(0.55f, 1, q)) * Ease(0, 0.06f, age + 0.03f), size = 0.125f * (1 - 0.12f * q);
        unsigned c = Pack(kWhite, a);
        auto put = [&](float u, float w) {   // u across the foot, w from the toe to the heel; the floor is seen at an angle, so it is flatter upwards
            float s = (u - 0.5f) * 2 * size * 0.92f * (p.left ? 1.f : -1.f), f = (0.5f - w) * 2 * size;
            Point o; o.x = p.x + p.dx * f + p.dy * s - ox; o.y = p.y + (p.dy * f - p.dx * s) * 0.80f - oy; o.u = TileU(tFoot, u); o.v = TileV(tFoot, w); o.c = c; return o;
        };
        Point a0 = put(0, 0), b0 = put(1, 0), c0 = put(1, 1), d0 = put(0, 1);
        for (const Point& o : { a0, b0, c0, a0, c0, d0 }) g_pts.push_back(o);
    }
}

static void Snow(const WorldTick& t, const VisualSettings& v, const Scene& out) {
    if (!v.mapSnow || !t.place) { if (S.place) SnowOff(); return; }
    if (t.place != S.place) Place(t.place);
    if (!S.known) return;
    const Seen* me = nullptr;
    for (const Seen& p : *t.seen) if (p.who && p.self && (!me || p.alpha > me->alpha)) me = &p;
    if (me && !me->ghost) {   // doors and lifts open new places: the fill goes on from wherever the player stands
        int c = CellAt(me->ax, me->ay - 0.28f);
        if (c >= 0 && !S.cell[c]) Mark(c);
    }
    Spread(300);
    if (S.count && ((S.dirty && t.now - S.built > 0.2) || S.deep != v.mapSnowDeep)) {
        S.built = t.now; S.dirty = false; S.deep = v.mapSnowDeep;
        SnowShape(S.deep);
        if (S.sheet.Make(9, g_snowPaint.o, nullptr)) { S.sheet.Fill(g_pts, kSide * kCell); S.sheet.At({ 0, 0, S.depth }); }   // 9 = the layer of the map itself
    }
    S.sheet.Show(t.meetsWorld && S.sheet.filled);
    if (v.prints && t.meetsWorld) Prints(t, v); else if (!v.prints) g_prints.clear();
    bool any = !g_prints.empty() && t.meetsWorld;
    if (any && S.prints.Make(9, g_paint.o, nullptr)) {
        PrintShape(t.now, out.view.camX, out.view.camY, S.deep);
        S.prints.Fill(g_pts, 40);
        S.prints.At({ out.view.camX, out.view.camY, S.depth - 0.002f });
    }
    S.prints.Show(any);
}

void WorldFrame(const WorldTick& t, const VisualSettings& v, Scene& out) {
    out.solid = false; g_skinned.clear(); g_rested.clear();
    if (!g_ok) return;
    if (!Shop()) { static bool told; if (!told) { told = true; Log("world: textures or materials could not be made, the overlay draws the wardrobe"); } g_ok = false; WorldClear(); return; }
    out.solid = true;
    Acts(t, v.skin, v.scale / 100.f);
    if (out.view.ppu < 1) return;
    static Obj* place; if (place != t.place) { place = t.place; g_acting.clear(); }
    Dresses(t, v.skin, out);
    Snow(t, v, out);
}
void WorldClear() {
    for (auto& d : g_dress) { d.second.back.Free(); d.second.front.Free(); d.second.skin.Free(); }
    for (auto& d : g_stage) d.second.sheet.Free();
    g_stage.clear(); g_rested.clear();
    g_dress.clear(); g_trails.Free(); SnowOff(); g_acting.clear(); g_skinned.clear();
    Drop(g_skin.paint); Drop(g_skin.sheet); g_skin.kind = 0;
    Drop(g_paint); Drop(g_snowPaint); Drop(g_atlas); Drop(g_snow);
    for (Held* h : { &g_pool.v, &g_pool.u, &g_pool.c, &g_pool.i }) { if (h->h) il2cpp_gchandle_free(h->h); *h = Held(); }
    g_pool.cap = 0;
}
