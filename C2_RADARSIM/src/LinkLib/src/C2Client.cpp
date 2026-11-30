// C2Client.cpp - 1 lien ket C2 -> 1 radar: socket UDP rieng + 1 thread select (docs\SPEC.md muc 3 va 8.4).
//
// Khoa: Impl::m bao ve trang thai/thong ke/ClockSync. Thread giu m khi xu ly goi (gom ghi vao TrackTable - bang co khoa rieng, khong
// goi nguoc lai client) nhung KHONG goi IClock::Now() (ham nguoi dung) khi dang giu m: stamp luon lay truoc khi khoa.
#include "link/C2Client.h"
#include <algorithm>
#include <atomic>
#include <thread>
#include "Net.h"
#include "Wire.h"
#include "ast/AsterixConsts.h"

namespace lnk {

namespace {
const int kSelectMs = 5;
const size_t kMaxRecvPerRound = 256;
const uint8_t kSid = 2;
inline int64_t UsFromSec(double s) { return static_cast<int64_t>(s * 1e6); }
inline std::string Itos(int v) { return std::to_string(v); }
} // namespace

struct C2Client::Impl {
    net::WsaScope wsa;
    std::mutex ctl;                           // tuan tu hoa Start/Stop/Abort
    mutable std::mutex m;
    std::atomic<bool> running, stopReq, abortReq;
    std::thread th;

    ClientConfig cfg;
    TrackTable* table; EventLog* ev; PacketLog* pk; IClock* clk;
    uint32_t radarIp;
    double scale;
    net::UdpSocket sock;

    // trang thai (bao ve boi m)
    LinkState state;
    uint16_t  remotePort;
    uint8_t   sac, sic;
    ClientStats stats;
    ClockSync sync;
    int64_t   lastRxUs, lastReqTxUs, nextAttemptUs, nextBurstUs, nextSweepUs, svcSentUs;
    int       attempts, burstLeft;
    bool      svcRejected;
    // ngat sach
    enum CloseStage { CS_NONE = 0, CS_WAIT_TER, CS_WAIT_DISC, CS_DONE };
    CloseStage closeStage; int64_t closeDeadlineUs;

    // chu ky (us), tinh 1 lan khi Start
    int64_t timeoutUs, keepAliveUs, closeStepUs, burstGapUs, sweepUs, svcRetryUs;

    Impl() : running(false), stopReq(false), abortReq(false), table(nullptr), ev(nullptr), pk(nullptr), clk(nullptr),
             radarIp(0), scale(1.0), state(LINK_IDLE), remotePort(0), sac(0), sic(0),
             lastRxUs(0), lastReqTxUs(0), nextAttemptUs(0), nextBurstUs(0), nextSweepUs(0), svcSentUs(0),
             attempts(0), burstLeft(0), svcRejected(false), closeStage(CS_NONE), closeDeadlineUs(0),
             timeoutUs(0), keepAliveUs(0), closeStepUs(0), burstGapUs(0), sweepUs(0), svcRetryUs(0) {}

    // ---------- log / gui ----------
    void Event(const std::string& s) { if (ev) ev->Add(cfg.linkId, s); }
    void Send(const wire::Bytes& b, uint16_t port) {
        if (b.empty()) return;
        ++stats.txPackets;                                       // ghi nhat ky TRUOC khi gui (xem PurServer::SendOn)
        if (pk) pk->Add(cfg.linkId, true, net::IpToString(radarIp), port, &b[0], b.size());
        sock.SendTo(radarIp, port, &b[0], b.size());
    }
    // REQ_CONNECT: stamp t0 lay ngay truoc khi gui (cho ClockSync va truong gio cua khung).
    void SendReq(uint16_t port, const Stamp& st, int64_t nowUs) {
        sync.OnReqSent(st);
        Send(wire::ReqConnect(cfg.uid, wire::Tod(st)), port);
        lastReqTxUs = nowUs;
    }

