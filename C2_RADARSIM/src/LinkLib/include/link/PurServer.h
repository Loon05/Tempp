#pragma once
// PurServer.h - may chu phia radar (PUR): cong yeu cau + cong phien base+1..base+10, UDP, thread rieng. Khong UI.
#include <memory>
#include "link/LinkLog.h"
#include "link/TrackStore.h"
#include "link/ClockSync.h"

namespace lnk {

struct PurConfig {
    std::string          bindIp;                 // "" = INADDR_ANY
    uint16_t             requestPort;            // mac dinh 8000; cong phien = requestPort + n (n=1..10)
    uint8_t              sac;                    // I061/010 byte 0 (bitmask radar mo) / I062/010 SAC
    uint8_t              sic;                    // stationId = I061/010 byte 1 / I062/010 SIC
    std::vector<uint8_t> allowedUids;            // rong = {1,2,3,4}
    int                  maxSessions;            // <= MAX_PUR_SESSIONS
    double               timeScale;              // moi khoang thoi gian giao thuc chia cho timeScale (test nhanh)
    double               trackUpdatePeriodSec;   // mac dinh 5 (TRACK_UPDATE_PERIOD), cung chia timeScale
    IClock*              clock;                  // dong ho may radar (nullptr = SystemClock()); dung cho I061/time (ACK), I062/070 (neu hasTime=false), I063.
                                                  // NGUOI GOI so huu: phai song lau hon PurServer (ke ca sau Stop()/destructor); LinkLib khong destroy.
    int                  tseRepeat;              // so lan gui TSE (khoi rieng), mac dinh 2: khoi sau cach 1 s/scale, huy neu TN duoc Upsert lai
    PurConfig() : requestPort(8000), sac(1), sic(1), maxSessions(MAX_PUR_SESSIONS),
                  timeScale(1.0), trackUpdatePeriodSec(5.0), clock(nullptr), tseRepeat(2) {}
};

struct PurSessionInfo {
    int         id;              // 1..10
    uint8_t     uid;
    std::string clientIp;
    uint16_t    clientPort;      // cong center moi nhat (lam moi -> doi theo)
    uint16_t    sessionPort;     // requestPort + id
    bool        serviceOpen;     // da ACK_SERVICE(SID=2)
    double      idleSec;         // giay that tu goi cuoi nhan duoc tu center
    PurSessionInfo() : id(0), uid(0), clientPort(0), sessionPort(0), serviceOpen(false), idleSec(0) {}
};

struct PurStats {
    uint64_t rxPackets, rxBad, txPackets, txRej, tx062Blocks, tx062Records, tx062Terminations, tx063;
    PurStats() : rxPackets(0), rxBad(0), txPackets(0), txRej(0), tx062Blocks(0), tx062Records(0),
                 tx062Terminations(0), tx063(0) {}
};

class PurServer {
public:
    PurServer();
    ~PurServer();
    // false neu bindIp sai, cong yeu cau dang bi chiem, source == nullptr...; LastError() mo ta.
    bool Start(const PurConfig& cfg, ITrackSource* source, EventLog* events = nullptr, PacketLog* packets = nullptr);
    void Stop();                                            // dong moi socket + join thread, goi lai duoc
    bool IsRunning() const;
    std::vector<PurSessionInfo> Sessions() const;
    size_t   SessionCount() const;
    PurStats Stats() const;
    std::string LastError() const;
private:
    PurServer(const PurServer&);
    PurServer& operator=(const PurServer&);
    struct Impl;
    std::unique_ptr<Impl> p_;
};

} // namespace lnk
