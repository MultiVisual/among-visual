// INI settings & named shareable profiles stored under %AppData%\MultiVisuals\<APP_FOLDER>\configs\.
#include "look.h"
#include "brand.h"
#include <algorithm>
#include <shlobj.h>

std::wstring g_folder, g_configNote, g_configName;
std::vector<std::wstring> g_configs;

static const struct { const wchar_t* key; int VisualSettings::* f; int lo, hi; } kVisKeys[] = {
    { L"hat", &VisualSettings::hat, 0, 5 },
    { L"halo", &VisualSettings::halo, 0, 1 },
    { L"back", &VisualSettings::back, 0, 5 },
    { L"trail", &VisualSettings::trail, 0, 3 },
    { L"aura", &VisualSettings::aura, 0, 1 },
    { L"visor", &VisualSettings::visor, 0, 1 },
    { L"ring", &VisualSettings::ring, 0, 1 },
    { L"pet", &VisualSettings::pet, 0, 9 },
    { L"skin", &VisualSettings::skin, 0, 2 },
    { L"scale", &VisualSettings::scale, 70, 130 },
    { L"lift", &VisualSettings::raise, 0, 40 },
    { L"status", &VisualSettings::status, 0, 6 },
    { L"fire_style", &VisualSettings::fireStyle, 0, 1 },
    { L"fire_win", &VisualSettings::fireWin, 0, 1 },
    { L"fire_meeting", &VisualSettings::fireMeeting, 0, 1 },
    { L"vibe", &VisualSettings::vibe, 0, 5 },
    { L"vibe_power", &VisualSettings::vibePower, 0, 100 },
    { L"bright", &VisualSettings::bright, 85, 115 },
    { L"contrast", &VisualSettings::contrast, 80, 130 },
    { L"saturation", &VisualSettings::saturation, 40, 160 },
    { L"bloom", &VisualSettings::bloom, 0, 100 },
    { L"vignette", &VisualSettings::vignette, 0, 100 },
    { L"weather", &VisualSettings::weather, 0, 4 },
    { L"weather_density", &VisualSettings::weatherDensity, 0, 100 },
    { L"weather_speed", &VisualSettings::weatherSpeed, 0, 100 },
    { L"map_snow", &VisualSettings::mapSnow, 0, 1 },
    { L"map_snow_deep", &VisualSettings::mapSnowDeep, 20, 100 },
    { L"prints", &VisualSettings::prints, 0, 1 },
    { L"print_life", &VisualSettings::printLife, 5, 60 },
    { L"zoom_on", &VisualSettings::zoomOn, 0, 1 },
    { L"zoom", &VisualSettings::zoom, 60, 200 },
    { L"watermark", &VisualSettings::watermark, 0, 1 },
    { L"fps", &VisualSettings::fps, 0, 1 },
    { L"clock", &VisualSettings::clock, 0, 1 },
    { L"net_pill", &VisualSettings::netPill, 0, 1 },
    { L"timer", &VisualSettings::timer, 0, 1 },
    { L"hud_corner", &VisualSettings::hudCorner, 0, 3 },
    { L"hud_opacity", &VisualSettings::hudOpacity, 20, 100 },
    { L"crosshair", &VisualSettings::crosshair, 0, 3 },
    { L"crosshair_size", &VisualSettings::crosshairSize, 4, 28 },
    { L"photo_bars", &VisualSettings::photoBars, 0, 1 },
    { L"photo_game_hud", &VisualSettings::photoGameHud, 0, 1 },
    { L"menu_key", &VisualSettings::menuKey, 1, 254 },
    { L"photo_key", &VisualSettings::photoKey, 1, 254 },
    { L"fire_key", &VisualSettings::fireKey, 1, 254 },
    { L"shot_key", &VisualSettings::shotKey, 1, 254 },
    { L"net", &VisualSettings::net, 0, 1 },
    { L"show_looks", &VisualSettings::showLooks, 0, 1 },
    { L"show_fires", &VisualSettings::showFires, 0, 1 },
    { L"show_tags", &VisualSettings::showTags, 0, 1 },
    { L"show_badge", &VisualSettings::showBadge, 0, 1 },
};
static const wchar_t* const kTintKeys[kParts] = { L"color_hat", L"color_halo", L"color_back", L"color_trail", L"color_aura", L"color_visor", L"color_ring", L"color_pet" };

static const struct { const wchar_t* key; int StyleSettings::* f; int lo, hi; } kStyleKeys[] = {
    { L"palette",       &StyleSettings::palette, 0,  14  },
    { L"color_move",    &StyleSettings::move,    0,  2   },
    { L"glass_density", &StyleSettings::dark,    0,  100 },
    { L"menu_size",     &StyleSettings::size,    80, 125 },
    { L"winter",        &StyleSettings::snow,    0,  1   },
};

