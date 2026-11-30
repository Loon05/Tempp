// TestsServer.cpp - PurServer that tren loopback, doi chung bang client UDP tho + byte cung.
// Cong dung: 17000..17399 (moi test 1 base rieng, cong phien base+1..base+10).
#include "RawNet.h"
#include "link/PurServer.h"
#include "ast/Cat061.h"
#include "ast/Cat062.h"
#include "ast/Cat063.h"
#include "ast/Geo.h"
#include <atomic>
#include <map>
#include <set>

using namespace lnk;

namespace {

struct Fx {
    TrackStore store; EventLog ev; PacketLog pk; PurServer srv; PurConfig cfg;
    explicit Fx(uint16_t base, double scale = 1.0) { cfg.requestPort = base; cfg.sac = 0x07; cfg.sic = 0x15; cfg.timeScale = scale; }
    bool Start() { return srv.Start(cfg, &store, &ev, &pk); }
};

bool RecvUntil(RawSock& s, const std::function<bool(const Dgram&)>& pred, int ms, Dgram& out) {
    int64_t end = NowMsT() + ms;
    for (;;) {
        int64_t left = end - NowMsT(); if (left < 0) left = 0;
        Dgram d;
        if (!s.Recv(d, (int)left)) return false;
        if (pred(d)) { out = d; return true; }
        if (NowMsT() >= end) return false;
    }
}
bool IsType(const Dgram& d, unsigned t) { return MsgType(d.data) == t; }
bool RecvType(RawSock& s, unsigned t, int ms, Dgram& out) { return RecvUntil(s, [t](const Dgram& d) { return IsType(d, t); }, ms, out); }

struct C2Raw {
    RawSock s; uint16_t base; uint16_t ses; unsigned uid; Dgram ack;
    C2Raw() : base(0), ses(0), uid(0) {}
    bool Connect(uint16_t b, unsigned u, const char* ip = "127.0.0.1") {
        base = b; uid = u;
        if (!s.IsOpen() && !s.Open(ip)) return false;
        s.Drain();
        s.SendTo("127.0.0.1", b, F_ReqConnect(u));
        if (!RecvUntil(s, [](const Dgram& d) { return IsType(d, T_ACK_CONNECT) || IsType(d, T_REJ_CONNECT); }, 1000, ack)) return false;
        ses = ack.port;
        return IsType(ack, T_ACK_CONNECT);
    }
    bool Service(unsigned sid = 2) {
        s.SendTo("127.0.0.1", ses, F_DefService(uid, sid));
        Dgram d; return RecvType(s, T_ACK_SERVICE, 1000, d);
    }
};

LinkTrack Trk(unsigned tn, double lat, double lon) { LinkTrack t; t.tn = (uint16_t)tn; t.latDeg = lat; t.lonDeg = lon; return t; }
LinkTrack TrkA() { LinkTrack t = Trk(291, 21.0285, 105.8542); t.hasAlt = true; t.altM = 3000; t.hasVel = true; t.speedMs = 250.0; t.headingDeg = 90; t.type = 3; t.hasTq = true; t.tq = 7; return t; }
LinkTrack TrkB() { LinkTrack t = Trk(4095, -33.8688, -151.2093); t.hasAlt = true; t.altM = -100; t.hasVel = true; t.speedMs = 0; t.headingDeg = 270; t.type = 0; t.hasTq = true; t.tq = 0; return t; }

bool Dec(const Dgram& d, std::vector<ast::TrackRec>& r) { return ast::Decode062(&d.data[0], d.data.size(), r) == ast::DS_OK; }
const double LSB_DEG = 180.0 / 8388608.0;

} // namespace

TEST(SRV_01_start_stop_ports, "SRV-01") {
    TrackStore st; PurServer a, b; PurConfig c; c.requestPort = 17000;
    CHECK(!a.Start(c, NULL));                                   // thieu nguon quy dao
    c.bindIp = "999.1.1.1"; CHECK(!a.Start(c, &st));            // bindIp sai
    c.bindIp = "";
    REQUIRE(a.Start(c, &st));
    CHECK(a.IsRunning());
    CHECK(!b.Start(c, &st));                                    // cong yeu cau dang bi chiem
    CHECK(!b.LastError().empty());
    RawSock r; CHECK(!r.Open("0.0.0.0", 17000));
    a.Stop(); CHECK(!a.IsRunning()); a.Stop();                  // Stop lap lai an toan
    CHECK(r.Open("0.0.0.0", 17000)); r.Close();                 // da nha cong
    CHECK(b.Start(c, &st));                                     // chay lai duoc tren cung cong
}

