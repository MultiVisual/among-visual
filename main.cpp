// The module inside the game: attach, hotkeys, the frame loop and a clean way out.
#include "engine.h"
#include "net_link.h"
#include "brand.h"
#include <stdarg.h>
#include <time.h>
#include <windowsx.h>
#include <algorithm>

std::mutex g_lock;
VisualSettings g_visuals;
StyleSettings g_style;
RuntimeStatus g_status;
HWND g_game;
volatile LONG g_inside;

static HINSTANCE g_inst;
static wchar_t g_ini[MAX_PATH], g_logPath[MAX_PATH];
static WNDPROC g_oldProc; static UINT g_msg;
static volatile LONG g_pending, g_started;
static volatile bool g_ready, g_failed, g_cleaned, g_subclassed, g_photo, g_worldOpen, g_chat;
static HANDLE g_evUnload, g_evReady, g_evMark;
static volatile ULONGLONG g_saveAt, g_frameAt;

void Log(const char* fmt, ...) {
    static std::mutex m; std::lock_guard<std::mutex> l(m);
    FILE* f = _wfopen(g_logPath, L"a"); if (!f) return;
    time_t t = time(nullptr); tm lt; localtime_s(&lt, &t);
    fprintf(f, "%02d:%02d:%02d ", lt.tm_hour, lt.tm_min, lt.tm_sec);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

static void Toast(const wchar_t* t) { std::lock_guard<std::mutex> l(g_lock); g_status.toast = t; g_status.toastAt = GetTickCount64(); }

static void Save() {
    VisualSettings v; StyleSettings y;
    { std::lock_guard<std::mutex> l(g_lock); v = g_visuals; y = g_style; }
    g_saveAt = 0;
    static bool told;
    if (!ConfigWrite(g_ini, v, y) && !told) { told = true; Log("settings could not be saved, error %lu", GetLastError()); }
}
void MenuSettingsChanged() { g_saveAt = GetTickCount64() + 500; }   // a dragged slider changes many times a second
void MenuOpened(HWND) {}
void MenuClosed(HWND) {}
void RequestUnload() { SetEvent(g_evUnload); }
void RequestPhoto() {
    g_photo = !g_photo;
    if (g_photo && MenuVisible()) MenuToggle(g_game);
}
void RequestShot() { OverlayShot(); }
void RequestFire() { if (!SaluteNow()) Toast(L"Салют ещё перезаряжается"); }

// ---- Unity's main thread: our message arrives in the game's own window procedure ----
static void OnMainThread() {
    static bool busy; if (busy) return;
    busy = true;
    try {
        if (!g_ready && !g_failed) {
            if (EngineInit(GetModuleHandleW(L"GameAssembly.dll"))) {
                std::wstring off;
                for (const Feature& f : EngineFeatures()) if (!f.ok) off += (off.empty() ? L"" : L", ") + std::wstring(f.name);
                g_ready = true;
                SetEvent(g_evReady);
                std::lock_guard<std::mutex> l(g_lock);
                g_status.ready = true; g_status.note = off;
            } else { g_failed = true; Log("this version of the game is not supported, only the HUD and the filters stay on"); SetEvent(g_evReady); std::lock_guard<std::mutex> l(g_lock); g_status.note = L"версия игры не поддерживается"; }
        } else if (g_ready) {
            EngineWish w; Scene s; RoomInfo room;
            { std::lock_guard<std::mutex> l(g_lock); w.v = g_visuals; }
            w.photo = g_photo;
            EngineFrame(w, s, room);
            g_worldOpen = s.worldVisible; g_chat = s.chat;
            { std::lock_guard<std::mutex> l(g_lock); g_status.zoomAllowed = EngineZoomAllowed(); }
            SceneSet(std::move(s));
        }
    } catch (...) { static int n; if (n++ < 10) Log("exception on the main thread"); SceneSet(Scene()); }
    busy = false;
}
void FrameWanted() {   // called by the render thread after every frame
    g_frameAt = GetTickCount64();
    if (g_game && !g_cleaned && !InterlockedCompareExchange(&g_pending, 1, 0) && !PostMessageW(g_game, g_msg, 0, 0)) InterlockedExchange(&g_pending, 0);
}

static LRESULT CALLBACK GameProc(HWND h, UINT m, WPARAM w, LPARAM l);
static void CleanUp(HWND h) {   // everything the mod changed goes back
    if (g_ready) {
        try { EngineShutdown(); } catch (...) { Log("clean-up: engine failed"); }
        try { OthersStop(); } catch (...) { Log("clean-up: exchange failed"); }
    }
    g_ready = false;
    if ((WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC) == GameProc) { SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)g_oldProc); g_subclassed = false; }
    g_cleaned = true;
}
static LRESULT CALLBACK GameProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Inside guard;
    if (m == g_msg) {
        if (w == 3) { if (!g_cleaned) CleanUp(h); return 0; }
        InterlockedExchange(&g_pending, 0);
        if (!g_cleaned) OnMainThread();
        return 0;
    }
    if (m == WM_MOUSEWHEEL && g_worldOpen && EngineZoomAllowed() && !MenuVisible()) {
        std::unique_lock<std::mutex> k(g_lock);
        if (g_visuals.zoomOn) {
            g_visuals.zoom = (std::max)(60, (std::min)(200, g_visuals.zoom + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 5 : -5)));
            k.unlock();
            MenuSettingsChanged();
            return 0;
        }
    }
    WNDPROC old = g_oldProc;
    if (m == WM_NCDESTROY) { SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)old); g_subclassed = false; g_game = nullptr; }
    return CallWindowProcW(old, h, m, w, l);
}

