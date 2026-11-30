// TestsHub.cpp - C2Hub (cau hinh/INI) va tich hop PurServer that <-> C2Client/C2Hub that tren loopback.
// Cong dung: 18000..18499 (3 radar 18000/18100/18200 + ...), 19000..19319 (16 radar, buoc 20).
#include "RawNet.h"
#include "link/C2Hub.h"
#include "link/PurServer.h"
#include <cstdio>
#include <atomic>
#include <fstream>
#include <map>
#include <set>
#include <thread>

using namespace lnk;

namespace {

const double LSB_DEG = 180.0 / 8388608.0;

struct Radar {
    TrackStore st; PurServer srv; PurConfig cfg; EventLog ev; PacketLog pk;
    Radar(uint16_t base, unsigned sic, double scale) { cfg.requestPort = base; cfg.sac = 1; cfg.sic = (uint8_t)sic; cfg.timeScale = scale; }
    bool Start() { return srv.Start(cfg, &st, &ev, &pk); }
    void Fill(double latBase, unsigned n) {
        for (unsigned tn = 1; tn <= n; ++tn) { LinkTrack t; t.tn = (uint16_t)tn; t.latDeg = latBase + tn * 0.01; t.lonDeg = 100 + tn * 0.01; st.Upsert(t); }
    }
};

RadarConfig RC(const char* name, const char* ip, unsigned port, bool en = true) {
    RadarConfig r; r.name = name; r.ip = ip; r.port = (uint16_t)port; r.enabled = en; return r;
}
size_t CountState(C2Hub& h, LinkState s) { size_t n = 0; std::vector<LinkInfo> v = h.Links(); for (size_t i = 0; i < v.size(); ++i) if (v[i].state == s) ++n; return n; }
bool AllStreaming(C2Hub& h, size_t n) { return h.Links().size() == n && CountState(h, LINK_STREAMING) == n; }
size_t LinkTracks(C2Hub& h, int id) { size_t n = 0; std::vector<HubTrack> v = h.Tracks(); for (size_t i = 0; i < v.size(); ++i) if (v[i].linkId == id) ++n; return n; }
bool FindTrack(C2Hub& h, int id, unsigned tn, HubTrack& out) { std::vector<HubTrack> v = h.Tracks(); for (size_t i = 0; i < v.size(); ++i) if (v[i].linkId == id && v[i].t.tn == tn) { out = v[i]; return true; } return false; }

std::string ReadAll(const std::string& p) { std::ifstream f(p.c_str(), std::ios::binary); std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); return s; }
void WriteAll(const std::string& p, const std::string& s) { std::ofstream f(p.c_str(), std::ios::binary); f << s; }

} // namespace

TEST(HUB_01_add_remove_validation, "HUB-01") {
    C2Hub h;
    CHECK_EQ(h.AddRadar(RC("A", "10.0.0.1", 8000)), 1);
    CHECK_EQ(h.AddRadar(RC("B", "10.0.0.2", 8000)), 2);
    CHECK_EQ(h.AddRadar(RC("dup", "10.0.0.2", 8000)), -1);                       // trung (ip, port)
    CHECK_EQ(h.AddRadar(RC("same ip other port", "10.0.0.2", 8100)), 3);         // cung IP khac cong -> radar khac
    CHECK_EQ(h.AddRadar(RC("x", "300.1.1.1", 8000)), -1);                        // IP sai (C-09)
    CHECK_EQ(h.AddRadar(RC("x", "", 8000)), -1);
    CHECK_EQ(h.AddRadar(RC("x", "1.2.3", 8000)), -1);
    CHECK_EQ(h.AddRadar(RC("x", "1.2.3.4.5", 8000)), -1);
    CHECK_EQ(h.AddRadar(RC("x", "10.0.0.9", 0)), -1);                            // cong 0
    CHECK_EQ(h.Links().size(), (size_t)3);
    CHECK(h.RemoveRadar(1)); CHECK(!h.RemoveRadar(1)); CHECK(!h.RemoveRadar(99));
    CHECK_EQ(h.AddRadar(RC("D", "10.0.0.4", 8000)), 4);                          // linkId khong tai dung
    CHECK(h.SetEnabled(2, false)); CHECK(!h.SetEnabled(99, true));
    LinkInfo li; REQUIRE(h.GetLink(2, li)); CHECK(!li.cfg.enabled); CHECK_STR(li.cfg.name, "B"); CHECK(li.state == LINK_IDLE);
    CHECK(!h.GetLink(1, li));
    CHECK(!h.IsRunning()); CHECK_EQ(h.TrackCount(), (size_t)0);
    for (int i = 0; i < 40; ++i) h.AddRadar(RC("fill", ("10.1.0." + std::to_string(i + 1)).c_str(), 8000));
    CHECK_EQ(h.Links().size(), (size_t)MAX_LINKS);                               // toi da 32 lien ket
    CHECK_EQ(h.AddRadar(RC("over", "10.2.0.1", 8000)), -1);
    std::vector<LinkInfo> v = h.Links(); for (size_t i = 1; i < v.size(); ++i) CHECK(v[i - 1].linkId < v[i].linkId);   // sap theo linkId
    CenterConfig c; c.bindIp = "999.0.0.1"; h.SetCenter(c);
    CHECK(!h.Start()); CHECK(!h.IsRunning());                                    // bindIp sai
}

