#include "CDlgSsion.h"
#include "TestScrDlg.h"

BEGIN_MESSAGE_MAP(CDlgSsion, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_DISCONN_SESS, &CDlgSsion::OnBnClickedDisconn)
END_MESSAGE_MAP()

CDlgSsion::CDlgSsion(TestScrDlg* pParent)
    : CDialogEx(IDD_DLG_SSION, pParent),
      m_pParentDlg(pParent),
      m_pSessionMgr(nullptr) {}

void CDlgSsion::DoDataExchange(CDataExchange* pDX) {
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_SESSIONS, m_listSessions);
}

BOOL CDlgSsion::OnInitDialog() {
    CDialogEx::OnInitDialog();

    m_listSessions.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_listSessions.InsertColumn(0, _T("Sess #"), LVCFMT_CENTER, 55);
    m_listSessions.InsertColumn(1, _T("C2 UID"), LVCFMT_CENTER, 60);
    m_listSessions.InsertColumn(2, _T("Client Endpoint (IP:Port)"), LVCFMT_LEFT, 150);
    m_listSessions.InsertColumn(3, _T("Session Port"), LVCFMT_CENTER, 85);
    m_listSessions.InsertColumn(4, _T("FSM State"), LVCFMT_CENTER, 75);
    m_listSessions.InsertColumn(5, _T("Track Service"), LVCFMT_CENTER, 85);

    RefreshSessionList();
    return TRUE;
}

void CDlgSsion::RefreshSessionList() {
    m_listSessions.DeleteAllItems();
    if (!m_pSessionMgr) return;

    size_t activeCount = 0;
    for (size_t i = 0; i < ast::MAX_SESSIONS; ++i) {
        C2_Session* s = m_pSessionMgr->GetSession(i);
        if (!s || s->m_StLink == ast::STAT_SESS_NONE) continue;
        activeCount++;

        int idx = m_listSessions.GetItemCount();
        CString sNo, sUid, sClient, sPort, sFsm, sTrack;
        sNo.Format(_T("%u"), s->m_IdSess);
        sUid.Format(_T("%u"), s->m_Uid);
        sClient.Format(_T("%s:%u"), s->m_ClientAddr.GetString(), s->m_ClientPort);
        sPort.Format(_T("%u"), s->m_SessionPort);
        sFsm = ast::GetSessionStateName(s->m_fsm.GetSessionState());
        sTrack = s->m_fsm.IsTrackServiceOpen() ? _T("OPEN") : _T("CLOSED");

        m_listSessions.InsertItem(idx, sNo);
        m_listSessions.SetItemText(idx, 1, sUid);
        m_listSessions.SetItemText(idx, 2, sClient);
        m_listSessions.SetItemText(idx, 3, sPort);
        m_listSessions.SetItemText(idx, 4, sFsm);
        m_listSessions.SetItemText(idx, 5, sTrack);
    }

    CString strCount;
    strCount.Format(_T("Active Sessions: %u / 10"), static_cast<UINT>(activeCount));
    SetDlgItemText(IDC_STATIC_SESS_COUNT, strCount);
}

void CDlgSsion::OnBnClickedDisconn() {
    if (!m_pSessionMgr) return;

    POSITION pos = m_listSessions.GetFirstSelectedItemPosition();
    if (!pos) {
        AfxMessageBox(_T("Please select a session to disconnect."), MB_ICONINFORMATION);
        return;
    }

    int idx = m_listSessions.GetNextSelectedItem(pos);
    uint8_t id = static_cast<uint8_t>(_ttoi(m_listSessions.GetItemText(idx, 0)));
    m_pSessionMgr->ForceDisconnect(id);
    RefreshSessionList();
}
