#pragma once
#include "stdafx.h"
#include "CHost.h"
#include <cstdint>

class C2_Local {
public:
    CString  m_szAdmin;     // Admin password
    C2_Host  m_AddRecv;     // Sensor UDP reception link (Port >= 10000)
    C2_Host  m_AddSend;     // C2 Distribution listen link (Port 8000)
    uint8_t  m_TypHead;     // 0: Raw, 1: Prefix 4B IP, 2: Prefix 2-digit station ID
    uint8_t  m_PurNumber;   // SIC (1..100)
    uint8_t  m_TimeBase;    // 0: Local, 1: UTC

    C2_Local();
    void SetDefault();
    bool LoadFile(LPCTSTR lpszPath = _T("MainInfo.bin"));
    bool SaveFile(LPCTSTR lpszPath = _T("MainInfo.bin"));
};
