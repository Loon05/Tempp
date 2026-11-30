// TestsClockNet.cpp - dong bo gio tren loopback that: PurServer gui gio local radar, C2Client/C2Hub hieu chinh. Dac ta: docs\SPEC.md muc 8.
// Cong dung: 18600..18999 (radar gia 18600.., may chu 18800.., hub 18900..). Dong ho radar/C2 deu la RunClock (chay thuc, lech dat truoc).
#include "ClockUtil.h"
#include "link/C2Hub.h"
#include "link/PurServer.h"
#include "ast/Cat062.h"
#include <ctime>

using namespace clk;
using namespace lnk;

namespace {

LinkTrack TrkAt(unsigned tn, double lat, double lon) { LinkTrack t; t.tn = (uint16_t)tn; t.latDeg = lat; t.lonDeg = lon; return t; }
LinkTrack TrkA() { LinkTrack t = TrkAt(291, 21.0285, 105.8542); t.hasAlt = true; t.altM = 3000; t.hasVel = true; t.speedMs = 250.0; t.headingDeg = 90; t.type = 3; t.hasTq = true; t.tq = 7; return t; }
LinkTrack TrkB() { LinkTrack t = TrkAt(4095, -33.8688, -151.2093); t.hasAlt = true; t.altM = -100; t.hasVel = true; t.speedMs = 0; t.headingDeg = 270; t.hasTq = true; return t; }

bool IsType(const Dgram& d, unsigned t) { return MsgType(d.data) == t; }
bool RecvUntil(RawSock& s, const std::function<bool(const Dgram&)>& pred, int ms, Dgram& out) {
    int64_t end = NowMsT() + ms;
    for (;;) {
        int64_t left = end - NowMsT(); if (left < 0) left = 0;
        Dgram d; if (!s.Recv(d, (int)left)) return false;
        if (pred(d)) { out = d; return true; }
        if (NowMsT() >= end) return false;
    }
}
bool RecvType(RawSock& s, unsigned t, int ms, Dgram& out) { return RecvUntil(s, [t](const Dgram& d) { return IsType(d, t); }, ms, out); }
bool IsTse291(const Dgram& d) { return d.data.size() == 16 && d.data[0] == 0x3E && d.data[11] == 0x01 && d.data[12] == 0x23; }
uint32_t Tod(const IClock& c) { int64_t t = c.Now().wallTicks % TICKS_PER_DAY; if (t < 0) t += TICKS_PER_DAY; return (uint32_t)t; }

struct RFx {                                                       // PurServer that + nguon quy dao
    TrackStore store; EventLog ev; PacketLog pk; PurServer srv; PurConfig cfg;
    RFx(uint16_t base, double scale, IClock* ck) { cfg.requestPort = base; cfg.sac = 0x07; cfg.sic = 0x15; cfg.timeScale = scale; cfg.clock = ck; }
    bool Start() { return srv.Start(cfg, &store, &ev, &pk); }
};
struct Raw {                                                       // C2 tho: ket noi + dich vu
    RawSock s; uint16_t ses; Dgram ack; Raw() : ses(0) {}
    bool Connect(uint16_t base, unsigned uid = 2) {
        if (!s.Open("127.0.0.1")) return false;
        s.SendTo("127.0.0.1", base, F_ReqConnect(uid));
        if (!RecvType(s, T_ACK_CONNECT, 1000, ack)) return false; ses = ack.port; return true;
    }
    bool Service(unsigned uid = 2) { s.SendTo("127.0.0.1", ses, F_DefService(uid, 2)); Dgram d; return RecvType(s, T_ACK_SERVICE, 1000, d); }
};

struct CFx {                                                       // C2Client + TimedRadar
    // THU TU KHAI BAO LA HOP DONG VONG DOI: IClock* trong ClientConfig/TimedRadar chi la con tro muon, thread cua cl/tr goi Now() tren no
    // cho den khi cl/tr dung han. Dong ho PHAI khai bao TRUOC cl/tr (bi huy SAU). Truoc day center/radar khai bao sau cl/tr => bi huy
    // TRUOC trong khi thread cua cl con chay => goi ao thuan tuy (R6025) -> abort (NET_12: keep-alive 60 s/100 = 0.6 s trung luc huy).
    RunClock center, radar;
    TrackTable table; C2Client cl; ClientConfig cfg; TimedRadar tr;
    ~CFx() { cl.Abort(); tr.Close(); }                             // dung han moi thread truoc khi bat ky thanh vien nao bi huy
    CFx(uint16_t base, double scale, double radarOffMs, int burst = 3)
        : center(HmsTicks(10, 0, 0)), radar(HmsTicks(10, 0, 0) + TicksOfMs(radarOffMs)) {
        cfg.radarPort = base; cfg.timeScale = scale; cfg.uid = 2; cfg.linkId = 1; cfg.clock = &center; cfg.syncBurst = burst;
    }
    bool Start() { if (!tr.Open(cfg.radarPort, &radar)) return false; return cl.Start(cfg, &table); }
    bool WaitSamples(int n, int ms = 3000) { return WaitFor([&]() { return cl.Sync().twoWaySamples >= (uint64_t)n; }, ms); }
    bool Streaming(int ms = 2000) { return WaitFor([&]() { return cl.State() == LINK_STREAMING; }, ms); }
};

} // namespace

