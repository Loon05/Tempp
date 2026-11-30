#include "ast/Geo.h"
#include <cmath>
#include <algorithm>

namespace ast {

const double PI = 3.14159265358979323846;
const double DEG2RAD = PI / 180.0;
const double RAD2DEG = 180.0 / PI;

int32_t EncodeLat(double latDeg) {
    if (latDeg > 90.0) latDeg = 90.0;
    if (latDeg < -90.0) latDeg = -90.0;
    // LSB = 180 / 2^23 deg -> code = latDeg * (2^23 / 180)
    int32_t code = static_cast<int32_t>(latDeg * (8388608.0 / 180.0));
    return code & 0x00FFFFFF;
}

int32_t EncodeLon(double lonDeg) {
    if (lonDeg > 180.0) lonDeg = 180.0;
    if (lonDeg < -180.0) lonDeg = -180.0;
    int32_t code = static_cast<int32_t>(lonDeg * (8388608.0 / 180.0));
    return code & 0x00FFFFFF;
}

double DecodeLat(int32_t code24) {
    if (code24 & 0x00800000) {
        code24 |= 0xFF000000; // Sign extend
    }
    return static_cast<double>(code24) * LATLON_LSB_DEG;
}

double DecodeLon(int32_t code24) {
    if (code24 & 0x00800000) {
        code24 |= 0xFF000000;
    }
    return static_cast<double>(code24) * LATLON_LSB_DEG;
}

int16_t EncodeAltitude(double altM) {
    double scaled = std::round(altM / ALT_LSB_M);
    if (scaled > 32767.0) scaled = 32767.0;
    if (scaled < -32768.0) scaled = -32768.0;
    return static_cast<int16_t>(scaled);
}

double DecodeAltitude(int16_t code) {
    return static_cast<double>(code) * ALT_LSB_M;
}

uint16_t EncodeSpeed(double speedMs) {
    if (speedMs < 0.0) speedMs = 0.0;
    double scaled = std::round(speedMs / SPEED_LSB_MS);
    if (scaled > 65535.0) scaled = 65535.0;
    return static_cast<uint16_t>(scaled);
}

double DecodeSpeed(uint16_t code) {
    return static_cast<double>(code) * SPEED_LSB_MS;
}

uint16_t EncodeHeading(double headingDeg) {
    // Normalize to [0, 360)
    while (headingDeg < 0.0) headingDeg += 360.0;
    while (headingDeg >= 360.0) headingDeg -= 360.0;
    double scaled = std::round(headingDeg * (65536.0 / 360.0));
    uint32_t val = static_cast<uint32_t>(scaled);
    return static_cast<uint16_t>(val & 0xFFFF);
}

double DecodeHeading(uint16_t code) {
    return static_cast<double>(code) * HEADING_LSB_DEG;
}

void CartesianToWgs84(double lat0Deg, double lon0Deg, double xM, double yM, double& outLatDeg, double& outLonDeg) {
    double lat0Rad = lat0Deg * DEG2RAD;
    double dLat = (yM / WGS84_R) * RAD2DEG;
    double cosLat = std::cos(lat0Rad);
    if (std::abs(cosLat) < 1e-6) cosLat = 1e-6;
    double dLon = (xM / (WGS84_R * cosLat)) * RAD2DEG;

    outLatDeg = lat0Deg + dLat;
    outLonDeg = lon0Deg + dLon;
}

void Wgs84ToCartesian(double lat0Deg, double lon0Deg, double latDeg, double lonDeg, double& outXM, double& outYM) {
    double lat0Rad = lat0Deg * DEG2RAD;
    double dLat = (latDeg - lat0Deg) * DEG2RAD;
    double dLon = (lonDeg - lon0Deg) * DEG2RAD;

    outYM = dLat * WGS84_R;
    outXM = dLon * (WGS84_R * std::cos(lat0Rad));
}

void VelocityCartesianToPolar(double vxMs, double vyMs, double& outSpeedMs, double& outHeadingDeg) {
    outSpeedMs = std::sqrt(vxMs * vxMs + vyMs * vyMs);
    // Heading: clockwise from North (vy > 0 is North, vx > 0 is East)
    double headingRad = std::atan2(vxMs, vyMs);
    double deg = headingRad * RAD2DEG;
    if (deg < 0.0) deg += 360.0;
    outHeadingDeg = deg;
}

void VelocityPolarToCartesian(double speedMs, double headingDeg, double& outVxMs, double& outVyMs) {
    double rad = headingDeg * DEG2RAD;
    outVxMs = speedMs * std::sin(rad);
    outVyMs = speedMs * std::cos(rad);
}

uint8_t ComputeTrackQuality(double sn, double sn1, double sn2, double k) {
    double val = (1.8 * sn + sn1 + 0.5 * sn2) * k;
    double rounded = std::round(val);
    if (rounded < 0.0) rounded = 0.0;
    if (rounded > 10.0) rounded = 10.0;
    return static_cast<uint8_t>(rounded);
}

} // namespace ast