    void SetConnecting(const Stamp& st, int64_t nowUs) {
        state = LINK_CONNECTING; remotePort = cfg.radarPort; svcRejected = false; burstLeft = 0; closeStage = CS_NONE;
        attempts = 0;
        SendReq(cfg.radarPort, st, nowUs);
        attempts = 1;
        nextAttemptUs = nowUs + UsFromSec(RetryDelaySec(attempts) / scale);
    }

    // ---------- nhan goi ----------
    bool AcceptSource(uint32_t ip, uint16_t port) const {
        if (ip != radarIp) return false;
        if (state == LINK_CONNECTING) return port == cfg.radarPort || (port > cfg.radarPort && port <= cfg.radarPort + MAX_PUR_SESSIONS);
        return port == remotePort;
    }

    void OnDatagram(const uint8_t* d, size_t n, uint32_t ip, uint16_t port, const Stamp& rx, int64_t nowUs) {
        ++stats.rxPackets;
        if (!AcceptSource(ip, port)) { ++stats.rxIgnored; return; }
        if (pk) pk->Add(cfg.linkId, false, net::IpToString(ip), port, d, n);
        switch (wire::FrameCat(d, n)) {
        case wire::CAT_61: On061(d, n, port, rx, nowUs); break;
        case wire::CAT_62: On062(d, n, rx, nowUs); break;
        case wire::CAT_63: On063(d, n, nowUs); break;
        default: ++stats.rxBad; break;
        }
    }

    void On061(const uint8_t* d, size_t n, uint16_t port, const Stamp& rx, int64_t nowUs) {
        wire::Msg61 msg;
        if (!wire::Decode61(d, n, msg)) { ++stats.rxBad; return; }
        lastRxUs = nowUs;                                         // goi hop le tu nguon hop le: giu phien
        switch (msg.type) {
        case ast::MSG_ACK_CONNECT:
            if (state == LINK_CONNECTING) {
                if (port == cfg.radarPort) { ++stats.rxIgnored; return; }   // ACK phai tu cong phien (C-11)
                remotePort = port; sac = msg.sac; sic = msg.sic;
                sync.OnAck(msg.t128, rx);
                state = LINK_SESSION; svcRejected = false;
                Event("ACK_CONNECT tu cong phien " + Itos(port) + " (SAC " + Itos(msg.sac) + ", SIC " + Itos(msg.sic) + ")");
                Send(wire::DefService(cfg.uid, kSid, wire::Tod(rx)), remotePort);
                svcSentUs = nowUs;
                burstLeft = std::max(0, cfg.syncBurst);
                nextBurstUs = nowUs + burstGapUs;
            } else if (state == LINK_SESSION || state == LINK_STREAMING) {
                sync.OnAck(msg.t128, rx);                         // keep-alive / burst / ACK lap: chi lam mau, khong doi trang thai
            }
            break;
        case ast::MSG_REJ_CONNECT:
            if (state == LINK_CONNECTING) Event("REJ_CONNECT (ma " + Itos(msg.connCode) + "), se thu lai theo lich");
            break;
        case ast::MSG_ACK_SERVICE:
            if (msg.sid == kSid && state == LINK_SESSION) { state = LINK_STREAMING; Event("ACK_SERVICE: dang nhan quy dao"); }
            break;
        case ast::MSG_REJ_SERVICE:
            if (state == LINK_SESSION) { svcRejected = true; Event("REJ_SERVICE (ma " + Itos(msg.svcCode) + "): giu phien, chua co quy dao"); }
            break;
        case ast::MSG_ACK_TERSERV:
            if (state == LINK_CLOSING && closeStage == CS_WAIT_TER) AdvanceToDisconnect(rx, nowUs);
            break;
        case ast::MSG_ACK_DISCONN:
            if (state == LINK_CLOSING && closeStage == CS_WAIT_DISC) closeStage = CS_DONE;
            break;
        default: break;
        }
    }

