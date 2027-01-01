// Headless checks: engine symbols, the exchange protocol, configs and codes, the menu and the Direct3D layer.
#include "engine.h"
#include "skin.h"
#include "net_host.h"
#include "cosmetics.h"
#include "brand.h"
#include <stdio.h>
#include <stdarg.h>
#include <d3d11.h>
#include <algorithm>
#include <random>
#include <functional>
#include <fstream>
#include <iterator>
#include <memory>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>

std::mutex g_lock;
VisualSettings g_visuals;
StyleSettings g_style;
RuntimeStatus g_status;
HWND g_game;
volatile LONG g_inside;

void MenuShot(HWND, const UINT*, int, int, int, int, float, float, bool, std::vector<UINT>&, int&, int&);
double MenuCost(bool);

static bool g_quiet;
void Log(const char* f, ...) { if (g_quiet) return; va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); fflush(stdout); }
void MenuSettingsChanged() {}
void MenuOpened(HWND) {}
void MenuClosed(HWND) {}
void RequestUnload() {}
void RequestPhoto() {}
void RequestShot() {}
void RequestFire() {}

static int g_fail, g_done;
static void Check(bool ok, const char* what) { g_done++; if (!ok) g_fail++; printf("%s %s\n", ok ? "ok  " : "FAIL", what); fflush(stdout); }
#define CHECK(x) Check((x), #x)
static int Total() { printf("%d checks, failures: %d\n", g_done, g_fail); return g_fail ? 1 : 0; }

static std::wstring Wide(const char* s) { wchar_t w[MAX_PATH] = L""; MultiByteToWideChar(CP_ACP, 0, s, -1, w, MAX_PATH); return w; }

// ---- engine ----
static int g_found[4], g_all[4];
static void OnSymbol(const char* kind, const std::string& name, bool ok) {
    int i = !strcmp(kind, "class") ? 0 : !strcmp(kind, "method") ? 1 : !strcmp(kind, "field") ? 2 : 3;
    g_all[i]++; g_found[i] += ok;
    printf("%s %-6s %s\n", ok ? "ok  " : "MISS", kind, name.c_str());
}
static int Engine(const std::wstring& dir) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    HMODULE h = LoadLibraryExW((dir + L"\\GameAssembly.dll").c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) { printf("GameAssembly.dll did not load, error %lu\n", GetLastError()); return 1; }
    std::wstring data = dir + L"\\Among Us_Data\\il2cpp_data";
    char path[MAX_PATH]; WideCharToMultiByte(CP_UTF8, 0, data.c_str(), -1, path, MAX_PATH, nullptr, nullptr);
    auto setDir = (void (*)(const char*))GetProcAddress(h, "il2cpp_set_data_dir");
    auto init = (int (*)(const char*))GetProcAddress(h, "il2cpp_init");
    if (!setDir || !init) { puts("no il2cpp_init"); return 1; }
    setDir(path);
    if (!init("AmongVisualTest")) { puts("il2cpp_init failed"); return 1; }
    g_report = OnSymbol; g_quiet = true;
    bool ok = EngineSymbols(h);
    // Native functions exist only while the engine runs, so their names are looked up in its file.
    std::ifstream f(dir + L"\\UnityPlayer.dll", std::ios::binary);
    std::string bin((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    for (int i = 0; i < kIcallCount; i++) OnSymbol("icall", kIcalls[i], bin.find(std::string(kIcalls[i]) + '\0') != std::string::npos || bin.find(std::string(kIcalls[i]) + '(') != std::string::npos);
    int miss = 0;
    static const char* names[] = { "classes", "methods", "fields", "icalls" };
    for (int i = 0; i < 4; i++) { printf("%s: %d of %d\n", names[i], g_found[i], g_all[i]); miss += g_all[i] - g_found[i]; }
    for (const Feature& e : EngineFeatures()) { char b[128]; WideCharToMultiByte(CP_UTF8, 0, e.name, -1, b, 128, nullptr, nullptr); if (strcmp(b, "зум в лобби") && strcmp(b, "скрытие интерфейса игры")) printf("feature %s: %s\n", b, e.ok ? "on" : "OFF"); }
    printf("engine: %s, missing %d\n", ok && !miss ? "everything found" : "INCOMPLETE", miss);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), ok && !miss ? 0 : 1);   // the runtime was started without the game, so it is not shut down politely
    return 0;
}

