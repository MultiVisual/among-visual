// Reads what the game is showing right now. No game code is patched and no game value is changed,
// except two camera settings that are remembered and always put back.
//
// world.cpp adds temporary objects of our own to the scene and destroys them again.
// Fairness: a player is reported only while the game really draws them for the local player.
// Hidden, vented, dead (for the living), shadowed, too distant and camouflaged players are never reported.
#include "cosmetics.h"
#include "engine.h"
#include "world.h"
#include "skin.h"
#include "net_crypto.h"
#include <algorithm>
#include <cmath>
#include <algorithm>
#include <map>

struct V3 { float x, y, z; };
struct Vec2 { float x, y; };
struct Bounds { V3 mid, half; };
struct Rgba { float r, g, b, a; };

const char* const kIcalls[] = {
    "UnityEngine.Camera::get_main", "UnityEngine.Camera::WorldToScreenPoint_Injected",
    "UnityEngine.Camera::get_orthographicSize", "UnityEngine.Camera::set_orthographicSize",
    "UnityEngine.Component::get_transform", "UnityEngine.Component::get_gameObject", "UnityEngine.GameObject::get_activeInHierarchy",
    "UnityEngine.Transform::get_position_Injected", "UnityEngine.Transform::get_lossyScale_Injected",
    "UnityEngine.Renderer::get_enabled", "UnityEngine.Renderer::get_isVisible", "UnityEngine.Renderer::get_bounds_Injected",
    "UnityEngine.SpriteRenderer::get_color_Injected", "UnityEngine.Screen::get_height",
    "UnityEngine.Behaviour::get_enabled", "UnityEngine.Behaviour::set_enabled",
    "UnityEngine.Renderer::set_forceRenderingOff",
    "UnityEngine.Renderer::get_localBounds_Injected", "UnityEngine.SpriteRenderer::get_flipX",
};
const int kIcallCount = sizeof kIcalls / sizeof *kIcalls;

static struct {
    Obj* (*camMain)(); void (*toScreen)(Obj*, V3*, int, V3*); float (*getOrtho)(Obj*); void (*setOrtho)(Obj*, float);
    Obj* (*transform)(Obj*); Obj* (*object)(Obj*); bool (*active)(Obj*);
    void (*position)(Obj*, V3*); void (*lossy)(Obj*, V3*);
    bool (*drawn)(Obj*); bool (*visible)(Obj*); void (*bounds)(Obj*, Bounds*);
    void (*color)(Obj*, Rgba*); int (*screenH)(); bool (*isOn)(Obj*); void (*setOn)(Obj*, bool);
    void (*rest)(Obj*, bool); void (*own)(Obj*, Bounds*); bool (*flip)(Obj*);
} U;

static struct {
    // players
    Field *local, *all;
    size_t cosmetics, outfitType, inVent, shifting, data, lightSource, notReal, playerId;
    Method *getData, *getVisible, *getAlpha, *shownAs, *mixup, *flashlight;
    size_t nameText, bodySprite, nameVisible, spriteOf, hat, visor, skin, hatFront, hatBack, visorImage, skinImage;
    size_t physics, anims, killTimer; Method* venting;   // what the skins act out
    Method *flipX, *layerVisible;
    size_t clientId, gone, dead, infoPlayer;
    // cutscenes
    Method *spawning, *myOutfit, *poolColor, *cachedColor, *inside, *findAll; size_t onLadder, role, petHand, petHandPic, handHat, guideHand, guideParts;
    size_t poolLayer, poolHands, poolOther, introMe, exiled, exileData, exileWho, victim, caller, callerClassic, corpse, corpsePics, outfitColor, cachedDead;
    Class *guide, *killShow, *callShow, *endShow, *pool, *deadBody;
    // session
    Field* client; size_t mode, gameId, myClient, gameState;
    Method* codeName;
    // walls and light
    Field *shadowMask, *solidMask; Method* between; size_t viewDistance;
    size_t spores, sporeMask, sporeCloud;
    // screens above the world
    Field *meeting, *minigame, *map, *exile, *intro, *ship, *lobby, *wardrobe, *lobbySettings, *friends, *hud;
    Method *mapOpen, *friendsOpen, *chatOpen, *optionsOpen, *killOpen;
    size_t uiCamera, chat, options, killOverlay, fullScreen, introShown;
    // end of the match
    Field* winners; size_t isYou;
} G;

static bool g_acts, g_solid, g_symbols, g_people, g_walls, g_screens, g_codes, g_wins, g_zoomOk, g_photoOk;

