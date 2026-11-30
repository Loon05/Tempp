#pragma once
#include "stdafx.h"
#include <cstdint>
#include "ast/AsterixConsts.h"
#include "ast/SessionFsm.h"

class CC_Session;

class C2_SessionSocket : public CAsyncSocket {
public:
    C2_SessionSocket(class C2_Session* pSession = nullptr);
    void SetSession(class C2_Session* pSession) { m_pSession = pSession; }

protected:
    virtual void OnReceive(int nErrorCode) override;

private:
    class C2_Session* m_pSession;
    uint8_t           m_szBuff[2048];
};

class C2_Session {
public:
    uint8_t            m_IdSess;       // Session index (1..10)
    uint8_t            m_Uid;          // Client UID
    uint16_t           m_SessionPort;  // 8000 + n
    CString            m_ClientAddr;
    UINT               m_ClientPort;
    uint8_t            m_StLink;       // ast::STAT_SESS_*
    int                m_TmLink;       // Inactivity counter
    ast::SessionFsm    m_fsm;

    C2_SessionSocket   m_socket;
    CC_Session*        m_pParent;

    C2_Session(uint8_t idSess, CC_Session* pParent);
    ~C2_Session();

    bool StartSession(const CString& clientAddr, UINT clientPort, uint8_t uid);
    void StopSession();
    bool SendData(const uint8_t* pBuf, int nLen);

    void OnRecvPacket(const uint8_t* pBuf, int nLen, const CString& strFromAddr, UINT nFromPort);
    bool OnCheckLinkTimer(); // 5-second check
};
