#include "net_crypto.h"
#include <bcrypt.h>
#include <cstring>

static BCRYPT_ALG_HANDLE Provider(const wchar_t* id, ULONG flags) {
    BCRYPT_ALG_HANDLE h = nullptr;
    return BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&h, id, nullptr, flags)) ? h : nullptr;
}
static BCRYPT_ALG_HANDLE Sha() { static BCRYPT_ALG_HANDLE h = Provider(BCRYPT_SHA256_ALGORITHM, 0); return h; }
static BCRYPT_ALG_HANDLE Mac() { static BCRYPT_ALG_HANDLE h = Provider(BCRYPT_SHA256_ALGORITHM, BCRYPT_ALG_HANDLE_HMAC_FLAG); return h; }
static BCRYPT_ALG_HANDLE Aes() {
    static BCRYPT_ALG_HANDLE h = [] {
        BCRYPT_ALG_HANDLE a = Provider(BCRYPT_AES_ALGORITHM, 0);
        if (a && !BCRYPT_SUCCESS(BCryptSetProperty(a, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_CBC, sizeof BCRYPT_CHAIN_MODE_CBC, 0))) {
            BCryptCloseAlgorithmProvider(a, 0); a = nullptr;
        }
        return a;
    }();
    return h;
}

static bool HashWith(BCRYPT_ALG_HANDLE alg, const void* key, size_t k, const void* data, size_t n, Digest& out) {
    BCRYPT_HASH_HANDLE h = nullptr;
    if (!alg || !BCRYPT_SUCCESS(BCryptCreateHash(alg, &h, nullptr, 0, (PUCHAR)key, (ULONG)k, 0))) return false;
    bool ok = BCRYPT_SUCCESS(BCryptHashData(h, (PUCHAR)data, (ULONG)n, 0)) && BCRYPT_SUCCESS(BCryptFinishHash(h, out.b, sizeof out.b, 0));
    BCryptDestroyHash(h);
    return ok;
}

Digest Sha256(const void* data, size_t n) { Digest d{}; HashWith(Sha(), nullptr, 0, data, n, d); return d; }
Digest HmacSha256(const void* key, size_t k, const void* data, size_t n) { Digest d{}; HashWith(Mac(), key, k, data, n, d); return d; }
bool RandomBytes(void* to, size_t n) { return BCRYPT_SUCCESS(BCryptGenRandom(nullptr, (PUCHAR)to, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG)); }

static std::string Utf8(const std::wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string o(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &o[0], n, nullptr, nullptr);
    return o;
}

Digest RoomHash(const std::wstring& code) { std::string s = "AmongVisual room 1 " + Utf8(code); return Sha256(s.data(), s.size()); }

UINT64 PlayerPrint(const std::wstring& id) {
    std::string s = "AmongVisual nick 1 " + Utf8(id);
    Digest d = Sha256(s.data(), s.size());
    UINT64 v; memcpy(&v, d.b, 8);
    return v | 1;
}

static Digest Derive(const char* label, const BYTE room[32]) {
    std::string s = label;
    s.append((const char*)room, 32);
    return Sha256(s.data(), s.size());
}
NetKeys KeysFor(const BYTE room[32]) { return { Derive("AmongVisual look v1 cipher ", room), Derive("AmongVisual look v1 mac ", room) }; }

std::string TopicFor(const BYTE room[32]) {
    std::string t = "amongvisual/v1/";
    char b[3];
    for (int i = 0; i < 12; i++) { sprintf_s(b, "%02x", room[i]); t += b; }
    return t;
}

static BCRYPT_KEY_HANDLE AesKey(const Digest& d) {
    BCRYPT_KEY_HANDLE k = nullptr;
    return Aes() && BCRYPT_SUCCESS(BCryptGenerateSymmetricKey(Aes(), &k, nullptr, 0, (PUCHAR)d.b, 32, 0)) ? k : nullptr;
}

bool PacketSeal(const NetKeys& keys, const Look& look, BYTE out[kPacketSize]) {
    if (!RandomBytes(out, 16)) return false;
    BCRYPT_KEY_HANDLE k = AesKey(keys.cipher);
    if (!k) return false;
    BYTE iv[16]; memcpy(iv, out, 16);   // the call changes its own copy
    ULONG n = 0;
    bool ok = BCRYPT_SUCCESS(BCryptEncrypt(k, (PUCHAR)&look, sizeof look, nullptr, iv, 16, out + 16, 272, &n, BCRYPT_BLOCK_PADDING)) && n == 272;
    BCryptDestroyKey(k);
    if (!ok) return false;
    Digest m = HmacSha256(keys.mac.b, 32, out, 16 + 272);
    memcpy(out + 16 + 272, m.b, 32);
    return true;
}

bool PacketOpen(const NetKeys& keys, const BYTE* data, size_t n, Look& out) {
    if (n != (size_t)kPacketSize) return false;
    Digest m = HmacSha256(keys.mac.b, 32, data, 16 + 272);
    BYTE wrong = 0, any = 0;
    for (BYTE b : m.b) any |= b;
    if (!any) return false;   // the system hash provider failed: trust nothing
    for (int i = 0; i < 32; i++) wrong |= m.b[i] ^ data[16 + 272 + i];   // constant time
    if (wrong) return false;
    BCRYPT_KEY_HANDLE k = AesKey(keys.cipher);
    if (!k) return false;
    BYTE iv[16], plain[272]; memcpy(iv, data, 16);
    ULONG got = 0;
    bool ok = BCRYPT_SUCCESS(BCryptDecrypt(k, (PUCHAR)data + 16, 272, nullptr, iv, 16, plain, sizeof plain, &got, BCRYPT_BLOCK_PADDING)) && got == sizeof(Look);
    BCryptDestroyKey(k);
    if (!ok) return false;
    Look l; memcpy(&l, plain, sizeof l);
    if (!LookClean(l) || !l.who) return false;
    out = l;
    return true;
}
