// TestsClient.cpp - C2Client doi chung voi "radar gia" dung UDP tho + byte cung.
// Cong dung: 17500..17799.
#include "RawNet.h"
#include "link/C2Client.h"
#include <atomic>

using namespace lnk;

namespace {

const double LSB_DEG = 180.0 / 8388608.0;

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
bool RecvType(RawSock& s, unsigned t, int ms, Dgram& out) { return RecvUntil(s, [t](const Dgram& d) { return MsgType(d.data) == t; }, ms, out); }

// Radar gia: cong yeu cau base, cong phien base+1 (SAC=7, SIC=0x15).
struct FakeRadar {
    RawSock req, ses; uint16_t base;
    FakeRadar() : base(0) {}
    bool Open(uint16_t b) { base = b; return req.Open("127.0.0.1", b) && ses.Open("127.0.0.1", b + 1); }
    void CloseAll() { req.Close(); ses.Close(); }
    bool WaitReq(Dgram& d, int ms) { return RecvType(req, T_REQ_CONNECT, ms, d); }
    // Bat tay day du: REQ -> ACK_CONNECT -> DEF_SERVICE -> ACK_SERVICE. Tra ve cong client.
    bool Handshake(uint16_t& clientPort, bool service = true, int ms = 3000) {
        Dgram d; if (!WaitReq(d, ms)) return false;
        clientPort = d.port;
        ses.SendTo("127.0.0.1", clientPort, F_AckConnect(7, 0x15));
        if (!service) return true;
        Dgram s; if (!RecvType(ses, T_DEF_SERVICE, ms, s)) return false;
        return ses.SendTo("127.0.0.1", clientPort, F_AckService(7, 0x15, 2));
    }
    void Send(uint16_t clientPort, const Bytes& b) { ses.SendTo("127.0.0.1", clientPort, b); }
};

struct CFx {
    TrackTable table; EventLog ev; PacketLog pk; C2Client cl; ClientConfig cfg;
    CFx(uint16_t radarBase, double scale = 1.0, int linkId = 1) { cfg.radarPort = radarBase; cfg.timeScale = scale; cfg.linkId = linkId; cfg.uid = 2; cfg.syncBurst = 0; }   // syncBurst=0: cac test CLI cu dem REQ chinh xac; burst duoc test rieng (TestsClockNet)
    bool Start() { return cl.Start(cfg, &table, &ev, &pk); }
    bool Streaming(int ms = 1000) { return WaitFor([this]() { return cl.State() == LINK_STREAMING; }, ms); }
};

Bytes BlockA() { return Block062(REC_A_NEW); }
Bytes BlockB() { return Block062(REC_B_NEW); }

} // namespace

TEST(CLI_01_handshake_bytes_and_ports, "CLI-01") {
    FakeRadar r; REQUIRE(r.Open(17500)); CFx f(17500); REQUIRE(f.Start());
    Dgram d; REQUIRE(r.WaitReq(d, 1000));
    REQUIRE(d.data.size() == 9);
    CHECK_STR(ToHex(Bytes(d.data.begin(), d.data.begin() + 6)), "3D 00 09 A8 11 02");           // REQ_CONNECT uid=2 toi cong yeu cau
    CHECK((d.data[6] << 16 | d.data[7] << 8 | d.data[8]) < 128 * 86400);
    CHECK_EQ(f.cl.State(), LINK_CONNECTING); CHECK_EQ(f.cl.RemotePort(), 17500);
    r.ses.SendTo("127.0.0.1", d.port, F_AckConnect(7, 0x15));                                   // ACK tu cong phien
    Dgram s; REQUIRE(RecvType(r.ses, T_DEF_SERVICE, 1000, s));                                  // tu DEF_SERVICE toi CONG PHIEN
    CHECK_EQ(s.port, d.port); REQUIRE(s.data.size() == 10);
    CHECK_STR(ToHex(Bytes(s.data.begin(), s.data.begin() + 6)), "3D 00 0A AC 21 02");
    CHECK_EQ((int)s.data[9], 2);
    Dgram x; CHECK(!RecvType(r.req, T_DEF_SERVICE, 200, x));
    CHECK(WaitFor([&]() { return f.cl.State() == LINK_SESSION; }, 500));
    CHECK_EQ(f.cl.RemotePort(), 17501); CHECK_EQ((int)f.cl.RadarSac(), 7); CHECK_EQ((int)f.cl.RadarSic(), 0x15);
    r.ses.SendTo("127.0.0.1", d.port, F_AckService(7, 0x15, 2));
    CHECK(f.Streaming(500));
}

