#pragma once
// Merge.h - danh sach hop nhat theo correctedTime giua cac radar, ngoai suy ve cung thoi diem T (SPEC muc 8.5). Ham thuan.
#include "link/TrackStore.h"

namespace lnk {

struct MergedTrack {
    HubTrack h;               // ban ghi goc (vi tri tai correctedTimeMs)
    double   latDeg, lonDeg;  // vi tri ngoai suy ve T (= h.t neu khong ngoai suy)
    double   dtMs;            // T - h.correctedTimeMs
    bool     extrapolated;    // true neu da dich chuyen
    MergedTrack() : latDeg(0), lonDeg(0), dtMs(0), extrapolated(false) {}
};

// Sap tang dan theo h.correctedTimeMs (hoa: linkId, tn). Ngoai suy chi khi hasVel && |dt| <= maxExtrapMs:
//   phang cuc bo, 111194.9 m/do vi do, 111194.9*cos(lat) m/do kinh do; dN = v*cos(hdg)*dt, dE = v*sin(hdg)*dt (hdg do, 0=Bac, chieu kim dong ho).
//   dt am (T som hon ban ghi) -> lui ve. Qua maxExtrapMs hoac khong co van toc -> giu nguyen vi tri.
std::vector<MergedTrack> MergeAtTime(const std::vector<HubTrack>& tracks, double tMs, double maxExtrapMs = 60000.0);

} // namespace lnk
