// Windows CNG only: SHA-256, HMAC-SHA256, AES-256-CBC. No third-party code.
#pragma once
#include "look.h"
#include <string>
#include <vector>

struct Digest { BYTE b[32]; };
struct NetKeys { Digest cipher, mac; };

static const int kPacketSize = 16 + 272 + 32;   // IV, 256 bytes of Look with PKCS7 padding, HMAC-SHA256

Digest Sha256(const void* data, size_t n);
Digest HmacSha256(const void* key, size_t k, const void* data, size_t n);
Digest RoomHash(const std::wstring& lobbyCode);              // SHA-256("AmongVisual room 1 " + code)
UINT64 PlayerPrint(const std::wstring& playerId);            // SHA-256("AmongVisual nick 1 " + id), never zero
NetKeys KeysFor(const BYTE room[32]);
std::string TopicFor(const BYTE room[32]);                   // amongvisual/v1/<first 12 bytes in hex>
bool PacketSeal(const NetKeys& k, const Look& look, BYTE out[kPacketSize]);
bool PacketOpen(const NetKeys& k, const BYTE* data, size_t n, Look& out);   // checks the signature first, then decrypts and clamps
bool RandomBytes(void* to, size_t n);