TEST(HUB_02_ini_roundtrip, "HUB-02") {
    const std::string p1 = "hub_rt1.ini", p2 = "hub_rt2.ini";
    C2Hub a; CenterConfig c; c.uid = 3; c.bindIp = "127.0.0.1"; c.timeScale = 2.5; a.SetCenter(c);
    RadarConfig r3 = RC("R3", "127.0.0.1", 9000); r3.localPort = 15000;
    a.AddRadar(RC("Đài radar Hà Nội", "192.168.1.10", 8000)); a.AddRadar(RC("Radar 2", "10.0.0.7", 8100, false)); a.AddRadar(r3);
    REQUIRE(a.SaveIni(p1));
    std::string t = ReadAll(p1);
    CHECK(t.find("[Center]") != std::string::npos); CHECK(t.find("Uid=3") != std::string::npos);
    CHECK(t.find("BindIp=127.0.0.1") != std::string::npos); CHECK(t.find("TimeScale=2.5") != std::string::npos);
    CHECK(t.find("[Radar1]") != std::string::npos); CHECK(t.find("Name=Đài radar Hà Nội") != std::string::npos);   // UTF-8 giu nguyen byte
    CHECK(t.find("Ip=192.168.1.10") != std::string::npos); CHECK(t.find("Port=8000") != std::string::npos);
    CHECK(t.find("[Radar2]") != std::string::npos); CHECK(t.find("Enabled=0") != std::string::npos);
    CHECK(t.find("[Radar3]") != std::string::npos); CHECK(t.find("[Radar4]") == std::string::npos);
    C2Hub b; b.AddRadar(RC("se bi thay the", "1.1.1.1", 1));
    REQUIRE(b.LoadIni(p1));
    CenterConfig cb = b.Center(); CHECK_EQ((int)cb.uid, 3); CHECK_STR(cb.bindIp, "127.0.0.1"); CHECK_NEAR(cb.timeScale, 2.5, 1e-9);
    std::vector<LinkInfo> v = b.Links(); REQUIRE(v.size() == 3);
    CHECK_STR(v[0].cfg.name, "Đài radar Hà Nội"); CHECK_STR(v[0].cfg.ip, "192.168.1.10"); CHECK_EQ(v[0].cfg.port, 8000); CHECK(v[0].cfg.enabled);
    CHECK_STR(v[1].cfg.name, "Radar 2"); CHECK_STR(v[1].cfg.ip, "10.0.0.7"); CHECK_EQ(v[1].cfg.port, 8100); CHECK(!v[1].cfg.enabled);
    CHECK_STR(v[2].cfg.ip, "127.0.0.1"); CHECK_EQ(v[2].cfg.port, 9000); CHECK_EQ(v[2].cfg.localPort, 15000);
    CHECK_EQ(v[0].linkId, 1); CHECK_EQ(v[2].linkId, 3);
    REQUIRE(b.SaveIni(p2)); CHECK_STR(ReadAll(p2), t);                           // luu lai -> giong het
    std::remove(p1.c_str()); std::remove(p2.c_str());
}

