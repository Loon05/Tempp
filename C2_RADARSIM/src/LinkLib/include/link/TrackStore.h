#pragma once
// TrackStore.h - nguon quy dao cho PurServer (ITrackSource) va bang quy dao hop nhat cua Hub (TrackTable). Thread-safe.
#include <map>
#include <mutex>
#include "link/TrackHistory.h"

namespace lnk {

class ITrackSource {
public:
    virtual ~ITrackSource() {}
    virtual bool Upsert(const LinkTrack& t) = 0;            // them/ghi de theo tn; false neu tn ngoai 1..MAX_TN
    virtual bool Remove(uint16_t tn) = 0;                   // false neu khong ton tai
    virtual std::vector<LinkTrack> Snapshot() const = 0;    // sap theo tn tang dan
};

class TrackStore : public ITrackSource {
public:
    bool Upsert(const LinkTrack& t) override;
    bool Remove(uint16_t tn) override;
    std::vector<LinkTrack> Snapshot() const override;
    size_t Size() const;
    void   Clear();
private:
    mutable std::mutex            m_;
    std::map<uint16_t, LinkTrack> map_;
};

class TrackTable {
public:
    void   Upsert(int linkId, uint8_t sac, uint8_t sic, const LinkTrack& t);   // khoa (linkId, t.tn)
    bool   Remove(int linkId, uint16_t tn);
    size_t ClearLink(int linkId);                           // tra ve so dong da xoa
    std::vector<HubTrack> Snapshot() const;                 // sap theo (linkId, tn)
    std::vector<HubTrack> SnapshotLink(int linkId) const;
    size_t Size() const;
    size_t SizeLink(int linkId) const;

    // ---- Lich su + dong bo gio (SPEC muc 8.3). Ingest/Terminate/Sweep nhom (linkId, tn) rieng tung quy dao ----
    void           SetConfig(const HistoryConfig& c);        // ap dung cho quy dao tao SAU do (goi truoc khi nhan du lieu)
    HistoryConfig  Config() const;
    IngestResult   Ingest(const TrackRecord& r);             // NEW/UPD: r.linkId, r.t.tn (1..MAX_TN), r.sac/sic; Snapshot() cap nhat = vi tri hien tai
    IngestResult   Terminate(const TrackRecord& r);          // TSE
    size_t         Sweep(int linkId, int64_t nowMonoUs);     // xoa quy dao "ma"/tombstone het han cua link; tra ve so quy dao ma da xoa
    std::vector<TrackRecord> History(int linkId, uint16_t tn) const;   // cu -> moi; rong neu khong co
    LinkTrackStats Stats(int linkId) const;                  // cong don toan doi link (khong mat khi quy dao bi xoa/ClearLink)
    void           ResetStats();                             // xoa bo dem cong don acc_ (C2Hub::LoadIni danh lai linkId tu 1); KHONG dung thay ClearLink
    // Upsert(cu) chi dat vi tri hien tai (khong lich su, truong thoi gian = 0). Remove/ClearLink xoa ca lich su + tombstone.
private:
    mutable std::mutex           m_;
    std::map<uint32_t, HubTrack> map_;
    HistoryConfig                hcfg_;
    std::map<uint32_t, TrackHistory> hist_;
    std::map<int, LinkTrackStats>    acc_;
};

} // namespace lnk
