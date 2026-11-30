// TestsClock.cpp - ClockSync (lop thuan, dong ho gia tat dinh). Dac ta: docs\SPEC.md muc 8 (CLK-xx).
#include "ClockUtil.h"

using namespace clk;

namespace {
const double BASE = 10 * H;                // 10:00:00 ngay 0 (ms, truc C2)
}

// ---- CLK-02: mau 2 chieu, cong thuc offset = T - (t0 + rtt/2), rtt = t3 - t0 (monotonic) ----
TEST(CS_01_initial_state, "CLK-02") {
    ClockSync cs; SyncInfo i = cs.Info();
    CHECK_EQ((int)i.quality, (int)SYNC_NONE); CHECK_NEAR(i.offsetMs, 0, 1e-9);
    CHECK_EQ(i.clockSteps, (uint64_t)0); CHECK_EQ(i.twoWaySamples, (uint64_t)0); CHECK_EQ(i.rejectedAcks, (uint64_t)0);
    CHECK(!cs.OnAck(Tr(BASE, 0), StMs(BASE + 10)));                       // ACK khi chua co REQ: khong lam mau
    CHECK_EQ((int)cs.Info().quality, (int)SYNC_NONE); CHECK_EQ(cs.Info().rejectedAcks, (uint64_t)1);
}
TEST(CS_02_twoway_plus5s, "CLK-02") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 20, 20));
    SyncInfo i = cs.Info();
    CHECK_EQ((int)i.quality, (int)SYNC_TWOWAY); CHECK_NEAR(i.offsetMs, 5000, LSB + 0.5);
    CHECK_NEAR(i.rttMs, 40, 0.01); CHECK_NEAR(i.errBoundMs, 20, 0.5); CHECK_EQ(i.twoWaySamples, (uint64_t)1);
}
TEST(CS_03_twoway_minus3s, "CLK-02") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, -3000, 5, 5));
    CHECK_NEAR(cs.Info().offsetMs, -3000, LSB + 0.5); CHECK_NEAR(cs.Info().rttMs, 10, 0.01);
}
TEST(CS_04_timezone_plus7h_across_day, "CLK-09") {                         // radar lech mui gio +7h; 20:00 C2 = 03:00 hom sau tren radar (mod 24h)
    ClockSync cs; REQUIRE(TwoWay(cs, 20 * H, 7 * H, 3, 3));
    CHECK_NEAR(cs.Info().offsetMs, 7 * H, LSB + 0.5);
    ClockSync c2; REQUIRE(TwoWay(c2, 2 * H, -7 * H, 3, 3));                // 02:00 C2, radar 19:00 hom truoc
    CHECK_NEAR(c2.Info().offsetMs, -7 * H, LSB + 0.5);
}
TEST(CS_05_offset_range_and_12h_ambiguity, "CLK-09") {                    // offset trong [-12h,+12h); |offset|=12h la mo ho (+12h == -12h mod 24h)
    ClockSync a; REQUIRE(TwoWay(a, BASE, 11 * H + 59 * 60000 + 59000, 2, 2));
    CHECK_NEAR(a.Info().offsetMs, 11 * H + 59 * 60000 + 59000, LSB + 0.5);  // 11h59m59s van duong
    ClockSync b; REQUIRE(TwoWay(b, BASE, 12 * H, 2, 2));
    double o = b.Info().offsetMs;
    CHECK(o >= -DAYMS / 2 - 1e-6 && o < DAYMS / 2);
    CHECK_NEAR(std::fabs(o), 12 * H, LSB + 0.5);
    CorrectedTime ct = b.Observe(Tr(BASE + 100 - 30, 12 * H), StMs(BASE + 100));   // dau + hay - deu cho cung gio hieu chinh (mod 24h)
    CHECK_NEAR(ct.correctedTimeMs, BASE + 70, 2 * LSB);
    ClockSync c; REQUIRE(TwoWay(c, BASE, -12 * H + 5000, 2, 2));
    CHECK_NEAR(c.Info().offsetMs, -12 * H + 5000, LSB + 0.5);
}

