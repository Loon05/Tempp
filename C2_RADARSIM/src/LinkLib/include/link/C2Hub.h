#pragma once
// C2Hub.h - quan ly nhieu C2Client + bang quy dao hop nhat khoa (linkId, TN) + cau hinh INI. Khong UI.
#include <memory>
#include "link/C2Client.h"
#include "link/Merge.h"

namespace lnk {

struct RadarConfig {
    std::string name;
    std::string ip;            // IPv4 hop le (ParseIPv4 nghiem)
    uint16_t    port;          // cong yeu cau cua radar, 1..65535
    bool        enabled;
    uint16_t    localPort;     // 0 = tu cap (INI: LocalPort, tuy chon)
    RadarConfig() : ip("127.0.0.1"), port(8000), enabled(true), localPort(0) {}
};

struct CenterConfig {
    uint8_t     uid;           // 1..255 (radar quyet dinh hop le hay khong)
    std::string bindIp;        // "" hoac "0.0.0.0" = INADDR_ANY
    double      timeScale;     // > 0, mac dinh 1.0
    CenterConfig() : uid(2), timeScale(1.0) {}
};

struct LinkInfo {
    int         linkId;
    RadarConfig cfg;
    LinkState   state;
    uint16_t    localPort, remotePort;
    uint8_t     sac, sic;
    size_t      trackCount;
    ClientStats stats;
    SyncInfo    sync;          // offset, rtt, quality, clockSteps (SPEC muc 8.5)
    LinkTrackStats hist;       // late, dup, gap, blocked, staleRemoved
    LinkInfo() : linkId(0), state(LINK_IDLE), localPort(0), remotePort(0), sac(0), sic(0), trackCount(0) {}
};

class C2Hub {
public:
    C2Hub();
    ~C2Hub();                                               // Stop() neu con chay
    void         SetCenter(const CenterConfig& c);          // ap dung cho link mo SAU do
    CenterConfig Center() const;
    void         SetClock(IClock* c);                       // dong ho C2 cho link mo SAU do (nullptr = SystemClock()); nguoi goi so huu: phai song lau hon C2Hub (ke ca sau Stop()/destructor)
    void         SetHistoryConfig(const HistoryConfig& h);  // depth/stale/...; timeScale lay tu CenterConfig khi Start

    // Cau hinh dung duoc ca luc chua Start. Dang chay: AddRadar(enabled) mo link ngay.
    int  AddRadar(const RadarConfig& r);                    // linkId tang dan tu 1, khong tai dung; -1 neu ip/port sai, trung (ip,port), hoac da du MAX_LINKS
    bool RemoveRadar(int linkId);                           // ngat sach + xoa track cua link
    bool SetEnabled(int linkId, bool enabled);              // false = ngat sach + xoa track, state IDLE

    bool Start();                                           // mo link cho moi radar enabled; false neu bindIp sai
    void Stop();                                            // ngat sach moi link (dong thoi, khong cong don), xoa het track
    bool IsRunning() const;

    bool GetLink(int linkId, LinkInfo& out) const;
    std::vector<LinkInfo> Links() const;                    // theo linkId tang dan
    std::vector<HubTrack> Tracks() const;                   // bang hop nhat
    size_t TrackCount() const;
    std::vector<TrackRecord> History(int linkId, uint16_t tn) const;               // lich su 1 quy dao
    std::vector<MergedTrack> Merged(double tMs, double maxExtrapMs = 60000.0) const;   // Tracks() -> MergeAtTime

    EventLog&  Events();                                    // 500 ban ghi
    PacketLog& Packets();                                   // 5000 ban ghi

    // INI: [Center] Uid BindIp TimeScale; [Radar1..N] Name Ip Port Enabled (LocalPort tuy chon).
    bool LoadIni(const std::string& path);                  // false neu khong doc duoc; thay the toan bo danh sach radar
    bool SaveIni(const std::string& path) const;
private:
    C2Hub(const C2Hub&);
    C2Hub& operator=(const C2Hub&);
    struct Impl;
    std::unique_ptr<Impl> p_;
};

} // namespace lnk
