// Net.cpp - xem Net.h
#include "Net.h"
#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>
#include "ast/Util.h"

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

namespace lnk {
namespace net {

namespace {
std::mutex g_wsaMutex;
int        g_wsaRefs = 0;
}

WsaScope::WsaScope() {
    std::lock_guard<std::mutex> g(g_wsaMutex);
    if (g_wsaRefs++ == 0) { WSADATA d; ::WSAStartup(MAKEWORD(2, 2), &d); }
}
WsaScope::~WsaScope() {
    std::lock_guard<std::mutex> g(g_wsaMutex);
    if (--g_wsaRefs == 0) ::WSACleanup();
}

bool ParseIp(const std::string& s, uint32_t& ipNet) {
    uint8_t b[4];
    if (!ast::ParseIPv4(s, b)) return false;
    std::memcpy(&ipNet, b, 4);                          // b[0] la byte dau tien tren day = network order
    return true;
}
bool ParseBindIp(const std::string& s, uint32_t& ipNet) {
    if (s.empty() || s == "0.0.0.0") { ipNet = 0; return true; }
    return ParseIp(s, ipNet);
}
std::string IpToString(uint32_t ipNet) {
    uint8_t b[4]; std::memcpy(b, &ipNet, 4);
    return ast::FormatIPv4(b);
}

int64_t SteadyUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

UdpSocket::UdpSocket() : s_(INVALID_SOCKET), port_(0) {}
UdpSocket::~UdpSocket() { Close(); }

bool UdpSocket::Open(uint32_t bindIpNet, uint16_t port, int* wsaError) {
    Close();
    SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) { if (wsaError) *wsaError = ::WSAGetLastError(); return false; }
    BOOL off = FALSE; DWORD ret = 0;
    ::WSAIoctl(s, SIO_UDP_CONNRESET, &off, sizeof(off), NULL, 0, &ret, NULL, NULL);   // ICMP port-unreachable khong lam chet socket
    int big = 1 << 20;
    ::setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&big), sizeof(big));
    u_long nb = 1; ::ioctlsocket(s, FIONBIO, &nb);
    sockaddr_in a; std::memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = bindIpNet;
    if (::bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) {
        if (wsaError) *wsaError = ::WSAGetLastError();
        ::closesocket(s); return false;
    }
    int len = sizeof(a);
    if (::getsockname(s, reinterpret_cast<sockaddr*>(&a), &len) != 0) {
        if (wsaError) *wsaError = ::WSAGetLastError();
        ::closesocket(s); return false;
    }
    s_ = s; port_ = ntohs(a.sin_port);
    return true;
}

void UdpSocket::Close() {
    if (s_ != INVALID_SOCKET) { ::closesocket(s_); s_ = INVALID_SOCKET; }
    port_ = 0;
}

bool UdpSocket::SendTo(uint32_t ipNet, uint16_t port, const uint8_t* data, size_t len) {
    if (s_ == INVALID_SOCKET) return false;
    sockaddr_in a; std::memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = ipNet;
    static const char kEmpty[1] = { 0 };
    int n = ::sendto(s_, data ? reinterpret_cast<const char*>(data) : kEmpty, static_cast<int>(len), 0,
                     reinterpret_cast<const sockaddr*>(&a), sizeof(a));
    return n == static_cast<int>(len);
}

int UdpSocket::RecvFrom(uint8_t* buf, size_t cap, uint32_t& ipNet, uint16_t& port) {
    if (s_ == INVALID_SOCKET) return -1;
    sockaddr_in a; int al = sizeof(a);
    int n = ::recvfrom(s_, reinterpret_cast<char*>(buf), static_cast<int>(cap), 0, reinterpret_cast<sockaddr*>(&a), &al);
    if (n >= 0) { ipNet = a.sin_addr.s_addr; port = ntohs(a.sin_port); return n; }
    int e = ::WSAGetLastError();
    if (e == WSAEWOULDBLOCK) return -1;
    if (e == WSAEMSGSIZE) { ipNet = a.sin_addr.s_addr; port = ntohs(a.sin_port); return -2; }   // datagram lon hon bo dem: bo
    return -2;                                                                                   // 10054 va loi khac: bo qua
}

void WaitReadable(const SOCKET* socks, int n, int timeoutMs, bool* ready) {
    for (int i = 0; i < n; ++i) ready[i] = false;
    if (n <= 0) { std::this_thread::sleep_for(std::chrono::milliseconds(timeoutMs)); return; }
    fd_set fs; FD_ZERO(&fs);
    for (int i = 0; i < n; ++i) FD_SET(socks[i], &fs);
    timeval tv; tv.tv_sec = timeoutMs / 1000; tv.tv_usec = (timeoutMs % 1000) * 1000;
    if (::select(0, &fs, NULL, NULL, &tv) > 0)
        for (int i = 0; i < n; ++i) ready[i] = FD_ISSET(socks[i], &fs) != 0;
}

} // namespace net
} // namespace lnk