// ---- CLK-03: ghep cap REQ/ACK ----
TEST(CS_06_ack_without_req_or_reused_rejected, "CLK-03") {
    ClockSync cs; cs.OnReqSent(StMs(BASE));
    CHECK(cs.OnAck(Tr(BASE + 10, 5000), StMs(BASE + 20)));
    CHECK(!cs.OnAck(Tr(BASE + 10, 5000), StMs(BASE + 21)));                // cung REQ da dung: ACK lap -> khong lam mau
    CHECK_EQ(cs.Info().twoWaySamples, (uint64_t)1); CHECK_EQ(cs.Info().rejectedAcks, (uint64_t)1);
}
TEST(CS_07_ack_expired_rejected, "CLK-03") {
    ClockSync cs; cs.OnReqSent(StMs(BASE));
    CHECK(!cs.OnAck(Tr(BASE + 10, 5000), StMs(BASE + 4000)));              // > ackTimeoutMs (3000)
    CHECK_EQ((int)cs.Info().quality, (int)SYNC_NONE); CHECK_EQ(cs.Info().rejectedAcks, (uint64_t)1);
    ClockSync ok; ok.OnReqSent(StMs(BASE));
    CHECK(ok.OnAck(Tr(BASE + 1400, 5000), StMs(BASE + 2800)));             // 2.8 s van trong han
}
TEST(CS_08_only_one_pending_req, "CLK-03") {
    ClockSync cs; cs.OnReqSent(StMs(BASE)); cs.OnReqSent(StMs(BASE + 1000));   // REQ thu 2 thay REQ thu 1
    CHECK(cs.OnAck(Tr(BASE + 1010, 5000), StMs(BASE + 1020)));
    CHECK_NEAR(cs.Info().rttMs, 20, 0.01);                                 // rtt tinh tu REQ thu 2
    CHECK(!cs.OnAck(Tr(BASE + 1010, 5000), StMs(BASE + 1030)));            // ACK thu 2 khong con REQ de ghep
    CHECK_EQ(cs.Info().rejectedAcks, (uint64_t)1);
}
TEST(CS_09_stale_ack_misPair_rejected_by_oneway_bound, "CLK-03") {          // ACK cu ghep nham REQ moi: bi loai neu co can duoi 1 chieu
    ClockSync cs;
    for (int k = 0; k < 4; ++k) cs.Observe(Tr(BASE + k * 500, 5000), StMs(BASE + k * 500));   // 1 chieu tuoi: offset ~ 5000
    cs.OnReqSent(StMs(BASE + 2000)); cs.OnReqSent(StMs(BASE + 3000));      // REQ1 mat/cham, REQ2 gui
    bool ok = cs.OnAck(Tr(BASE + 2010, 5000), StMs(BASE + 3010));         // ACK cua REQ1 den ngay sau REQ2: offset2 thap ~ 1 s
    CHECK(!ok); CHECK_EQ(cs.Info().rejectedAcks, (uint64_t)1);
    CHECK_EQ((int)cs.Info().quality, (int)SYNC_ONEWAY); CHECK_NEAR(cs.Info().offsetMs, 5000, LSB + 0.5);
}
TEST(CS_10_misPair_without_oneway_is_bounded_limit, "CLK-03") {            // GIOI HAN da biet: khong co 1 chieu thi chap nhan, sai so <= khoang cach 2 REQ
    ClockSync cs; cs.OnReqSent(StMs(BASE)); cs.OnReqSent(StMs(BASE + 1000));
    CHECK(cs.OnAck(Tr(BASE + 10, 5000), StMs(BASE + 1010)));
    double err = std::fabs(cs.Info().offsetMs - 5000);
    CHECK(err <= 1000 + LSB);
}

