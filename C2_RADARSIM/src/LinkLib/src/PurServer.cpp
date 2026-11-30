// PurServer.cpp - may chu phia radar (PUR): cong yeu cau + cong phien base+1..base+10, UDP, 1 thread select (docs\SPEC.md muc 2).
//
// Khoa: Impl::m bao ve phien/thong ke/loi (doc boi Sessions(), Stats()...). Thread xu ly giu m khi doi trang thai + gui goi, NHUNG
// khong goi ham cua nguoi dung (IClock::Now, ITrackSource::Snapshot) khi dang giu m: 2 ham do duoc goi truoc khi khoa.
#include "link/PurServer.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <thread>
#include "Net.h"
#include "Wire.h"
#include "ast/AsterixConsts.h"
#include "ast/Util.h"

namespace lnk {

namespace {

const int kSelectMs = 5;                      // do tre toi da khi thuc day cho timer
const size_t kMaxRecvPerRound = 256;
const size_t kMaxTsePerTick = 64;
const int kSid = 2;                           // chi dich vu quy dao (SID=2, C-06)

inline int64_t UsFromSec(double s) { return static_cast<int64_t>(s * 1e6); }
inline std::string Itos(int v) { return std::to_string(v); }

struct TseJob { int left; int64_t dueUs; TseJob() : left(0), dueUs(0) {} };
struct TrackSent { int64_t lastUs; TrackSent() : lastUs(0) {} };

struct Sess {
    int         id;
    uint8_t     uid;
    uint32_t    ip;
    uint16_t    clientPort;
    net::UdpSocket sock;
    bool        svc;
    int64_t     lastRxUs;
    int64_t     next063Us;
    int64_t     nextTickUs;
    std::map<uint16_t, TrackSent> known;      // quy dao da gui NEW cho phien nay
    std::map<uint16_t, TseJob>    tse;        // TSE dang cho gui (lan con lai)
    Sess() : id(0), uid(0), ip(0), clientPort(0), svc(false), lastRxUs(0), next063Us(0), nextTickUs(0) {}
};

} // namespace

struct PurServer::Impl {
    net::WsaScope wsa;
    std::mutex ctl;                           // tuan tu hoa Start/Stop
    mutable std::mutex m;                     // bao ve cac truong duoi
    bool running;
    std::atomic<bool> stop;
    std::thread th;

    PurConfig cfg;
    ITrackSource* src; EventLog* ev; PacketLog* pk; IClock* clk;
    uint32_t bindIp;
    double scale;
    std::vector<uint8_t> allowed;
    int maxSessions;
    int64_t timeoutUs, p063Us, tickUs, updUs;

    net::UdpSocket reqSock;
    std::vector<std::unique_ptr<Sess> > sess;
    PurStats stats;
    std::string lastErr;

    Impl() : running(false), stop(false), src(nullptr), ev(nullptr), pk(nullptr), clk(nullptr), bindIp(0), scale(1.0),
             maxSessions(MAX_PUR_SESSIONS), timeoutUs(0), p063Us(0), tickUs(0), updUs(0) {}

    // ---------- log / gui ----------
    void Event(const std::string& s) { if (ev) ev->Add(0, s); }
    void SendOn(net::UdpSocket& sock, uint32_t ip, uint16_t port, const wire::Bytes& b) {
        if (b.empty()) return;
        ++stats.txPackets;                                       // ghi nhat ky TRUOC khi gui: ben nhan co the tra cuu nhat ky ngay khi nhan duoc goi
        if (pk) pk->Add(0, true, net::IpToString(ip), port, &b[0], b.size());
        sock.SendTo(ip, port, &b[0], b.size());
    }
    bool IsAllowed(uint8_t uid) const { return std::find(allowed.begin(), allowed.end(), uid) != allowed.end(); }

    Sess* FindById(int id) { for (size_t i = 0; i < sess.size(); ++i) if (sess[i]->id == id) return sess[i].get(); return nullptr; }
    Sess* FindByKey(uint8_t uid, uint32_t ip) {
        for (size_t i = 0; i < sess.size(); ++i) if (sess[i]->uid == uid && sess[i]->ip == ip) return sess[i].get();
        return nullptr;
    }
    void CloseSession(Sess* s) {
        for (size_t i = 0; i < sess.size(); ++i) if (sess[i].get() == s) { sess.erase(sess.begin() + i); return; }   // ~Sess dong socket, nha cong
    }

