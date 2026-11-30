#include "ast/ToolsetGuard.h"
#pragma warning(disable: 4127) // conditional expression is constant
#include "ast/AsterixConsts.h"
#include "ast/ByteIO.h"
#include "ast/Time128.h"
#include "ast/Fspec.h"
#include "ast/Util.h"
#include "ast/Geo.h"
#include "ast/Cat061.h"
#include "ast/Cat062.h"
#include "ast/Cat063.h"
#include "ast/SessionFsm.h"
#include "ast/TrackSim.h"

#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <cstring>
#include <cassert>
#include <cmath>

static int g_testCount = 0;
static int g_failCount = 0;

#define TEST_CASE(name) \
    void name(); \
    struct Register_##name { \
        Register_##name() { \
            std::cout << "[RUN] " << #name << "..." << std::endl; \
            g_testCount++; \
            int prevFails = g_failCount; \
            name(); \
            if (g_failCount == prevFails) { \
                std::cout << "      [PASS] " << #name << std::endl; \
            } else { \
                std::cout << "      [FAIL] " << #name << std::endl; \
            } \
        } \
    } auto_reg_##name; \
    void name()

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            std::cerr << "  CHECK FAILED: " << #cond << " at " << __FILE__ << ":" << __LINE__ << std::endl; \
            g_failCount++; \
        } \
    } while (0, 0)

#define CHECK_BYTES(actual, actLen, expectedHex) \
    do { \
        std::string actHex = ast::FormatHex((actual), (actLen), 1000); \
        std::string expHex = (expectedHex); \
        if (actHex != expHex) { \
            std::cerr << "  BYTE MISMATCH at " << __FILE__ << ":" << __LINE__ << std::endl; \
            std::cerr << "    Actual:   [" << actHex << "]" << std::endl; \
            std::cerr << "    Expected: [" << expHex << "]" << std::endl; \
            g_failCount++; \
        } \
    } while (0, 0)

// -------------------------------------------------------------
// P0 & Toolset Test
// -------------------------------------------------------------
TEST_CASE(Test_00_Environment) {
    std::cout << "  Compiler _MSC_VER: " << _MSC_VER << std::endl;
    CHECK(_MSC_VER >= 1900);
}

// -------------------------------------------------------------
// P1: Utilities & Foundation
// -------------------------------------------------------------
TEST_CASE(Test_01_ByteIO) {
    uint8_t buffer[64];
    ast::ByteWriter writer(buffer, sizeof(buffer));

    CHECK(writer.WriteU8(0x3D));
    CHECK(writer.WriteU16BE(0x1234));
    CHECK(writer.WriteU24BE(0x587864));
    CHECK(writer.WriteU32BE(0xA1B2C3D4));
    CHECK(writer.WriteI16BE(-500));
    CHECK(writer.WriteI24BE(-1000));
    CHECK(!writer.HasOverflow());

    ast::ByteReader reader(buffer, writer.Offset());
    uint8_t u8 = 0; uint16_t u16 = 0; uint32_t u24 = 0; uint32_t u32 = 0;
    int16_t i16 = 0; int32_t i24 = 0;

    CHECK(reader.ReadU8(u8) && u8 == 0x3D);
    CHECK(reader.ReadU16BE(u16) && u16 == 0x1234);
    CHECK(reader.ReadU24BE(u24) && u24 == 0x587864);
    CHECK(reader.ReadU32BE(u32) && u32 == 0xA1B2C3D4);
    CHECK(reader.ReadI16BE(i16) && i16 == -500);
    CHECK(reader.ReadI24BE(i24) && i24 == -1000);
    CHECK(reader.Remaining() == 0);
}

