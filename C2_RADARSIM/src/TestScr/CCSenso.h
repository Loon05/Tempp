#pragma once
#include "stdafx.h"
#include "CSenso.h"
#include <vector>

class CC_Senso {
public:
    CC_Senso();
    ~CC_Senso();

    void Clear();
    bool LoadFile(LPCTSTR lpszPath = _T("ListRada.bin"));
    bool SaveFile(LPCTSTR lpszPath = _T("ListRada.bin"));

    bool Add(C2_Senso* pSensor);
    bool Remove(uint8_t idCode);
    C2_Senso* FindById(uint8_t idCode) const;
    C2_Senso* FindByAddr(const uint8_t addr[4]) const;

    size_t GetCount() const { return m_sensors.size(); }
    C2_Senso* GetAt(size_t index) const {
        return (index < m_sensors.size()) ? m_sensors[index] : nullptr;
    }

    uint8_t GetAvailableRadarMask() const; // SAC bitmask (bit 0 = radar 1 ... bit 7 = radar 8)

private:
    std::vector<C2_Senso*> m_sensors;
};