TEST(HUB_03_ini_tolerant_parse, "HUB-03") {
    const std::string p = "hub_tol.ini";
    WriteAll(p, "; chu thich\r\n# chu thich 2\r\n[Center]\r\nUid = 4\r\nBindIp = \r\nTimeScale = 0\r\n\r\n"
                "[Radar1]\r\nName=OK1\r\nIp=10.0.0.1\r\nPort=8001\r\n"
                "[Radar2]\r\nName=NoIp\r\nPort=8002\r\n"
                "[Radar3]\r\nName=BadPort\r\nIp=10.0.0.3\r\nPort=70000\r\n"
                "[Radar4]\r\nName=BadPortText\r\nIp=10.0.0.4\r\nPort=abc\r\n"
                "[Radar5]\r\nName=BadIp\r\nIp=999.1.1.1\r\nPort=8005\r\n"
                "[Radar7]\r\nName=Gap\r\nIp=10.0.0.7\r\nPort=8007\r\nEnabled=0\r\n"
                "[Radar8]\r\nIp=10.0.0.8\r\n");
    C2Hub h; REQUIRE(h.LoadIni(p));
    CenterConfig c = h.Center(); CHECK_EQ((int)c.uid, 4); CHECK_STR(c.bindIp, ""); CHECK_NEAR(c.timeScale, 1.0, 1e-9);   // TimeScale<=0 -> 1
    std::vector<LinkInfo> v = h.Links(); REQUIRE(v.size() == 3);                  // muc 2,3,4,5 bi bo (thieu/sai Ip, Port)
    CHECK_STR(v[0].cfg.name, "OK1"); CHECK(v[0].cfg.enabled); CHECK_EQ(v[0].cfg.port, 8001);          // Enabled mac dinh = 1
    CHECK_STR(v[1].cfg.name, "Gap"); CHECK(!v[1].cfg.enabled);
    CHECK_STR(v[2].cfg.name, "Radar8"); CHECK_EQ(v[2].cfg.port, 8000); CHECK(v[2].cfg.enabled);        // Name mac dinh = ten muc, Port mac dinh 8000
    CHECK_EQ(v[0].linkId, 1); CHECK_EQ(v[1].linkId, 2); CHECK_EQ(v[2].linkId, 3);                    // danh so lai lien tuc
    REQUIRE(h.LoadIni(p)); CHECK_EQ(h.Links().size(), (size_t)3);                 // nap lai = thay the, khong cong don
    CHECK(!h.LoadIni("khong_ton_tai_12345.ini")); CHECK_EQ(h.Links().size(), (size_t)3);              // that bai -> giu nguyen
    WriteAll(p, "[Center]\nUid=999\nTimeScale=abc\n[Radar1]\nIp=10.0.0.1\n");
    C2Hub g; REQUIRE(g.LoadIni(p)); CHECK_EQ((int)g.Center().uid, 2); CHECK_NEAR(g.Center().timeScale, 1.0, 1e-9);   // gia tri sai -> mac dinh
    CHECK_EQ(g.Links().size(), (size_t)1);
    std::remove(p.c_str());
}