TEST_CASE(Test_02_Time128) {
    // 00:00:00.000 -> 0
    uint32_t t0 = ast::HmsToTime128(0, 0, 0, 0);
    CHECK(t0 == 0);

    // 23:59:59.999 -> 11059199
    uint32_t tMax = ast::HmsToTime128(23, 59, 59, 999);
    CHECK(tMax == 11059199);
    CHECK(tMax < (1 << 24)); // Fits in 24 bits

    // 12:34:56.789 from Golden Vector
    // totalSeconds = 12*3600 + 34*60 + 56 = 45296
    // (45296 << 7) + ((789 << 4) / 125) = 5797888 + 100 = 5797988 = 0x587864
    uint32_t tGolden = ast::HmsToTime128(12, 34, 56, 789);
    CHECK(tGolden == 0x587864);

    int h = 0, m = 0, s = 0, ms = 0;
    ast::Time128ToHms(tGolden, h, m, s, ms);
    CHECK(h == 12 && m == 34 && s == 56);
    CHECK(std::abs(ms - 789) <= 8); // Within 1/128s resolution (~7.8ms)
}

TEST_CASE(Test_03_Fspec) {
    ast::FspecBuilder builder;
    builder.SetFrn(1);
    builder.SetFrn(3);
    builder.SetFrn(5);

    uint8_t buf[16];
    ast::ByteWriter writer(buf, sizeof(buf));
    CHECK(builder.Encode(writer));
    CHECK(writer.Offset() == 1);
    CHECK(buf[0] == 0xA8); // FRN 1(0x80) | FRN 3(0x20) | FRN 5(0x08)

    ast::ByteReader reader(buf, writer.Offset());
    ast::FspecReader fspecRead;
    CHECK(fspecRead.Decode(reader));
    CHECK(fspecRead.HasFrn(1));
    CHECK(!fspecRead.HasFrn(2));
    CHECK(fspecRead.HasFrn(3));
    CHECK(!fspecRead.HasFrn(4));
    CHECK(fspecRead.HasFrn(5));

    // Multi-octet FSPEC with FX bit (e.g. FRN 13 in octet 2)
    ast::FspecBuilder b2;
    b2.SetFrn(1);
    b2.SetFrn(13); // in octet 2
    ast::ByteWriter w2(buf, sizeof(buf));
    CHECK(b2.Encode(w2));
    CHECK(w2.Offset() == 2);
    CHECK((buf[0] & ast::FX) == ast::FX); // FX set on octet 1
    CHECK((buf[1] & ast::FX) == 0);       // FX cleared on octet 2
}

TEST_CASE(Test_04_Util_ParseIPv4) {
    uint8_t ip[4];
    CHECK(ast::ParseIPv4("192.168.1.10", ip));
    CHECK(ip[0] == 192 && ip[1] == 168 && ip[2] == 1 && ip[3] == 10);

    CHECK(ast::ParseIPv4("127.0.0.1", ip));
    CHECK(ip[0] == 127 && ip[1] == 0 && ip[2] == 0 && ip[3] == 1);

    // Invalid IPv4 strings (C-09)
    CHECK(!ast::ParseIPv4("256.1.1.1", ip));
    CHECK(!ast::ParseIPv4("1..2.3", ip));
    CHECK(!ast::ParseIPv4("1.2.3", ip));
    CHECK(!ast::ParseIPv4("1.2.3.4.5", ip));
    CHECK(!ast::ParseIPv4("a.b.c.d", ip));
    CHECK(!ast::ParseIPv4("", ip));
}

TEST_CASE(Test_05_Util_TransformConfig) {
    uint8_t original[32];
    for (int i = 0; i < 32; ++i) original[i] = static_cast<uint8_t>(i * 7);

    uint8_t buffer[32];
    std::memcpy(buffer, original, 32);

    ast::TransformConfig(buffer, 32);
    CHECK(std::memcmp(buffer, original, 32) != 0); // Must be transformed

    ast::TransformConfig(buffer, 32);
    CHECK(std::memcmp(buffer, original, 32) == 0); // Symmetric: applied twice restores original
}

TEST_CASE(Test_06_Util_SmallestFreeId) {
    std::vector<uint8_t> used;
    CHECK(ast::SmallestFreeId(used) == 1);

    used.push_back(1);
    used.push_back(2);
    used.push_back(4);
    CHECK(ast::SmallestFreeId(used) == 3);

    used.push_back(3);
    CHECK(ast::SmallestFreeId(used) == 5);
}