// ---- CLK-04: min-RTT, cua so, troi dong ho ----
TEST(CS_11_min_rtt_selection, "CLK-04") {
    ClockSync cs;
    REQUIRE(TwoWay(cs, BASE, 5000, 90, 10));                               // rtt 100, sai +40
    REQUIRE(TwoWay(cs, BASE + 1000, 5000, 2, 2));                          // rtt 4, dung
    REQUIRE(TwoWay(cs, BASE + 2000, 5000, 10, 190));                       // rtt 200, sai -90
    SyncInfo i = cs.Info();
    CHECK_NEAR(i.rttMs, 4, 0.01); CHECK_NEAR(i.offsetMs, 5000, LSB + 0.5); CHECK_EQ(i.twoWaySamples, (uint64_t)3);
}
TEST(CS_12_asymmetric_delay_error_bound, "CLK-05") {                       // tre bat doi xung: sai so toi da = rtt/2 (khong khac phuc duoc bang 2 chieu)
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 80, 0));                  // di 80 ms, ve 0 ms
    double err = cs.Info().offsetMs - 5000, rtt = cs.Info().rttMs;
    CHECK_NEAR(rtt, 80, 0.01); CHECK_NEAR(err, 40, LSB + 0.5);             // dung bang (dF-dR)/2
    CHECK(std::fabs(err) <= rtt / 2 + LSB + 0.5);
    ClockSync rv; REQUIRE(TwoWay(rv, BASE, 5000, 0, 80));
    CHECK_NEAR(rv.Info().offsetMs - 5000, -40, LSB + 0.5);
}
TEST(CS_13_window_expiry_degrades_to_oneway, "CLK-04") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 5, 5));
    CHECK_EQ((int)cs.Info().quality, (int)SYNC_TWOWAY);
    CorrectedTime ct = cs.Observe(Tr(BASE + 700000, 5000), StMs(BASE + 700000));   // 700 s sau > cua so 600 s
    CHECK_EQ((int)ct.quality, (int)SYNC_ONEWAY); CHECK_EQ((int)cs.Info().quality, (int)SYNC_ONEWAY);
    CHECK_NEAR(cs.Info().offsetMs, 5000, LSB + 0.5);
}
TEST(CS_14_drift_tracking_20min, "CLK-04") {                                // radar troi +50 ppm; mau moi 60 s; offset theo kip (mau moi nhat co chi phi thap nhat)
    ClockSync cs; const double ppm = 50e-6; const double off0 = 5000;
    for (int k = 0; k <= 20; ++k) {
        double c = BASE + k * 60000.0;
        cs.OnReqSent(StMs(c));
        uint32_t T = Tr(c + 10, off0 + ppm * (c - BASE));
        REQUIRE(cs.OnAck(T, StMs(c + 20)));
        double truth = off0 + ppm * (c - BASE);
        CHECK_NEAR(cs.Info().offsetMs, truth, LSB + 0.5);
    }
    CHECK_EQ(cs.Info().clockSteps, (uint64_t)0);                           // troi 60 ms khong phai nhay gio
    CHECK_NEAR(cs.Info().offsetMs - off0, 60.0, 2 * LSB);                  // da di theo: 1200 s * 50ppm = 60 ms
}
TEST(CS_15_old_good_sample_loses_to_fresh_when_drift_dominates, "CLK-04") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 0.5, 0.5));               // rtt 1 ms nhung cu
    REQUIRE(TwoWay(cs, BASE + 540000, 5100, 15, 15));                      // 9 phut sau, rtt 30 ms, offset moi 5100
    CHECK_NEAR(cs.Info().offsetMs, 5100, LSB + 0.5);                       // chi phi mau cu = 0.5 + 540000*100e-6 = 54.5 > 15
}