TEST(INT_01_three_radars_tn_overlap, "INT-01") {
    Radar r1(18000, 11, 20), r2(18100, 12, 20), r3(18200, 13, 20);
    r1.Fill(10, 5); r2.Fill(20, 5); r3.Fill(30, 5);
    REQUIRE(r1.Start()); REQUIRE(r2.Start()); REQUIRE(r3.Start());
    C2Hub h; CenterConfig c; c.timeScale = 20; c.bindIp = "127.0.0.1"; h.SetCenter(c);
    REQUIRE(h.AddRadar(RC("R1", "127.0.0.1", 18000)) == 1); REQUIRE(h.AddRadar(RC("R2", "127.0.0.1", 18100)) == 2); REQUIRE(h.AddRadar(RC("R3", "127.0.0.1", 18200)) == 3);
    REQUIRE(h.Start());
    CHECK(WaitFor([&]() { return AllStreaming(h, 3); }, 6000));
    CHECK(WaitFor([&]() { return h.TrackCount() == 15; }, 3000));                // TN 1..5 trung nhau o ca 3 radar, khong de nhau
    std::vector<LinkInfo> L = h.Links(); REQUIRE(L.size() == 3);
    std::set<unsigned> lp;
    for (size_t i = 0; i < 3; ++i) {
        lp.insert(L[i].localPort); CHECK(L[i].localPort != 0); CHECK_EQ(L[i].remotePort, 18001 + 100 * (int)i);
        CHECK_EQ((int)L[i].sic, 11 + (int)i); CHECK_EQ((int)L[i].sac, 1); CHECK_EQ(L[i].trackCount, (size_t)5);
        for (unsigned tn = 1; tn <= 5; ++tn) {
            HubTrack t; if (!FindTrack(h, L[i].linkId, tn, t)) { ReportFail("thieu (link,tn)", __FILE__, __LINE__); continue; }
            CHECK_NEAR(t.t.latDeg, 10 * (i + 1) + tn * 0.01, LSB_DEG); CHECK_NEAR(t.t.lonDeg, 100 + tn * 0.01, LSB_DEG);
            CHECK_EQ((int)t.sic, 11 + (int)i);
        }
    }
    CHECK_EQ(lp.size(), (size_t)3);                                              // moi lien ket 1 socket rieng
    CHECK_EQ(r1.srv.SessionCount(), (size_t)1); CHECK_EQ(r2.srv.SessionCount(), (size_t)1); CHECK_EQ((int)r1.srv.Sessions()[0].uid, 2);
    LinkTrack t3; t3.tn = 3; t3.latDeg = 55.0; t3.lonDeg = 100.03; r1.st.Upsert(t3);
    CHECK(WaitFor([&]() { HubTrack a; return FindTrack(h, 1, 3, a) && std::fabs(a.t.latDeg - 55.0) < 2 * LSB_DEG; }, 2000));
    HubTrack o; REQUIRE(FindTrack(h, 2, 3, o)); CHECK_NEAR(o.t.latDeg, 20.03, LSB_DEG);   // TN trung o radar khac khong doi
    r1.st.Remove(3);
    CHECK(WaitFor([&]() { HubTrack a; return !FindTrack(h, 1, 3, a); }, 2000));
    CHECK(FindTrack(h, 2, 3, o)); CHECK(FindTrack(h, 3, 3, o)); CHECK_EQ(h.TrackCount(), (size_t)14);
}

TEST(INT_02_radar_dies_and_returns, "INT-02") {
    Radar r1(18000, 11, 100), r2(18100, 12, 100), r3(18200, 13, 100);
    r1.Fill(10, 5); r2.Fill(20, 5); r3.Fill(30, 5);
    REQUIRE(r1.Start()); REQUIRE(r2.Start()); REQUIRE(r3.Start());
    C2Hub h; CenterConfig c; c.timeScale = 100; h.SetCenter(c);
    h.AddRadar(RC("R1", "127.0.0.1", 18000)); h.AddRadar(RC("R2", "127.0.0.1", 18100)); h.AddRadar(RC("R3", "127.0.0.1", 18200));
    REQUIRE(h.Start());
    REQUIRE(WaitFor([&]() { return AllStreaming(h, 3) && h.TrackCount() == 15; }, 6000));
    r2.srv.Stop();                                                               // radar 2 chet dot ngot
    size_t min1 = 99, min3 = 99; bool othersAlways = true; int64_t t0 = NowMsT(), tClear = 0;
    while (NowMsT() - t0 < 2200) {
        min1 = (std::min)(min1, LinkTracks(h, 1)); min3 = (std::min)(min3, LinkTracks(h, 3));
        LinkInfo a, b; if (!h.GetLink(1, a) || !h.GetLink(3, b) || a.state != LINK_STREAMING || b.state != LINK_STREAMING) othersAlways = false;
        if (!tClear && LinkTracks(h, 2) == 0) tClear = NowMsT();
        SleepMs(20);
    }
    CHECK(tClear != 0); CHECK(tClear - t0 >= 350); CHECK(tClear - t0 <= 1600);                   // stale 45 s/100 = 0,45 s (CLK-13)
    CHECK_EQ(min1, (size_t)5); CHECK_EQ(min3, (size_t)5); CHECK(othersAlways);   // radar khac khong bi anh huong
    REQUIRE(r2.Start());                                                         // radar song lai
    CHECK(WaitFor([&]() { LinkInfo l; return h.GetLink(2, l) && l.state == LINK_STREAMING && LinkTracks(h, 2) == 5; }, 8000));
    CHECK_EQ(h.TrackCount(), (size_t)15);
    CHECK(h.Events().Size() >= 1);
}

