// TestsHistory.cpp - TrackHistory (HST-xx), TrackTable lich su (TBL-xx), MergeAtTime (MRG-xx). Thuan, tat dinh. Dac ta: docs\SPEC.md muc 8.
#include "ClockUtil.h"
#include "link/TrackStore.h"
#include "link/Merge.h"
#include <set>

using namespace clk;

namespace {

TrackRecord R(int link, unsigned tn, double rawMs, double lat = 10.0, bool isNew = false, uint32_t epoch = 0) {
    TrackRecord r; r.linkId = link; r.sac = 1; r.sic = 2; r.t.tn = (uint16_t)tn; r.t.latDeg = lat; r.t.lonDeg = 100.0;
    r.isNew = isNew; r.epoch = epoch; r.rawUnwrapMs = rawMs; r.rawRadarTime = (uint32_t)(rawMs / MS_PER_TICK);
    r.rxTimeMs = rawMs; r.correctedTimeMs = rawMs; r.quality = SYNC_TWOWAY; r.rxMonoUs = (int64_t)(rawMs * 1000);
    return r;
}
std::vector<double> Raws(const std::vector<TrackRecord>& v) { std::vector<double> o; for (size_t i = 0; i < v.size(); ++i) o.push_back(v[i].rawUnwrapMs); return o; }
std::string S(const std::vector<double>& v) { std::ostringstream o; for (size_t i = 0; i < v.size(); ++i) o << (i ? "," : "") << v[i]; return o.str(); }

HubTrack HT(int link, unsigned tn, double lat, double lon, double corr, bool vel = false, double spd = 0, double hdg = 0) {
    HubTrack h; h.linkId = link; h.t.tn = (uint16_t)tn; h.t.latDeg = lat; h.t.lonDeg = lon; h.correctedTimeMs = corr;
    h.t.hasVel = vel; h.t.speedMs = spd; h.t.headingDeg = hdg; h.quality = SYNC_TWOWAY; return h;
}
const double M_PER_DEG = 111194.9;

} // namespace