TEST(SRV_02_connect_ack_session_port, "SRV-02") {
    Fx fx(17020); REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17020, 2));
    CHECK_EQ(c.ack.port, 17021);                                // ACK gui tu cong phien base+1 (C-11)
    REQUIRE(c.ack.data.size() == 11);
    CHECK_STR(ToHex(Bytes(c.ack.data.begin(), c.ack.data.begin() + 7)), "3D 00 0B CA 13 07 15");   // SAC, SIC
    CHECK_EQ((int)c.ack.data[10], 1);                           // AVN = 1
    unsigned t128 = (c.ack.data[7] << 16) | (c.ack.data[8] << 8) | c.ack.data[9];
    CHECK(t128 < 128u * 86400u);
    std::vector<PurSessionInfo> s = fx.srv.Sessions();
    REQUIRE(s.size() == 1);
    CHECK_EQ(s[0].id, 1); CHECK_EQ((int)s[0].uid, 2); CHECK_EQ(s[0].sessionPort, 17021);
    CHECK_STR(s[0].clientIp, "127.0.0.1"); CHECK_EQ(s[0].clientPort, c.s.Port()); CHECK(!s[0].serviceOpen);
    C2Raw c2; REQUIRE(c2.Connect(17020, 3));
    CHECK_EQ(c2.ack.port, 17022);                               // phien thu 2 -> id nho nhat con trong
    c.s.SendTo("127.0.0.1", 17021, F_ReqDisconn(2));
    Dgram d; REQUIRE(RecvType(c.s, T_ACK_DISCONN, 1000, d));
    CHECK_EQ(d.port, 17021);
    CHECK_STR(ToHex(Bytes(d.data.begin(), d.data.begin() + 7)), "3D 00 0A C8 15 07 15");
    C2Raw c3; REQUIRE(c3.Connect(17020, 4));
    CHECK_EQ(c3.ack.port, 17021);                               // id 1 duoc tai su dung
}

TEST(SRV_03_reject_uid, "SRV-03") {
    Fx fx(17040); REQUIRE(fx.Start());
    unsigned bad[] = { 0, 5, 20, 255 };
    for (size_t i = 0; i < 4; ++i) {
        RawSock s; REQUIRE(s.Open());
        s.SendTo("127.0.0.1", 17040, F_ReqConnect(bad[i]));
        Dgram d; REQUIRE(RecvType(s, T_REJ_CONNECT, 1000, d));
        CHECK_EQ(d.port, 17040);                                // REJ gui tu cong yeu cau (C-11)
        REQUIRE(d.data.size() == 13);
        CHECK_STR(ToHex(Bytes(d.data.begin(), d.data.begin() + 8)), "3D 00 0D C9 04 14 07 15");
        CHECK_STR(ToHex(Bytes(d.data.begin() + 11, d.data.end())), "01 41");                       // nature=2, code=1
    }
    CHECK_EQ(fx.srv.SessionCount(), (size_t)0);
    // UID hop le lay tu cau hinh
    fx.srv.Stop();
    Fx f2(17050); f2.cfg.allowedUids.push_back(7); REQUIRE(f2.Start());
    C2Raw ok; CHECK(ok.Connect(17050, 7));
    C2Raw no; CHECK(!no.Connect(17050, 2)); CHECK_EQ(MsgType(no.ack.data), (unsigned)T_REJ_CONNECT);
}

TEST(SRV_04_reject_max_sessions, "SRV-04") {
    Fx fx(17060); REQUIRE(fx.Start());
    std::vector<std::unique_ptr<C2Raw>> cl;
    for (int i = 0; i < 10; ++i) {
        std::unique_ptr<C2Raw> c(new C2Raw);
        REQUIRE(c->s.Open("127.0.0." + std::to_string(11 + i)));
        REQUIRE(c->Connect(17060, 2));
        CHECK_EQ(c->ack.port, 17061 + i);
        cl.push_back(std::move(c));
    }
    CHECK_EQ(fx.srv.SessionCount(), (size_t)10);
    C2Raw extra; REQUIRE(extra.s.Open("127.0.0.21"));
    CHECK(!extra.Connect(17060, 2));
    REQUIRE(IsType(extra.ack, T_REJ_CONNECT) && extra.ack.data.size() == 13);
    CHECK_EQ(extra.ack.port, 17060);
    CHECK_STR(ToHex(Bytes(extra.ack.data.begin() + 11, extra.ack.data.end())), "01 42");           // code 2 = het phien
    CHECK_EQ(fx.srv.SessionCount(), (size_t)10);
    cl[2]->s.SendTo("127.0.0.1", cl[2]->ses, F_ReqDisconn(2));
    Dgram d; REQUIRE(RecvType(cl[2]->s, T_ACK_DISCONN, 1000, d));
    CHECK(extra.Connect(17060, 2));
    CHECK_EQ(extra.ack.port, 17063);                            // nhan lai phien vua giai phong
}

