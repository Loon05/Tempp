#include "CLocal.h"
#include "ast/Util.h"
#include <afx.h>

static const char* MAININFO_HEADER = "Data capture for Score3K - v3.1";

C2_Local::C2_Local() {
    SetDefault();
}

void C2_Local::SetDefault() {
    m_szAdmin = _T("admin");
    m_AddRecv.m_LocPort = 10022; // Sensor reception
    m_AddRecv.m_RmtPort = 10022;
    m_AddSend.m_LocPort = 8000;  // C2 Request Listen port
    m_AddSend.m_RmtPort = 8000;
    m_TypHead = 0;               // Raw
    m_PurNumber = 1;             // SIC = 1
    m_TimeBase = 0;              // Local
}

bool C2_Local::LoadFile(LPCTSTR lpszPath) {
    CFile file;
    if (!file.Open(lpszPath, CFile::modeRead | CFile::shareDenyNone)) {
        SetDefault();
        return false;
    }

    uint8_t buf[256];
    UINT nRead = file.Read(buf, 256);
    file.Close();

    if (nRead < 256) {
        SetDefault();
        return false;
    }

    // Decrypt bytes 32..255 using symmetric XOR
    ast::TransformConfig(&buf[32], 224);

    // Read password
    char szPwd[25] = {0};
    std::memcpy(szPwd, &buf[32], 24);
    m_szAdmin = szPwd;

    // Read m_AddRecv at offset 64
    std::memcpy(m_AddRecv.m_LocAddr, &buf[64], 4);
    std::memcpy(m_AddRecv.m_RmtAddr, &buf[68], 4);
    m_AddRecv.m_LocPort = (static_cast<uint16_t>(buf[72]) << 8) | buf[73];
    m_AddRecv.m_RmtPort = (static_cast<uint16_t>(buf[74]) << 8) | buf[75];

    // Read m_AddSend at offset 76
    std::memcpy(m_AddSend.m_LocAddr, &buf[76], 4);
    std::memcpy(m_AddSend.m_RmtAddr, &buf[80], 4);
    m_AddSend.m_LocPort = (static_cast<uint16_t>(buf[84]) << 8) | buf[85];
    m_AddSend.m_RmtPort = (static_cast<uint16_t>(buf[86]) << 8) | buf[87];

    m_TypHead = buf[88];
    m_PurNumber = (buf[90] != 0) ? buf[90] : 1;
    m_TimeBase = buf[91];

    return true;
}

bool C2_Local::SaveFile(LPCTSTR lpszPath) {
    CFile file;
    if (!file.Open(lpszPath, CFile::modeCreate | CFile::modeWrite)) {
        return false;
    }

    uint8_t buf[256] = {0};
    // Bytes 0..31: Plaintext header
    std::strncpy(reinterpret_cast<char*>(buf), MAININFO_HEADER, 31);

    // Bytes 32..255: Encrypted payload
    CT2CA pszPwd(m_szAdmin);
    std::strncpy(reinterpret_cast<char*>(&buf[32]), pszPwd, 23);

    // m_AddRecv at offset 64
    std::memcpy(&buf[64], m_AddRecv.m_LocAddr, 4);
    std::memcpy(&buf[68], m_AddRecv.m_RmtAddr, 4);
    buf[72] = static_cast<uint8_t>((m_AddRecv.m_LocPort >> 8) & 0xFF);
    buf[73] = static_cast<uint8_t>(m_AddRecv.m_LocPort & 0xFF);
    buf[74] = static_cast<uint8_t>((m_AddRecv.m_RmtPort >> 8) & 0xFF);
    buf[75] = static_cast<uint8_t>(m_AddRecv.m_RmtPort & 0xFF);

    // m_AddSend at offset 76
    std::memcpy(&buf[76], m_AddSend.m_LocAddr, 4);
    std::memcpy(&buf[80], m_AddSend.m_RmtAddr, 4);
    buf[84] = static_cast<uint8_t>((m_AddSend.m_LocPort >> 8) & 0xFF);
    buf[85] = static_cast<uint8_t>(m_AddSend.m_LocPort & 0xFF);
    buf[86] = static_cast<uint8_t>((m_AddSend.m_RmtPort >> 8) & 0xFF);
    buf[87] = static_cast<uint8_t>(m_AddSend.m_RmtPort & 0xFF);

    buf[88] = m_TypHead;
    buf[90] = m_PurNumber;
    buf[91] = m_TimeBase;

    // Encrypt bytes 32..255
    ast::TransformConfig(&buf[32], 224);

    file.Write(buf, 256);
    file.Close();
    return true;
}
