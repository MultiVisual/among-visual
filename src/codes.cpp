// AMONG-1-... codes: a short text with the look and the atmosphere, checked with CRC32.
// Hotkeys, the clan tag, the status and the exchange switch stay out: a code from a stranger must not change them.
#include "look.h"
#include <algorithm>
#include <cwctype>

static const char kPrefix[] = "AMONG-1-";
static const BYTE kLayout = 1;

// Order is the format. New fields go to the end together with a new layout number.
static const struct { int VisualSettings::* f; int base; } kFields[] = {   // stored as (value - base) in one byte
    { &VisualSettings::hat, 0 }, { &VisualSettings::halo, 0 }, { &VisualSettings::back, 0 }, { &VisualSettings::trail, 0 },
    { &VisualSettings::aura, 0 }, { &VisualSettings::visor, 0 }, { &VisualSettings::ring, 0 }, { &VisualSettings::pet, 0 },
    { &VisualSettings::scale, 0 }, { &VisualSettings::raise, 0 }, { &VisualSettings::fireStyle, 0 },
    { &VisualSettings::vibe, 0 }, { &VisualSettings::vibePower, 0 }, { &VisualSettings::bright, 0 }, { &VisualSettings::contrast, 0 },
    { &VisualSettings::saturation, 0 }, { &VisualSettings::bloom, 0 }, { &VisualSettings::vignette, 0 },
    { &VisualSettings::weather, 0 }, { &VisualSettings::weatherDensity, 0 }, { &VisualSettings::weatherSpeed, 0 },
    { &VisualSettings::crosshair, 0 }, { &VisualSettings::crosshairSize, 0 },
};

static UINT32 Crc(const BYTE* p, size_t n) {
    UINT32 c = ~0u;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
    return ~c;
}
static const char k64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

std::string CodePack(const VisualSettings& v) {
    std::vector<BYTE> b{ kLayout };
    for (auto& f : kFields) b.push_back((BYTE)(v.*f.f - f.base));
    for (const Tint& t : v.tint) {
        b.push_back((BYTE)t.src);
        if (t.src == kTintOwn) for (int x : { t.h1 / 2, t.s1, t.v1, t.h2 / 2, t.s2, t.v2 }) b.push_back((BYTE)x);
    }
    UINT32 c = Crc(b.data(), b.size());
    for (int i = 0; i < 4; i++) b.push_back((BYTE)(c >> i * 8));
    std::string s = kPrefix;
    for (size_t i = 0; i < b.size(); i += 3) {
        size_t n = (std::min)((size_t)3, b.size() - i);
        UINT32 w = b[i] << 16 | (n > 1 ? b[i + 1] << 8 : 0) | (n > 2 ? b[i + 2] : 0);
        for (size_t k = 0; k <= n; k++) s += k64[w >> (18 - 6 * k) & 63];
    }
    return s;
}

bool CodeUnpack(const std::wstring& text, VisualSettings& v, std::wstring& error) {
    std::string s;
    if (text.size() > 2000) { error = L"Это не код Among Visual"; return false; }
    for (wchar_t c : text) if (!iswspace(c)) { if (c > 126) { error = L"Это не код Among Visual"; return false; } s += (char)c; }
    if (s.compare(0, 6, "AMONG-") != 0) { error = s.empty() ? L"В буфере обмена пусто" : L"Это не код Among Visual"; return false; }
    if (s.compare(0, sizeof kPrefix - 1, kPrefix) != 0) { error = L"Код от другой версии мода"; return false; }
    std::vector<BYTE> b;
    UINT32 w = 0; int bits = 0;
    for (size_t i = sizeof kPrefix - 1; i < s.size(); i++) {
        const char* p = strchr(k64, s[i]);
        if (!p) { error = L"Код повреждён: лишний символ"; return false; }
        w = w << 6 | (UINT32)(p - k64); bits += 6;
        if (bits >= 8) { bits -= 8; b.push_back((BYTE)(w >> bits)); }
    }
    error = L"Код повреждён или скопирован не целиком";
    if (b.size() < 6 || (bits && (w & ((1u << bits) - 1)))) return false;
    size_t n = b.size() - 4;
    UINT32 c = b[n] | b[n + 1] << 8 | b[n + 2] << 16 | (UINT32)b[n + 3] << 24;
    if (c != Crc(b.data(), n)) return false;
    if (b[0] != kLayout) { error = L"Код от другой версии мода"; return false; }
    VisualSettings r = v;
    size_t at = 1;
    for (auto& f : kFields) { if (at >= n) return false; r.*f.f = b[at++] + f.base; }
    for (Tint& t : r.tint) {
        if (at >= n) return false;
        t = Tint(); t.src = b[at++];
        if (t.src != kTintOwn) continue;
        if (at + 6 > n) return false;
        t.h1 = b[at] * 2; t.s1 = b[at + 1]; t.v1 = b[at + 2]; t.h2 = b[at + 3] * 2; t.s2 = b[at + 4]; t.v2 = b[at + 5];
        at += 6;
    }
    if (at != n) return false;
    StyleSettings none;
    ConfigClamp(r, none);
    v = r;
    error.clear();
    return true;
}

bool ClipboardPut(const std::wstring& t) {
    if (!OpenClipboard(MenuWindow())) return false;
    size_t n = (t.size() + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n);
    bool ok = false;
    if (h) {
        memcpy(GlobalLock(h), t.c_str(), n);
        GlobalUnlock(h);
        EmptyClipboard();
        ok = SetClipboardData(CF_UNICODETEXT, h) != nullptr;
        if (!ok) GlobalFree(h);
    }
    CloseClipboard();
    return ok;
}

std::wstring ClipboardGet() {
    std::wstring s;
    if (!OpenClipboard(MenuWindow())) return s;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t* p = (const wchar_t*)GlobalLock(h)) {
        size_t most = GlobalSize(h) / sizeof(wchar_t);
        s.assign(p, wcsnlen(p, (std::min)(most, (size_t)4000)));
        GlobalUnlock(h);
    }
    CloseClipboard();
    return s;
}