bool EngineSymbols(HMODULE game) {
    memset(&G, 0, sizeof G);
    g_missing = 0;
    if (!ApiLoad(game)) return false;
    Class *pc = FindClass("", "PlayerControl"), *cl = FindClass("", "CosmeticsLayer"), *bs = FindClass("", "PlayerBodySprite"), *info = FindClass("", "NetworkedPlayerInfo");
    Class *net = FindClass("InnerNet", "InnerNetClient"), *client = FindClass("", "AmongUsClient");

    G.local = FindField(pc, "PlayerControl", "LocalPlayer");
    G.all = FindField(pc, "PlayerControl", "AllPlayerControls");
    G.cosmetics = Off(pc, "PlayerControl", "cosmetics");
    G.outfitType = Off(pc, "PlayerControl", "<CurrentOutfitType>k__BackingField");
    G.inVent = Off(pc, "PlayerControl", "inVent");
    G.shifting = Off(pc, "PlayerControl", "shapeshifting");
    G.data = Off(pc, "PlayerControl", "CachedPlayerData");
    G.lightSource = Off(pc, "PlayerControl", "lightSource");
    G.notReal = Off(pc, "PlayerControl", "notRealPlayer");
    G.playerId = Off(pc, "PlayerControl", "PlayerId");
    G.getData = FindMethod(pc, "PlayerControl", "get_Data");
    G.getVisible = FindMethod(pc, "PlayerControl", "get_Visible");
    G.getAlpha = FindMethod(pc, "PlayerControl", "get_CalculatedAlpha");
    G.shownAs = FindMethod(pc, "PlayerControl", "ShapeshiftedPlayerID");
    G.mixup = FindMethod(pc, "PlayerControl", "IsMushroomMixupActive");
    G.flashlight = FindMethod(pc, "PlayerControl", "IsFlashlightEnabled");
    G.physics = Off(pc, "PlayerControl", "MyPhysics"); G.killTimer = Off(pc, "PlayerControl", "killTimer");
    G.anims = Off(FindClass("", "PlayerPhysics"), "PlayerPhysics", "Animations");
    G.venting = FindMethod(FindClass("", "PlayerAnimations"), "PlayerAnimations", "IsPlayingEnterVentAnimation");
    G.nameText = Off(cl, "CosmeticsLayer", "nameText");
    G.bodySprite = Off(cl, "CosmeticsLayer", "currentBodySprite");
    G.hat = Off(cl, "CosmeticsLayer", "hat"); G.visor = Off(cl, "CosmeticsLayer", "visor"); G.skin = Off(cl, "CosmeticsLayer", "skin");
    Class* hat = FindClass("", "HatParent");
    G.hatFront = Off(hat, "HatParent", "FrontLayer"); G.hatBack = Off(hat, "HatParent", "BackLayer");
    G.visorImage = Off(FindClass("", "VisorLayer"), "VisorLayer", "Image"); G.skinImage = Off(FindClass("", "SkinLayer"), "SkinLayer", "layer");
    G.nameVisible = Off(cl, "CosmeticsLayer", "isNameVisible");
    G.flipX = FindMethod(cl, "CosmeticsLayer", "get_FlipX");
    G.layerVisible = FindMethod(cl, "CosmeticsLayer", "get_Visible");
    G.spriteOf = Off(bs, "PlayerBodySprite", "BodySprite");
    G.infoPlayer = Off(info, "NetworkedPlayerInfo", "PlayerId");
    G.clientId = Off(info, "NetworkedPlayerInfo", "ClientId");
    G.gone = Off(info, "NetworkedPlayerInfo", "Disconnected");
    G.dead = Off(info, "NetworkedPlayerInfo", "IsDead");
    g_people = G.local && G.all && G.cosmetics && G.outfitType && G.inVent && G.shifting && G.data && G.notReal && G.playerId && G.getData && G.getVisible && G.getAlpha &&
        G.shownAs && G.mixup && G.bodySprite && G.flipX && G.layerVisible && G.spriteOf && G.infoPlayer && G.clientId && G.gone && G.dead;

    // A skin in the cutscenes. Without these it simply stays out of them
    {
        int before = g_missing;
        G.spawning = FindMethod(FindClass("", "PlayerAnimations"), "PlayerAnimations", "IsPlayingSpawnAnimation"); G.onLadder = Off(pc, "PlayerControl", "onLadder");
        G.role = Off(info, "NetworkedPlayerInfo", "Role"); G.guide = FindClass("", "SpiritGuideRole");
        G.guideHand = Off(G.guide, "SpiritGuideRole", "cameraHandSpriteRenderer"); G.guideParts = Off(G.guide, "SpiritGuideRole", "cameraPartsRenderer");
        G.petHand = Off(bs, "PlayerBodySprite", "PettingHand"); G.handHat = Off(bs, "PlayerBodySprite", "HandHat"); G.petHandPic = Off(FindClass("", "PlayerPettingHand"), "PlayerPettingHand", "HandSprite");
        G.myOutfit = FindMethod(info, "NetworkedPlayerInfo", "get_DefaultOutfit");
        G.pool = FindClass("", "PoolablePlayer"); G.poolColor = FindMethod(G.pool, "PoolablePlayer", "get_ColorId");
        G.poolLayer = Off(G.pool, "PoolablePlayer", "cosmetics"); G.poolHands = Off(G.pool, "PoolablePlayer", "Hands"); G.poolOther = Off(G.pool, "PoolablePlayer", "OtherBodySprites");
        G.introMe = Off(FindClass("", "IntroCutscene"), "IntroCutscene", "ourCrewmate");
        Class* exile = FindClass("", "ExileController"); G.exiled = Off(exile, "ExileController", "Player"); G.exileData = Off(exile, "ExileController", "initData");
        G.killShow = FindClass("", "OverlayKillAnimation"); G.victim = Off(G.killShow, "OverlayKillAnimation", "victimParts");
        G.callShow = FindClass("", "MeetingCalledAnimation"); G.caller = Off(G.callShow, "MeetingCalledAnimation", "playerParts"); G.callerClassic = Off(G.callShow, "MeetingCalledAnimation", "classicPlayerParts");
        G.endShow = FindClass("", "EndGameManager"); G.deadBody = FindClass("", "DeadBody"); G.corpse = Off(G.deadBody, "DeadBody", "ParentId"); G.corpsePics = Off(G.deadBody, "DeadBody", "bodyRenderers");
        Class* cached = FindClass("", "CachedPlayerData"); G.cachedColor = FindMethod(cached, "CachedPlayerData", "get_ColorId"); G.cachedDead = Off(cached, "CachedPlayerData", "IsDead");
        G.inside = FindMethod(FindClass("UnityEngine", "GameObject"), "GameObject", "GetComponentsInChildren", { "System.Type" });
        G.findAll = FindMethod(FindClass("UnityEngine", "Object"), "Object", "FindObjectsOfType", { "System.Type" });
        G.outfitColor = NestedOff(info, "PlayerOutfit", "ColorId"); G.exileWho = NestedOff(exile, "InitProperties", "networkedPlayer");
        g_acts = g_missing == before;
    }

    G.client = FindField(client, "AmongUsClient", "Instance");
    G.mode = Off(net, "InnerNetClient", "NetworkMode");
    G.gameId = Off(net, "InnerNetClient", "GameId");
    G.myClient = Off(net, "InnerNetClient", "ClientId");
    G.gameState = Off(net, "InnerNetClient", "GameState");
    G.codeName = FindMethod(FindClass("InnerNet", "GameCode"), "GameCode", "IntToGameName", { "System.Int32" });
    bool session = G.client && G.mode && G.gameState;
    g_codes = session && G.gameId && G.codeName && g_people;

    Class* light = FindClass("", "LightSource");
    G.shadowMask = FindField(FindClass("", "Constants"), "Constants", "ShadowMask");
    G.solidMask = FindField(FindClass("", "Constants"), "Constants", "ShipAndObjectsMask");
    G.between = FindMethod(FindClass("", "PhysicsHelpers"), "PhysicsHelpers", "AnythingBetween", { "UnityEngine.Vector2", "UnityEngine.Vector2", "System.Int32", "System.Boolean" });
    G.viewDistance = Off(light, "LightSource", "viewDistance");
    G.spores = Off(FindClass("", "FungleShipStatus"), "FungleShipStatus", "sporeMushrooms");
    Class* mush = FindClass("", "Mushroom");
    G.sporeMask = Off(mush, "Mushroom", "sporeMask");
    G.sporeCloud = Off(mush, "Mushroom", "spores");
    g_walls = G.lightSource && G.shadowMask && G.between && G.viewDistance && G.flashlight && G.spores && G.sporeMask && G.sporeCloud;

    auto single = [](const char* name) { return FindField(FindClass("", name), name, "Instance"); };
    G.meeting = single("MeetingHud"); G.minigame = single("Minigame"); G.exile = single("ExileController"); G.intro = single("IntroCutscene");
    G.ship = single("ShipStatus"); G.lobby = single("LobbyBehaviour"); G.wardrobe = single("PlayerCustomizationMenu"); G.lobbySettings = single("GameSettingMenu");
    Class *map = FindClass("", "MapBehaviour"), *friends = FindClass("", "FriendsListUI"), *hud = FindClass("", "HudManager");
    G.map = FindField(map, "MapBehaviour", "Instance"); G.mapOpen = FindMethod(map, "MapBehaviour", "get_IsOpen");
    G.friends = FindField(friends, "FriendsListUI", "Instance"); G.friendsOpen = FindMethod(friends, "FriendsListUI", "get_IsOpen");
    G.hud = FindField(hud ? il2cpp_class_get_parent(hud) : nullptr, "DestroyableSingleton<HudManager>", "_instance");
    G.uiCamera = Off(hud, "HudManager", "UICamera"); G.chat = Off(hud, "HudManager", "Chat"); G.options = Off(hud, "HudManager", "GameMenu");
    G.killOverlay = Off(hud, "HudManager", "KillOverlay"); G.fullScreen = Off(hud, "HudManager", "FullScreen");
    G.introShown = Off(hud, "HudManager", "<IsIntroDisplayed>k__BackingField");
    G.chatOpen = FindMethod(FindClass("", "ChatController"), "ChatController", "get_IsOpenOrOpening");
    G.optionsOpen = FindMethod(FindClass("", "OptionsMenuBehaviour"), "OptionsMenuBehaviour", "get_IsOpen");
    G.killOpen = FindMethod(FindClass("", "KillOverlay"), "KillOverlay", "get_IsOpen");
    g_screens = G.meeting && G.minigame && G.exile && G.intro && G.ship && G.lobby && G.map && G.mapOpen && G.hud && G.chat && G.chatOpen && G.options && G.optionsOpen && G.killOverlay && G.killOpen;

    G.winners = FindField(FindClass("", "EndGameResult"), "EndGameResult", "CachedWinners");
    G.isYou = Off(FindClass("", "CachedPlayerData"), "CachedPlayerData", "IsYou");
    g_wins = G.winners && G.isYou;
    g_symbols = session;
    g_solid = WorldSymbols() && G.hat && G.visor && G.skin && G.hatFront && G.hatBack && G.visorImage && G.skinImage;
    return session;
}

