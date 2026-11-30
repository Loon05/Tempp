#pragma once
// RadarTrack.h - du lieu 1 quy dao phia Radar (khong phu thuoc ASTERIX/MFC).
// Dung lam than cua C2_Track; LinkLib (PurServer) tu luong tu / ma hoa CAT-062.
#include <cmath>
#include <cstdint>
#include <string>

struct RadarTrack {
    uint16_t    tn = 0;
    double      lat = 0, lon = 0;   // do
    double      hdg = 0, spd = 0;   // do (0 = Bac), m/s
    double      altM = 0;           // met
    uint8_t     type = 0;           // 0..15
    std::string iden;               // <= 8 ky tu, chi hien cuc bo
    uint8_t     tq = 0;             // 0..15
};

namespace radartrack {
constexpr double kPi = 3.14159265358979323846;

// Dich chuyen theo nhip dt giay (cung cong thuc ban cu).
inline void advance(RadarTrack& t, double dt)
{
    double r = t.hdg * kPi / 180.0;
    if (t.lat > 89.9) t.lat = 89.9;
    if (t.lat < -89.9) t.lat = -89.9;
    t.lat += t.spd * std::cos(r) * dt / 111320.0;
    double cosLat = std::cos(t.lat * kPi / 180.0);
    if (std::fabs(cosLat) < 1e-6) cosLat = 1e-6;          // bien cuc: tranh chia 0 / inf
    t.lon += t.spd * std::sin(r) * dt / (111320.0 * cosLat);
}
} // namespace radartrack