// ---- CLK-06: mau 1 chieu, cuc tri dung phia ----
TEST(CS_16_oneway_takes_max_of_T_minus_rx, "CLK-06") {
    ClockSync cs; const double off = 5000; const double age[4] = { 3000, 0, 1500, 400 };
    for (int k = 0; k < 4; ++k) {
        double c = BASE + (k + 1) * 1000.0;
        CorrectedTime ct = cs.Observe(Tr(c - age[k], off), StMs(c));
        CHECK(ct.valid); CHECK_EQ((int)ct.quality, (int)SYNC_ONEWAY);
        double want = (k == 0) ? off - 3000 : off;                          // ban ghi 0 cu 3 s -> uoc luong thap; ban ghi tuoi -> dung; sau do KHONG ha xuong
        CHECK_NEAR(cs.Info().offsetMs, want, LSB + 0.5);
    }
    CHECK_EQ(cs.Info().oneWaySamples, (uint64_t)4); CHECK_EQ(cs.Info().clockSteps, (uint64_t)0);
}
TEST(CS_17_oneway_all_stale_is_lower_bound, "CLK-06") {                    // toan ban ghi cu >= 2 s: uoc luong LUON <= offset that (can duoi), sai toi da bang tuoi nho nhat
    ClockSync cs; const double off = -3000;
    for (int k = 0; k < 6; ++k) { double c = BASE + k * 700.0; cs.Observe(Tr(c - (2000 + 500 * (k % 3)), off), StMs(c)); }
    double o = cs.Info().offsetMs;
    CHECK(o <= off + LSB + 0.5); CHECK(o >= off - 2000 - LSB - 0.5);
}
TEST(CS_18_twoway_preferred_over_oneway, "CLK-07") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 10, 10));
    for (int k = 1; k <= 5; ++k) cs.Observe(Tr(BASE + k * 1000.0 - 2500, 5000), StMs(BASE + k * 1000.0));   // ban ghi cu 2.5 s
    CHECK_EQ((int)cs.Info().quality, (int)SYNC_TWOWAY); CHECK_NEAR(cs.Info().offsetMs, 5000, LSB + 0.5);
    CorrectedTime ct = cs.Observe(Tr(BASE + 7000 - 2500, 5000), StMs(BASE + 7000));
    CHECK_EQ((int)ct.quality, (int)SYNC_TWOWAY); CHECK_NEAR(ct.correctedTimeMs, BASE + 7000 - 2500, 2 * LSB);   // 2 chieu biet duoc tuoi that
}

// ---- CLK-08: nhay gio radar ----
TEST(CS_19_forward_step_oneway, "CLK-08") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 5, 5));
    for (int k = 1; k <= 3; ++k) cs.Observe(Tr(BASE + k * 1000.0, 5000), StMs(BASE + k * 1000.0));
    CHECK_EQ(cs.Info().clockSteps, (uint64_t)0);
    CorrectedTime ct = cs.Observe(Tr(BASE + 4000, 5000 + H), StMs(BASE + 4000));    // radar nhay toi +1 gio
    SyncInfo i = cs.Info();
    CHECK_EQ(i.clockSteps, (uint64_t)1); CHECK_EQ(i.epoch, (uint32_t)1); CHECK_EQ(ct.epoch, (uint32_t)1);
    CHECK_EQ((int)i.quality, (int)SYNC_ONEWAY);                             // bo uoc luong da dat lai (mau 2 chieu cu bo)
    CHECK_NEAR(i.offsetMs, 5000 + H, LSB + 0.5);
    CHECK_NEAR(ct.correctedTimeMs, BASE + 4000, 2 * LSB);
}
TEST(CS_20_backward_step_oneway_after_2_records, "CLK-08") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 5, 5));
    for (int k = 1; k <= 3; ++k) cs.Observe(Tr(BASE + k * 1000.0, 5000), StMs(BASE + k * 1000.0));
    CorrectedTime a = cs.Observe(Tr(BASE + 4000, 5000 - 2 * H), StMs(BASE + 4000));  // radar nhay lui 2 gio: ban ghi 1 chua du ket luan
    CHECK_EQ(cs.Info().clockSteps, (uint64_t)0); CHECK_EQ(a.epoch, (uint32_t)0);
    CorrectedTime b = cs.Observe(Tr(BASE + 5000, 5000 - 2 * H), StMs(BASE + 5000));  // ban ghi 2 lien tiep -> nhay
    SyncInfo i = cs.Info();
    CHECK_EQ(i.clockSteps, (uint64_t)1); CHECK_EQ(b.epoch, (uint32_t)1);
    CHECK_NEAR(i.offsetMs, 5000 - 2 * H, LSB + 0.5);
    CHECK_NEAR(b.correctedTimeMs, BASE + 5000, 2 * LSB);
}
TEST(CS_21_step_detected_by_twoway_sample, "CLK-08") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 5, 5));
    CHECK(TwoWay(cs, BASE + 60000, 5000 + H, 5, 5));                        // ACK cho thay radar nhay +1 gio: van la mau hop le cua thoi ky moi
    SyncInfo i = cs.Info();
    CHECK_EQ(i.clockSteps, (uint64_t)1); CHECK_EQ(i.epoch, (uint32_t)1);
    CHECK_EQ((int)i.quality, (int)SYNC_TWOWAY); CHECK_NEAR(i.offsetMs, 5000 + H, LSB + 0.5);
    CHECK_EQ(i.twoWaySamples, (uint64_t)2);
}
TEST(CS_22_small_changes_are_not_steps, "CLK-08") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 5, 5));
    REQUIRE(TwoWay(cs, BASE + 60000, 5500, 5, 5));                          // doi 0.5 s < stepMs (2 s): khong phai nhay gio
    CHECK_EQ(cs.Info().clockSteps, (uint64_t)0); CHECK_NEAR(cs.Info().offsetMs, 5500, LSB + 0.5);
    cs.Observe(Tr(BASE + 61000 - 5000, 5500), StMs(BASE + 61000));          // ban ghi cu 5 s (hop le) cung khong phai nhay gio
    CHECK_EQ(cs.Info().clockSteps, (uint64_t)0); CHECK_EQ(cs.Info().epoch, (uint32_t)0);
}
TEST(CS_23_reset_keeps_step_counters, "CLK-08") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 5, 5)); REQUIRE(TwoWay(cs, BASE + 60000, 5000 + H, 5, 5));
    cs.Reset(); SyncInfo i = cs.Info();
    CHECK_EQ((int)i.quality, (int)SYNC_NONE); CHECK_EQ(i.clockSteps, (uint64_t)1); CHECK_EQ(i.epoch, (uint32_t)1);
}

