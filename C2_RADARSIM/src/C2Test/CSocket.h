#pragma once
#include "stdafx.h"
#include <cstdint>

class C2TestDlg;

class C2_Socket : public CAsyncSocket {
public:
    C2_Socket(C2TestDlg* pDlg = nullptr);
    virtual ~C2_Socket();

    void SetDialog(C2TestDlg* pDlg) { m_pDlg = pDlg; }

protected:
    virtual void OnReceive(int nErrorCode) override;

private:
    C2TestDlg* m_pDlg;
    uint8_t    m_szBuff[2048];
};
