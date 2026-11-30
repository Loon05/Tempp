#include "CDlgSenso.h"
#include "TestScrDlg.h"

BEGIN_MESSAGE_MAP(CDlgSenso, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_RADAR_ADD, &CDlgSenso::OnBnClickedAdd)
    ON_BN_CLICKED(IDC_BTN_RADAR_DEL, &CDlgSenso::OnBnClickedDel)
    ON_BN_CLICKED(IDC_BTN_RADAR_SAVE, &CDlgSenso::OnBnClickedSave)
END_MESSAGE_MAP()

CDlgSenso::CDlgSenso(TestScrDlg* pParent)
    : CDialogEx(IDD_DLG_SENSO, pParent),
      m_pParentDlg(pParent),
      m_pSensoMgr(nullptr) {}

void CDlgSenso::DoDataExchange(CDataExchange* pDX) {
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_RADAR, m_listRadar);
    DDX_Control(pDX, IDC_COMBO_RADAR_TYPE, m_comboType);
    DDX_Control(pDX, IDC_IP_RADAR_ADDR, m_ipAddr);
}

BOOL CDlgSenso::OnInitDialog() {
    CDialogEx::OnInitDialog();

    m_listRadar.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_listRadar.InsertColumn(0, _T("ID"), LVCFMT_CENTER, 40);
    m_listRadar.InsertColumn(1, _T("Name"), LVCFMT_LEFT, 130);
    m_listRadar.InsertColumn(2, _T("Type"), LVCFMT_CENTER, 80);
    m_listRadar.InsertColumn(3, _T("Status"), LVCFMT_CENTER, 60);
    m_listRadar.InsertColumn(4, _T("IP Address"), LVCFMT_LEFT, 110);
    m_listRadar.InsertColumn(5, _T("Link State"), LVCFMT_CENTER, 80);

    m_comboType.ResetContent();
    m_comboType.AddString(_T("1. Marine Radar"));
    m_comboType.AddString(_T("2. AIS Receiver"));
    m_comboType.SetCurSel(0);

    m_ipAddr.SetAddress(127, 0, 0, 1);
    CheckDlgButton(IDC_CHECK_RADAR_OPEN, BST_CHECKED);
    SetDlgItemInt(IDC_EDIT_RADAR_ID, 2, FALSE);
    SetDlgItemText(IDC_EDIT_RADAR_NAME, _T("Radar-Site2"));

    RefreshSensorList();
    return TRUE;
}

void CDlgSenso::RefreshSensorList() {
    m_listRadar.DeleteAllItems();
    if (!m_pSensoMgr) return;

    for (size_t i = 0; i < m_pSensoMgr->GetCount(); ++i) {
        C2_Senso* s = m_pSensoMgr->GetAt(i);
        if (!s) continue;

        int idx = m_listRadar.GetItemCount();
        CString strId;
        strId.Format(_T("%u"), s->m_IdCode);
        m_listRadar.InsertItem(idx, strId);

        m_listRadar.SetItemText(idx, 1, s->m_szName);
        m_listRadar.SetItemText(idx, 2, (s->m_TypSrc == 2) ? _T("AIS") : _T("Radar"));
        m_listRadar.SetItemText(idx, 3, s->m_IsOpen ? _T("Open") : _T("Closed"));

        CString strIp;
        strIp.Format(_T("%u.%u.%u.%u"), s->m_Addr[0], s->m_Addr[1], s->m_Addr[2], s->m_Addr[3]);
        m_listRadar.SetItemText(idx, 4, strIp);

        CString strLink;
        switch (s->m_StLink) {
        case ast::STAT_SESS_OPEN: strLink = _T("ACTIVE"); break;
        case ast::STAT_SESS_WAIT: strLink = _T("WAIT"); break;
        case ast::STAT_SESS_WARN: strLink = _T("WARN"); break;
        case ast::STAT_SESS_STOP: strLink = _T("STOP"); break;
        default: strLink = _T("OFF"); break;
        }
        m_listRadar.SetItemText(idx, 5, strLink);
    }
}

void CDlgSenso::OnBnClickedAdd() {
    if (!m_pSensoMgr) return;

    CString strName;
    GetDlgItemText(IDC_EDIT_RADAR_NAME, strName);
    UINT nId = GetDlgItemInt(IDC_EDIT_RADAR_ID, nullptr, FALSE);

    if (strName.IsEmpty()) {
        AfxMessageBox(_T("Station name cannot be empty."), MB_ICONWARNING);
        return;
    }

    if (nId < 1 || nId > 99) {
        AfxMessageBox(_T("Station ID must be between 1 and 99."), MB_ICONWARNING);
        return;
    }

    if (m_pSensoMgr->FindById(static_cast<uint8_t>(nId))) {
        AfxMessageBox(_T("Station ID already exists! Please use a unique ID."), MB_ICONWARNING);
        return;
    }

    uint8_t ip[4];
    m_ipAddr.GetAddress(ip[0], ip[1], ip[2], ip[3]);

    C2_Senso* pNew = new C2_Senso();
    pNew->m_IdCode = static_cast<uint8_t>(nId);
    pNew->m_szName = strName;
    pNew->m_IsOpen = (IsDlgButtonChecked(IDC_CHECK_RADAR_OPEN) == BST_CHECKED) ? 1 : 0;
    pNew->m_TypSrc = static_cast<uint8_t>(m_comboType.GetCurSel() + 1);
    std::memcpy(pNew->m_Addr, ip, 4);
    pNew->m_StLink = pNew->m_IsOpen ? ast::STAT_SESS_OPEN : ast::STAT_SESS_NONE;

    if (!m_pSensoMgr->Add(pNew)) {
        delete pNew;
        AfxMessageBox(_T("Failed to add sensor. Max 16 reached or duplicate ID."), MB_ICONWARNING);
        return;
    }

    RefreshSensorList();
}

void CDlgSenso::OnBnClickedDel() {
    if (!m_pSensoMgr) return;

    POSITION pos = m_listRadar.GetFirstSelectedItemPosition();
    if (!pos) {
        AfxMessageBox(_T("Please select a sensor station to delete."), MB_ICONINFORMATION);
        return;
    }

    int idx = m_listRadar.GetNextSelectedItem(pos);
    uint8_t id = static_cast<uint8_t>(_ttoi(m_listRadar.GetItemText(idx, 0)));
    m_pSensoMgr->Remove(id);
    RefreshSensorList();
}

void CDlgSenso::OnBnClickedSave() {
    if (m_pSensoMgr) {
        m_pSensoMgr->SaveFile();
        AfxMessageBox(_T("Sensor list saved to ListRada.bin successfully."), MB_ICONINFORMATION);
    }
}