    void ResetService(Sess& s) { s.svc = false; s.known.clear(); s.tse.clear(); }

    // ---------- xu ly goi ----------
    void OnRequestPort(const uint8_t* d, size_t n, uint32_t ip, uint16_t port, uint32_t tod, int64_t nowUs) {
        ++stats.rxPackets;
        if (pk) pk->Add(0, false, net::IpToString(ip), port, d, n);
        wire::Msg61 msg;
        if (!wire::Decode61(d, n, msg)) { ++stats.rxBad; return; }
        if (msg.type != ast::MSG_REQ_CONNECT) return;           // chua co phien: DEF_SERVICE/TER_SERVICE/REQ_DISCONN bo qua im lang

        if (!IsAllowed(msg.uid)) {
            SendOn(reqSock, ip, port, wire::RejConnect(cfg.sac, cfg.sic, ast::REJ_CONN_UID_NOT_ALLOWED, tod));
            ++stats.txRej;
            Event("Tu choi ket noi: UID " + Itos(msg.uid) + " tu " + net::IpToString(ip) + " khong duoc phep");
            return;
        }
        Sess* s = FindByKey(msg.uid, ip);
        if (s) {                                                // lam moi: cung (UID, IP)
            if (s->clientPort != port) { s->clientPort = port; ResetService(*s); }   // diem cuoi moi chua co trang thai
            s->lastRxUs = nowUs;
            SendOn(s->sock, ip, port, wire::AckConnect(cfg.sac, cfg.sic, tod));
            return;
        }
        // phien moi: id nho nhat con trong (1..maxSessions) ma bind duoc cong
        std::unique_ptr<Sess> ns;
        for (int id = 1; id <= maxSessions && !ns; ++id) {
            if (FindById(id)) continue;
            if (static_cast<int>(cfg.requestPort) + id > 65535) break;
            std::unique_ptr<Sess> c(new Sess);
            if (c->sock.Open(bindIp, static_cast<uint16_t>(cfg.requestPort + id))) { c->id = id; ns.swap(c); }
        }
        if (!ns) {
            SendOn(reqSock, ip, port, wire::RejConnect(cfg.sac, cfg.sic, ast::REJ_CONN_MAX_SESSIONS, tod));
            ++stats.txRej;
            Event("Tu choi ket noi: het phien (UID " + Itos(msg.uid) + " tu " + net::IpToString(ip) + ")");
            return;
        }
        ns->uid = msg.uid; ns->ip = ip; ns->clientPort = port;
        ns->lastRxUs = nowUs; ns->next063Us = nowUs + p063Us; ns->nextTickUs = nowUs;
        Sess* sp = ns.get();
        sess.push_back(std::move(ns));
        SendOn(sp->sock, ip, port, wire::AckConnect(cfg.sac, cfg.sic, tod));
        Event("Phien " + Itos(sp->id) + " mo: UID " + Itos(msg.uid) + " tu " + net::IpToString(ip) + ":" + Itos(port) +
              ", cong phien " + Itos(sp->sock.LocalPort()));
    }