TEST(SRV_05_refresh_same_uid_ip, "SRV-05") {
    Fx fx(17080); REQUIRE(fx.Start());
    C2Raw a; REQUIRE(a.Connect(17080, 2));
    C2Raw b; REQUIRE(b.Connect(17080, 2));                      // cung (UID, IP), khac port -> lam moi
    CHECK_EQ(b.ack.port, a.ack.port);
    CHECK_EQ(fx.srv.SessionCount(), (size_t)1);
    CHECK_EQ(fx.srv.Sessions()[0].clientPort, b.s.Port());      // theo cong nguoi gui moi nhat (nhu TestScr)
    C2Raw c; REQUIRE(c.s.Open("127.0.0.2")); REQUIRE(c.Connect(17080, 2));     // cung UID, khac IP -> phien moi
    CHECK(c.ack.port != a.ack.port); CHECK_EQ(fx.srv.SessionCount(), (size_t)2);
    C2Raw d; REQUIRE(d.Connect(17080, 3));                      // khac UID cung IP -> phien moi
    CHECK_EQ(fx.srv.SessionCount(), (size_t)3);
}

TEST(SRV_06_keepalive_and_timeout, "SRV-06") {
    Fx fx(17100, 100.0);                                        // timeout 180s -> 1.8s
    REQUIRE(fx.Start());
    C2Raw a, b, c; REQUIRE(a.Connect(17100, 2)); REQUIRE(b.Connect(17100, 3)); REQUIRE(c.Connect(17100, 4));
    int64_t t0 = NowMsT(); int64_t cGone = 0;
    while (NowMsT() - t0 < 3300) {
        a.s.SendTo("127.0.0.1", a.ses, F_ReqConnect(2));        // keep-alive tren cong phien
        b.s.SendTo("127.0.0.1", 17100, F_ReqConnect(3));        // keep-alive tren cong yeu cau
        SleepMs(400);
        if (!cGone && fx.srv.SessionCount() == 2) cGone = NowMsT();
    }
    REQUIRE(cGone != 0);
    CHECK(cGone - t0 >= 1500 && cGone - t0 <= 2900);            // ~1.8s sau goi cuoi cua c
    CHECK_EQ(fx.srv.SessionCount(), (size_t)2);                 // a, b song nho keep-alive
    CHECK(WaitFor([&]() { return fx.srv.SessionCount() == 0; }, 3500));   // het keep-alive -> het phien
    C2Raw c2; CHECK(c2.Connect(17100, 4));                      // phien da giai phong, ket noi lai duoc
}

TEST(SRV_07_service_ack_rej, "SRV-07") {
    Fx fx(17120, 10.0); fx.store.Upsert(TrkA()); REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17120, 2));
    unsigned badSid[] = { 1, 3, 4, 0, 99 };
    for (size_t i = 0; i < 5; ++i) {
        c.s.SendTo("127.0.0.1", c.ses, F_DefService(2, badSid[i]));
        Dgram d; REQUIRE(RecvType(c.s, T_REJ_SERVICE, 1000, d));
        CHECK_EQ(d.port, c.ses);
        ast::Msg061 m; REQUIRE(ast::Decode061(&d.data[0], d.data.size(), m) == ast::DS_OK);
        CHECK_EQ((int)m.svcNature, 0); CHECK_EQ((int)m.svcCode, 1);                              // SID khong ho tro
    }
    Dgram x; CHECK(!RecvType(c.s, T_CAT062, 600, x));           // bi tu choi -> khong co quy dao
    c.s.SendTo("127.0.0.1", c.ses, F_DefService(2, 2));
    Dgram d; REQUIRE(RecvType(c.s, T_ACK_SERVICE, 1000, d));
    CHECK_EQ(d.port, c.ses); REQUIRE(d.data.size() == 11);
    CHECK_STR(ToHex(Bytes(d.data.begin(), d.data.begin() + 7)), "3D 00 0B CC 26 07 15");
    CHECK_EQ((int)d.data[10], 2);
    CHECK(fx.srv.Sessions()[0].serviceOpen);
    CHECK(RecvType(c.s, T_CAT062, 1000, x));                    // co quy dao sau ACK_SERVICE
}

