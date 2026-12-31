#define SECURITY_WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include "net_host.h"
#include <security.h>
#include <schannel.h>
#include <algorithm>
#include <cstring>

static const char* const kBrokers[] = { "broker.emqx.io", "broker.hivemq.com" };
static const char* const kPort = "8883";

// ---- TLS over a socket ----
class Tls {
    SOCKET s_ = INVALID_SOCKET;
    CredHandle cred_{}; CtxtHandle ctx_{};
    bool hasCred_ = false, hasCtx_ = false;
    SecPkgContext_StreamSizes sizes_{};
    std::vector<BYTE> in_;

    bool Ready(bool write, int ms) const {
        fd_set f; FD_ZERO(&f); FD_SET(s_, &f);
        fd_set e; FD_ZERO(&e); FD_SET(s_, &e);
        timeval t{ ms / 1000, (ms % 1000) * 1000 };
        return select(0, write ? nullptr : &f, write ? &f : nullptr, &e, &t) > 0;
    }
    bool Raw(const BYTE* p, size_t n) {
        for (int waited = 0; n;) {
            int r = send(s_, (const char*)p, (int)n, 0);
            if (r > 0) { p += r; n -= r; continue; }
            if (WSAGetLastError() != WSAEWOULDBLOCK) return false;
            if (!Ready(true, 200) && (waited += 200) >= 10000) return false;
        }
        return true;
    }
    // More bytes from the socket: 1 got some, 0 nothing yet, -1 closed.
    int Pull(int ms) {
        if (!Ready(false, ms)) return 0;
        BYTE b[8192];
        int r = recv(s_, (char*)b, sizeof b, 0);
        if (r > 0) { in_.insert(in_.end(), b, b + r); return 1; }
        return r < 0 && WSAGetLastError() == WSAEWOULDBLOCK ? 0 : -1;
    }
public:
    ~Tls() { Close(); }
    void Close() {
        if (hasCtx_) DeleteSecurityContext(&ctx_);
        if (hasCred_) FreeCredentialsHandle(&cred_);
        if (s_ != INVALID_SOCKET) closesocket(s_);
        hasCtx_ = hasCred_ = false; s_ = INVALID_SOCKET; in_.clear();
    }

