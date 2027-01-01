// Shared settings, frame snapshots and module contracts of Among Visual.
// Everything here is cosmetic, HUD or comfort data. No roles, no hidden players, no gameplay values.
#pragma once
#include <windows.h>
#include <mutex>
#include <string>
#include <vector>

// ---- Settings ----
enum Part { kHat, kHalo, kBack, kTrail, kAura, kVisor, kRing, kPet, kParts };
static const int kTintOwn = 15, kTintMenu = 16;   // 0..14 = palettes from theme.h

struct Tint {
    int src = kTintMenu;                    // palette, own gradient or "same as the menu"
    int h1 = 190, s1 = 70, v1 = 100;        // own gradient, hue in degrees, the rest in percent
    int h2 = 310, s2 = 80, v2 = 100;
};

static const int kTagMax = 12;

struct VisualSettings {
    // Look of the character, the part friends can see
    int hat = 0;            // 0 none, 1 santa, 2 crown, 3 cat ears, 4 fox ears, 5 horns
    int halo = 1;
    int back = 0;           // 0 none, 1 angel, 2 demon, 3 cyber, 4 cape, 5 ribbons
    int trail = 0;          // 0 none, 1 snowflakes, 2 sparks, 3 stars
    int aura = 0;
    int visor = 0;
    int ring = 0;
    int pet = 4;            // 0 none, 1 firefly, 2 snowflake, 3 mini crown, 4 star, 5 heart, 6 ghost orb, 7 cook, 8 spider, 9 shade
    int scale = 100;        // 70..130 %
    int skin = 0;           // 0 none, 1 Pudge, 2 SF, 3 Terrorblade, 4 Marci, 5 Agnes Tachyon, 6 Lady Nagant, 7 Broodmother: the whole character, seen only on this computer
    int raise = 20;         // 0..40, 20 = no vertical shift (local fine tuning)
    Tint tint[kParts];
    wchar_t tag[16] = {};
    int status = 0;         // index in kStatuses, free text is never sent

    // Fireworks
    int fireStyle = 0;      // 0 fireworks, 1 confetti
    int fireWin = 1;
    int fireMeeting = 0;

    // Atmosphere
    int vibe = 0;           // 0 original, 1 winter, 2 sunset, 3 cyber, 4 neon space, 5 cozy
    int vibePower = 70;
    int bright = 100;       // 85..115 %, a plain gain: black stays black
    int contrast = 100;     // 80..130 %
    int saturation = 100;   // 40..160 %
    int bloom = 0;
    int vignette = 0;
    int weather = 0;        // 0 none, 1 snow, 2 stars, 3 petals, 4 neon sparks
    int weatherDensity = 50;
    int weatherSpeed = 50;
    int mapSnow = 0;        // snow on the floor of the map
    int mapSnowDeep = 70;   // 20..100 %
    int prints = 1;         // footprints in it
    int printLife = 20;     // 5..60 seconds
    int zoomOn = 0;
    int zoom = 100;         // 60..200 %, lobby and Freeplay only

    // Screen
    int watermark = 1;
    int fps = 1;
    int clock = 1;
    int netPill = 1;
    int timer = 1;
    int hudCorner = 2;      // 0 top left, 1 top centre, 2 bottom left, 3 bottom right
    int hudOpacity = 70;
    int crosshair = 0;      // 0 none, 1 dot, 2 cross, 3 ring
    int crosshairSize = 10;
    int photoBars = 0;      // cinematic 21:9 bars in photo mode
    int photoGameHud = 1;   // photo mode also stops the game's own UI camera
    int menuKey = VK_RSHIFT;
    int photoKey = VK_F6;
    int fireKey = VK_F7;
    int shotKey = VK_F8;

    // Friends
    int net = 0;            // opt-in: nothing leaves the computer until it is switched on
    int showLooks = 1;
    int showFires = 1;
    int showTags = 1;
    int showBadge = 1;
};

struct StyleSettings {
    int palette = 0;   // 0..14 (theme.h)
    int move = 0;      // 0 still, 1 flows, 2 breathes
    int dark = 50;     // glass density 0..100
    int size = 100;    // menu scale 80..125 %
    int snow = 1;      // winter decoration of the menu and the HUD
};

static const wchar_t* const kStatuses[] = { L"Нет", L"В лобби", L"Ищу катку", L"Стримлю", L"АФК", L"С друзьями", L"Занят" };
static const int kStatusCount = 7;

struct Vibe { const wchar_t* name; float bright, contrast, saturation, bloom, vignette; float lowR, lowG, lowB, highR, highG, highB; };
extern const Vibe kVibes[6];

