#pragma once
// CDefine.h - hang so, enum, message UI, event log dung chung cho RadarSim
// (theo ten file trong bang thiet ke module cua brief kiem tra)
#include <chrono>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>

#ifndef WM_APP
#define WM_APP 0x8000
#endif

// ---- Gioi han theo BRIEF KIEM TRA ----
constexpr int      C2_MAX_TRACK       = 300;   // toi da 300 quyzao
constexpr int      C2_MAX_PER_BLOCK   = 20;    // 1..20 ban ghi / goi
constexpr int      C2_RESEND_SEC      = 10;    // >=10s giua 2 lan gui cung muc (6 vong/phut)
constexpr int      C2_MOTION_SEC      = 5;     // nhip mo phong quy dao, khop TrackUpdatePeriodSec=5 (time128 doi moi nhip)
constexpr int      C2_DEL_REPEAT      = 2;     // gui Del 2 lan (chong mat goi UDP)
constexpr int      C2_DEL_HOLD_SEC    = 40;    // giu "bia mo" de du thoi gian bao Del
constexpr int      C2_STALE_SEC       = 45;    // (Center) 3 chu ky khong cap nhat -> xoa quyzao
constexpr int      C2_DATA_PERIOD_MS  = 500;   // chu ky goi du lieu quyzao 0.5s
constexpr int      C2_STATUS_SEC      = 60;    // Radar gui "Trang thai ra da" 60s
constexpr int      C2_TIMEOUT_SEC     = 180;   // mat 3x60s "cong van song" -> dong phien
constexpr int      C2_CENTER_RETRY_SEC= 15;    // (Center) gui lai Yeu cau ket noi 15s
constexpr int      C2_PROTOCOL_VERSION= 1;     // phien ban giao thuc (trong ConnectAck)
constexpr int      C2_MAX_SESSION     = 32;
constexpr int      C2_BLOCK_LOG_MAX   = 5000;  // ring buffer cua so Hex
constexpr int      C2_EVENT_MAX       = 500;   // ring buffer "Thong bao ket noi"

// Vung gioi han mac dinh (radar.ini chinh sua) - quyzao ra khoa vung -> TU DONG XOA
constexpr double   C2_BOUND_LAT_MIN = 5.0,    C2_BOUND_LAT_MAX = 26.0;
constexpr double   C2_BOUND_LON_MIN = 102.0,  C2_BOUND_LON_MAX = 112.0;

using C2_Clock = std::chrono::steady_clock;
using C2_Time  = C2_Clock::time_point;

enum class C2_Dir : uint8_t { Rx, Tx };
// Dich vu Center yeu cau: quyzao hoac diem dau
enum class C2_ServiceType : uint8_t { None = 0, Track = 1, PointMark = 2 };

// ---- Message cap nhat UI (PostMessage tu thread mang len dialog) ----
constexpr unsigned WM_C2_TRACK   = WM_APP + 1;  // bang quyzao thay doi
constexpr unsigned WM_C2_BLOCK   = WM_APP + 2;  // co goi tin moi
constexpr unsigned WM_C2_SESSION = WM_APP + 3;  // phien thay doi
constexpr unsigned WM_C2_LOCAL   = WM_APP + 4;  // thong ke he thong
constexpr unsigned WM_C2_EVENT   = WM_APP + 5;  // co thong bao ket noi moi

// ---- Event log cho vung "Thong bao ket noi" cua MainDlg ----
struct C2_Event {
    std::chrono::system_clock::time_point time{};
    std::string text;    // vd: "10.0.0.5:10100 - Chap nhan ket noi (phien ban 1)"
};

class CC_Events {
public:
    void Add(std::string text) {
        C2_Event e; e.time = std::chrono::system_clock::now(); e.text = std::move(text);
        std::lock_guard<std::mutex> g(m_);
        q_.push_back(std::move(e));
        if ((int)q_.size() > C2_EVENT_MAX) q_.pop_front();
    }
    size_t Size() const { std::lock_guard<std::mutex> g(m_); return q_.size(); }
    bool At(size_t i, C2_Event& out) const {
        std::lock_guard<std::mutex> g(m_);
        if (i >= q_.size()) return false;
        out = q_[i]; return true;
    }
    void Clear() { std::lock_guard<std::mutex> g(m_); q_.clear(); }
private:
    mutable std::mutex m_;
    std::deque<C2_Event> q_;
};
