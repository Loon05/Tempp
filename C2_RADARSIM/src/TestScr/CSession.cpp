#include "CSession.h"
#include "CCSession.h"
#include "ast/Cat061.h"
#include "ast/Time128.h"

C2_SessionSocket::C2_SessionSocket(C2_Session* pSession)
    : m_pSession(pSession) {}

void C2_SessionSocket::OnReceive(int nErrorCode) {
    CAsyncSocket::OnReceive(nErrorCode);
    if (nErrorCode != 0 || !m_pSession) return;

    CString strFromAddr;
    UINT nFromPort = 0;
    int nRead = ReceiveFrom(m_szBuff, sizeof(m_szBuff), strFromAddr, nFromPort);
    if (nRead >= 3) {
        m_pSession->OnRecvPacket(m_szBuff, nRead, strFromAddr, nFromPort);
    }
}

C2_Session::C2_Session(uint8_t idSess, CC_Session* pParent)
    : m_IdSess(idSess),
      m_Uid(0),
      m_SessionPort(ast::PUR_SESSION_PORT_BASE + idSess),
      m_ClientPort(0),
      m_StLink(ast::STAT_SESS_NONE),
      m_TmLink(0),
      m_fsm(true), // Server mode
      m_socket(this),
      m_pParent(pParent) {}

C2_Session::~C2_Session() {
    StopSession();
}

bool C2_Session::StartSession(const CString& clientAddr, UINT clientPort, uint8_t uid) {
    StopSession();
    m_ClientAddr = clientAddr;
    m_ClientPort = clientPort;
    m_Uid = uid;
    m_TmLink = 0;
    m_StLink = ast::STAT_SESS_OPEN;

    if (!m_socket.Create(m_SessionPort, SOCK_DGRAM, FD_READ)) {
        m_StLink = ast::STAT_SESS_NONE;
        return false;
    }

    m_fsm.Reset();
    m_fsm.OnRecvReqConnect(uid, true, true, false);
    return true;
}

void C2_Session::StopSession() {
    m_socket.Close();
    m_StLink = ast::STAT_SESS_NONE;
    m_fsm.Reset();
}

bool C2_Session::SendData(const uint8_t* pBuf, int nLen) {
    if (!pBuf || nLen <= 0 || m_StLink == ast::STAT_SESS_NONE) return false;
    int sent = m_socket.SendTo(pBuf, nLen, m_ClientPort, m_ClientAddr);
    return (sent == nLen);
}

void C2_Session::OnRecvPacket(const uint8_t* pBuf, int nLen, const CString& strFromAddr, UINT nFromPort) {
    m_TmLink = 0; // Reset inactivity counter on receiving data
    m_StLink = ast::STAT_SESS_OPEN;
    m_ClientAddr = strFromAddr;
    m_ClientPort = nFromPort;

    if (pBuf[0] == ast::CAT_061) {
        ast::Msg061 msg;
        if (ast::Decode061(pBuf, nLen, msg) == ast::DS_OK) {
            SYSTEMTIME st; GetLocalTime(&st);
            uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

            if (msg.type == ast::MSG_REQ_CONNECT) {
                // Keep-alive packet on session port: reset timer
                m_fsm.OnRecvReqConnect(msg.uid, true, true, true);
                if (m_pParent) m_pParent->NotifySessionsChanged(false);
            } else if (msg.type == ast::MSG_DEF_SERVICE) {
                auto actions = m_fsm.OnRecvDefService(msg.sid);
                bool openedTrack = false;
                for (size_t i = 0; i < actions.size(); ++i) {
                    if (actions[i].type == ast::ACTION_SEND_ACK_SERVICE) {
                        uint8_t rep[32];
                        size_t repLen = ast::Encode061ByIndex(7, msg.sid, m_Uid, t128, rep, sizeof(rep));
                        SendData(rep, static_cast<int>(repLen));
                        if (msg.sid == ast::SID_TRACK) openedTrack = true;
                    } else if (actions[i].type == ast::ACTION_SEND_REJ_SERVICE) {
                        uint8_t rep[32];
                        size_t repLen = ast::Encode061ByIndex(8, actions[i].paramCode, m_Uid, t128, rep, sizeof(rep));
                        SendData(rep, static_cast<int>(repLen));
                    }
                }
                if (m_pParent) m_pParent->NotifySessionsChanged(openedTrack);
            } else if (msg.type == ast::MSG_TER_SERVICE) {
                m_fsm.OnRecvTerService(msg.sid);
                uint8_t rep[32];
                size_t repLen = ast::Encode061ByIndex(9, msg.sid, m_Uid, t128, rep, sizeof(rep));
                SendData(rep, static_cast<int>(repLen));
                if (m_pParent) m_pParent->NotifySessionsChanged(false);
            } else if (msg.type == ast::MSG_REQ_DISCONN) {
                m_fsm.OnRecvReqDisconn();
                uint8_t rep[32];
                size_t repLen = ast::Encode061ByIndex(4, 0, m_Uid, t128, rep, sizeof(rep));
                SendData(rep, static_cast<int>(repLen));
                StopSession();
                if (m_pParent) m_pParent->NotifySessionsChanged(false);
            }
        }
    }
}

bool C2_Session::OnCheckLinkTimer() {
    if (m_StLink == ast::STAT_SESS_NONE) return false;

    m_TmLink++; // Every 5 seconds

    // Thresholds from AI_AGENT_BUILD_SPEC.md §3.7:
    // Session: 33 (165s) -> WARN, 35 (175s) -> STOP, 36 (180s) -> Drop/close
    if (m_TmLink >= 36) {
        StopSession();
        return false;
    } else if (m_TmLink >= 35) {
        m_StLink = ast::STAT_SESS_STOP;
    } else if (m_TmLink >= 33) {
        m_StLink = ast::STAT_SESS_WARN;
    } else {
        m_StLink = ast::STAT_SESS_OPEN;
    }

    return true;
}