    void OnSessionPort(Sess* s, const uint8_t* d, size_t n, uint32_t ip, uint16_t port, uint32_t tod, int64_t nowUs) {
        ++stats.rxPackets;
        if (ip != s->ip) return;                                // IP la tren cong phien: bo qua (khong tra loi, khong doi trang thai)
        if (pk) pk->Add(0, false, net::IpToString(ip), port, d, n);
        wire::Msg61 msg;
        if (!wire::Decode61(d, n, msg)) { ++stats.rxBad; return; }
        s->lastRxUs = nowUs;
        switch (msg.type) {
        case ast::MSG_REQ_CONNECT:                              // keep-alive; tra ACK (mang gio radar) de client lam mau 2 chieu
            SendOn(s->sock, ip, port, wire::AckConnect(cfg.sac, cfg.sic, tod));
            break;
        case ast::MSG_REQ_DISCONN: {
            SendOn(s->sock, ip, port, wire::AckDisconn(cfg.sac, cfg.sic, tod));
            Event("Phien " + Itos(s->id) + " dong: REQ_DISCONN tu " + net::IpToString(ip));
            CloseSession(s);
            break; }
        case ast::MSG_DEF_SERVICE:
            if (msg.sid == kSid) {
                ResetService(*s);                               // dang ky (lai): gui lai DU MOI quy dao voi TSB
                s->svc = true; s->nextTickUs = nowUs;
                SendOn(s->sock, ip, port, wire::AckService(cfg.sac, cfg.sic, msg.sid, tod));
                Event("Phien " + Itos(s->id) + ": mo dich vu quy dao");
            } else {
                SendOn(s->sock, ip, port, wire::RejService(cfg.sac, cfg.sic, msg.sid, ast::REJ_SVC_SID_NOT_SUPPORTED, tod));
                ++stats.txRej;
            }
            break;
        case ast::MSG_TER_SERVICE:
            ResetService(*s);
            SendOn(s->sock, ip, port, wire::AckTerserv(cfg.sac, cfg.sic, msg.sid, tod));
            Event("Phien " + Itos(s->id) + ": dong dich vu quy dao");
            break;
        default: break;                                         // ACK/REJ... khong hop le chieu nay: bo qua
        }
    }

    // ---------- dinh ky ----------
    // 1 nhip khoi (1 s/scale) cua phien: TSE den han (moi cai 1 khoi rieng), roi 1 khoi NEW hoac UPD.
    void Tick(Sess& s, const std::vector<LinkTrack>& snap, uint32_t tod, int64_t nowUs) {
        std::map<uint16_t, const LinkTrack*> cur;
        for (size_t i = 0; i < snap.size(); ++i) cur[snap[i].tn] = &snap[i];

        // quy dao bien mat khoi nguon -> TSE (chi neu da gui NEW cho phien nay)
        for (std::map<uint16_t, TrackSent>::iterator it = s.known.begin(); it != s.known.end();) {
            if (cur.find(it->first) == cur.end()) {
                TseJob j; j.left = std::max(1, cfg.tseRepeat); j.dueUs = nowUs;
                s.tse[it->first] = j;
                it = s.known.erase(it);
            } else ++it;
        }
        // quy dao quay lai truoc khi TSE lap duoc gui -> huy cac TSE con lai (se gui NEW)
        for (std::map<uint16_t, TseJob>::iterator it = s.tse.begin(); it != s.tse.end();) {
            if (cur.find(it->first) != cur.end()) it = s.tse.erase(it); else ++it;
        }

        size_t sent = 0;
        for (std::map<uint16_t, TseJob>::iterator it = s.tse.begin(); it != s.tse.end() && sent < kMaxTsePerTick;) {
            if (it->second.dueUs > nowUs) { ++it; continue; }
            SendOn(s.sock, s.ip, s.clientPort, wire::Terminate062(it->first, cfg.sac, cfg.sic, tod));
            ++stats.tx062Blocks; ++stats.tx062Terminations; ++sent;
            if (--it->second.left <= 0) it = s.tse.erase(it);
            else { it->second.dueUs = s.nextTickUs; ++it; }        // khoi thu 2: o nhip ke tiep (1 s/scale sau), mang gio gui luc do
        }

        std::vector<LinkTrack> block; std::vector<bool> isNew;
        for (size_t i = 0; i < snap.size() && block.size() < ast::MAX_RECORDS_PER_062_BLOCK; ++i)
            if (s.known.find(snap[i].tn) == s.known.end()) { block.push_back(snap[i]); isNew.push_back(true); }
        if (block.empty()) {
            for (size_t i = 0; i < snap.size() && block.size() < ast::MAX_RECORDS_PER_062_BLOCK; ++i) {
                std::map<uint16_t, TrackSent>::iterator k = s.known.find(snap[i].tn);
                if (k != s.known.end() && nowUs - k->second.lastUs >= updUs) { block.push_back(snap[i]); isNew.push_back(false); }
            }
        }
        if (block.empty()) return;
        for (size_t i = 0; i < block.size(); ++i) s.known[block[i].tn].lastUs = nowUs;
        SendOn(s.sock, s.ip, s.clientPort, wire::Block062(block, isNew, cfg.sac, cfg.sic, tod));
        ++stats.tx062Blocks; stats.tx062Records += block.size();
    }

