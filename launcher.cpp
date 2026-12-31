// Sunset-Glass Win32 launcher (460x424, DPI-aware, dark title bar, 4 sunset orbs, glass card).
// Connects the module to a running game, takes it out again and carries the exchange with friends.
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include <dwmapi.h>
#include <stdio.h>
#include <string>
#include "brand.h"
#include "assets.h"
#include "measure.h"
#include "net_host.h"
#include <memory>
#include <stdarg.h>

using namespace Gdiplus;

// ---- Game: connected with an ordinary Windows message hook, no files of the game are touched ----
struct Game { HWND wnd = nullptr; DWORD pid = 0, tid = 0; };
static DWORD g_onlyPid;   // command line only
static BOOL CALLBACK Find(HWND h, LPARAM out) {
    wchar_t c[64];
    if (!IsWindowVisible(h) || !GetClassNameW(h, c, 64) || wcscmp(c, L"UnityWndClass")) return TRUE;
    Game g; g.wnd = h; g.tid = GetWindowThreadProcessId(h, &g.pid);
    if (g_onlyPid && g.pid != g_onlyPid) return TRUE;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, g.pid);
    if (!p) return TRUE;
    wchar_t e[MAX_PATH] = L""; DWORD n = MAX_PATH;
    QueryFullProcessImageNameW(p, 0, e, &n); CloseHandle(p);
    const wchar_t* s = wcsrchr(e, L'\\');
    if (!s || _wcsicmp(s + 1, APP_GAME_EXE)) return TRUE;
    *(Game*)out = g;
    return FALSE;
}
static Game FindGame() { Game g; EnumWindows(Find, (LPARAM)&g); return g; }
static HANDLE Event(const wchar_t* what, DWORD pid) { wchar_t n[80]; swprintf_s(n, APP_EVENT, what, pid); return OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, n); }
static bool Exists(const wchar_t* what, DWORD pid) { HANDLE h = Event(what, pid); if (h) CloseHandle(h); return h != nullptr; }
static bool Ready(DWORD pid) { HANDLE h = Event(L"Ready", pid); bool r = h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0; if (h) CloseHandle(h); return r; }

static std::wstring Clean() {   // empty = fine
    Game g = FindGame(); if (!g.wnd) return L"";
    HANDLE h = Event(L"Unload", g.pid); if (!h) return L"";
    SetEvent(h); CloseHandle(h);
    for (int i = 0; i < 600; i++) { if (!Exists(L"Unload", g.pid)) return L""; Sleep(50); }
    return L"Игра занята загрузкой. Мод уберётся, как только она освободится.";
}
static std::wstring Connect() {
    Game g = FindGame(); if (!g.wnd) return L"Игра не запущена.";
    if (Exists(L"Unload", g.pid)) {   // an older version makes room first
        if (Exists(APP_MARK, g.pid)) return L"";
        std::wstring e = Clean(); if (!e.empty()) return e;
        Sleep(300);
    }
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring dll(p, wcsrchr(p, L'\\') + 1); dll += APP_DLL;
    HMODULE m = LoadLibraryW(dll.c_str()); if (!m) return L"Рядом с программой нет " APP_DLL L".";
    HOOKPROC proc = (HOOKPROC)GetProcAddress(m, "AmongVisualHook");
    HHOOK h = proc ? SetWindowsHookExW(WH_GETMESSAGE, proc, m, g.tid) : nullptr;
    DWORD err = GetLastError(); bool ok = false;
    if (h) {
        for (int i = 0; i < 200 && !(ok = Exists(L"Unload", g.pid)) && IsWindow(g.wnd); i++) { PostMessageW(g.wnd, WM_NULL, 0, 0); Sleep(50); }
        UnhookWindowsHookEx(h); PostMessageW(g.wnd, WM_NULL, 0, 0);
    }
    FreeLibrary(m);
    if (ok) return L"";
    return err == ERROR_ACCESS_DENIED ? L"Игра запущена от администратора. Запусти так же и эту программу." : L"Игра не отвечает. Подожди, пока она загрузится, и попробуй ещё раз.";
}

