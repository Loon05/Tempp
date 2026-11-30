#pragma once
// TrackHistory.h - lich su 1 quy dao (lop thuan, khong thread/khong IO) + kieu dung chung. Dac ta: docs\SPEC.md muc 8.3.
#include <deque>
#include "link/ClockSync.h"

namespace lnk {

// 1 ban ghi quy dao da hieu chinh gio. Khoa sap thu tu trong 1 quy dao = (epoch, rawUnwrapMs) - GIO RADAR THO, khong phu thuoc offset.
struct TrackRecord {
    int         linkId;
    uint8_t     sac, sic;
    LinkTrack   t;                  // t.tn = so hieu quy dao; hasTime/time128 = gio radar tho
    bool        isNew;              // TSB (NEW) hay UPD
    uint32_t    rawRadarTime;       // time128 tho (mod ngay)
    double      rawUnwrapMs;        // tu CorrectedTime
    uint32_t    epoch;
    double      rxTimeMs;           // gio tuong C2 luc RX
    double      correctedTimeMs;    // gio da hieu chinh (ms, trung tam)
    SyncQuality quality;
    int64_t     rxMonoUs;           // monotonic luc RX (dung cho stale/tombstone)
    TrackRecord() : linkId(0), sac(0), sic(0), isNew(false), rawRadarTime(0), rawUnwrapMs(0), epoch(0),
                    rxTimeMs(0), correctedTimeMs(0), quality(SYNC_NONE), rxMonoUs(0) {}
};

enum IngestResult {
    ING_NEWEST = 0,     // tro thanh vi tri hien tai (moi nhat)
    ING_LATE,           // den muon: chen vao lich su (hoac bi bo neu cu hon ban ghi cu nhat khi day), khong doi vi tri hien tai; late++
    ING_DUP,            // trung (cung TN + rawUnwrapMs + epoch + noi dung; TSE lap): bo, dup++
    ING_TOMBSTONED,     // bi tombstone chan (UPD, hoac NEW khong moi hon TSE): bo, blocked++
    ING_TERMINATED,     // TSE ap dung: quy dao chet + tao tombstone (ke ca quy dao chua tung thay)
    ING_STALE_TSE,      // TSE CU hon ban ghi moi nhat (quy dao da cap nhat sau do): bo qua, quy dao van song
    ING_REJECTED        // TN ngoai 1..MAX_TN
};

struct HistoryConfig {
    size_t depth;             // so ban ghi toi da / quy dao, mac dinh 256
    double updatePeriodSec;   // chu ky cap nhat radar (de dem gap), mac dinh 5
    double gapFactor;         // gap = khoang giua 2 ban ghi lien tiep (cung epoch) > gapFactor*updatePeriod, mac dinh 1.5
    double staleSec;          // khong nhan gi cho quy dao > staleSec -> C2 xoa ("ma"), mac dinh 45
    double tombstoneSec;      // giu tombstone chong hoi sinh, mac dinh 120
    double timeScale;         // chia moi khoang giay o tren (staleSec, tombstoneSec, updatePeriodSec), mac dinh 1
    HistoryConfig() : depth(256), updatePeriodSec(5), gapFactor(1.5), staleSec(45), tombstoneSec(120), timeScale(1.0) {}
};

// Bo dem (cong don theo lien ket trong TrackTable, khong mat khi quy dao bi xoa).
struct LinkTrackStats {
    uint64_t late, dup, gap, blocked, terminated, staleRemoved, dropped;
    LinkTrackStats() : late(0), dup(0), gap(0), blocked(0), terminated(0), staleRemoved(0), dropped(0) {}
};

enum SweepResult { SW_NONE = 0, SW_STALE_REMOVED, SW_FORGOTTEN };

class TrackHistory {
public:
    explicit TrackHistory(const HistoryConfig& cfg = HistoryConfig());
    IngestResult Add(const TrackRecord& r);          // NEW/UPD
    IngestResult Terminate(const TrackRecord& r);    // TSE (khoa = r.epoch, r.rawUnwrapMs)
    // nowMonoUs: SW_STALE_REMOVED neu song ma (now - rxMonoUs cua ban ghi cuoi) > staleSec/timeScale (xoa vi tri + lich su, KHONG tao tombstone);
    //            SW_FORGOTTEN neu tombstone qua tombstoneSec/timeScale (xoa tombstone).
    SweepResult Sweep(int64_t nowMonoUs);
    bool Alive() const;
    bool Tombstoned() const;
    bool Current(TrackRecord& out) const;            // false neu khong song
    std::vector<TrackRecord> Records() const;        // cu -> moi theo (epoch, rawUnwrapMs)
    size_t Size() const;
    LinkTrackStats Counters() const;
private:
    HistoryConfig          cfg_;
    std::deque<TrackRecord> recs_;
    bool                   tomb_;
    uint32_t               tombEpoch_;
    double                 tombRaw_;
    int64_t                tombMonoUs_;
    int64_t                lastRxUs_;         // rxMonoUs lon nhat cua goi hop le (ke ca late/dup) - dong ho "ma"
    LinkTrackStats         st_;
};

} // namespace lnk