// ---- net ----
static VisualSettings Rich() {
    VisualSettings v;
    v.hat = 2; v.back = 3; v.trail = 1; v.aura = 1; v.visor = 1; v.pet = 5; v.scale = 115; v.status = 3; v.fireStyle = 1;
    v.vibe = 4; v.vibePower = 55; v.weather = 2; v.bright = 95; v.contrast = 110; v.saturation = 140;
    v.tint[kBack] = { kTintOwn, 200, 90, 100, 320, 80, 95 }; v.tint[kPet].src = 7;
    wcscpy_s(v.tag, L"Котики_42");
    return v;
}
static int Net() {
    std::mt19937 rnd(20251); auto any = [&](int n) { return (int)(rnd() % (unsigned)n); };
    VisualSettings v = Rich();
    Look l = LookFrom(v, 9); l.who = 77; l.session = 5; l.number = 1;
    CHECK(sizeof(Look) == 256 && l.hat == 2 && l.back == 3 && l.flags == 7 && l.tint[kBack].src == kTintOwn && l.tint[kHat].src == 9 && l.tint[kBack].h1 == 100);
    CHECK(TagClean(l.tag, kTagMax) == L"Котики_42");
    CHECK(TagClean(L"<b>\x202Eевил\n12345678", 64) == L"bевил1234567");
    { Look c = l; CHECK(LookClean(c) && !memcmp(&c, &l, sizeof c)); }

    const char* abc = "abc"; const BYTE sha[4] = { 0xba, 0x78, 0x16, 0xbf };
    CHECK(!memcmp(Sha256(abc, 3).b, sha, 4));
    const char* jefe = "what do ya want for nothing?"; const BYTE mac[4] = { 0x5b, 0xdc, 0xc1, 0x46 };   // RFC 4231, case 2
    CHECK(!memcmp(HmacSha256("Jefe", 4, jefe, strlen(jefe)).b, mac, 4));

    Digest room = RoomHash(L"TESTAA"), other = RoomHash(L"TESTAB");
    NetKeys k = KeysFor(room.b), k2 = KeysFor(other.b);
    std::string topic = TopicFor(room.b);
    CHECK(topic.size() == 15 + 24 && topic.compare(0, 15, "amongvisual/v1/") == 0 && topic.find("TESTAA") == std::string::npos && topic != TopicFor(other.b));
    CHECK(PlayerPrint(L"1") && PlayerPrint(L"1") != PlayerPrint(L"2"));

    BYTE p[kPacketSize], q[kPacketSize]; Look o{};
    CHECK(PacketSeal(k, l, p) && PacketOpen(k, p, kPacketSize, o) && !memcmp(&o, &l, sizeof l));
    CHECK(PacketSeal(k, l, q) && memcmp(p, q, 16) && memcmp(p + 16, q + 16, 256));   // every packet has its own IV
    CHECK(!PacketOpen(k2, p, kPacketSize, o));                                       // another lobby
    bool all = true;
    for (int i = 0; i < kPacketSize; i++) { memcpy(q, p, kPacketSize); q[i] ^= 1 << any(8); all &= !PacketOpen(k, q, kPacketSize, o); }
    Check(all, "every single flipped bit position is rejected");
    all = true;
    for (int n = 0; n < kPacketSize; n++) all &= !PacketOpen(k, p, n, o);
    Check(all, "every truncated length is rejected");
    all = true;
    for (int i = 0; i < 20000; i++) { std::vector<BYTE> r(any(700) + 1); for (BYTE& b : r) b = (BYTE)rnd(); all &= !PacketOpen(k, r.data(), r.size(), o); }
    Check(all, "20000 random packets are rejected");
    {   // correctly signed, but the contents are hostile
        bool fine = true;
        for (int i = 0; i < 20000; i++) {
            Look h; for (size_t b = 0; b < sizeof h; b++) ((BYTE*)&h)[b] = (BYTE)rnd();
            h.version = kLookVersion;
            if (!PacketSeal(k, h, q) || !PacketOpen(k, q, kPacketSize, o)) { fine = false; break; }
            fine &= o.hat <= 5 && o.back <= 5 && o.trail <= 3 && o.pet <= 9 && o.scale >= 70 && o.scale <= 130 && o.status < kStatusCount && o.fireStyle <= 1;
            for (auto& t : o.tint) fine &= t.src <= kTintOwn && t.h1 <= 180 && t.s1 <= 100 && t.v1 <= 100 && t.h2 <= 180 && t.s2 <= 100 && t.v2 <= 100;
            for (wchar_t c : o.tag) fine &= !c || TagLetter(c);
            for (BYTE b : o.spare) fine &= !b;
        }
        Check(fine, "20000 signed packets with random contents are clamped");
        Look h = l; h.version = 9; PacketSeal(k, h, q);
        Check(!PacketOpen(k, q, kPacketSize, o), "another protocol version is rejected");
    }

    {   // MQTT framing
        std::vector<BYTE> body(300, 7), m = MqttPacket(0x30, body), out; int kind = 0;
        MqttReader r; bool early = false;
        for (size_t i = 0; i + 1 < m.size(); i++) { r.Feed(&m[i], 1); early |= r.Next(kind, out); }
        r.Feed(&m.back(), 1);
        Check(!early && r.Next(kind, out) && kind == 0x30 && out == body, "MQTT packet survives byte by byte delivery");
        std::vector<BYTE> big = MqttPacket(0x30, std::vector<BYTE>(100000, 1));
        for (size_t i = 0; i < big.size(); i += 1000) { r.Feed(&big[i], (std::min)((size_t)1000, big.size() - i)); early |= r.Next(kind, out); }
        r.Feed(m.data(), m.size());
        Check(!early && r.Next(kind, out) && out == body && !r.bad, "oversized MQTT packet is stepped over");
        for (int i = 0; i < 3000; i++) { MqttReader z; for (int j = 0; j < 20; j++) { std::vector<BYTE> x(any(400) + 1); for (BYTE& b : x) b = (BYTE)rnd(); z.Feed(x.data(), x.size()); while (z.Next(kind, out)) {} } }
        Check(true, "MQTT reader survives 60000 random chunks");
    }

    DWORD fake = 0xF0000000u + GetCurrentProcessId();
    NetLink a, b;
    CHECK(a.Open(fake) && b.Open(fake));
    {   // one writer, one reader, no locks: a half-written record must never come out
        std::atomic<bool> stop{ false }; std::atomic<int> torn{ 0 }, got{ 0 };
        std::thread rd([&] { Look x; while (!stop) if (b->mine.Read(x)) { got++; const BYTE* c = (const BYTE*)&x; for (size_t i = 1; i < sizeof x; i++) if (c[i] != c[0]) { torn++; break; } } });
        for (int i = 0; i < 400000; i++) { Look x; memset(&x, i & 255, sizeof x); a->mine.Write(x, i); if (!(i & 15)) for (int s = 0; s < 40; s++) YieldProcessor(); }
        Sleep(20); stop = true; rd.join();
        printf("     %d records read while 400000 were written\n", (int)got);
        Check(!torn && got > 0, "shared memory never gives a torn record");
    }
    {
        NetTable t(a); NetRoom r{}; r.on = 1; r.count = 1; r.people[0] = 500;
        Look mine = l; mine.who = 1; a->mine.Write(mine, 1);
        Look x = l; x.who = 500; x.session = 3; x.number = 10; DWORD now = 100000;
        Check(t.Take(mine, r, now) == 0, "own echo is ignored");
        Check(t.Take(x, r, now) == 2 && t.Take(x, r, now + 50) == 0, "a repeat from the second broker is dropped");
        x.number = 9; Check(t.Take(x, r, now + 100) == 0, "an old number is dropped");
        x.number = 11; Check(t.Take(x, r, now + 150) == 1, "a newer one is taken");
        int took = 0; for (int i = 0; i < 100; i++) { x.number++; took += t.Take(x, r, now + 200) != 0; }
        Check(took <= NetTable::kPerSecond, "a flood from one player is limited");
        for (int i = 0; i < 200; i++) { Look s = l; s.who = 1000 + i; t.Take(s, r, now + 300); }
        Look f = l; f.who = 500; f.session = 4; f.number = 1;
        Check(t.Take(f, r, now + 2000) != 0, "strangers cannot push out somebody from the lobby");
        f.flags |= kBye; f.number++; Check(t.Take(f, r, now + 2100) == 1, "goodbye is taken");
        t.Clear(now);
    }
    a.Close(); b.Close();

    {   // the game side with a pretended launcher
        NetLink host; CHECK(host.Open(GetCurrentProcessId()));
        g_visuals = v; g_visuals.net = 0; g_style.palette = 2;
        RoomInfo info; info.code = L"TESTAA"; info.me = PlayerPrint(L"1"); info.people = { PlayerPrint(L"2"), PlayerPrint(L"3") };
        std::vector<Seen> seen(2); seen[0].id = info.me; seen[0].self = true; seen[1].id = info.people[0];
        Scene s; s.state = kStateLobby;
        OthersTick(info, seen, s);
        Check(!host->on && !host->mine.number && s.actors.size() == 1 && s.actors[0].p.self, "nothing is published until the exchange is on");
        g_visuals.net = 1; host->hostAlive = TickNow(); host->lines = 2;
        OthersTick(info, seen, s);
        NetRoom r; Look mine;
        Check(host->on && host->room.ReadSure(r) && r.on && r.count == 2 && !memcmp(r.hash, room.b, 32) && host->mine.ReadSure(mine) && mine.who == info.me, "room hash and own look are published");
        const char* raw = (const char*)&*host.operator->(); std::string mem(raw, sizeof(NetMemory)); std::wstring code = L"TESTAA";
        Check(mem.find("TESTAA") == std::string::npos && mem.find(std::string((char*)code.data(), 12)) == std::string::npos, "the lobby code is nowhere in the shared memory");
        Look fr = l; fr.who = info.people[0]; fr.session = 9; fr.number = 1; fr.fireCount = 3; fr.fireAge = 5;
        Look str = l; str.who = PlayerPrint(L"99"); str.number = 1;
        host->slots[0].Write(fr, GetTickCount()); host->slots[1].Write(str, GetTickCount());
        OthersTick(info, seen, s);
        Check(s.actors.size() == 2 && s.actors[1].badge && s.actors[1].fireAt && g_status.friends == 1, "a friend from the lobby is shown, a stranger is not");
        ULONGLONG shot = s.actors[1].fireAt;
        fr.number = 2; fr.fireCount = 4; fr.fireAge = 0; host->slots[0].Write(fr, GetTickCount()); OthersTick(info, seen, s);
        Check(s.actors.size() == 2 && s.actors[1].fireAt == shot, "salutes come at most every two seconds");
        std::vector<Seen> hidden(1, seen[0]); OthersTick(info, hidden, s);
        Check(s.actors.size() == 1 && g_status.friends == 1, "a player the game hides gets no cosmetics");
        fr.number = 3; fr.flags |= kBye; host->slots[0].Write(fr, GetTickCount()); OthersTick(info, seen, s);
        Check(s.actors.size() == 1 && g_status.friends == 0, "goodbye removes the friend at once");
        OthersStop(); Check(!host->on, "leaving switches the exchange off");
    }

    {   // codes
        VisualSettings z; std::wstring e; std::string c = CodePack(v); std::wstring w(c.begin(), c.end());
        printf("     %s (%d chars)\n", c.c_str(), (int)c.size());
        VisualSettings keep = z; keep.menuKey = 77;
        Check(CodeUnpack(L"  " + w + L"\r\n", keep, e) && keep.hat == 2 && keep.back == 3 && keep.vibe == 4 && keep.saturation == 140 && keep.tint[kBack].src == kTintOwn && keep.tint[kBack].h1 == 200 && keep.tint[kPet].src == 7, "AMONG-1 round trip");
        Check(keep.menuKey == 77 && !keep.net && !keep.tag[0] && !keep.status, "a code never touches keys, the exchange, the tag or the status");
        bool bad = true;
        for (size_t i = 8; i < w.size(); i++) { std::wstring t = w; t[i] = t[i] == L'A' ? L'B' : L'A'; VisualSettings x = z; bad &= !CodeUnpack(t, x, e) && !memcmp(&x, &z, sizeof x) && !e.empty(); }
        Check(bad, "a typo in any place is noticed and changes nothing");
        bad = true; for (size_t i = 0; i < w.size(); i++) { VisualSettings x = z; bad &= !CodeUnpack(w.substr(0, i), x, e); }
        Check(bad, "a cut code is noticed");
        for (int i = 0; i < 50000; i++) { std::wstring t = L"AMONG-1-"; int n = any(120); for (int j = 0; j < n; j++) t += (wchar_t)(any(20) ? 33 + any(90) : any(65535)); VisualSettings x = z; CodeUnpack(t, x, e); }
        Check(true, "50000 random codes are survived");
        VisualSettings x = z; Check(!CodeUnpack(L"AMONG-2-AAAA", x, e) && !CodeUnpack(L"привет", x, e) && !CodeUnpack(L"", x, e), "foreign text is refused");
    }
    return Total();
}