static wchar_t g_logPath[MAX_PATH];
void Log(const char* fmt, ...) {
    static std::mutex m; std::lock_guard<std::mutex> l(m);
    FILE* f = g_logPath[0] ? _wfopen(g_logPath, L"a") : nullptr; if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d [launcher] ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}
static void LogOpen() {
    wchar_t base[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH);
    if (!n || n > MAX_PATH - 80) return;
    std::wstring d = std::wstring(base) + L"\\MultiVisuals"; CreateDirectoryW(d.c_str(), nullptr);
    d += L"\\" APP_FOLDER; CreateDirectoryW(d.c_str(), nullptr);
    swprintf_s(g_logPath, L"%s\\%s.log", d.c_str(), APP_FOLDER);
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (GetFileAttributesExW(g_logPath, GetFileExInfoStandard, &a) && a.nFileSizeLow > 512 * 1024)
        MoveFileExW(g_logPath, (std::wstring(g_logPath) + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);
}

// ---- Shared Sunset-Glass Launcher UI ----
static const int W = 460, H = 424;
static float K = 1.f;
static HWND g_wnd;
static Bitmap* g_logo;
static bool g_hot, g_pressed, g_focus, g_leaving;
static ULONGLONG g_shownAt;
static volatile LONG g_busy;
static std::wstring g_note;
static int g_state = -1; // 0 no game, 1 found, 2 connecting, 3 active, 4 other version
static const RectF kButton(40.f, 334.f, 380.f, 50.f);
static const Color cSun(255, 255, 176, 58), cDusk(255, 255, 56, 124), cMuted(255, 196, 198, 205);

static void Round(GraphicsPath& p, float x, float y, float w, float h, float r) {
    float d = (std::min)(r * 2.f, (std::min)(w, h));
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}

static void Rim(Graphics& g, float x, float y, float w, float h, float r, int a) {
    GraphicsPath p; Round(p, x + 0.5f, y + 0.5f, w - 1.f, h - 1.f, r);
    LinearGradientBrush b(RectF(x - 1, y - 1, w + 2, h + 2), Color(255, 255, 255, 255), Color(255, 255, 255, 255), 55.f, FALSE);
    Color c[] = { Color((BYTE)a, 255, 255, 255), Color((BYTE)(a / 6), 255, 255, 255), Color((BYTE)(a / 8), 255, 255, 255), Color((BYTE)(a / 2), 255, 255, 255) };
    REAL at[] = { 0, 0.4f, 0.7f, 1 };
    b.SetInterpolationColors(c, at, 4);
    Pen n(&b, 1.3f);
    g.DrawPath(&n, &p);
}

static void Light(Graphics& g, float x, float y, float r, Color c) {
    GraphicsPath p; p.AddEllipse(x - r, y - r, r * 2, r * 2);
    PathGradientBrush b(&p); b.SetCenterColor(c);
    Color none(0, c.GetR(), c.GetG(), c.GetB()); int n = 1;
    b.SetSurroundColors(&none, &n); b.SetBlendBellShape(1.f);
    g.FillPath(&b, &p);
}

static FontFamily& Face() {
    static FontFamily a(L"Bahnschrift"), b(L"Segoe UI");
    return a.IsAvailable() ? a : b;
}

static CapLine Caps(float size) {
    static float s[8]; static CapLine c[8]; static int n;
    for (int i = 0; i < n; i++) if (s[i] == size) return c[i];
    Font f(&Face(), size, FontStyleRegular, UnitPixel);
    CapLine r = MeasureCaps(f, size, K);
    r.mid /= K; r.cap /= K;
    if (n < 8) { s[n] = size; c[n++] = r; }
    return r;
}

static float Wide(Graphics& g, const std::wstring& t, float size) {
    Font f(&Face(), size, FontStyleRegular, UnitPixel);
    RectF r; g.MeasureString(t.c_str(), -1, &f, PointF(0, 0), StringFormat::GenericTypographic(), &r);
    return r.Width;
}

static void Write(Graphics& g, const std::wstring& t, float size, Color c, float x, float cy, bool center = false) {
    Font f(&Face(), size, FontStyleRegular, UnitPixel);
    SolidBrush b(c);
    if (center) x -= Wide(g, t, size) / 2.f;
    g.DrawString(t.c_str(), -1, &f,
        PointF(floorf(x * K + 0.5f) / K, floorf((cy - Caps(size).mid) * K + 0.5f) / K),
        StringFormat::GenericTypographic(), &b);
}

static void Lines(Graphics& g, const std::wstring& t, float size, Color c, float x, float cy, float w, float step) {
    std::wstring line;
    for (size_t a = 0; a < t.size();) {
        size_t b = t.find(L' ', a);
        if (b == std::wstring::npos) b = t.size();
        std::wstring word = t.substr(a, b - a);
        std::wstring next = line.empty() ? word : line + L" " + word;
        if (!line.empty() && Wide(g, next, size) > w) { Write(g, line, size, c, x, cy); cy += step; line = word; }
        else line = next;
        a = b + 1;
    }
    Write(g, line, size, c, x, cy);
}

static void Button(Graphics& g, const wchar_t* text, bool on, bool bright) {
    float in = g_pressed && on ? 2.f : 0.f;
    float x = kButton.X + in, y = kButton.Y + in, w = kButton.Width - in * 2.f, h = kButton.Height - in * 2.f, r = h / 2.f;
    {
        GraphicsPath p; Round(p, x + 0.5f, y + 0.5f, w - 1.f, h - 1.f, r);
        Color a = !on ? Color(34, 255, 255, 255) : bright ? cSun : Color(56, 255, 255, 255);
        Color b = on && bright ? cDusk : a;
        LinearGradientBrush f(RectF(x - 1, y, w + 2, h), a, b, LinearGradientModeHorizontal);
        g.FillPath(&f, &p);
    }
    if (on) {
        GraphicsPath p; Round(p, x + r * 0.42f, y + 2, w - r * 0.84f, h * 0.46f, h * 0.23f);
        LinearGradientBrush f(RectF(x, y - 1, w, h * 0.5f + 4),
            Color(g_hot ? 120 : 76, 255, 255, 255), Color(6, 255, 255, 255), LinearGradientModeVertical);
        g.FillPath(&f, &p);
    }
    Rim(g, x, y, w, h, r, on ? 220 : 90);
    if (g_focus && on) {
        GraphicsPath p; Round(p, x + 5, y + 5, w - 10, h - 10, r);
        Pen n(Color(255, 255, 255, 255)); g.DrawPath(&n, &p);
    }
    Write(g, text, 19, !on ? Color(255, 150, 152, 160) : bright ? Color(255, 38, 18, 14) : Color(255, 250, 248, 244),
        x + w / 2.f, y + h / 2.f, true);
}

static bool Enabled() { return !g_busy && g_state > 0 && g_state != 2; }

static void Paint(HDC dc) {
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.ScaleTransform(K, K);
    g.Clear(Color(255, 17, 18, 22));
    Light(g, W * 0.86f, H * 0.05f, W * 0.62f, Color(235, 255, 150, 48));
    Light(g, W * 0.08f, H * 0.30f, W * 0.52f, Color(200, 238, 44, 96));
    Light(g, W * 0.92f, H * 1.02f, W * 0.60f, Color(170, 240, 60, 72));
    Light(g, W * 0.30f, H * 1.10f, W * 0.40f, Color(120, 255, 170, 60));

    float x = 18.f, y = 156.f, w = W - 36.f, h = H - 174.f, r = 34.f;
    for (int i = 6; i > 0; i--) {
        GraphicsPath p; Round(p, x - i, y - i + 3, w + i * 2, h + i * 2, r + i);
        SolidBrush b(Color(9, 0, 0, 0)); g.FillPath(&b, &p);
    }
    {
        GraphicsPath p; Round(p, x, y, w, h, r);
        LinearGradientBrush b(RectF(x, y - 1, w, h + 2), Color(158, 22, 22, 27), Color(188, 13, 14, 18), LinearGradientModeVertical);
        g.FillPath(&b, &p);
    }
    Rim(g, x, y, w, h, r, 210);

    if (g_logo) {
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        g.DrawImage(g_logo, RectF(16.f, 6.f, 140.f * g_logo->GetWidth() / g_logo->GetHeight(), 140.f));
        g.SetPixelOffsetMode(PixelOffsetModeDefault);
    }
    float gap = 36.f, first = 76.f - (gap + (Caps(15).cap - Caps(32).cap) / 2.f) / 2.f;
    Write(g, APP_NAME, 32, Color(255, 255, 255, 255), 176.f, first);
    Write(g, APP_SUBTITLE, 15, Color(255, 255, 238, 226), 176.f, first + gap);

    static const wchar_t* title[] = {
        L"Игра не запущена", L"Игра найдена", L"Подключаюсь…", L"Визуалы работают", L"В игре другая версия"
    };
    static const wchar_t* hint[] = {
        L"Запусти Among Us, и кнопка станет активной.",
        L"Дождись главного меню или зайди в лобби и нажми кнопку. Перезапускать игру не нужно.",
        L"Подожди несколько секунд.",
        L"В игре коротко нажми правый Shift, откроется меню. Это окно держи открытым: вместе с ним мод уходит из игры.",
        L"Нажми кнопку, и вместо неё включится эта версия."
    };
    int s = g_state < 0 ? 0 : g_state;
    SolidBrush d(s == 0 ? cMuted : s == 3 ? Color(255, 150, 214, 110) : cSun);
    g.FillEllipse(&d, 40.f, 180.5f, 11.f, 11.f);
    Write(g, title[s], 19, Color(255, 250, 248, 244), 62.f, 186.f);
    Lines(g, g_note.empty() ? hint[s] : g_note, 15,
        g_note.empty() ? cMuted : Color(255, 255, 150, 138), 40.f, 220.f, 380.f, 20.f);
    Button(g, g_busy ? (g_leaving ? L"Отключаю…" : L"Подключаю…")
        : s == 3 ? L"Отключить от игры" : s == 4 ? L"Подключить эту версию" : L"Подключить к игре",
        Enabled(), s != 3);
}

static DWORD WINAPI Work(void* clean) {
    auto* r = new std::wstring(clean ? Clean() : Connect());
    PostMessageW(g_wnd, WM_APP, 0, (LPARAM)r);
    return 0;
}

static std::unique_ptr<NetHost> g_net;   // lives as long as the module is inside the game
static void Refresh() {
    static DWORD pid;
    Game g = FindGame();
    if (g.pid != pid) { pid = g.pid; if (!g_busy && !g_note.empty()) { g_note.clear(); g_state = -1; } }
    int s = !g.wnd ? 0 : !Exists(L"Unload", g.pid) ? 1 : !Exists(APP_MARK, g.pid) ? 4 : Ready(g.pid) ? 3 : 2;
    bool serve = s == 2 || s == 3;
    if (g_net && (!serve || g_net->Game() != g.pid)) g_net.reset();
    if (serve && !g_net) g_net = std::make_unique<NetHost>(g.pid);
    if (s != g_state) { g_state = s; InvalidateRect(g_wnd, nullptr, FALSE); }
}

static void Go() {
    if (!Enabled() || InterlockedExchange(&g_busy, 1)) return;
    g_note.clear(); g_leaving = (g_state == 3);
    CloseHandle(CreateThread(nullptr, 0, Work, g_leaving ? (void*)1 : nullptr, 0, nullptr));
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static bool On(LPARAM l) { return Enabled() && kButton.Contains(GET_X_LPARAM(l) / K, GET_Y_LPARAM(l) / K); }

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT p; HDC dc = BeginPaint(h, &p);
        RECT r; GetClientRect(h, &r);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bm = CreateCompatibleBitmap(dc, r.right, r.bottom);
        HGDIOBJ o = SelectObject(mem, bm);
        Paint(mem);
        BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, o); DeleteObject(bm); DeleteDC(mem);
        EndPaint(h, &p);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: Refresh(); return 0;
    case WM_APP: {
        auto r = (std::wstring*)l; g_note = *r; delete r;
        InterlockedExchange(&g_busy, 0); g_state = -1; Refresh(); return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(nullptr, g_hot ? IDC_HAND : IDC_ARROW)); return TRUE; }
        break;
    case WM_MOUSEMOVE: {
        bool n = On(l);
        if (n != g_hot) { g_hot = n; InvalidateRect(h, nullptr, FALSE); }
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE: g_hot = g_pressed = false; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: g_focus = false; g_pressed = GetTickCount64() - g_shownAt > 500 && On(l); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { bool go = g_pressed && On(l); g_pressed = false; InvalidateRect(h, nullptr, FALSE); if (go) Go(); return 0; }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) PostMessageW(h, WM_CLOSE, 0, 0);
        else if (w == VK_TAB) { g_focus = true; InvalidateRect(h, nullptr, FALSE); }
        else if ((w == VK_RETURN || w == VK_SPACE) && g_focus) Go();
        return 0;
    case WM_CLOSE:   // the mod leaves together with its window
        ShowWindow(h, SW_HIDE); KillTimer(h, 1);
        Clean();
        g_net.reset();
        DestroyWindow(h);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void LoadLogo(HINSTANCE inst) {
    HRSRC r = FindResourceW(inst, MAKEINTRESOURCEW(RES_LOGO), RT_RCDATA);
    HGLOBAL d = r ? LoadResource(inst, r) : nullptr;
    if (!d) return;
    DWORD n = SizeofResource(inst, r);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n);
    if (!h) return;
    memcpy(GlobalLock(h), LockResource(d), n); GlobalUnlock(h);
    IStream* s = nullptr;
    if (SUCCEEDED(CreateStreamOnHGlobal(h, TRUE, &s))) g_logo = new Bitmap(s);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
