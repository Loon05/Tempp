#include "CHost.h"
#include "ast/Util.h"

C2_Host::C2_Host()
    : m_Status(0), m_TypLnk(0), m_LocPort(0), m_RmtPort(0) {
    m_LocAddr[0] = 127; m_LocAddr[1] = 0; m_LocAddr[2] = 0; m_LocAddr[3] = 1;
    m_RmtAddr[0] = 127; m_RmtAddr[1] = 0; m_RmtAddr[2] = 0; m_RmtAddr[3] = 1;
}

uint8_t C2_Host::Compare(const C2_Host& other) const {
    if (m_LocPort != other.m_LocPort || m_RmtPort != other.m_RmtPort) return 1;
    if (std::memcmp(m_LocAddr, other.m_LocAddr, 4) != 0 ||
        std::memcmp(m_RmtAddr, other.m_RmtAddr, 4) != 0) return 2;
    return 0; // Identical
}

bool C2_Host::SetStrAddr(uint8_t* pAddr, const CString& str) {
    if (!pAddr) return false;
    CT2CA pszConverted(str);
    std::string s(pszConverted);
    return ast::ParseIPv4(s, pAddr);
}

CString C2_Host::GetStrAddr(const uint8_t* pAddr) {
    if (!pAddr) return _T("0.0.0.0");
    CString str;
    str.Format(_T("%u.%u.%u.%u"), pAddr[0], pAddr[1], pAddr[2], pAddr[3]);
    return str;
}