// ---- Hotkeys ----
static BOOL CALLBACK FindGame(HWND h, LPARAM out) {
    DWORD pid; GetWindowThreadProcessId(h, &pid); wchar_t c[64];
    if (pid == GetCurrentProcessId() && IsWindowVisible(h) && GetClassNameW(h, c, 64) && !wcscmp(c, L"UnityWndClass")) { *(HWND*)out = h; return FALSE; }
    return TRUE;
}
// A short tap. For Shift, Ctrl and Alt a second key pressed meanwhile means typing or a shortcut, so that does nothing.
struct Tap {
    bool down = false, clean = false, held[255] = {}; ULONGLONG at = 0; int key = 0;
    bool Hit(int k) {
        bool mod = k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU || (k >= VK_LSHIFT && k <= VK_RMENU);
        bool now = GetAsyncKeyState(k) < 0;
        if (k != key) { key = k; down = now; clean = false; return false; }   // just rebound: wait for the next press
        if (!mod) { bool hit = now && !down; down = now; return hit; }
        if (now && !down) { down = clean = true; at = GetTickCount64(); for (int i = 1; i < 255; i++) held[i] = GetAsyncKeyState(i) < 0; return false; }
        if (now && clean) for (int i = 1; i < 255; i++) {
            bool same = i == k || (i >= VK_SHIFT && i <= VK_MENU) || (i >= VK_LSHIFT && i <= VK_RMENU);
            if (!same && !held[i] && GetAsyncKeyState(i) < 0) { clean = false; break; }
        }
        if (!now && down) { down = false; return clean && GetTickCount64() - at < 500; }
        return false;
    }
};
static bool Printable(int k) { return (k >= '0' && k <= 'Z') || k == VK_SPACE || (k >= VK_NUMPAD0 && k <= VK_DIVIDE) || (k >= VK_OEM_1 && k <= VK_OEM_102) || k == VK_BACK || k == VK_RETURN; }

static void Keys() {
    static Tap menu, photo, fire, shot;
    VisualSettings v; { std::lock_guard<std::mutex> l(g_lock); v = g_visuals; }
    HWND fg = GetForegroundWindow();
    bool game = g_game && fg == g_game, ours = g_game && (game || (MenuVisible() && fg == MenuWindow()));
    auto free = [&](int k) { return ours && !MenuTyping() && !(g_chat && Printable(k)); };
    bool m = menu.Hit(v.menuKey), p = photo.Hit(v.photoKey), f = fire.Hit(v.fireKey), s = shot.Hit(v.shotKey);
    if (m && free(v.menuKey)) { if (g_photo) g_photo = false; else MenuToggle(g_game); }
    if (p && free(v.photoKey)) RequestPhoto();
    if (f && free(v.fireKey)) RequestFire();
    if (s && free(v.shotKey)) RequestShot();
}