std::vector<Feature> EngineFeatures() {
    return { { L"образы на персонажах", g_people && g_screens }, { L"образы в матче", g_people && g_screens && g_walls }, { L"глубина и снег на карте", g_solid && G.solidMask && G.between }, { L"скин в катсценах", g_acts && g_solid && G.winners }, { L"обмен с друзьями", g_codes },
             { L"зум в лобби", g_zoomOk }, { L"скрытие интерфейса игры", g_photoOk }, { L"салют за победу", g_wins } };
}

template <class F> static bool Native(F& f, int i) {
    f = (F)il2cpp_resolve_icall(kIcalls[i]);
    if (!f) Found("icall", kIcalls[i], false);
    return f != nullptr;
}

bool EngineInit(HMODULE game) {
    if (!EngineSymbols(game)) return false;
    bool world = true, body = true;
    world &= Native(U.camMain, 0); world &= Native(U.toScreen, 1);
    bool ortho = Native(U.getOrtho, 2); ortho &= Native(U.setOrtho, 3);
    world &= Native(U.transform, 4); world &= Native(U.object, 5); world &= Native(U.active, 6);
    world &= Native(U.position, 7); world &= Native(U.lossy, 8);
    body &= Native(U.drawn, 9); body &= Native(U.visible, 10); body &= Native(U.bounds, 11);
    bool tint = Native(U.color, 12); world &= Native(U.screenH, 13);
    bool sw = Native(U.isOn, 14); sw &= Native(U.setOn, 15);
    if (!Native(U.rest, 16)) U.rest = nullptr;
    g_acts &= Native(U.own, 17); g_acts &= Native(U.flip, 18);
    g_people &= world && body; g_screens &= tint;
    g_zoomOk = world && ortho && G.lobby && G.ship;
    g_photoOk = sw && G.hud && G.uiCamera && G.meeting;
    Log("engine ready, %d symbols missing", g_missing);
    for (const Feature& f : EngineFeatures()) if (!f.ok) {   // the log is UTF-8
        char b[128] = ""; WideCharToMultiByte(CP_UTF8, 0, f.name, -1, b, sizeof b, nullptr, nullptr);
        Log("feature is off: %s", b);
    }
    return true;
}