TEST(SRV_08_no_session_requests, "SRV-08") {
    Fx fx(17140); REQUIRE(fx.Start());
    RawSock s; REQUIRE(s.Open());
    s.SendTo("127.0.0.1", 17140, F_DefService(2, 2));           // chua co phien
    s.SendTo("127.0.0.1", 17140, F_TerService(2, 2));
    s.SendTo("127.0.0.1", 17140, F_ReqDisconn(2));
    s.SendTo("127.0.0.1", 17141, F_DefService(2, 2));           // cong phien chua cap
    Dgram d; CHECK(!s.Recv(d, 400));                            // bo qua im lang (nhu TestScr)
    CHECK_EQ(fx.srv.SessionCount(), (size_t)0);
    C2Raw c; CHECK(c.Connect(17140, 2));                        // van ket noi duoc binh thuong
}

TEST(SRV_09_terminate_and_disconnect, "SRV-09") {
    Fx fx(17160, 10.0); fx.cfg.sac = 1; fx.cfg.sic = 1; fx.store.Upsert(TrkA()); REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17160, 2)); REQUIRE(c.Service());
    Dgram d; REQUIRE(RecvType(c.s, T_CAT062, 1000, d));
    c.s.SendTo("127.0.0.1", c.ses, F_TerService(2, 2));
    REQUIRE(RecvType(c.s, T_ACK_TERSERV, 1000, d));
    CHECK_EQ(d.port, c.ses); CHECK_EQ((int)d.data[10], 2);
    CHECK(!fx.srv.Sessions()[0].serviceOpen);
    c.s.Drain();
    CHECK(!RecvType(c.s, T_CAT062, 700, d));                    // het dich vu -> ngung quy dao
    REQUIRE(c.Service());                                       // dang ky lai
    REQUIRE(RecvType(c.s, T_CAT062, 1000, d));
    std::vector<ast::TrackRec> r; REQUIRE(Dec(d, r)); REQUIRE(r.size() == 1);
    CHECK(r[0].tsb); CHECK_EQ(r[0].trackNo, 291);               // dang ky lai -> NEW (TSB) day du
    c.s.SendTo("127.0.0.1", c.ses, F_ReqDisconn(2));
    REQUIRE(RecvType(c.s, T_ACK_DISCONN, 1000, d));
    CHECK(WaitFor([&]() { return fx.srv.SessionCount() == 0; }, 500));
    c.s.Drain();
    CHECK(!RecvType(c.s, T_CAT062, 600, d));                    // phien dong -> khong gui gi nua
    CHECK(!RecvType(c.s, T_CAT063, 100, d));
}

TEST(SRV_10_cat063_status_period, "SRV-10") {
    Fx fx(17180, 100.0);                                        // 60s -> 0.6s
    REQUIRE(fx.Start());
    C2Raw a, b; REQUIRE(a.Connect(17180, 2)); REQUIRE(b.Connect(17180, 3));
    std::vector<Dgram> got;
    int64_t t0 = NowMsT();
    while (NowMsT() - t0 < 2100) { Dgram d; if (a.s.Recv(d, 50) && IsType(d, T_CAT063)) got.push_back(d); }
    REQUIRE(got.size() >= 2 && got.size() <= 5);
    for (size_t i = 0; i < got.size(); ++i) {
        CHECK_EQ(got[i].port, a.ses);
        REQUIRE(got[i].data.size() == 12);
        CHECK_STR(ToHex(Bytes(got[i].data.begin(), got[i].data.begin() + 8)), "3F 00 0C F4 01 07 15 02");   // type=1, SAC/SIC, SID=2
        CHECK_EQ((int)got[i].data[11], 0);                      // NOGO=0, OVL=0
        ast::Msg063Status m; CHECK(ast::Decode063(&got[i].data[0], got[i].data.size(), m) == ast::DS_OK);
        if (i) { int64_t gap = got[i].tMs - got[i - 1].tMs; CHECK(gap >= 300 && gap <= 1000); }
    }
    Dgram d; CHECK(RecvType(b.s, T_CAT063, 1000, d));           // phien khong co dich vu cung nhan CAT-063
}

