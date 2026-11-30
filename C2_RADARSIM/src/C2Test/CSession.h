#pragma once
#include "stdafx.h"
#include "CSocket.h"

class C2TestDlg;

class C2_Session {
public:
    C2_Session(C2TestDlg* pDlg = nullptr);
    ~C2_Session();

    bool Open(UINT nLocPort, const CString& strLocAddr);
    void Close();
    bool SendMsg(const uint8_t* pBuff, int nLen, const CString& strRmtAddr, UINT nRmtPort);

    bool IsOpen() const { return m_bOpen; }

private:
    C2TestDlg* m_pDlg;
    C2_Socket  m_socket;
    bool       m_bOpen;
};
