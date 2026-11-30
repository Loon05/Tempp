#pragma once
// ClockUtil.h - tien ich test cho muc 8 SPEC (dong bo gio): Stamp tinh theo ms, dong ho gia/chay, radar tra loi co tre.
#include "RawNet.h"
#include "link/ClockSync.h"
#include <atomic>
#include <cmath>

namespace clk {
using namespace lnk;

const double LSB = MS_PER_TICK;                       // 7.8125 ms
const double H = 3600000.0;                           // 1 gio, ms
const double DAYMS = MS_PER_DAY;

inline int64_t TicksOfMs(double ms) { return (int64_t)std::llround(ms / MS_PER_TICK); }
// Stamp ma gio tuong C2 = ms (tuyet doi), monotonic = ms*1000 (cung truc thoi gian).
inline Stamp StMs(double ms) { return Stamp(TicksOfMs(ms), (int64_t)std::llround(ms * 1000.0)); }
// Time128 (mod ngay) cua dong ho radar = gio C2 (ms) + lech (ms).
inline uint32_t Tr(double centerMs, double offMs) {
    int64_t t = TicksOfMs(centerMs + offMs) % TICKS_PER_DAY; if (t < 0) t += TICKS_PER_DAY; return (uint32_t)t;
}
inline double Wrap12(double ms) { ms = std::fmod(ms, DAYMS); if (ms >= DAYMS / 2) ms -= DAYMS; if (ms < -DAYMS / 2) ms += DAYMS; return ms; }
// Mau 2 chieu: REQ luc c0 (C2), tre di dF, tre ve dR, radar = C2 + off. Tra ve ket qua OnAck.
inline bool TwoWay(ClockSync& cs, double c0, double off, double dF, double dR) {
    cs.OnReqSent(StMs(c0));
    uint32_t T = Tr(c0 + dF, off);
    return cs.OnAck(T, StMs(c0 + dF + dR));
}

// Dong ho chay theo thoi gian that tu moc (startWallTicks); Adjust() nhay gio tuong (monotonic khong nhay).
class RunClock : public IClock {
public:
    explicit RunClock(int64_t startWallTicks = 0) : base_(startWallTicks), adj_(0), mono0_(Mono()) {}
    Stamp Now() const override {
        int64_t m = Mono();
        return Stamp(base_ + adj_.load() + (m - mono0_) * 128 / 1000000, m);
    }
    void Adjust(int64_t ticks) { adj_ += ticks; }
private:
    static int64_t Mono() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    int64_t base_; std::atomic<int64_t> adj_; int64_t mono0_;
};
// Dong ho co dinh.
class FixedClock : public IClock {
public:
    FixedClock(int64_t w, int64_t m) : w_(w), m_(m) {}
    Stamp Now() const override { return Stamp(w_, m_); }
private:
    int64_t w_, m_;
};

inline int64_t HmsTicks(int h, int m, double s, int day = 0) { return (int64_t)day * TICKS_PER_DAY + TicksOfMs(((h * 60.0 + m) * 60.0 + s) * 1000.0); }

// ---- khung byte co gio ----
inline Bytes TimeBytes(uint32_t t) { Bytes b; b.push_back((uint8_t)(t >> 16)); b.push_back((uint8_t)(t >> 8)); b.push_back((uint8_t)t); return b; }
inline Bytes AckConnectT(unsigned sac, unsigned sic, uint32_t t) {
    Bytes b = Hex("3D 00 0B CA 13 " + H2(sac) + " " + H2(sic) + " 00 00 01 01"); b[7] = (uint8_t)(t >> 16); b[8] = (uint8_t)(t >> 8); b[9] = (uint8_t)t; return b;
}
// Ban ghi CAT-062 28 byte (REC_A_NEW/UPD...) doi time o byte 6..8. Co the doi TN o byte 9..10.
inline Bytes RecT(const char* hex, uint32_t t, int tn = -1) {
    Bytes r = Hex(hex); r[6] = (uint8_t)(t >> 16); r[7] = (uint8_t)(t >> 8); r[8] = (uint8_t)t;
    if (tn >= 0) { r[9] = (uint8_t)(tn >> 8); r[10] = (uint8_t)tn; } return r;
}
inline Bytes BlockOf(const Bytes& rec) { Bytes b; b.push_back(0x3E); unsigned len = (unsigned)rec.size() + 3; b.push_back((uint8_t)(len >> 8)); b.push_back((uint8_t)len); b.insert(b.end(), rec.begin(), rec.end()); return b; }
inline Bytes TermT(unsigned tn, uint32_t t) { Bytes b = Block062Term(tn); b[8] = (uint8_t)(t >> 16); b[9] = (uint8_t)(t >> 8); b[10] = (uint8_t)t; return b; }

// Radar gia co dong ho: tra loi REQ_CONNECT bang ACK_CONNECT mang gio radar (tre di fwdMs truoc khi dong dau, retMs sau khi dong dau).
struct TimedRadar {
    RawSock req, ses; uint16_t base; IClock* clock; int fwdMs, retMs; std::atomic<bool> stop; std::thread th;
    std::atomic<int> reqOnReqPort, reqOnSesPort, defService; std::vector<int64_t> reqTimes; std::atomic<uint16_t> cport;
    std::atomic<bool> answer;
    TimedRadar() : base(0), clock(nullptr), fwdMs(0), retMs(0), stop(false), reqOnReqPort(0), reqOnSesPort(0), defService(0), cport(0), answer(true) {}
    ~TimedRadar() { Close(); }
    bool Open(uint16_t b, IClock* c) {
        base = b; clock = c; if (!req.Open("127.0.0.1", b) || !ses.Open("127.0.0.1", b + 1)) return false;
        th = std::thread([this]() { Loop(); }); return true;
    }
    void Close() { stop = true; if (th.joinable()) th.join(); req.Close(); ses.Close(); }
    void Send(const Bytes& b) { if (cport) ses.SendTo("127.0.0.1", cport, b); }
    uint32_t NowT() const { Stamp s = clock->Now(); int64_t t = s.wallTicks % TICKS_PER_DAY; if (t < 0) t += TICKS_PER_DAY; return (uint32_t)t; }
    void Loop() {
        while (!stop) {
            Dgram d; bool got = req.Recv(d, 3); bool onSes = false;
            if (!got) { got = ses.Recv(d, 3); onSes = got; }
            if (!got) continue;
            unsigned t = MsgType(d.data);
            if (t == T_REQ_CONNECT) {
                cport = d.port; if (onSes) ++reqOnSesPort; else ++reqOnReqPort; reqTimes.push_back(d.tMs);
                if (!answer) continue;
                if (fwdMs) SleepMs(fwdMs);
                uint32_t T = NowT();
                if (retMs) SleepMs(retMs);
                ses.SendTo("127.0.0.1", d.port, AckConnectT(7, 0x15, T));
            } else if (t == T_DEF_SERVICE) {
                ++defService; ses.SendTo("127.0.0.1", d.port, F_AckService(7, 0x15, 2));
            }
        }
    }
};

} // namespace clk