// ---- CLK-10: hieu chinh ban ghi, unwrap, nua dem ----
TEST(CS_24_corrected_fields, "CLK-10") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 10, 10));
    double c = BASE + 30000; uint32_t T = Tr(c - 250, 5000);
    CorrectedTime ct = cs.Observe(T, StMs(c));
    CHECK(ct.valid); CHECK_EQ(ct.rawRadarTime, T); CHECK_EQ((int)ct.quality, (int)SYNC_TWOWAY); CHECK_EQ(ct.epoch, (uint32_t)0);
    CHECK_NEAR(ct.rxTimeMs, c, LSB / 2 + 1e-6);                             // = wallTicks*MS_PER_TICK
    CHECK_NEAR(ct.correctedTimeMs, c - 250, 2 * LSB);                     // gio tinh vi tri, tren truc C2
    ClockSync one; CorrectedTime o = one.Observe(T, StMs(c));               // chua co 2 chieu: ban ghi dau gia dinh tuoi 0
    CHECK_EQ((int)o.quality, (int)SYNC_ONEWAY); CHECK_NEAR(o.correctedTimeMs, c, LSB);
}
TEST(CS_25_midnight_corrected_monotonic, "CLK-09") {                       // C2 qua 24:00; radar +5 s cung qua nua dem (som hon 5 s)
    ClockSync cs; const double M = DAYMS; REQUIRE(TwoWay(cs, M - 5000, 5000, 4, 4));
    double prev = -1e18;
    for (int k = 0; k <= 12; ++k) {
        double c = M - 3000 + k * 500.0;                                    // M-3000 .. M+3000
        CorrectedTime ct = cs.Observe(Tr(c - 30, 5000), StMs(c));
        CHECK(ct.correctedTimeMs > prev); prev = ct.correctedTimeMs;
        CHECK_NEAR(ct.correctedTimeMs, c - 30, 2 * LSB);
        CHECK_NEAR(ct.rxTimeMs, c, LSB / 2 + 1e-6);
    }
    CHECK_EQ(cs.Info().clockSteps, (uint64_t)0);
}
TEST(CS_26_midnight_radar_plus7h_unwrap_continuous, "CLK-09") {            // radar +7h: nua dem radar roi vao luc 17:00 C2
    ClockSync cs; double c0 = 17 * H - 3000; REQUIRE(TwoWay(cs, c0 - 1000, 7 * H, 4, 4));
    double prevC = 0, prevR = 0;
    for (int k = 0; k <= 12; ++k) {
        double c = c0 + k * 500.0; CorrectedTime ct = cs.Observe(Tr(c - 30, 7 * H), StMs(c));
        if (k) { CHECK_NEAR(ct.correctedTimeMs - prevC, 500, 2 * LSB); CHECK_NEAR(ct.rawUnwrapMs - prevR, 500, 2 * LSB); }
        prevC = ct.correctedTimeMs; prevR = ct.rawUnwrapMs;
    }
}
TEST(CS_27_unwrap_late_packet_not_plus_24h, "CLK-10") {
    ClockSync cs;
    CorrectedTime a = cs.Observe((uint32_t)(TICKS_PER_DAY - 128), StMs(BASE));          // 23:59:59 (raw)
    CorrectedTime b = cs.Observe(128, StMs(BASE + 2000));                   // 00:00:01
    CorrectedTime c = cs.Observe((uint32_t)(TICKS_PER_DAY - 256), StMs(BASE + 2100));   // 23:59:58: goi muon
    CHECK_NEAR(b.rawUnwrapMs - a.rawUnwrapMs, 2000, 1e-6);
    CHECK_NEAR(c.rawUnwrapMs - b.rawUnwrapMs, -3000, 1e-6);                 // lui 3 s, khong +24h-3s
    CHECK_EQ(cs.Info().clockSteps, (uint64_t)0);
}
TEST(CS_28_order_follows_raw_when_offset_changes, "CLK-10") {
    ClockSync cs; REQUIRE(TwoWay(cs, BASE, 5000, 5, 5));
    uint32_t r1 = Tr(BASE + 1000, 5000), r2 = r1 + 128, r3 = r2 + 128;
    CorrectedTime a = cs.Observe(r1, StMs(BASE + 1010));
    CorrectedTime b = cs.Observe(r2, StMs(BASE + 2010));
    REQUIRE(TwoWay(cs, BASE + 2500, 5600, 5, 5));                           // offset doi 0.6 s giua chung
    CorrectedTime c = cs.Observe(r3, StMs(BASE + 3010));
    CorrectedTime d = cs.Observe(r2 - 64, StMs(BASE + 3020));              // goi muon (raw giua r1 va r2)
    CHECK(a.rawUnwrapMs < b.rawUnwrapMs); CHECK(b.rawUnwrapMs < c.rawUnwrapMs);
    CHECK(a.rawUnwrapMs < d.rawUnwrapMs && d.rawUnwrapMs < b.rawUnwrapMs);  // thu tu noi bo theo raw du offset doi
    CHECK_NEAR(c.rawUnwrapMs - b.rawUnwrapMs, 1000, 1e-6);
    CHECK_EQ(c.epoch, (uint32_t)0);
}
TEST(CS_29_invalid_raw_time_rejected, "CLK-10") {
    ClockSync cs;
    CorrectedTime a = cs.Observe((uint32_t)TICKS_PER_DAY, StMs(BASE)); CHECK(!a.valid);
    CorrectedTime b = cs.Observe(0xFFFFFF, StMs(BASE));                    CHECK(!b.valid);
    CHECK_EQ(cs.Info().oneWaySamples, (uint64_t)0); CHECK_EQ((int)cs.Info().quality, (int)SYNC_NONE);
    CorrectedTime z = cs.Observe(0, StMs(BASE)); CHECK(z.valid);            // 00:00:00.000 hop le
    cs.OnReqSent(StMs(BASE)); CHECK(!cs.OnAck((uint32_t)TICKS_PER_DAY, StMs(BASE + 5)));
}
