// ClockSync.cpp - dong ho he thong (IClock), uoc luong do lech gio radar<->C2 (docs\SPEC.md muc 8, CLK-02..CLK-10). Lop thuan.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "link/ClockSync.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <windows.h>

namespace lnk {

// ======================= dong ho he thong =======================
namespace {

int64_t MonoUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Gio dia phuong tuyet doi (1/128 s): GetLocalTime coi nhu so lich lien tuc (khong mui gio rieng), tick = 100 ns * 78125.
int64_t LocalTicksNow() {
    SYSTEMTIME st; ::GetLocalTime(&st);
    FILETIME ft; ::SystemTimeToFileTime(&st, &ft);
    ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    return static_cast<int64_t>(u.QuadPart / 78125ULL);
}

// wallTicks chay theo steady_clock (muot, don dieu) va duoc neo lai vao gio he thong khi lech > ~100 ms (NTP/nguoi dung chinh gio).
class SysClock : public IClock {
public:
    SysClock() : anchorWall_(0), anchorMono_(0), init_(false) {}
    Stamp Now() const override {
        const int64_t mono = MonoUs();
        const int64_t sys = LocalTicksNow();
        std::lock_guard<std::mutex> g(m_);
        int64_t pred = anchorWall_ + (mono - anchorMono_) * 128 / 1000000;
        if (!init_ || std::llabs(sys - pred) > 13) { anchorWall_ = sys; anchorMono_ = mono; init_ = true; pred = sys; }
        return Stamp(pred, mono);
    }
private:
    mutable std::mutex m_;
    mutable int64_t anchorWall_, anchorMono_;
    mutable bool init_;
};

} // namespace

IClock& SystemClock() { static SysClock c; return c; }

SyncInfo::SyncInfo() : quality(SYNC_NONE), offsetMs(0), rttMs(0), errBoundMs(0), twoWaySamples(0), oneWaySamples(0),
                       rejectedAcks(0), clockSteps(0), epoch(0) {}
CorrectedTime::CorrectedTime() : valid(false), rawRadarTime(0), rawUnwrapMs(0), rxTimeMs(0), correctedTimeMs(0), quality(SYNC_NONE), epoch(0) {}

// ======================= ClockSync =======================
namespace {

const double kHalfDay = MS_PER_DAY / 2;

// Dua ve [-12 h, +12 h).
double Wrap12(double ms) {
    ms = std::fmod(ms, MS_PER_DAY);
    if (ms >= kHalfDay) ms -= MS_PER_DAY;
    if (ms < -kHalfDay) ms += MS_PER_DAY;
    return ms;
}
inline int64_t ModDay(int64_t ticks) { int64_t t = ticks % TICKS_PER_DAY; return t < 0 ? t + TICKS_PER_DAY : t; }

struct TwoSample { double offsetMs, rttMs; int64_t monoUs; };   // monoUs = luc nhan ACK (t3)
struct OneSample { double offsetMs; int64_t monoUs; };          // offsetMs = T - rx (da wrap), monoUs = luc nhan

struct Estimate { SyncQuality quality; double offsetMs, rttMs, errBoundMs; Estimate() : quality(SYNC_NONE), offsetMs(0), rttMs(0), errBoundMs(0) {} };

} // namespace

struct ClockSync::Impl {
    ClockSyncConfig cfg;
    std::deque<TwoSample> two;
    std::deque<OneSample> one;
    bool     pend; Stamp pendT0;                  // REQ dang cho (duy nhat)
    uint64_t twoN, oneN, rejected, steps;
    int64_t  latestMono; bool haveMono;           // moc monotonic moi nhat da thay (tuoi mau tinh theo day)
    int      backCount;                           // so mau 1 chieu LIEN TIEP thap bat thuong
    bool     haveRaw; double lastRawMs, lastUnwrapMs; uint64_t unwrapEpoch;

