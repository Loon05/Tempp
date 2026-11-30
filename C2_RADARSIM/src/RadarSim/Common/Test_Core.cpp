#include <cassert>
#include <cstdio>
#include "CTrack.h"
#include "CBlock.h"
#include "Control.h"
using namespace std::chrono;

int main() {
    // 1. Round-trip ma hoa/giai ma
    ast::Track a; a.tn = 1234; a.lat = 21.0285; a.lon = 105.8542; a.hdg = 135; a.spd = 220; a.altM = 9000;
    a.type = 3; a.iden = "VN123"; a.tq = 9; a.msg = ast::Msg::New;
    auto blk = ast::encodeBlock({a}, 7, 9, 3600.5);
    for (auto b : blk) printf("%02X ", b);
    printf("\n");
    std::vector<ast::Track> out; std::vector<std::pair<uint8_t,uint8_t>> src;
    assert(ast::decodeBlock(blk.data(), blk.size(), out, &src));
    assert(out.size() == 1 && src[0].first == 7 && src[0].second == 9);
    auto& r = out[0];
    printf("tn=%u lat=%.6f lon=%.6f hdg=%.2f spd=%.2f alt=%.1f type=%u iden=%s tq=%u msg=%d\n",
           r.tn, r.lat, r.lon, r.hdg, r.spd, r.altM, r.type, r.iden.c_str(), r.tq, (int)r.msg);
    assert(r.tn == 1234 && std::abs(r.lat - a.lat) < 1e-5 && std::abs(r.lon - a.lon) < 1e-5);
    assert(std::abs(r.hdg - 135) < 0.5 && std::abs(r.spd - 220) < 0.3 && std::abs(r.altM - 9000) < 8);
    assert(r.iden == "VN123" && r.type == 3 && r.tq == 9 && r.msg == ast::Msg::New);
    ast::Track d = a; d.msg = ast::Msg::Del; std::vector<ast::Track> o2;
    auto b2 = ast::encodeBlock({d, a}, 7, 9, 1.0);
    assert(ast::decodeBlock(b2.data(), b2.size(), o2) && o2.size() == 2 && o2[0].msg == ast::Msg::Del);
    assert(!ast::decodeBlock(blk.data(), blk.size() - 3, o2));          // cat bot -> bao loi, khong crash

    // 2. Lap lich: 300 quy dao, 20/goi/giay
    CC_Track tr; std::map<uint32_t, C2_SendState> st;
    for (int i = 1; i <= 300; ++i) { C2_Track t; t.d.tn = i; t.d.msg = ast::Msg::New; assert(tr.Add(t)); }
    { C2_Track t; t.d.tn = 999; assert(!tr.Add(t)); }                   // qua 300
    C2_Time now = C2_Clock::now(); int newCnt = 0, sec = 0;
    for (; sec < 15; ++sec) {                                           // 15 giay dau: chi New
        std::vector<ast::Track> p; tr.Pick(st, now + seconds(sec), 20, p);
        assert(p.size() == 20); for (auto& t : p) { assert(t.msg == ast::Msg::New); ++newCnt; }
    }
    assert(newCnt == 300);
    { std::map<int,int> last;                                           // trang thai on dinh: 20/giay, moi quy dao cach >= 15s
      for (int k = 0; k < 15; ++k) last[k] = 0;
      std::map<int,int> lastSend; for (int i = 1; i <= 300; ++i) lastSend[i] = (i - 1) / 20;
      for (int s2 = 15; s2 < 60; ++s2) {
          std::vector<ast::Track> p; tr.Pick(st, now + seconds(s2), 20, p);
          assert(p.size() == 20);
          for (auto& t : p) { assert(t.msg == ast::Msg::Upd); assert(s2 - lastSend[t.tn] >= C2_RESEND_SEC); lastSend[t.tn] = s2; }
      } }
    // 3. Xoa -> Del 2 lan roi dung
    assert(tr.Remove(5)); int delCnt = 0;
    for (int k = 0; k < 4; ++k) { std::vector<ast::Track> p; tr.Pick(st, now + seconds(60 + k), 20, p);
        for (auto& t : p) if (t.tn == 5) { assert(t.msg == ast::Msg::Del); ++delCnt; } }
    assert(delCnt == 2);
    assert(tr.Snapshot().size() == 299 && tr.Snapshot(true).size() == 300);
    tr.GcDeleted(C2_Clock::now() + seconds(C2_DEL_HOLD_SEC + 1)); assert(tr.Size() == 299);

    // 4. Center: Upsert / Del / Stale
    CC_Track c; C2_Track t; t.sac = 7; t.sic = 9; t.d.tn = 1; t.d.msg = ast::Msg::New; c.Upsert(t);
    t.d.msg = ast::Msg::Upd; t.d.hdg = 10; c.Upsert(t); assert(c.Size() == 1);
    assert(c.PurgeStale(C2_Clock::now() + seconds(C2_STALE_SEC + 1)) == 1);
    c.Upsert(t); t.d.msg = ast::Msg::Del; c.Upsert(t); assert(c.Size() == 0);

    // 5. Control + Block
    auto cm = ctl::build(ctl::ConnectAck, ctl::u16(10003)); uint8_t m; std::vector<uint8_t> pl;
    assert(ctl::parse(cm.data(), cm.size(), m, pl) && m == ctl::ConnectAck && ctl::rd16(pl) == 10003);
    CC_Block lg; for (int i = 0; i < C2_BLOCK_LOG_MAX + 10; ++i) lg.Add(C2_Dir::Tx, "127.0.0.1", 10000, blk.data(), blk.size());
    assert(lg.Size() == C2_BLOCK_LOG_MAX); C2_Block cb; lg.At(0, cb); printf("%s\n", cb.Hex().c_str());
    printf("ALL TESTS PASSED\n");
}