    template <class Tick> bool Connect(const std::string& host, Tick alive) {
        addrinfo hint{}, *list = nullptr;
        hint.ai_family = AF_UNSPEC; hint.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host.c_str(), kPort, &hint, &list)) return false;
        bool up = false;
        for (addrinfo* a = list; a && !up; a = a->ai_next) {
            s_ = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
            if (s_ == INVALID_SOCKET) continue;
            u_long nb = 1; ioctlsocket(s_, FIONBIO, &nb);
            BOOL one = TRUE; setsockopt(s_, IPPROTO_TCP, TCP_NODELAY, (const char*)&one, sizeof one);
            connect(s_, a->ai_addr, (int)a->ai_addrlen);
            for (int i = 0; i < 30 && !up; i++) {
                if (!alive()) { freeaddrinfo(list); return false; }
                if (Ready(true, 200)) {
                    int err = 0, len = sizeof err;
                    getsockopt(s_, SOL_SOCKET, SO_ERROR, (char*)&err, &len);
                    if (err) break;
                    up = true;
                }
            }
            if (!up) { closesocket(s_); s_ = INVALID_SOCKET; }
        }
        freeaddrinfo(list);
        return up && Shake(host, alive);
    }

    template <class Tick> bool Shake(const std::string& host, Tick alive) {
        SCHANNEL_CRED c{};
        c.dwVersion = SCHANNEL_CRED_VERSION;
        c.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
        // Windows itself checks the certificate chain and that it belongs to this host.
        c.dwFlags = SCH_CRED_AUTO_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO;
        if (AcquireCredentialsHandleW(nullptr, (LPWSTR)UNISP_NAME_W, SECPKG_CRED_OUTBOUND, nullptr, &c, nullptr, nullptr, &cred_, nullptr) != SEC_E_OK) return false;
        hasCred_ = true;
        std::wstring name(host.begin(), host.end());
        const ULONG want = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM;
        DWORD began = GetTickCount();
        bool need = false;
        while (GetTickCount() - began < 15000 && alive()) {
            if (need) { int r = Pull(200); if (r < 0) return false; if (!r) continue; need = false; }
            SecBuffer ib[2] = { { (ULONG)in_.size(), SECBUFFER_TOKEN, in_.data() }, { 0, SECBUFFER_EMPTY, nullptr } };
            SecBuffer ob[1] = { { 0, SECBUFFER_TOKEN, nullptr } };
            SecBufferDesc id{ SECBUFFER_VERSION, 2, ib }, od{ SECBUFFER_VERSION, 1, ob };
            ULONG got = 0;
            SECURITY_STATUS st = InitializeSecurityContextW(&cred_, hasCtx_ ? &ctx_ : nullptr, (SEC_WCHAR*)name.c_str(), want, 0, 0,
                hasCtx_ ? &id : nullptr, 0, hasCtx_ ? nullptr : &ctx_, &od, &got, nullptr);
            if (st == SEC_E_INCOMPLETE_MESSAGE) { need = true; continue; }
            if (st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED) hasCtx_ = true;
            bool sent = true;
            if (ob[0].pvBuffer) {
                if (ob[0].cbBuffer) sent = Raw((const BYTE*)ob[0].pvBuffer, ob[0].cbBuffer);
                FreeContextBuffer(ob[0].pvBuffer);
            }
            if (!sent || (st != SEC_E_OK && st != SEC_I_CONTINUE_NEEDED)) {
                if (st != SEC_E_OK && st != SEC_I_CONTINUE_NEEDED) Log("tls %s: error %08lx", host.c_str(), (unsigned long)st);
                return false;
            }
            size_t left = ib[1].BufferType == SECBUFFER_EXTRA ? ib[1].cbBuffer : 0;
            in_.erase(in_.begin(), in_.end() - left);
            if (st == SEC_E_OK) return QueryContextAttributesW(&ctx_, SECPKG_ATTR_STREAM_SIZES, &sizes_) == SEC_E_OK;
            need = left == 0;
        }
        return false;
    }

    bool Send(const std::vector<BYTE>& data) {
        for (size_t at = 0; at < data.size();) {
            ULONG n = (ULONG)(std::min)(data.size() - at, (size_t)sizes_.cbMaximumMessage);
            std::vector<BYTE> m(sizes_.cbHeader + n + sizes_.cbTrailer);
            memcpy(&m[sizes_.cbHeader], &data[at], n);
            SecBuffer b[4] = { { sizes_.cbHeader, SECBUFFER_STREAM_HEADER, &m[0] }, { n, SECBUFFER_DATA, &m[sizes_.cbHeader] },
                { sizes_.cbTrailer, SECBUFFER_STREAM_TRAILER, &m[sizes_.cbHeader + n] }, { 0, SECBUFFER_EMPTY, nullptr } };
            SecBufferDesc d{ SECBUFFER_VERSION, 4, b };
            if (EncryptMessage(&ctx_, 0, &d, 0) != SEC_E_OK) return false;
            if (!Raw(&m[0], b[0].cbBuffer + b[1].cbBuffer + b[2].cbBuffer)) return false;
            at += n;
        }
        return true;
    }

    // Appends decrypted bytes. false = the connection is over.
    bool Receive(std::vector<BYTE>& out, int ms) {
        int r = Pull(ms);
        if (r < 0) return false;
        while (!in_.empty()) {
            SecBuffer b[4] = { { (ULONG)in_.size(), SECBUFFER_DATA, in_.data() }, { 0, SECBUFFER_EMPTY, nullptr }, { 0, SECBUFFER_EMPTY, nullptr }, { 0, SECBUFFER_EMPTY, nullptr } };
            SecBufferDesc d{ SECBUFFER_VERSION, 4, b };
            SECURITY_STATUS st = DecryptMessage(&ctx_, &d, 0, nullptr);
            if (st == SEC_E_INCOMPLETE_MESSAGE) return in_.size() < 65536;
            if (st != SEC_E_OK) return false;   // closed by the server or a renegotiation: connect again
            size_t left = 0;
            for (SecBuffer& q : b) {
                if (q.BufferType == SECBUFFER_DATA && q.cbBuffer) out.insert(out.end(), (BYTE*)q.pvBuffer, (BYTE*)q.pvBuffer + q.cbBuffer);
                if (q.BufferType == SECBUFFER_EXTRA) left = q.cbBuffer;
            }
            in_.erase(in_.begin(), in_.end() - left);
        }
        return true;
    }
};

