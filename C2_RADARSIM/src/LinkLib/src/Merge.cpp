// Merge.cpp - hop nhat theo gio hieu chinh va ngoai suy ve cung thoi diem T (SPEC muc 8.5). Ham thuan.
#include "link/Merge.h"
#include <algorithm>
#include <cmath>

namespace lnk {

namespace {
const double kMetersPerDeg = 111194.9;
const double kPi = 3.14159265358979323846;

bool Before(const MergedTrack& a, const MergedTrack& b) {
    if (a.h.correctedTimeMs != b.h.correctedTimeMs) return a.h.correctedTimeMs < b.h.correctedTimeMs;
    if (a.h.linkId != b.h.linkId) return a.h.linkId < b.h.linkId;
    return a.h.t.tn < b.h.t.tn;
}
}

std::vector<MergedTrack> MergeAtTime(const std::vector<HubTrack>& tracks, double tMs, double maxExtrapMs) {
    std::vector<MergedTrack> out;
    out.reserve(tracks.size());
    for (size_t i = 0; i < tracks.size(); ++i) {
        MergedTrack m;
        m.h = tracks[i];
        m.latDeg = m.h.t.latDeg; m.lonDeg = m.h.t.lonDeg;
        m.dtMs = tMs - m.h.correctedTimeMs;
        if (m.h.t.hasVel && std::fabs(m.dtMs) <= maxExtrapMs) {
            const double dt = m.dtMs / 1000.0;
            const double hdg = m.h.t.headingDeg * kPi / 180.0;
            const double dN = m.h.t.speedMs * std::cos(hdg) * dt;        // m, huong Bac
            const double dE = m.h.t.speedMs * std::sin(hdg) * dt;        // m, huong Dong
            const double cosLat = std::cos(m.h.t.latDeg * kPi / 180.0);
            m.latDeg = m.h.t.latDeg + dN / kMetersPerDeg;
            if (std::fabs(cosLat) > 1e-9) m.lonDeg = m.h.t.lonDeg + dE / (kMetersPerDeg * cosLat);
            m.lonDeg = std::fmod(m.lonDeg + 180.0, 360.0);               // chuan hoa kinh do vao [-180, 180)
            if (m.lonDeg < 0) m.lonDeg += 360.0;
            m.lonDeg -= 180.0;
            m.extrapolated = true;
        }
        out.push_back(m);
    }
    std::stable_sort(out.begin(), out.end(), Before);
    return out;
}

} // namespace lnk
