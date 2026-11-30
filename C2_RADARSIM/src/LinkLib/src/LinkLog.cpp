// LinkLog.cpp - ring buffer su kien / goi tin (thread-safe).
#include "link/LinkLog.h"

namespace lnk {

EventLog::EventLog(size_t capacity) : cap_(capacity), total_(0) {}

void EventLog::Add(int linkId, const std::string& text) {
    LinkEvent e; e.tMs = NowMs(); e.linkId = linkId; e.text = text;
    std::lock_guard<std::mutex> g(m_);
    ++total_;
    if (cap_ == 0) return;
    while (q_.size() >= cap_) q_.pop_front();
    q_.push_back(e);
}
std::vector<LinkEvent> EventLog::Snapshot() const {
    std::lock_guard<std::mutex> g(m_);
    return std::vector<LinkEvent>(q_.begin(), q_.end());
}
size_t EventLog::Size() const { std::lock_guard<std::mutex> g(m_); return q_.size(); }
size_t EventLog::Capacity() const { std::lock_guard<std::mutex> g(m_); return cap_; }
uint64_t EventLog::TotalAdded() const { std::lock_guard<std::mutex> g(m_); return total_; }
void EventLog::Clear() { std::lock_guard<std::mutex> g(m_); q_.clear(); }

PacketLog::PacketLog(size_t capacity) : cap_(capacity), total_(0) {}

void PacketLog::Add(int linkId, bool tx, const std::string& ip, uint16_t port, const uint8_t* data, size_t len) {
    PacketRec r; r.tMs = NowMs(); r.linkId = linkId; r.tx = tx; r.ip = ip; r.port = port;
    if (data && len) r.data.assign(data, data + len);                 // null / rong an toan
    std::lock_guard<std::mutex> g(m_);
    ++total_;
    if (cap_ == 0) return;
    while (q_.size() >= cap_) q_.pop_front();
    q_.push_back(std::move(r));
}
std::vector<PacketRec> PacketLog::Snapshot() const {
    std::lock_guard<std::mutex> g(m_);
    return std::vector<PacketRec>(q_.begin(), q_.end());
}
size_t PacketLog::Size() const { std::lock_guard<std::mutex> g(m_); return q_.size(); }
size_t PacketLog::Capacity() const { std::lock_guard<std::mutex> g(m_); return cap_; }
uint64_t PacketLog::TotalAdded() const { std::lock_guard<std::mutex> g(m_); return total_; }
void PacketLog::Clear() { std::lock_guard<std::mutex> g(m_); q_.clear(); }

} // namespace lnk
