#pragma once
// RawNet.h - UDP tho + dung goi bang BYTE CUNG (khong dung encoder AsterixLib) de doi chung doc lap.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "TestHarness.h"

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

typedef std::vector<uint8_t> Bytes;
struct Dgram { Bytes data; std::string ip; uint16_t port; int64_t tMs; Dgram() : port(0), tMs(0) {} };

inline Bytes Hex(const std::string& s) {
    Bytes b; unsigned v = 0; int n = 0;
    for (size_t i = 0; i <= s.size(); ++i) {
        char c = i < s.size() ? s[i] : ' ';
        int d = (c >= '0' && c <= '9') ? c - '0' : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
        if (d >= 0) { v = v * 16 + d; ++n; if (n == 2) { b.push_back((uint8_t)v); v = 0; n = 0; } }
        else if (n == 1) { b.push_back((uint8_t)v); v = 0; n = 0; }
    }
    return b;
}
inline std::string ToHex(const Bytes& b) {
    std::string s; char t[4];
    for (size_t i = 0; i < b.size(); ++i) { std::sprintf(t, i ? " %02X" : "%02X", b[i]); s += t; }
    return s;
}
inline std::string H2(unsigned v) { char t[8]; std::sprintf(t, "%02X", v & 0xFF); return t; }

class RawSock {
public:
    RawSock() : s_(INVALID_SOCKET), port_(0) {}
    ~RawSock() { Close(); }
    bool Open(const std::string& ip = "127.0.0.1", uint16_t port = 0) {
        Close();
        s_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s_ == INVALID_SOCKET) return false;
        BOOL off = FALSE; DWORD ret = 0;
        ::WSAIoctl(s_, SIO_UDP_CONNRESET, &off, sizeof(off), NULL, 0, &ret, NULL, NULL);
        int big = 1 << 20; ::setsockopt(s_, SOL_SOCKET, SO_RCVBUF, (const char*)&big, sizeof(big));
        sockaddr_in a; std::memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons(port);
        ::inet_pton(AF_INET, ip.c_str(), &a.sin_addr);
        if (::bind(s_, (sockaddr*)&a, sizeof(a)) != 0) { Close(); return false; }
        int len = sizeof(a); ::getsockname(s_, (sockaddr*)&a, &len); port_ = ntohs(a.sin_port);
        return true;
    }
    void Close() { if (s_ != INVALID_SOCKET) { ::closesocket(s_); s_ = INVALID_SOCKET; } port_ = 0; }
    bool IsOpen() const { return s_ != INVALID_SOCKET; }
    uint16_t Port() const { return port_; }
    bool SendTo(const std::string& ip, uint16_t port, const Bytes& b) {
        if (s_ == INVALID_SOCKET) return false;
        sockaddr_in a; std::memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons(port);
        ::inet_pton(AF_INET, ip.c_str(), &a.sin_addr);
        return ::sendto(s_, (const char*)(b.empty() ? "" : (const char*)&b[0]), (int)b.size(), 0, (sockaddr*)&a, sizeof(a)) == (int)b.size();
    }
    bool Recv(Dgram& d, int timeoutMs) {
        if (s_ == INVALID_SOCKET) return false;
        fd_set fs; FD_ZERO(&fs); FD_SET(s_, &fs);
        timeval tv; tv.tv_sec = timeoutMs / 1000; tv.tv_usec = (timeoutMs % 1000) * 1000;
        if (::select(0, &fs, NULL, NULL, &tv) <= 0) return false;
        static thread_local std::vector<char> buf(70000);
        sockaddr_in a; int al = sizeof(a);
        int n = ::recvfrom(s_, &buf[0], (int)buf.size(), 0, (sockaddr*)&a, &al);
        if (n < 0) return false;
        d.data.assign(buf.begin(), buf.begin() + n);
        char ip[32]; ::inet_ntop(AF_INET, &a.sin_addr, ip, sizeof(ip)); d.ip = ip; d.port = ntohs(a.sin_port);
        d.tMs = NowMsT();
        return true;
    }
    void Drain() { Dgram d; while (Recv(d, 0)) {} }
private:
    SOCKET s_; uint16_t port_;
};

