#pragma once
#include "stdafx.h"
#include <cstdint>

class C2_Local {
public:
    uint8_t  m_ModeApp;       // Bit 0: Run(1)/Stop(0), Bit 4: Server(1)/Client(0)
    uint8_t  m_MsgType;       // CAT 061 message index (0..9)
    uint8_t  m_ViewStr;       // 0 = Hex, 1 = ASCII
    uint8_t  m_LocUid;        // UID of C2 terminal (default 2)
    uint16_t m_LocPort;       // Local UDP port (default 8015)
    uint16_t m_RmtPort;       // Remote PUR port (default 8000)
    uint8_t  m_LocAddr[4];    // Local IPv4 address
    uint8_t  m_RmtAddr[4];    // Remote IPv4 address

    double   m_TimeScale;     // Acceleration factor
    bool     m_AutoKeepAlive; // Auto keep-alive enabled
    bool     m_AutoReply;     // Server mode auto reply

    C2_Local();
    void SetDefault();
    bool LoadFile(LPCTSTR lpszPath = _T("TestInfo.bin"));
    bool SaveFile(LPCTSTR lpszPath = _T("TestInfo.bin"));
};
