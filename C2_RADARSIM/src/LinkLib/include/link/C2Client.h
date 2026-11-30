#pragma once
// C2Client.h - 1 lien ket C2 -> 1 radar (socket UDP rieng, thread rieng, SessionFsm cua AsterixLib ben trong). Khong UI.
#include <memory>
#include "link/LinkLog.h"
#include "link/TrackStore.h"
#include "link/ClockSync.h"

namespace lnk {

struct ClientConfig {
    int         linkId;        // khoa trong TrackTable va log
    std::string name;
    std::string radarIp;       // chi nhan goi tu IP nay
    uint16_t    radarPort;     // cong yeu cau cua radar (mac dinh 8000)
    uint8_t     uid;           // I061/030
    std::string bindIp;        // "" = INADDR_ANY
    uint16_t    localPort;     // 0 = he thong tu cap
    double      timeScale;     // chia moi khoang thoi gian giao thuc
    IClock*     clock;         // dong ho C2 (nullptr = SystemClock()); RX stamp = clock->Now() LAY NGAY SAU recvfrom.
                               // NGUOI GOI so huu: clock phai song lau hon C2Client (ke ca sau Stop()/destructor); LinkLib khong destroy.
    int         syncBurst;     // so REQ_CONNECT them sau khi mo phien (cach syncBurstGapSec/scale, toi cong phien), mac dinh 3; 0 = tat
    double      syncBurstGapSec;  // mac dinh 1.0
    ClockSyncConfig sync;
    ClientConfig() : linkId(1), radarIp("127.0.0.1"), radarPort(8000), uid(2), localPort(0), timeScale(1.0),
                     clock(nullptr), syncBurst(3), syncBurstGapSec(1.0) {}
};

struct ClientStats {
    uint64_t rxPackets, rxIgnored, rxBad, txPackets, rx062Records, rx063, reconnects;
    ClientStats() : rxPackets(0), rxIgnored(0), rxBad(0), txPackets(0), rx062Records(0), rx063(0), reconnects(0) {}
};

class C2Client {
public:
    C2Client();
    ~C2Client();                                            // = Abort() neu con chay
    // Mo socket, gui REQ_CONNECT ngay, tu DEF_SERVICE(SID=2) khi co ACK_CONNECT. false neu bind loi/ip sai/table null.
    bool Start(const ClientConfig& cfg, TrackTable* table, EventLog* events = nullptr, PacketLog* packets = nullptr);
    // Ngat sach: TER_SERVICE -> (ACK_TERSERV hoac het 10s/scale) -> REQ_DISCONN -> (ACK_DISCONN hoac het 10s/scale) -> dong; xoa track cua link.
    void Stop();
    void Abort();                                           // dong ngay, khong gui gi; xoa track cua link
    bool IsRunning() const;
    LinkState State() const;
    uint16_t  LocalPort() const;                            // cong that cua socket (0 neu chua Start)
    uint16_t  RemotePort() const;                           // cong radar dang dung: cong yeu cau, sau ACK = cong phien
    uint8_t   RadarSac() const;                             // hoc tu ACK_CONNECT/CAT-062
    uint8_t   RadarSic() const;
    ClientStats Stats() const;
    SyncInfo    Sync() const;                               // trang thai ClockSync cua link (offset, rtt, quality, rejectedAcks, clockSteps)
private:
    C2Client(const C2Client&);
    C2Client& operator=(const C2Client&);
    struct Impl;
    std::unique_ptr<Impl> p_;
};

} // namespace lnk
