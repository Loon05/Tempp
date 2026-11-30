#include "CSenso.h"

C2_Senso::C2_Senso()
    : m_Uid(1), m_szName(_T("Radar-01")), m_IdCode(1), m_IsOpen(1),
      m_TypSrc(1), m_StLink(ast::STAT_SESS_OPEN), m_TmLink(0) {
    m_Addr[0] = 127; m_Addr[1] = 0; m_Addr[2] = 0; m_Addr[3] = 1;
}

bool C2_Senso::OnCheckLink() {
    if (m_IsOpen == 0) {
        m_StLink = ast::STAT_SESS_NONE;
        return false;
    }

    m_TmLink++; // Incremented every 5 seconds

    // Thresholds from AI_AGENT_BUILD_SPEC.md §3.7
    if (m_TmLink >= 24) {        // 120s
        m_StLink = ast::STAT_SESS_STOP;
    } else if (m_TmLink >= 22) { // 110s
        m_StLink = ast::STAT_SESS_WARN;
    } else if (m_TmLink >= 20) { // 100s
        m_StLink = ast::STAT_SESS_WAIT;
    } else {
        m_StLink = ast::STAT_SESS_OPEN;
    }

    return (m_StLink == ast::STAT_SESS_OPEN);
}