// -------------------------------------------------------------
// P2: CAT 061 & Appendix A.1 Golden Vectors
// -------------------------------------------------------------
TEST_CASE(Test_07_Golden_Cat061) {
    uint8_t buf[64];
    uint32_t t128 = 0x587864; // 12:34:56.789
    uint8_t uid = 2;
    uint8_t sac = 3;
    uint8_t sic = 1;

    // 1. REQ_CONNECT: 3D 00 09 A8 11 02 58 78 64
    ast::Msg061 mReqConn;
    mReqConn.type = ast::MSG_REQ_CONNECT;
    mReqConn.uid = uid;
    mReqConn.time128 = t128;
    size_t len1 = ast::Encode061(mReqConn, buf, sizeof(buf));
    CHECK(len1 == 9);
    CHECK_BYTES(buf, len1, "3D 00 09 A8 11 02 58 78 64");

    // 2. REQ_DISCONN: 3D 00 09 A8 12 02 58 78 64
    ast::Msg061 mReqDisc;
    mReqDisc.type = ast::MSG_REQ_DISCONN;
    mReqDisc.uid = uid;
    mReqDisc.time128 = t128;
    size_t len2 = ast::Encode061(mReqDisc, buf, sizeof(buf));
    CHECK(len2 == 9);
    CHECK_BYTES(buf, len2, "3D 00 09 A8 12 02 58 78 64");

    // 3. ACK_CONNECT: 3D 00 0B CA 13 03 01 58 78 64 01
    ast::Msg061 mAckConn;
    mAckConn.type = ast::MSG_ACK_CONNECT;
    mAckConn.sac = sac;
    mAckConn.sic = sic;
    mAckConn.time128 = t128;
    mAckConn.avn = 1;
    size_t len3 = ast::Encode061(mAckConn, buf, sizeof(buf));
    CHECK(len3 == 11);
    CHECK_BYTES(buf, len3, "3D 00 0B CA 13 03 01 58 78 64 01");

    // 4. REJ_CONNECT (CODE=1): 3D 00 0D C9 04 14 03 01 58 78 64 01 41
    ast::Msg061 mRejConn;
    mRejConn.type = ast::MSG_REJ_CONNECT;
    mRejConn.sac = sac;
    mRejConn.sic = sic;
    mRejConn.time128 = t128;
    mRejConn.connNature = 2;
    mRejConn.connCode = 1;
    size_t len4 = ast::Encode061(mRejConn, buf, sizeof(buf));
    CHECK(len4 == 13);
    CHECK_BYTES(buf, len4, "3D 00 0D C9 04 14 03 01 58 78 64 01 41");

    // 5. ACK_DISCONN: 3D 00 0A C8 15 03 01 58 78 64
    ast::Msg061 mAckDisc;
    mAckDisc.type = ast::MSG_ACK_DISCONN;
    mAckDisc.sac = sac;
    mAckDisc.sic = sic;
    mAckDisc.time128 = t128;
    size_t len5 = ast::Encode061(mAckDisc, buf, sizeof(buf));
    CHECK(len5 == 10);
    CHECK_BYTES(buf, len5, "3D 00 0A C8 15 03 01 58 78 64");

    // 6. DEF_SERVICE (SID=2): 3D 00 0A AC 21 02 58 78 64 02
    ast::Msg061 mDefSvc;
    mDefSvc.type = ast::MSG_DEF_SERVICE;
    mDefSvc.uid = uid;
    mDefSvc.time128 = t128;
    mDefSvc.sid = ast::SID_TRACK;
    size_t len6 = ast::Encode061(mDefSvc, buf, sizeof(buf));
    CHECK(len6 == 10);
    CHECK_BYTES(buf, len6, "3D 00 0A AC 21 02 58 78 64 02");

    // 7. TER_SERVICE (SID=2): 3D 00 0A AC 25 02 58 78 64 02
    ast::Msg061 mTerSvc;
    mTerSvc.type = ast::MSG_TER_SERVICE;
    mTerSvc.uid = uid;
    mTerSvc.time128 = t128;
    mTerSvc.sid = ast::SID_TRACK;
    size_t len7 = ast::Encode061(mTerSvc, buf, sizeof(buf));
    CHECK(len7 == 10);
    CHECK_BYTES(buf, len7, "3D 00 0A AC 25 02 58 78 64 02");

    // 8. ACK_SERVICE: 3D 00 0B CC 26 03 01 58 78 64 02
    ast::Msg061 mAckSvc;
    mAckSvc.type = ast::MSG_ACK_SERVICE;
    mAckSvc.sac = sac;
    mAckSvc.sic = sic;
    mAckSvc.time128 = t128;
    mAckSvc.sid = ast::SID_TRACK;
    size_t len8 = ast::Encode061(mAckSvc, buf, sizeof(buf));
    CHECK(len8 == 11);
    CHECK_BYTES(buf, len8, "3D 00 0B CC 26 03 01 58 78 64 02");

    // 9. REJ_SERVICE (CODE=1): 3D 00 0F CD 02 27 03 01 58 78 64 02 01 00 01
    ast::Msg061 mRejSvc;
    mRejSvc.type = ast::MSG_REJ_SERVICE;
    mRejSvc.sac = sac;
    mRejSvc.sic = sic;
    mRejSvc.time128 = t128;
    mRejSvc.sid = ast::SID_TRACK;
    mRejSvc.svcNature = 0;
    mRejSvc.svcCode = 1;
    size_t len9 = ast::Encode061(mRejSvc, buf, sizeof(buf));
    CHECK(len9 == 15);
    CHECK_BYTES(buf, len9, "3D 00 0F CD 02 27 03 01 58 78 64 02 01 00 01");

    // 10. ACK_TERSERV: 3D 00 0B CC 2E 03 01 58 78 64 02
    ast::Msg061 mAckTer;
    mAckTer.type = ast::MSG_ACK_TERSERV;
    mAckTer.sac = sac;
    mAckTer.sic = sic;
    mAckTer.time128 = t128;
    mAckTer.sid = ast::SID_TRACK;
    size_t len10 = ast::Encode061(mAckTer, buf, sizeof(buf));
    CHECK(len10 == 11);
    CHECK_BYTES(buf, len10, "3D 00 0B CC 2E 03 01 58 78 64 02");
}