// ================= HST: TrackHistory =================
TEST(HST_01_ordered_adds_current_is_newest, "HST-01") {
    TrackHistory h;
    CHECK_EQ((int)h.Add(R(1, 7, 1000)), (int)ING_NEWEST); CHECK_EQ((int)h.Add(R(1, 7, 2000)), (int)ING_NEWEST); CHECK_EQ((int)h.Add(R(1, 7, 3000)), (int)ING_NEWEST);
    TrackRecord c; REQUIRE(h.Current(c)); CHECK_NEAR(c.rawUnwrapMs, 3000, 1e-9);
    CHECK(h.Alive()); CHECK(!h.Tombstoned()); CHECK_EQ(h.Size(), (size_t)3); CHECK_STR(S(Raws(h.Records())), "1000,2000,3000");
}
TEST(HST_02_late_packet_inserted_in_place, "HST-02") {
    TrackHistory h; h.Add(R(1, 7, 1000, 10.1)); h.Add(R(1, 7, 3000, 10.3));
    CHECK_EQ((int)h.Add(R(1, 7, 2000, 10.2)), (int)ING_LATE);
    CHECK_STR(S(Raws(h.Records())), "1000,2000,3000");
    TrackRecord c; REQUIRE(h.Current(c)); CHECK_NEAR(c.t.latDeg, 10.3, 1e-9);        // vi tri hien tai khong doi
    CHECK_EQ(h.Counters().late, (uint64_t)1); CHECK_EQ(h.Counters().dup, (uint64_t)0);
    CHECK_EQ((int)h.Add(R(1, 7, 500, 10.0)), (int)ING_LATE);                         // muon hon moi ban ghi: van giu (chua day)
    CHECK_STR(S(Raws(h.Records())), "500,1000,2000,3000"); CHECK_EQ(h.Counters().late, (uint64_t)2);
}
TEST(HST_03_duplicates_counted_not_stored, "HST-03") {
    TrackHistory h; h.Add(R(1, 7, 1000, 10.1)); h.Add(R(1, 7, 2000, 10.2));
    CHECK_EQ((int)h.Add(R(1, 7, 2000, 10.2)), (int)ING_DUP);                         // trung ban ghi moi nhat
    CHECK_EQ((int)h.Add(R(1, 7, 1000, 10.1)), (int)ING_DUP);                         // trung ban ghi cu (khong phai late)
    CHECK_EQ(h.Size(), (size_t)2); CHECK_EQ(h.Counters().dup, (uint64_t)2); CHECK_EQ(h.Counters().late, (uint64_t)0);
    CHECK_EQ((int)h.Add(R(1, 7, 2000, 10.2, true)), (int)ING_DUP);                   // khac co TSB nhung cung noi dung: van trung
    CHECK_EQ(h.Size(), (size_t)2);
}
TEST(HST_04_same_time_different_content_is_kept, "HST-03") {
    TrackHistory h; h.Add(R(1, 7, 2000, 10.2));
    CHECK_EQ((int)h.Add(R(1, 7, 2000, 10.9)), (int)ING_NEWEST);                      // cung gio khac noi dung: khong trung; den sau = moi nhat
    CHECK_EQ(h.Size(), (size_t)2); TrackRecord c; REQUIRE(h.Current(c)); CHECK_NEAR(c.t.latDeg, 10.9, 1e-9);
}
TEST(HST_05_ring_depth, "HST-04") {
    HistoryConfig cfg; cfg.depth = 4; TrackHistory h(cfg);
    for (int k = 1; k <= 6; ++k) h.Add(R(1, 7, k * 1000.0, 10 + k * 0.01));
    CHECK_STR(S(Raws(h.Records())), "3000,4000,5000,6000");                          // bo ban ghi cu nhat
    CHECK_EQ((int)h.Add(R(1, 7, 500, 9.0)), (int)ING_LATE);                          // cu hon ca ban ghi cu nhat khi da day: khong luu
    CHECK_EQ(h.Size(), (size_t)4); CHECK_STR(S(Raws(h.Records())), "3000,4000,5000,6000"); CHECK(h.Counters().dropped >= 1);
    CHECK_EQ((int)h.Add(R(1, 7, 3500, 10.35)), (int)ING_LATE);                       // muon nhung nam trong khoang: chen, bo 3000
    CHECK_STR(S(Raws(h.Records())), "3500,4000,5000,6000");
}
TEST(HST_06_default_depth_256, "HST-04") {
    TrackHistory h; for (int k = 0; k < 300; ++k) h.Add(R(1, 7, k * 1000.0));
    CHECK_EQ(h.Size(), (size_t)256); REQUIRE(h.Size() == 256); CHECK_NEAR(h.Records().front().rawUnwrapMs, 44000, 1e-9);
}
TEST(HST_07_tse_terminates_and_creates_tombstone, "HST-05") {
    TrackHistory h; h.Add(R(1, 7, 1000));
    CHECK_EQ((int)h.Terminate(R(1, 7, 2000)), (int)ING_TERMINATED);
    TrackRecord c; CHECK(!h.Alive()); CHECK(h.Tombstoned()); CHECK(!h.Current(c)); CHECK_EQ(h.Size(), (size_t)0);
    CHECK_EQ(h.Counters().terminated, (uint64_t)1);
}
TEST(HST_08_old_upd_after_tse_does_not_resurrect, "HST-05") {
    TrackHistory h; h.Add(R(1, 7, 1000)); h.Terminate(R(1, 7, 2000));
    CHECK_EQ((int)h.Add(R(1, 7, 1500)), (int)ING_TOMBSTONED);                        // UPD cu den sau TSE
    CHECK_EQ((int)h.Add(R(1, 7, 3000)), (int)ING_TOMBSTONED);                        // UPD (khong TSB) moi hon cung khong hoi sinh
    CHECK(!h.Alive()); CHECK_EQ(h.Counters().blocked, (uint64_t)2); CHECK_EQ(h.Size(), (size_t)0);
}
TEST(HST_09_newer_NEW_revives_and_restarts_history, "HST-05") {
    TrackHistory h; h.Add(R(1, 7, 1000)); h.Add(R(1, 7, 1500)); h.Terminate(R(1, 7, 2000));
    CHECK_EQ((int)h.Add(R(1, 7, 3000, 11.0, true)), (int)ING_NEWEST);                // TSB moi hon TSE: song lai
    CHECK(h.Alive()); CHECK(!h.Tombstoned()); CHECK_STR(S(Raws(h.Records())), "3000"); // doi tuong moi dung lai TN: lich su cu khong tron vao
    CHECK_EQ((int)h.Add(R(1, 7, 3500, 11.1)), (int)ING_NEWEST);
}
TEST(HST_10_NEW_not_newer_than_tse_is_blocked, "HST-05") {
    TrackHistory h; h.Add(R(1, 7, 1000)); h.Terminate(R(1, 7, 2000));
    CHECK_EQ((int)h.Add(R(1, 7, 1500, 10, true)), (int)ING_TOMBSTONED);              // NEW cu hon TSE
    CHECK_EQ((int)h.Add(R(1, 7, 2000, 10, true)), (int)ING_TOMBSTONED);              // bang gio TSE: chua "moi hon"
    CHECK(!h.Alive());
}
TEST(HST_11_tse_before_any_record_blocks_older_upd, "HST-05") {                   // TSE den truoc UPD (hoan vi goi)
    TrackHistory h;
    CHECK_EQ((int)h.Terminate(R(1, 7, 2000)), (int)ING_TERMINATED); CHECK(h.Tombstoned()); CHECK(!h.Alive());
    CHECK_EQ((int)h.Add(R(1, 7, 1000)), (int)ING_TOMBSTONED); CHECK(!h.Alive());
}
TEST(HST_12_duplicate_tse_deduped, "HST-06") {                                    // TSE gui 2 lan (2 khoi khac nhau): khu trung
    TrackHistory h; h.Add(R(1, 7, 1000));
    CHECK_EQ((int)h.Terminate(R(1, 7, 2000)), (int)ING_TERMINATED);
    CHECK_EQ((int)h.Terminate(R(1, 7, 2500)), (int)ING_DUP);
    CHECK_EQ(h.Counters().terminated, (uint64_t)1); CHECK_EQ(h.Counters().dup, (uint64_t)1);
    CHECK_EQ((int)h.Add(R(1, 7, 2300, 10, true)), (int)ING_TOMBSTONED);              // tombstone giu gio TSE lon nhat (2500)
    CHECK_EQ((int)h.Add(R(1, 7, 2600, 10, true)), (int)ING_NEWEST);
}
TEST(HST_13_stale_tse_ignored_when_track_updated_later, "HST-05") {
    TrackHistory h; h.Add(R(1, 7, 1000)); h.Add(R(1, 7, 5000));
    CHECK_EQ((int)h.Terminate(R(1, 7, 3000)), (int)ING_STALE_TSE);                   // TSE cu hon ban ghi moi nhat
    CHECK(h.Alive()); CHECK(!h.Tombstoned()); TrackRecord c; REQUIRE(h.Current(c)); CHECK_NEAR(c.rawUnwrapMs, 5000, 1e-9);
}
TEST(HST_14_new_epoch_not_frozen, "HST-07") {                                     // radar nhay lui gio: epoch moi, gio tho nho hon van la moi nhat
    TrackHistory h; h.Add(R(1, 7, 100000, 10.1)); h.Add(R(1, 7, 100500, 10.2));
    CHECK_EQ((int)h.Add(R(1, 7, 500, 10.3, false, 1)), (int)ING_NEWEST);
    TrackRecord c; REQUIRE(h.Current(c)); CHECK_EQ(c.epoch, (uint32_t)1); CHECK_NEAR(c.t.latDeg, 10.3, 1e-9);
    CHECK_EQ((int)h.Add(R(1, 7, 100700, 10.25, false, 0)), (int)ING_LATE);           // goi muon cua thoi ky cu
    REQUIRE(h.Current(c)); CHECK_EQ(c.epoch, (uint32_t)1);
    std::vector<TrackRecord> v = h.Records(); REQUIRE(v.size() == 4);
    CHECK_EQ(v[0].epoch, (uint32_t)0); CHECK_EQ(v[2].epoch, (uint32_t)0); CHECK_EQ(v[3].epoch, (uint32_t)1);
}
TEST(HST_15_tombstone_does_not_block_next_epoch_NEW, "HST-07") {
    TrackHistory h; h.Add(R(1, 7, 100000)); h.Terminate(R(1, 7, 100500));
    CHECK_EQ((int)h.Add(R(1, 7, 10, 10, true, 1)), (int)ING_NEWEST);                 // epoch moi > epoch tombstone
    CHECK(h.Alive());
}
TEST(HST_16_gap_counting, "HST-08") {                                             // gap = khoang > 1.5 * chu ky (5 s) giua 2 ban ghi lien tiep cung epoch
    TrackHistory h; const double v[] = { 0, 5000, 10000, 22000, 29000, 36500 };
    for (int i = 0; i < 6; ++i) h.Add(R(1, 7, v[i]));
    CHECK_EQ(h.Counters().gap, (uint64_t)1);                                         // 12000 > 7500; 7000, 7500 (khong vuot) khong tinh
    h.Add(R(1, 7, 15000));                                                           // goi muon lap vao khoang trong: khong tru gap da dem
    CHECK_EQ(h.Counters().gap, (uint64_t)1);
    h.Add(R(1, 7, 10, 10, false, 1)); CHECK_EQ(h.Counters().gap, (uint64_t)1);       // epoch moi khong tinh gap
}
TEST(HST_17_gap_scales_with_timescale, "HST-08") {
    HistoryConfig cfg; cfg.timeScale = 100; TrackHistory h(cfg);                    // chu ky 5 s -> 50 ms; nguong 75 ms
    h.Add(R(1, 7, 0)); h.Add(R(1, 7, 50)); h.Add(R(1, 7, 130));
    CHECK_EQ(h.Counters().gap, (uint64_t)1);
}
TEST(HST_18_stale_ghost_removed_without_tombstone, "HST-09") {
    TrackHistory h; TrackRecord a = R(1, 7, 1000); a.rxMonoUs = 0; h.Add(a);
    CHECK_EQ((int)h.Sweep(44900000), (int)SW_NONE); CHECK(h.Alive());
    CHECK_EQ((int)h.Sweep(45100000), (int)SW_STALE_REMOVED);                         // staleSec = 45
    CHECK(!h.Alive()); CHECK(!h.Tombstoned()); CHECK_EQ(h.Size(), (size_t)0); CHECK_EQ(h.Counters().staleRemoved, (uint64_t)1);
    TrackRecord b = R(1, 7, 500); b.rxMonoUs = 46000000;
    CHECK_EQ((int)h.Add(b), (int)ING_NEWEST);                                        // track "ma" khong co tombstone: UPD sau do duoc nhan
}
TEST(HST_19_any_accepted_packet_resets_stale_timer, "HST-09") {
    TrackHistory h; TrackRecord a = R(1, 7, 1000); a.rxMonoUs = 0; h.Add(a);
    TrackRecord late = R(1, 7, 500, 9.0); late.rxMonoUs = 40000000; CHECK_EQ((int)h.Add(late), (int)ING_LATE);
    CHECK_EQ((int)h.Sweep(50000000), (int)SW_NONE); CHECK(h.Alive());                // 10 s sau goi cuoi
    CHECK_EQ((int)h.Sweep(86000000), (int)SW_STALE_REMOVED);                         // 46 s sau goi cuoi
}
TEST(HST_20_stale_follows_timescale, "HST-09") {
    HistoryConfig cfg; cfg.timeScale = 100; TrackHistory h(cfg);                    // 45 s -> 0.45 s
    TrackRecord a = R(1, 7, 1000); a.rxMonoUs = 0; h.Add(a);
    CHECK_EQ((int)h.Sweep(400000), (int)SW_NONE); CHECK_EQ((int)h.Sweep(500000), (int)SW_STALE_REMOVED);
}
TEST(HST_21_tombstone_expiry, "HST-05") {
    TrackHistory h; TrackRecord t = R(1, 7, 2000); t.rxMonoUs = 0; h.Add(R(1, 7, 1000)); h.Terminate(t);
    CHECK_EQ((int)h.Sweep(119000000), (int)SW_NONE); CHECK(h.Tombstoned());
    CHECK_EQ((int)h.Sweep(121000000), (int)SW_FORGOTTEN); CHECK(!h.Tombstoned());   // tombstoneSec = 120
    TrackRecord u = R(1, 7, 1000); u.rxMonoUs = 122000000;
    CHECK_EQ((int)h.Add(u), (int)ING_NEWEST);                                        // het han: khong con chan
}