// ---- live: two pretended games meet through the real public brokers in a random room ----
static int Live() {
    BYTE seed[16]; RandomBytes(seed, 16);
    std::wstring code = L"selftest "; for (BYTE b : seed) code += L"0123456789abcdef"[b & 15];
    DWORD pid[2] = { 0xE0000000u + GetCurrentProcessId(), 0xD0000000u + GetCurrentProcessId() };
    UINT64 who[2] = { PlayerPrint(code + L"1"), PlayerPrint(code + L"2") };
    NetLink g[2]; std::unique_ptr<NetHost> h[2];
    Digest d = RoomHash(code);
    auto beat = [&] { for (NetLink& n : g) n->gameAlive = TickNow(); };
    for (int i = 0; i < 2; i++) {
        CHECK(g[i].Open(pid[i]));
        NetRoom r{}; memcpy(r.hash, d.b, 32); r.on = 1; r.count = 1; r.people[0] = who[1 - i];
        g[i]->room.Write(r, GetTickCount());
        Look l = LookFrom(Rich(), i); l.who = who[i]; l.session = 1 + i; l.number = 1; g[i]->mine.Write(l, GetTickCount());
        g[i]->on = 1; g[i]->gameAlive = TickNow();
        h[i] = std::make_unique<NetHost>(pid[i]);
    }
    auto sees = [&](int i, std::function<bool(const Look&)> ok) { for (auto& s : g[i]->slots) { Look x; if (s.ReadSure(x) && x.who == who[1 - i] && ok(x)) return true; } return false; };
    auto wait = [&](int ms, std::function<bool()> f) { DWORD t = GetTickCount(); while (GetTickCount() - t < (DWORD)ms) { beat(); if (f()) return (int)(GetTickCount() - t); Sleep(20); } return -1; };
    int t = wait(30000, [&] { return h[0]->Lines() == 2 && h[1]->Lines() == 2; });
    printf("     brokers up: %d and %d of 2 after %d ms\n", h[0]->Lines(), h[1]->Lines(), t);
    Check(h[0]->Lines() > 0 && h[1]->Lines() > 0, "TLS and MQTT connection to the public brokers");
    t = wait(15000, [&] { return sees(0, [](const Look& x) { return x.version == 1; }) && sees(1, [](const Look& x) { return x.version == 1; }); });
    printf("     met after %d ms\n", t); Check(t >= 0, "both sides see each other");
    Look l = LookFrom(Rich(), 1); l.who = who[1]; l.session = 2; l.number = 2; l.hat = 5; g[1]->mine.Write(l, GetTickCount());
    t = wait(8000, [&] { return sees(0, [](const Look& x) { return x.hat == 5; }); });
    printf("     change arrived after %d ms\n", t); Check(t >= 0, "a changed look arrives");
    g[1]->on = 0;
    t = wait(8000, [&] { return sees(0, [](const Look& x) { return (x.flags & kBye) != 0; }); });
    printf("     goodbye arrived after %d ms\n", t); Check(t >= 0, "goodbye arrives");
    DWORD q = GetTickCount(); h[0].reset(); h[1].reset();
    printf("     both hosts stopped in %lu ms\n", GetTickCount() - q);
    return Total();
}

