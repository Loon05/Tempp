#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include "ast/AsterixConsts.h"

namespace ast {

enum DecodeStatus {
    DS_OK = 0,
    DS_TOO_SHORT,
    DS_BAD_CAT,
    DS_BAD_LEN,
    DS_BAD_FSPEC,
    DS_TRUNCATED,
    DS_UNKNOWN_TYPE
};

struct Msg061 {
    uint8_t  type;       // 0x11..0x2E
    uint8_t  uid;        // C2 -> PUR
    uint8_t  sac;        // PUR -> C2
    uint8_t  sic;        // PUR -> C2
    uint32_t time128;    // 24-bit (1/128 s)
    uint8_t  sid;        // SID_TRACK = 2, etc.
    uint8_t  avn;        // Application Version Number (1)
    uint8_t  connNature; // REJ_CONNECT report nature (2)
    uint8_t  connCode;   // REJ_CONNECT report code
    uint8_t  svcNature;  // REJ_SERVICE report nature (0)
    uint8_t  svcCode;    // REJ_SERVICE report code

    Msg061()
        : type(0), uid(0), sac(0), sic(0), time128(0), sid(0), avn(1),
          connNature(2), connCode(0), svcNature(0), svcCode(0) {}
};

// Encode CAT 061 message into buffer. Returns number of bytes written (or 0 on error).
size_t Encode061(const Msg061& msg, uint8_t* outBuf, size_t capacity);

// Compatible with AI_AGENT_BUILD_SPEC.md MakeMsgCat061(idMsg 0..9, code, locUid)
size_t Encode061ByIndex(int idMsg, uint8_t code, uint8_t locUid, uint32_t time128, uint8_t* outBuf, size_t capacity, uint8_t sac = 3);

// Decode CAT 061 message from buffer.
DecodeStatus Decode061(const uint8_t* inBuf, size_t length, Msg061& outMsg);

// Human-readable summary for UI display
std::string Summarize061(const Msg061& msg);

// Map message type to human name
const char* GetMsg061Name(uint8_t type);

} // namespace ast
