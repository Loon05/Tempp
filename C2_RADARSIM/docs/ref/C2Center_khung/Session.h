#pragma once
// Session.h (Trung tam) - C2_Session (1 phien toi 1 Radar, co may trang thai), CC_Session (danh sach)
// KHUNG khai bao; than ham viet trong Session.cpp.
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "Socket.h"
#include "Track.h"
#include "Block.h"
#include "Control.h"
#include "Local.h"
#include "Rada.h"

struct C2_Env {
    CC_Track* tracks = nullptr;
    CC_Block* blocks = nullptr;
    C2_Local* local  = nullptr;
    HWND      notify = nullptr;
};

class C2_Session {
public:
    C2_Rada  rada;
    std::atomic<C2_SessState> state{ C2_SessState::Closed };
    uint16_t dataPort = 0;                       // cong phien rieng Radar cap (10000+n)
    std::chrono::system_clock::time_point connectedAt;
    uint64_t rxBlocks = 0, rxTracks = 0;

    bool Start(const C2_Env& env, const C2_Rada& r);
    void Stop();                                 // gui DISCONNECT neu dang Connected
private:
    void Run();
    // May trang thai (moi vong select 200ms):
    //  Closed/Backoff : cho backoffSec -> Connecting
    //  Connecting     : mo socket, gui CONNECT_REQ(userId) toi rada.ip:rada.port moi retrySec;
    //                   nhan CONNECT_ACK(port) -> dataPort=port, state=Connected
    //                   nhan CONNECT_NAK -> Backoff
    //  Connected      : gui KEEPALIVE moi keepAliveSec toi rada.ip:dataPort;
    //                   nhan CAT-062 -> decodeBlock -> tracks->Upsert (gan sac/sic) -> PostMessage(WM_C2_TRACK)
    //                   timeoutSec khong nhan gi -> tracks->ClearSource(sac,sic), dong socket, Backoff
    //  Moi 5s: tracks->PurgeStale() de don quy dao "ma".   Moi goi: blocks->Add(Rx/Tx, ...)
    C2_Env env_;
    C2_Socket sock_;
    std::thread th_;
    std::atomic<bool> run_{ false };
};

class CC_Session {
public:
    struct Info { std::string name, ip; uint16_t port, dataPort; C2_SessState state; uint64_t rxBlocks, rxTracks; };
    void   StartAll(const C2_Env& env, const std::vector<C2_Rada>& radas);   // moi Rada enabled = 1 phien, 1 thread
    void   StopAll();
    std::vector<Info> Snapshot() const;
private:
    mutable std::mutex m_;
    std::vector<std::unique_ptr<C2_Session>> list_;
};