// ---- configs ----
static int Configs(const std::wstring& dir) {
    g_folder = dir + L"\\cfg_test\\";
    CreateDirectoryW(g_folder.c_str(), nullptr);
    ConfigScan();
    for (auto n : std::vector<std::wstring>(g_configs)) ConfigDelete(n);
    CHECK(g_configs.empty());
    VisualSettings vs = Rich(); vs.menuKey = VK_F4; vs.net = 1;
    StyleSettings ys; ys.palette = 5; ys.dark = 65; ys.snow = 0;
    ConfigSave(L"", vs, ys, false); ConfigSave(L"CON", vs, ys, false); ConfigSave(L"Мой стиль", vs, ys, false); ConfigSave(L"..\\..\\вверх", vs, ys, false);
    CHECK(g_configs.size() == 4);
    CHECK(std::find(g_configs.begin(), g_configs.end(), L"вверх") != g_configs.end());
    VisualSettings vr; StyleSettings yr;
    ConfigLoad(L"Мой стиль", vr, yr);
    CHECK(!memcmp(&vr, &vs, sizeof vs) && !memcmp(&yr, &ys, sizeof ys));
    ConfigSave(L"Мой стиль", VisualSettings(), ys, false);
    ConfigLoad(L"Мой стиль", vr, yr); CHECK(vr.hat == 2);           // no silent overwriting
    ConfigRename(L"CON_", L"Renamed");
    CHECK(std::find(g_configs.begin(), g_configs.end(), L"Renamed") != g_configs.end());
    ConfigDelete(L"Renamed");
    CHECK(g_configs.size() == 3);
    std::wstring f = g_folder + L"configs\\bad.ini";
    { std::ofstream o(f); o << "[visuals]\nhat=99999\nbright=-5\nzoom=100000\ncolor_hat=88,900,-4,5,5,5,5\ntag=0041202E003C0042\nmenu_key=0\n[style]\npalette=77\n"; }
    CHECK(ConfigRead(f, vr, yr) && vr.hat == 5 && vr.bright == 85 && vr.zoom == 200 && vr.tint[0].src == kTintMenu && vr.tint[0].h1 == 359 && vr.tint[0].s1 == 0 && yr.palette == 14 && vr.menuKey == 1);
    CHECK(std::wstring(vr.tag) == L"AB");
    std::mt19937 rnd(7);
    for (int i = 0; i < 300; i++) { std::string t = "[visuals]\n"; for (int j = 0; j < 400; j++) t += (char)(rnd() % 255 + 1); { std::ofstream o(f, std::ios::binary); o << t; } ConfigRead(f, vr, yr); }
    Check(true, "300 broken files are survived");
    ConfigScan(); ConfigDelete(L"bad");
    CHECK(GetFileAttributesW((g_folder + L"configs\\Мой стиль.ini.part").c_str()) == INVALID_FILE_ATTRIBUTES);
    return Total();
}

// ---- pictures ----
static CLSID g_png;
extern std::vector<PV>* g_testExtra;
static void Backdrop(int w, int h, std::vector<UINT>& full, std::vector<UINT>& quarter, int& qw, int& qh) {
    Gdiplus::Bitmap big(w, h, PixelFormat32bppRGB);
    {
        Gdiplus::Graphics g(&big);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.Clear(Gdiplus::Color(255, 19, 24, 34));
        auto orb = [&](float x, float y, float r, Gdiplus::Color c) {
            Gdiplus::GraphicsPath p; p.AddEllipse(x - r, y - r, r * 2, r * 2);
            Gdiplus::PathGradientBrush b(&p); b.SetCenterColor(c);
            Gdiplus::Color none(0, c.GetR(), c.GetG(), c.GetB()); int n = 1;
            b.SetSurroundColors(&none, &n); b.SetBlendBellShape(1.f); g.FillPath(&b, &p);
        };
        orb(w * 0.18f, h * 0.22f, w * 0.40f, Gdiplus::Color(220, 255, 140, 56));
        orb(w * 0.85f, h * 0.25f, w * 0.42f, Gdiplus::Color(200, 72, 132, 255));
        orb(w * 0.72f, h * 0.88f, w * 0.40f, Gdiplus::Color(210, 245, 56, 128));
        orb(w * 0.28f, h * 0.85f, w * 0.35f, Gdiplus::Color(150, 44, 210, 175));
    }
    auto read = [](Gdiplus::Bitmap& b, int bw, int bh, std::vector<UINT>& to) {
        to.resize((size_t)bw * bh);
        Gdiplus::BitmapData d{}; Gdiplus::Rect r(0, 0, bw, bh);
        b.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppRGB, &d);
        for (int y = 0; y < bh; y++) memcpy(&to[(size_t)y * bw], (BYTE*)d.Scan0 + y * d.Stride, (size_t)bw * 4);
        b.UnlockBits(&d);
    };
    read(big, w, h, full);
    qw = w / 4; qh = h / 4;
    Gdiplus::Bitmap q(qw, qh, PixelFormat32bppRGB);
    { Gdiplus::Graphics g(&q); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); g.DrawImage(&big, 0, 0, qw, qh); }
    read(q, qw, qh, quarter);
}

