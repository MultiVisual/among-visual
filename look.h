// The cosmetic packet friends exchange: 256 bytes, versioned, every byte clamped on arrival.
#pragma once
#include "common.h"

static const int kLookVersion = 1;
static const BYTE kBye = 0x80;

#pragma pack(push, 1)
struct LookTint { BYTE src, h1, s1, v1, h2, s2, v2; };   // hue is stored halved
struct Look {
    BYTE version;            // 0
    BYTE flags;              // 1: 1 halo, 2 aura, 4 visor, 8 ring, 0x80 goodbye
    UINT64 who;              // 2: first 8 bytes of SHA-256, never a name or an account
    UINT32 session;          // 10: random per start, tells a restart from an old packet
    UINT32 number;           // 14: grows with every change
    BYTE hat, back, trail, pet, scale, status;   // 18
    BYTE fireCount, fireStyle, fireSeed;         // 24
    UINT16 fireAge;          // 27: tenths of a second since the salute
    LookTint tint[kParts];   // 29
    wchar_t tag[kTagMax];    // 85: UTF-16, zero padded
    BYTE spare[256 - 85 - kTagMax * 2];          // always zero
};
#pragma pack(pop)
static_assert(sizeof(Look) == 256, "the packet size is a part of the protocol");

std::wstring TagClean(const wchar_t* text, size_t n);   // letters, digits and a few signs, at most 12
bool TagLetter(wchar_t c);
Look LookFrom(const VisualSettings& v, int menuPalette);   // own settings to a packet, who and counters are left empty
bool LookClean(Look& l);                                   // clamps a foreign packet, false = not ours