TEST(INT_03_center_starts_before_radar, "INT-03") {
    Radar r1(18000, 11, 100), r2(18100, 12, 100), r3(18200, 13, 100);
    r1.Fill(10, 3); r2.Fill(20, 3); r3.Fill(30, 3);
    C2Hub h; CenterConfig c; c.timeScale = 100; h.SetCenter(c);
    h.AddRadar(RC("R1", "127.0.0.1", 18000)); h.AddRadar(RC("R2", "127.0.0.1", 18100)); h.AddRadar(RC("R3", "127.0.0.1", 18200));
    REQUIRE(h.Start());                                                          // radar chua len: ICMP port-unreachable lien tuc
    SleepMs(900);
    CHECK(h.IsRunning()); CHECK_EQ(CountState(h, LINK_CONNECTING), (size_t)3); CHECK_EQ(h.TrackCount(), (size_t)0);
    REQUIRE(r1.Start()); REQUIRE(r2.Start()); REQUIRE(r3.Start());
    CHECK(WaitFor([&]() { return AllStreaming(h, 3); }, 6000));
    CHECK(WaitFor([&]() { return h.TrackCount() == 9; }, 2000));
}

TEST(INT_04_two_centers_different_uid, "INT-04") {
    Radar r(18300, 21, 20); r.Fill(10, 4); REQUIRE(r.Start());
    CenterConfig ca, cb; ca.uid = 2; cb.uid = 3; ca.timeScale = cb.timeScale = 20; ca.bindIp = cb.bindIp = "127.0.0.1";
    std::unique_ptr<C2Hub> a(new C2Hub), b(new C2Hub);
    a->SetCenter(ca); b->SetCenter(cb); a->AddRadar(RC("R", "127.0.0.1", 18300)); b->AddRadar(RC("R", "127.0.0.1", 18300));
    REQUIRE(a->Start()); REQUIRE(b->Start());
    CHECK(WaitFor([&]() { return AllStreaming(*a, 1) && AllStreaming(*b, 1); }, 4000));
    CHECK_EQ(r.srv.SessionCount(), (size_t)2);
    std::set<int> uids; std::vector<PurSessionInfo> s = r.srv.Sessions(); for (size_t i = 0; i < s.size(); ++i) uids.insert(s[i].uid);
    CHECK(uids.count(2) == 1 && uids.count(3) == 1);
    CHECK(WaitFor([&]() { return a->TrackCount() == 4 && b->TrackCount() == 4; }, 2000));
    a->Stop();                                                                   // center A ngat sach
    CHECK(WaitFor([&]() { return r.srv.SessionCount() == 1; }, 2000));
    CHECK(AllStreaming(*b, 1));
    LinkTrack t; t.tn = 2; t.latDeg = 60; t.lonDeg = 101; r.st.Upsert(t);
    CHECK(WaitFor([&]() { HubTrack x; return FindTrack(*b, 1, 2, x) && std::fabs(x.t.latDeg - 60) < 2 * LSB_DEG; }, 2000));
}

TEST(INT_05_two_centers_same_uid_refresh, "INT-05") {
    Radar r(18320, 21, 20); r.Fill(10, 2); REQUIRE(r.Start());
    CenterConfig c; c.uid = 2; c.timeScale = 20; c.bindIp = "127.0.0.1";
    C2Hub a, b; a.SetCenter(c); b.SetCenter(c); a.AddRadar(RC("R", "127.0.0.1", 18320)); b.AddRadar(RC("R", "127.0.0.1", 18320));
    REQUIRE(a.Start()); SleepMs(300); REQUIRE(b.Start());
    CHECK(WaitFor([&]() { LinkInfo l; return b.GetLink(1, l) && (l.state == LINK_SESSION || l.state == LINK_STREAMING); }, 3000));
    CHECK_EQ(r.srv.SessionCount(), (size_t)1);                                   // cung (UID, IP) -> lam moi, khong tao phien thu 2
    LinkInfo la, lb; REQUIRE(a.GetLink(1, la)); REQUIRE(b.GetLink(1, lb));
    CHECK_EQ(la.remotePort, 18321); CHECK_EQ(lb.remotePort, 18321);
}

