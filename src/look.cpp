#include "look.h"
#include <algorithm>
#include <cstring>

bool TagLetter(wchar_t c) {
    if (c >= L'0' && c <= L'9') return true;
    if ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) return true;
    if ((c >= 0x410 && c <= 0x44F) || c == 0x401 || c == 0x451) return true;                       // Russian
    if (c == 0x404 || c == 0x406 || c == 0x407 || c == 0x454 || c == 0x456 || c == 0x457 || c == 0x490 || c == 0x491) return true;   // Ukrainian
    return c == L' ' || c == L'_' || c == L'-' || c == L'.' || c == L'!' || c == L'+' || c == L'*' || c == L'#';
}

std::wstring TagClean(const wchar_t* text, size_t n) {
    std::wstring s;
    for (size_t i = 0; i < n && text[i] && s.size() < (size_t)kTagMax; i++) {
        if (!TagLetter(text[i])) continue;
        if (text[i] == L' ' && (s.empty() || s.back() == L' ')) continue;
        s += text[i];
    }
    while (!s.empty() && s.back() == L' ') s.pop_back();
    return s;
}

static BYTE Byte(int v) { return (BYTE)(std::max)(0, (std::min)(255, v)); }

Look LookFrom(const VisualSettings& v, int menuPalette) {
    Look l{};
    l.version = kLookVersion;
    l.flags = (BYTE)((v.halo ? 1 : 0) | (v.aura ? 2 : 0) | (v.visor ? 4 : 0) | (v.ring ? 8 : 0));
    l.hat = Byte(v.hat); l.back = Byte(v.back); l.trail = Byte(v.trail); l.pet = Byte(v.pet);
    l.scale = Byte(v.scale); l.status = Byte(v.status); l.fireStyle = Byte(v.fireStyle);
    for (int i = 0; i < kParts; i++) {
        const Tint& t = v.tint[i];
        l.tint[i] = { Byte(t.src == kTintMenu ? menuPalette : t.src), 0, 0, 0, 0, 0, 0 };
        if (t.src == kTintOwn) l.tint[i] = { (BYTE)kTintOwn, Byte(t.h1 / 2), Byte(t.s1), Byte(t.v1), Byte(t.h2 / 2), Byte(t.s2), Byte(t.v2) };
    }
    std::wstring tag = TagClean(v.tag, 16);
    memcpy(l.tag, tag.data(), tag.size() * sizeof(wchar_t));
    LookClean(l);
    return l;
}

bool LookClean(Look& l) {
    if (l.version != kLookVersion) return false;
    auto top = [](BYTE& b, int hi) { if (b > hi) b = 0; };            // an unknown kind means "nothing", not "the last one"
    auto cap = [](BYTE v, int hi) { return (BYTE)(std::min)((int)v, hi); };
    l.flags &= 0x0F | kBye;
    top(l.hat, 5); top(l.back, 5); top(l.trail, 3); top(l.pet, 9); top(l.status, kStatusCount - 1); top(l.fireStyle, 1);
    l.scale = (BYTE)(std::max)(70, (std::min)(130, (int)l.scale));
    for (LookTint& t : l.tint) {
        top(t.src, kTintOwn);
        t.h1 = cap(t.h1, 180); t.h2 = cap(t.h2, 180);
        t.s1 = cap(t.s1, 100); t.s2 = cap(t.s2, 100); t.v1 = cap(t.v1, 100); t.v2 = cap(t.v2, 100);
    }
    wchar_t raw[kTagMax]; memcpy(raw, l.tag, sizeof raw);
    std::wstring tag = TagClean(raw, kTagMax);
    memset(l.tag, 0, sizeof l.tag);
    memcpy(l.tag, tag.data(), tag.size() * sizeof(wchar_t));
    memset(l.spare, 0, sizeof l.spare);
    return true;
}