    void On063(const uint8_t* d, size_t n, int64_t nowUs) {
        uint8_t a = 0, b = 0;
        if (!wire::Decode63(d, n, a, b)) { ++stats.rxBad; return; }
        lastRxUs = nowUs;
        ++stats.rx063;                                            // KHONG dua gio CAT-063 vao ClockSync (chi CAT-062 la mau 1 chieu)
    }

    void On062(const uint8_t* d, size_t n, const Stamp& rx, int64_t nowUs) {
        std::vector<wire::Rec62> recs;
        if (!wire::Decode62(d, n, recs)) { ++stats.rxBad; return; }   // loi o bat ky ban ghi: bo CA khoi
        lastRxUs = nowUs;
        if (!table) return;
        bool badTime = false;
        for (size_t i = 0; i < recs.size(); ++i) {
            const wire::Rec62& r = recs[i];
            ++stats.rx062Records;
            if (sac == 0 && sic == 0) { sac = r.sac; sic = r.sic; }
            CorrectedTime ct = sync.Observe(r.t.time128, rx);
            if (!ct.valid) { badTime = true; continue; }          // gio >= 24 h: khong ghi nhan
            TrackRecord tr;
            tr.linkId = cfg.linkId; tr.sac = r.sac; tr.sic = r.sic; tr.t = r.t; tr.isNew = r.tsb;
            tr.rawRadarTime = ct.rawRadarTime; tr.rawUnwrapMs = ct.rawUnwrapMs; tr.epoch = ct.epoch;
            tr.rxTimeMs = ct.rxTimeMs; tr.correctedTimeMs = ct.correctedTimeMs; tr.quality = ct.quality; tr.rxMonoUs = nowUs;
            if (r.tse) table->Terminate(tr); else table->Ingest(tr);
        }
        if (badTime) ++stats.rxBad;
    }

    // ---------- dinh ky ----------
    // Co hanh dong NAO can dong ho nguoi dung (dong dau goi) den han chua? Khong goi IClock khi chua can: dong ho cua nguoi dung co the
    // da bi huy trong luc client dang tat (vd. fixture huy dong ho truoc client), nen thread khong duoc doc no moi vong lap.
    bool ActionDue(int64_t nowUs, bool beginClose) const {
        if (beginClose) return true;
        if (state == LINK_CLOSING) return (closeStage == CS_WAIT_TER || closeStage == CS_WAIT_DISC) && nowUs >= closeDeadlineUs;
        if (state == LINK_CONNECTING) return nowUs >= nextAttemptUs;
        if (state != LINK_SESSION && state != LINK_STREAMING) return false;
        return nowUs - lastRxUs >= timeoutUs || (burstLeft > 0 && nowUs >= nextBurstUs) || nowUs - lastReqTxUs >= keepAliveUs ||
               (state == LINK_SESSION && !svcRejected && nowUs - svcSentUs >= svcRetryUs);
    }

    // st = nullptr khi chua doc dong ho: chi quet quy dao (khong gui goi nao).
    void Timers(const Stamp* st, int64_t nowUs) {
        if (state == LINK_CONNECTING) {
            if (st && nowUs >= nextAttemptUs) {                   // khong tra loi / bi tu choi / ICMP: thu lai theo C-08
                SendReq(cfg.radarPort, *st, nowUs);
                ++attempts;
                nextAttemptUs = nowUs + UsFromSec(RetryDelaySec(attempts) / scale);
            }
            return;
        }
        if (state != LINK_SESSION && state != LINK_STREAMING) return;

        if (st) {
            if (nowUs - lastRxUs >= timeoutUs) {                  // 180 s/scale khong nghe gi: xoa track CUA LINK NAY, noi lai ngay
                Event("Mat lien lac: xoa quy dao cua lien ket, ket noi lai");
                if (table) table->ClearLink(cfg.linkId);
                ++stats.reconnects;
                sync.Reset();
                SetConnecting(*st, nowUs);
                return;
            }
            if (burstLeft > 0 && nowUs >= nextBurstUs) {          // REQ them de ClockSync hoi tu nhanh (lam moi hop le)
                SendReq(remotePort, *st, nowUs);
                --burstLeft; nextBurstUs = nowUs + burstGapUs;
            } else if (nowUs - lastReqTxUs >= keepAliveUs) {      // keep-alive toi cong phien
                SendReq(remotePort, *st, nowUs);
            }
            if (state == LINK_SESSION && !svcRejected && nowUs - svcSentUs >= svcRetryUs) {
                Send(wire::DefService(cfg.uid, kSid, wire::Tod(*st)), remotePort);   // chua co tra loi DEF_SERVICE
                svcSentUs = nowUs;
            }
        }
        if (table && nowUs >= nextSweepUs) {
            table->Sweep(cfg.linkId, nowUs);                      // quy dao "ma" (mat ca 2 TSE) + tombstone het han; dong ho don dieu that
            nextSweepUs = nowUs + sweepUs;
        }
    }