std::wstring DefaultConfigFolder() {
    wchar_t base[MAX_PATH] = L"";
    if (ExpandEnvironmentStringsW(L"%APPDATA%", base, MAX_PATH) == 0 || !base[0]) {
        GetModuleFileNameW(nullptr, base, MAX_PATH);
        wchar_t* slash = wcsrchr(base, L'\\');
        if (slash) *slash = 0;
    }
    std::wstring dir = std::wstring(base) + L"\\MultiVisuals\\" + APP_FOLDER + L"\\";
    SHCreateDirectoryExW(nullptr, (dir + L"configs").c_str(), nullptr);
    return dir;
}

template <class T, class K>
static void ReadPart(const wchar_t* section, const K& keys, T& to, const std::wstring& file) {
    for (auto& k : keys) {
        int val = (int)GetPrivateProfileIntW(section, k.key, to.*k.f, file.c_str());
        to.*k.f = (std::max)(k.lo, (std::min)(k.hi, val));
    }
}

template <class T, class K>
static void ClampPart(const K& keys, T& to) { for (auto& k : keys) to.*k.f = (std::max)(k.lo, (std::min)(k.hi, to.*k.f)); }
void ConfigClamp(VisualSettings& v, StyleSettings& y) {
    ClampPart(kVisKeys, v);
    ClampPart(kStyleKeys, y);
    auto lim = [](int& x, int hi) { x = (std::max)(0, (std::min)(hi, x)); };
    for (Tint& t : v.tint) {
        if (t.src < 0 || t.src > kTintMenu) t.src = kTintMenu;
        lim(t.h1, 359); lim(t.h2, 359); lim(t.s1, 100); lim(t.s2, 100); lim(t.v1, 100); lim(t.v2, 100);
    }
    std::wstring tag = TagClean(v.tag, 16);
    memset(v.tag, 0, sizeof v.tag);
    memcpy(v.tag, tag.data(), tag.size() * sizeof(wchar_t));
}

bool ConfigRead(const std::wstring& file, VisualSettings& v, StyleSettings& y) {
    wchar_t any[8];
    if (!GetPrivateProfileSectionW(L"visuals", any, 8, file.c_str()) &&
        !GetPrivateProfileSectionW(L"style", any, 8, file.c_str()))
        return false;
    v = VisualSettings();
    y = StyleSettings();
    ReadPart(L"visuals", kVisKeys, v, file);
    ReadPart(L"style", kStyleKeys, y, file);
    wchar_t b[96];
    for (int i = 0; i < kParts; i++) {
        Tint t;
        GetPrivateProfileStringW(L"visuals", kTintKeys[i], L"", b, 96, file.c_str());
        if (swscanf_s(b, L"%d,%d,%d,%d,%d,%d,%d", &t.src, &t.h1, &t.s1, &t.v1, &t.h2, &t.s2, &t.v2) == 7) v.tint[i] = t;
    }
    GetPrivateProfileStringW(L"visuals", L"tag", L"", b, 96, file.c_str());   // hex: the file stays plain ASCII
    for (int i = 0; i < kTagMax && wcslen(b) >= (size_t)(i + 1) * 4; i++) {
        unsigned c = 0;
        if (swscanf_s(b + i * 4, L"%4x", &c) != 1) break;
        v.tag[i] = (wchar_t)c;
    }
    ConfigClamp(v, y);
    return true;
}

template <class T, class K>
static void WritePart(std::string& out, const char* section, const K& keys, const T& from) {
    out += "[";
    out += section;
    out += "]\r\n";
    for (auto& k : keys) {
        char b[96];
        sprintf_s(b, "%ls=%d\r\n", k.key, from.*k.f);
        out += b;
    }
}

// Atomic write: write to .part file then swap in so a crash never truncates user configs.
bool ConfigWrite(const std::wstring& file, const VisualSettings& v, const StyleSettings& y) {
    std::string t;
    WritePart(t, "visuals", kVisKeys, v);
    char b[128];
    for (int i = 0; i < kParts; i++) {
        const Tint& c = v.tint[i];
        sprintf_s(b, "%ls=%d,%d,%d,%d,%d,%d,%d\r\n", kTintKeys[i], c.src, c.h1, c.s1, c.v1, c.h2, c.s2, c.v2);
        t += b;
    }
    t += "tag=";
    for (wchar_t c : TagClean(v.tag, 16)) { sprintf_s(b, "%04X", c); t += b; }
    t += "\r\n";
    WritePart(t, "style", kStyleKeys, y);
    std::wstring part = file + L".part";
    HANDLE h = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = WriteFile(h, t.data(), (DWORD)t.size(), &n, nullptr) && n == t.size();
    CloseHandle(h);
    if (ok) ok = MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
    if (!ok) {
        DWORD e = GetLastError();
        DeleteFileW(part.c_str());
        SetLastError(e);
    }
    return ok;
}

