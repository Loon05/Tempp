#pragma once
// Net.h - tien ich mang NOI BO cua LinkLib (khong thuoc API cong khai): Winsock RAII, UDP socket khong chan, select.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdint>
#include <string>
#include <vector>

namespace lnk {
namespace net {

// WSAStartup/WSACleanup dem tham chieu: moi doi tuong mang giu 1 WsaScope suot doi.
class WsaScope {
public:
    WsaScope();
    ~WsaScope();
private:
    WsaScope(const WsaScope&);
    WsaScope& operator=(const WsaScope&);
};

// IPv4 nghiem (ast::ParseIPv4). Tra ve IP o thu tu byte mang (network order) de dung truc tiep trong sockaddr_in.
bool ParseIp(const std::string& s, uint32_t& ipNet);
// "" hoac "0.0.0.0" = INADDR_ANY (0), con lai nghiem.
bool ParseBindIp(const std::string& s, uint32_t& ipNet);
std::string IpToString(uint32_t ipNet);

int64_t SteadyUs();                                     // dong ho don dieu that (khong qua IClock cua nguoi dung)

class UdpSocket {
public:
    UdpSocket();
    ~UdpSocket();
    // Bind (bindIpNet, port); port 0 = he thong cap. SIO_UDP_CONNRESET=FALSE (ICMP 10054 khong lam chet socket). Khong SO_REUSEADDR.
    bool Open(uint32_t bindIpNet, uint16_t port, int* wsaError = 0);
    void Close();
    bool IsOpen() const { return s_ != INVALID_SOCKET; }
    uint16_t LocalPort() const { return port_; }
    SOCKET Handle() const { return s_; }
    bool SendTo(uint32_t ipNet, uint16_t port, const uint8_t* data, size_t len);
    // >= 0: kich thuoc datagram (0 = datagram rong); -1: khong co du lieu; -2: loi thoang qua (bo qua, thu tiep).
    int RecvFrom(uint8_t* buf, size_t cap, uint32_t& ipNet, uint16_t& port);
private:
    UdpSocket(const UdpSocket&);
    UdpSocket& operator=(const UdpSocket&);
    SOCKET   s_;
    uint16_t port_;
};

// Cho den khi 1 socket doc duoc hoac het timeoutMs. ready[i] tuong ung socks[i]. n <= 60.
void WaitReadable(const SOCKET* socks, int n, int timeoutMs, bool* ready);

} // namespace net
} // namespace lnk