    explicit Impl(const ClockSyncConfig& c)
        : cfg(c), pend(false), twoN(0), oneN(0), rejected(0), steps(0), latestMono(0), haveMono(false),
          backCount(0), haveRaw(false), lastRawMs(0), lastUnwrapMs(0), unwrapEpoch(0) {}

    void Touch(int64_t mono) { if (!haveMono || mono > latestMono) { latestMono = mono; haveMono = true; } }

    void Trim(int64_t nowMono) {
        const double wTwo = cfg.windowMs, wOne = cfg.oneWayWindowMs;
        for (std::deque<TwoSample>::iterator it = two.begin(); it != two.end();) {
            if ((nowMono - it->monoUs) / 1000.0 > wTwo) it = two.erase(it); else ++it;
        }
        for (std::deque<OneSample>::iterator it = one.begin(); it != one.end();) {
            if ((nowMono - it->monoUs) / 1000.0 > wOne) it = one.erase(it); else ++it;
        }
    }

    // Cuc dai (theo nghia vong 24 h) cua T-rx trong cua so 1 chieu.
    double MaxOne() const {
        const double ref = one.back().offsetMs;
        double best = 0;                                  // do lech tuong doi so voi ref
        for (size_t i = 0; i < one.size(); ++i) best = std::max(best, Wrap12(one[i].offsetMs - ref));
        return Wrap12(ref + best);
    }

    Estimate Estimated() const {
        Estimate e;
        if (!two.empty()) {
            double bestCost = 1e300; size_t bi = 0;
            for (size_t i = 0; i < two.size(); ++i) {                       // tu cu den moi; "<=" de hoa chon mau moi hon
                double ageMs = std::max(0.0, (latestMono - two[i].monoUs) / 1000.0);
                double cost = two[i].rttMs / 2 + ageMs * cfg.driftPpm * 1e-6;
                if (cost <= bestCost) { bestCost = cost; bi = i; }
            }
            e.quality = SYNC_TWOWAY; e.offsetMs = two[bi].offsetMs; e.rttMs = two[bi].rttMs; e.errBoundMs = bestCost;
        } else if (!one.empty()) {
            e.quality = SYNC_ONEWAY; e.offsetMs = MaxOne();
        }
        return e;
    }

