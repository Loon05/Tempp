#pragma once
#include "stdafx.h"
#include <cstdint>
#include "ast/AsterixConsts.h"

class C2_Senso {
public:
    uint8_t  m_Uid;
    CString  m_szName;
    uint8_t  m_IdCode; // 1..99
    uint8_t  m_IsOpen; // 0 = Closed, 1 = Open
    uint8_t  m_TypSrc; // 1 = Marine Radar, 2 = AIS
    uint8_t  m_Addr[4];
    uint8_t  m_StLink; // ast::STAT_SESS_*
    int      m_TmLink; // Tick counter (every 5 seconds)

    C2_Senso();
    bool OnCheckLink();
};
