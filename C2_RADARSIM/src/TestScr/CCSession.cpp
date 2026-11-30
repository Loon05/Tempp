#include "CCSession.h"
#include "TestScrDlg.h"
#include "ast/Cat061.h"
#include "ast/Time128.h"
#include "ast/Util.h"

C2_RequestSocket::C2_RequestSocket(CC_Session* pParent)
    : m_pParent(pParent) {}

void C2_RequestSocket::OnReceive(int nErrorCode) {
    CAsyncSocket::OnReceive(nErrorCode);
    if (nErrorCode != 0 || !m_pParent) return;

    CString strFromAddr;
    UINT nFromPort = 0;
    int nRead = ReceiveFrom(m_szBuff, sizeof(m_szBuff), strFromAddr, nFromPort);
    if (nRead >= 3) {
        m_pParent->OnRecvRequest(m_szBuff, nRead, strFromAddr, nFromPort);
    }
}

CC_Session::CC_Session(TestScrDlg* pDlg)
    : m_pDlg(pDlg), m_reqSocket(this) {
    for (uint8_t i = 1; i <= ast::MAX_SESSIONS; ++i) {
        m_sessions.push_back(new C2_Session(i, this));
    }
}

CC_Session::~CC_Session() {
    StopListening();
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        delete m_sessions[i];
    }
    m_sessions.clear();
}

bool CC_Session::StartListening(UINT nPort) {
    StopListening();
    return (m_reqSocket.Create(nPort, SOCK_DGRAM, FD_READ) == TRUE);
}

void CC_Session::StopListening() {
    m_reqSocket.Close();
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        m_sessions[i]->StopSession();
    }
}

void CC_Session::NotifySessionsChanged(bool trackServiceJustOpened) {
    if (m_pDlg) {
        m_pDlg->OnSessionsChanged(trackServiceJustOpened);
    }
}

void CC_Session::OnRecvRequest(const uint8_t* pBuf, int nLen, const CString& strFromAddr, UINT nFromPort) {
    if (!pBuf || nLen < 3) return;

    if (pBuf[0] == ast::CAT_061) {
        ast::Msg061 msg;
        if (ast::Decode061(pBuf, nLen, msg) == ast::DS_OK && msg.type == ast::MSG_REQ_CONNECT) {
            SYSTEMTIME st; GetLocalTime(&st);
            uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

            // Allowed UIDs: 1..20 (NaOC=1, MRC#1=2, MRC#2=3, Aux=4..20)
            if (msg.uid == 0 || msg.uid > 20) {
                // Reject: UID not allowed
                uint8_t rejBuf[32];
                size_t rejLen = ast::Encode061ByIndex(3, ast::REJ_CONN_UID_NOT_ALLOWED, msg.uid, t128, rejBuf, sizeof(rejBuf));
                m_reqSocket.SendTo(rejBuf, static_cast<int>(rejLen), nFromPort, strFromAddr);
                return;
            }

            // Check if session with (UID, IP) already exists
            for (size_t i = 0; i < m_sessions.size(); ++i) {
                C2_Session* s = m_sessions[i];
                if (s->m_StLink != ast::STAT_SESS_NONE && s->m_Uid == msg.uid && s->m_ClientAddr == strFromAddr) {
                    // Refresh existing session
                    s->m_TmLink = 0;
                    s->m_ClientPort = nFromPort;
                    // Send ACK from session socket
                    uint8_t ackBuf[32];
                    size_t ackLen = ast::Encode061ByIndex(2, 0, msg.uid, t128, ackBuf, sizeof(ackBuf));
                    s->SendData(ackBuf, static_cast<int>(ackLen));
                    NotifySessionsChanged(false);
                    return;
                }
            }

            // Allocate smallest free session
            C2_Session* pFreeSession = nullptr;
            for (size_t i = 0; i < m_sessions.size(); ++i) {
                if (m_sessions[i]->m_StLink == ast::STAT_SESS_NONE) {
                    pFreeSession = m_sessions[i];
                    break;
                }
            }

            if (!pFreeSession) {
                // Reject: Max sessions exceeded
                uint8_t rejBuf[32];
                size_t rejLen = ast::Encode061ByIndex(3, ast::REJ_CONN_MAX_SESSIONS, msg.uid, t128, rejBuf, sizeof(rejBuf));
                m_reqSocket.SendTo(rejBuf, static_cast<int>(rejLen), nFromPort, strFromAddr);
                return;
            }

            // Start session and send ACK_CONNECT FROM THE SESSION SOCKET (Doc [5] §2.1!)
            if (pFreeSession->StartSession(strFromAddr, nFromPort, msg.uid)) {
                uint8_t ackBuf[32];
                size_t ackLen = ast::Encode061ByIndex(2, 0, msg.uid, t128, ackBuf, sizeof(ackBuf));
                pFreeSession->SendData(ackBuf, static_cast<int>(ackLen));
                NotifySessionsChanged(false);
            }
        }
    }
}

void CC_Session::BroadcastTrackBlock(const uint8_t* pBuf, int nLen) {
    if (!pBuf || nLen <= 0) return;
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        C2_Session* s = m_sessions[i];
        if (s->m_StLink != ast::STAT_SESS_NONE && s->m_fsm.IsTrackServiceOpen()) {
            s->SendData(pBuf, nLen);
        }
    }
}

void CC_Session::BroadcastStatus(const uint8_t* pBuf, int nLen) {
    if (!pBuf || nLen <= 0) return;
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        C2_Session* s = m_sessions[i];
        if (s->m_StLink != ast::STAT_SESS_NONE) {
            s->SendData(pBuf, nLen);
        }
    }
}

void CC_Session::OnTimer5s() {
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        m_sessions[i]->OnCheckLinkTimer();
    }
}

size_t CC_Session::GetActiveCount() const {
    size_t count = 0;
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i]->m_StLink != ast::STAT_SESS_NONE) count++;
    }
    return count;
}

bool CC_Session::HasOpenTrackService() const {
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i]->m_StLink != ast::STAT_SESS_NONE && m_sessions[i]->m_fsm.IsTrackServiceOpen()) {
            return true;
        }
    }
    return false;
}

C2_Session* CC_Session::GetSession(size_t idx) const {
    return (idx < m_sessions.size()) ? m_sessions[idx] : nullptr;
}

C2_Session* CC_Session::FindSessionByPort(UINT nPort) const {
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i]->m_SessionPort == nPort) return m_sessions[i];
    }
    return nullptr;
}

void CC_Session::ForceDisconnect(uint8_t idSess) {
    for (size_t i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i]->m_IdSess == idSess) {
            m_sessions[i]->StopSession();
            break;
        }
    }
    NotifySessionsChanged(false);
}
