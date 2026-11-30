#include "CSocket.h"
#include "C2TestDlg.h"

C2_Socket::C2_Socket(C2TestDlg* pDlg) : m_pDlg(pDlg) {}

C2_Socket::~C2_Socket() {}

void C2_Socket::OnReceive(int nErrorCode) {
    CAsyncSocket::OnReceive(nErrorCode);
    if (nErrorCode != 0) return;

    CString strFromAddr;
    UINT nFromPort = 0;
    int nRead = ReceiveFrom(m_szBuff, sizeof(m_szBuff), strFromAddr, nFromPort);
    if (nRead >= 3 && m_pDlg != nullptr) {
        m_pDlg->ProcSessData(strFromAddr, nFromPort, m_szBuff, nRead);
    }
}