static HANDLE NamedEvent(const wchar_t* what) { wchar_t n[80]; swprintf_s(n, APP_EVENT, what, GetCurrentProcessId()); return CreateEventW(nullptr, TRUE, FALSE, n); }
static ULONGLONG ProcessAgeMs() {
    FILETIME c, x, now; GetProcessTimes(GetCurrentProcess(), &c, &x, &x, &x); GetSystemTimeAsFileTime(&now);
    return (((ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) - ((ULONGLONG)c.dwHighDateTime << 32 | c.dwLowDateTime)) / 10000;
}

static DWORD WINAPI ModThread(void*) {
    g_cleaned = g_failed = g_photo = false; g_pending = 0;
    { VisualSettings v; StyleSettings y; ConfigRead(g_ini, v, y); std::lock_guard<std::mutex> l(g_lock); g_visuals = v; g_style = y; g_status = RuntimeStatus(); }
    Log("Among Visual %ls connected", APP_VERSION);
    if (ProcessAgeMs() < 20000) WaitForSingleObject(g_evUnload, 4000);   // let a game that is just starting settle first
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    g_msg = RegisterWindowMessageW(L"AmongVisual.Tick");
    MenuCreate(g_inst);
    OverlayInstall();
    NetLink link; link.Open(GetCurrentProcessId());   // this thread's own view: heartbeats go on while the game is loading
    HANDLE host = nullptr; DWORD hostPid = 0;
    ULONGLONG shownAt = GetTickCount64(), refreshAt = 0;
    while (WaitForSingleObject(g_evUnload, 0) != WAIT_OBJECT_0) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        ULONGLONG now = GetTickCount64();
        if (!g_game && GetModuleHandleW(L"GameAssembly.dll")) {
            HWND w = nullptr; EnumWindows(FindGame, (LPARAM)&w);
            if (w) {
                g_oldProc = (WNDPROC)GetWindowLongPtrW(w, GWLP_WNDPROC); g_subclassed = true;
                SetWindowLongPtrW(w, GWLP_WNDPROC, (LONG_PTR)GameProc);
                g_game = w;
                Log("attached to the game window");
            }
        }
        if (now - g_frameAt > 250) FrameWanted();       // no picture right now (minimised, loading): keep the exchange going
        if (!g_game || !IsIconic(g_game)) shownAt = now;
        bool away = now - shownAt > 30000;
        OthersMinimised(away);
        if (link) {
            InterlockedExchange(&link->gameAlive, TickNow());
            if (away && link->on) InterlockedExchange(&link->on, 0);
            // The launcher owns the connection: once it is gone, by any reason, the mod leaves as well.
            DWORD pid = (DWORD)link->hostPid;
            if (pid && pid != hostPid) { if (host) CloseHandle(host); host = OpenProcess(SYNCHRONIZE, FALSE, pid); hostPid = pid; }
            if (host && WaitForSingleObject(host, 0) == WAIT_OBJECT_0 && (DWORD)link->hostPid == hostPid) { Log("the launcher is closed"); SetEvent(g_evUnload); }
        }
        Keys();
        if (LONG r = InterlockedExchange(&g_shotDone, 0)) Toast(r > 0 ? L"Кадр скопирован в буфер обмена" : L"Кадр не получилось скопировать");
        if (g_saveAt && now > g_saveAt) Save();
        if (MenuVisible() && now - refreshAt > 400) { refreshAt = now; MenuRefresh(); }
        MenuFrame();
        MsgWaitForMultipleObjects(1, &g_evUnload, FALSE, 8, QS_ALLINPUT);
    }

    // ---- Leaving: first the game's main thread, then the drawing, then the module itself ----
    Log("disconnecting");
    if (g_saveAt) Save();
    if (MenuVisible()) MenuToggle(g_game);
    ULONGLONG asked = 0;
    while (g_game && !g_cleaned) {   // the main thread can be busy loading, so wait as long as it takes
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        if (GetTickCount64() - asked > 1000) { asked = GetTickCount64(); PostMessageW(g_game, g_msg, 3, 0); }
        Sleep(15);
    }
    bool free = OverlayRemove() && !g_subclassed;
    MenuDestroy(g_inst);
    if (host) CloseHandle(host);
    link.Close();
    for (int i = 0; i < 500 && g_inside; i++) Sleep(10);
    if (g_inside) free = false;
    Sleep(300);   // the last few instructions after the counter drops
    Log(free ? "removed from the game completely" : "switched off; another overlay is hooked on top, so the idle module stays until the game closes");
    g_game = nullptr;
    CloseHandle(g_evReady); CloseHandle(g_evMark); CloseHandle(g_evUnload);
    InterlockedExchange(&g_started, 0);
    if (free) FreeLibraryAndExitThread(g_inst, 0);
    return 0;
}

// The launcher installs this as an ordinary Windows message hook on the game's window thread; Windows itself loads the DLL there.
extern "C" __declspec(dllexport) LRESULT CALLBACK AmongVisualHook(int code, WPARAM w, LPARAM l) {
    Inside guard;
    if (g_logPath[0] && !InterlockedCompareExchange(&g_started, 1, 0)) {
        HMODULE self;   // every session holds the module once and releases only its own hold, so reconnecting right away is safe
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&AmongVisualHook, &self);
        g_evUnload = NamedEvent(L"Unload"); g_evReady = NamedEvent(L"Ready"); g_evMark = NamedEvent(APP_MARK);
        if (HANDLE t = CreateThread(nullptr, 0, ModThread, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return CallNextHookEx(nullptr, code, w, l);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, void*) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    g_inst = inst;
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    const wchar_t* slash = wcsrchr(p, L'\\');
    if (!slash || _wcsicmp(slash + 1, APP_GAME_EXE)) return TRUE;   // loaded by the launcher itself: do nothing
    g_folder = DefaultConfigFolder();
    swprintf_s(g_ini, L"%s%s", g_folder.c_str(), APP_INI_NAME);
    swprintf_s(g_logPath, L"%s%s.log", g_folder.c_str(), APP_FOLDER);
    return TRUE;
}