// ---- MQTT framing ----
void MqttText(std::vector<BYTE>& to, const std::string& s) {
    to.push_back((BYTE)(s.size() >> 8)); to.push_back((BYTE)s.size());
    to.insert(to.end(), s.begin(), s.end());
}
std::vector<BYTE> MqttPacket(int kind, const std::vector<BYTE>& body) {
    std::vector<BYTE> m{ (BYTE)kind };
    size_t left = body.size();
    do { BYTE b = left & 127; left >>= 7; m.push_back(left ? b | 128 : b); } while (left);
    m.insert(m.end(), body.begin(), body.end());
    return m;
}

void MqttReader::Feed(const BYTE* p, size_t n) {
    if (skip_) { size_t s = (std::min)(skip_, n); skip_ -= s; p += s; n -= s; }
    buf_.insert(buf_.end(), p, p + n);
}
bool MqttReader::Next(int& kind, std::vector<BYTE>& body) {
    while (!bad) {
        size_t size = 0, at = 1;
        for (int shift = 0;; shift += 7) {
            if (shift > 21) { bad = true; return false; }
            if (at >= buf_.size()) return false;
            BYTE b = buf_[at++];
            size |= (size_t)(b & 127) << shift;
            if (!(b & 128)) break;
        }
        if (size > kMost) {   // never ours: step over it instead of dropping the connection
            size_t have = (std::min)(size, buf_.size() - at);
            skip_ = size - have;
            buf_.erase(buf_.begin(), buf_.begin() + at + have);
            continue;
        }
        if (buf_.size() < at + size) return false;
        kind = buf_[0];
        body.assign(buf_.begin() + at, buf_.begin() + at + size);
        buf_.erase(buf_.begin(), buf_.begin() + at + size);
        return true;
    }
    return false;
}

// ---- Table of the others ----
int NetTable::Take(const Look& l, const NetRoom& room, DWORD now) {
    Look mine;
    if (link_->mine.ReadSure(mine) && mine.who == l.who) return 0;   // our own echo
    auto here = [&](UINT64 who) { for (UINT32 i = 0; i < room.count && i < (UINT32)kPeople; i++) if (room.people[i] == who) return true; return false; };
    std::lock_guard<std::mutex> g(gate_);
    int at = -1, free = -1;
    for (int i = 0; i < kSlots; i++) {
        if (rows_[i].used && now - rows_[i].heard > (DWORD)kForget) rows_[i].used = false;
        if (rows_[i].used && rows_[i].look.who == l.who) at = i;
        if (!rows_[i].used && free < 0) free = i;
    }
    bool fresh = at < 0;
    if (fresh) {
        if (l.flags & kBye) return 0;
        if (free < 0 && here(l.who))   // full of strangers: somebody from this lobby takes a stranger's place
            for (int i = 0; i < kSlots && free < 0; i++) if (!here(rows_[i].look.who)) free = i;
        if (free < 0) return 0;
        at = free;
        rows_[at] = Row();
    }
    Row& r = rows_[at];
    if (now - r.window >= 1000) { r.window = now; r.count = 0; }
    if (++r.count > kPerSecond) return 0;
    if (!fresh && r.look.session == l.session) {
        int step = (int)(l.number - r.look.number);
        if (step < 0) return 0;
        if (!step && !(l.flags & kBye) && now - r.written < 2000) { r.heard = now; return 0; }   // the second broker brought the same
    }
    r.used = !(l.flags & kBye);
    r.look = l; r.heard = r.written = now;
    link_->slots[at].Write(l, now);
    return fresh ? 2 : 1;
}

