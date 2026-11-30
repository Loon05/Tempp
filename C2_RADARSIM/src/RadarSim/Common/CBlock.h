#pragma once
// Block.h - C2_Block (1 goi tin gui/nhan) va CC_Block (ring buffer cho cua so Hex)
#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include "CDefine.h"

struct C2_Block {
    std::chrono::system_clock::time_point time;
    C2_Dir               dir = C2_Dir::Rx;
    std::string          ip;
    uint16_t             port = 0;
    std::vector<uint8_t> data;

    std::string Hex(size_t maxBytes = 64) const {
        static const char* h = "0123456789ABCDEF";
        std::string s;
        for (size_t i = 0; i < data.size() && i < maxBytes; ++i) { s += h[data[i] >> 4]; s += h[data[i] & 15]; s += ' '; }
        if (data.size() > maxBytes) s += "...";
        return s;
    }
    unsigned Cat() const { return data.empty() ? 0 : data[0]; }
};

class CC_Block {
public:
    void Add(C2_Dir dir, const std::string& ip, uint16_t port, const uint8_t* p, size_t n) {
        C2_Block b; b.time = std::chrono::system_clock::now(); b.dir = dir; b.ip = ip; b.port = port;
        b.data.assign(p, p + n);
        std::lock_guard<std::mutex> g(m_);
        q_.push_back(std::move(b));
        if ((int)q_.size() > C2_BLOCK_LOG_MAX) q_.pop_front();
        ++total_;
    }
    size_t Size() const { std::lock_guard<std::mutex> g(m_); return q_.size(); }
    uint64_t Total() const { std::lock_guard<std::mutex> g(m_); return total_; }
    bool At(size_t i, C2_Block& out) const {          // cho LVN_GETDISPINFO cua virtual list
        std::lock_guard<std::mutex> g(m_);
        if (i >= q_.size()) return false;
        out = q_[i]; return true;
    }
    // Lay goi TIEP THEO theo chi so toan cuc: dong ca "cursor + first + doc" trong MOT khoa
    // (khong race voi Add/Total rieng le khi UI doc tu thread mang).
    bool NextFrom(uint64_t& cursor, C2_Block& out) const {
        std::lock_guard<std::mutex> g(m_);
        uint64_t first = total_ - (uint64_t)q_.size();
        if (cursor < first) cursor = first;           // bi day ra khoi ring
        if (cursor >= total_) return false;           // khong co goi moi
        out = q_[(size_t)(cursor - first)];
        ++cursor;
        return true;
    }
    void Clear() { std::lock_guard<std::mutex> g(m_); q_.clear(); }
private:
    mutable std::mutex m_;
    std::deque<C2_Block> q_;
    uint64_t total_ = 0;
};