    // Nhay gio: bo mau + REQ cho, epoch++ (khong dua bo dem ve 0).
    void StepReset() { two.clear(); one.clear(); pend = false; backCount = 0; ++steps; }
};

ClockSync::ClockSync(const ClockSyncConfig& cfg) : p_(new Impl(cfg)) {}

void ClockSync::OnReqSent(const Stamp& t0) {
    Impl& s = *p_;
    s.Touch(t0.monoUs);
    s.pend = true; s.pendT0 = t0;                         // REQ moi thay REQ cu
}

bool ClockSync::OnAck(uint32_t radarTicks, const Stamp& t3) {
    Impl& s = *p_;
    s.Touch(t3.monoUs);
    if (!s.pend) { ++s.rejected; return false; }          // khong co REQ cho / REQ da ghep roi
    if (static_cast<int64_t>(radarTicks) >= TICKS_PER_DAY) { ++s.rejected; return false; }
    const double rtt = (t3.monoUs - s.pendT0.monoUs) / 1000.0;
    if (rtt < 0 || rtt > s.cfg.ackTimeoutMs) { ++s.rejected; return false; }

    const double tMs = radarTicks * MS_PER_TICK;
    const double t0Ms = ModDay(s.pendT0.wallTicks) * MS_PER_TICK;
    const double off2 = Wrap12(tMs - t0Ms - rtt / 2);

    s.Trim(t3.monoUs);
    // Nhat quan voi can duoi 1 chieu: offset that >= max(T-rx). Sai so luong tu hoa: T va rx moi cai cat xuong 1 tick, off2 them
    // +-1 tick nen dung dung dung sai 2 LSB (SPEC ghi 1 LSB: tinh toan the cho thay 1 LSB co the loai nham mau dung).
    if (!s.one.empty() && Wrap12(off2 + rtt / 2 + 2 * MS_PER_TICK - s.MaxOne()) < 0) { ++s.rejected; return false; }

    const Estimate cur = s.Estimated();
    if (cur.quality == SYNC_TWOWAY && std::fabs(Wrap12(off2 - cur.offsetMs)) > s.cfg.stepMs) s.StepReset();   // radar nhay gio
    TwoSample smp; smp.offsetMs = off2; smp.rttMs = rtt; smp.monoUs = t3.monoUs;
    s.two.push_back(smp);
    ++s.twoN;
    s.pend = false;
    return true;
}

CorrectedTime ClockSync::Observe(uint32_t radarTicks, const Stamp& rx) {
    Impl& s = *p_;
    CorrectedTime ct;
    ct.rawRadarTime = radarTicks;
    ct.rxTimeMs = rx.wallTicks * MS_PER_TICK;
    if (static_cast<int64_t>(radarTicks) >= TICKS_PER_DAY) return ct;      // valid = false, khong lam mau

    s.Touch(rx.monoUs);
    s.Trim(rx.monoUs);
    const double rawMs = radarTicks * MS_PER_TICK;
    const double rxTod = ModDay(rx.wallTicks) * MS_PER_TICK;
    const double off1 = Wrap12(rawMs - rxTod);

    // Phat hien nhay gio.
    const Estimate cur = s.Estimated();
    if (cur.quality != SYNC_NONE) {
        const double d = Wrap12(off1 - cur.offsetMs);                    // > 0: mau cao hon uoc luong
        bool step = false;
        if (cur.quality == SYNC_TWOWAY && d > s.cfg.stepMs) { step = true; }                       // nhay toi (uoc luong 2 chieu dang tin)
        else if (d < -s.cfg.backStepMs) { if (++s.backCount >= s.cfg.backStepCount) step = true; } // nhay lui: can mau LIEN TIEP
        else s.backCount = 0;
        if (step) s.StepReset();                                         // mau kich hoat duoc nap lai ngay duoi day
    }
    OneSample smp; smp.offsetMs = off1; smp.monoUs = rx.monoUs;
    s.one.push_back(smp);
    ++s.oneN;

    // Unwrap gio tho lien tuc trong epoch (goi muon <= 12 h giu vi tri lui, khong +24 h).
    double unwrap;
    if (!s.haveRaw || s.unwrapEpoch != s.steps) unwrap = rawMs;         // epoch moi: goc moi
    else unwrap = s.lastUnwrapMs + Wrap12(rawMs - s.lastRawMs);
    s.haveRaw = true; s.unwrapEpoch = s.steps; s.lastRawMs = rawMs; s.lastUnwrapMs = unwrap;

    const Estimate e = s.Estimated();
    ct.valid = true;
    ct.rawUnwrapMs = unwrap;
    ct.correctedTimeMs = ct.rxTimeMs + Wrap12(rawMs - e.offsetMs - rxTod);
    ct.quality = e.quality;
    ct.epoch = static_cast<uint32_t>(s.steps);
    return ct;
}

SyncInfo ClockSync::Info() const {
    const Impl& s = *p_;
    const Estimate e = s.Estimated();
    SyncInfo i;
    i.quality = e.quality; i.offsetMs = e.offsetMs; i.rttMs = e.rttMs; i.errBoundMs = e.errBoundMs;
    i.twoWaySamples = s.twoN; i.oneWaySamples = s.oneN; i.rejectedAcks = s.rejected;
    i.clockSteps = s.steps; i.epoch = static_cast<uint32_t>(s.steps);
    return i;
}

void ClockSync::Reset() {
    Impl& s = *p_;
    s.two.clear(); s.one.clear(); s.pend = false; s.backCount = 0;       // giu bo dem tong doi (clockSteps/epoch) va goc unwrap
}

} // namespace lnk