TEST(CLI_02_local_port_auto_fixed, "CLI-02") {
    FakeRadar r; REQUIRE(r.Open(17520));
    { CFx f(17520); REQUIRE(f.Start()); Dgram d; REQUIRE(r.WaitReq(d, 1000));
      CHECK(f.cl.LocalPort() != 0); CHECK_EQ(f.cl.LocalPort(), d.port); }                       // port 0 -> he thong cap
    CFx a(17520); a.cfg.localPort = 17559; REQUIRE(a.Start());
    Dgram d; REQUIRE(r.WaitReq(d, 1000));
    CHECK_EQ(d.port, 17559); CHECK_EQ(a.cl.LocalPort(), 17559);                                 // port co dinh
    CFx b(17520); b.cfg.localPort = 17559; CHECK(!b.Start());                                   // trung port -> that bai
    a.cl.Abort(); CHECK(!a.cl.IsRunning());
    CFx c(17520); c.cfg.localPort = 17559; CHECK(c.Start());                                    // da nha port
}

TEST(CLI_03_rx_cat062_values_new_upd_del, "CLI-03") {
    FakeRadar r; REQUIRE(r.Open(17540)); CFx f(17540); REQUIRE(f.Start());
    uint16_t cp = 0; REQUIRE(r.Handshake(cp)); REQUIRE(f.Streaming());
    r.Send(cp, Block062(std::string(REC_A_NEW) + " " + REC_B_NEW));
    REQUIRE(WaitFor([&]() { return f.table.Size() == 2; }, 1000));
    std::vector<HubTrack> v = f.table.Snapshot(); REQUIRE(v.size() == 2);
    const HubTrack& a = v[0]; const HubTrack& b = v[1];
    CHECK_EQ(a.linkId, 1); CHECK_EQ(a.t.tn, 291); CHECK_EQ((int)a.sac, 1); CHECK_EQ((int)a.sic, 1);
    CHECK_NEAR(a.t.latDeg, 21.0285, LSB_DEG / 2 + 1e-9); CHECK_NEAR(a.t.lonDeg, 105.8542, LSB_DEG / 2 + 1e-9);
    CHECK(a.t.hasAlt); CHECK_NEAR(a.t.altM, 3000, 1e-9); CHECK(a.t.hasVel); CHECK_NEAR(a.t.speedMs, 250.0, 1e-9);
    CHECK_NEAR(a.t.headingDeg, 90.0, 1e-9); CHECK_EQ((int)a.t.type, 3); CHECK(a.t.hasTq); CHECK_EQ((int)a.t.tq, 7);
    CHECK_EQ(b.t.tn, 4095); CHECK_NEAR(b.t.latDeg, -33.8688, LSB_DEG / 2 + 1e-9); CHECK_NEAR(b.t.lonDeg, -151.2093, LSB_DEG / 2 + 1e-9);
    CHECK_NEAR(b.t.altM, -100, 1e-9); CHECK_NEAR(b.t.speedMs, 0, 1e-9); CHECK_NEAR(b.t.headingDeg, 270.0, 1e-9);
    // UPD: doi vi do thanh 22.0 (byte 0F A4 FA)
    std::string upd = REC_A_UPD; upd.replace(upd.find("0E F4 1F"), 8, "0F A4 FA");
    r.Send(cp, Block062(upd));
    CHECK(WaitFor([&]() { std::vector<HubTrack> w = f.table.SnapshotLink(1); return w.size() == 2 && std::fabs(w[0].t.latDeg - 22.0) < 2 * LSB_DEG; }, 1000));
    r.Send(cp, BlockB()); r.Send(cp, BlockB());                                                 // trung goi -> khong nhan doi
    SleepMs(150); CHECK_EQ(f.table.Size(), (size_t)2);
    r.Send(cp, Block062Term(291));                                                              // TSE 3 octet -> xoa
    CHECK(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    CHECK_EQ(f.table.Snapshot()[0].t.tn, 4095);
    r.Send(cp, Block062Term(291));                                                              // huy lai quy dao da xoa -> bo qua
    SleepMs(100); CHECK_EQ(f.table.Size(), (size_t)1); CHECK_EQ(f.cl.State(), LINK_STREAMING);
    CHECK(f.cl.Stats().rx062Records >= 4);
}

TEST(CLI_04_spoof_ip_and_port_ignored, "CLI-04") {
    FakeRadar r; REQUIRE(r.Open(17560)); CFx f(17560); REQUIRE(f.Start());
    Dgram d; REQUIRE(r.WaitReq(d, 1000)); uint16_t cp = d.port;
    RawSock rogue, otherIp;
    REQUIRE(rogue.Open("127.0.0.1", 17590)); REQUIRE(otherIp.Open("127.0.0.2", 17561));         // otherIp: dung cong phien nhung SAI IP
    rogue.SendTo("127.0.0.1", cp, F_AckConnect(9, 9));                                          // ACK tu cong la
    otherIp.SendTo("127.0.0.1", cp, F_AckConnect(9, 9));                                        // ACK tu IP la
    SleepMs(300);
    CHECK_EQ(f.cl.State(), LINK_CONNECTING); CHECK_EQ(f.cl.RemotePort(), 17560);
    Dgram x; CHECK(!RecvType(r.ses, T_DEF_SERVICE, 100, x)); CHECK(!RecvType(rogue, T_DEF_SERVICE, 50, x));
    r.ses.SendTo("127.0.0.1", cp, F_AckConnect(7, 0x15));
    Dgram s; REQUIRE(RecvType(r.ses, T_DEF_SERVICE, 1000, s));
    r.ses.SendTo("127.0.0.1", cp, F_AckService(7, 0x15, 2));
    REQUIRE(f.Streaming()); CHECK_EQ((int)f.cl.RadarSac(), 7);
    Bytes forged = Block062("B9 91 41 08 01 01 00 00 00 03 09 0E F4 1F 4B 46 2B 05 DC 09 C4 40 00 29 A1 61 26 07");   // TN=777
    rogue.SendTo("127.0.0.1", cp, forged);                                                      // cung IP, cong la
    otherIp.SendTo("127.0.0.1", cp, forged);                                                    // cong phien dung nhung IP la
    r.req.SendTo("127.0.0.1", cp, forged);                                                      // cong yeu cau (sau ACK chi nhan cong phien)
    otherIp.SendTo("127.0.0.1", cp, F_TerService(2, 2));
    rogue.SendTo("127.0.0.1", cp, F_AckDisconn(7, 0x15));
    SleepMs(300);
    CHECK_EQ(f.table.Size(), (size_t)0); CHECK_EQ(f.cl.State(), LINK_STREAMING);
    CHECK(f.cl.Stats().rxIgnored >= 5);
    r.Send(cp, BlockA()); CHECK(WaitFor([&]() { return f.table.Size() == 1; }, 1000));          // goi that van nhan
}

TEST(CLI_05_reject_and_retry_schedule, "CLI-05") {
    FakeRadar r; REQUIRE(r.Open(17580)); CFx f(17580, 200.0); REQUIRE(f.Start());               // 60s -> 0.3s, 300s -> 1.5s
    int64_t t[4]; Dgram d;
    for (int i = 0; i < 4; ++i) {
        REQUIRE(r.WaitReq(d, 3000)); t[i] = d.tMs;
        r.req.SendTo("127.0.0.1", d.port, F_RejConnect(7, 0x15, 1));                            // REJ tu cong yeu cau
        SleepMs(30);
        CHECK(f.cl.State() == LINK_CONNECTING);                                                 // bi tu choi -> khong thanh phien
    }
    Dgram x; CHECK(!RecvType(r.ses, T_DEF_SERVICE, 50, x));
    CHECK(t[1] - t[0] >= 150 && t[1] - t[0] <= 700);                                            // thu lai 1: 60s/200
    CHECK(t[2] - t[1] >= 150 && t[2] - t[1] <= 700);                                            // thu lai 2: 60s/200
    CHECK(t[3] - t[2] >= 1000 && t[3] - t[2] <= 2300);                                          // roi moi 300s/200
}

TEST(CLI_06_no_listener_then_radar_appears, "CLI-06") {
    CFx f(17600, 200.0); f.cfg.linkId = 4; REQUIRE(f.Start());                                  // chua co radar -> ICMP port-unreachable
    SleepMs(1000);
    CHECK(f.cl.IsRunning()); CHECK(f.cl.State() == LINK_CONNECTING);                            // socket khong chet vi 10054
    std::vector<int64_t> tx; std::vector<PacketRec> p = f.pk.Snapshot();
    for (size_t i = 0; i < p.size(); ++i) if (p[i].tx && p[i].data.size() > 4 && p[i].data[4] == 0x11 && p[i].port == 17600) tx.push_back(p[i].tMs);
    REQUIRE(tx.size() >= 3);
    CHECK(tx[1] - tx[0] >= 150 && tx[1] - tx[0] <= 700); CHECK(tx[2] - tx[1] >= 150 && tx[2] - tx[1] <= 700);
    FakeRadar r; REQUIRE(r.Open(17600));                                                        // radar len sau
    uint16_t cp = 0; CHECK(r.Handshake(cp, true, 3000));                                        // lan thu ke tiep (<=1.5s) thanh cong
    CHECK(f.Streaming(1000));
}

TEST(CLI_07_keepalive_period, "CLI-07") {
    FakeRadar r; REQUIRE(r.Open(17620)); CFx f(17620, 100.0); REQUIRE(f.Start());
    uint16_t cp = 0; REQUIRE(r.Handshake(cp)); REQUIRE(f.Streaming());
    std::vector<int64_t> ka; int64_t t0 = NowMsT(), lastSt = 0;
    while (NowMsT() - t0 < 3200) {
        if (NowMsT() - lastSt >= 400) { r.Send(cp, F_Status063(7, 0x15)); lastSt = NowMsT(); }  // CAT-063 giu phien (timeout 1.8s)
        Dgram d;
        if (r.ses.Recv(d, 20) && MsgType(d.data) == T_REQ_CONNECT) {
            CHECK_EQ(d.port, cp); REQUIRE(d.data.size() == 9); CHECK_EQ((int)d.data[5], 2); ka.push_back(d.tMs);
        }
    }
    REQUIRE(ka.size() >= 4 && ka.size() <= 7);                                                  // 60s/100 = 0.6s
    for (size_t i = 1; i < ka.size(); ++i) CHECK(ka[i] - ka[i - 1] >= 300 && ka[i] - ka[i - 1] <= 1000);
    Dgram x; CHECK(!RecvType(r.req, T_REQ_CONNECT, 50, x));                                     // keep-alive di cong phien, khong ve cong yeu cau
    CHECK_EQ(f.cl.State(), LINK_STREAMING); CHECK_EQ(f.cl.Stats().reconnects, (uint64_t)0);
    CHECK(f.cl.Stats().rx063 >= 5);
}

TEST(CLI_08_timeout_clears_only_own_tracks, "CLI-08") {
    TrackTable table; FakeRadar r1, r2; REQUIRE(r1.Open(17640)); REQUIRE(r2.Open(17660));
    C2Client c1, c2; ClientConfig k1, k2;
    k1.linkId = 1; k1.radarPort = 17640; k1.timeScale = 100; k2.linkId = 2; k2.radarPort = 17660; k2.timeScale = 100; k1.syncBurst = 0; k2.syncBurst = 0;
    REQUIRE(c1.Start(k1, &table)); REQUIRE(c2.Start(k2, &table));
    uint16_t p1 = 0, p2 = 0; REQUIRE(r1.Handshake(p1)); REQUIRE(r2.Handshake(p2));
    r1.Send(p1, BlockA()); r2.Send(p2, BlockA());                                               // cung TN=291 o 2 radar
    REQUIRE(WaitFor([&]() { return table.SizeLink(1) == 1 && table.SizeLink(2) == 1; }, 1000));
    int64_t t0 = NowMsT(), tClear = 0, lastSt = 0; bool reconnect = false;
    while (NowMsT() - t0 < 3000) {                                                              // r1 im lang, r2 van gui CAT-063
        if (NowMsT() - lastSt >= 400) { r2.Send(p2, F_Status063(7, 0x15)); lastSt = NowMsT(); }
        Dgram d; if (r1.req.Recv(d, 20) && MsgType(d.data) == T_REQ_CONNECT) reconnect = true;
        r2.ses.Recv(d, 0);
        if (!tClear && table.SizeLink(1) == 0) tClear = NowMsT();
    }
    REQUIRE(tClear != 0);
    CHECK(tClear - t0 >= 1200 && tClear - t0 <= 2700);                                          // 180s/100 = 1.8s mat lien lac
    CHECK_EQ(table.SizeLink(2), (size_t)1);                                                     // link 2 khong bi anh huong
    CHECK(c2.State() == LINK_STREAMING);
    CHECK(reconnect); CHECK(c1.Stats().reconnects >= 1);                                        // tu ket noi lai toi cong yeu cau
    CHECK(c1.State() != LINK_STREAMING);
}

TEST(CLI_09_graceful_stop_order, "CLI-09") {
    FakeRadar r; REQUIRE(r.Open(17680)); CFx f(17680, 1.0); REQUIRE(f.Start());
    uint16_t cp = 0; REQUIRE(r.Handshake(cp)); REQUIRE(f.Streaming());
    r.Send(cp, BlockA()); REQUIRE(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    std::vector<unsigned> seq; std::atomic<bool> done(false);
    std::thread resp([&]() {                                                                    // radar tra loi ACK trong luc Stop() dang chay
        int64_t end = NowMsT() + 5000;
        while (NowMsT() < end && !done) {
            Dgram d; if (!r.ses.Recv(d, 30)) continue;
            unsigned t = MsgType(d.data);
            if (t == T_TER_SERVICE) { seq.push_back(t); r.Send(cp, F_AckTerserv(7, 0x15, 2)); }
            else if (t == T_REQ_DISCONN) { seq.push_back(t); r.Send(cp, F_AckDisconn(7, 0x15)); done = true; }
        }
    });
    int64_t t0 = NowMsT(); f.cl.Stop(); int64_t el = NowMsT() - t0;
    done = true; resp.join();
    REQUIRE(seq.size() == 2);
    CHECK_EQ(seq[0], (unsigned)T_TER_SERVICE); CHECK_EQ(seq[1], (unsigned)T_REQ_DISCONN);       // TER_SERVICE roi moi REQ_DISCONN
    CHECK(el < 2000);                                                                           // co ACK -> khong cho het 10s
    CHECK(!f.cl.IsRunning()); CHECK_EQ(f.cl.State(), LINK_IDLE); CHECK_EQ(f.table.SizeLink(1), (size_t)0);
}

TEST(CLI_09b_stop_with_dead_radar_bounded, "CLI-09") {
    FakeRadar r; REQUIRE(r.Open(17700)); CFx f(17700, 20.0); REQUIRE(f.Start());                // 10s -> 0.5s moi buoc
    uint16_t cp = 0; REQUIRE(r.Handshake(cp)); REQUIRE(f.Streaming());
    r.Send(cp, BlockA()); REQUIRE(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    r.ses.Drain();
    int64_t t0 = NowMsT(); f.cl.Stop(); int64_t el = NowMsT() - t0;                             // radar im lang
    CHECK(el >= 700 && el <= 2600);                                                             // 2 buoc, moi buoc cho 10s/scale roi bo
    std::vector<unsigned> seq; Dgram d; while (r.ses.Recv(d, 50)) { unsigned t = MsgType(d.data); if (t == T_TER_SERVICE || t == T_REQ_DISCONN) seq.push_back(t); }
    REQUIRE(seq.size() >= 2); CHECK_EQ(seq[0], (unsigned)T_TER_SERVICE); CHECK_EQ(seq[1], (unsigned)T_REQ_DISCONN);
    CHECK(!f.cl.IsRunning()); CHECK_EQ(f.table.Size(), (size_t)0);
}

TEST(CLI_10_garbage_truncated_duplicate, "CLI-10") {
    FakeRadar r; REQUIRE(r.Open(17720)); CFx f(17720); REQUIRE(f.Start());
    uint16_t cp = 0; REQUIRE(r.Handshake(cp)); REQUIRE(f.Streaming());
    std::vector<Bytes> junk;
    junk.push_back(Bytes()); junk.push_back(Hex("3E")); junk.push_back(Hex("FF")); junk.push_back(Hex("3E 00 05 00 00"));
    junk.push_back(Hex("3E 00 FF B9 91 41 08 01 01 00 00 00 01 23"));                           // LEN > thuc te
    junk.push_back(Block062("B9 91 41 08 01 01 00 00 00 01 23 0E F4 1F 4B 46 2B"));            // ban ghi cut
    junk.push_back(Block062("FF FF FF FF FF FF FF"));                                           // FSPEC hong
    junk.push_back(Block062(std::string(REC_A_NEW) + " B9 91 41 08 01 01 00 00 00 0F"));       // ban ghi 1 dung + ban ghi 2 cut -> bo CA khoi
    junk.push_back(Hex("99 00 05 00 00")); junk.push_back(Hex("3F 00 05 F4 01")); junk.push_back(F_ReqConnect(2));
    junk.push_back(F_DefService(2, 2)); junk.push_back(F_AckService(7, 0x15, 9));
    Bytes rnd(1400); srand(99); for (size_t i = 0; i < rnd.size(); ++i) rnd[i] = (uint8_t)(rand() & 0xFF); junk.push_back(rnd);
    junk.push_back(Bytes(65000, 0x3E));
    for (size_t i = 0; i < junk.size(); ++i) r.Send(cp, junk[i]);
    SleepMs(300);
    CHECK(f.cl.IsRunning()); CHECK_EQ(f.cl.State(), LINK_STREAMING);
    CHECK_EQ(f.table.Size(), (size_t)0);                                                        // khoi loi bi bo het, khong nhan nua chung
    CHECK(f.cl.Stats().rxBad >= 1);
    r.Send(cp, BlockA());
    CHECK(WaitFor([&]() { return f.table.Size() == 1; }, 1000));                                // goi hop le sau do van nhan
    r.Send(cp, BlockA()); r.Send(cp, BlockA());
    SleepMs(100); CHECK_EQ(f.table.Size(), (size_t)1);
}

TEST(CLI_11_rej_service_and_duplicate_acks, "CLI-11") {
    FakeRadar r; REQUIRE(r.Open(17740)); CFx f(17740); REQUIRE(f.Start());
    uint16_t cp = 0; REQUIRE(r.Handshake(cp, false));
    Dgram s; REQUIRE(RecvType(r.ses, T_DEF_SERVICE, 1000, s));
    r.Send(cp, F_RejService(7, 0x15, 2, 1));                                                    // radar tu choi dich vu
    SleepMs(300);
    CHECK_EQ(f.cl.State(), LINK_SESSION); CHECK(f.cl.IsRunning());                              // van giu phien, chua co quy dao
    r.Send(cp, F_AckService(7, 0x15, 2)); REQUIRE(f.Streaming());
    r.Send(cp, BlockA()); REQUIRE(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    for (int i = 0; i < 3; ++i) { r.Send(cp, F_AckConnect(7, 0x15)); r.Send(cp, F_AckService(7, 0x15, 2)); }   // ACK trung
    SleepMs(200);
    CHECK_EQ(f.cl.State(), LINK_STREAMING); CHECK_EQ(f.table.Size(), (size_t)1); CHECK_EQ(f.cl.RemotePort(), 17741);
}

TEST(CLI_12_start_failures, "CLI-12") {
    TrackTable t; C2Client c; ClientConfig k; k.radarPort = 17760;
    CHECK(!c.Start(k, NULL));                                                                   // thieu bang quy dao
    k.radarIp = "1.2.3"; CHECK(!c.Start(k, &t));
    k.radarIp = "300.1.1.1"; CHECK(!c.Start(k, &t));
    k.radarIp = ""; CHECK(!c.Start(k, &t));
    k.radarIp = "127.0.0.1"; k.radarPort = 0; CHECK(!c.Start(k, &t));
    k.radarPort = 17760; k.bindIp = "256.0.0.1"; CHECK(!c.Start(k, &t));
    CHECK(!c.IsRunning()); CHECK_EQ(c.State(), LINK_IDLE);
    k.bindIp = ""; REQUIRE(c.Start(k, &t)); CHECK(c.IsRunning());
    C2Client c2; CHECK(c2.Start(k, &t)); CHECK(c2.LocalPort() != c.LocalPort()); c2.Abort();   // 2 client = 2 socket rieng
    CHECK(!c.Start(k, &t));                                                                     // Start lan 2 khi dang chay -> false
    c.Abort(); CHECK(!c.IsRunning());
}

TEST(CLI_13_packet_and_event_log, "CLI-13") {
    FakeRadar r; REQUIRE(r.Open(17780)); CFx f(17780, 1.0, 5); REQUIRE(f.Start());
    uint16_t cp = 0; REQUIRE(r.Handshake(cp)); REQUIRE(f.Streaming());
    r.Send(cp, BlockA()); REQUIRE(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    bool txReq = false, txDef = false, rxAck = false, rx062 = false;
    std::vector<PacketRec> p = f.pk.Snapshot();
    for (size_t i = 0; i < p.size(); ++i) {
        CHECK_EQ(p[i].linkId, 5);
        if (p[i].tx && p[i].port == 17780 && p[i].data.size() == 9 && p[i].data[4] == 0x11) txReq = true;
        if (p[i].tx && p[i].port == 17781 && MsgType(p[i].data) == T_DEF_SERVICE) txDef = true;
        if (!p[i].tx && p[i].port == 17781 && MsgType(p[i].data) == T_ACK_CONNECT) rxAck = true;
        if (!p[i].tx && MsgType(p[i].data) == T_CAT062) rx062 = true;
    }
    CHECK(txReq); CHECK(txDef); CHECK(rxAck); CHECK(rx062);
    std::vector<LinkEvent> e = f.ev.Snapshot(); REQUIRE(!e.empty()); CHECK_EQ(e[0].linkId, 5);
}

TEST(CLI_14_radar_vanishes_icmp_and_returns, "CLI-14") {
    FakeRadar* r = new FakeRadar; REQUIRE(r->Open(17800)); CFx f(17800, 200.0); REQUIRE(f.Start());
    uint16_t cp = 0; REQUIRE(r->Handshake(cp)); REQUIRE(f.Streaming());
    r->Send(cp, BlockA()); REQUIRE(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    r->CloseAll(); delete r;                                                                    // radar bien mat: moi goi gui di nhan ICMP 10054
    CHECK(WaitFor([&]() { return f.table.Size() == 0; }, 2500));                                // mat 180s/200 -> xoa track
    CHECK(f.cl.IsRunning());
    uint64_t tx0 = f.cl.Stats().txPackets; SleepMs(500);
    CHECK(f.cl.Stats().txPackets > tx0);                                                        // van tiep tuc thu ket noi
    FakeRadar r2; REQUIRE(r2.Open(17800));
    uint16_t cp2 = 0; CHECK(r2.Handshake(cp2, true, 3000));                                     // radar song lai -> tu noi lai
    CHECK(f.Streaming(1000));
}