// ---- Two camera values that are put back ----
static struct { Obj* cam; float orig, set; bool on; } g_zoom;
static void ZoomBack() {
    if (!g_zoom.on) return;
    g_zoom.on = false;
    Obj* cam = U.camMain();
    if (Alive(cam) && cam == g_zoom.cam && fabsf(U.getOrtho(cam) - g_zoom.set) < 0.001f) U.setOrtho(cam, g_zoom.orig);   // the game changed it itself: that is already right
}
static void Zoom(Obj* cam, float percent) {
    float now = U.getOrtho(cam);
    if (!g_zoom.on || g_zoom.cam != cam || fabsf(now - g_zoom.set) > 0.001f) { g_zoom.cam = cam; g_zoom.orig = now; g_zoom.on = true; }
    g_zoom.set = g_zoom.orig * 100 / percent;
    U.setOrtho(cam, g_zoom.set);
    g_zoom.set = U.getOrtho(cam);
}
static Obj* g_uiHidden;
static Obj* Hud() { Obj* h = StaticObj(G.hud); return Alive(h) ? h : nullptr; }
static void UiCamera(bool hide) {
    if (!g_photoOk) return;
    Obj* hud = Hud(); Obj* cam = hud ? AliveAt(hud, G.uiCamera) : nullptr;
    if (hide && cam && !g_uiHidden && U.isOn(cam)) { U.setOn(cam, false); g_uiHidden = cam; }
    if (!hide && g_uiHidden) { if (cam == g_uiHidden) U.setOn(cam, true); g_uiHidden = nullptr; }
}

// ---- The game's own pictures under a skin: Unity simply skips them. Nothing the game reads is changed, and they always come back ----
struct Resting { Obj* o; unsigned h; bool keep; };
static std::vector<Resting> g_rest;
static bool Rests(Obj* o) { for (const Resting& r : g_rest) if (r.o == o) return true; return false; }
static void Rest(const std::vector<Seen>& seen, const std::vector<void*>& who, const std::vector<void*>& more) {
    for (Resting& r : g_rest) r.keep = false;
    auto put = [](void* p) {
        Obj* o = (Obj*)p; if (!U.rest || !Alive(o)) return;
        auto i = std::find_if(g_rest.begin(), g_rest.end(), [&](const Resting& r) { return r.o == o; });
        if (i != g_rest.end()) { i->keep = true; return; }
        U.rest(o, true); g_rest.push_back({ o, il2cpp_gchandle_new(o, true), true });
    };
    for (const Seen& s : seen) {
        if (!U.rest || std::find(who.begin(), who.end(), s.who) == who.end()) continue;
        for (void* p : s.parts) put(p);
    }
    for (void* p : more) put(p);
    for (auto i = g_rest.begin(); i != g_rest.end();) {
        if (i->keep) { ++i; continue; }
        if (Alive(i->o)) U.rest(i->o, false);
        il2cpp_gchandle_free(i->h); i = g_rest.erase(i);
    }
}
static void ActsForget();
static volatile bool g_zoomAllowed;
bool EngineZoomAllowed() { return g_zoomAllowed; }

void EngineShutdown() {
    try { ActsForget(); } catch (...) {}
    try { Rest({}, {}, {}); } catch (...) { Log("clean-up: pictures failed"); }
    try { WorldClear(); } catch (...) { Log("clean-up: world failed"); }
    try { if (g_zoomOk) ZoomBack(); } catch (...) { Log("clean-up: zoom failed"); }
    try { UiCamera(false); } catch (...) { Log("clean-up: UI camera failed"); }
    g_zoomAllowed = false;
}

// ---- Reading a frame ----
bool EngineBlocked(float ax, float ay, float bx, float by) {
    static int mask; if (!mask) il2cpp_field_static_get_value(G.solidMask, &mask);
    Vec2 a{ ax, ay }, b{ bx, by }; bool triggers = false;
    void* args[] = { &a, &b, &mask, &triggers };
    return Unbox<bool>(Invoke(G.between, nullptr, args), true);
}
static bool On(Field* f) { return Alive(StaticObj(f)); }
static bool Ask(Method* m, Obj* o) { return Alive(o) && Unbox<bool>(Invoke(m, o), false); }

static int StateNow(Obj* client) {
    if (!Alive(client)) return kStateMenu;
    int mode = At<int>(client, G.mode), st = At<int>(client, G.gameState);
    if (mode == 2) return On(G.ship) ? kStateFreeplay : kStateMenu;
    if (st == 3) return kStateEnded;
    if (st == 2) return On(G.meeting) || On(G.exile) ? kStateMeeting : kStateInGame;
    if (st == 1 && On(G.lobby)) return kStateLobby;
    return kStateMenu;
}

