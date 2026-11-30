#pragma once
#include "stdafx.h"
#include "CSession.h"
#include <vector>

class TestScrDlg;

class C2_RequestSocket : public CAsyncSocket {
public:
    C2_RequestSocket(CC_Session* pParent = nullptr);
    void SetParent(CC_Session* pParent) { m_pParent = pParent; }

protected:
    virtual void OnReceive(int nErrorCode) override;

private:
    CC_Session* m_pParent;
    uint8_t     m_szBuff[2048];
};

class CC_Session {
public:
    CC_Session(TestScrDlg* pDlg = nullptr);
    ~CC_Session();

    bool StartListening(UINT nPort = ast::PUR_REQUEST_PORT);
    void StopListening();

    void OnRecvRequest(const uint8_t* pBuf, int nLen, const CString& strFromAddr, UINT nFromPort);

    void BroadcastTrackBlock(const uint8_t* pBuf, int nLen);
    void BroadcastStatus(const uint8_t* pBuf, int nLen);

    void OnTimer5s(); // Checks timeouts
    void NotifySessionsChanged(bool trackServiceJustOpened = false);

    size_t GetActiveCount() const;
    bool HasOpenTrackService() const;
    C2_Session* GetSession(size_t idx) const;
    C2_Session* FindSessionByPort(UINT nPort) const;
    void ForceDisconnect(uint8_t idSess);

private:
    TestScrDlg*               m_pDlg;
    C2_RequestSocket          m_reqSocket;
    std::vector<C2_Session*>  m_sessions;
};
