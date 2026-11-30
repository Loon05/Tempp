#include "TestScrDlg.h"
#include "ast/Cat062.h"
#include "ast/Cat063.h"
#include "ast/Time128.h"

BEGIN_MESSAGE_MAP(TestScrDlg, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_LINKS, &TestScrDlg::OnBnClickedBtnLinks)
    ON_BN_CLICKED(IDC_BTN_SENSO, &TestScrDlg::OnBnClickedBtnSenso)
    ON_BN_CLICKED(IDC_BTN_SSION, &TestScrDlg::OnBnClickedBtnSsion)
    ON_BN_CLICKED(IDC_BTN_SIM, &TestScrDlg::OnBnClickedBtnSim)
    ON_WM_TIMER()
END_MESSAGE_MAP()

TestScrDlg::TestScrDlg(CWnd* pParent)
    : CDialogEx(IDD_TESTSCR_DIALOG, pParent),
      m_sessMgr(this),
      m_trackSim(21.0285, 105.8542),
      m_dlgLinks(this),
      m_dlgSenso(this),
      m_dlgSsion(this),
      m_dlgSim(this),
      m_timerTrack(0),
      m_timerLink(0),
      m_timerStatus(0),
      m_simTimeS(0.0),
      m_isListening(false) {}

TestScrDlg::~TestScrDlg() {}

void TestScrDlg::DoDataExchange(CDataExchange* pDX) {
    CDialogEx::DoDataExchange(pDX);
}

BOOL TestScrDlg::OnInitDialog() {
    CDialogEx::OnInitDialog();

    // Load configs
    m_local.LoadFile();
    m_dlgLinks.SetLocalConfig(&m_local);
    m_dlgSenso.SetSensorManager(&m_sensoMgr);
    m_dlgSsion.SetSessionManager(&m_sessMgr);
    m_dlgSim.SetSimulator(&m_trackSim);

    // Get child dialog frame coordinates and HIDE the placeholder static so it never blocks mouse clicks
    CRect rectFrame;
    CWnd* pFrame = GetDlgItem(IDC_STATIC_FRAME);
    if (pFrame) {
        pFrame->GetWindowRect(&rectFrame);
        ScreenToClient(&rectFrame);
        pFrame->ShowWindow(SW_HIDE);
    }

    m_dlgLinks.Create(IDD_DLG_LINKS, this);
    m_dlgLinks.MoveWindow(&rectFrame);

    m_dlgSenso.Create(IDD_DLG_SENSO, this);
    m_dlgSenso.MoveWindow(&rectFrame);

    m_dlgSsion.Create(IDD_DLG_SSION, this);
    m_dlgSsion.MoveWindow(&rectFrame);

    m_dlgSim.Create(IDD_DLG_SIM, this);
    m_dlgSim.MoveWindow(&rectFrame);

    // Start listening on C2 request port (default 8000)
    ApplyNetworkSettings();

    // Default tab: Simulator
    ShowSubDialog(3);

    // Start timers:
    // Timer 1: 1000ms CADENCE for CAT 062 Track generator & kinematics
    m_timerTrack = SetTimer(1, 1000, nullptr);
    // Timer 2: 5000ms for Link monitor and session timeouts
    m_timerLink = SetTimer(2, 5000, nullptr);
    // Timer 3: 60000ms for periodic CAT 063 SDPS Status
    m_timerStatus = SetTimer(3, 60000, nullptr);

    return TRUE;
}

void TestScrDlg::UpdateMainStatusText() {
    UINT reqPort = m_local.m_AddSend.m_LocPort;
    CString strStatus;
    if (m_isListening) {
        strStatus.Format(_T("PUR Online (UDP %u) | Sessions: %u/10"),
                         reqPort,
                         static_cast<UINT>(m_sessMgr.GetActiveCount()));
    } else {
        strStatus.Format(_T("Failed to bind UDP %u (Port in use)"), reqPort);
    }
    SetDlgItemText(IDC_STATIC_MAIN_STATUS, strStatus);
}

void TestScrDlg::ApplyNetworkSettings() {
    UINT reqPort = m_local.m_AddSend.m_LocPort;
    m_isListening = m_sessMgr.StartListening(reqPort);
    UpdateMainStatusText();
}

void TestScrDlg::OnSessionsChanged(bool trackServiceJustOpened) {
    m_dlgSsion.RefreshSessionList();
    UpdateMainStatusText();

    if (trackServiceJustOpened) {
        m_trackSim.ResetAnnouncements();
        BroadcastImmediateTracks();
    }
}

