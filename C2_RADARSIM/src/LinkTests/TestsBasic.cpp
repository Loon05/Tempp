// TestsBasic.cpp - TrackStore/TrackTable, ring buffer log, lich retry (khong can mang).
#include "RawNet.h"
#include "link/LinkLog.h"
#include "link/TrackStore.h"
#include <atomic>
#include "ast/Cat061.h"
#include "ast/Cat062.h"
#include "ast/Cat063.h"

using namespace lnk;

static LinkTrack MkTrack(unsigned tn, double lat, double lon) {
    LinkTrack t; t.tn = (uint16_t)tn; t.latDeg = lat; t.lonDeg = lon; return t;
}

TEST(STO_01_store_basic, "STO-01") {
    TrackStore s;
    CHECK_EQ(s.Size(), (size_t)0);
    CHECK(s.Snapshot().empty());
    CHECK(s.Upsert(MkTrack(30, 1, 2)));
    CHECK(s.Upsert(MkTrack(10, 3, 4)));
    CHECK(s.Upsert(MkTrack(20, 5, 6)));
    std::vector<LinkTrack> v = s.Snapshot();
    REQUIRE(v.size() == 3);
    CHECK_EQ(v[0].tn, 10); CHECK_EQ(v[1].tn, 20); CHECK_EQ(v[2].tn, 30);         // sap theo tn tang dan
    CHECK(s.Upsert(MkTrack(20, 50, 60)));                                         // ghi de, khong them
    v = s.Snapshot();
    REQUIRE(v.size() == 3);
    CHECK_NEAR(v[1].latDeg, 50, 1e-12);
    CHECK(s.Remove(10));
    CHECK(!s.Remove(10));                                                         // xoa lan 2 -> false
    CHECK(!s.Remove(999));
    CHECK_EQ(s.Size(), (size_t)2);
    s.Clear();
    CHECK_EQ(s.Size(), (size_t)0);
}

TEST(STO_02_store_tn_range, "STO-02") {
    TrackStore s;
    CHECK(!s.Upsert(MkTrack(0, 1, 1)));        // TN 0 khong hop le
    CHECK(!s.Upsert(MkTrack(4096, 1, 1)));     // > 12 bit
    CHECK(!s.Upsert(MkTrack(65535, 1, 1)));
    CHECK(s.Upsert(MkTrack(1, 1, 1)));
    CHECK(s.Upsert(MkTrack(4095, 1, 1)));
    CHECK_EQ(s.Size(), (size_t)2);
}

TEST(STO_03_store_threadsafe, "STO-03") {
    TrackStore s; std::atomic<bool> stop(false); std::atomic<int> reads(0);
    std::vector<std::thread> th;
    // Thread doc chay TRUOC va da doc it nhat 1 lan truoc khi 4 thread ghi bat dau: neu khong, tren may tai nang / 1 CPU 4 thread ghi xong
    // (12000 thao tac, < 1 time slice) truoc khi thread doc kip chay -> reads == 0 (loi cua test, khong phai cua TrackStore).
    th.push_back(std::thread([&]() { while (!stop) { std::vector<LinkTrack> v = s.Snapshot(); for (size_t i = 1; i < v.size(); ++i) if (v[i - 1].tn >= v[i].tn) reads = -100000; ++reads; } }));
    WaitFor([&]() { return reads > 0; }, 5000);                    // khong REQUIRE: throw khi con thread joinable se std::terminate; CHECK(reads > 0) o duoi bat loi nay
    for (int w = 0; w < 4; ++w)
        th.push_back(std::thread([&s, w]() {
            for (int i = 0; i < 3000; ++i) { unsigned tn = 1 + (unsigned)((w * 1000 + i) % 400); s.Upsert(MkTrack(tn, i, i)); if (i % 3 == 0) s.Remove((uint16_t)tn); }
            s.Upsert(MkTrack(3000 + w, w, w));                       // moi luong de lai 1 quy dao ngoai vung tranh chap
        }));
    for (size_t i = 1; i <= 4; ++i) th[i].join();
    stop = true; th[0].join();
    CHECK(reads > 0);                                    // doc song song khong bi hu, luon tang dan thuan tuy
    std::vector<LinkTrack> v = s.Snapshot(); CHECK_EQ(v.size(), s.Size());
    CHECK(s.Size() >= 4 && s.Size() <= 404);
    for (int w = 0; w < 4; ++w) { bool f = false; for (size_t i = 0; i < v.size(); ++i) if (v[i].tn == 3000 + w) f = true; CHECK(f); }
}