static bool SomethingAbove() {   // any full-screen or large window of the game: nothing may be drawn over it
    if (On(G.meeting) || On(G.minigame) || On(G.exile) || On(G.intro) || On(G.wardrobe) || On(G.lobbySettings)) return true;
    if (Ask(G.mapOpen, StaticObj(G.map)) || Ask(G.friendsOpen, StaticObj(G.friends))) return true;
    Obj* hud = Hud();
    if (!hud) return true;
    if (G.introShown && At<bool>(hud, G.introShown)) return true;
    if (Ask(G.chatOpen, At<Obj*>(hud, G.chat)) || Ask(G.optionsOpen, At<Obj*>(hud, G.options)) || Ask(G.killOpen, At<Obj*>(hud, G.killOverlay))) return true;
    if (Obj* fs = AliveAt(hud, G.fullScreen)) {   // fades to black between scenes
        Rgba c{};
        if (U.drawn(fs) && U.active(U.object(fs))) { U.color(fs, &c); if (c.a > 0.6f) return true; }
    }
    return false;
}

static V3 Where(Obj* component) { V3 p{}; U.position(U.transform(component), &p); return p; }

static bool WallBetween(Vec2 a, Vec2 b) {
    int mask = 0; il2cpp_field_static_get_value(G.shadowMask, &mask);
    bool triggers = false;
    void* args[] = { &a, &b, &mask, &triggers };
    return Unbox<bool>(Invoke(G.between, nullptr, args), true);   // no answer counts as a wall
}

struct Cloud { float x, y, r; };
static std::vector<Cloud> Spores() {
    std::vector<Cloud> v;
    Obj* ship = StaticObj(G.ship);
    if (!Alive(ship)) return v;
    static Class* fungle; static bool looked;
    if (!looked) { looked = true; fungle = FindClass("", "FungleShipStatus"); }
    if (*(Class**)ship != fungle) return v;
    Obj* d = At<Obj*>(ship, G.spores);
    Obj* e = At<Obj*>(d, 0x18); int n = At<int>(d, 0x20);
    for (int i = 0; e && i < n && i < *(int*)((char*)e + 0x18); i++) {
        Obj* m = *(Obj**)((char*)e + 0x20 + (size_t)i * 24 + 16);   // hash, next, key, value
        if (!Alive(m)) continue;
        Obj *mask = AliveAt(m, G.sporeMask), *sp = AliveAt(m, G.sporeCloud);
        if (!mask || !sp || !U.active(mask)) continue;
        Bounds b{}; U.bounds(sp, &b);
        v.push_back({ b.mid.x, b.mid.y, (std::max)(b.half.x, b.half.y) });
    }
    return v;
}

static std::vector<Obj*> Items(Obj* array) {   // the living objects of a managed array
    std::vector<Obj*> v; int n = array ? *(int*)((char*)array + 0x18) : 0;
    for (int i = 0; i < n && i < 256; i++) { Obj* o = *(Obj**)((char*)array + 0x20 + (size_t)i * 8); if (Alive(o)) v.push_back(o); }
    return v;
}

static UINT64 Identity(Obj* info, bool online) {
    int client = At<int>(info, G.clientId, -1), id = At<BYTE>(info, G.infoPlayer);
    static std::map<int, UINT64> memo;   // the hash is needed for everybody every frame
    int key = online ? client : -1000 - id;
    auto i = memo.find(key);
    if (i != memo.end()) return i->second;
    if (memo.size() > 500) memo.clear();
    return memo[key] = PlayerPrint(online ? std::to_wstring(client) : L"seat " + std::to_wstring(id));
}
static Obj* InfoOf(Obj* pc) { Obj* d = AliveAt(pc, G.data); return d ? d : Invoke(G.getData, pc); }