TEST(INT_06_sixteen_radars_one_hub, "INT-06") {
    const int N = 16;
    std::vector<std::unique_ptr<Radar> > rs;
    for (int i = 0; i < N; ++i) { rs.push_back(std::unique_ptr<Radar>(new Radar((uint16_t)(19000 + 20 * i), 100 + i, 100))); rs[i]->Fill(5 + i, 3); REQUIRE(rs[i]->Start()); }
    C2Hub h; CenterConfig c; c.timeScale = 100; h.SetCenter(c);
    for (int i = 0; i < N; ++i) REQUIRE(h.AddRadar(RC(("R" + std::to_string(i + 1)).c_str(), "127.0.0.1", 19000 + 20 * i)) == i + 1);
    REQUIRE(h.Start());
    CHECK(WaitFor([&]() { return AllStreaming(h, N); }, 8000));
    CHECK(WaitFor([&]() { return h.TrackCount() == (size_t)(3 * N); }, 3000));   // 16 x 3, TN trung nhau van du 48
    std::vector<LinkInfo> L = h.Links(); REQUIRE(L.size() == (size_t)N);
    for (int i = 0; i < N; ++i) { CHECK_EQ(L[i].linkId, i + 1); CHECK_EQ((int)L[i].sic, 100 + i); CHECK_EQ(L[i].trackCount, (size_t)3); CHECK_EQ(rs[i]->srv.SessionCount(), (size_t)1); }
    int64_t t0 = NowMsT(); h.Stop(); int64_t el = NowMsT() - t0;
    CHECK(el < 4000);                                                            // ngat dong thoi, khong cong don 16 x timeout
    CHECK(!h.IsRunning()); CHECK_EQ(h.TrackCount(), (size_t)0); CHECK(h.Tracks().empty());
    for (int i = 0; i < N; ++i) { Radar* rp = rs[i].get(); CHECK(WaitFor([rp]() { return rp->srv.SessionCount() == 0; }, 1500)); }   // moi phien duoc ngat sach
}

TEST(INT_07_runtime_add_disable_remove, "INT-07") {
    Radar a(18400, 31, 50), b(18420, 32, 50), cR(18440, 33, 50);
    a.Fill(10, 3); b.Fill(20, 3); cR.Fill(30, 3);
    REQUIRE(a.Start()); REQUIRE(b.Start()); REQUIRE(cR.Start());
    C2Hub h; CenterConfig c; c.timeScale = 50; h.SetCenter(c);
    REQUIRE(h.AddRadar(RC("A", "127.0.0.1", 18400)) == 1);
    REQUIRE(h.AddRadar(RC("C off", "127.0.0.1", 18440, false)) == 2);            // tat san -> khong ket noi
    REQUIRE(h.Start());
    CHECK(WaitFor([&]() { LinkInfo l; return h.GetLink(1, l) && l.state == LINK_STREAMING; }, 3000));
    LinkInfo lc; REQUIRE(h.GetLink(2, lc)); CHECK(lc.state == LINK_IDLE); CHECK_EQ(cR.srv.SessionCount(), (size_t)0);
    int idB = h.AddRadar(RC("B", "127.0.0.1", 18420)); CHECK_EQ(idB, 3);         // them luc dang chay
    CHECK(WaitFor([&]() { LinkInfo l; return h.GetLink(idB, l) && l.state == LINK_STREAMING && l.trackCount == 3; }, 3000));
    CHECK(h.SetEnabled(1, false));                                               // tat radar A
    CHECK(WaitFor([&]() { LinkInfo l; return h.GetLink(1, l) && l.state == LINK_IDLE && LinkTracks(h, 1) == 0; }, 2000));
    CHECK(WaitFor([&]() { return a.srv.SessionCount() == 0; }, 1500));           // ngat sach phia radar
    LinkInfo lb; REQUIRE(h.GetLink(idB, lb)); CHECK(lb.state == LINK_STREAMING); CHECK_EQ(LinkTracks(h, idB), (size_t)3);   // B khong bi anh huong
    CHECK(h.SetEnabled(1, true));                                                // bat lai
    CHECK(WaitFor([&]() { LinkInfo l; return h.GetLink(1, l) && l.state == LINK_STREAMING && LinkTracks(h, 1) == 3; }, 4000));
    CHECK(h.SetEnabled(2, true));                                                // bat C
    CHECK(WaitFor([&]() { LinkInfo l; return h.GetLink(2, l) && l.state == LINK_STREAMING; }, 4000));
    CHECK(h.RemoveRadar(idB));
    LinkInfo gone; CHECK(!h.GetLink(idB, gone)); CHECK_EQ(LinkTracks(h, idB), (size_t)0);
    CHECK(WaitFor([&]() { return b.srv.SessionCount() == 0; }, 1500));
    CHECK_EQ(h.Links().size(), (size_t)2);
}