struct Stage {   // a real swap chain on the software device
    IDXGISwapChain* sc = nullptr; ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr; ID3D11Texture2D* bb = nullptr; HWND w = nullptr;
    int W, H;
    bool Open(int cw, int ch) {
        W = cw; H = ch;
        w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, W, H, 0, 0, 0, 0);
        DXGI_SWAP_CHAIN_DESC d{};
        d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferDesc.Width = W; d.BufferDesc.Height = H; d.SampleDesc.Count = 1;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 1; d.OutputWindow = w; d.Windowed = TRUE;
        auto create = (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)GetProcAddress(LoadLibraryA("d3d11.dll"), "D3D11CreateDeviceAndSwapChain");
        if (FAILED(create(0, D3D_DRIVER_TYPE_WARP, 0, 0, 0, 0, D3D11_SDK_VERSION, &d, &sc, &dev, 0, &ctx))) return false;
        return SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb));
    }
    void Put(const std::vector<UINT>& bgr) {
        std::vector<UINT> t(bgr.size());
        for (size_t i = 0; i < t.size(); i++) t[i] = (bgr[i] & 0xFF00) | (bgr[i] >> 16 & 255) | (bgr[i] & 255) << 16 | 0xFF000000;
        ctx->UpdateSubresource(bb, 0, nullptr, t.data(), W * 4, 0);
    }
    std::vector<UINT> Get() {
        D3D11_TEXTURE2D_DESC t{}; bb->GetDesc(&t);
        t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; t.MiscFlags = 0;
        ID3D11Texture2D* st = nullptr; dev->CreateTexture2D(&t, 0, &st);
        ctx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE m{}; ctx->Map(st, 0, D3D11_MAP_READ, 0, &m);
        std::vector<UINT> o((size_t)W * H);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { UINT c = ((UINT*)((BYTE*)m.pData + y * m.RowPitch))[x]; o[(size_t)y * W + x] = (c & 0xFF00) | (c >> 16 & 255) | (c & 255) << 16; }
        ctx->Unmap(st, 0); st->Release();
        return o;
    }
    void Close() { OverlayReset(); if (bb) bb->Release(); if (ctx) ctx->Release(); if (dev) dev->Release(); if (sc) sc->Release(); if (w) DestroyWindow(w); }
};
static void SavePng(const std::vector<UINT>& p, int w, int h, const std::wstring& f) {
    Gdiplus::Bitmap b(w, h, w * 4, PixelFormat32bppRGB, (BYTE*)p.data());
    Check(b.Save(f.c_str(), &g_png, nullptr) == Gdiplus::Ok, "picture saved");
}

static Actor Dummy(int i, float x, float y, float h, VisualSettings v, const wchar_t* tag, int status, bool badge) {
    Actor a; a.p.id = 100 + i; a.p.x = x; a.p.y = y; a.p.h = h; a.p.dir = 1; a.p.named = true; a.p.nx = x; a.p.ny = y - h * kNameHeight / kBodyHeight; a.p.gy = y;
    wcscpy_s(v.tag, tag); v.status = status;
    a.look = LookFrom(v, 0); a.badge = badge;
    return a;
}
// Stand-in characters painted into the "game" picture, the real layer goes on top of them.
static std::vector<UINT> Lineup(Stage& st, const std::vector<UINT>& back, std::vector<Actor>& who, const VisualSettings& v, const StyleSettings& y, float walk, bool names, ULONGLONG celebrate = 0) {
    static const Rgb body[] = { { 214, 52, 66 }, { 40, 92, 214 }, { 32, 150, 70 }, { 240, 124, 40 }, { 240, 220, 90 }, { 112, 66, 190 }, { 230, 110, 180 }, { 70, 200, 220 }, { 200, 206, 220 }, { 110, 76, 40 } };
    Gdiplus::Bitmap pic(st.W, st.H, st.W * 4, PixelFormat32bppRGB, (BYTE*)back.data());
    RuntimeStatus rs; rs.fps = 144; rs.ready = true; rs.state = kStateLobby; rs.since = GetTickCount64() - 187000; rs.lines = 2; rs.friends = 4;
    Scene s; s.state = kStateLobby; s.worldVisible = true; s.celebrate = celebrate;
    float ppu = who.empty() ? 100 : who[0].p.h / kBodyHeight;
    s.view.ppu = ppu; s.view.sx = st.W / 2.f; s.view.sy = st.H / 2.f;
    std::vector<float> endX; for (Actor& a : who) endX.push_back(a.p.x);
    for (int f = 0; f < 50; f++) {
        std::vector<UINT> bg = back;
        double now = 3.0 + f * 0.033;
        for (size_t i = 0; i < who.size(); i++) {
            Seen& p = who[i].p;
            p.x = endX[i] - walk * (49 - f) * 0.033f * ppu * p.dir; p.nx = p.x;
            p.wx = (p.x - s.view.sx) / ppu; p.wy = p.gwy = -(p.y - s.view.sy) / ppu;
        }
        s.actors = who;
        if (f == 49) {   // the characters themselves, by the same triangles on the same device
            Scene plain; VisualSettings off; off.watermark = off.fps = off.clock = off.timer = off.netPill = 0;
            static std::vector<PV> tri; tri.clear();
            for (size_t i = 0; i < who.size(); i++) DrawCrewmate(tri, who[i].p.x, who[i].p.y, who[i].p.h, who[i].p.dir, body[i % 10], now, walk ? 1.f : 0.f);
            g_testExtra = &tri;
            st.Put(bg); OverlayDraw(st.sc, plain, off, y, rs, now, 0);
            g_testExtra = nullptr;
            bg = st.Get();
            if (names) {
                Gdiplus::Bitmap b(st.W, st.H, st.W * 4, PixelFormat32bppRGB, (BYTE*)bg.data());
                Gdiplus::Graphics g(&b); g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
                Gdiplus::Font fn(L"Bahnschrift", who[0].p.h * 0.17f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel); Gdiplus::SolidBrush br(Gdiplus::Color(255, 255, 255, 255));
                Gdiplus::StringFormat sf; sf.SetAlignment(Gdiplus::StringAlignmentCenter); sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
                for (size_t i = 0; i < who.size(); i++) g.DrawString((L"Игрок " + std::to_wstring(i + 1)).c_str(), -1, &fn, Gdiplus::PointF(who[i].p.nx, who[i].p.ny), &sf, &br);
            }
        }
        st.Put(bg);
        OverlayDraw(st.sc, s, v, y, rs, now, 0.033f);
    }
    return st.Get();
}

