#include "CCSenso.h"
#include <afx.h>
#include <cstring>

static const char* LISTRADA_HEADER = "List of Score-3000 radar info";

CC_Senso::CC_Senso() {
    LoadFile();
    if (m_sensors.empty()) {
        // Add default radar site
        C2_Senso* pDef = new C2_Senso();
        pDef->m_Uid = 1;
        pDef->m_IdCode = 1;
        pDef->m_szName = _T("HaNoi_Radar");
        pDef->m_IsOpen = 1;
        pDef->m_TypSrc = 1;
        m_sensors.push_back(pDef);
    }
}

CC_Senso::~CC_Senso() {
    Clear();
}

void CC_Senso::Clear() {
    for (size_t i = 0; i < m_sensors.size(); ++i) {
        delete m_sensors[i];
    }
    m_sensors.clear();
}

bool CC_Senso::Add(C2_Senso* pSensor) {
    if (!pSensor || m_sensors.size() >= ast::MAX_SENSORS) return false;
    // Check ID unique
    for (size_t i = 0; i < m_sensors.size(); ++i) {
        if (m_sensors[i]->m_IdCode == pSensor->m_IdCode) return false;
    }
    m_sensors.push_back(pSensor);
    return true;
}

bool CC_Senso::Remove(uint8_t idCode) {
    for (auto it = m_sensors.begin(); it != m_sensors.end(); ++it) {
        if ((*it)->m_IdCode == idCode) {
            delete *it;
            m_sensors.erase(it);
            return true;
        }
    }
    return false;
}

C2_Senso* CC_Senso::FindById(uint8_t idCode) const {
    for (size_t i = 0; i < m_sensors.size(); ++i) {
        if (m_sensors[i]->m_IdCode == idCode) return m_sensors[i];
    }
    return nullptr;
}

C2_Senso* CC_Senso::FindByAddr(const uint8_t addr[4]) const {
    for (size_t i = 0; i < m_sensors.size(); ++i) {
        if (std::memcmp(m_sensors[i]->m_Addr, addr, 4) == 0) return m_sensors[i];
    }
    return nullptr;
}

uint8_t CC_Senso::GetAvailableRadarMask() const {
    uint8_t mask = 0;
    for (size_t i = 0; i < m_sensors.size(); ++i) {
        C2_Senso* s = m_sensors[i];
        if (s->m_IsOpen && s->m_StLink == ast::STAT_SESS_OPEN) {
            int radarIdx = s->m_IdCode - 1; // 1..8
            if (radarIdx >= 0 && radarIdx < 8) {
                mask |= static_cast<uint8_t>(1 << radarIdx);
            }
        }
    }
    if (mask == 0) mask = 0x01; // Simulation virtual radar fallback (SAC=0x01)
    return mask;
}

bool CC_Senso::LoadFile(LPCTSTR lpszPath) {
    CFile file;
    if (!file.Open(lpszPath, CFile::modeRead | CFile::shareDenyNone)) {
        return false;
    }

    ULONGLONG fileLen = file.GetLength();
    if (fileLen < 32) {
        file.Close();
        return false;
    }

    Clear();
    uint8_t header[32];
    file.Read(header, 32);

    uint8_t rec[36];
    while (file.Read(rec, 36) == 36) {
        // Check sync marker 0xFF 0xFF 0xFF
        if (rec[0] == 0xFF && rec[1] == 0xFF && rec[2] == 0xFF) {
            C2_Senso* s = new C2_Senso();
            char szName[21] = {0};
            std::memcpy(szName, &rec[3], 20);
            s->m_szName = szName;
            s->m_IdCode = rec[23];
            s->m_IsOpen = rec[24];
            s->m_TypSrc = rec[25];
            std::memcpy(s->m_Addr, &rec[26], 4);
            s->m_StLink = s->m_IsOpen ? ast::STAT_SESS_OPEN : ast::STAT_SESS_NONE;
            m_sensors.push_back(s);
            if (m_sensors.size() >= ast::MAX_SENSORS) break;
        }
    }

    file.Close();
    return true;
}

bool CC_Senso::SaveFile(LPCTSTR lpszPath) {
    CFile file;
    if (!file.Open(lpszPath, CFile::modeCreate | CFile::modeWrite)) {
        return false;
    }

    uint8_t header[32] = {0};
    std::strncpy(reinterpret_cast<char*>(header), LISTRADA_HEADER, 31);
    file.Write(header, 32);

    for (size_t i = 0; i < m_sensors.size(); ++i) {
        C2_Senso* s = m_sensors[i];
        uint8_t rec[36] = {0};
        rec[0] = 0xFF; rec[1] = 0xFF; rec[2] = 0xFF; // Sync marker

        CT2CA pszName(s->m_szName);
        std::strncpy(reinterpret_cast<char*>(&rec[3]), pszName, 19);
        rec[23] = s->m_IdCode;
        rec[24] = s->m_IsOpen;
        rec[25] = s->m_TypSrc;
        std::memcpy(&rec[26], s->m_Addr, 4);
        file.Write(rec, 36);
    }

    file.Close();
    return true;
}
