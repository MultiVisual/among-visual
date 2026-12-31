// Launcher side of the exchange: MQTT 3.1.1 over Schannel TLS 1.2, two public brokers, one thread each.
#pragma once
#include "net_crypto.h"
#include "net_link.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

// Cuts a byte stream into MQTT packets. Never trusts a length: oversized packets are skipped, not stored.
class MqttReader {
    std::vector<BYTE> buf_;
    size_t skip_ = 0;
public:
    static const size_t kMost = 4096;
    bool bad = false;
    void Feed(const BYTE* p, size_t n);
    bool Next(int& kind, std::vector<BYTE>& body);
};
std::vector<BYTE> MqttPacket(int kind, const std::vector<BYTE>& body);
void MqttText(std::vector<BYTE>& to, const std::string& s);

// Players heard in the current room. The same packet comes from both brokers, so repeats and old numbers are dropped.
class NetTable {
    std::mutex gate_;
    struct Row { Look look{}; bool used = false; DWORD heard = 0, written = 0, window = 0; int count = 0; };
    Row rows_[kSlots];
    NetLink& link_;
public:
    static const int kForget = 38000, kPerSecond = 8;
    explicit NetTable(NetLink& l) : link_(l) {}
    // 0 dropped, 1 accepted, 2 accepted and this player was not here before
    int Take(const Look& l, const NetRoom& room, DWORD now);
    void Clear(DWORD now);
};

class NetHost {
    DWORD pid_;
    NetLink link_;
    NetTable table_{ link_ };
    HANDLE quit_;
    std::vector<std::thread> threads_;
    std::atomic<int> lines_{ 0 }, busy_{ 0 };
    std::atomic<DWORD> poke_{ 0 };           // somebody new came: show ourselves at once
    std::mutex roomGate_;
    BYTE roomNow_[32] = {};

    bool Wanted() const;
    void Line(std::string host);
    void Serve(const std::string& host);
    bool Talk(const std::string& host);      // true = we ended the talk ourselves
public:
    explicit NetHost(DWORD pid);
    ~NetHost();
    DWORD Game() const { return pid_; }
    int Lines() const { return lines_; }
    static const int kBeat = 10000;
};