    void AdvanceToDisconnect(const Stamp& st, int64_t nowUs) {
        Send(wire::ReqDisconn(cfg.uid, wire::Tod(st)), remotePort);
        closeStage = CS_WAIT_DISC; closeDeadlineUs = nowUs + closeStepUs;
    }
    void BeginClose(const Stamp& st, int64_t nowUs) {
        const LinkState was = state;
        state = LINK_CLOSING;
        if (was == LINK_STREAMING) {
            Send(wire::TerService(cfg.uid, kSid, wire::Tod(st)), remotePort);
            closeStage = CS_WAIT_TER; closeDeadlineUs = nowUs + closeStepUs;
        } else if (was == LINK_SESSION) {
            AdvanceToDisconnect(st, nowUs);
        } else {
            closeStage = CS_DONE;                                 // chua co phien: khong co gi de ngat
        }
    }
    // Tra ve true khi quy trinh ngat da xong.
    bool CloseTimers(const Stamp& st, int64_t nowUs) {
        if (closeStage == CS_WAIT_TER && nowUs >= closeDeadlineUs) AdvanceToDisconnect(st, nowUs);
        else if (closeStage == CS_WAIT_DISC && nowUs >= closeDeadlineUs) closeStage = CS_DONE;
        return closeStage == CS_DONE;
    }