static std::vector<UINT> Floor(int w, int h) {   // a plain dark deck, so that nothing pretends to be a real match
    std::vector<UINT> p((size_t)w * h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float k = 0.75f + 0.35f * y / h; bool seam = x % 160 < 2 || y % 120 < 2;
        int r = (int)((seam ? 40 : 52) * k), g = (int)((seam ? 46 : 60) * k), b = (int)((seam ? 60 : 78) * k);
        p[(size_t)y * w + x] = r << 16 | g << 8 | b;
    }
    return p;
}

// Frames saved from the real game: the shipping code places the wardrobe over the game's own characters.
// <dir>\\frames.txt, one player per line: picture x y midY halfY dir nameX nameY (position and name in pixels, bounds in world units), 120 pixels per unit.
static int Real(const std::wstring& dir) {
    FILE* f = _wfopen((dir + L"\\frames.txt").c_str(), L"r"); if (!f) { puts("no frames.txt"); return 1; }
    struct Row { char pic[64]; float x, y, mid, half, dir, nx, ny; }; std::vector<Row> rows; Row r;
    while (fscanf(f, "%63s %f %f %f %f %f %f %f", r.pic, &r.x, &r.y, &r.mid, &r.half, &r.dir, &r.nx, &r.ny) == 8) rows.push_back(r);
    fclose(f);
    Stage st; if (!st.Open(1280, 720)) { puts("no Direct3D"); return 1; }
    for (size_t from = 0; from < rows.size();) {
        size_t to = from; while (to < rows.size() && !strcmp(rows[to].pic, rows[from].pic)) to++;
        std::string pic = rows[from].pic; std::wstring name(pic.begin(), pic.end());
        Gdiplus::Bitmap b((dir + L"\\" + name + L".png").c_str());
        std::vector<UINT> bg(1280 * 720), o;
        { Gdiplus::Bitmap to32(1280, 720, 1280 * 4, PixelFormat32bppRGB, (BYTE*)bg.data()); Gdiplus::Graphics g(&to32); g.DrawImage(&b, 0, 0, 1280, 720); }
        Scene s; s.state = kStateLobby; s.worldVisible = true; s.view.ppu = 120; s.view.sx = 640; s.view.sy = 360;
        for (size_t i = from; i < to; i++) {
            const Row& q = rows[i];
            VisualSettings v; v.scale = 100; int k = (int)i;
            v.hat = k % 6; v.halo = k % 2 == 0; v.back = 1 + k % 5; v.ring = 1; v.aura = k % 3 == 0; v.pet = 1 + k % 9; v.visor = k % 4 == 0; v.status = k % 7;
            for (int t = 0; t < kParts; t++) v.tint[t].src = (k * 3 + t) % 15;
            Actor a = Dummy(k, 0, 0, 1, v, L"", v.status, false);
            a.p.nx = q.nx; a.p.ny = q.ny; a.p.dir = q.dir;
            float wy = (360 - q.y) / 120;
            Place(a.p, s.view, (q.x - 640) / 120, wy, wy + q.mid, q.half, 0.35f, 0);
            s.actors.push_back(a);
        }
        VisualSettings v; v.watermark = v.fps = v.clock = v.timer = v.netPill = 0; StyleSettings y; RuntimeStatus rs; rs.ready = true; rs.state = kStateLobby;
        for (int i = 0; i < 40; i++) { st.Put(bg); OverlayDraw(st.sc, s, v, y, rs, 50 + from * 9 + i * 0.033, 0.033f); }
        SavePng(st.Get(), 1280, 720, dir + L"\\" + name + L"_worn.png");
        from = to;
    }
    st.Close();
    return Total();
}
static std::vector<Actor> Party(float w, float h, bool second) {
    std::vector<Actor> a;
    for (int i = 0; i < 6; i++) {
        VisualSettings v; v.halo = 0; v.pet = 0;
        int k = i + (second ? 6 : 0);
        for (int t = 0; t < kParts; t++) v.tint[t].src = (k * 3 + t) % 15;
        v.hat = 1 + k % 5; v.back = 1 + (k + 1) % 5; v.pet = 1 + (k + 6) % 9; v.trail = 1 + k % 3;
        if (k % 3 == 0) { v.hat = 0; v.halo = 1; }
        v.aura = k % 2; v.visor = k % 3 == 1; v.ring = k % 2 == 0;
        static const wchar_t* tags[] = { L"Котики", L"", L"MEOW!", L"Орбита", L"", L"Night-7", L"", L"Полярники", L"Z", L"", L"Луна", L"Абвгдежзиклм" };
        a.push_back(Dummy(k, w * (0.10f + 0.16f * i), h * (i % 2 ? 0.64f : 0.56f), h * 0.185f, v, tags[k], k % 7, k % 4 != 1));
    }
    return a;
}

