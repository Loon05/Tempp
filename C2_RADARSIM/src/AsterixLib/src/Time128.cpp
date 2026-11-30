#include "ast/Time128.h"
#include <cstdio>

namespace ast {

uint32_t HmsToTime128(int h, int m, int s, int ms) {
    if (h < 0) h = 0; if (h > 23) h = 23;
    if (m < 0) m = 0; if (m > 59) m = 59;
    if (s < 0) s = 0; if (s > 59) s = 59;
    if (ms < 0) ms = 0; if (ms > 999) ms = 999;

    uint32_t totalSeconds = static_cast<uint32_t>(h * 3600 + m * 60 + s);
    uint32_t fractional = static_cast<uint32_t>((ms << 4) / 125); // ms * 128 / 1000
    return (totalSeconds << 7) + fractional;
}

uint32_t ComputeTime128(const IClock& clock) {
    int h = 0, m = 0, s = 0, ms = 0;
    clock.Now(h, m, s, ms);
    return HmsToTime128(h, m, s, ms);
}

void Time128ToHms(uint32_t t128, int& h, int& m, int& s, int& ms) {
    uint32_t totalSeconds = (t128 >> 7) % 86400;
    uint32_t fractional = t128 & 0x7F; // 0..127

    h = static_cast<int>(totalSeconds / 3600);
    totalSeconds %= 3600;
    m = static_cast<int>(totalSeconds / 60);
    s = static_cast<int>(totalSeconds % 60);
    ms = static_cast<int>((fractional * 125) >> 4); // fractional * 1000 / 128
}

std::string FormatTime128(uint32_t t128) {
    int h = 0, m = 0, s = 0, ms = 0;
    Time128ToHms(t128, h, m, s, ms);
    char buf[32];
    std::sprintf(buf, "%02d:%02d:%02d.%03d", h, m, s, ms);
    return std::string(buf);
}

} // namespace ast