// ---- What the engine saw this frame ----
enum GameState { kStateMenu, kStateLobby, kStateFreeplay, kStateInGame, kStateMeeting, kStateEnded };

struct Seen {              // a player the game itself is drawing right now
    UINT64 id = 0;         // fingerprint of the identity being SHOWN, so a shapeshifter is never given away
    bool self = false;
    float x = 0, y = 0;    // body centre on the screen, pixels
    float h = 0;           // body height, pixels
    float wx = 0, wy = 0;  // world position of the body centre
    float gy = 0, gwy = 0; // the same height without the bounce of the running animation: pixels and world
    float dir = 1;         // 1 faces right, -1 faces left
    float alpha = 1;
    bool named = false;    // the game shows the nickname
    float nx = 0, ny = 0;  // nickname position, pixels
    // Main thread only: where the game keeps this character, so our models can stand at the same depth
    void* who = nullptr; void* body = nullptr;
    float ax = 0, ay = 0, zNear = 0, zFar = 0;
    bool ghost = false;
    void* parts[16] = {};  // the game's own pictures of this character: body, hat, visor, clothes, the hand that pets, the camera of a spirit guide
    bool venting = false;  // the game plays the "into the vent" animation
    bool climbing = false; // on a ladder
    bool landing = false;  // the arrival in the lobby
    float killTimer = -1;  // the local player only
    bool skinned = false;  // a skin is drawn instead of the game's character
};

struct WorldView {         // world to screen: px = sx + (wx - camX) * ppu, py = sy - (wy - camY) * ppu
    float camX = 0, camY = 0, ppu = 0, sx = 0, sy = 0;
    float px(float wx) const { return sx + (wx - camX) * ppu; }
    float py(float wy) const { return sy - (wy - camY) * ppu; }
};

struct RuntimeStatus {
    float fps = 0.f;
    bool ready = false;
    int state = kStateMenu;
    ULONGLONG since = 0;       // when the current lobby or match began
    int friends = 0;           // people in this lobby who run Among Visual
    int lines = 0;             // connected brokers
    std::wstring net;          // one line about the exchange
    std::wstring note;         // features switched off because a symbol is gone
    std::wstring toast;        // a short answer to a hotkey
    ULONGLONG toastAt = 0;
    bool zoomAllowed = false;
};

// ---- Shared state guarded by g_lock ----
extern std::mutex g_lock;
extern VisualSettings g_visuals;
extern StyleSettings g_style;
extern RuntimeStatus g_status;
extern HWND g_game;

extern volatile LONG g_inside;   // threads that are inside our code: the module must not leave before them
struct Inside { Inside() { InterlockedIncrement(&g_inside); } ~Inside() { InterlockedDecrement(&g_inside); } };

void Log(const char* fmt, ...);

// ---- configs.cpp ----
extern std::wstring g_folder;
extern std::vector<std::wstring> g_configs;
extern std::wstring g_configName, g_configNote;
std::wstring DefaultConfigFolder();
bool ConfigRead(const std::wstring& file, VisualSettings& v, StyleSettings& y);
bool ConfigWrite(const std::wstring& file, const VisualSettings& v, const StyleSettings& y);
void ConfigClamp(VisualSettings& v, StyleSettings& y);
bool ConfigLetter(wchar_t c);
void ConfigScan();
void ConfigSave(std::wstring name, const VisualSettings& v, const StyleSettings& y, bool replace);
void ConfigLoad(const std::wstring& name, VisualSettings& v, StyleSettings& y);
void ConfigRename(const std::wstring& from, std::wstring to);
void ConfigDelete(const std::wstring& name);
void ConfigFolder();

// ---- codes.cpp: AMONG-1-... share codes ----
std::string CodePack(const VisualSettings& v);
bool CodeUnpack(const std::wstring& text, VisualSettings& v, std::wstring& error);   // v changes only on success
bool ClipboardPut(const std::wstring& text);
std::wstring ClipboardGet();

// ---- menu.cpp: layered Liquid Glass menu ----
void MenuCreate(HINSTANCE inst);
void MenuDestroy(HINSTANCE inst);
void MenuToggle(HWND owner);
bool MenuVisible();
bool MenuTyping();
HWND MenuWindow();
void MenuRefresh();
void MenuFrame();

// ---- main.cpp: provided to the menu ----
void MenuSettingsChanged();
void MenuOpened(HWND owner);
void MenuClosed(HWND owner);
void RequestUnload();
void RequestPhoto();
void RequestShot();
void RequestFire();