void TestScrDlg::BroadcastImmediateTracks() {
    if (!m_sessMgr.HasOpenTrackService()) return;

    SYSTEMTIME st;
    if (m_local.m_TimeBase == 1) GetSystemTime(&st);
    else                         GetLocalTime(&st);

    uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    uint8_t sac = m_sensoMgr.GetAvailableRadarMask();
    uint8_t sic = m_local.m_PurNumber;

    std::vector<ast::TrackRec> block;
    std::vector<ast::TrackRec> terms;
    m_trackSim.CollectBlock(m_simTimeS, t128, sac, sic, block, terms);

    for (size_t i = 0; i < terms.size(); ++i) {
        uint8_t termBuf[32];
        size_t termLen = ast::Encode062Termination(terms[i], termBuf, sizeof(termBuf));
        if (termLen > 0) {
            m_sessMgr.BroadcastTrackBlock(termBuf, static_cast<int>(termLen));
        }
    }

    if (!block.empty()) {
        uint8_t blockBuf[1024];
        size_t blockLen = ast::Encode062(&block[0], block.size(), blockBuf, sizeof(blockBuf));
        if (blockLen > 0) {
            m_sessMgr.BroadcastTrackBlock(blockBuf, static_cast<int>(blockLen));
        }
    }
}

void TestScrDlg::ShowSubDialog(int tabIndex) {
    m_dlgLinks.ShowWindow(tabIndex == 0 ? SW_SHOW : SW_HIDE);
    m_dlgSenso.ShowWindow(tabIndex == 1 ? SW_SHOW : SW_HIDE);
    m_dlgSsion.ShowWindow(tabIndex == 2 ? SW_SHOW : SW_HIDE);
    m_dlgSim.ShowWindow(tabIndex == 3 ? SW_SHOW : SW_HIDE);

    if (tabIndex == 1) m_dlgSenso.RefreshSensorList();
    if (tabIndex == 2) m_dlgSsion.RefreshSessionList();
    if (tabIndex == 3) m_dlgSim.RefreshTrackList();
}

void TestScrDlg::OnBnClickedBtnLinks() { ShowSubDialog(0); }
void TestScrDlg::OnBnClickedBtnSenso() { ShowSubDialog(1); }
void TestScrDlg::OnBnClickedBtnSsion() { ShowSubDialog(2); }
void TestScrDlg::OnBnClickedBtnSim()   { ShowSubDialog(3); }

void TestScrDlg::OnCancel() {
    if (m_timerTrack)  KillTimer(m_timerTrack);
    if (m_timerLink)   KillTimer(m_timerLink);
    if (m_timerStatus) KillTimer(m_timerStatus);

    m_sessMgr.StopListening();
    CDialogEx::OnCancel();
}

void TestScrDlg::OnTimer(UINT_PTR nIDEvent) {
    if (nIDEvent == 1) {
        // Track Cadence Timer (every 1.0 second)
        m_simTimeS += 1.0;

        if (m_dlgSim.IsSimRunning()) {
            m_trackSim.StepKinematics(1.0);
            BroadcastImmediateTracks();

            // Refresh Simulator track table if visible
            if (m_dlgSim.IsWindowVisible()) {
                m_dlgSim.RefreshTrackList();
            }
        }
    } else if (nIDEvent == 2) {
        // 5-second Link timer
        for (size_t i = 0; i < m_sensoMgr.GetCount(); ++i) {
            C2_Senso* s = m_sensoMgr.GetAt(i);
            if (s) s->OnCheckLink();
        }
        m_sessMgr.OnTimer5s();
        UpdateMainStatusText();

        if (m_dlgSsion.IsWindowVisible()) m_dlgSsion.RefreshSessionList();
        if (m_dlgSenso.IsWindowVisible()) m_dlgSenso.RefreshSensorList();
    } else if (nIDEvent == 3) {
        // 60-second CAT 063 SDPS Status timer
        SYSTEMTIME st;
        if (m_local.m_TimeBase == 1) GetSystemTime(&st);
        else                         GetLocalTime(&st);

        uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
        uint8_t sac = m_sensoMgr.GetAvailableRadarMask();
        uint8_t sic = m_local.m_PurNumber;

        uint8_t statBuf[32];
        size_t statLen = ast::Encode063Status(sac, sic, ast::SID_TRACK, t128, false, false, statBuf, sizeof(statBuf));
        if (statLen > 0) {
            m_sessMgr.BroadcastStatus(statBuf, static_cast<int>(statLen));
        }
    }
}