TEST_CASE(Test_08_Decode061_RoundTrip) {
    uint8_t buf[64];
    ast::Msg061 original;
    original.type = ast::MSG_ACK_CONNECT;
    original.sac = 3;
    original.sic = 1;
    original.time128 = 0x587864;
    original.avn = 1;

    size_t len = ast::Encode061(original, buf, sizeof(buf));
    CHECK(len == 11);

    ast::Msg061 decoded;
    ast::DecodeStatus status = ast::Decode061(buf, len, decoded);
    CHECK(status == ast::DS_OK);
    CHECK(decoded.type == original.type);
    CHECK(decoded.sac == original.sac);
    CHECK(decoded.sic == original.sic);
    CHECK(decoded.time128 == original.time128);
    CHECK(decoded.avn == original.avn);
}

// -------------------------------------------------------------
// P6: CAT 062 / 063 & Appendix A.2 / A.3 Golden Vectors
// -------------------------------------------------------------
TEST_CASE(Test_09_Golden_Cat062) {
    uint8_t buf[128];

    // Minimal Record (FRN 1, 3, 4, 5):
    // 3E 00 11 B8 03 01 58 78 64 00 01 0E F4 1F 4B 46 2B
    ast::TrackRec minRec;
    minRec.sac = 3;
    minRec.sic = 1;
    minRec.time128 = 0x587864;
    minRec.trackNo = 1;
    minRec.latDeg = 21.0285;
    minRec.lonDeg = 105.8542;
    minRec.hasAlt = false;
    minRec.hasVel = false;
    minRec.hasStatus = false;
    minRec.hasAge = false;
    minRec.hasTq = false;

    size_t lenMin = ast::Encode062(&minRec, 1, buf, sizeof(buf));
    CHECK(lenMin == 17);
    CHECK_BYTES(buf, lenMin, "3E 00 11 B8 03 01 58 78 64 00 01 0E F4 1F 4B 46 2B");

    // Full Record (FRN 1, 3, 4, 5, 8, 11, 16, 17, 26):
    // 3E 00 22 B9 91 61 08 03 01 58 78 64 00 01 0E F4 1F 4B 46 2B 05 DC 09 C4 20 00 A9 A1 61 26 80 00 04 0A
    ast::TrackRec fullRec = minRec;
    fullRec.hasAlt = true;
    fullRec.altM = 3000.0;
    fullRec.hasVel = true;
    fullRec.speedMs = 250.0;
    fullRec.headingDeg = 45.0;
    fullRec.hasStatus = true;
    fullRec.mon = true;
    fullRec.mrh = 1;
    fullRec.src = 2; // 3D radar
    fullRec.sim = true;
    fullRec.tsb = true; // NEW track
    fullRec.friFoe = 3; // 11
    fullRec.tgtGroup = 1;
    fullRec.tgtType = 3;
    fullRec.hasAge = true;
    fullRec.psrAgeS = 1.0;
    fullRec.hasTq = true;
    fullRec.tq = 10;

    size_t lenFull = ast::Encode062(&fullRec, 1, buf, sizeof(buf));
    CHECK(lenFull == 34);
    CHECK_BYTES(buf, lenFull, "3E 00 22 B9 91 61 08 03 01 58 78 64 00 01 0E F4 1F 4B 46 2B 05 DC 09 C4 20 00 A9 A1 61 26 80 00 04 0A");

    // Track Termination Record:
    // 3E 00 10 B1 01 40 03 01 58 78 64 00 01 A1 C1 60
    ast::TrackRec termRec;
    termRec.sac = 3;
    termRec.sic = 1;
    termRec.time128 = 0x587864;
    termRec.trackNo = 1;
    size_t lenTerm = ast::Encode062Termination(termRec, buf, sizeof(buf));
    CHECK(lenTerm == 16);
    CHECK_BYTES(buf, lenTerm, "3E 00 10 B1 01 40 03 01 58 78 64 00 01 A1 C1 60");
}

