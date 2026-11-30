#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include "ast/Cat061.h"

namespace ast {

struct Msg063Status {
    uint8_t  type;       // 0x01 = SDPS Status
    uint8_t  sac;
    uint8_t  sic;
    uint8_t  sid;        // SID_TRACK = 2
    uint32_t time128;
    bool     nogo;       // true if system failed
    bool     ovl;        // true if system overloaded

    Msg063Status()
        : type(0x01), sac(3), sic(1), sid(2), time128(0), nogo(false), ovl(false) {}
};

// Encode CAT 063 SDPS Status message
size_t Encode063Status(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t time128, bool nogo, bool ovl, uint8_t* outBuf, size_t capacity);

// Decode CAT 063 Status message
DecodeStatus Decode063(const uint8_t* inBuf, size_t length, Msg063Status& outMsg);

// Human-readable summary
std::string Summarize063(const Msg063Status& msg);

} // namespace ast
