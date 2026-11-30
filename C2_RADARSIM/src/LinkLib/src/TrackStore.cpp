// TrackStore.cpp - nguon quy dao (TrackStore) va bang quy dao hop nhat khoa (linkId, TN) (TrackTable). Thread-safe.
#include "link/TrackStore.h"
#include <iterator>

namespace lnk {

namespace {
inline bool TnOk(uint16_t tn) { return tn >= 1 && tn <= MAX_TN; }
inline uint32_t Key(int linkId, uint16_t tn) { return (static_cast<uint32_t>(linkId) << 16) | tn; }
inline int KeyLink(uint32_t k) { return static_cast<int>(k >> 16); }

HubTrack MakeHub(const TrackRecord& r) {
    HubTrack h;
    h.linkId = r.linkId; h.sac = r.sac; h.sic = r.sic; h.t = r.t;
    h.lastRxMs = NowMs();
    h.rawRadarTime = r.rawRadarTime; h.rxTimeMs = r.rxTimeMs; h.correctedTimeMs = r.correctedTimeMs;
    h.quality = r.quality; h.epoch = r.epoch;
    return h;
}
void Accumulate(LinkTrackStats& a, const LinkTrackStats& b) {
    a.late += b.late; a.dup += b.dup; a.gap += b.gap; a.blocked += b.blocked;
    a.terminated += b.terminated; a.staleRemoved += b.staleRemoved; a.dropped += b.dropped;
}
} // namespace

// ---------------- TrackStore ----------------
bool TrackStore::Upsert(const LinkTrack& t) {
    if (!TnOk(t.tn)) return false;
    std::lock_guard<std::mutex> g(m_);
    map_[t.tn] = t;
    return true;
}
bool TrackStore::Remove(uint16_t tn) {
    std::lock_guard<std::mutex> g(m_);
    return map_.erase(tn) > 0;
}
std::vector<LinkTrack> TrackStore::Snapshot() const {
    std::lock_guard<std::mutex> g(m_);
    std::vector<LinkTrack> v; v.reserve(map_.size());
    for (std::map<uint16_t, LinkTrack>::const_iterator it = map_.begin(); it != map_.end(); ++it) v.push_back(it->second);   // std::map: da sap theo TN
    return v;
}
size_t TrackStore::Size() const { std::lock_guard<std::mutex> g(m_); return map_.size(); }
void TrackStore::Clear() { std::lock_guard<std::mutex> g(m_); map_.clear(); }

// ---------------- TrackTable ----------------
// Quy uoc noi bo: map_ la "vi tri hien tai" (nguon cua Snapshot); hist_ la lich su + tombstone (chi co khi nap bang Ingest/Terminate).
// Bo dem cong don cua 1 link = acc_[link] (tu cac lich su da bi xoa) + tong bo dem cua cac lich su dang con.

void TrackTable::Upsert(int linkId, uint8_t sac, uint8_t sic, const LinkTrack& t) {
    std::lock_guard<std::mutex> g(m_);
    HubTrack h; h.linkId = linkId; h.sac = sac; h.sic = sic; h.t = t; h.lastRxMs = NowMs();   // truong thoi gian = 0, SYNC_NONE
    map_[Key(linkId, t.tn)] = h;
}

bool TrackTable::Remove(int linkId, uint16_t tn) {
    std::lock_guard<std::mutex> g(m_);
    const uint32_t k = Key(linkId, tn);
    std::map<uint32_t, TrackHistory>::iterator hi = hist_.find(k);
    if (hi != hist_.end()) { Accumulate(acc_[linkId], hi->second.Counters()); hist_.erase(hi); }
    return map_.erase(k) > 0;
}

size_t TrackTable::ClearLink(int linkId) {
    std::lock_guard<std::mutex> g(m_);
    const uint32_t lo = Key(linkId, 0), hi = Key(linkId, 0xFFFF);
    size_t n = 0;
    std::map<uint32_t, HubTrack>::iterator a = map_.lower_bound(lo), b = map_.upper_bound(hi);
    n = static_cast<size_t>(std::distance(a, b));
    map_.erase(a, b);
    std::map<uint32_t, TrackHistory>::iterator ha = hist_.lower_bound(lo), hb = hist_.upper_bound(hi);
    for (std::map<uint32_t, TrackHistory>::iterator it = ha; it != hb; ++it) Accumulate(acc_[linkId], it->second.Counters());
    hist_.erase(ha, hb);
    return n;
}

std::vector<HubTrack> TrackTable::Snapshot() const {
    std::lock_guard<std::mutex> g(m_);
    std::vector<HubTrack> v; v.reserve(map_.size());
    for (std::map<uint32_t, HubTrack>::const_iterator it = map_.begin(); it != map_.end(); ++it) v.push_back(it->second);
    return v;
}
std::vector<HubTrack> TrackTable::SnapshotLink(int linkId) const {
    std::lock_guard<std::mutex> g(m_);
    std::vector<HubTrack> v;
    for (std::map<uint32_t, HubTrack>::const_iterator it = map_.lower_bound(Key(linkId, 0)); it != map_.end() && KeyLink(it->first) == linkId; ++it)
        v.push_back(it->second);
    return v;
}
size_t TrackTable::Size() const { std::lock_guard<std::mutex> g(m_); return map_.size(); }
size_t TrackTable::SizeLink(int linkId) const {
    std::lock_guard<std::mutex> g(m_);
    size_t n = 0;
    for (std::map<uint32_t, HubTrack>::const_iterator it = map_.lower_bound(Key(linkId, 0)); it != map_.end() && KeyLink(it->first) == linkId; ++it) ++n;
    return n;
}

void TrackTable::SetConfig(const HistoryConfig& c) { std::lock_guard<std::mutex> g(m_); hcfg_ = c; }
HistoryConfig TrackTable::Config() const { std::lock_guard<std::mutex> g(m_); return hcfg_; }

IngestResult TrackTable::Ingest(const TrackRecord& r) {
    if (!TnOk(r.t.tn)) return ING_REJECTED;
    std::lock_guard<std::mutex> g(m_);
    const uint32_t k = Key(r.linkId, r.t.tn);
    std::map<uint32_t, TrackHistory>::iterator hi = hist_.find(k);
    if (hi == hist_.end()) hi = hist_.insert(std::make_pair(k, TrackHistory(hcfg_))).first;
    IngestResult res = hi->second.Add(r);
    if (res == ING_NEWEST) map_[k] = MakeHub(r);              // ban ghi moi nhat = vi tri hien tai
    return res;
}

IngestResult TrackTable::Terminate(const TrackRecord& r) {
    if (!TnOk(r.t.tn)) return ING_REJECTED;
    std::lock_guard<std::mutex> g(m_);
    const uint32_t k = Key(r.linkId, r.t.tn);
    std::map<uint32_t, TrackHistory>::iterator hi = hist_.find(k);
    if (hi == hist_.end()) hi = hist_.insert(std::make_pair(k, TrackHistory(hcfg_))).first;
    IngestResult res = hi->second.Terminate(r);
    if (res == ING_TERMINATED) map_.erase(k);                // quy dao chet; tombstone giu trong lich su
    return res;
}

size_t TrackTable::Sweep(int linkId, int64_t nowMonoUs) {
    std::lock_guard<std::mutex> g(m_);
    const uint32_t lo = Key(linkId, 0), hi = Key(linkId, 0xFFFF);
    size_t removed = 0;
    std::map<uint32_t, TrackHistory>::iterator it = hist_.lower_bound(lo);
    while (it != hist_.end() && it->first <= hi) {
        SweepResult sr = it->second.Sweep(nowMonoUs);
        if (sr == SW_NONE) { ++it; continue; }
        if (sr == SW_STALE_REMOVED) { map_.erase(it->first); ++removed; }
        Accumulate(acc_[linkId], it->second.Counters());     // lich su rong + khong tombstone: bo han, giu bo dem
        it = hist_.erase(it);
    }
    return removed;
}

std::vector<TrackRecord> TrackTable::History(int linkId, uint16_t tn) const {
    std::lock_guard<std::mutex> g(m_);
    std::map<uint32_t, TrackHistory>::const_iterator it = hist_.find(Key(linkId, tn));
    return it == hist_.end() ? std::vector<TrackRecord>() : it->second.Records();
}

void TrackTable::ResetStats() {
    std::lock_guard<std::mutex> g(m_);
    acc_.clear();
}

LinkTrackStats TrackTable::Stats(int linkId) const {
    std::lock_guard<std::mutex> g(m_);
    LinkTrackStats s;
    std::map<int, LinkTrackStats>::const_iterator ai = acc_.find(linkId);
    if (ai != acc_.end()) s = ai->second;
    for (std::map<uint32_t, TrackHistory>::const_iterator it = hist_.lower_bound(Key(linkId, 0)); it != hist_.end() && KeyLink(it->first) == linkId; ++it)
        Accumulate(s, it->second.Counters());
    return s;
}

} // namespace lnk
