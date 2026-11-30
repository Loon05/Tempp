#pragma once
// Rada.h (Trung tam) - C2_Rada (cau hinh 1 tram radar), CC_Rada (danh sach). BO SUNG so voi danh sach file ban dau.
#include <mutex>
#include <string>
#include <vector>
#include "Define.h"
#include <windows.h>

struct C2_Rada {
    std::string name;
    std::string ip;
    uint16_t    port = C2_LISTEN_PORT;     // cong phien cho cua Radar
    bool        enabled = true;
    uint8_t     sac = 0, sic = 0;          // hoc tu I062/010 khi nhan quy dao dau tien
};

class CC_Rada {
public:
    bool Load(const std::string& ini) {    // [Radar1] Name= Ip= Port= Enabled=   ([Radar2], ...)
        std::lock_guard<std::mutex> g(m_); v_.clear();
        for (int i = 1; i <= 32; ++i) {
            std::string sec = "Radar" + std::to_string(i); char b[128] = {};
            GetPrivateProfileStringA(sec.c_str(), "Ip", "", b, sizeof(b), ini.c_str());
            if (!b[0]) continue;
            C2_Rada r; r.ip = b; r.name = sec;
            GetPrivateProfileStringA(sec.c_str(), "Name", sec.c_str(), b, sizeof(b), ini.c_str()); r.name = b;
            r.port = (uint16_t)GetPrivateProfileIntA(sec.c_str(), "Port", C2_LISTEN_PORT, ini.c_str());
            r.enabled = GetPrivateProfileIntA(sec.c_str(), "Enabled", 1, ini.c_str()) != 0;
            v_.push_back(r);
        }
        return !v_.empty();
    }
    void Add(const C2_Rada& r) { std::lock_guard<std::mutex> g(m_); v_.push_back(r); }   // nhap tay tren giao dien
    std::vector<C2_Rada> Snapshot() const { std::lock_guard<std::mutex> g(m_); return v_; }
private:
    mutable std::mutex m_;
    std::vector<C2_Rada> v_;
};
