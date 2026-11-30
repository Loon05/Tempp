#include "CSession.h"

C2_Session::C2_Session(C2TestDlg* pDlg)
    : m_pDlg(pDlg), m_socket(pDlg), m_bOpen(false) {}

C2_Session::~C2_Session() {
    Close();
}

bool C2_Session::Open(UINT nLocPort, const CString& strLocAddr) {
    Close();
    LPCTSTR pszAddr = strLocAddr.IsEmpty() ? nullptr : static_cast<LPCTSTR>(strLocAddr);
    if (!m_socket.Create(nLocPort, SOCK_DGRAM, FD_READ, pszAddr)) {
        return false;
    }
    m_bOpen = true;
    return true;
}

void C2_Session::Close() {
    if (m_bOpen) {
        m_socket.Close();
        m_bOpen = false;
    }
}

bool C2_Session::SendMsg(const uint8_t* pBuff, int nLen, const CString& strRmtAddr, UINT nRmtPort) {
    if (!m_bOpen || !pBuff || nLen <= 0) return false;
    int sent = m_socket.SendTo(pBuff, nLen, nRmtPort, strRmtAddr);
    return (sent == nLen);
}