    void Timers(const std::vector<LinkTrack>& snap, uint32_t tod, int64_t nowUs) {
        for (size_t i = 0; i < sess.size();) {
            Sess& s = *sess[i];
            if (nowUs - s.lastRxUs >= timeoutUs) {                    // 180 s/scale khong nghe gi tu center
                Event("Phien " + Itos(s.id) + " het han (khong nhan goi tu center)");
                sess.erase(sess.begin() + i);
                continue;
            }
            if (nowUs >= s.next063Us) {
                SendOn(s.sock, s.ip, s.clientPort, wire::Status063(cfg.sac, cfg.sic, kSid, tod));
                ++stats.tx063;
                s.next063Us = (nowUs - s.next063Us > p063Us) ? nowUs + p063Us : s.next063Us + p063Us;
            }
            if (s.svc && nowUs >= s.nextTickUs) {
                s.nextTickUs = (nowUs - s.nextTickUs > tickUs) ? nowUs + tickUs : s.nextTickUs + tickUs;
                Tick(s, snap, tod, nowUs);
            }
            ++i;
        }
    }

    bool TimersDue(int64_t nowUs) const {
        for (size_t i = 0; i < sess.size(); ++i) {
            const Sess& s = *sess[i];
            if (nowUs - s.lastRxUs >= timeoutUs || nowUs >= s.next063Us || (s.svc && nowUs >= s.nextTickUs)) return true;
        }
        return false;
    }
    bool NeedSnapshot(int64_t nowUs) {
        for (size_t i = 0; i < sess.size(); ++i) if (sess[i]->svc && nowUs >= sess[i]->nextTickUs) return true;
        return false;
    }

