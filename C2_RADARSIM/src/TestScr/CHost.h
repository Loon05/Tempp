#pragma once
#include "stdafx.h"
#include <cstdint>

class C2_Host {
public:
    uint8_t  m_Status;
    uint8_t  m_TypLnk;
    uint16_t m_LocPort;
    uint16_t m_RmtPort;
    uint8_t  m_LocAddr[4];
    uint8_t  m_RmtAddr[4];

    C2_Host();
    uint8_t Compare(const C2_Host& other) const;
    static bool SetStrAddr(uint8_t* pAddr, const CString& str);
    static CString GetStrAddr(const uint8_t* pAddr);
};