TEST(INT_08_uid_rejected_by_radar, "INT-08") {
    Radar r(18460, 41, 100); r.Fill(10, 2); REQUIRE(r.Start());
    C2Hub h; CenterConfig c; c.uid = 9; c.timeScale = 100; h.SetCenter(c);        // UID 9 khong nam trong {1,2,3,4}
    h.AddRadar(RC("R", "127.0.0.1", 18460));
    REQUIRE(h.Start());
    SleepMs(1200);
    CHECK_EQ(r.srv.SessionCount(), (size_t)0); CHECK(r.srv.Stats().txRej >= 2);  // bi REJ_CONNECT, thu lai theo lich
    LinkInfo l; REQUIRE(h.GetLink(1, l)); CHECK(l.state == LINK_CONNECTING); CHECK_EQ(h.TrackCount(), (size_t)0);
    CHECK(h.IsRunning());
    std::vector<LinkEvent> e = h.Events().Snapshot(); CHECK(!e.empty());
    bool any = false; for (size_t i = 0; i < e.size(); ++i) if (e[i].linkId == 1 && !e[i].text.empty()) any = true; CHECK(any);
}

TEST(INT_09_hub_packet_and_event_logs, "INT-09") {
    Radar r(18480, 51, 20); r.Fill(10, 2); REQUIRE(r.Start());
    C2Hub h; CenterConfig c; c.timeScale = 20; h.SetCenter(c); h.AddRadar(RC("R", "127.0.0.1", 18480));
    CHECK_EQ(h.Packets().Capacity(), (size_t)5000); CHECK_EQ(h.Events().Capacity(), (size_t)500);
    REQUIRE(h.Start());
    CHECK(WaitFor([&]() { return AllStreaming(h, 1) && h.TrackCount() == 2; }, 3000));
    bool tx = false, rx = false;
    std::vector<PacketRec> p = h.Packets().Snapshot();
    for (size_t i = 0; i < p.size(); ++i) {
        if (p[i].tx && p[i].linkId == 1 && p[i].port == 18480 && p[i].data.size() == 9 && p[i].data[0] == 0x3D && p[i].data[4] == 0x11) tx = true;
        if (!p[i].tx && p[i].linkId == 1 && !p[i].data.empty() && p[i].data[0] == 0x3E) rx = true;
    }
    CHECK(tx); CHECK(rx);
    CHECK(h.Events().Size() >= 1);
}

TEST(INT_10_hub_stop_start_idempotent, "INT-10") {
    Radar r(18500, 61, 50); r.Fill(10, 2); REQUIRE(r.Start());
    C2Hub h; CenterConfig c; c.timeScale = 50; h.SetCenter(c); h.AddRadar(RC("R", "127.0.0.1", 18500));
    REQUIRE(h.Start()); CHECK(h.Start());                                        // Start khi dang chay: true, khong mo them
    CHECK(WaitFor([&]() { return AllStreaming(h, 1) && h.TrackCount() == 2; }, 3000));
    CHECK_EQ(r.srv.SessionCount(), (size_t)1);
    h.Stop(); h.Stop();
    CHECK(!h.IsRunning()); CHECK_EQ(h.TrackCount(), (size_t)0); CHECK_EQ(h.Links().size(), (size_t)1);   // cau hinh con nguyen
    CHECK(WaitFor([&]() { return r.srv.SessionCount() == 0; }, 1500));
    REQUIRE(h.Start());                                                          // chay lai duoc
    CHECK(WaitFor([&]() { return AllStreaming(h, 1) && h.TrackCount() == 2; }, 3000));
}

// ---- B1: 2 test do (HUB_09, HUB_10), kiem tra 2 loi that cua LinkLib ----