    // ---------- vong lap ----------
    void Loop() {
        std::vector<uint8_t> buf(65536 + 64);
        while (!stop) {
            SOCKET socks[MAX_PUR_SESSIONS + 2]; int ids[MAX_PUR_SESSIONS + 2]; int n = 0;
            {
                std::lock_guard<std::mutex> g(m);
                socks[n] = reqSock.Handle(); ids[n++] = 0;
                for (size_t i = 0; i < sess.size() && n < MAX_PUR_SESSIONS + 2; ++i) { socks[n] = sess[i]->sock.Handle(); ids[n++] = sess[i]->id; }
            }
            bool ready[MAX_PUR_SESSIONS + 2];
            net::WaitReadable(socks, n, kSelectMs, ready);
            if (stop) break;

            const int64_t nowUs = net::SteadyUs();
            bool any = false; for (int k = 0; k < n; ++k) any = any || ready[k];
            bool due, needSnap;
            { std::lock_guard<std::mutex> g(m); due = any || TimersDue(nowUs); needSnap = NeedSnapshot(nowUs); }
            if (!due) continue;                                       // khong co gi can lam: KHONG doc dong ho nguoi dung moi vong lap
            const Stamp st = clk->Now();                              // ham nguoi dung: ngoai khoa
            const uint32_t tod = wire::Tod(st);
            std::vector<LinkTrack> snap;
            if (needSnap && src) snap = src->Snapshot();              // ham nguoi dung: ngoai khoa

            std::lock_guard<std::mutex> g(m);
            for (int k = 0; k < n; ++k) {
                if (!ready[k]) continue;
                for (size_t cnt = 0; cnt < kMaxRecvPerRound; ++cnt) {
                    Sess* s = (ids[k] == 0) ? nullptr : FindById(ids[k]);
                    if (ids[k] != 0 && !s) break;                    // phien da dong trong vong nay
                    net::UdpSocket& so = s ? s->sock : reqSock;
                    uint32_t ip = 0; uint16_t port = 0;
                    int r = so.RecvFrom(&buf[0], buf.size(), ip, port);
                    if (r == -1) break;
                    if (r == -2) continue;
                    if (s) OnSessionPort(s, &buf[0], static_cast<size_t>(r), ip, port, tod, nowUs);
                    else   OnRequestPort(&buf[0], static_cast<size_t>(r), ip, port, tod, nowUs);
                }
            }
            Timers(snap, tod, nowUs);
        }
    }
};

PurServer::PurServer() : p_(new Impl) {}
PurServer::~PurServer() { Stop(); }

bool PurServer::Start(const PurConfig& cfg, ITrackSource* source, EventLog* events, PacketLog* packets) {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    if (s.running) { std::lock_guard<std::mutex> g(s.m); s.lastErr = "PurServer dang chay"; return false; }
    std::string err;
    uint32_t bindIp = 0;
    if (!source) err = "thieu nguon quy dao (source == null)";
    else if (!net::ParseBindIp(cfg.bindIp, bindIp)) err = "bindIp sai: " + cfg.bindIp;
    if (!err.empty()) { std::lock_guard<std::mutex> g(s.m); s.lastErr = err; return false; }

    s.cfg = cfg; s.src = source; s.ev = events; s.pk = packets; s.bindIp = bindIp;
    s.clk = cfg.clock ? cfg.clock : &SystemClock();
    s.scale = cfg.timeScale > 0 ? cfg.timeScale : 1.0;
    s.allowed = cfg.allowedUids;
    if (s.allowed.empty()) { for (uint8_t u = 1; u <= 4; ++u) s.allowed.push_back(u); }
    s.maxSessions = std::max(1, std::min(cfg.maxSessions, MAX_PUR_SESSIONS));
    s.cfg.tseRepeat = std::max(1, cfg.tseRepeat);
    s.timeoutUs = UsFromSec(ast::SESSION_TIMEOUT_SEC / s.scale);
    s.p063Us = UsFromSec(ast::KEEP_ALIVE_INTERVAL_SEC / s.scale);
    s.tickUs = UsFromSec(1.0 / s.scale);
    s.updUs = UsFromSec((cfg.trackUpdatePeriodSec > 0 ? cfg.trackUpdatePeriodSec : ast::TRACK_UPDATE_PERIOD_SEC) / s.scale);

    int wsaErr = 0;
    if (!s.reqSock.Open(bindIp, cfg.requestPort, &wsaErr)) {
        std::lock_guard<std::mutex> g(s.m);
        s.lastErr = "khong bind duoc cong yeu cau " + std::to_string(cfg.requestPort) + " (loi Winsock " + std::to_string(wsaErr) + ")";
        return false;
    }
    { std::lock_guard<std::mutex> g(s.m); s.lastErr.clear(); s.sess.clear(); s.stats = PurStats(); s.running = true; }
    s.stop = false;
    s.th = std::thread([&s]() { s.Loop(); });
    if (events) events->Add(0, "PurServer bat dau lang nghe cong " + std::to_string(cfg.requestPort));
    return true;
}

void PurServer::Stop() {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    if (!s.running) return;
    s.stop = true;
    if (s.th.joinable()) s.th.join();
    { std::lock_guard<std::mutex> g(s.m); s.sess.clear(); s.reqSock.Close(); s.running = false; }
    if (s.ev) s.ev->Add(0, "PurServer dung");
}

bool PurServer::IsRunning() const { std::lock_guard<std::mutex> g(p_->m); return p_->running; }

std::vector<PurSessionInfo> PurServer::Sessions() const {
    const Impl& s = *p_;
    const int64_t nowUs = net::SteadyUs();
    std::lock_guard<std::mutex> g(s.m);
    std::vector<PurSessionInfo> v;
    for (size_t i = 0; i < s.sess.size(); ++i) {
        const Sess& x = *s.sess[i];
        PurSessionInfo p;
        p.id = x.id; p.uid = x.uid; p.clientIp = net::IpToString(x.ip); p.clientPort = x.clientPort;
        p.sessionPort = x.sock.LocalPort(); p.serviceOpen = x.svc; p.idleSec = (nowUs - x.lastRxUs) / 1e6;
        v.push_back(p);
    }
    std::sort(v.begin(), v.end(), [](const PurSessionInfo& a, const PurSessionInfo& b) { return a.id < b.id; });
    return v;
}
size_t PurServer::SessionCount() const { std::lock_guard<std::mutex> g(p_->m); return p_->sess.size(); }
PurStats PurServer::Stats() const { std::lock_guard<std::mutex> g(p_->m); return p_->stats; }
std::string PurServer::LastError() const { std::lock_guard<std::mutex> g(p_->m); return p_->lastErr; }

} // namespace lnk