static int Overlay(const std::wstring& dir) {
    Stage st; if (!st.Open(1280, 720)) { puts("no Direct3D"); return 1; }
    VisualSettings v; StyleSettings y; v.net = 1;
    std::vector<UINT> deck = Floor(1280, 720);
    auto a = Party(1280, 720, false), b = Party(1280, 720, true);
    v.crosshair = 3; SavePng(Lineup(st, deck, a, v, y, 0, true), 1280, 720, dir + L"\\overlay1.png");
    y.palette = 3; v.weather = 1; v.vibe = 1; v.hudCorner = 1; v.crosshair = 2;
    SavePng(Lineup(st, deck, b, v, y, 2.2f, true, GetTickCount64() + 200), 1280, 720, dir + L"\\overlay2.png");
    ULONGLONG t = GetTickCount64();
    for (int i = 0; i < 6; i++) {
        v = VisualSettings(); v.vibe = i; v.vibePower = 100; v.weather = i % 5; v.hudCorner = i % 4; v.net = i & 1; y.palette = i * 2; y.snow = i & 1;
        auto two = Party(1280, 720, i & 1); for (Actor& q : two) q.fireAt = GetTickCount64() > 900 ? GetTickCount64() - 300 * (q.p.id % 5) : 0;
        SavePng(Lineup(st, deck, two, v, y, 0, false), 1280, 720, dir + L"\\vibe" + std::to_wstring(i) + L".png");
    }
    printf("     pictures took %llu ms\n", GetTickCount64() - t);

    // The filter must not lift black: hidden things stay hidden.
    {
        std::vector<UINT> black((size_t)1280 * 720, 0xFF000000); bool ok = true;
        for (int i = 0; i < 6; i++) {
            VisualSettings f; f.watermark = f.fps = f.clock = f.timer = f.netPill = 0; f.vibe = i; f.vibePower = 100; f.bright = 115; f.contrast = i & 1 ? 80 : 130; f.saturation = 160; f.bloom = 100;
            Scene s; RuntimeStatus rs; st.Put(black); OverlayDraw(st.sc, s, f, y, rs, 1, 0.01f);
            for (UINT c : st.Get()) ok &= (c & 0xFFFFFF) == 0;
        }
        Check(ok, "no vibe and no slider lifts black");
        VisualSettings f; f.watermark = f.fps = f.clock = f.timer = f.netPill = 0; Scene s; RuntimeStatus rs;
        st.Put(deck); std::vector<UINT> was = st.Get(); OverlayDraw(st.sc, s, f, y, rs, 1, 0.01f);
        Check(st.Get() == was, "with everything off the frame is untouched, pixel for pixel");
        auto z = Party(1280, 720, false); s.actors = z; s.worldVisible = false; OverlayDraw(st.sc, s, f, y, rs, 1, 0.01f);
        Check(st.Get() == was, "nothing is drawn on players while a meeting, map or task is open");
    }
    st.Close();
    // Another size, as after changing the resolution
    if (st.Open(1920, 1080)) { v = VisualSettings(); y = StyleSettings(); auto c = Party(1920, 1080, false); SavePng(Lineup(st, Floor(1920, 1080), c, v, y, 0, true), 1920, 1080, dir + L"\\overlay1080.png"); st.Close(); }
    return Total();
}

static void Skins() {
    for (int k = 1; k < kSkinCount; k++) {
        auto sheet = SkinSheet(k); const TileSet& t = *sheet;
        CHECK(t.size == 3072 && t.high == 3840 && t.level.size() == 12 && t.level.back().size() == 1);
        bool clean = t.size > 0;               // nothing crosses the border of a cell
        for (int y = 0; clean && y < t.high; y++) for (int x = 0; x < t.size; x++) if ((x % 384 == 0 || x % 384 == 383 || y % 384 == 0 || y % 384 == 383) && t.level[0][(size_t)y * t.size + x] >> 24) { clean = false; break; }
        Check(clean, "every picture of the skin fits its cell");
    }
    CHECK(SkinSheet(0)->size == 0 && SkinSheet(99)->size == 0); CHECK(SkinCards().size == 3072 && SkinCards().high == 384);
    SkinState s; Seen p; double now = 1; float speed = 0; int cell = 0;
    auto run = [&](double sec) { for (int i = 0; i < sec * 100; i++) { now += 0.01; cell = SkinStep(s, p, speed, now, 0.01f); if (cell < 0 || cell > 79) return false; } return true; };
    auto in = [&](int a, int n) { return cell >= a && cell < a + n; };
    p.killTimer = 0;
    CHECK(run(1) && in(0, 8)); speed = 2.5f; CHECK(run(1) && in(8, 12)); speed = 0; CHECK(run(0.05) && in(0, 8));
    p.killTimer = 25; CHECK(run(0.3) && in(20, 10)); CHECK(run(1) && in(0, 8));                         // a hit plays once
    p.killTimer = 0; run(0.1); now += 20; p.killTimer = 25; CHECK(run(0.1) && in(0, 8));                // a new cooldown after a meeting is not a hit
    p.venting = true; CHECK(run(0.6) && cell == 37); p.venting = false; now += 30;                      // into the vent, half a minute inside
    CHECK(run(0.02) && in(30, 8) && cell >= 36); CHECK(run(0.45) && cell == 30); CHECK(run(0.3) && in(0, 8));
    p.climbing = true; CHECK(run(1) && in(46, 8)); p.climbing = false; CHECK(run(0.1) && in(0, 8));
    p.landing = true; CHECK(run(1) && in(54, 8)); p.landing = false; CHECK(run(0.1) && in(0, 8));
    p.ghost = true; CHECK(run(1) && in(38, 8));
    CHECK(SkinPlay(cFly, 0) == 62 && SkinPlay(cFly, 0.85) == 62 && SkinPlay(cDeath, 0) == 70 && SkinPlay(cDeath, 99) == 79 && SkinPlay(cVentOut, 0) == 37);
    // Under a skin the clothes rest, the effects and the pet stay, and the look itself does not change.
    VisualSettings v; v.hat = 1; v.halo = 1; v.back = 4; v.visor = 1; v.pet = 0; v.aura = v.ring = 0;
    const Look full = LookFrom(v, 0); WearState wear; WorldView view; Seen me; me.h = 90; me.self = true;
    auto count = [&](const Look& l, bool skin, bool front) { std::vector<PV> o; me.skinned = skin; if (front) WearFront(o, wear, l, me, view, 1); else WearBack(o, wear, l, me, 1); return o.size(); };
    CHECK(count(full, false, true) > 0 && count(full, false, false) > 0);
    CHECK(count(full, true, true) == 0 && count(full, true, false) == 0);
    v.pet = 4; CHECK(count(LookFrom(v, 0), true, true) > 0);
    v.aura = 1; size_t aura = count(LookFrom(v, 0), true, false); v.ring = 1; CHECK(aura > 0 && count(LookFrom(v, 0), true, false) > aura);
    v.pet = v.aura = v.ring = 0; Look again = LookFrom(v, 0); CHECK(!memcmp(&again, &full, sizeof full));
}

