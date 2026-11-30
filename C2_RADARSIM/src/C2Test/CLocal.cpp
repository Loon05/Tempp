#include "CLocal.h"
#include <afx.h>

C2_Local::C2_Local() {
    SetDefault();
}

void C2_Local::SetDefault() {
    m_ModeApp = 0x00; // Stopped, Client mode
    m_MsgType = 0;    // MSG_REQ_CONNECT
    m_ViewStr = 0;    // Hex
    m_LocUid  = 2;    // NaOC=1, MRC#1=2
    m_LocPort = 8015;
    m_RmtPort = 8000;

    m_LocAddr[0] = 127; m_LocAddr[1] = 0; m_LocAddr[2] = 0; m_LocAddr[3] = 1;
    m_RmtAddr[0] = 127; m_RmtAddr[1] = 0; m_RmtAddr[2] = 0; m_RmtAddr[3] = 1;

    m_TimeScale = 1.0;
    m_AutoKeepAlive = true;
    m_AutoReply = false;
}

bool C2_Local::LoadFile(LPCTSTR lpszPath) {
    CFile file;
    if (!file.Open(lpszPath, CFile::modeRead | CFile::shareDenyNone)) {
        SetDefault();
        return false;
    }

    uint8_t buf[16];
    UINT nRead = file.Read(buf, 16);
    file.Close();

    if (nRead < 16) {
        SetDefault();
        return false;
    }

    m_LocUid  = buf[1];
    m_LocPort = (static_cast<uint16_t>(buf[2]) << 8) | buf[3];
    m_LocAddr[0] = buf[4]; m_LocAddr[1] = buf[5]; m_LocAddr[2] = buf[6]; m_LocAddr[3] = buf[7];
    m_RmtPort = (static_cast<uint16_t>(buf[8]) << 8) | buf[9];
    m_RmtAddr[0] = buf[10]; m_RmtAddr[1] = buf[11]; m_RmtAddr[2] = buf[12]; m_RmtAddr[3] = buf[13];

    // If a dynamic session port (8001..8010) was saved previously, reset to request port 8000
    if (m_RmtPort >= 8001 && m_RmtPort <= 8010) {
        m_RmtPort = 8000;
    }
    if (m_LocPort == 0) m_LocPort = 8015;
    if (m_RmtPort == 0) m_RmtPort = 8000;
    if (m_LocUid == 0)  m_LocUid  = 2;

    return true;
}

bool C2_Local::SaveFile(LPCTSTR lpszPath) {
    CFile file;
    if (!file.Open(lpszPath, CFile::modeCreate | CFile::modeWrite)) {
        return false;
    }

    uint16_t savedRmtPort = m_RmtPort;
    if (savedRmtPort >= 8001 && savedRmtPort <= 8010) {
        savedRmtPort = 8000;
    }

    uint8_t buf[16] = {0};
    buf[0] = 0x00;
    buf[1] = m_LocUid;
    buf[2] = static_cast<uint8_t>((m_LocPort >> 8) & 0xFF);
    buf[3] = static_cast<uint8_t>(m_LocPort & 0xFF);
    buf[4] = m_LocAddr[0]; buf[5] = m_LocAddr[1]; buf[6] = m_LocAddr[2]; buf[7] = m_LocAddr[3];
    buf[8] = static_cast<uint8_t>((savedRmtPort >> 8) & 0xFF);
    buf[9] = static_cast<uint8_t>(savedRmtPort & 0xFF);
    buf[10] = m_RmtAddr[0]; buf[11] = m_RmtAddr[1]; buf[12] = m_RmtAddr[2]; buf[13] = m_RmtAddr[3];

    file.Write(buf, 16);
    file.Close();
    return true;
}