static std::wstring EnsureFolder() {
    if (g_folder.empty()) g_folder = DefaultConfigFolder();
    return g_folder;
}
static std::wstring Dir() { return EnsureFolder() + L"configs"; }
static std::wstring At(const std::wstring& name) { return Dir() + L"\\" + name + L".ini"; }
static bool Same(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}

static bool Failed() {
    DWORD e = GetLastError();
    g_configNote = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? L"Файла уже нет"
        : e == ERROR_DISK_FULL ? L"На диске нет места"
        : L"Ошибка файла: " + std::to_wstring(e);
    Log("config file error %lu", e);
    return false;
}

bool ConfigLetter(wchar_t c) {
    return c >= 32 && c != 127 && !wcschr(L"<>:\"/\\|?*.", c);
}

static std::wstring CleanName(const std::wstring& name) {
    std::wstring s;
    for (wchar_t c : name) if (ConfigLetter(c)) s += c;
    while (!s.empty() && s.back() == L' ') s.pop_back();
    while (!s.empty() && s[0] == L' ') s.erase(0, 1);
    for (const wchar_t* t : { L"CON", L"PRN", L"AUX", L"NUL" })
        if (Same(s, t)) return s + L"_";
    if (s.size() == 4 && s[3] >= L'0' && s[3] <= L'9' &&
        (Same(s.substr(0, 3), L"COM") || Same(s.substr(0, 3), L"LPT")))
        s += L"_";
    return s;
}

void ConfigScan() {
    g_configs.clear();
    CreateDirectoryW(Dir().c_str(), nullptr);
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW((Dir() + L"\\*.ini").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = d.cFileName;
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n.size() > 4 && Same(n.substr(n.size() - 4), L".ini"))
            g_configs.push_back(n.substr(0, n.size() - 4));
    } while (FindNextFileW(h, &d) && g_configs.size() < 500);
    FindClose(h);
    std::sort(g_configs.begin(), g_configs.end(), [](const std::wstring& a, const std::wstring& b) {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS,
            a.c_str(), -1, b.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
    });
}

static bool Known(const std::wstring& name) {
    for (auto& n : g_configs) if (Same(n, name)) return true;
    return false;
}

void ConfigSave(std::wstring name, const VisualSettings& v, const StyleSettings& y, bool replace) {
    name = CleanName(name);
    ConfigScan();
    if (name.empty()) {
        for (int i = 1; name.empty() || Known(name); i++)
            name = L"Конфиг " + std::to_wstring(i);
    }
    if (!replace && Known(name)) {
        g_configNote = L"«" + name + L"» уже есть";
        return;
    }
    if (!ConfigWrite(At(name), v, y)) { Failed(); return; }
    g_configName = name;
    g_configNote = L"«" + name + L"» сохранён";
    ConfigScan();
}

void ConfigLoad(const std::wstring& name, VisualSettings& v, StyleSettings& y) {
    if (GetFileAttributesW(At(name).c_str()) == INVALID_FILE_ATTRIBUTES) {
        Failed();
        ConfigScan();
        return;
    }
    if (!ConfigRead(At(name), v, y)) {
        g_configNote = L"Это не конфиг " APP_NAME;
        return;
    }
    g_configName = name;
    g_configNote = L"«" + name + L"» загружен";
}

void ConfigRename(const std::wstring& from, std::wstring to) {
    to = CleanName(to);
    if (to.empty() || to == from) return;
    if (!Same(from, to) && GetFileAttributesW(At(to).c_str()) != INVALID_FILE_ATTRIBUTES) {
        g_configNote = L"«" + to + L"» уже есть";
        return;
    }
    if (!MoveFileW(At(from).c_str(), At(to).c_str())) Failed();
    else {
        if (g_configName == from) g_configName = to;
        g_configNote = L"Теперь это «" + to + L"»";
    }
    ConfigScan();
}

void ConfigDelete(const std::wstring& name) {
    if (!DeleteFileW(At(name).c_str())) Failed();
    else {
        if (g_configName == name) g_configName.clear();
        g_configNote = L"«" + name + L"» удалён";
    }
    ConfigScan();
}

void ConfigFolder() {
    SHCreateDirectoryExW(nullptr, Dir().c_str(), nullptr);
    wchar_t w[MAX_PATH];
    GetWindowsDirectoryW(w, MAX_PATH);
    std::wstring exe = std::wstring(w) + L"\\explorer.exe";
    std::wstring cmd = L"\"" + exe + L"\" \"" + Dir() + L"\"";
    STARTUPINFOW si{ sizeof si };
    PROCESS_INFORMATION pi{};
    AllowSetForegroundWindow(ASFW_ANY);
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        Failed();
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}