TEST(SRV_11_cat062_exact_bytes_new_upd_tse, "SRV-11") {
    Fx fx(17200, 10.0); fx.cfg.sac = 1; fx.cfg.sic = 1;
    REQUIRE(fx.store.Upsert(TrkA())); REQUIRE(fx.store.Upsert(TrkB()));
    REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17200, 2)); REQUIRE(c.Service());
    const std::string A_NEW = ToHex(Hex(REC_A_NEW)), A_UPD = ToHex(Hex(REC_A_UPD)), B_NEW = ToHex(Hex(REC_B_NEW));
    std::string B_UPD = B_NEW; B_UPD.replace(B_UPD.find("A1 61 20"), 8, "81 61 20");
    std::set<std::string> seenNew, seenUpd; int64_t end = NowMsT() + 1500;
    while (NowMsT() < end && seenUpd.size() < 2) {
        Dgram d; if (!c.s.Recv(d, 100) || !IsType(d, T_CAT062)) continue;
        REQUIRE(d.data.size() >= 3 + 28 && (d.data.size() - 3) % 28 == 0);
        CHECK_EQ(((d.data[1] << 8) | d.data[2]), (int)d.data.size());                            // LEN dung
        for (size_t o = 3; o < d.data.size(); o += 28) {
            Bytes rec(d.data.begin() + o, d.data.begin() + o + 28); rec[6] = rec[7] = rec[8] = 0;  // che time
            std::string h = ToHex(rec);
            if (h == A_NEW || h == B_NEW) seenNew.insert(h);
            else if (h == A_UPD || h == B_UPD) seenUpd.insert(h);
            else ReportFail("record la: " + h, __FILE__, __LINE__);
        }
    }
    CHECK_EQ(seenNew.size(), (size_t)2);                        // NEW co TSB (A1), dung tung byte
    CHECK_EQ(seenUpd.size(), (size_t)2);                        // UPD khong TSB (81)
    REQUIRE(fx.store.Remove(291));
    int tse = 0; Bytes expect = Hex("3E 00 10 B1 01 40 01 01 00 00 00 01 23 A1 C1 60"); uint32_t tseT[3] = { 0, 0, 0 };
    int64_t end2 = NowMsT() + 3200; bool b291 = false;           // TSE gui 2 lan (khoi thu 2 sau ~1 s/scale), SPEC muc 7.2 / 8.3
    while (NowMsT() < end2) {
        Dgram d; if (!c.s.Recv(d, 100) || !IsType(d, T_CAT062)) continue;
        Bytes b = d.data;
        if (b.size() == 16) { uint32_t t = (b[8] << 16) | (b[9] << 8) | b[10]; b[8] = b[9] = b[10] = 0; if (b == expect) { if (tse < 3) tseT[tse] = t; ++tse; continue; } }
        if (tse > 0)                                            // chi xet cac khoi den SAU khoi huy
            for (size_t o = 3; o + 28 <= d.data.size() && d.data.size() > 16; o += 28) if (d.data[o + 9] == 0x01 && d.data[o + 10] == 0x23) b291 = true;
    }
    CHECK_EQ(tse, 2);                                           // khoi huy rieng, 3 octet, dung 2 lan (2 khoi khac nhau o gio)
    CHECK(tseT[1] > tseT[0]);                                   // khoi sau mang gio gui muon hon
    CHECK(!b291);                                               // khong con ban ghi TN=291 sau TSE
}

TEST(SRV_12_block_limit_20_and_1s, "SRV-12") {
    Fx fx(17220, 1.0);
    for (unsigned tn = 1; tn <= 45; ++tn) REQUIRE(fx.store.Upsert(Trk(tn, 10 + tn * 0.01, 100 + tn * 0.01)));
    REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17220, 2));
    c.s.SendTo("127.0.0.1", c.ses, F_DefService(2, 2));
    int64_t tAck = 0; std::vector<Dgram> blocks; int64_t end = NowMsT() + 3800;
    while (NowMsT() < end && blocks.size() < 4) {
        Dgram d; if (!c.s.Recv(d, 100)) continue;
        if (IsType(d, T_ACK_SERVICE)) tAck = d.tMs; else if (IsType(d, T_CAT062)) blocks.push_back(d);
    }
    REQUIRE(tAck != 0); REQUIRE(blocks.size() == 3);            // 45 quy dao -> 20 + 20 + 5, chua toi chu ky cap nhat 5s
    std::set<unsigned> tns; size_t expect[3] = { 20, 20, 5 };
    for (size_t i = 0; i < 3; ++i) {
        std::vector<ast::TrackRec> r; REQUIRE(Dec(blocks[i], r));
        CHECK_EQ(r.size(), expect[i]);
        for (size_t k = 0; k < r.size(); ++k) { CHECK(r[k].tsb); tns.insert(r[k].trackNo); }
        if (i) { int64_t gap = blocks[i].tMs - blocks[i - 1].tMs; CHECK(gap >= 700 && gap <= 1500); }  // 1 khoi/s
    }
    CHECK_EQ(tns.size(), (size_t)45);
    CHECK(blocks[0].tMs - tAck <= 1500);
}