void NetTable::Clear(DWORD now) {
    std::lock_guard<std::mutex> g(gate_);
    for (int i = 0; i < kSlots; i++) {
        if (link_->slots[i].number) link_->slots[i].Write(Look{}, now);
        rows_[i] = Row();
    }
}

// ---- Host ----
NetHost::NetHost(DWORD pid) : pid_(pid) {
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
    quit_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!link_.Open(pid)) { Log("net: no shared memory, error %lu", GetLastError()); return; }
    link_->hostPid = (LONG)GetCurrentProcessId();
    for (const char* b : kBrokers) threads_.emplace_back([this, b] { Line(b); });
}

NetHost::~NetHost() {
    SetEvent(quit_);
    for (std::thread& t : threads_) t.join();   // every wait inside is short
    if (link_) { table_.Clear(GetTickCount()); link_->lines = 0; link_->hostAlive = 0; }
    link_.Close();
    CloseHandle(quit_);
    WSACleanup();
}

bool NetHost::Wanted() const { return link_->on && link_->gameAlive && Since(link_->gameAlive) < 8000; }

void NetHost::Line(std::string host) {
    wchar_t name[128]; swprintf_s(name, L"Local\\AmongVisual_net1_%lu_%hs", pid_, host.c_str());
    HANDLE mine = CreateMutexW(nullptr, FALSE, name);   // two launchers must not serve the same game twice
    HANDLE both[2] = { quit_, mine };
    DWORD r = mine ? WaitForMultipleObjects(2, both, FALSE, INFINITE) : WAIT_OBJECT_0;
    if (r == WAIT_OBJECT_0 + 1 || r == WAIT_ABANDONED_0 + 1) {
        try { Serve(host); } catch (...) { Log("net %s: stopped after an error", host.c_str()); }
        ReleaseMutex(mine);
    }
    if (mine) CloseHandle(mine);
}

void NetHost::Serve(const std::string& host) {
    int pause = 2000;
    while (WaitForSingleObject(quit_, 200) == WAIT_TIMEOUT) {
        link_->hostAlive = TickNow();
        if (!Wanted()) { pause = 2000; continue; }
        DWORD began = GetTickCount();
        bool ended = Talk(host);
        if (ended) { pause = 2000; continue; }   // switched off or minimised, not a failure
        if (GetTickCount() - began > 60000) pause = 2000;
        Log("net %s: no connection, next try in %d s", host.c_str(), pause / 1000);
        for (int w = 0; w < pause && WaitForSingleObject(quit_, 200) == WAIT_TIMEOUT; w += 200) {
            link_->hostAlive = TickNow();
            if (!Wanted()) break;
        }
        pause = (std::min)(60000, pause * 2);
    }
}