TEST(STO_04_table_key_link_tn, "STO-04") {
    TrackTable t;
    t.Upsert(1, 1, 11, MkTrack(5, 10, 100));
    t.Upsert(2, 1, 12, MkTrack(5, 20, 200));          // cung TN=5, khac link -> khong de nhau
    t.Upsert(2, 1, 12, MkTrack(6, 21, 201));
    CHECK_EQ(t.Size(), (size_t)3);
    CHECK_EQ(t.SizeLink(1), (size_t)1); CHECK_EQ(t.SizeLink(2), (size_t)2);
    t.Upsert(1, 1, 11, MkTrack(5, 11, 101));          // cap nhat cung khoa
    CHECK_EQ(t.Size(), (size_t)3);
    std::vector<HubTrack> s = t.Snapshot();
    REQUIRE(s.size() == 3);
    CHECK_EQ(s[0].linkId, 1); CHECK_NEAR(s[0].t.latDeg, 11, 1e-12); CHECK_EQ((int)s[0].sic, 11);
    CHECK_EQ(s[1].linkId, 2); CHECK_EQ(s[1].t.tn, 5); CHECK_NEAR(s[1].t.latDeg, 20, 1e-12);
    CHECK(!t.Remove(3, 5));
    CHECK(t.Remove(1, 5));
    CHECK_EQ(t.SizeLink(2), (size_t)2);               // link 2 khong bi anh huong
    CHECK_EQ(t.ClearLink(2), (size_t)2);
    CHECK_EQ(t.Size(), (size_t)0);
    CHECK_EQ(t.ClearLink(2), (size_t)0);
}

TEST(LOG_01_event_ring, "LOG-01") {
    EventLog e(3);
    CHECK_EQ(e.Capacity(), (size_t)3);
    for (int i = 1; i <= 5; ++i) e.Add(i, "su kien " + std::to_string(i));
    std::vector<LinkEvent> v = e.Snapshot();
    REQUIRE(v.size() == 3);
    CHECK_STR(v[0].text, "su kien 3"); CHECK_STR(v[2].text, "su kien 5");        // giu 3 moi nhat, cu -> moi
    CHECK_EQ(v[0].linkId, 3);
    CHECK_EQ(e.TotalAdded(), (uint64_t)5);
    CHECK(v[2].tMs >= v[0].tMs && v[0].tMs > 0);
    e.Add(0, "Đài radar Hà Nội mất kết nối");                                     // tieng Viet co dau giu nguyen byte
    v = e.Snapshot(); CHECK_STR(v.back().text, "Đài radar Hà Nội mất kết nối");
    e.Clear(); CHECK_EQ(e.Size(), (size_t)0);
}

TEST(LOG_02_packet_ring, "LOG-02") {
    PacketLog p(4);
    CHECK_EQ(p.Capacity(), (size_t)4);
    Bytes b = Hex("3D 00 09 A8 11 02 00 00 01");
    for (int i = 0; i < 6; ++i) { b[5] = (uint8_t)i; p.Add(7, i % 2 == 0, "10.0.0.1", (uint16_t)(8000 + i), &b[0], b.size()); }
    std::vector<PacketRec> v = p.Snapshot();
    REQUIRE(v.size() == 4);
    CHECK_EQ(v[0].port, 8002); CHECK_EQ(v[3].port, 8005);
    CHECK(v[0].tx); CHECK(!v[1].tx);
    CHECK_STR(v[0].ip, "10.0.0.1"); CHECK_EQ(v[0].linkId, 7);
    CHECK_EQ(v[3].data.size(), (size_t)9); CHECK_EQ((int)v[3].data[5], 5);       // luu ban sao nguyen byte
    CHECK_EQ(p.TotalAdded(), (uint64_t)6);
    p.Add(1, true, "1.1.1.1", 1, NULL, 0);                                       // goi rong / con tro null khong sap
    CHECK_EQ(p.Size(), (size_t)4);
    PacketLog big; CHECK_EQ(big.Capacity(), (size_t)5000);
    EventLog eb; CHECK_EQ(eb.Capacity(), (size_t)500);
}

TEST(CLI_05a_retry_schedule, "CLI-05") {
    CHECK_NEAR(RetryDelaySec(0), 0, 1e-9);
    CHECK_NEAR(RetryDelaySec(1), 60, 1e-9);     // lan thu lai 1: sau 60s
    CHECK_NEAR(RetryDelaySec(2), 60, 1e-9);     // lan thu lai 2: sau 60s
    CHECK_NEAR(RetryDelaySec(3), 300, 1e-9);    // sau do dinh ky 5 phut
    CHECK_NEAR(RetryDelaySec(4), 300, 1e-9);
    CHECK_NEAR(RetryDelaySec(1000), 300, 1e-9);
    CHECK_NEAR(RetryDelaySec(-1), 0, 1e-9);     // gia tri am coi nhu 0
}