static void ReadPlayers(Scene& out, bool world, RoomInfo& room, bool online, int state, const VisualSettings& v, std::vector<Seen>& seen) {
    Obj *list = StaticObj(G.all), *me = StaticObj(G.local);
    if (!list || !Alive(me)) return;
    Obj* myInfo = InfoOf(me);
    if (!Alive(myInfo)) return;
    bool meDead = At<bool>(myInfo, G.dead), match = state == kStateInGame;
    room.me = Identity(myInfo, online);
    int n = (std::min)(ListCount(list), 64);
    for (int i = 0; i < n; i++) {
        Obj* pc = ListItem(list, i);
        if (!Alive(pc) || pc == me) continue;
        Obj* info = InfoOf(pc);
        if (Alive(info) && !At<bool>(info, G.gone) && At<int>(info, G.clientId, -1) >= 0 && room.people.size() < 32) room.people.push_back(Identity(info, online));
    }
    if (!world) return;
    if (Unbox<bool>(Invoke(G.mixup, me), true)) return;   // everybody is camouflaged, so nobody may be recognised

    // What the local player can see during a match
    bool limited = match && !meDead, blind = false;
    float reach = 0;
    V3 eye = Where(me);
    std::vector<Cloud> clouds;
    if (limited) {
        Obj* light = AliveAt(me, G.lightSource);
        if (!g_walls || !light) blind = true;
        else { reach = At<float>(light, G.viewDistance); blind = Unbox<bool>(Invoke(G.flashlight, me), true); clouds = Spores(); }
    }

    for (int i = 0; i < n; i++) {
        Obj* pc = ListItem(list, i);
        if (!Alive(pc) || At<bool>(pc, G.inVent) || At<bool>(pc, G.shifting) || At<bool>(pc, G.notReal)) continue;
        Obj* info = InfoOf(pc);
        if (!Alive(info) || At<bool>(info, G.gone)) continue;
        bool self = pc == me, dead = At<bool>(info, G.dead);
        if (dead && !meDead) continue;                 // ghosts are never shown to the living
        if (!self && blind) continue;
        if (!Unbox<bool>(Invoke(G.getVisible, pc), false)) continue;
        Obj* layer = AliveAt(pc, G.cosmetics);
        if (!layer || !Unbox<bool>(Invoke(G.layerVisible, layer), false)) continue;
        Obj* holder = At<Obj*>(layer, G.bodySprite); Obj* sprite = holder ? AliveAt(holder, G.spriteOf) : nullptr;
        if (!sprite || !U.active(U.object(sprite)) || !U.drawn(sprite) || (!U.visible(sprite) && !Rests(sprite))) continue;
        Rgba c{ 1, 1, 1, 1 }; U.color(sprite, &c);
        float alpha = (std::min)(c.a, Unbox<float>(Invoke(G.getAlpha, pc), 0));
        if (dead) alpha *= 0.6f;
        if (alpha < 0.05f) continue;

        Bounds b{}; U.bounds(sprite, &b);
        V3 size{ 1, 1, 1 }; U.lossy(U.transform(sprite), &size);
        float unit = fabsf(size.y);
        if (unit < 0.01f || b.half.y <= 0) continue;
        if (!self && limited) {
            float dx = b.mid.x - eye.x, dy = b.mid.y - eye.y, d = sqrtf(dx * dx + dy * dy);
            if (d > reach * 0.95f) continue;
            alpha *= (std::min)(1.f, (reach * 0.95f - d) / (reach * 0.15f + 0.001f));
            // The whole body has to be in sight: cosmetics must not stick out from behind a corner.
            float w = b.half.y * 0.6f;
            Vec2 from{ eye.x, eye.y };
            if (WallBetween(from, { b.mid.x, b.mid.y }) || WallBetween(from, { b.mid.x - w, b.mid.y }) || WallBetween(from, { b.mid.x + w, b.mid.y }) ||
                WallBetween(from, { b.mid.x, b.mid.y + b.half.y * 0.8f })) continue;
            bool fog = false;
            for (const Cloud& q : clouds) { float cx = b.mid.x - q.x, cy = b.mid.y - q.y; fog |= cx * cx + cy * cy < q.r * q.r * 1.1f; }
            if (fog) continue;
        }

        // Whose clothes are on: a shapeshifter shows the wardrobe of the player they copy, exactly like the game does.
        Obj* shown = info;
        int outfit = At<int>(pc, G.outfitType);
        if (outfit == 1) {
            int target = Unbox<int>(Invoke(G.shownAs, pc), -1);
            shown = nullptr;
            for (int k = 0; k < n; k++) { Obj* q = ListItem(list, k); if (!Alive(q)) continue; Obj* qi = InfoOf(q); if (Alive(qi) && At<BYTE>(qi, G.infoPlayer) == target) shown = qi; }
        } else if (outfit != 0) continue;
        if (!shown) continue;

        Seen s;
        s.id = Identity(shown, online);
        s.self = shown == myInfo;
        V3 at = Where(pc);
        Place(s, out.view, at.x, at.y, b.mid.y, b.half.y, unit, (v.raise - 20) * 0.01f);
        s.dir = Unbox<bool>(Invoke(G.flipX, layer), false) ? -1.f : 1.f;
        s.alpha = alpha;
        s.who = pc; s.body = sprite; s.ghost = dead; s.ax = at.x; s.ay = at.y;
        s.zNear = s.zFar = Where(sprite).z;
        if (g_solid) {   // hat, visor and skin of the game lie a hair in front of the body or behind it
            Obj *hat = AliveAt(layer, G.hat), *visor = AliveAt(layer, G.visor), *skin = AliveAt(layer, G.skin);
            for (Obj* r : { hat ? AliveAt(hat, G.hatFront) : nullptr, hat ? AliveAt(hat, G.hatBack) : nullptr, visor ? AliveAt(visor, G.visorImage) : nullptr, skin ? AliveAt(skin, G.skinImage) : nullptr })
                if (r) { float z = Where(r).z; if (fabsf(z - at.z) < 0.02f) { s.zNear = (std::min)(s.zNear, z); s.zFar = (std::max)(s.zFar, z); } }
        }
        if (s.self) {
            Obj *hat = AliveAt(layer, G.hat), *visor = AliveAt(layer, G.visor), *skin = AliveAt(layer, G.skin);
            int k = 0; auto put = [&](Obj* o) { if (o && k < 16) s.parts[k++] = o; };
            put(sprite);
            if (hat) { put(AliveAt(hat, G.hatFront)); put(AliveAt(hat, G.hatBack)); }
            if (visor) put(AliveAt(visor, G.visorImage));
            if (skin) put(AliveAt(skin, G.skinImage));
            if (g_acts) {
                if (Obj* hand = AliveAt(holder, G.petHand)) put(AliveAt(hand, G.petHandPic));
                put(AliveAt(holder, G.handHat));
                Obj* role = pc == me ? AliveAt(info, G.role) : nullptr;
                if (role && *(Class**)role == G.guide) { put(AliveAt(role, G.guideHand)); for (Obj* o : Items(At<Obj*>(role, G.guideParts))) put(o); }   // the camera floats where the small hand of the crewmate was
                s.climbing = At<bool>(pc, G.onLadder);
            }
            Obj* ph = AliveAt(pc, G.physics); Obj* an = ph && G.anims ? At<Obj*>(ph, G.anims) : nullptr;
            if (an && G.venting) s.venting = Unbox<bool>(Invoke(G.venting, an), false);
            if (an && g_acts && state == kStateLobby) s.landing = Unbox<bool>(Invoke(G.spawning, an), false);
            if (pc == me && G.killTimer) s.killTimer = (std::max)(0.f, At<float>(pc, G.killTimer));
        }
        if (Obj* name = AliveAt(layer, G.nameText)) {
            s.named = (!G.nameVisible || At<bool>(layer, G.nameVisible)) && U.active(U.object(name));
            V3 q = Where(name);
            s.nx = out.view.px(q.x); s.ny = out.view.py(q.y);
        }
        seen.push_back(s);
    }
}

