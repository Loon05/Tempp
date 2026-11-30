#pragma once
// LinkTypes.h - kieu dung chung cua LinkLib (khong phu thuoc MFC, khong lo AsterixLib ra header cong khai).
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace lnk {

const int      MAX_LINKS         = 32;     // so lien ket radar toi da cua 1 Hub (>=16)
const uint16_t MAX_TN            = 4095;   // CAT-062 I062/040 chi 12 bit: TN hop le 1..4095
const int      MAX_PUR_SESSIONS  = 10;     // cong phien base+1..base+10

// Thoi gian don dieu (ms) dung cho log goi/su kien.
inline int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Chat luong dong bo gio radar<->C2 cua 1 lien ket / 1 ban ghi (docs\SPEC.md muc 8).
enum SyncQuality { SYNC_NONE = 0, SYNC_ONEWAY = 1, SYNC_TWOWAY = 2 };

// Du lieu 1 quy dao o dang ung dung (do / m / m/s). Cac truong nay chinh la phan CAT-062 mang duoc.
struct LinkTrack {
    uint16_t tn;
    double   latDeg, lonDeg;
    bool     hasAlt;  double altM;
    bool     hasVel;  double speedMs, headingDeg;   // heading: do, 0 = Bac that, chieu kim dong ho
    bool     hasTime; uint32_t time128;             // gio LOCAL cua may radar luc TINH vi tri (I062/070, 1/128 s mod ngay).
                                                    // hasTime=false: PurServer dong dau bang dong ho radar luc gui; client luon dat hasTime=true
    uint8_t  type;                                  // 0..15 -> Target Type (I062/080 octet 4)
    bool     hasTq;   uint8_t tq;                   // 0..255 -> FRN 26 (1 octet)
    LinkTrack() : tn(0), latDeg(0), lonDeg(0), hasAlt(false), altM(0),
                  hasVel(false), speedMs(0), headingDeg(0), hasTime(false), time128(0), type(0), hasTq(false), tq(0) {}
};

// 1 dong cua bang quy dao hop nhat cua Hub. Khoa = (linkId, tn).
struct HubTrack {
    int       linkId;
    uint8_t   sac, sic;       // nguon, hoc tu I062/010
    LinkTrack t;
    int64_t   lastRxMs;       // NowMs() cua lan cap nhat cuoi
    // Thoi gian (SPEC muc 8). Quy dao nap bang TrackTable::Upsert (cu) de 0 / SYNC_NONE.
    uint32_t    rawRadarTime;     // time128 tho cua ban ghi hien tai (gio local radar, mod ngay)
    double      rxTimeMs;         // gio tuong C2 luc nhan (ms tuyet doi)
    double      correctedTimeMs;  // gio radar quy ve truc C2, ms (trung tam, lien tuc qua nua dem)
    SyncQuality quality;
    uint32_t    epoch;            // thoi ky gio radar (tang khi radar nhay gio)
    HubTrack() : linkId(0), sac(0), sic(0), lastRxMs(0), rawRadarTime(0), rxTimeMs(0), correctedTimeMs(0), quality(SYNC_NONE), epoch(0) {}
};

enum LinkState {
    LINK_IDLE = 0,       // chua Start / bi tat (Enabled=0) / da dung
    LINK_CONNECTING,     // da gui REQ_CONNECT, cho ACK (hoac dang cho lich retry)
    LINK_SESSION,        // da co ACK_CONNECT, chua co ACK_SERVICE
    LINK_STREAMING,      // ACK_SERVICE(SID=2) da nhan: dang nhan quy dao
    LINK_CLOSING         // dang ngat dung trinh tu TER_SERVICE -> REQ_DISCONN
};

// Lich thu ket noi lai theo C-08. attemptsMade = so lan REQ_CONNECT da gui trong dot ket noi nay (>=0).
// Tra ve so giay (CHUA chia timeScale) phai cho truoc lan gui tiep theo:
//   0 -> 0 (gui ngay), 1 -> 60, 2 -> 60, >=3 -> 300.
double RetryDelaySec(int attemptsMade);

} // namespace lnk