// ---- CLK-01: dong ho he thong ----
TEST(NET_01_system_clock, "CLK-01") {
    IClock& c = SystemClock();
    Stamp a = c.Now(); SleepMs(60); Stamp b = c.Now();
    CHECK(b.monoUs - a.monoUs >= 50000 && b.monoUs - a.monoUs < 300000);
    CHECK_NEAR((double)(b.wallTicks - a.wallTicks), (b.monoUs - a.monoUs) * 128.0 / 1e6, 3.0);     // gio tuong chay cung nhip monotonic
    std::time_t tt = std::time(NULL); std::tm lt; localtime_s(&lt, &tt);                             // gio dia phuong (khong phai UTC)
    double localMs = ((lt.tm_hour * 60.0 + lt.tm_min) * 60.0 + lt.tm_sec) * 1000.0;
    double sysMs = (double)(b.wallTicks % TICKS_PER_DAY) * MS_PER_TICK;
    double d = std::fabs(Wrap12(sysMs - localMs));
    CHECK(d < 1500);
}

// ---- TIM-SRV: radar dong dau gio LOCAL cua may radar ----
TEST(NET_02_server_stamps_ack_and_records, "CLK-11") {
    FixedClock ck(3 * TICKS_PER_DAY + 0x123456, 1000000000LL);                                      // gio radar co dinh 0x123456 (ngay thu 3)
    RFx fx(18800, 10.0, &ck);
    LinkTrack a = TrkA(); a.hasTime = true; a.time128 = 0x00ABCD;                                   // gio tinh vi tri cua nguon
    fx.store.Upsert(a); fx.store.Upsert(TrkB());                                                    // B: khong co gio -> server dong dau
    REQUIRE(fx.Start());
    Raw c; REQUIRE(c.Connect(18800)); REQUIRE(c.ack.data.size() == 11);
    CHECK_STR(ToHex(Bytes(c.ack.data.begin() + 7, c.ack.data.begin() + 10)), "12 34 56");           // I061/time cua ACK = dong ho radar
    REQUIRE(c.Service());
    Dgram d; REQUIRE(RecvType(c.s, T_CAT062, 1500, d));
    std::vector<ast::TrackRec> r; REQUIRE(ast::Decode062(&d.data[0], d.data.size(), r) == ast::DS_OK); REQUIRE(r.size() == 2);
    for (size_t i = 0; i < r.size(); ++i) {
        if (r[i].trackNo == 291) CHECK_EQ(r[i].time128, (uint32_t)0x00ABCD);                        // giu nguyen gio tinh vi tri
        else { CHECK_EQ(r[i].trackNo, 4095); CHECK_EQ(r[i].time128, (uint32_t)0x123456); }          // chua co gio: dong dau luc gui
    }
}
TEST(NET_03_session_port_keepalive_is_acked, "CLK-11") {                                            // thay doi SRV-06: REQ_CONNECT tren cong phien cung nhan ACK_CONNECT (de lam mau 2 chieu)
    FixedClock ck(0x222222, 5000000);
    RFx fx(18820, 10.0, &ck); REQUIRE(fx.Start());
    Raw c; REQUIRE(c.Connect(18820)); c.s.Drain();
    c.s.SendTo("127.0.0.1", c.ses, F_ReqConnect(2));
    Dgram d; REQUIRE(RecvType(c.s, T_ACK_CONNECT, 500, d));
    CHECK_EQ(d.port, c.ses); CHECK_STR(ToHex(Bytes(d.data.begin() + 7, d.data.begin() + 10)), "22 22 22");
    CHECK_EQ(fx.srv.SessionCount(), (size_t)1);
}
TEST(NET_04_tse_sent_twice_distinct_blocks, "CLK-12") {                                             // TSE gui 2 lan (2 khoi khac nhau o gio), cach 1 s/scale
    RunClock rc(HmsTicks(9, 0, 0)); RFx fx(18840, 5.0, &rc);
    fx.store.Upsert(TrkA()); REQUIRE(fx.Start());
    Raw c; REQUIRE(c.Connect(18840)); REQUIRE(c.Service());
    Dgram d; REQUIRE(RecvType(c.s, T_CAT062, 1500, d));
    REQUIRE(fx.store.Remove(291));
    std::vector<Dgram> tse; int64_t end = NowMsT() + 1500;
    while (NowMsT() < end) { Dgram x; if (c.s.Recv(x, 50) && IsType(x, T_CAT062) && IsTse291(x)) tse.push_back(x); }
    REQUIRE(tse.size() == 2);                                                                       // dung 2 lan
    uint32_t t1 = (tse[0].data[8] << 16) | (tse[0].data[9] << 8) | tse[0].data[10], t2 = (tse[1].data[8] << 16) | (tse[1].data[9] << 8) | tse[1].data[10];
    CHECK(tse[0].data != tse[1].data);                                                              // 2 khoi khac nhau
    CHECK(t2 > t1 && t2 - t1 < 128);                                                                // khoi sau muon hon (~0.2 s = 26 tick), cung la gio luc gui
    CHECK_EQ(tse[0].data[13], (uint8_t)0xA1); CHECK_EQ(tse[1].data[13], (uint8_t)0xA1);            // Track Status 3 octet nhu cu
    CHECK(tse[1].tMs - tse[0].tMs >= 100 && tse[1].tMs - tse[0].tMs <= 600);
}
TEST(NET_05_second_tse_cancelled_when_track_reupserted, "CLK-12") {
    RunClock rc(HmsTicks(9, 0, 0)); RFx fx(18860, 5.0, &rc);
    fx.store.Upsert(TrkA()); REQUIRE(fx.Start());
    Raw c; REQUIRE(c.Connect(18860)); REQUIRE(c.Service());
    Dgram d; REQUIRE(RecvType(c.s, T_CAT062, 1500, d));
    REQUIRE(fx.store.Remove(291));
    REQUIRE(RecvUntil(c.s, [](const Dgram& x) { return IsType(x, T_CAT062) && IsTse291(x); }, 1500, d));
    REQUIRE(fx.store.Upsert(TrkA()));                                                               // quy dao quay lai truoc khi TSE lap duoc gui (~200 ms)
    int tse = 0, newRec = 0; int64_t end = NowMsT() + 1200;
    while (NowMsT() < end) {
        Dgram x; if (!c.s.Recv(x, 50) || !IsType(x, T_CAT062)) continue;
        if (IsTse291(x)) { ++tse; continue; }
        std::vector<ast::TrackRec> r; if (ast::Decode062(&x.data[0], x.data.size(), r) == ast::DS_OK)
            for (size_t i = 0; i < r.size(); ++i) if (r[i].trackNo == 291 && r[i].tsb) ++newRec;
    }
    CHECK_EQ(tse, 0);                                                                               // TSE lap bi huy: khong giet quy dao vua song lai
    CHECK(newRec >= 1);                                                                             // quy dao quay lai gui NEW (TSB)
}

