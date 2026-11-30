#pragma once
// Wire.h - dung/giai ma khung CAT-061/062/063 bang AsterixLib (NOI BO cua LinkLib, khong lo ast/* ra header cong khai).
#include <cstdint>
#include <vector>
#include "link/ClockSync.h"
#include "link/LinkTypes.h"

namespace lnk {
namespace wire {

typedef std::vector<uint8_t> Bytes;

// Gio trong ngay (1/128 s, 0..TICKS_PER_DAY-1) tu 1 lan doc dong ho.
uint32_t Tod(const Stamp& s);

// ---- CAT-061 ----
Bytes ReqConnect(uint8_t uid, uint32_t t128);
Bytes ReqDisconn(uint8_t uid, uint32_t t128);
Bytes DefService(uint8_t uid, uint8_t sid, uint32_t t128);
Bytes TerService(uint8_t uid, uint8_t sid, uint32_t t128);
Bytes AckConnect(uint8_t sac, uint8_t sic, uint32_t t128);
Bytes RejConnect(uint8_t sac, uint8_t sic, uint8_t code, uint32_t t128);
Bytes AckService(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t t128);
Bytes AckTerserv(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t t128);
Bytes AckDisconn(uint8_t sac, uint8_t sic, uint32_t t128);
Bytes RejService(uint8_t sac, uint8_t sic, uint8_t sid, uint8_t code, uint32_t t128);
// ---- CAT-063 ----
Bytes Status063(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t t128);
// ---- CAT-062 ----
// <= 20 quy dao / khoi; isNew[i] -> TSB. t.hasTime=false -> dong dau nowT128.
Bytes Block062(const std::vector<LinkTrack>& tracks, const std::vector<bool>& isNew, uint8_t sac, uint8_t sic, uint32_t nowT128);
Bytes Terminate062(uint16_t tn, uint8_t sac, uint8_t sic, uint32_t t128);

// ---- Giai ma ----
enum Cat { CAT_NONE = 0, CAT_61 = 61, CAT_62 = 62, CAT_63 = 63 };
// Khung hop le ve hinh thuc: >= 4 byte, LEN == so byte thuc te, CAT thuoc 61/62/63. Tra CAT_NONE neu khong.
Cat FrameCat(const uint8_t* d, size_t n);

struct Msg61 {
    uint8_t type, uid, sac, sic, sid, svcNature, svcCode, connCode;
    uint32_t t128;
    Msg61() : type(0), uid(0), sac(0), sic(0), sid(0), svcNature(0), svcCode(0), connCode(0), t128(0) {}
};
bool Decode61(const uint8_t* d, size_t n, Msg61& out);        // false neu khung/FSPEC/cut loi hoac type khong thuoc tap CAT-061 da biet

struct Rec62 {
    uint8_t sac, sic; bool tse, tsb; LinkTrack t;
    Rec62() : sac(0), sic(0), tse(false), tsb(false) {}
};
// Giai ma CA khoi: loi o bat ky ban ghi nao -> false (khong ap dung 1 phan).
bool Decode62(const uint8_t* d, size_t n, std::vector<Rec62>& out);
bool Decode63(const uint8_t* d, size_t n, uint8_t& sac, uint8_t& sic);

} // namespace wire
} // namespace lnk