TEST(SRV_13_update_period_and_values, "SRV-13") {
    Fx fx(17240, 20.0);                                         // chu ky cap nhat 5s -> 0.25s
    REQUIRE(fx.store.Upsert(Trk(5, 10.0, 100.0)));
    REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17240, 2)); REQUIRE(c.Service());
    int n = 0, nNew = 0; double lastLat = 0; bool changed = false; int64_t t0 = NowMsT(), tUp = 0;
    while (NowMsT() - t0 < 2200) {
        Dgram d; if (!c.s.Recv(d, 50) || !IsType(d, T_CAT062)) continue;
        std::vector<ast::TrackRec> r; REQUIRE(Dec(d, r));
        std::set<unsigned> inBlock;
        for (size_t k = 0; k < r.size(); ++k) {
            CHECK(inBlock.insert(r[k].trackNo).second);         // 1 khoi khong lap TN
            ++n; if (r[k].tsb) ++nNew; lastLat = r[k].latDeg;
            if (tUp && std::fabs(r[k].latDeg - 12.5) < 2 * LSB_DEG) changed = true;
        }
        if (!tUp && NowMsT() - t0 > 700) { REQUIRE(fx.store.Upsert(Trk(5, 12.5, 100.0))); tUp = NowMsT(); }
    }
    CHECK_EQ(nNew, 1);                                          // chi ban ghi dau co TSB
    CHECK(n >= 6 && n <= 11);                                   // ~2.2s / 0.25s
    CHECK(changed); CHECK_NEAR(lastLat, 12.5, 2 * LSB_DEG);     // gia tri moi cua nguon duoc gui o chu ky ke tiep
}

TEST(SRV_14_late_joiner_gets_all_new, "SRV-14") {
    Fx fx(17260, 20.0);
    for (unsigned tn = 1; tn <= 5; ++tn) REQUIRE(fx.store.Upsert(Trk(tn, 10 + tn, 100 + tn)));
    REQUIRE(fx.Start());
    C2Raw a; REQUIRE(a.Connect(17260, 2)); REQUIRE(a.Service());
    SleepMs(800); a.s.Drain();
    C2Raw b; REQUIRE(b.Connect(17260, 3)); b.s.SendTo("127.0.0.1", b.ses, F_DefService(3, 2));
    std::set<unsigned> bFirst; bool bAllTsb = true, aAnyTsb = false; int aRecs = 0;
    int64_t end = NowMsT() + 1500;
    while (NowMsT() < end) {
        Dgram d;
        if (b.s.Recv(d, 10) && IsType(d, T_CAT062)) {
            std::vector<ast::TrackRec> r; REQUIRE(Dec(d, r));
            for (size_t k = 0; k < r.size(); ++k) if (bFirst.insert(r[k].trackNo).second) { if (!r[k].tsb) bAllTsb = false; }
        }
        if (a.s.Recv(d, 10) && IsType(d, T_CAT062)) {
            std::vector<ast::TrackRec> r; REQUIRE(Dec(d, r));
            for (size_t k = 0; k < r.size(); ++k) { ++aRecs; if (r[k].tsb) aAnyTsb = true; }
        }
    }
    CHECK_EQ(bFirst.size(), (size_t)5);                         // phien moi nhan du moi quy dao
    CHECK(bAllTsb);                                             // lan dau moi quy dao deu co TSB
    CHECK(aRecs > 0); CHECK(!aAnyTsb);                          // phien cu chi nhan UPD
}