// ---- TIM-CLI: C2Client ----
TEST(NET_06_client_sync_burst_and_twoway_offset, "CLK-11") {
    CFx f(18600, 10.0, 5000.0, 3);                                                                  // radar +5 s; burst cach 1 s/10 = 100 ms
    REQUIRE(f.Start()); REQUIRE(f.Streaming()); REQUIRE(f.WaitSamples(4));                          // 1 mau luc mo phien + 3 mau burst
    SleepMs(250);
    SyncInfo s = f.cl.Sync();
    CHECK_EQ((int)s.quality, (int)SYNC_TWOWAY);
    CHECK_NEAR(s.offsetMs, 5000, s.rttMs / 2 + LSB + 3);
    CHECK(s.rttMs >= 0 && s.rttMs < 50);
    CHECK_EQ(s.twoWaySamples, (uint64_t)4);                                                         // dung 3 REQ them (khong hon)
    f.tr.Close();
    CHECK_EQ(f.tr.reqOnReqPort.load(), 1); CHECK_EQ(f.tr.reqOnSesPort.load(), 3);                   // REQ dau toi cong yeu cau; burst toi cong phien
    for (size_t i = 2; i < f.tr.reqTimes.size(); ++i) { int64_t g = f.tr.reqTimes[i] - f.tr.reqTimes[i - 1]; CHECK(g >= 50 && g <= 250); }
    CHECK_EQ(s.clockSteps, (uint64_t)0);
}
TEST(NET_07_client_burst_disabled, "CLK-11") {
    CFx f(18620, 10.0, 0.0, 0);
    REQUIRE(f.Start()); REQUIRE(f.Streaming()); SleepMs(500);
    f.tr.Close(); CHECK_EQ(f.tr.reqOnSesPort.load(), 0); CHECK_EQ(f.cl.Sync().twoWaySamples, (uint64_t)1);
}
TEST(NET_08_asymmetric_delay_limit_rtt_half, "CLK-05") {
    CFx f(18640, 10.0, 5000.0, 2); f.tr.fwdMs = 60; f.tr.retMs = 0;                                 // di cham 60 ms, ve 0 ms
    REQUIRE(f.Start()); REQUIRE(f.Streaming(3000)); REQUIRE(f.WaitSamples(3, 4000));
    SyncInfo s = f.cl.Sync(); double err = s.offsetMs - 5000;
    CHECK(s.rttMs >= 55);
    CHECK(std::fabs(err) <= s.rttMs / 2 + LSB + 3);                                                 // GIOI HAN: sai so toi da rtt/2
    CHECK_NEAR(err, s.rttMs / 2, LSB + 4);                                                          // va dung bang no khi tre don phia (dF-dR)/2
}
TEST(NET_09_unsolicited_and_replayed_ack_rejected, "CLK-03") {
    CFx f(18660, 10.0, 5000.0, 2);
    REQUIRE(f.Start()); REQUIRE(f.Streaming()); REQUIRE(f.WaitSamples(3));
    double off0 = f.cl.Sync().offsetMs; uint64_t n0 = f.cl.Sync().twoWaySamples;
    f.tr.Send(AckConnectT(7, 0x15, (uint32_t)((Tod(f.radar) + TicksOfMs(H)) % TICKS_PER_DAY)));                     // ACK khong co REQ cho: bo
    REQUIRE(WaitFor([&]() { return f.cl.Sync().rejectedAcks >= 1; }, 500));
    f.tr.Send(AckConnectT(7, 0x15, Tod(f.radar)));                                                  // ACK ban lai: bo
    REQUIRE(WaitFor([&]() { return f.cl.Sync().rejectedAcks >= 2; }, 500));
    SyncInfo s = f.cl.Sync();
    CHECK_EQ(s.twoWaySamples, n0); CHECK_NEAR(s.offsetMs, off0, 1e-9); CHECK_EQ(s.clockSteps, (uint64_t)0);
}
TEST(NET_10_permuted_and_late_packets_history, "HST-02") {                                          // goi hoan vi/tre: lich su chen dung cho, dem late/dup
    CFx f(18680, 10.0, 5000.0, 2);
    REQUIRE(f.Start()); REQUIRE(f.Streaming()); REQUIRE(f.WaitSamples(3));
    uint32_t T0 = Tod(f.radar) - 10 * 128;                                                          // 10 s truoc (gio radar)
    const int order[] = { 5, 3, 4, 1, 2 };
    for (int i = 0; i < 5; ++i) {
        int k = order[i]; uint32_t T = T0 + k * 128;
        f.tr.Send(BlockOf(RecT(i == 0 ? REC_A_NEW : REC_A_UPD, T, 291))); SleepMs(40 + 30 * i);     // tre khac nhau
    }
    REQUIRE(WaitFor([&]() { return f.table.History(1, 291).size() == 5; }, 1500));
    f.tr.Send(BlockOf(RecT(REC_A_UPD, T0 + 3 * 128, 291)));                                         // goi lap y het k=3
    REQUIRE(WaitFor([&]() { return f.table.Stats(1).dup == 1; }, 1000));
    std::vector<TrackRecord> h = f.table.History(1, 291); REQUIRE(h.size() == 5);
    for (int k = 1; k <= 5; ++k) {
        CHECK_EQ(h[k - 1].rawRadarTime, T0 + k * 128); CHECK_EQ((int)h[k - 1].quality, (int)SYNC_TWOWAY); CHECK_EQ(h[k - 1].epoch, (uint32_t)0);
        if (k > 1) CHECK_NEAR(h[k - 1].correctedTimeMs - h[k - 2].correctedTimeMs, 1000, 2 * LSB);  // sap theo gio radar da hieu chinh
    }
    std::vector<HubTrack> s = f.table.Snapshot(); REQUIRE(s.size() == 1); CHECK_EQ(s[0].rawRadarTime, T0 + 5 * 128);   // vi tri hien tai = moi nhat
    LinkTrackStats st = f.table.Stats(1);
    CHECK_EQ(st.late, (uint64_t)4); CHECK_EQ(st.dup, (uint64_t)1); CHECK_EQ(st.gap, (uint64_t)0);
    CHECK_EQ(f.cl.Sync().clockSteps, (uint64_t)0);                                                  // goi cu 5-9 s khong phai nhay gio
}
TEST(NET_11_tse_twice_late_upd_no_resurrection, "HST-05") {
    CFx f(18700, 10.0, 0.0, 1);
    REQUIRE(f.Start()); REQUIRE(f.Streaming()); REQUIRE(f.WaitSamples(2));
    uint32_t a = Tod(f.radar) - 5 * 128;
    f.tr.Send(BlockOf(RecT(REC_A_NEW, a, 291)));
    REQUIRE(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    f.tr.Send(BlockOf(RecT(REC_A_UPD, a + 128, 291)));
    f.tr.Send(TermT(291, a + 256));                                                                 // TSE lan 1
    REQUIRE(WaitFor([&]() { return f.table.Size() == 0; }, 1000));
    f.tr.Send(TermT(291, a + 300));                                                                 // TSE lan 2 (khoi khac): khu trung
    REQUIRE(WaitFor([&]() { return f.table.Stats(1).dup == 1; }, 1000));
    f.tr.Send(BlockOf(RecT(REC_A_UPD, a + 200, 291)));                                              // UPD cu den sau TSE
    f.tr.Send(BlockOf(RecT(REC_A_UPD, a + 400, 291)));                                              // UPD moi hon nhung khong TSB
    REQUIRE(WaitFor([&]() { return f.table.Stats(1).blocked == 2; }, 1000));
    CHECK_EQ(f.table.Size(), (size_t)0);
    f.tr.Send(BlockOf(RecT(REC_A_NEW, a + 512, 291)));                                              // NEW (TSB) moi hon: song lai
    CHECK(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    LinkTrackStats st = f.table.Stats(1); CHECK_EQ(st.terminated, (uint64_t)1); CHECK_EQ(st.dup, (uint64_t)1);
    CHECK_EQ(f.cl.State(), LINK_STREAMING);
}
TEST(NET_12_ghost_track_removed_after_stale_45s_scaled, "CLK-13") {                                 // mat ca 2 TSE: C2 tu xoa sau staleSec (45 s/100)
    CFx f(18720, 100.0, 0.0, 0); HistoryConfig hc; hc.timeScale = 100; f.table.SetConfig(hc);
    REQUIRE(f.Start()); REQUIRE(f.Streaming());
    f.tr.Send(BlockOf(RecT(REC_A_NEW, Tod(f.radar), 291)));
    REQUIRE(WaitFor([&]() { return f.table.Size() == 1; }, 1000));
    int64_t t0 = NowMsT(); bool gone = false;
    while (NowMsT() - t0 < 1500) {
        f.tr.Send(F_Status063(7, 0x15));                                                            // CAT-063 giu lien ket (timeout 1.8 s)
        if (f.table.Size() == 0) { gone = true; break; }
        SleepMs(30);
    }
    int64_t el = NowMsT() - t0;
    CHECK(gone); CHECK(el >= 350 && el <= 1300);                                                    // ~0.45 s (+ chu ky quet 10 ms)
    CHECK_EQ(f.cl.State(), LINK_STREAMING); CHECK_EQ(f.table.Stats(1).staleRemoved, (uint64_t)1);
}

// ---- TIM-INT: C2Hub + PurServer that ----
namespace {
struct HubRadar {
    RunClock clk; RFx fx; HubRadar(uint16_t base, double scale, int64_t startTicks) : clk(startTicks), fx(base, scale, &clk) { fx.cfg.sic = 0x10 + (base % 7); }
};
RadarConfig RC(const char* n, unsigned port) { RadarConfig r; r.name = n; r.ip = "127.0.0.1"; r.port = (uint16_t)port; return r; }
bool SyncedAll(C2Hub& h, size_t n) {
    std::vector<LinkInfo> v = h.Links(); if (v.size() != n) return false;
    for (size_t i = 0; i < v.size(); ++i) if (v[i].state != LINK_STREAMING || v[i].sync.quality != SYNC_TWOWAY || v[i].sync.twoWaySamples < 4) return false;
    return true;
}
}

TEST(NET_13_hub_three_radars_skewed_5s_minus3s_plus7h, "CLK-11") {
    RunClock center(HmsTicks(10, 0, 0));
    const double skew[3] = { 5000.0, -3000.0, 7 * H };
    HubRadar r0(18900, 20.0, HmsTicks(10, 0, 0) + TicksOfMs(skew[0])), r1(18920, 20.0, HmsTicks(10, 0, 0) + TicksOfMs(skew[1])), r2(18940, 20.0, HmsTicks(10, 0, 0) + TicksOfMs(skew[2]));
    HubRadar* rs[3] = { &r0, &r1, &r2 };
    for (int i = 0; i < 3; ++i) { for (unsigned tn = 1; tn <= 3; ++tn) rs[i]->fx.store.Upsert(TrkAt(tn, 10 + i, 100 + tn * 0.01)); REQUIRE(rs[i]->fx.Start()); }
    C2Hub h; CenterConfig cc; cc.timeScale = 20.0; h.SetCenter(cc); h.SetClock(&center);
    REQUIRE(h.AddRadar(RC("A", 18900)) == 1); REQUIRE(h.AddRadar(RC("B", 18920)) == 2); REQUIRE(h.AddRadar(RC("C", 18940)) == 3);
    REQUIRE(h.Start());
    REQUIRE(WaitFor([&]() { return SyncedAll(h, 3) && h.TrackCount() == 9; }, 6000));
    SleepMs(500);
    for (int i = 0; i < 3; ++i) {
        LinkInfo li; REQUIRE(h.GetLink(i + 1, li));
        CHECK_NEAR(li.sync.offsetMs, skew[i], li.sync.rttMs / 2 + LSB + 4);                         // khop trong rtt/2 + 1 LSB + bien nho
        CHECK(li.sync.rttMs < 100); CHECK_EQ(li.sync.clockSteps, (uint64_t)0);
    }
    std::vector<HubTrack> t = h.Tracks(); REQUIRE(t.size() == 9);
    for (size_t i = 0; i < t.size(); ++i) {
        LinkInfo li; h.GetLink(t[i].linkId, li);
        CHECK_NEAR(t[i].correctedTimeMs, t[i].rxTimeMs, li.sync.rttMs / 2 + 3 * LSB + 10);          // gio hieu chinh ~ luc radar tinh (= luc gui, ngay truoc RX)
        CHECK_EQ((int)t[i].quality, (int)SYNC_TWOWAY);
        double rawTod = t[i].rawRadarTime * MS_PER_TICK, rxTod = std::fmod(t[i].rxTimeMs, DAYMS);
        CHECK_NEAR(Wrap12(rawTod - rxTod), skew[t[i].linkId - 1], 60.0);   // gio tho dung la gio radar (lech that)
    }
    double nowMs = center.Now().wallTicks * MS_PER_TICK;
    std::vector<MergedTrack> m = h.Merged(nowMs); REQUIRE(m.size() == 9);
    for (size_t i = 1; i < m.size(); ++i) CHECK(m[i - 1].h.correctedTimeMs <= m[i].h.correctedTimeMs);   // hop nhat theo gio hieu chinh, khong theo gio tho
    for (size_t i = 0; i < m.size(); ++i) CHECK(std::fabs(m[i].dtMs) < 1500);
    h.Stop();
}
TEST(NET_14_hub_midnight_crossing_corrected_monotonic, "CLK-09") {
    int64_t cStart = TICKS_PER_DAY - TicksOfMs(2000.0);                                               // C2 23:59:58, qua nua dem sau 2 s
    RunClock center(cStart);
    HubRadar a(18960, 20.0, cStart + TicksOfMs(7000.0));                                            // radar A +7 s: da qua nua dem
    HubRadar b(18980, 20.0, cStart - TicksOfMs(3000.0));                                            // radar B -3 s: qua nua dem luc C2 +5 s
    for (unsigned tn = 1; tn <= 2; ++tn) { a.fx.store.Upsert(TrkAt(tn, 10, 100 + tn * 0.01)); b.fx.store.Upsert(TrkAt(tn, 11, 100 + tn * 0.01)); }
    REQUIRE(a.fx.Start()); REQUIRE(b.fx.Start());
    C2Hub h; CenterConfig cc; cc.timeScale = 20.0; h.SetCenter(cc); h.SetClock(&center);
    REQUIRE(h.AddRadar(RC("A", 18960)) == 1); REQUIRE(h.AddRadar(RC("B", 18980)) == 2); REQUIRE(h.Start());
    REQUIRE(WaitFor([&]() { return SyncedAll(h, 2); }, 4000));
    SleepMs(5400);                                                                                  // qua nua dem C2 (+2 s) va nua dem radar B (C2 +5 s)
    for (int link = 1; link <= 2; ++link) {
        LinkInfo li; REQUIRE(h.GetLink(link, li)); CHECK_EQ(li.sync.clockSteps, (uint64_t)0);
        std::vector<TrackRecord> hs = h.History(link, 1); REQUIRE(hs.size() >= 8);
        double minRx = 1e30, maxRx = -1e30;
        for (size_t i = 0; i < hs.size(); ++i) {
            if (i) { CHECK(hs[i].correctedTimeMs > hs[i - 1].correctedTimeMs); CHECK(hs[i].rawUnwrapMs > hs[i - 1].rawUnwrapMs); }   // don dieu qua nua dem
            CHECK_NEAR(hs[i].correctedTimeMs, hs[i].rxTimeMs, li.sync.rttMs / 2 + 3 * LSB + 10);
            minRx = std::min(minRx, hs[i].rxTimeMs); maxRx = std::max(maxRx, hs[i].rxTimeMs);
        }
        CHECK(minRx < DAYMS - 100 && maxRx > DAYMS + 100);                                          // lich su that su vat qua 24:00 cua C2 (truc lien tuc)
    }
    h.Stop();
}
TEST(NET_15_hub_radar_clock_jump_not_frozen, "CLK-08") {
    RunClock center(HmsTicks(10, 0, 0));
    HubRadar r(19400, 20.0, HmsTicks(10, 0, 0) + TicksOfMs(2000.0));
    for (unsigned tn = 1; tn <= 3; ++tn) r.fx.store.Upsert(TrkAt(tn, 10, 100 + tn * 0.01));
    REQUIRE(r.fx.Start());
    C2Hub h; CenterConfig cc; cc.timeScale = 20.0; h.SetCenter(cc); h.SetClock(&center);
    REQUIRE(h.AddRadar(RC("A", 19400)) == 1); REQUIRE(h.Start());
    REQUIRE(WaitFor([&]() { return SyncedAll(h, 1) && h.TrackCount() == 3; }, 4000));
    r.clk.Adjust(3600LL * 128);                                                                     // radar nhay toi +1 gio
    REQUIRE(WaitFor([&]() { LinkInfo li; return h.GetLink(1, li) && li.sync.clockSteps == 1; }, 2500));
    LinkInfo li; h.GetLink(1, li);
    CHECK_NEAR(li.sync.offsetMs, 2000 + H, 40.0);                                                   // offset moi (1 chieu, ban ghi tuoi)
    std::vector<HubTrack> s1; REQUIRE(WaitFor([&]() { s1 = h.Tracks(); return s1.size() == 3 && s1[0].epoch == 1; }, 1500));
    uint32_t raw1 = s1[0].rawRadarTime; SleepMs(700);
    std::vector<HubTrack> s2 = h.Tracks(); REQUIRE(s2.size() == 3);
    CHECK(s2[0].epoch == 1 && s2[0].rawRadarTime != raw1);                                          // KHONG dong bang: van cap nhat sau khi nhay
    CHECK_NEAR(s2[0].correctedTimeMs, s2[0].rxTimeMs, 60.0);
    r.clk.Adjust(-2LL * 3600 * 128);                                                                // radar nhay LUI 2 gio
    REQUIRE(WaitFor([&]() { LinkInfo l; return h.GetLink(1, l) && l.sync.clockSteps == 2; }, 2500));
    std::vector<HubTrack> s3; REQUIRE(WaitFor([&]() { s3 = h.Tracks(); return s3.size() == 3 && s3[0].epoch == 2; }, 1500));
    uint32_t raw3 = s3[0].rawRadarTime; SleepMs(700);
    std::vector<HubTrack> s4 = h.Tracks(); REQUIRE(s4.size() == 3);
    CHECK(s4[0].epoch == 2 && s4[0].rawRadarTime != raw3);                                          // gio tho nho hon ma van la ban ghi moi nhat
    CHECK_NEAR(s4[0].correctedTimeMs, s4[0].rxTimeMs, 60.0);
    h.Stop();
}
