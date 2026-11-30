#pragma once
// ClockSync.h - dong ho tiem duoc (IClock), uoc luong do lech gio radar<->C2 (ClockSync, lop thuan, 1 doi tuong / lien ket).
// Dac ta: docs\SPEC.md muc 8 (CLK-xx). Don vi: tick = 1/128 s (ASTERIX Time128); ms = double.
#include <memory>
#include "link/LinkTypes.h"   // SyncQuality: SYNC_NONE=0, SYNC_ONEWAY, SYNC_TWOWAY

namespace lnk {

const int64_t TICKS_PER_DAY = 24LL * 3600 * 128;         // 11059200: Time128 mod ngay
const double  MS_PER_TICK   = 1000.0 / 128.0;             // 7.8125 ms = 1 LSB
const double  MS_PER_DAY    = 86400000.0;
inline double TicksToMs(double ticks) { return ticks * MS_PER_TICK; }

// Mot lan doc dong ho: gio tuong cuc bo (tuyet doi, KHONG mod ngay) + monotonic. Doc CUNG LUC.
struct Stamp {
    int64_t wallTicks;   // gio tuong cuc bo, 1/128 s, tinh tu 1 moc nua dem bat ky (lien tuc qua nua dem); gio trong ngay = wallTicks mod TICKS_PER_DAY
    int64_t monoUs;      // dong ho don dieu, micro giay (khong nhay)
    Stamp() : wallTicks(0), monoUs(0) {}
    Stamp(int64_t w, int64_t m) : wallTicks(w), monoUs(m) {}
};

struct IClock {
    virtual ~IClock() {}
    virtual Stamp Now() const = 0;                        // thread-safe
};
IClock& SystemClock();                                    // gio he thong that (local time) + steady_clock

struct ClockSyncConfig {
    double windowMs;            // cua so mau 2 chieu (monotonic ms), mac dinh 600000
    double oneWayWindowMs;      // cua so mau 1 chieu, mac dinh 120000
    double ackTimeoutMs;        // ACK den sau REQ qua han nay -> khong lam mau, mac dinh 3000
    double driftPpm;            // chi phi mau = rtt/2 + tuoi*driftPpm*1e-6 (chon min), mac dinh 100
    double stepMs;              // lech > stepMs so voi uoc luong (2 chieu, hoac 1 chieu nhay toi) = nhay gio radar, mac dinh 2000
    double backStepMs;          // 1 chieu nhay LUI: T-rx thap hon uoc luong > backStepMs (gio cu hop le <= vai giay), mac dinh 30000
    int    backStepCount;       // so mau 1 chieu LIEN TIEP thap lien tuc de ket luan nhay lui, mac dinh 2
    ClockSyncConfig() : windowMs(600000), oneWayWindowMs(120000), ackTimeoutMs(3000), driftPpm(100),
                        stepMs(2000), backStepMs(30000), backStepCount(2) {}
};

struct SyncInfo {
    SyncQuality quality;        // NONE (chua co mau) / ONEWAY / TWOWAY
    double      offsetMs;       // radar - C2, trong [-12h, +12h); 0 neu NONE
    double      rttMs;          // rtt cua mau 2 chieu dang dung (0 neu khong co)
    double      errBoundMs;     // can sai so: TWOWAY = rtt/2 + tuoi*drift; ONEWAY = 0 (khong biet, chi la can duoi)
    uint64_t    twoWaySamples;  // so mau 2 chieu da nhan (tong doi)
    uint64_t    oneWaySamples;
    uint64_t    rejectedAcks;   // ACK khong ghep duoc / qua han / khong nhat quan
    uint64_t    clockSteps;     // so lan phat hien radar nhay gio
    uint32_t    epoch;          // = clockSteps (so thu tu thoi ky gio radar)
    SyncInfo();
};

// Ket qua hieu chinh 1 ban ghi.
struct CorrectedTime {
    bool        valid;              // false neu rawTicks >= TICKS_PER_DAY (khong ghi nhan, khong lam mau)
    uint32_t    rawRadarTime;       // = rawTicks (Time128 tho, mod ngay)
    double      rawUnwrapMs;        // gio radar tho da unwrap lien tuc trong epoch (goc tuy y), dung SAP THU TU noi bo 1 radar
    double      rxTimeMs;           // gio tuong C2 luc RX (ms, tuyet doi = stamp.wallTicks * MS_PER_TICK)
    double      correctedTimeMs;    // gio radar quy ve truc C2 (cung truc rxTimeMs)
    SyncQuality quality;            // chat luong luc hieu chinh
    uint32_t    epoch;
    CorrectedTime();
};

class ClockSync {
public:
    explicit ClockSync(const ClockSyncConfig& cfg = ClockSyncConfig());

    // --- mau 2 chieu: REQ_CONNECT (t0) -> ACK_CONNECT (T trong ACK, t3) ---
    // Chi 1 REQ dang cho: goi lai thay REQ cu. ACK khong co ma giao dich nen ghep voi REQ dang cho.
    void OnReqSent(const Stamp& t0);
    // true neu thanh mau 2 chieu. false (rejectedAcks++) neu: khong co REQ dang cho; REQ da dung roi; (t3-t0) > ackTimeoutMs;
    // radarTicks >= TICKS_PER_DAY; hoac KHONG NHAT QUAN voi can duoi 1 chieu (offset2 + rtt/2 + 1 LSB < max(T-rx) 1 chieu).
    // Mau lech uoc luong hien tai > stepMs -> nhay gio (xem Observe).
    bool OnAck(uint32_t radarTicks, const Stamp& t3);

    // --- mau 1 chieu + hieu chinh ban ghi CAT-062/063 (T = time128 cua ban ghi, rx = Stamp ngay sau recvfrom) ---
    // Them mau 1 chieu (offset = T - rx, cuc tri DUNG PHIA: lay MAX trong cua so vi gio ban ghi chi co the CU hon),
    // phat hien nhay gio (dat lai bo uoc luong, clockSteps++, epoch++, mau kich hoat duoc nap lai lam mau dau tien),
    // roi tinh CorrectedTime. Khi da co mau 2 chieu: offset lay tu mau 2 chieu, mau 1 chieu chi de can duoi/nhay gio.
    CorrectedTime Observe(uint32_t radarTicks, const Stamp& rx);

    SyncInfo Info() const;
    void     Reset();                                    // xoa het (giu bo dem tong doi: clockSteps/epoch KHONG ve 0)
private:
    struct Impl;
    std::shared_ptr<Impl> p_;
};

} // namespace lnk
