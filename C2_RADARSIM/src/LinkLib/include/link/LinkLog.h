#pragma once
// LinkLog.h - ring buffer su kien va goi Rx/Tx (thread-safe, khong dung UI).
#include <cstddef>
#include <deque>
#include <mutex>
#include "link/LinkTypes.h"

namespace lnk {

struct LinkEvent { int64_t tMs; int linkId; std::string text; LinkEvent() : tMs(0), linkId(0) {} };

class EventLog {
public:
    explicit EventLog(size_t capacity = 500);
    void   Add(int linkId, const std::string& text);        // tMs = NowMs(); day thi bo ban ghi cu nhat
    std::vector<LinkEvent> Snapshot() const;                // cu -> moi
    size_t Size() const;
    size_t Capacity() const;
    uint64_t TotalAdded() const;                            // tong da Add (ke ca bi day ra)
    void   Clear();
private:
    mutable std::mutex    m_;
    std::deque<LinkEvent> q_;
    size_t                cap_;
    uint64_t              total_;
};

struct PacketRec {
    int64_t              tMs;
    int                  linkId;     // 0 = khong thuoc lien ket nao (vd server)
    bool                 tx;         // true = gui, false = nhan
    std::string          ip;         // doi tac
    uint16_t             port;       // cong doi tac
    std::vector<uint8_t> data;       // nguyen byte goi UDP
    PacketRec() : tMs(0), linkId(0), tx(false), port(0) {}
};

class PacketLog {
public:
    explicit PacketLog(size_t capacity = 5000);
    void   Add(int linkId, bool tx, const std::string& ip, uint16_t port, const uint8_t* data, size_t len);
    std::vector<PacketRec> Snapshot() const;                // cu -> moi
    size_t Size() const;
    size_t Capacity() const;
    uint64_t TotalAdded() const;
    void   Clear();
private:
    mutable std::mutex    m_;
    std::deque<PacketRec> q_;
    size_t                cap_;
    uint64_t              total_;
};

} // namespace lnk
