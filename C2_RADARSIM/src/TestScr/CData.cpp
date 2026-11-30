#include "CData.h"
#include <cstring>

C2_Data::C2_Data()
    : m_Buff(nullptr), m_Leng(0), m_Port(0) {
    std::memset(m_Addr, 0, 4);
}

C2_Data::C2_Data(const uint8_t* pData, int nLen, UINT nPort, const uint8_t addr[4])
    : m_Buff(nullptr), m_Leng(0), m_Port(nPort) {
    std::memcpy(m_Addr, addr, 4);
    Update(pData, nLen, nPort, addr);
}

C2_Data::~C2_Data() {
    delete[] m_Buff;
    m_Buff = nullptr;
}

void C2_Data::Update(const uint8_t* pData, int nLen, UINT nPort, const uint8_t addr[4]) {
    delete[] m_Buff;
    m_Buff = nullptr;
    m_Leng = nLen;
    m_Port = nPort;
    std::memcpy(m_Addr, addr, 4);

    if (pData && nLen > 0) {
        m_Buff = new uint8_t[nLen];
        std::memcpy(m_Buff, pData, nLen);
    }
}