TEST(SRV_15_values_within_lsb, "SRV-15") {
    Fx fx(17280, 20.0);
    std::vector<LinkTrack> in;
    { LinkTrack t = Trk(1, 0.0, 0.0); in.push_back(t); }                                        // khong alt/vel/tq
    { LinkTrack t = Trk(2, 90.0, -180.0); t.hasAlt = true; t.altM = -65000; t.hasVel = true; t.speedMs = 6553.5; t.headingDeg = 359.99; t.type = 15; t.hasTq = true; t.tq = 255; in.push_back(t); }
    { LinkTrack t = Trk(3, -90.0, 179.9999); t.hasAlt = true; t.altM = 65000; t.hasVel = true; t.speedMs = 0.04; t.headingDeg = 0; in.push_back(t); }
    { LinkTrack t = Trk(4095, -33.8688, -151.2093); t.hasAlt = true; t.altM = 1.0; t.hasVel = true; t.speedMs = 123.456; t.headingDeg = 180.0; t.type = 1; in.push_back(t); }
    { LinkTrack t = Trk(100, 21.02851234, 105.85421234); t.hasAlt = true; t.altM = 9999.9; t.hasVel = true; t.speedMs = 0.05; t.headingDeg = 0.0027; in.push_back(t); }
    for (size_t i = 0; i < in.size(); ++i) REQUIRE(fx.store.Upsert(in[i]));
    REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17280, 2)); REQUIRE(c.Service());
    std::map<unsigned, ast::TrackRec> got; int64_t end = NowMsT() + 1500;
    while (NowMsT() < end && got.size() < in.size()) {
        Dgram d; if (!c.s.Recv(d, 100) || !IsType(d, T_CAT062)) continue;
        std::vector<ast::TrackRec> r; REQUIRE(Dec(d, r));
        for (size_t k = 0; k < r.size(); ++k) got[r[k].trackNo] = r[k];
    }
    REQUIRE(got.size() == in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        const LinkTrack& t = in[i]; const ast::TrackRec& r = got[t.tn];
        CHECK_NEAR(r.latDeg, t.latDeg, LSB_DEG / 2 + 1e-9); CHECK_NEAR(r.lonDeg, t.lonDeg, LSB_DEG / 2 + 1e-9);
        CHECK_EQ(r.hasAlt, t.hasAlt); CHECK_EQ(r.hasVel, t.hasVel); CHECK_EQ(r.hasTq, t.hasTq);
        if (t.hasAlt) CHECK_NEAR(r.altM, t.altM, 1.0 + 1e-9);                                    // LSB 2 m
        if (t.hasVel) { CHECK_NEAR(r.speedMs, t.speedMs, 0.05 + 1e-9);                           // LSB 0.1 m/s
            double dh = std::fabs(r.headingDeg - t.headingDeg); if (dh > 180) dh = 360 - dh;
            CHECK(dh <= 360.0 / 65536.0 / 2 + 1e-9); }                                           // LSB 360/2^16
        if (t.hasTq) CHECK_EQ((int)r.tq, (int)t.tq);
        CHECK(r.hasStatus); CHECK(r.sim); CHECK_EQ((int)r.tgtType, (int)(t.type & 0x0F));
        CHECK_EQ((int)r.sac, 7); CHECK_EQ((int)r.sic, 0x15);
    }
}

TEST(SRV_16_garbage_packets, "SRV-16") {
    Fx fx(17300, 10.0); fx.store.Upsert(TrkA()); REQUIRE(fx.Start());
    C2Raw good; REQUIRE(good.Connect(17300, 2)); REQUIRE(good.Service());
    std::vector<Bytes> junk;
    junk.push_back(Bytes()); junk.push_back(Hex("FF")); junk.push_back(Hex("3D")); junk.push_back(Hex("3D 00 03"));
    junk.push_back(Hex("3D 00 FF A8 11 02 00 00 01"));          // LEN lon hon thuc te
    junk.push_back(Hex("3D 00 09 A8 11 02"));                   // cut
    junk.push_back(Hex("3D 00 09 FF FF FF FF FF FF"));          // FSPEC hong
    junk.push_back(Hex("3D 00 09 A8 99 02 00 00 01"));          // type la
    junk.push_back(Hex("3D 00 0A AC 21 02 00 00 01"));          // DEF_SERVICE thieu SID
    junk.push_back(Hex("3E 00 05 00 00")); junk.push_back(Hex("00 00 00 00 00 00 00 00"));
    Bytes rnd(1400); srand(12345); for (size_t i = 0; i < rnd.size(); ++i) rnd[i] = (uint8_t)(rand() & 0xFF); junk.push_back(rnd);
    junk.push_back(Bytes(65000, 0x3D));
    RawSock s; REQUIRE(s.Open());
    for (size_t i = 0; i < junk.size(); ++i) { s.SendTo("127.0.0.1", 17300, junk[i]); good.s.SendTo("127.0.0.1", good.ses, junk[i]); }
    SleepMs(200);
    CHECK(fx.srv.IsRunning());
    CHECK(fx.srv.Stats().rxBad >= 1);
    C2Raw c2; CHECK(c2.Connect(17300, 3));                      // van phuc vu binh thuong
    Dgram d; CHECK(good.Service() || RecvType(good.s, T_CAT062, 800, d));   // phien cu van song
    CHECK_EQ(fx.srv.SessionCount(), (size_t)2);
}