TEST_CASE(Test_10_Golden_Cat063) {
    uint8_t buf[32];
    // SDPS Status: 3F 00 0C F4 01 03 01 02 58 78 64 00
    size_t len = ast::Encode063Status(3, 1, ast::SID_TRACK, 0x587864, false, false, buf, sizeof(buf));
    CHECK(len == 12);
    CHECK_BYTES(buf, len, "3F 00 0C F4 01 03 01 02 58 78 64 00");

    ast::Msg063Status decoded;
    ast::DecodeStatus status = ast::Decode063(buf, len, decoded);
    CHECK(status == ast::DS_OK);
    CHECK(decoded.sac == 3 && decoded.sic == 1);
    CHECK(decoded.sid == ast::SID_TRACK);
    CHECK(decoded.time128 == 0x587864);
    CHECK(!decoded.nogo && !decoded.ovl);
}

// -------------------------------------------------------------
// Fuzz Testing (Deterministic robustness check)
// -------------------------------------------------------------
TEST_CASE(Test_11_Robustness_Fuzz) {
    uint8_t fuzzBuf[256];
    uint32_t seed = 123456789;

    // Simple Linear Congruential Generator
    auto NextRand = [&seed]() -> uint8_t {
        seed = seed * 1664525 + 1013904223;
        return static_cast<uint8_t>((seed >> 16) & 0xFF);
    };

    // Test 10,000 randomized buffers on decoders to ensure no crash
    for (int i = 0; i < 10000; ++i) {
        size_t len = static_cast<size_t>(NextRand());
        for (size_t b = 0; b < len; ++b) {
            fuzzBuf[b] = NextRand();
        }

        ast::Msg061 msg061;
        ast::Decode061(fuzzBuf, len, msg061);

        std::vector<ast::TrackRec> tracks;
        ast::Decode062(fuzzBuf, len, tracks);

        ast::Msg063Status msg063;
        ast::Decode063(fuzzBuf, len, msg063);
    }
}