// HUB_09 (req "HUB-02/HST-10"): LoadIni thay toan bo danh sach va danh lai linkId tu 1;
// Stats (TrackTable::acc_) theo linkId phai reset — link 1 moi khong duoc nhan so lieu cua link 1 cu.
TEST(HUB_09_stats_reset_on_loadini, "HUB-02/HST-10") {
    const std::string ini = "hub_b1_stats.ini";
    std::remove(ini.c_str());
    Radar a(17820, 1, 50); a.Fill(10, 2); REQUIRE(a.Start());
    C2Hub h; CenterConfig c; c.timeScale = 50; h.SetCenter(c);
    REQUIRE(h.AddRadar(RC("A", "127.0.0.1", 17820)) == 1);
    REQUIRE(h.Start());
    REQUIRE(WaitFor([&]() { LinkInfo l; return h.GetLink(1, l) && l.state == LINK_STREAMING; }, 4000));
    REQUIRE(WaitFor([&]() { return h.TrackCount() == 2; }, 3000));
    a.st.Remove(1);                                                              // radar xoa TN 1 -> TSE -> link 1 cu co terminated = 1
    REQUIRE(WaitFor([&]() { LinkInfo l; return h.GetLink(1, l) && l.hist.terminated == 1; }, 3000));
    WriteAll(ini, "[Center]\r\nUid=2\r\nTimeScale=50\r\n\r\n[Radar1]\r\nName=B\r\nIp=127.0.0.1\r\nPort=17840\r\n");
    REQUIRE(h.LoadIni(ini));                                                     // thay the danh sach, linkId danh lai tu 1
    LinkInfo l; REQUIRE(h.GetLink(1, l));                                        // link 1 moi (radar B, chua nhan du lieu nao)
    CHECK_EQ(l.hist.late, (uint64_t)0);                                          // moi truong LinkTrackStats phai = 0
    CHECK_EQ(l.hist.dup, (uint64_t)0);
    CHECK_EQ(l.hist.gap, (uint64_t)0);
    CHECK_EQ(l.hist.blocked, (uint64_t)0);
    CHECK_EQ(l.hist.terminated, (uint64_t)0);                                    // LOI THAT: so lieu cua link 1 cu (terminated=1) chay sang link moi
    CHECK_EQ(l.hist.staleRemoved, (uint64_t)0);
    CHECK_EQ(l.hist.dropped, (uint64_t)0);
    h.Stop();
    std::remove(ini.c_str());                                                    // xoa file INI tam
}

// HUB_10 (req "HUB-01"): AddRadar khong duoc bi chan khi C2Hub::Stop() dang chay
// (loi that: AddRadar lay khoa ctl bi Stop giu suot luc doi ngat sach 10+10 s/scale).
TEST(HUB_10_add_radar_not_blocked_by_stop, "HUB-01") {
    RawSock req, sess;                                                           // radar gia: yeu cau 17860, phien 17861
    REQUIRE(req.Open("127.0.0.1", 17860));
    REQUIRE(sess.Open("127.0.0.1", 17861));
    std::atomic<bool> done(false);
    std::thread fake([&]() {
        while (!done) {
            Dgram d;
            if (req.Recv(d, 100) && MsgType(d.data) == T_REQ_CONNECT) sess.SendTo(d.ip, d.port, F_AckConnect(7, 7));   // tra tu cong phien 17861
            if (sess.Recv(d, 0) && MsgType(d.data) == T_DEF_SERVICE) sess.SendTo(d.ip, d.port, F_AckService(7, 7, 2));
            // TUYET DOI khong tra ACK_TERSERV/ACK_DISCONN -> Stop phai doi het 10 s/scale moi buoc
        }
    });
    C2Hub h; CenterConfig c; c.timeScale = 5; h.SetCenter(c);
    REQUIRE(h.AddRadar(RC("A", "127.0.0.1", 17860)) == 1);
    REQUIRE(h.Start());
    REQUIRE(WaitFor([&]() { LinkInfo l; return h.GetLink(1, l) && l.state == LINK_STREAMING; }, 4000));
    int64_t tLaunch = NowMsT();
    std::thread stopper([&]() { h.Stop(); });
    SleepMs(150);
    int64_t t0 = NowMsT();
    int id = h.AddRadar(RC("B", "127.0.0.1", 17880));
    int64_t elapsed = NowMsT() - t0;
    CHECK(elapsed < 500);                                                        // LOI THAT: hien ~4000 ms (bi chan suot luc Stop doi ngat sach)
    CHECK(id > 0);
    LinkInfo lb; REQUIRE(h.GetLink(id, lb));
    CHECK(lb.state == LINK_IDLE);                                                // khong mo link khi hub dang dung
    done = true; stopper.join();
    fake.join();                                                                 // don thread gia truoc khi ket thuc test
    int64_t stopElapsed = NowMsT() - tLaunch;
    CHECK(stopElapsed >= 1500);                                                  // chung minh Stop that su bi tre (doi ngat sach)
    CHECK(!h.IsRunning());
    // RawSock tu dong dong socket khi ra khoi pham vi (req, sess huy sau thread da join)
}
