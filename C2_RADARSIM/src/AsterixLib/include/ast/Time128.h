#pragma once
#include <cstdint>
#include <string>

namespace ast {

enum TimeBase {
    TIME_BASE_LOCAL = 0,
    TIME_BASE_UTC   = 1
};

struct IClock {
    virtual ~IClock() {}
    virtual void Now(int& h, int& m, int& s, int& ms) const = 0;
};

// Calculate ASTERIX 1/128-second timestamp from clock
uint32_t ComputeTime128(const IClock& clock);

// Helper to convert HMS+ms directly to Time128
uint32_t HmsToTime128(int h, int m, int s, int ms);

// Helper to convert Time128 back to HMS+ms
void Time128ToHms(uint32_t t128, int& h, int& m, int& s, int& ms);

// Format Time128 into "HH:MM:SS.mmm"
std::string FormatTime128(uint32_t t128);

} // namespace ast
