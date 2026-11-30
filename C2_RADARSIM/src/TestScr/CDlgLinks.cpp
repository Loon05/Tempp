#include "CDlgLinks.h"
#include "TestScrDlg.h"

BEGIN_MESSAGE_MAP(CDlgLinks, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_APPLY_LINKS, &CDlgLinks::OnBnClickedApply)
END_MESSAGE_MAP()

CDlgLinks::CDlgLinks(TestScrDlg* pParent)
    : CDialogEx(IDD_DLG_LINKS, pParent),
      m_pParentDlg(pParent),
      m_pLocal(nullptr) {}

void CDlgLinks::DoDataExchange(CDataExchange* pDX) {
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_COMBO_HEAD, m_comboHead);
    DDX_Control(pDX, IDC_COMBO_TIMEBASE, m_comboTimeBase);
}

BOOL CDlgLinks::OnInitDialog() {
    CDialogEx::OnInitDialog();

    m_comboHead.ResetContent();
    m_comboHead.AddString(_T("0. Raw / No Header"));
    m_comboHead.AddString(_T("1. 4-Byte IP Prefix (IP, Data)"));
    m_comboHead.AddString(_T("2. 2-Digit ASCII ID Prefix (ID, Data)"));

    m_comboTimeBase.ResetContent();
    m_comboTimeBase.AddString(_T("0. Local Time (Doc [5]/[7] Default)"));
    m_comboTimeBase.AddString(_T("1. UTC Time"));

    if (m_pLocal) {
        SetDlgItemInt(IDC_EDIT_RECV_PORT, m_pLocal->m_AddRecv.m_LocPort, FALSE);
        SetDlgItemInt(IDC_EDIT_SEND_PORT, m_pLocal->m_AddSend.m_LocPort, FALSE);
        SetDlgItemInt(IDC_EDIT_PUR_NUM, m_pLocal->m_PurNumber, FALSE);
        m_comboHead.SetCurSel(m_pLocal->m_TypHead);
        m_comboTimeBase.SetCurSel(m_pLocal->m_TimeBase);
    }

    return TRUE;
}

void CDlgLinks::OnBnClickedApply() {
    if (!m_pLocal) return;

    UINT nRecvPort = GetDlgItemInt(IDC_EDIT_RECV_PORT, nullptr, FALSE);
    UINT nSendPort = GetDlgItemInt(IDC_EDIT_SEND_PORT, nullptr, FALSE);
    UINT nPurNum   = GetDlgItemInt(IDC_EDIT_PUR_NUM, nullptr, FALSE);

    // Rule C-03: Sensor Ingest port constraint >= 10000
    if (nRecvPort < 10000) {
        AfxMessageBox(_T("Sensor UDP Ingest Port must be >= 10000!"), MB_ICONWARNING);
        return;
    }

    if (nSendPort < 1024 || nSendPort > 65535) {
        AfxMessageBox(_T("C2 Request Listen Port must be between 1024 and 65535!"), MB_ICONWARNING);
        return;
    }

    m_pLocal->m_AddRecv.m_LocPort = static_cast<uint16_t>(nRecvPort);
    m_pLocal->m_AddSend.m_LocPort = static_cast<uint16_t>(nSendPort);
    m_pLocal->m_PurNumber = static_cast<uint8_t>(nPurNum > 0 && nPurNum <= 100 ? nPurNum : 1);
    m_pLocal->m_TypHead = static_cast<uint8_t>(m_comboHead.GetCurSel());
    m_pLocal->m_TimeBase = static_cast<uint8_t>(m_comboTimeBase.GetCurSel());

    m_pLocal->SaveFile();
    AfxMessageBox(_T("Links configuration saved to MainInfo.bin successfully."), MB_ICONINFORMATION);

    if (m_pParentDlg) {
        m_pParentDlg->ApplyNetworkSettings();
    }
}