bool NetHost::Talk(const std::string& host) {
    auto alive = [&] { link_->hostAlive = TickNow(); return WaitForSingleObject(quit_, 0) == WAIT_TIMEOUT; };
    Tls tls;
    if (!tls.Connect(host, alive)) return !alive();

    std::vector<BYTE> body, plain;
    MqttText(body, "MQTT");
    body.insert(body.end(), { 4, 2, 0, 60 });   // 3.1.1, clean session, keep alive 60 s
    BYTE id[8]; RandomBytes(id, 8);
    std::string client = "av";
    for (BYTE b : id) { char h[3]; sprintf_s(h, "%02x", b); client += h; }
    MqttText(body, client);
    if (!tls.Send(MqttPacket(0x10, body))) return false;

    MqttReader reader;
    int kind = 0;
    bool hello = false;
    for (int i = 0; i < 50 && !hello; i++) {
        if (!alive()) return true;
        plain.clear();
        if (!tls.Receive(plain, 200)) return false;
        reader.Feed(plain.data(), plain.size());
        if (reader.Next(kind, body)) {
            if (kind >> 4 != 2 || body.size() < 2 || body[1]) return false;
            hello = true;
        }
    }
    if (!hello) return false;

    struct Counter {   // the menu shows how many brokers are up
        NetHost& h;
        explicit Counter(NetHost& n) : h(n) { h.link_->lines = ++h.lines_; }
        ~Counter() { h.link_->lines = --h.lines_; }
    } counter(*this);
    Log("net %s: connected", host.c_str());

    NetRoom room{};             // what this connection is subscribed to
    NetKeys keys{};
    std::string topic;
    Look look{};
    LONG sent = 0;
    DWORD sentAt = 0, ping = GetTickCount(), heard = ping, poked = poke_, window = ping;
    WORD packet = 0;
    int count = 0;
    auto publish = [&](Look l) {
        BYTE sealed[kPacketSize];
        if (!PacketSeal(keys, l, sealed)) return true;
        std::vector<BYTE> b;
        MqttText(b, topic);
        b.insert(b.end(), sealed, sealed + kPacketSize);
        return tls.Send(MqttPacket(0x30, b));
    };
    auto leave = [&] {          // friends stop seeing us at once
        if (topic.empty()) return true;
        bool ok = true;
        if (sent) { look.flags |= kBye; look.number++; ok = publish(look); }
        std::vector<BYTE> b{ (BYTE)(++packet >> 8), (BYTE)packet };
        MqttText(b, topic);
        topic.clear(); sent = 0;
        return ok && tls.Send(MqttPacket(0xA2, b));
    };

    while (true) {
        bool stay = alive();
        DWORD now = GetTickCount();
        if (!stay || !Wanted()) { leave(); tls.Send(MqttPacket(0xE0, {})); return true; }

        NetRoom next{};
        if (!link_->room.ReadSure(next)) next.on = 0;
        bool changed = next.on ? topic.empty() || memcmp(next.hash, room.hash, 32) : !topic.empty();
        if (changed) {
            if (!leave()) return false;
            {
                BYTE none[32] = {};
                std::lock_guard<std::mutex> g(roomGate_);
                const BYTE* h = next.on ? next.hash : none;
                if (memcmp(roomNow_, h, 32)) { memcpy(roomNow_, h, 32); table_.Clear(now); }   // the first of the two threads empties the table
            }
            if (next.on) {
                keys = KeysFor(next.hash); topic = TopicFor(next.hash);
                std::vector<BYTE> b{ (BYTE)(++packet >> 8), (BYTE)packet };
                MqttText(b, topic); b.push_back(0);
                if (!tls.Send(MqttPacket(0x82, b))) return false;
            }
        }
        room = next;

        if (!topic.empty()) {
            Look mine; DWORD at = 0;
            LONG number = link_->mine.ReadSure(mine, &at);
            bool asked = poke_ != poked && now - sentAt > 1500;
            if (number && mine.version && mine.who && (!sent || (number != sent && now - sentAt > 400) || now - sentAt > (DWORD)kBeat || asked)) {
                mine.fireAge = (UINT16)(std::min)(65535u, mine.fireAge + (unsigned)(now - at) / 100u);   // how old the salute is by this second
                mine.flags &= ~kBye;
                look = mine; poked = poke_;
                if (!publish(look)) return false;
                sent = number; sentAt = now;
            }
        }
        if (now - ping > 20000) { ping = now; if (!tls.Send(MqttPacket(0xC0, {}))) return false; }
        if (now - heard > 45000) return false;   // our pings have to be answered sooner

        plain.clear();
        if (!tls.Receive(plain, 100)) return false;
        if (!plain.empty()) heard = now;
        reader.Feed(plain.data(), plain.size());
        while (reader.Next(kind, body)) {
            if (kind >> 4 != 3 || topic.empty()) continue;
            if (now - window >= 2000) { window = now; count = 0; }
            if (++count > 400) continue;         // a flood is thrown away before any cryptography
            size_t name = body.size() > 2 ? (size_t)(body[0] << 8 | body[1]) : 0;
            if (name != topic.size() || body.size() != 2 + name + kPacketSize || memcmp(&body[2], topic.data(), name)) continue;
            Look l;
            if (!PacketOpen(keys, &body[2 + name], kPacketSize, l)) continue;
            std::lock_guard<std::mutex> g(roomGate_);
            if (memcmp(roomNow_, room.hash, 32)) continue;   // the other thread already moved to the next lobby
            if (table_.Take(l, room, now) == 2) poke_++;
        }
        if (reader.bad) return false;
    }
}
