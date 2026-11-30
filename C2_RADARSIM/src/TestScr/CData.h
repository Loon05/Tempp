#pragma once
#include "stdafx.h"
#include <cstdint>

class C2_Data {
public:
    uint8_t* m_Buff;
    int      m_Leng;
    UINT     m_Port;
    uint8_t  m_Addr[4];

    C2_Data();
    C2_Data(const uint8_t* pData, int nLen, UINT nPort, const uint8_t addr[4]);
    ~C2_Data();

    void Update(const uint8_t* pData, int nLen, UINT nPort, const uint8_t addr[4]);

private:
    C2_Data(const C2_Data&) = delete;
    C2_Data& operator=(const C2_Data&) = delete;
};