static int Menu(const std::wstring& dir, const std::wstring& extra) {
    Skins();
    g_folder = extra + L"\\menu_cfg\\";
    CreateDirectoryW(g_folder.c_str(), nullptr);
    ConfigScan();
    if (g_configs.empty()) {
        VisualSettings vs; StyleSettings ys;
        for (const wchar_t* n : { L"Зимний вечер", L"Неоновая орбита", L"Для стрима", L"Тихий HUD", L"Лепестки", L"Как в игре", L"Очень длинное имя набора 28" }) ConfigSave(n, vs, ys, true);
        g_configName = L"Зимний вечер";
    }
    HWND w = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"dummy", WS_POPUP, 0, 0, 1920, 1080, 0, 0, 0, 0);
    MenuCreate(GetModuleHandleW(nullptr));
    g_status.ready = true; g_status.fps = 144.f; g_status.lines = 2; g_status.friends = 3; g_status.net = L"Работает • С визуалами рядом: 3";
    g_visuals = VisualSettings(); g_visuals.hat = 1; g_visuals.back = 1; g_visuals.aura = 1; g_visuals.pet = 4; g_visuals.net = 1; g_visuals.vibe = 1; g_visuals.zoomOn = 1; g_visuals.zoom = 120; g_visuals.crosshair = 3; g_visuals.weather = 1;
    g_visuals.tint[kBack].src = 3; g_visuals.tint[kPet].src = 4; wcscpy_s(g_visuals.tag, L"Котики_42"); g_visuals.status = 5;
    const int GW = 1920, GH = 1080, CW = 1120, CH = 800; int qw = 0, qh = 0;
    std::vector<UINT> full, quarter;
    Backdrop(GW, GH, full, quarter, qw, qh);
    auto shot = [&](const std::wstring& file, int tab, int sub, float mx = -1000, float my = -1000, bool click = false) {
        std::vector<UINT> p; int ow = 0, oh = 0;
        MenuShot(w, quarter.data(), qw, qh, tab, sub, mx, my, click, p, ow, oh);
        Gdiplus::Bitmap out(GW, GH, PixelFormat32bppRGB);
        {
            Gdiplus::Graphics g(&out);
            Gdiplus::Bitmap bg(GW, GH, GW * 4, PixelFormat32bppRGB, (BYTE*)full.data());
            g.DrawImage(&bg, 0, 0, GW, GH);
            Gdiplus::Bitmap m(ow, oh, ow * 4, PixelFormat32bppPARGB, (BYTE*)p.data());
            float scale = ow / 988.f;
            g.DrawImage(&m, (int)((GW - 860.f * scale) / 2.f - 64.f * scale), (int)((GH - 640.f * scale) / 2.f - 64.f * scale), ow, oh);
        }
        Gdiplus::Bitmap* cut = out.Clone((GW - CW) / 2, (GH - CH) / 2, CW, CH, PixelFormat32bppRGB);   // only the part around the menu
        Check(cut && cut->Save(file.c_str(), &g_png, nullptr) == Gdiplus::Ok, "picture saved");
        delete cut;
    };
    shot(dir + L"\\menu.png", 0, 0);
    shot(dir + L"\\atmosphere.png", 1, 0);
    shot(dir + L"\\sync.png", 3, -1);
    shot(dir + L"\\style.png", 5, -1);
    // every other page goes to the working folder, only to be looked at
    for (int i = 1; i < 5; i++) shot(extra + L"\\look" + std::to_wstring(i) + L".png", 0, i);
    g_visuals.tint[kPet] = { kTintOwn, 190, 70, 100, 310, 80, 100 }; shot(extra + L"\\look_own.png", 0, 4);
    for (int i = 1; i < 3; i++) shot(extra + L"\\air" + std::to_wstring(i) + L".png", 1, i);
    for (int i = 0; i < 3; i++) shot(extra + L"\\screen" + std::to_wstring(i) + L".png", 2, i);
    for (int i = 0; i < kSkinCount; i++) { g_visuals.skin = i; MenuRefresh(); shot(extra + L"\\skin" + std::to_wstring(i) + L".png", 0, 5); }
    for (int i = 0; i < 3; i++) { g_visuals.skin = 1 + i; g_visuals.hat = i == 0 ? 1 : i == 1 ? 2 : 5; g_visuals.back = i == 2 ? 4 : 1; MenuRefresh(); shot(extra + L"\\skin_worn" + std::to_wstring(i) + L".png", 0, i == 0 ? 2 : i == 1 ? 0 : 3); }
    g_visuals.skin = 0; MenuRefresh();
    shot(extra + L"\\configs.png", 4, -1);
    printf("     menu cost: full %.2f ms, idle %.2f ms\n", MenuCost(false), MenuCost(true));
    MenuDestroy(GetModuleHandleW(nullptr));
    DestroyWindow(w);

    Stage st; if (!st.Open(1280, 720)) { puts("no Direct3D"); return 1; }
    VisualSettings v; StyleSettings y; v.net = 1; v.weather = 1; v.weatherDensity = 30;
    auto a = Party(1280, 720, false);
    for (Actor& q : a) { q.p.y -= 10; q.p.gy -= 10; q.p.ny -= 10; }
    SavePng(Lineup(st, Floor(1280, 720), a, v, y, 0.9f, true), 1280, 720, dir + L"\\cosmetics.png");
    std::vector<Actor> three;   // the three character pets close up
    for (int i = 0; i < 3; i++) { VisualSettings p; p.hat = p.halo = p.back = p.trail = p.aura = p.visor = p.ring = 0; p.pet = 7 + i; p.tint[kPet].src = i == 0 ? 9 : i == 1 ? 12 : 6; three.push_back(Dummy(i, 330.f + 400.f * i, 400, 420, p, L"", 0, false)); }
    v.weather = 0; v.watermark = 0;
    SavePng(Lineup(st, Floor(1280, 720), three, v, y, 0, false), 1280, 720, extra + L"\\pets.png");
    st.Close();
    return Total();
}

int main(int c, char** v) {
    SetConsoleOutputCP(CP_UTF8);
    std::string mode = c > 1 ? v[1] : "";
    if (mode == "net") return Net();
    if (mode == "live") return Live();
    if (c < 3) { puts("Usage: test.exe engine <game dir> | net | live | configs <dir> | menu <dir> | overlay <dir>"); return 2; }
    std::wstring dir = Wide(v[2]);
    if (mode == "engine") return Engine(dir);
    CreateDirectoryW(dir.c_str(), nullptr);
    if (mode == "configs") return Configs(dir);
    Gdiplus::GdiplusStartupInput gi; ULONG_PTR gt = 0; Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &g_png);
    if (mode == "overlay") return Overlay(dir);
    if (mode == "real") return Real(dir);
    if (mode == "menu") { std::wstring extra = c > 3 ? Wide(v[3]) : L"tmp_shots"; CreateDirectoryW(extra.c_str(), nullptr); return Menu(dir, extra); }
    return 2;
}