// -------------------------------------------------------------
// P5 & P7: Session FSM & Track Simulator
// -------------------------------------------------------------
TEST_CASE(Test_12_SessionFsm_Lifecycle) {
    ast::SessionFsm clientFsm(false); // Client
    ast::SessionFsm serverFsm(true);  // Server

    // 1. Client requests connect
    auto act1 = clientFsm.UserRequestConnect(2);
    CHECK(act1.size() == 1 && act1[0].type == ast::ACTION_SEND_REQ_CONNECT);
    CHECK(clientFsm.GetSessionState() == ast::SESS_ST_OPENING);

    // 2. Server receives REQ_CONNECT from allowed UID 2
    auto act2 = serverFsm.OnRecvReqConnect(2, true, true, false);
    CHECK(act2.size() == 1 && act2[0].type == ast::ACTION_SEND_ACK_CONNECT);
    CHECK(serverFsm.GetSessionState() == ast::SESS_ST_OPEN);

    // 3. Client receives ACK_CONNECT
    clientFsm.OnRecvAckConnect(1);
    CHECK(clientFsm.GetSessionState() == ast::SESS_ST_OPEN);

    // 4. Client requests Track service
    auto act3 = clientFsm.UserRequestService(ast::SID_TRACK);
    CHECK(act3.size() == 1 && act3[0].type == ast::ACTION_SEND_DEF_SERVICE);

    // 5. Server accepts service
    auto act4 = serverFsm.OnRecvDefService(ast::SID_TRACK);
    CHECK(act4.size() == 1 && act4[0].type == ast::ACTION_SEND_ACK_SERVICE);
    CHECK(serverFsm.IsTrackServiceOpen());

    // 6. Client receives ACK_SERVICE
    clientFsm.OnRecvAckService(ast::SID_TRACK);
    CHECK(clientFsm.IsTrackServiceOpen());

    // 7. Client terminates service
    auto act5 = clientFsm.UserTerminateService(ast::SID_TRACK);
    CHECK(act5.size() == 1 && act5[0].type == ast::ACTION_SEND_TER_SERVICE);

    // 8. Server confirms termination
    auto act6 = serverFsm.OnRecvTerService(ast::SID_TRACK);
    CHECK(act6.size() == 1 && act6[0].type == ast::ACTION_SEND_ACK_TERSERV);
    CHECK(!serverFsm.IsTrackServiceOpen());

    // 9. Client disconnects
    auto act7 = clientFsm.UserRequestDisconnect();
    CHECK(act7.size() == 1 && act7[0].type == ast::ACTION_SEND_REQ_DISCONN);

    // 10. Server confirms disconnect and closes session
    auto act8 = serverFsm.OnRecvReqDisconn();
    CHECK(act8.size() == 2 && act8[0].type == ast::ACTION_SEND_ACK_DISCONN);
    CHECK(!serverFsm.IsSessionOpen());
}

TEST_CASE(Test_13_TrackSim_Kinematics) {
    ast::TrackSim sim(21.0285, 105.8542);
    sim.Clear();

    ast::SimTrack t;
    t.trackNo = 100;
    t.x = 0.0;
    t.y = 0.0;
    t.vx = 100.0; // 100 m/s East
    t.vy = 0.0;
    t.model = ast::MOTION_CV;
    sim.AddTrack(t);

    // Advance 60 seconds
    sim.StepKinematics(60.0);

    const auto& tracks = sim.GetTracks();
    CHECK(tracks.size() == 1);
    CHECK(std::abs(tracks[0].x - 6000.0) < 1e-3); // 100 m/s * 60 s = 6000 m
    CHECK(std::abs(tracks[0].y - 0.0) < 1e-3);

    // Test block generation
    std::vector<ast::TrackRec> block;
    std::vector<ast::TrackRec> terms;
    sim.CollectBlock(0.0, 0x587864, 3, 1, block, terms);
    CHECK(block.size() == 1);
    CHECK(block[0].trackNo == 100);
    CHECK(block[0].tsb == true); // First transmission has TSB=1

    // Second collection immediately should not duplicate
    sim.CollectBlock(1.0, 0x587864, 3, 1, block, terms);
    CHECK(block.size() == 0); // Not due yet (< 5s)
}

int main() {
    std::cout << "============================================================" << std::endl;
    std::cout << "   ASTERIX PROTOCOL UNIT TESTS & GOLDEN VECTOR SUITE       " << std::endl;
    std::cout << "============================================================" << std::endl;

    std::cout << "Total Test Cases executed: " << g_testCount << std::endl;
    std::cout << "Total Failures: " << g_failCount << std::endl;
    std::cout << "============================================================" << std::endl;

    return (g_failCount == 0) ? 0 : 1;
}
