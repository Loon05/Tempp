#include "CDlgSim.h"
#include "TestScrDlg.h"
#include "ast/Geo.h"

BEGIN_MESSAGE_MAP(CDlgSim, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_SIM_START, &CDlgSim::OnBnClickedStart)
    ON_BN_CLICKED(IDC_BTN_SIM_STOP, &CDlgSim::OnBnClickedStop)
    ON_BN_CLICKED(IDC_BTN_SIM_ADD_TRK, &CDlgSim::OnBnClickedAddTrk)
    ON_BN_CLICKED(IDC_BTN_SIM_DEL_TRK, &CDlgSim::OnBnClickedDelTrk)
    ON_CBN_SELCHANGE(IDC_COMBO_SCENARIO, &CDlgSim::OnCbnSelchangeScenario)
END_MESSAGE_MAP()

CDlgSim::CDlgSim(TestScrDlg* pParent)
    : CDialogEx(IDD_DLG_SIM, pParent),
      m_pParentDlg(pParent),
      m_pSim(nullptr),
      m_bRunning(true) {}

void CDlgSim::DoDataExchange(CDataExchange* pDX) {
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_COMBO_SCENARIO, m_comboScenario);
    DDX_Control(pDX, IDC_LIST_SIM_TRACKS, m_listTracks);
}

BOOL CDlgSim::OnInitDialog() {
    CDialogEx::OnInitDialog();

    m_listTracks.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_listTracks.InsertColumn(0, _T("Trk #"), LVCFMT_CENTER, 50);
    m_listTracks.InsertColumn(1, _T("Model"), LVCFMT_CENTER, 60);
    m_listTracks.InsertColumn(2, _T("X East (m)"), LVCFMT_RIGHT, 80);
    m_listTracks.InsertColumn(3, _T("Y North (m)"), LVCFMT_RIGHT, 80);
    m_listTracks.InsertColumn(4, _T("Speed (m/s)"), LVCFMT_RIGHT, 75);
    m_listTracks.InsertColumn(5, _T("Heading (deg)"), LVCFMT_RIGHT, 75);
    m_listTracks.InsertColumn(6, _T("Alt (m)"), LVCFMT_RIGHT, 65);

    m_comboScenario.ResetContent();
    m_comboScenario.AddString(_T("1. Default (Multi-target CV + CT)"));
    m_comboScenario.AddString(_T("2. Coordinated Turn Pattern"));
    m_comboScenario.AddString(_T("3. Converging Crossing"));
    m_comboScenario.SetCurSel(0);

    SetDlgItemText(IDC_EDIT_SIM_CADENCE, _T("1.0"));
    SetDlgItemText(IDC_EDIT_SIM_PERIOD, _T("5.0"));
    SetDlgItemText(IDC_STATIC_SIM_STATUS, _T("Simulation Status: RUNNING (1.0s Cadence / 5.0s Period)"));

    RefreshTrackList();
    return TRUE;
}

void CDlgSim::RefreshTrackList() {
    m_listTracks.DeleteAllItems();
    if (!m_pSim) return;

    const auto& tracks = m_pSim->GetTracks();
    for (size_t i = 0; i < tracks.size(); ++i) {
        const auto& t = tracks[i];
        if (t.deleted) continue;

        int idx = m_listTracks.GetItemCount();
        CString sNo, sModel, sX, sY, sSpd, sHdg, sAlt;
        sNo.Format(_T("%u"), t.trackNo);
        sModel = (t.model == ast::MOTION_CT) ? _T("CT (Turn)") : _T("CV (Linear)");
        sX.Format(_T("%.1f"), t.x);
        sY.Format(_T("%.1f"), t.y);

        double spd = 0.0, hdg = 0.0;
        ast::VelocityCartesianToPolar(t.vx, t.vy, spd, hdg);
        sSpd.Format(_T("%.1f"), spd);
        sHdg.Format(_T("%.1f"), hdg);
        sAlt.Format(_T("%.0f"), t.alt);

        m_listTracks.InsertItem(idx, sNo);
        m_listTracks.SetItemText(idx, 1, sModel);
        m_listTracks.SetItemText(idx, 2, sX);
        m_listTracks.SetItemText(idx, 3, sY);
        m_listTracks.SetItemText(idx, 4, sSpd);
        m_listTracks.SetItemText(idx, 5, sHdg);
        m_listTracks.SetItemText(idx, 6, sAlt);
    }
}

void CDlgSim::OnBnClickedStart() {
    m_bRunning = true;
    SetDlgItemText(IDC_STATIC_SIM_STATUS, _T("Simulation Status: RUNNING"));
}

void CDlgSim::OnBnClickedStop() {
    m_bRunning = false;
    SetDlgItemText(IDC_STATIC_SIM_STATUS, _T("Simulation Status: PAUSED"));
}

void CDlgSim::OnCbnSelchangeScenario() {
    if (!m_pSim) return;
    int sel = m_comboScenario.GetCurSel();
    if (sel == 0) m_pSim->LoadDefaultScenario();
    else if (sel == 1) m_pSim->LoadTurnScenario();
    else if (sel == 2) m_pSim->LoadCrossingScenario();
    RefreshTrackList();
}

void CDlgSim::OnBnClickedAddTrk() {
    if (!m_pSim) return;
    uint16_t nextNo = static_cast<uint16_t>(m_pSim->GetActiveTrackCount() + 10);
    ast::SimTrack t;
    t.trackNo = nextNo;
    t.x = -15000.0;
    t.y = 12000.0;
    ast::VelocityPolarToCartesian(240.0, 120.0, t.vx, t.vy);
    t.alt = 5500.0;
    t.model = ast::MOTION_CV;
    m_pSim->AddTrack(t);
    if (m_pParentDlg) m_pParentDlg->BroadcastImmediateTracks();
    RefreshTrackList();
}

void CDlgSim::OnBnClickedDelTrk() {
    if (!m_pSim) return;
    POSITION pos = m_listTracks.GetFirstSelectedItemPosition();
    if (!pos) {
        AfxMessageBox(_T("Please select a track to terminate."), MB_ICONINFORMATION);
        return;
    }
    int idx = m_listTracks.GetNextSelectedItem(pos);
    uint16_t no = static_cast<uint16_t>(_ttoi(m_listTracks.GetItemText(idx, 0)));
    m_pSim->DeleteTrack(no); // Marked for termination, TSE=1 will be sent immediately!
    if (m_pParentDlg) m_pParentDlg->BroadcastImmediateTracks();
    RefreshTrackList();
}
