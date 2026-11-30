#include "ast/SessionFsm.h"

namespace ast {

const char* GetSessionStateName(SessionState st) {
    switch (st) {
    case SESS_ST_CLOSED:  return "Closed";
    case SESS_ST_OPENING: return "Opening";
    case SESS_ST_OPEN:    return "Open";
    case SESS_ST_CLOSING: return "Closing";
    default:              return "Unknown";
    }
}

const char* GetServiceStateName(ServiceState st) {
    switch (st) {
    case SVC_ST_CLOSED:  return "Closed";
    case SVC_ST_OPENING: return "Opening";
    case SVC_ST_OPEN:    return "Open";
    case SVC_ST_CLOSING: return "Closing";
    default:             return "Unknown";
    }
}

SessionFsm::SessionFsm(bool isServer)
    : m_isServer(isServer),
      m_sessionState(SESS_ST_CLOSED),
      m_serviceState(SVC_ST_CLOSED),
      m_timeScale(1.0),
      m_timeSinceLastRx(0.0),
      m_timeSinceLastTxKeepAlive(0.0),
      m_disconnectTimer(0.0),
      m_serviceReqTimer(0.0),
      m_connectRetryCount(0),
      m_connectRetryTimer(0.0) {}

void SessionFsm::Reset() {
    m_sessionState = SESS_ST_CLOSED;
    m_serviceState = SVC_ST_CLOSED;
    m_timeSinceLastRx = 0.0;
    m_timeSinceLastTxKeepAlive = 0.0;
    m_disconnectTimer = 0.0;
    m_serviceReqTimer = 0.0;
    m_connectRetryCount = 0;
    m_connectRetryTimer = 0.0;
}

std::vector<FsmAction> SessionFsm::OnRecvReqConnect(uint8_t uid, bool isUidAllowed, bool hasCapacity, bool isDuplicate) {
    std::vector<FsmAction> actions;
    (void)uid;

    if (!m_isServer) {
        // Client does not accept REQ_CONNECT
        return actions;
    }

    if (isDuplicate && m_sessionState == SESS_ST_OPEN) {
        // Keep-alive from existing session, reset timer, no state change
        m_timeSinceLastRx = 0.0;
        FsmAction a;
        a.type = ACTION_RESET_KEEP_ALIVE;
        a.paramCode = 0;
        actions.push_back(a);
        return actions;
    }

    if (!isUidAllowed) {
        FsmAction a;
        a.type = ACTION_SEND_REJ_CONNECT;
        a.paramCode = REJ_CONN_UID_NOT_ALLOWED;
        actions.push_back(a);
        return actions;
    }

    if (!hasCapacity) {
        FsmAction a;
        a.type = ACTION_SEND_REJ_CONNECT;
        a.paramCode = REJ_CONN_MAX_SESSIONS;
        actions.push_back(a);
        return actions;
    }

    // Accept connection
    m_sessionState = SESS_ST_OPEN;
    m_timeSinceLastRx = 0.0;
    FsmAction a;
    a.type = ACTION_SEND_ACK_CONNECT;
    a.paramCode = 0;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvAckConnect(uint8_t sessionPortOffset) {
    std::vector<FsmAction> actions;
    (void)sessionPortOffset;

    if (!m_isServer && (m_sessionState == SESS_ST_OPENING || m_sessionState == SESS_ST_CLOSED)) {
        m_sessionState = SESS_ST_OPEN;
        m_timeSinceLastRx = 0.0;
        m_timeSinceLastTxKeepAlive = 0.0;
        m_connectRetryCount = 0;
    }
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvRejConnect(uint8_t reasonCode) {
    std::vector<FsmAction> actions;
    (void)reasonCode;

    if (!m_isServer) {
        m_sessionState = SESS_ST_CLOSED;
    }
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvDefService(uint8_t sid) {
    std::vector<FsmAction> actions;
    m_timeSinceLastRx = 0.0;

    if (!m_isServer) return actions;

    if (m_sessionState != SESS_ST_OPEN) {
        FsmAction a;
        a.type = ACTION_SEND_REJ_SERVICE;
        a.paramCode = REJ_SVC_NO_ACTIVE_SESSION;
        actions.push_back(a);
        return actions;
    }

    if (sid != SID_TRACK) {
        FsmAction a;
        a.type = ACTION_SEND_REJ_SERVICE;
        a.paramCode = REJ_SVC_SID_NOT_SUPPORTED;
        actions.push_back(a);
        return actions;
    }

    m_serviceState = SVC_ST_OPEN;
    FsmAction a;
    a.type = ACTION_SEND_ACK_SERVICE;
    a.paramCode = sid;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvAckService(uint8_t sid) {
    std::vector<FsmAction> actions;
    m_timeSinceLastRx = 0.0;

    if (!m_isServer && m_serviceState == SVC_ST_OPENING) {
        if (sid == SID_TRACK) {
            m_serviceState = SVC_ST_OPEN;
        }
    }
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvRejService(uint8_t sid, uint8_t reasonCode) {
    std::vector<FsmAction> actions;
    (void)sid; (void)reasonCode;
    m_timeSinceLastRx = 0.0;

    if (!m_isServer) {
        m_serviceState = SVC_ST_CLOSED;
    }
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvTerService(uint8_t sid) {
    std::vector<FsmAction> actions;
    m_timeSinceLastRx = 0.0;

    if (!m_isServer) return actions;

    m_serviceState = SVC_ST_CLOSED;
    FsmAction a;
    a.type = ACTION_SEND_ACK_TERSERV;
    a.paramCode = sid;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvAckTerServ(uint8_t sid) {
    std::vector<FsmAction> actions;
    (void)sid;
    m_timeSinceLastRx = 0.0;

    if (!m_isServer) {
        m_serviceState = SVC_ST_CLOSED;
    }
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvReqDisconn() {
    std::vector<FsmAction> actions;
    m_timeSinceLastRx = 0.0;

    if (m_isServer) {
        m_sessionState = SESS_ST_CLOSED;
        m_serviceState = SVC_ST_CLOSED;
        FsmAction a;
        a.type = ACTION_SEND_ACK_DISCONN;
        a.paramCode = 0;
        actions.push_back(a);

        FsmAction aClose;
        aClose.type = ACTION_CLOSE_SESSION;
        aClose.paramCode = 0;
        actions.push_back(aClose);
    }
    return actions;
}

std::vector<FsmAction> SessionFsm::OnRecvAckDisconn() {
    std::vector<FsmAction> actions;
    m_sessionState = SESS_ST_CLOSED;
    m_serviceState = SVC_ST_CLOSED;
    FsmAction a;
    a.type = ACTION_CLOSE_SESSION;
    a.paramCode = 0;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::UserRequestConnect(uint8_t uid) {
    std::vector<FsmAction> actions;
    if (m_isServer) return actions;

    m_sessionState = SESS_ST_OPENING;
    m_timeSinceLastRx = 0.0;
    m_timeSinceLastTxKeepAlive = 0.0;

    FsmAction a;
    a.type = ACTION_SEND_REQ_CONNECT;
    a.paramCode = uid;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::UserRequestService(uint8_t sid) {
    std::vector<FsmAction> actions;
    if (m_isServer || m_sessionState != SESS_ST_OPEN) return actions;

    m_serviceState = SVC_ST_OPENING;
    m_serviceReqTimer = 0.0;

    FsmAction a;
    a.type = ACTION_SEND_DEF_SERVICE;
    a.paramCode = sid;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::UserTerminateService(uint8_t sid) {
    std::vector<FsmAction> actions;
    if (m_isServer || m_serviceState != SVC_ST_OPEN) return actions;

    m_serviceState = SVC_ST_CLOSING;
    m_disconnectTimer = 0.0;

    FsmAction a;
    a.type = ACTION_SEND_TER_SERVICE;
    a.paramCode = sid;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::UserRequestDisconnect() {
    std::vector<FsmAction> actions;
    if (m_isServer) return actions;

    m_sessionState = SESS_ST_CLOSING;
    m_serviceState = SVC_ST_CLOSED;
    m_disconnectTimer = 0.0;

    FsmAction a;
    a.type = ACTION_SEND_REQ_DISCONN;
    a.paramCode = 0;
    actions.push_back(a);
    return actions;
}

std::vector<FsmAction> SessionFsm::OnTimerTick(double elapsedSeconds) {
    std::vector<FsmAction> actions;
    double scaledElapsed = elapsedSeconds * m_timeScale;

    if (m_sessionState == SESS_ST_OPEN) {
        m_timeSinceLastRx += scaledElapsed;
        m_timeSinceLastTxKeepAlive += scaledElapsed;

        // Session timeout after 180s of inactivity
        if (m_timeSinceLastRx >= SESSION_TIMEOUT_SEC) {
            m_sessionState = SESS_ST_CLOSED;
            m_serviceState = SVC_ST_CLOSED;
            FsmAction a;
            a.type = ACTION_CLOSE_SESSION;
            a.paramCode = 0;
            actions.push_back(a);
            return actions;
        }

        // Periodic keep-alive for client (REQ_CONNECT every 60s)
        if (!m_isServer && m_timeSinceLastTxKeepAlive >= KEEP_ALIVE_INTERVAL_SEC) {
            m_timeSinceLastTxKeepAlive = 0.0;
            FsmAction a;
            a.type = ACTION_SEND_REQ_CONNECT;
            a.paramCode = 0;
            actions.push_back(a);
        }
    } else if (m_sessionState == SESS_ST_CLOSING) {
        m_disconnectTimer += scaledElapsed;
        // Document [5]: Disconnect timeout is 10s
        if (m_disconnectTimer >= DISCONNECT_TIMEOUT_SEC) {
            m_sessionState = SESS_ST_CLOSED;
            m_serviceState = SVC_ST_CLOSED;
            FsmAction a;
            a.type = ACTION_CLOSE_SESSION;
            a.paramCode = 0;
            actions.push_back(a);
        }
    } else if (m_serviceState == SVC_ST_CLOSING) {
        m_disconnectTimer += scaledElapsed;
        if (m_disconnectTimer >= DISCONNECT_TIMEOUT_SEC) {
            m_serviceState = SVC_ST_CLOSED;
        }
    } else if (m_serviceState == SVC_ST_OPENING) {
        m_serviceReqTimer += scaledElapsed;
        if (m_serviceReqTimer >= SERVICE_REQ_TIMEOUT_SEC) {
            m_serviceState = SVC_ST_CLOSED;
        }
    }

    return actions;
}

} // namespace ast