// ---- Loai ban tin: CAT 61 -> byte type (sau FSPEC); CAT 62/63 -> 0x3E / 0x3F; khac -> 0 ----
inline unsigned MsgType(const Bytes& b) {
    if (b.size() < 5) return 0;
    if (b[0] != 0x3D) return b[0];
    size_t i = 3; while (i < b.size() && (b[i] & 1)) ++i; ++i;
    return i < b.size() ? b[i] : 0;
}
enum { T_REQ_CONNECT = 0x11, T_REQ_DISCONN = 0x12, T_ACK_CONNECT = 0x13, T_REJ_CONNECT = 0x14, T_ACK_DISCONN = 0x15,
       T_DEF_SERVICE = 0x21, T_TER_SERVICE = 0x25, T_ACK_SERVICE = 0x26, T_REJ_SERVICE = 0x27, T_ACK_TERSERV = 0x2E,
       T_CAT062 = 0x3E, T_CAT063 = 0x3F };

// ---- Khung CAT-061/063 dung tu byte cung (time = 00 00 01) ----
inline Bytes F_ReqConnect(unsigned uid)  { return Hex("3D 00 09 A8 11 " + H2(uid) + " 00 00 01"); }
inline Bytes F_ReqDisconn(unsigned uid)  { return Hex("3D 00 09 A8 12 " + H2(uid) + " 00 00 01"); }
inline Bytes F_DefService(unsigned uid, unsigned sid) { return Hex("3D 00 0A AC 21 " + H2(uid) + " 00 00 01 " + H2(sid)); }
inline Bytes F_TerService(unsigned uid, unsigned sid) { return Hex("3D 00 0A AC 25 " + H2(uid) + " 00 00 01 " + H2(sid)); }
inline Bytes F_AckConnect(unsigned sac, unsigned sic) { return Hex("3D 00 0B CA 13 " + H2(sac) + " " + H2(sic) + " 00 00 01 01"); }
inline Bytes F_RejConnect(unsigned sac, unsigned sic, unsigned code) { return Hex("3D 00 0D C9 04 14 " + H2(sac) + " " + H2(sic) + " 00 00 01 01 " + H2(0x40 | code)); }
inline Bytes F_AckService(unsigned sac, unsigned sic, unsigned sid) { return Hex("3D 00 0B CC 26 " + H2(sac) + " " + H2(sic) + " 00 00 01 " + H2(sid)); }
inline Bytes F_RejService(unsigned sac, unsigned sic, unsigned sid, unsigned code) { return Hex("3D 00 0F CD 02 27 " + H2(sac) + " " + H2(sic) + " 00 00 01 " + H2(sid) + " 01 00 " + H2(code)); }
inline Bytes F_AckTerserv(unsigned sac, unsigned sic, unsigned sid) { return Hex("3D 00 0B CC 2E " + H2(sac) + " " + H2(sic) + " 00 00 01 " + H2(sid)); }
inline Bytes F_AckDisconn(unsigned sac, unsigned sic) { return Hex("3D 00 0A C8 15 " + H2(sac) + " " + H2(sic) + " 00 00 01"); }
inline Bytes F_Status063(unsigned sac, unsigned sic) { return Hex("3F 00 0C F4 01 " + H2(sac) + " " + H2(sic) + " 02 00 00 01 00"); }

// ---- Ban ghi CAT-062 doc lap (tinh san bang tay, FSPEC = B9 91 41 08, SAC=1 SIC=1, time = 00 00 00) ----
//  A: TN=291 lat=21.0285 lon=105.8542 alt=3000 spd=250.0 hdg=90 type=3 tq=7
//  B: TN=4095 lat=-33.8688 lon=-151.2093 alt=-100 spd=0 hdg=270 type=0 tq=0
extern const char* const REC_A_NEW;
extern const char* const REC_A_UPD;
extern const char* const REC_B_NEW;
inline Bytes Block062(const std::string& recsHex) {
    Bytes r = Hex(recsHex); Bytes b; b.push_back(0x3E);
    unsigned len = (unsigned)r.size() + 3; b.push_back((uint8_t)(len >> 8)); b.push_back((uint8_t)len);
    b.insert(b.end(), r.begin(), r.end()); return b;
}
// Khoi huy (TSE, 3 octet) cho TN, SAC=1 SIC=1, time 00 00 00
inline Bytes Block062Term(unsigned tn) { return Hex("3E 00 10 B1 01 40 01 01 00 00 00 " + H2(tn >> 8) + " " + H2(tn) + " A1 C1 60"); }

// Che time (3 octet o offset 6..8 cua moi record) de so sanh byte chinh xac
inline Bytes MaskTime(Bytes b, size_t recOffset) { for (size_t i = 0; i < 3 && recOffset + 6 + i < b.size(); ++i) b[recOffset + 6 + i] = 0; return b; }
