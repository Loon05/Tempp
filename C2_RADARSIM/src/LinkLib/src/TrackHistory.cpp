// TrackHistory.cpp - lich su 1 quy dao theo gio radar tho (epoch, rawUnwrapMs), tombstone chong hoi sinh (SPEC muc 8.3).
#include "link/TrackHistory.h"
#include <algorithm>

namespace lnk {

namespace {

// Thu tu tuyen tinh: epoch roi toi gio radar tho (unwrap).
inline bool KeyLess(uint32_t e1, double r1, uint32_t e2, double r2) { return e1 < e2 || (e1 == e2 && r1 < r2); }
inline bool KeyLessRec(const TrackRecord& a, const TrackRecord& b) { return KeyLess(a.epoch, a.rawUnwrapMs, b.epoch, b.rawUnwrapMs); }

// Cung noi dung ung dung (khong tinh TSB / thoi gian nhan): dung de khu trung.
bool SameContent(const LinkTrack& a, const LinkTrack& b) {
    return a.tn == b.tn && a.latDeg == b.latDeg && a.lonDeg == b.lonDeg &&
           a.hasAlt == b.hasAlt && a.altM == b.altM &&
           a.hasVel == b.hasVel && a.speedMs == b.speedMs && a.headingDeg == b.headingDeg &&
           a.hasTime == b.hasTime && a.time128 == b.time128 &&
           a.type == b.type && a.hasTq == b.hasTq && a.tq == b.tq;
}

inline double Scale(const HistoryConfig& c) { return c.timeScale > 0 ? c.timeScale : 1.0; }

} // namespace

TrackHistory::TrackHistory(const HistoryConfig& cfg)
    : cfg_(cfg), tomb_(false), tombEpoch_(0), tombRaw_(0), tombMonoUs_(0), lastRxUs_(0) {}

IngestResult TrackHistory::Add(const TrackRecord& r) {
    if (tomb_) {
        // Chi 1 NEW (TSB) co gio LON HON HAN gio TSE moi lam quy dao song lai; UPD (du moi hon) khong bao gio hoi sinh.
        if (r.isNew && KeyLess(tombEpoch_, tombRaw_, r.epoch, r.rawUnwrapMs)) {
            tomb_ = false;
            recs_.clear();                                   // doi tuong moi dung lai TN: khong tron lich su cu
        } else {
            ++st_.blocked;
            return ING_TOMBSTONED;
        }
    }

    // Khu trung: cung epoch + gio tho + noi dung (khong tinh TSB).
    for (size_t i = 0; i < recs_.size(); ++i) {
        const TrackRecord& x = recs_[i];
        if (x.epoch == r.epoch && x.rawUnwrapMs == r.rawUnwrapMs && SameContent(x.t, r.t)) {
            ++st_.dup;
            lastRxUs_ = std::max(lastRxUs_, r.rxMonoUs);
            return ING_DUP;
        }
    }

    // Vi tri chen: sau moi ban ghi co khoa <= khoa moi (cung gio khac noi dung: den sau la moi nhat).
    std::deque<TrackRecord>::iterator pos = std::upper_bound(recs_.begin(), recs_.end(), r, KeyLessRec);
    const bool newest = (pos == recs_.end());

    if (newest) {
        if (!recs_.empty()) {
            const TrackRecord& last = recs_.back();
            double gapMs = cfg_.gapFactor * cfg_.updatePeriodSec * 1000.0 / Scale(cfg_);
            if (last.epoch == r.epoch && (r.rawUnwrapMs - last.rawUnwrapMs) > gapMs) ++st_.gap;
        }
        recs_.push_back(r);
        if (cfg_.depth > 0) while (recs_.size() > cfg_.depth) recs_.pop_front();
        lastRxUs_ = std::max(lastRxUs_, r.rxMonoUs);
        if (recs_.size() == 1) lastRxUs_ = r.rxMonoUs;       // quy dao vua tao: moc stale = goi dau tien
        return ING_NEWEST;
    }

    // Den muon.
    ++st_.late;
    lastRxUs_ = std::max(lastRxUs_, r.rxMonoUs);
    if (cfg_.depth > 0 && recs_.size() >= cfg_.depth) {
        if (pos == recs_.begin()) { ++st_.dropped; return ING_LATE; }   // cu hon ban ghi cu nhat khi da day: khong luu
        recs_.insert(pos, r);
        recs_.pop_front();                                              // giu depth: bo ban ghi cu nhat
        return ING_LATE;
    }
    recs_.insert(pos, r);
    return ING_LATE;
}

IngestResult TrackHistory::Terminate(const TrackRecord& r) {
    if (tomb_) {                                             // TSE lap (khoi thu 2): khu trung, tombstone giu gio TSE lon nhat
        ++st_.dup;
        if (KeyLess(tombEpoch_, tombRaw_, r.epoch, r.rawUnwrapMs)) { tombEpoch_ = r.epoch; tombRaw_ = r.rawUnwrapMs; }
        tombMonoUs_ = std::max(tombMonoUs_, r.rxMonoUs);
        return ING_DUP;
    }
    if (!recs_.empty() && KeyLessRec(r, recs_.back())) return ING_STALE_TSE;   // TSE cu hon ban ghi moi nhat: quy dao da cap nhat sau do
    recs_.clear();
    tomb_ = true; tombEpoch_ = r.epoch; tombRaw_ = r.rawUnwrapMs; tombMonoUs_ = r.rxMonoUs;
    ++st_.terminated;
    return ING_TERMINATED;
}

SweepResult TrackHistory::Sweep(int64_t nowMonoUs) {
    const double scale = Scale(cfg_);
    if (!recs_.empty()) {
        if (static_cast<double>(nowMonoUs - lastRxUs_) > cfg_.staleSec / scale * 1e6) {
            recs_.clear();                                   // "ma": xoa vi tri + lich su, KHONG tao tombstone
            ++st_.staleRemoved;
            return SW_STALE_REMOVED;
        }
    } else if (tomb_) {
        if (static_cast<double>(nowMonoUs - tombMonoUs_) > cfg_.tombstoneSec / scale * 1e6) {
            tomb_ = false;
            return SW_FORGOTTEN;
        }
    }
    return SW_NONE;
}

bool TrackHistory::Alive() const { return !recs_.empty(); }
bool TrackHistory::Tombstoned() const { return tomb_; }
bool TrackHistory::Current(TrackRecord& out) const {
    if (recs_.empty()) return false;
    out = recs_.back();
    return true;
}
std::vector<TrackRecord> TrackHistory::Records() const { return std::vector<TrackRecord>(recs_.begin(), recs_.end()); }
size_t TrackHistory::Size() const { return recs_.size(); }
LinkTrackStats TrackHistory::Counters() const { return st_; }

} // namespace lnk