// RAW-01: bang byte cung cua test khop voi AsterixLib (doi chung 2 chieu). Test nay PHAI xanh ngay tu dau
// (khong phu thuoc LinkLib) - neu do thi fixture sai, khong phai code sai.
TEST(RAW_01_hex_fixtures_match_asterixlib, "RAW-01") {
    uint8_t buf[256]; size_t n;
    ast::Msg061 m; m.time128 = 1;
    m.type = ast::MSG_REQ_CONNECT; m.uid = 2; n = ast::Encode061(m, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_ReqConnect(2)));
    m.type = ast::MSG_REQ_DISCONN; n = ast::Encode061(m, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_ReqDisconn(2)));
    m.type = ast::MSG_DEF_SERVICE; m.sid = 2; n = ast::Encode061(m, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_DefService(2, 2)));
    m.type = ast::MSG_TER_SERVICE; n = ast::Encode061(m, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_TerService(2, 2)));
    ast::Msg061 s; s.time128 = 1; s.sac = 7; s.sic = 0x15;
    s.type = ast::MSG_ACK_CONNECT; n = ast::Encode061(s, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_AckConnect(7, 0x15)));
    s.type = ast::MSG_REJ_CONNECT; s.connNature = 2; s.connCode = 2; n = ast::Encode061(s, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_RejConnect(7, 0x15, 2)));
    s.type = ast::MSG_ACK_SERVICE; s.sid = 2; n = ast::Encode061(s, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_AckService(7, 0x15, 2)));
    s.type = ast::MSG_ACK_TERSERV; n = ast::Encode061(s, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_AckTerserv(7, 0x15, 2)));
    s.type = ast::MSG_ACK_DISCONN; n = ast::Encode061(s, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_AckDisconn(7, 0x15)));
    s.type = ast::MSG_REJ_SERVICE; s.sid = 2; s.svcNature = 0; s.svcCode = 1; n = ast::Encode061(s, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_RejService(7, 0x15, 2, 1)));
    n = ast::Encode063Status(7, 0x15, 2, 1, false, false, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(F_Status063(7, 0x15)));
    // MsgType phan loai dung
    CHECK_EQ(MsgType(F_RejConnect(7, 0x15, 1)), (unsigned)T_REJ_CONNECT); CHECK_EQ(MsgType(F_AckConnect(1, 1)), (unsigned)T_ACK_CONNECT);
    CHECK_EQ(MsgType(F_Status063(1, 1)), (unsigned)T_CAT063);
    // CAT-062: A/B (tinh tay) == Encode062
    ast::TrackRec a; a.sac = 1; a.sic = 1; a.time128 = 0; a.trackNo = 291; a.latDeg = 21.0285; a.lonDeg = 105.8542;
    a.hasAlt = true; a.altM = 3000; a.hasVel = true; a.speedMs = 250.0; a.headingDeg = 90; a.hasStatus = true; a.tsb = true; a.tgtType = 3; a.hasTq = true; a.tq = 7;
    n = ast::Encode062(&a, 1, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(Block062(REC_A_NEW)));
    a.tsb = false; n = ast::Encode062(&a, 1, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(Block062(REC_A_UPD)));
    ast::TrackRec b; b.sac = 1; b.sic = 1; b.time128 = 0; b.trackNo = 4095; b.latDeg = -33.8688; b.lonDeg = -151.2093;
    b.hasAlt = true; b.altM = -100; b.hasVel = true; b.speedMs = 0; b.headingDeg = 270; b.hasStatus = true; b.tsb = true; b.tgtType = 0; b.hasTq = true; b.tq = 0;
    n = ast::Encode062(&b, 1, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(Block062(REC_B_NEW)));
    ast::TrackRec t; t.sac = 1; t.sic = 1; t.time128 = 0; t.trackNo = 291;
    n = ast::Encode062Termination(t, buf, sizeof(buf)); CHECK_STR(ToHex(Bytes(buf, buf + n)), ToHex(Block062Term(291)));
    // Cung 28 byte/ban ghi, time o offset 6..8 cua ban ghi
    CHECK_EQ(Hex(REC_A_NEW).size(), (size_t)28);
    // Mang: co the bind 127.0.0.x va cong chiem la that bai nhu gia dinh cua cac test khac
    RawSock x, y; CHECK(x.Open("127.0.0.21", 0)); CHECK(y.Open("0.0.0.0", 17990)); RawSock z; CHECK(!z.Open("0.0.0.0", 17990));
    RawSock tx; CHECK(tx.Open("127.0.0.1")); CHECK(tx.SendTo("127.0.0.1", y.Port(), Hex("01 02 03"))); Dgram d; CHECK(y.Recv(d, 500)); CHECK_EQ(d.data.size(), (size_t)3);
}
