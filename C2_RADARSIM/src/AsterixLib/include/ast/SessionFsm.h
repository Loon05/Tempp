#pragma once
#include <cstdint>
#include <vector>
#include "ast/AsterixConsts.h"

namespace ast {

enum SessionState {
    SESS_ST_CLOSED = 0,
    SESS_ST_OPENING,
    SESS_ST_OPEN,
    SESS_ST_CLOSING
};

enum ServiceState {
    SVC_ST_CLOSED = 0,
    SVC_ST_OPENING,
    SVC_ST_OPEN,
    SVC_ST_CLOSING
};

enum FsmActionType {
    ACTION_NONE = 0,
    ACTION_SEND_ACK_CONNECT,
    ACTION_SEND_REJ_CONNECT,
    ACTION_SEND_ACK_DISCONN,
    ACTION_SEND_ACK_SERVICE,
    ACTION_SEND_REJ_SERVICE,
    ACTION_SEND_ACK_TERSERV,
    ACTION_SEND_REQ_CONNECT,
    ACTION_SEND_REQ_DISCONN,
    ACTION_SEND_DEF_SERVICE,
    ACTION_SEND_TER_SERVICE,
    ACTION_CLOSE_SESSION,
    ACTION_RESET_KEEP_ALIVE
};

struct FsmAction {
    FsmActionType type;
    uint8_t       paramCode; // Reason code or SID
};

class SessionFsm {
public:
    SessionFsm(bool isServer = false);

    SessionState GetSessionState() const { return m_sessionState; }
    ServiceState GetServiceState() const { return m_serviceState; }
    bool IsSessionOpen() const { return m_sessionState == SESS_ST_OPEN; }
    bool IsTrackServiceOpen() const { return m_serviceState == SVC_ST_OPEN; }

    // Set time scaling factor (for accelerated testing: 1 = normal, 10 = 10x faster)
    void SetTimeScale(double scale) { m_timeScale = (scale > 0.0) ? scale : 1.0; }
    double GetTimeScale() const { return m_timeScale; }

    // Event handlers for received messages
    std::vector<FsmAction> OnRecvReqConnect(uint8_t uid, bool isUidAllowed, bool hasCapacity, bool isDuplicate);
    std::vector<FsmAction> OnRecvAckConnect(uint8_t sessionPortOffset = 0);
    std::vector<FsmAction> OnRecvRejConnect(uint8_t reasonCode);

    std::vector<FsmAction> OnRecvDefService(uint8_t sid);
    std::vector<FsmAction> OnRecvAckService(uint8_t sid);
    std::vector<FsmAction> OnRecvRejService(uint8_t sid, uint8_t reasonCode);

    std::vector<FsmAction> OnRecvTerService(uint8_t sid);
    std::vector<FsmAction> OnRecvAckTerServ(uint8_t sid);

    std::vector<FsmAction> OnRecvReqDisconn();
    std::vector<FsmAction> OnRecvAckDisconn();

    // User initiated requests (Client side)
    std::vector<FsmAction> UserRequestConnect(uint8_t uid);
    std::vector<FsmAction> UserRequestService(uint8_t sid = SID_TRACK);
    std::vector<FsmAction> UserTerminateService(uint8_t sid = SID_TRACK);
    std::vector<FsmAction> UserRequestDisconnect();

    // Periodic tick timer (elapsedSeconds is physical time since last tick)
    std::vector<FsmAction> OnTimerTick(double elapsedSeconds);

    // Reset state
    void Reset();

    double GetTimeSinceLastRx() const { return m_timeSinceLastRx; }
    double GetTimeSinceLastTxKeepAlive() const { return m_timeSinceLastTxKeepAlive; }

private:
    bool         m_isServer;
    SessionState m_sessionState;
    ServiceState m_serviceState;
    double       m_timeScale;

    double       m_timeSinceLastRx;           // For 180s session timeout
    double       m_timeSinceLastTxKeepAlive;  // For 60s periodic keep-alive
    double       m_disconnectTimer;           // For 10s disconnect timeout
    double       m_serviceReqTimer;           // For 60s service req timeout
    int          m_connectRetryCount;
    double       m_connectRetryTimer;
};

const char* GetSessionStateName(SessionState st);
const char* GetServiceStateName(ServiceState st);

} // namespace ast