TEST(SRV_17_closed_client_icmp, "SRV-17") {
    Fx fx(17320, 20.0); fx.store.Upsert(TrkA()); REQUIRE(fx.Start());
    C2Raw a, b; REQUIRE(a.Connect(17320, 2)); REQUIRE(b.Connect(17320, 3)); REQUIRE(a.Service()); REQUIRE(b.Service());
    a.s.Close();                                                // client dong dot ngot -> ICMP port-unreachable (10054)
    SleepMs(700);
    uint64_t blocks0 = fx.srv.Stats().tx062Blocks; b.s.Drain();
    SleepMs(1200);
    CHECK(fx.srv.Stats().tx062Blocks > blocks0 + 2);            // server van gui cho phien con lai
    int n = 0; Dgram d; while (b.s.Recv(d, 50)) if (IsType(d, T_CAT062)) ++n;
    CHECK(n >= 3); CHECK(fx.srv.IsRunning());
    C2Raw a2; CHECK(a2.Connect(17320, 2));                      // (UID, IP) cu van lam moi duoc
    CHECK_EQ(a2.ack.port, a.ack.port);
}

TEST(SRV_18_source_concurrency_consistency, "SRV-18") {
    Fx fx(17340, 20.0); REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17340, 2)); REQUIRE(c.Service());
    std::atomic<bool> stop(false);
    std::thread mut([&]() {
        unsigned seed = 7; int64_t end = NowMsT() + 1800; int i = 0;
        while (NowMsT() < end) {
            seed = seed * 1103515245u + 12345u; unsigned tn = 1 + (seed >> 8) % 60;
            if ((seed >> 4) % 3 == 0) fx.store.Remove((uint16_t)tn); else fx.store.Upsert(Trk(tn, 10 + (i++ % 100) * 0.01, 100));
            SleepMs(1);
        }
        stop = true;
    });
    std::map<unsigned, double> view; int64_t quiet = 0;
    for (;;) {
        Dgram d;
        if (c.s.Recv(d, 20) && IsType(d, T_CAT062)) {
            std::vector<ast::TrackRec> r; REQUIRE(Dec(d, r));
            for (size_t k = 0; k < r.size(); ++k) { CHECK(r[k].trackNo >= 1 && r[k].trackNo <= 60); if (r[k].tse) view.erase(r[k].trackNo); else view[r[k].trackNo] = r[k].latDeg; }
        }
        if (stop && !quiet) quiet = NowMsT();
        if (quiet && NowMsT() - quiet > 1200) break;
    }
    mut.join();
    std::vector<LinkTrack> st = fx.store.Snapshot();
    CHECK_EQ(view.size(), st.size());                           // cuoi cung bo nhin cua client == nguon
    for (size_t i = 0; i < st.size(); ++i) {
        std::map<unsigned, double>::iterator it = view.find(st[i].tn);
        if (it == view.end()) ReportFail("thieu TN " + std::to_string(st[i].tn), __FILE__, __LINE__);
        else CHECK_NEAR(it->second, st[i].latDeg, 2 * LSB_DEG);
    }
}

TEST(SRV_19_spoofed_source_ignored, "SRV-19") {
    Fx fx(17360); REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17360, 2));
    RawSock sp; REQUIRE(sp.Open("127.0.0.2"));
    sp.SendTo("127.0.0.1", c.ses, F_DefService(2, 2));          // goi vao cong phien tu IP la
    sp.SendTo("127.0.0.1", c.ses, F_ReqDisconn(2));
    sp.SendTo("127.0.0.1", c.ses, F_TerService(2, 2));
    Dgram d; CHECK(!sp.Recv(d, 400));
    CHECK_EQ(fx.srv.SessionCount(), (size_t)1);
    std::vector<PurSessionInfo> s = fx.srv.Sessions(); REQUIRE(s.size() == 1);
    CHECK_STR(s[0].clientIp, "127.0.0.1"); CHECK(!s[0].serviceOpen);
}

TEST(SRV_20_packet_and_event_log, "SRV-20") {
    Fx fx(17380); REQUIRE(fx.Start());
    C2Raw c; REQUIRE(c.Connect(17380, 2));
    std::vector<PacketRec> p = fx.pk.Snapshot();
    bool rx = false, tx = false;
    for (size_t i = 0; i < p.size(); ++i) {
        if (!p[i].tx && p[i].data.size() == 9 && p[i].data[4] == 0x11 && p[i].port == c.s.Port()) rx = true;
        if (p[i].tx && MsgType(p[i].data) == T_ACK_CONNECT && p[i].port == c.s.Port()) tx = true;
    }
    CHECK(rx); CHECK(tx);
    CHECK(fx.ev.Size() >= 1);
    PurStats st = fx.srv.Stats(); CHECK(st.rxPackets >= 1); CHECK(st.txPackets >= 1);
}