// ---- Cutscenes: only the figure of the local player, and only where the game shows it anyway. Nobody else's role or fate can be read from it ----
static Obj* TypeOf(Class* k) { return il2cpp_type_get_object(il2cpp_class_get_type(k)); }
static std::vector<Obj*> Inside(Obj* component, Class* k) { void* args[] = { TypeOf(k) }; return Items(Invoke(G.inside, U.object(component), args)); }
struct Kept { Obj* o; unsigned h; };
static std::vector<Kept> g_found; static ULONGLONG g_lookAt;   // things that have to be searched for: the results screen and my own body
static void ActsForget() { for (Kept& f : g_found) il2cpp_gchandle_free(f.h); g_found.clear(); g_lookAt = 0; }
static void Search(Class* k) {
    ULONGLONG now = GetTickCount64(); if (now < g_lookAt) return;
    ActsForget(); g_lookAt = now + 400;
    void* args[] = { TypeOf(k) };
    for (Obj* o : Items(Invoke(G.findAll, nullptr, args))) g_found.push_back({ o, il2cpp_gchandle_new(o, true) });
}

static bool Measure(Act& a, bool trust) {   // trust: the picture is a standing character, its size can be used
    if (!Alive(a.body) || !U.active(U.object(a.body)) || !U.drawn(a.body)) return false;
    Bounds b{}; U.own(a.body, &b);
    const float usual = kBodyHeight / 0.35f;
    float tall = b.half.y * 2; if (tall < 0.01f) return false;
    a.h = trust ? tall : usual; a.x = b.mid.x;
    a.feet = trust || tall < usual * 1.4f ? b.mid.y - b.half.y : b.mid.y - usual / 2;
    a.left = U.flip(a.body);
    Rgba c{ 1, 1, 1, 1 }; U.color(a.body, &c); a.alpha = c.a;
    return true;
}
static void Figure(std::vector<Act>& out, Obj* pool, int color, int clip, float delay = 0) {
    if (!Alive(pool) || (color >= 0 && Unbox<int>(Invoke(G.poolColor, pool), -1) != color)) return;
    Obj* layer = AliveAt(pool, G.poolLayer); Obj* holder = layer ? At<Obj*>(layer, G.bodySprite) : nullptr;
    Act a; a.body = holder ? AliveAt(holder, G.spriteOf) : nullptr; a.clip = clip; a.delay = delay;
    if (!a.body || !Measure(a, delay <= 0)) return;
    auto put = [&](Obj* o) { if (o) a.parts.push_back(o); };
    put(a.body);
    if (Obj* hat = AliveAt(layer, G.hat)) { put(AliveAt(hat, G.hatFront)); put(AliveAt(hat, G.hatBack)); }
    if (Obj* visor = AliveAt(layer, G.visor)) put(AliveAt(visor, G.visorImage));
    if (Obj* skin = AliveAt(layer, G.skin)) put(AliveAt(skin, G.skinImage));
    for (size_t list : { G.poolHands, G.poolOther }) for (Obj* o : Items(At<Obj*>(pool, list))) put(o);
    out.push_back(std::move(a));
}
static void ReadActs(int state, std::vector<Act>& out) {
    static int was = -1; if (was != state) { was = state; ActsForget(); }
    if (state == kStateEnded) {
        Obj *win = StaticObj(G.winners), *mine = nullptr;
        for (int i = 0; i < ListCount(win) && i < 32; i++) if (At<bool>(ListItem(win, i), G.isYou)) { mine = ListItem(win, i); break; }
        if (!mine) return;                     // the losers are not on the picture
        int color = Unbox<int>(Invoke(G.cachedColor, mine), -1); if (color < 0) return;
        Search(G.endShow);
        for (Kept& f : g_found) if (Alive(f.o)) for (Obj* p : Inside(f.o, G.pool)) { Figure(out, p, color, At<bool>(mine, G.cachedDead) ? cGhost : cWin); if (!out.empty()) return; }
        return;
    }
    if (state != kStateInGame && state != kStateMeeting && state != kStateFreeplay) return;
    Obj* me = StaticObj(G.local); Obj* info = Alive(me) ? InfoOf(me) : nullptr;
    if (!Alive(info)) return;
    Obj* outfit = Invoke(G.myOutfit, info); int color = At<int>(outfit, G.outfitColor, -1);
    if (color < 0) return;
    if (Obj* intro = StaticObj(G.intro); Alive(intro)) Figure(out, AliveAt(intro, G.introMe), color, cIdle);
    if (Obj* exile = StaticObj(G.exile); Alive(exile)) { Obj* data = At<Obj*>(exile, G.exileData); if (data && At<Obj*>(data, G.exileWho) == info) Figure(out, AliveAt(exile, G.exiled), -1, cFly); }
    Obj *hud = Hud(), *over = hud ? AliveAt(hud, G.killOverlay) : nullptr;
    if (over && Ask(G.killOpen, over)) {
        for (Obj* k : Inside(over, G.killShow)) Figure(out, AliveAt(k, G.victim), color, cDeath, 0.7f);   // this one is shown to the victim only
        for (Obj* k : Inside(over, G.callShow)) for (size_t who : { G.caller, G.callerClassic }) Figure(out, AliveAt(k, who), color, cIdle);
    }
    if (At<bool>(info, G.dead) && state != kStateMeeting) {
        Search(G.deadBody);
        BYTE id = At<BYTE>(me, G.playerId);
        for (Kept& f : g_found) if (Alive(f.o) && At<BYTE>(f.o, G.corpse) == id) {
            Act a; a.parts = Items(At<Obj*>(f.o, G.corpsePics)); a.clip = cDeath; a.still = true;
            if (a.parts.empty()) continue;
            a.body = a.parts[0];
            if (Measure(a, false)) out.push_back(std::move(a));
        }
    }
}