#ifndef LAUNCHER_TEST
    LogOpen();
    if (__argc == 2) return 2;   // a command without a process id must not open the window
    if (__argc > 2) {   // AmongVisual.exe connect|clean <process id>
        g_onlyPid = _wtoi(__wargv[2]);
        if (!g_onlyPid) return 2;
        return (!wcscmp(__wargv[1], L"connect") ? Connect() : Clean()).empty() ? 0 : 1;
    }
    CreateMutexW(nullptr, FALSE, APP_MUTEX);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND o = FindWindowW(APP_LAUNCHER_CLASS, nullptr)) { ShowWindow(o, SW_RESTORE); SetForegroundWindow(o); return 0; }
    }
#endif
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR tok; GdiplusStartupInput in; GdiplusStartup(&tok, &in, nullptr);
    LoadLogo(inst);
    K = GetDpiForSystem() / 96.f;
    int w = (int)(W * K), h = (int)(H * K);
#ifdef LAUNCHER_TEST
    CLSID png; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    const wchar_t* outDir = __argc > 1 ? __wargv[1] : L".";
    for (int i = 0; i < 5; i++) {
        g_state = i; g_hot = (i == 1);
        Bitmap b(w, h, PixelFormat32bppRGB);
        { Graphics g(&b); HDC d = g.GetHDC(); Paint(d); g.ReleaseHDC(d); }
        wchar_t f[MAX_PATH]; if (i == 1) swprintf_s(f, L"%s\\launcher.png", outDir); else if (__argc > 2) swprintf_s(f, L"%s\\launcher%d.png", __wargv[2], i); else continue;
        b.Save(f, &png, nullptr);
    }
    return 0;
#endif
    WNDCLASSW c{};
    c.lpfnWndProc = Proc; c.hInstance = inst; c.lpszClassName = APP_LAUNCHER_CLASS;
    c.hCursor = LoadCursor(nullptr, IDC_ARROW); c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP));
    RegisterClassW(&c);
    DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r{ 0, 0, w, h }; AdjustWindowRectExForDpi(&r, st, FALSE, 0, GetDpiForSystem());
    w = r.right - r.left; h = r.bottom - r.top;
    g_wnd = CreateWindowExW(0, c.lpszClassName, APP_NAME, st,
        (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2,
        w, h, nullptr, nullptr, inst, nullptr);
    BOOL dark = TRUE; DwmSetWindowAttribute(g_wnd, 20, &dark, sizeof dark);
    SetTimer(g_wnd, 1, 700, nullptr);
    Refresh();
    ShowWindow(g_wnd, SW_SHOW);
    g_shownAt = GetTickCount64();
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
