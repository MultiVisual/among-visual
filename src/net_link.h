// Shared memory between the launcher (network) and the module inside the game.
// Every block has one writer and a sequence counter: odd while it is being written, even once it is whole.
#pragma once
#include "look.h"
#include <cstring>
#include <stdio.h>

static const int kSlots = 64, kPeople = 32;

struct NetRoom {            // written by the game
    BYTE hash[32];          // SHA-256 of the lobby code, the code itself never leaves the game process
    UINT32 on;              // 0 = no lobby to share with
    UINT32 count;
    UINT64 people[kPeople]; // fingerprints of the players in this lobby
};

template <class T> struct SeqBlock {
    volatile LONG number;
    LONG tick;
    T data;

    void Write(const T& v, DWORD now) {
        LONG next = (number | 1) + 1;
        if (next == 0) next = 2;                 // zero means "never written"
        InterlockedExchange(&number, next - 1);  // odd: readers step back
        MemoryBarrier();
        tick = (LONG)now;
        memcpy((void*)&data, &v, sizeof v);
        MemoryBarrier();
        InterlockedExchange(&number, next);
    }
    // Number of the record, 0 = empty or being changed right now.
    LONG Read(T& v, DWORD* at = nullptr) const {
        LONG before = number;
        if (!before || before & 1) return 0;
        MemoryBarrier();
        LONG t = tick;
        memcpy(&v, (const void*)&data, sizeof v);
        MemoryBarrier();
        if (number != before) return 0;
        if (at) *at = (DWORD)t;
        return before;
    }
    LONG ReadSure(T& v, DWORD* at = nullptr) const {   // the writer needs microseconds, so a few tries are enough
        if (!number) return 0;
        for (int i = 0; i < 200; i++) { if (LONG n = Read(v, at)) return n; YieldProcessor(); }
        return 0;
    }
};

struct NetMemory {
    volatile LONG magic;
    // from the game
    volatile LONG on;          // exchange is switched on
    volatile LONG gameAlive;   // tick count
    // from the launcher
    volatile LONG hostAlive;
    volatile LONG lines;       // connected brokers
    volatile LONG hostPid;
    SeqBlock<NetRoom> room;
    SeqBlock<Look> mine;
    SeqBlock<Look> slots[kSlots];
};

class NetLink {
    HANDLE file_ = nullptr;
    NetMemory* m_ = nullptr;
public:
    static const LONG kMagic = 0x31564D41;   // "AMV1"
    ~NetLink() { Close(); }
    bool Open(DWORD pid) {
        if (m_) return true;
        wchar_t name[64]; swprintf_s(name, L"Local\\AmongVisual_net1_%lu", pid);
        file_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(NetMemory), name);
        if (!file_) return false;
        m_ = (NetMemory*)MapViewOfFile(file_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(NetMemory));
        if (!m_) { CloseHandle(file_); file_ = nullptr; return false; }
        InterlockedCompareExchange(&m_->magic, kMagic, 0);
        if (m_->magic != kMagic) { Close(); return false; }
        return true;
    }
    void Close() {
        if (m_) UnmapViewOfFile(m_);
        if (file_) CloseHandle(file_);
        m_ = nullptr; file_ = nullptr;
    }
    NetMemory* operator->() const { return m_; }
    explicit operator bool() const { return m_ != nullptr; }
};

inline int Since(LONG tick) { return (int)(GetTickCount() - (DWORD)tick); }
inline LONG TickNow() { LONG t = (LONG)GetTickCount(); return t ? t : 1; }
