// Wire.cpp - xem Wire.h
#include "Wire.h"
#include <algorithm>
#include <cmath>
#include "ast/AsterixConsts.h"
#include "ast/Cat061.h"
#include "ast/Cat062.h"
#include "ast/Cat063.h"

namespace lnk {
namespace wire {

uint32_t Tod(const Stamp& s) {
    int64_t t = s.wallTicks % TICKS_PER_DAY;
    if (t < 0) t += TICKS_PER_DAY;
    return static_cast<uint32_t>(t);
}

namespace {
Bytes Enc061(const ast::Msg061& m) {
    uint8_t buf[64];
    size_t n = ast::Encode061(m, buf, sizeof(buf));
    return Bytes(buf, buf + n);
}
// ast::EncodeLat/EncodeLon CAT xuong (ve 0) thay vi lam tron => sai so toi 1 LSB; SPEC SRV-15 yeu cau <= LSB/2. AsterixLib khong duoc doi,
// nen dua gia tri vao GIUA o luong tu hoa cua ma gan nhat (c + 0.5 LSB, voi so am c - 0.5 LSB): bo cat se ra dung ma lam tron.
double NearestCodeCentre(double deg) {
    const double c = std::floor(deg / ast::LATLON_LSB_DEG + 0.5);
    return (c >= 0 ? c + 0.5 : c - 0.5) * ast::LATLON_LSB_DEG;
}

ast::Msg061 Req(uint8_t type, uint8_t uid, uint32_t t) { ast::Msg061 m; m.type = type; m.uid = uid; m.time128 = t; return m; }
ast::Msg061 Srv(uint8_t type, uint8_t sac, uint8_t sic, uint32_t t) { ast::Msg061 m; m.type = type; m.sac = sac; m.sic = sic; m.time128 = t; return m; }
}

Bytes ReqConnect(uint8_t uid, uint32_t t) { return Enc061(Req(ast::MSG_REQ_CONNECT, uid, t)); }
Bytes ReqDisconn(uint8_t uid, uint32_t t) { return Enc061(Req(ast::MSG_REQ_DISCONN, uid, t)); }
Bytes DefService(uint8_t uid, uint8_t sid, uint32_t t) { ast::Msg061 m = Req(ast::MSG_DEF_SERVICE, uid, t); m.sid = sid; return Enc061(m); }
Bytes TerService(uint8_t uid, uint8_t sid, uint32_t t) { ast::Msg061 m = Req(ast::MSG_TER_SERVICE, uid, t); m.sid = sid; return Enc061(m); }
Bytes AckConnect(uint8_t sac, uint8_t sic, uint32_t t) { return Enc061(Srv(ast::MSG_ACK_CONNECT, sac, sic, t)); }
Bytes RejConnect(uint8_t sac, uint8_t sic, uint8_t code, uint32_t t) {
    ast::Msg061 m = Srv(ast::MSG_REJ_CONNECT, sac, sic, t); m.connNature = 2; m.connCode = code; return Enc061(m);
}
Bytes AckService(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t t) { ast::Msg061 m = Srv(ast::MSG_ACK_SERVICE, sac, sic, t); m.sid = sid; return Enc061(m); }
Bytes AckTerserv(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t t) { ast::Msg061 m = Srv(ast::MSG_ACK_TERSERV, sac, sic, t); m.sid = sid; return Enc061(m); }
Bytes AckDisconn(uint8_t sac, uint8_t sic, uint32_t t) { return Enc061(Srv(ast::MSG_ACK_DISCONN, sac, sic, t)); }
Bytes RejService(uint8_t sac, uint8_t sic, uint8_t sid, uint8_t code, uint32_t t) {
    ast::Msg061 m = Srv(ast::MSG_REJ_SERVICE, sac, sic, t); m.sid = sid; m.svcNature = 0; m.svcCode = code; return Enc061(m);
}

Bytes Status063(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t t) {
    uint8_t buf[32];
    size_t n = ast::Encode063Status(sac, sic, sid, t, false, false, buf, sizeof(buf));
    return Bytes(buf, buf + n);
}

Bytes Block062(const std::vector<LinkTrack>& tracks, const std::vector<bool>& isNew, uint8_t sac, uint8_t sic, uint32_t nowT) {
    std::vector<ast::TrackRec> recs;
    for (size_t i = 0; i < tracks.size() && i < ast::MAX_RECORDS_PER_062_BLOCK; ++i) {
        const LinkTrack& t = tracks[i];
        ast::TrackRec r;
        r.sac = sac; r.sic = sic;
        r.time128 = t.hasTime ? t.time128 : nowT;
        r.trackNo = t.tn;
        r.latDeg = NearestCodeCentre(t.latDeg); r.lonDeg = NearestCodeCentre(t.lonDeg);
        r.hasAlt = t.hasAlt; r.altM = t.altM;
        r.hasVel = t.hasVel; r.speedMs = t.speedMs; r.headingDeg = t.headingDeg;
        r.hasStatus = true; r.tsb = (i < isNew.size()) && isNew[i];
        r.tgtType = static_cast<uint8_t>(t.type & 0x0F);
        r.hasTq = t.hasTq; r.tq = t.tq;
        recs.push_back(r);
    }
    if (recs.empty()) return Bytes();
    std::vector<uint8_t> buf(3 + recs.size() * 40 + 16);
    size_t n = ast::Encode062(&recs[0], recs.size(), &buf[0], buf.size());
    buf.resize(n);
    return buf;
}

Bytes Terminate062(uint16_t tn, uint8_t sac, uint8_t sic, uint32_t t) {
    ast::TrackRec r; r.sac = sac; r.sic = sic; r.time128 = t; r.trackNo = tn;
    uint8_t buf[32];
    size_t n = ast::Encode062Termination(r, buf, sizeof(buf));
    return Bytes(buf, buf + n);
}

Cat FrameCat(const uint8_t* d, size_t n) {
    if (!d || n < 4) return CAT_NONE;
    size_t len = (static_cast<size_t>(d[1]) << 8) | d[2];
    if (len != n) return CAT_NONE;
    switch (d[0]) { case 61: return CAT_61; case 62: return CAT_62; case 63: return CAT_63; default: return CAT_NONE; }
}

bool Decode61(const uint8_t* d, size_t n, Msg61& out) {
    if (FrameCat(d, n) != CAT_61) return false;
    ast::Msg061 m;
    if (ast::Decode061(d, n, m) != ast::DS_OK) return false;
    switch (m.type) {
    case ast::MSG_REQ_CONNECT: case ast::MSG_REQ_DISCONN: case ast::MSG_ACK_CONNECT: case ast::MSG_REJ_CONNECT:
    case ast::MSG_ACK_DISCONN: case ast::MSG_DEF_SERVICE: case ast::MSG_TER_SERVICE: case ast::MSG_ACK_SERVICE:
    case ast::MSG_REJ_SERVICE: case ast::MSG_ACK_TERSERV: case ast::MSG_REJ_TERSERV: break;
    default: return false;
    }
    out.type = m.type; out.uid = m.uid; out.sac = m.sac; out.sic = m.sic; out.sid = m.sid;
    out.svcNature = m.svcNature; out.svcCode = m.svcCode; out.connCode = m.connCode; out.t128 = m.time128;
    return true;
}

namespace {
// Di tung ban ghi CAT-062 theo dung quy tac do dai cua ast::Decode062 va doi hoi moi ban ghi CO I062/070 (gio) va I062/040 (TN).
// Ly do: AsterixLib giai ma ban ghi RONG (FSPEC = 00) thanh TN=1 mac dinh, gio 0 -> sinh quy dao ma va mau gio sai cho ClockSync.
bool RecordsCarryTimeAndTn(const uint8_t* d, size_t n) {
    static const int kLen[27] = {0, 2, 1, 3, 2, 6, 4, 2, 2, 2, 2, 4, 4, 2, 2, 1, -1, 3, -2, -2, -2, -2, -2, -2, -2, -2, 1};
    size_t pos = 3;
    while (pos < n) {
        bool frn[29] = {false};
        int oct = 0;
        for (;; ++oct) {
            if (pos >= n || oct >= 4) return false;
            const uint8_t b = d[pos++];
            for (int bit = 0; bit < 7; ++bit) if (b & (0x80 >> bit)) frn[oct * 7 + bit + 1] = true;
            if (!(b & 1)) break;
        }
        if (!frn[3] || !frn[4]) return false;
        for (int k = 1; k <= 26; ++k) {
            if (!frn[k]) continue;
            int len = kLen[k];
            if (len == -2) return false;
            if (len == -1) {                                        // I062/080: toi da 4 octet, moi octet con FX bao tiep
                len = 0;
                for (int j = 0; j < 4; ++j) { if (pos + len >= n) return false; const uint8_t b = d[pos + len]; ++len; if (!(b & 1)) break; }
            }
            if (pos + static_cast<size_t>(len) > n) return false;
            pos += static_cast<size_t>(len);
        }
    }
    return true;
}
} // namespace

bool Decode62(const uint8_t* d, size_t n, std::vector<Rec62>& out) {
    out.clear();
    if (FrameCat(d, n) != CAT_62) return false;
    if (!RecordsCarryTimeAndTn(d, n)) return false;
    std::vector<ast::TrackRec> recs;
    if (ast::Decode062(d, n, recs) != ast::DS_OK) return false;
    for (size_t i = 0; i < recs.size(); ++i) {
        const ast::TrackRec& r = recs[i];
        Rec62 o; o.sac = r.sac; o.sic = r.sic; o.tse = r.tse; o.tsb = r.tsb;
        o.t.tn = r.trackNo; o.t.latDeg = r.latDeg; o.t.lonDeg = r.lonDeg;
        o.t.hasAlt = r.hasAlt; o.t.altM = r.altM;
        o.t.hasVel = r.hasVel; o.t.speedMs = r.speedMs; o.t.headingDeg = r.headingDeg;
        o.t.hasTime = true; o.t.time128 = r.time128;
        o.t.type = r.tgtType; o.t.hasTq = r.hasTq; o.t.tq = r.tq;
        out.push_back(o);
    }
    return true;
}

bool Decode63(const uint8_t* d, size_t n, uint8_t& sac, uint8_t& sic) {
    if (FrameCat(d, n) != CAT_63) return false;
    ast::Msg063Status m;
    if (ast::Decode063(d, n, m) != ast::DS_OK) return false;
    sac = m.sac; sic = m.sic;
    return true;
}

} // namespace wire
} // namespace lnk