// ================= TBL: TrackTable =================
TEST(TBL_01_ingest_snapshot_fields_and_link_isolation, "HST-10") {
    TrackTable t;
    TrackRecord a = R(1, 5, 3000, 21.0, true); a.rxTimeMs = 3010; a.correctedTimeMs = 2990; a.quality = SYNC_ONEWAY; a.epoch = 0; a.rawRadarTime = 384000;
    CHECK_EQ((int)t.Ingest(a), (int)ING_NEWEST); CHECK_EQ((int)t.Ingest(R(2, 5, 4000, 22.0)), (int)ING_NEWEST);
    std::vector<HubTrack> s = t.Snapshot(); REQUIRE(s.size() == 2);
    CHECK_EQ(s[0].linkId, 1); CHECK_EQ((int)s[0].sac, 1); CHECK_EQ((int)s[0].sic, 2); CHECK_NEAR(s[0].t.latDeg, 21.0, 1e-9);
    CHECK_EQ(s[0].rawRadarTime, (uint32_t)384000); CHECK_NEAR(s[0].rxTimeMs, 3010, 1e-9); CHECK_NEAR(s[0].correctedTimeMs, 2990, 1e-9);
    CHECK_EQ((int)s[0].quality, (int)SYNC_ONEWAY);
    CHECK_EQ((int)t.Terminate(R(1, 5, 5000)), (int)ING_TERMINATED);                  // cung TN khac link khong de nhau
    s = t.Snapshot(); REQUIRE(s.size() == 1); CHECK_EQ(s[0].linkId, 2);
    CHECK_EQ(t.History(2, 5).size(), (size_t)1); CHECK_EQ(t.History(1, 5).size(), (size_t)0);
}
TEST(TBL_02_late_packet_does_not_change_current, "HST-02") {
    TrackTable t; t.Ingest(R(1, 5, 1000, 10.1)); t.Ingest(R(1, 5, 3000, 10.3));
    CHECK_EQ((int)t.Ingest(R(1, 5, 2000, 10.2)), (int)ING_LATE);
    std::vector<HubTrack> s = t.Snapshot(); REQUIRE(s.size() == 1); CHECK_NEAR(s[0].t.latDeg, 10.3, 1e-9);
    CHECK_STR(S(Raws(t.History(1, 5))), "1000,2000,3000"); CHECK_EQ(t.Stats(1).late, (uint64_t)1);
}
TEST(TBL_03_legacy_upsert_remove_and_override, "HST-10") {
    TrackTable t; LinkTrack lt; lt.tn = 9; lt.latDeg = 5; t.Upsert(1, 3, 4, lt);
    std::vector<HubTrack> s = t.Snapshot(); REQUIRE(s.size() == 1); CHECK_EQ((int)s[0].quality, (int)SYNC_NONE); CHECK_NEAR(s[0].correctedTimeMs, 0, 1e-9);
    t.Ingest(R(1, 9, 1000, 6.0)); s = t.Snapshot(); REQUIRE(s.size() == 1); CHECK_NEAR(s[0].t.latDeg, 6.0, 1e-9);
    CHECK(t.Remove(1, 9)); CHECK_EQ(t.Size(), (size_t)0); CHECK_EQ(t.History(1, 9).size(), (size_t)0);
}
TEST(TBL_04_depth_default_256_and_config, "HST-04") {
    TrackTable t; for (int k = 0; k < 300; ++k) t.Ingest(R(1, 5, k * 1000.0));
    CHECK_EQ(t.History(1, 5).size(), (size_t)256);
    TrackTable u; HistoryConfig c; c.depth = 8; u.SetConfig(c); CHECK_EQ(u.Config().depth, (size_t)8);
    for (int k = 0; k < 20; ++k) u.Ingest(R(1, 5, k * 1000.0));
    CHECK_EQ(u.History(1, 5).size(), (size_t)8);
}
TEST(TBL_05_sweep_removes_ghost_per_link_stats_persist, "HST-09") {
    TrackTable t; HistoryConfig c; c.timeScale = 100; t.SetConfig(c);               // stale 45 s -> 0.45 s
    TrackRecord a = R(1, 1, 1000); a.rxMonoUs = 0; TrackRecord b = R(2, 1, 1000); b.rxMonoUs = 0;
    t.Ingest(a); t.Ingest(b);
    CHECK_EQ(t.Sweep(1, 400000), (size_t)0); CHECK_EQ(t.Sweep(1, 600000), (size_t)1);
    std::vector<HubTrack> s = t.Snapshot(); REQUIRE(s.size() == 1); CHECK_EQ(s[0].linkId, 2);   // link 2 khong bi quet khi chi quet link 1
    CHECK_EQ(t.Stats(1).staleRemoved, (uint64_t)1); CHECK_EQ(t.Stats(2).staleRemoved, (uint64_t)0);
    CHECK_EQ(t.Sweep(2, 600000), (size_t)1); CHECK_EQ(t.Size(), (size_t)0); CHECK_EQ(t.Stats(1).staleRemoved, (uint64_t)1);
}
TEST(TBL_06_tombstone_expiry_via_table, "HST-05") {
    TrackTable t; TrackRecord x = R(1, 1, 2000); x.rxMonoUs = 0; t.Terminate(x);
    CHECK_EQ((int)t.Ingest(R(1, 1, 1000)), (int)ING_TOMBSTONED); CHECK_EQ(t.Size(), (size_t)0);
    t.Sweep(1, 121000000);
    TrackRecord u = R(1, 1, 1000); u.rxMonoUs = 121000000;
    CHECK_EQ((int)t.Ingest(u), (int)ING_NEWEST); CHECK_EQ(t.Size(), (size_t)1);
}
TEST(TBL_07_stats_aggregate_and_survive_clearlink, "HST-10") {
    TrackTable t;
    t.Ingest(R(1, 1, 1000)); t.Ingest(R(1, 1, 3000)); t.Ingest(R(1, 1, 2000));      // late 1
    t.Ingest(R(1, 2, 1000)); t.Ingest(R(1, 2, 1000));                                // dup 1
    t.Ingest(R(1, 3, 0)); t.Ingest(R(1, 3, 20000));                                  // gap 1
    t.Terminate(R(1, 3, 21000)); t.Terminate(R(1, 3, 22000));                        // terminated 1, dup +1
    t.Ingest(R(1, 3, 23000));                                                        // blocked 1
    LinkTrackStats s = t.Stats(1);
    CHECK_EQ(s.late, (uint64_t)1); CHECK_EQ(s.dup, (uint64_t)2); CHECK_EQ(s.gap, (uint64_t)1); CHECK_EQ(s.terminated, (uint64_t)1); CHECK_EQ(s.blocked, (uint64_t)1);
    CHECK_EQ(t.Stats(2).late, (uint64_t)0);
    CHECK_EQ(t.ClearLink(1), (size_t)2);                                             // TN 1, 2 con song (TN 3 da chet)
    CHECK_EQ(t.Stats(1).late, (uint64_t)1);                                          // bo dem khong mat
    CHECK_EQ((int)t.Ingest(R(1, 3, 23000)), (int)ING_NEWEST);                        // ClearLink xoa ca tombstone
}
TEST(TBL_08_invalid_tn_rejected, "HST-10") {
    TrackTable t;
    CHECK_EQ((int)t.Ingest(R(1, 0, 1000)), (int)ING_REJECTED); CHECK_EQ((int)t.Ingest(R(1, 4096, 1000)), (int)ING_REJECTED);
    CHECK_EQ((int)t.Ingest(R(1, 65535, 1000)), (int)ING_REJECTED); CHECK_EQ((int)t.Terminate(R(1, 0, 1000)), (int)ING_REJECTED);
    CHECK_EQ((int)t.Terminate(R(1, 4096, 1000)), (int)ING_REJECTED); CHECK_EQ(t.Size(), (size_t)0);
    CHECK_EQ((int)t.Ingest(R(1, 4095, 1000)), (int)ING_NEWEST); CHECK_EQ((int)t.Ingest(R(1, 1, 1000)), (int)ING_NEWEST);
}
TEST(TBL_09_thread_safety_smoke, "HST-10") {
    TrackTable t; std::atomic<bool> stop(false); std::vector<std::thread> th;
    for (int w = 0; w < 3; ++w) th.push_back(std::thread([&, w]() {
        unsigned seed = 11 + w; double raw = 0;
        while (!stop) { seed = seed * 1103515245u + 12345u; unsigned tn = 1 + (seed >> 8) % 20; raw += 10;
            if ((seed >> 4) % 5 == 0) t.Terminate(R(w + 1, tn, raw)); else t.Ingest(R(w + 1, tn, raw - ((seed >> 12) % 3) * 5, 10, (seed >> 6) % 7 == 0)); } }));
    th.push_back(std::thread([&]() { while (!stop) { t.Snapshot(); t.Sweep(1, 1); t.History(1, 3); t.Stats(2); } }));
    SleepMs(400); stop = true; for (size_t i = 0; i < th.size(); ++i) th[i].join();
    CHECK(t.Size() > 0 && t.Size() <= 60);
    std::vector<HubTrack> s = t.Snapshot(); std::set<uint32_t> keys; for (size_t i = 0; i < s.size(); ++i) keys.insert((s[i].linkId << 16) | s[i].t.tn);
    CHECK_EQ(keys.size(), s.size());
}