void EngineFrame(const EngineWish& w, Scene& out, RoomInfo& room) {
    static int last = kStateMenu; static ULONGLONG endedAt, celebrate; static RoomInfo kept;
    Obj* client = StaticObj(G.client);
    out.state = StateNow(client);
    out.photo = w.photo;
    ULONGLONG now = GetTickCount64();

    // Zoom only where nobody competes
    Obj* cam = g_zoomOk || g_people ? U.camMain() : nullptr;
    if (!Alive(cam)) cam = nullptr;
    g_zoomAllowed = g_zoomOk && (out.state == kStateLobby || out.state == kStateFreeplay);
    if (g_zoomOk) { if (g_zoomAllowed && cam && w.v.zoomOn && w.v.zoom != 100) Zoom(cam, (float)w.v.zoom); else ZoomBack(); }
    UiCamera(w.photo && w.v.photoGameHud && out.state != kStateMeeting && out.state != kStateMenu);

    if (cam) {
        V3 c = Where(cam), a{ c.x, c.y, 0 }, b{ c.x + 1, c.y, 0 }, sa{}, sb{};
        U.toScreen(cam, &a, 2, &sa); U.toScreen(cam, &b, 2, &sb);   // 2 = the single, not stereoscopic, eye
        out.view.camX = c.x; out.view.camY = c.y; out.view.ppu = sb.x - sa.x; out.view.sx = sa.x; out.view.sy = U.screenH() - sa.y;
    }
    out.worldVisible = g_people && g_screens && cam && out.view.ppu > 1 && (out.state == kStateLobby || out.state == kStateFreeplay || out.state == kStateInGame) && !SomethingAbove();

    // Drawn by the game itself, the wardrobe may stay while a window is open: the window simply covers it.
    bool above = g_screens && (On(G.meeting) || On(G.exile) || On(G.intro));
    bool world = out.worldVisible || (g_solid && WorldReady() && g_people && g_screens && cam && out.view.ppu > 1 && !above && (out.state == kStateLobby || out.state == kStateFreeplay || out.state == kStateInGame));
    static std::vector<Seen> seen;
    seen.clear();
    bool online = Alive(client) && At<int>(client, G.mode) == 1;
    room = RoomInfo();
    if (g_people && out.state != kStateMenu && out.state != kStateEnded) {
        ReadPlayers(out, world, room, online, out.state, w.v, seen);
        int id = At<int>(client, G.gameId);
        if (g_codes && online && id && room.me) { void* args[] = { &id }; room.code = Str(Invoke(G.codeName, nullptr, args)); }
        kept = room;
    } else if (out.state == kStateEnded && online) room = kept;   // the party stays together on the results screen
    else kept = RoomInfo();

    // Salutes: own victory and the start of a meeting
    if (out.state == kStateMeeting && last == kStateInGame && w.v.fireMeeting && On(G.meeting)) celebrate = now;
    if (out.state == kStateEnded && last != kStateEnded) endedAt = now;
    if (out.state != kStateEnded) endedAt = 0;
    if (endedAt && now - endedAt > 1200) {
        endedAt = 0;
        Obj* win = g_wins && w.v.fireWin ? StaticObj(G.winners) : nullptr;
        for (int i = 0; i < ListCount(win) && i < 32; i++) if (At<bool>(ListItem(win, i), G.isYou)) { celebrate = now; break; }
    }
    last = out.state;
    out.celebrate = celebrate;
    if (G.chat && G.chatOpen) if (Obj* hud = Hud()) out.chat = Ask(G.chatOpen, At<Obj*>(hud, G.chat));
    OthersTick(room, seen, out);
    if (g_solid) {
        static LARGE_INTEGER fr, first, before; LARGE_INTEGER q; QueryPerformanceCounter(&q);
        if (!fr.QuadPart) { QueryPerformanceFrequency(&fr); first = before = q; }
        WorldTick t; t.state = out.state; t.meetsWorld = world; t.seen = &seen;
        t.now = 1 + double(q.QuadPart - first.QuadPart) / fr.QuadPart; t.dt = (std::min)(0.1f, float(q.QuadPart - before.QuadPart) / fr.QuadPart); before = q;
        Obj *ship = StaticObj(G.ship), *lobby = StaticObj(G.lobby);
        t.place = !G.solidMask || !G.between ? nullptr : Alive(ship) ? ship : Alive(lobby) ? lobby : nullptr;
        VisualSettings wish = w.v; if (!U.rest) wish.skin = 0;   // the game's character would stick out from behind
        static std::vector<Act> acts; acts.clear();
        if (wish.skin && g_acts && G.winners) ReadActs(out.state, acts); else ActsForget();
        t.acts = &acts;
        WorldFrame(t, wish, out);
        Rest(seen, WorldSkinned(), WorldRested());
    }
}
