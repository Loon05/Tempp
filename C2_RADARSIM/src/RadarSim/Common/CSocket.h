#pragma once
// Socket.h - C2_Socket: boc Winsock UDP (RAII). Chi danh cho Windows.
// Luu y MFC: #include <winsock2.h> TRUOC <afxwin.h>, hoac dat trong pch.h, tranh xung dot winsock.h.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <cstdint>
#pragma comment(lib, "ws2_32.lib")

class C2_Socket {
public:
    C2_Socket() = default;
    ~C2_Socket() { Close(); }
    C2_Socket(const C2_Socket&) = delete;
    C2_Socket& operator=(const C2_Socket&) = delete;

    static bool Startup()  { WSADATA w; return WSAStartup(MAKEWORD(2, 2), &w) == 0; }   // goi 1 lan o InitInstance
    static void Cleanup()  { WSACleanup(); }

    bool Open(uint16_t localPort /*0 = he dieu hanh chon*/) {
        Close();
        s_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s_ == INVALID_SOCKET) return false;
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons(localPort);
        if (::bind(s_, (sockaddr*)&a, sizeof(a)) != 0) { Close(); return false; }
        return true;
    }
    void Close() { if (s_ != INVALID_SOCKET) { ::closesocket(s_); s_ = INVALID_SOCKET; } }
    bool IsOpen() const { return s_ != INVALID_SOCKET; }

    uint16_t LocalPort() const {
        sockaddr_in a{}; int l = sizeof(a);
        if (s_ == INVALID_SOCKET || ::getsockname(s_, (sockaddr*)&a, &l) != 0) return 0;
        return ntohs(a.sin_port);
    }
    int SendTo(const uint8_t* p, int n, const std::string& ip, uint16_t port) {
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port);
        if (InetPtonA(AF_INET, ip.c_str(), &a.sin_addr) != 1) return -1;
        return ::sendto(s_, (const char*)p, n, 0, (sockaddr*)&a, sizeof(a));
    }
    // >0: so byte nhan; 0: het thoi gian cho; <0: loi / socket da dong
    int RecvFrom(uint8_t* buf, int cap, int timeoutMs, std::string& ip, uint16_t& port) {
        if (s_ == INVALID_SOCKET) return -1;
        fd_set fs; FD_ZERO(&fs); FD_SET(s_, &fs);
        timeval tv{ timeoutMs / 1000, (timeoutMs % 1000) * 1000 };
        int r = ::select(0, &fs, nullptr, nullptr, &tv);
        if (r <= 0) return r;
        sockaddr_in a{}; int l = sizeof(a);
        int n = ::recvfrom(s_, (char*)buf, cap, 0, (sockaddr*)&a, &l);
        if (n < 0) return (WSAGetLastError() == WSAECONNRESET) ? 0 : -1;   // ICMP port-unreachable cua UDP: bo qua
        char b[INET_ADDRSTRLEN] = {}; InetNtopA(AF_INET, &a.sin_addr, b, sizeof(b));
        ip = b; port = ntohs(a.sin_port); return n;
    }
private:
    SOCKET s_ = INVALID_SOCKET;
};