// ================= MRG: MergeAtTime =================
TEST(MRG_01_empty, "MRG-01") { CHECK(MergeAtTime(std::vector<HubTrack>(), 1000).empty()); }
TEST(MRG_02_sorted_by_corrected_time_across_radars, "MRG-01") {
    std::vector<HubTrack> v;
    v.push_back(HT(2, 1, 10, 100, 5000)); v.push_back(HT(1, 9, 10, 100, 3000)); v.push_back(HT(3, 4, 10, 100, 4000)); v.push_back(HT(1, 2, 10, 100, 5000));
    std::vector<MergedTrack> m = MergeAtTime(v, 6000); REQUIRE(m.size() == 4);
    CHECK_EQ(m[0].h.linkId, 1); CHECK_EQ(m[0].h.t.tn, 9); CHECK_EQ(m[1].h.linkId, 3);
    CHECK_EQ(m[2].h.linkId, 1); CHECK_EQ(m[2].h.t.tn, 2);                            // hoa: linkId, tn
    CHECK_EQ(m[3].h.linkId, 2);
    CHECK_NEAR(m[0].dtMs, 3000, 1e-9);
}
TEST(MRG_03_extrapolate_north, "MRG-02") {
    std::vector<HubTrack> v(1, HT(1, 1, 10.0, 100.0, 0, true, 250, 0));
    std::vector<MergedTrack> m = MergeAtTime(v, 1000); REQUIRE(m.size() == 1);
    CHECK(m[0].extrapolated); CHECK_NEAR(m[0].latDeg, 10.0 + 250.0 / M_PER_DEG, 1e-6); CHECK_NEAR(m[0].lonDeg, 100.0, 1e-9);
    CHECK_NEAR(m[0].h.t.latDeg, 10.0, 1e-12);                                       // ban ghi goc khong bi sua
}
TEST(MRG_04_extrapolate_east_at_lat60, "MRG-02") {
    std::vector<HubTrack> v(1, HT(1, 1, 60.0, 30.0, 0, true, 250, 90));
    std::vector<MergedTrack> m = MergeAtTime(v, 2000); REQUIRE(m.size() == 1);
    CHECK_NEAR(m[0].lonDeg, 30.0 + 500.0 / (M_PER_DEG * 0.5), 1e-6); CHECK_NEAR(m[0].latDeg, 60.0, 1e-9);
}
TEST(MRG_05_backward_in_time_and_heading_45, "MRG-02") {
    std::vector<HubTrack> v(1, HT(1, 1, 0.0, 0.0, 5000, true, 100, 45));
    std::vector<MergedTrack> m = MergeAtTime(v, 3000); REQUIRE(m.size() == 1);       // T som hon ban ghi 2 s: lui ve
    double d = 100.0 * 2 * std::sqrt(0.5);
    CHECK_NEAR(m[0].latDeg, -d / M_PER_DEG, 1e-6); CHECK_NEAR(m[0].lonDeg, -d / M_PER_DEG, 1e-6); CHECK_NEAR(m[0].dtMs, -2000, 1e-9);
    std::vector<HubTrack> w(1, HT(1, 1, 0.0, 0.0, 0, true, 100, 360)); std::vector<MergedTrack> nn = MergeAtTime(w, 1000); REQUIRE(nn.size() == 1); MergedTrack n = nn[0];   // 360 = Bac
    CHECK_NEAR(n.latDeg, 100.0 / M_PER_DEG, 1e-6); CHECK_NEAR(n.lonDeg, 0.0, 1e-9);
}
TEST(MRG_06_no_velocity_or_too_old_not_extrapolated, "MRG-02") {
    std::vector<HubTrack> v; v.push_back(HT(1, 1, 10, 100, 0, false)); v.push_back(HT(1, 2, 10, 100, 0, true, 250, 0));
    std::vector<MergedTrack> m = MergeAtTime(v, 61000);                              // |dt| = 61 s > maxExtrapMs mac dinh 60 s
    REQUIRE(m.size() == 2);
    for (size_t i = 0; i < 2; ++i) { CHECK(!m[i].extrapolated); CHECK_NEAR(m[i].latDeg, 10, 1e-12); CHECK_NEAR(m[i].lonDeg, 100, 1e-12); }
    std::vector<MergedTrack> k = MergeAtTime(v, 61000, 120000);                      // noi nguong: co ngoai suy cho ban ghi co van toc
    REQUIRE(k.size() == 2); CHECK(!k[0].extrapolated); CHECK(k[1].extrapolated); CHECK_NEAR(k[1].latDeg, 10 + 250.0 * 61 / M_PER_DEG, 1e-6);
}
TEST(MRG_07_two_radars_same_target_agree_at_T, "MRG-02") {
    const double v = 200, hdg = 90, lat = 20.0; const double dlonPerM = 1.0 / (M_PER_DEG * std::cos(lat * 3.14159265358979323846 / 180.0));
    std::vector<HubTrack> in;
    in.push_back(HT(1, 11, lat, 105.0, 0, true, v, hdg));                            // radar 1 thay luc t=0
    in.push_back(HT(2, 77, lat, 105.0 + v * 3 * dlonPerM, 3000, true, v, hdg));      // radar 2 thay luc t=3 s, da bay them 600 m
    std::vector<MergedTrack> m = MergeAtTime(in, 5000); REQUIRE(m.size() == 2);
    CHECK_EQ(m[0].h.linkId, 1); CHECK_EQ(m[1].h.linkId, 2);
    CHECK_NEAR(m[0].lonDeg, m[1].lonDeg, 2e-6); CHECK_NEAR(m[0].latDeg, m[1].latDeg, 2e-6);     // cung diem sau khi ngoai suy ve T
    CHECK_NEAR(m[0].lonDeg, 105.0 + v * 5 * dlonPerM, 2e-6);
}
TEST(MRG_08_longitude_wraps_over_dateline, "MRG-02") {
    std::vector<HubTrack> v(1, HT(1, 1, 0.0, 179.9995, 0, true, 100, 90));
    std::vector<MergedTrack> mm = MergeAtTime(v, 10000); REQUIRE(mm.size() == 1); MergedTrack m = mm[0];
    CHECK_NEAR(m.lonDeg, 179.9995 + 1000.0 / M_PER_DEG - 360.0, 1e-6);              // chuan hoa vao [-180, 180)
}