    // ---------- vong lap ----------
    void Loop() {
        std::vector<uint8_t> buf(65536 + 64);
        {   // REQ_CONNECT dau tien
            Stamp st = clk->Now(); int64_t nowUs = net::SteadyUs();
            std::lock_guard<std::mutex> g(m);
            SetConnecting(st, nowUs);
            lastRxUs = nowUs; nextSweepUs = nowUs + sweepUs;
            Event("Bat dau ket noi toi " + net::IpToString(radarIp) + ":" + Itos(cfg.radarPort));
        }
        bool closing = false;
        while (!abortReq) {
            SOCKET s = sock.Handle(); bool ready[1];
            net::WaitReadable(&s, 1, kSelectMs, ready);
            if (abortReq) break;
            if (ready[0]) {
                for (size_t cnt = 0; cnt < kMaxRecvPerRound; ++cnt) {
                    uint32_t ip = 0; uint16_t port = 0;
                    int r = sock.RecvFrom(&buf[0], buf.size(), ip, port);
                    if (r == -1) break;
                    if (r == -2) continue;
                    const Stamp rx = clk->Now();                  // NGAY SAU recvfrom, ngoai khoa
                    const int64_t nowUs = net::SteadyUs();
                    std::lock_guard<std::mutex> g(m);
                    OnDatagram(&buf[0], static_cast<size_t>(r), ip, port, rx, nowUs);
                }
            }
            const int64_t nowUs = net::SteadyUs();
            const bool beginClose = stopReq && !closing;
            bool need; { std::lock_guard<std::mutex> g(m); need = ActionDue(nowUs, beginClose); }
            Stamp st; if (need) st = clk->Now();                  // chi doc dong ho nguoi dung khi that su phai gui goi (ngoai khoa)
            std::lock_guard<std::mutex> g(m);
            if (beginClose && need) {
                closing = true;
                BeginClose(st, nowUs);
                Event("Ngat sach: TER_SERVICE -> REQ_DISCONN");
            }
            if (closing) { if (need ? CloseTimers(st, nowUs) : closeStage == CS_DONE) break; }
            else Timers(need ? &st : nullptr, nowUs);
        }
        {
            std::lock_guard<std::mutex> g(m);
            if (table) table->ClearLink(cfg.linkId);
            state = LINK_IDLE; remotePort = 0;
            sock.Close();
            Event(abortReq ? "Dong ngay (Abort)" : "Da ngat ket noi");
        }
    }
};

C2Client::C2Client() : p_(new Impl) {}
C2Client::~C2Client() { Abort(); }

bool C2Client::Start(const ClientConfig& cfg, TrackTable* table, EventLog* events, PacketLog* packets) {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    if (s.running) return false;
    uint32_t radarIp = 0, bindIp = 0;
    if (!table || cfg.radarIp.empty() || !net::ParseIp(cfg.radarIp, radarIp) || cfg.radarPort == 0) return false;
    if (!net::ParseBindIp(cfg.bindIp, bindIp)) return false;
    if (static_cast<int>(cfg.radarPort) + MAX_PUR_SESSIONS > 65535) return false;
    if (!s.sock.Open(bindIp, cfg.localPort)) return false;          // cong dang bi chiem...

    s.cfg = cfg; s.table = table; s.ev = events; s.pk = packets; s.radarIp = radarIp;
    s.clk = cfg.clock ? cfg.clock : &SystemClock();
    s.scale = cfg.timeScale > 0 ? cfg.timeScale : 1.0;
    s.timeoutUs = UsFromSec(ast::SESSION_TIMEOUT_SEC / s.scale);
    s.keepAliveUs = UsFromSec(ast::KEEP_ALIVE_INTERVAL_SEC / s.scale);
    s.closeStepUs = UsFromSec(ast::DISCONNECT_TIMEOUT_SEC / s.scale);
    s.burstGapUs = UsFromSec((cfg.syncBurstGapSec > 0 ? cfg.syncBurstGapSec : 1.0) / s.scale);
    s.sweepUs = UsFromSec(1.0 / s.scale);
    s.svcRetryUs = UsFromSec(ast::SERVICE_REQ_TIMEOUT_SEC / s.scale);
    {
        std::lock_guard<std::mutex> g(s.m);
        s.stats = ClientStats();
        s.sync = ClockSync(cfg.sync);
        s.sac = 0; s.sic = 0;
        s.state = LINK_CONNECTING; s.remotePort = cfg.radarPort;
    }
    s.stopReq = false; s.abortReq = false; s.running = true;
    s.th = std::thread([&s]() { s.Loop(); });
    return true;
}

void C2Client::Stop() {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    if (!s.running) return;
    s.stopReq = true;
    if (s.th.joinable()) s.th.join();
    s.running = false;
}

void C2Client::Abort() {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    if (!s.running) return;
    s.abortReq = true;
    if (s.th.joinable()) s.th.join();
    s.running = false;
}

bool C2Client::IsRunning() const { return p_->running; }
LinkState C2Client::State() const { std::lock_guard<std::mutex> g(p_->m); return p_->state; }
uint16_t C2Client::LocalPort() const { std::lock_guard<std::mutex> g(p_->m); return p_->sock.LocalPort(); }
uint16_t C2Client::RemotePort() const { std::lock_guard<std::mutex> g(p_->m); return p_->remotePort; }
uint8_t C2Client::RadarSac() const { std::lock_guard<std::mutex> g(p_->m); return p_->sac; }
uint8_t C2Client::RadarSic() const { std::lock_guard<std::mutex> g(p_->m); return p_->sic; }
ClientStats C2Client::Stats() const { std::lock_guard<std::mutex> g(p_->m); return p_->stats; }
SyncInfo C2Client::Sync() const { std::lock_guard<std::mutex> g(p_->m); return p_->sync.Info(); }

} // namespace lnk
