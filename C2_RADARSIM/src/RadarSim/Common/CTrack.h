#pragma once
// CTrack.h - C2_Track (1 quy dao Radar) va CC_Track (danh sach, thread-safe).
// Khong con phan gui phien: viec gui do LinkLib::PurServer + TrackStore dam nhiem.
// time128 = gio local luc TINH vi tri (1/128 s, mod ngay) - dat boi MainDlg.
#include <algorithm>
#include <functional>
#include <map>
#include <mutex>
#include <vector>
#include "CDefine.h"
#include "RadarTrack.h"

struct C2_Track {
    RadarTrack d;                        // tn, lat, lon, hdg, spd, altM, type, iden, tq
    uint32_t   time128 = 0;              // I062/070: gio local luc tinh vi tri (mod ngay)
    bool       deleted = false;          // "bia mo": da Remove khoi store, cho GC sau 40 s
    C2_Time    deletedAt{};

    uint16_t Key() const { return d.tn; }
};

class CC_Track {
public:
    // ----- thao tac tu bang (UI) -----
    bool Add(const C2_Track& t) {
        std::lock_guard<std::mutex> g(m_);
        if ((int)map_.size() >= C2_MAX_TRACK || map_.count(t.Key())) return false;
        map_[t.Key()] = t; return true;
    }
    bool Edit(uint16_t key, const std::function<void(C2_Track&)>& fn) {
        std::lock_guard<std::mutex> g(m_);
        auto it = map_.find(key); if (it == map_.end() || it->second.deleted) return false;
        fn(it->second); return true;
    }
    // Danh dau xoa (GC sau C2_DEL_HOLD_SEC). Nguoi goi phai Remove khoi TrackStore ngay.
    bool Remove(uint16_t key) {
        std::lock_guard<std::mutex> g(m_);
        auto it = map_.find(key); if (it == map_.end() || it->second.deleted) return false;
        it->second.deleted = true; it->second.deletedAt = C2_Clock::now(); return true;
    }
    // MotionEngine: goi moi C2_MOTION_SEC. t128 = gio local LUC TINH vi tri (dat cho moi track di chuyen).
    void Advance(double dt, uint32_t t128) {
        std::lock_guard<std::mutex> g(m_);
        for (auto& kv : map_)
            if (!kv.second.deleted) { radartrack::advance(kv.second.d, dt); kv.second.time128 = t128; }
    }
    void GcDeleted(C2_Time now) {
        std::lock_guard<std::mutex> g(m_);
        for (auto it = map_.begin(); it != map_.end();)
            if (it->second.deleted && now - it->second.deletedAt >= std::chrono::seconds(C2_DEL_HOLD_SEC)) it = map_.erase(it);
            else ++it;
    }
    // TN trong dau tien 1..4095 (CAT-062 I062/040 chi 12 bit).
    uint16_t NextTn() const {
        std::lock_guard<std::mutex> g(m_);
        for (uint16_t k = 1; k <= 4095; ++k)
            if (map_.find(k) == map_.end()) return k;
        return 0;
    }

    // ----- UI doc ban sao (timer 500 ms), khong giu khoa khi ve -----
    std::vector<C2_Track> Snapshot(bool withDeleted = false) const {
        std::lock_guard<std::mutex> g(m_);
        std::vector<C2_Track> v; v.reserve(map_.size());
        for (auto& kv : map_) if (withDeleted || !kv.second.deleted) v.push_back(kv.second);
        return v;
    }
    size_t Size() const { std::lock_guard<std::mutex> g(m_); return map_.size(); }

private:
    mutable std::mutex m_;
    std::map<uint16_t, C2_Track> map_;
};
