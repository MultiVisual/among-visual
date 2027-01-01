// Game side of the exchange: publishes our look, matches the packets with players on the screen.
#include "scene.h"
#include "net_link.h"
#include "net_crypto.h"
#include <algorithm>
#include <map>

static NetLink g_link;
static UINT32 g_session, g_number;
static Look g_mine; static bool g_have; static volatile bool g_minimised;
static volatile LONG g_askFire; static ULONGLONG g_myFire; static BYTE g_fireCount, g_fireSeed;
static std::wstring g_code;   // compared only, the exchange gets its hash
static const int kCoolDown = 2000, kForget = 38000;

struct Friend { Look look{}; ULONGLONG heard = 0, fireAt = 0, lastFire = 0; LONG record = 0; bool fresh = true; };
static std::map<UINT64, Friend> g_friends;

bool SaluteNow() {
    ULONGLONG now = GetTickCount64();
    if (now - g_myFire < (ULONGLONG)kCoolDown) return false;
    InterlockedExchange(&g_askFire, 1);
    return true;
}
void OthersMinimised(bool yes) { g_minimised = yes; }
void OthersStop() {
    if (g_link) {
        InterlockedExchange(&g_link->on, 0);   // the launcher says goodbye for us
        NetRoom none{}; g_link->room.Write(none, GetTickCount());
    }
    g_link.Close();
    g_friends.clear(); g_have = false; g_code.clear();
}

static bool SameLook(Look a, Look b) { a.number = b.number = 0; a.fireAge = b.fireAge = 0; return memcmp(&a, &b, sizeof a) == 0; }

static void Listen(const RoomInfo& room, ULONGLONG now) {
    static LONG read[kSlots];
    for (int i = 0; i < kSlots; i++) {
        if (g_link->slots[i].number == read[i]) continue;
        Look l; DWORD at = 0;
        LONG n = g_link->slots[i].Read(l, &at);
        if (!n) continue;
        read[i] = n;
        if (Since((LONG)at) > kForget || !LookClean(l) || !l.who || l.who == room.me) continue;
        bool here = false;
        for (UINT64 p : room.people) here |= p == l.who;
        if (!here) continue;                                   // strangers to this lobby are ignored
        if (l.flags & kBye) { g_friends.erase(l.who); continue; }
        Friend& f = g_friends[l.who];
        bool restart = f.heard && f.look.session != l.session;
        if (f.heard && !restart && l.number < f.look.number) continue;
        bool shot = f.heard && !restart ? l.fireCount != f.look.fireCount : l.fireCount != 0;
        if (shot && l.fireAge < 40 && now - f.lastFire >= (ULONGLONG)kCoolDown) { f.fireAt = now - l.fireAge * 100ull; f.lastFire = now; }
        f.look = l; f.heard = now - (ULONGLONG)(std::max)(0, Since((LONG)at));
    }
    for (auto i = g_friends.begin(); i != g_friends.end();) {
        bool here = false;
        for (UINT64 p : room.people) here |= p == i->first;
        if (!here || now - i->second.heard > (ULONGLONG)kForget) i = g_friends.erase(i); else ++i;
    }
}

void OthersTick(const RoomInfo& room, const std::vector<Seen>& seen, Scene& out) {
    ULONGLONG now = GetTickCount64();
    VisualSettings v; int palette;
    { std::lock_guard<std::mutex> l(g_lock); v = g_visuals; palette = g_style.palette; }
    if (!g_session) { RandomBytes(&g_session, 4); g_session |= 1; }

    if (InterlockedExchange(&g_askFire, 0) && now - g_myFire >= (ULONGLONG)kCoolDown) { g_myFire = now; if (!++g_fireCount) g_fireCount = 1; RandomBytes(&g_fireSeed, 1); }

    Look mine = LookFrom(v, palette);
    mine.who = room.me; mine.session = g_session; mine.fireCount = g_fireCount; mine.fireSeed = g_fireSeed;
    bool open = g_link || g_link.Open(GetCurrentProcessId());
    bool on = open && v.net && !g_minimised, hosted = open && g_link->hostAlive && Since(g_link->hostAlive) < 5000;
    if (open) {
        if (g_link->on != (on ? 1 : 0)) InterlockedExchange(&g_link->on, on ? 1 : 0);
        static ULONGLONG roomAt; static std::vector<UINT64> people;
        bool share = on && !room.code.empty() && room.me;
        if (g_code != (share ? room.code : L"") || people != room.people || now - roomAt > 5000) {
            if (g_code != (share ? room.code : L"")) g_friends.clear();
            g_code = share ? room.code : L""; people = room.people; roomAt = now;
            NetRoom r{};
            if (share) {
                Digest h = RoomHash(room.code); memcpy(r.hash, h.b, 32); r.on = 1;
                for (UINT64 p : room.people) if (r.count < (UINT32)kPeople) r.people[r.count++] = p;
            }
            g_link->room.Write(r, GetTickCount());
        }
        if (share && (!g_have || !SameLook(mine, g_mine))) {
            g_mine = mine; g_mine.number = ++g_number; g_have = true;
            g_mine.fireAge = (UINT16)(std::min)(65535ull, (now - g_myFire) / 100);   // the launcher adds the time that passes from here
            g_link->mine.Write(g_mine, GetTickCount());
        }
        if (share) Listen(room, now); else g_friends.clear();
    }

    out.actors.clear();
    for (const Seen& p : seen) {
        Actor a; a.p = p;
        if (p.self || (p.id == room.me && room.me)) {
            a.look = mine; a.badge = false;
            if (now - g_myFire < 3300) a.fireAt = g_myFire;
            out.actors.push_back(a);
            continue;
        }
        auto f = g_friends.find(p.id);
        if (f == g_friends.end()) continue;
        a.look = f->second.look; a.badge = true; a.wear = v.showLooks != 0; a.tag = v.showTags != 0;
        if (v.showFires) a.fireAt = f->second.fireAt;
        out.actors.push_back(a);
    }

    std::wstring line;
    int lines = hosted ? (int)g_link->lines : 0;
    wchar_t b[96];
    if (!v.net) line = L"Выключено";
    else if (!hosted) line = L"Лаунчер закрыт, обмена нет";
    else if (!lines) line = L"Подключаюсь…";
    else if (g_code.empty()) { swprintf_s(b, L"Связь есть (%d %s), жду лобби", lines, lines == 1 ? L"брокер" : L"брокера"); line = b; }
    else { swprintf_s(b, L"Работает • С визуалами рядом: %d", (int)g_friends.size()); line = b; }
    std::lock_guard<std::mutex> l(g_lock);
    g_status.net = line; g_status.lines = v.net ? lines : 0; g_status.friends = (int)g_friends.size();
    if (g_status.state != out.state) {
        bool same = (g_status.state == kStateInGame && out.state == kStateMeeting) || (g_status.state == kStateMeeting && out.state == kStateInGame);
        if (!same) g_status.since = now;
        g_status.state = out.state;
    }
}
