// MainDlg.cpp - cua so chinh C2Center.
// Moi thao tac UI chay tren UI thread; chi doc snapshot tu C2Hub (LinkLib co thread rieng).
#include "pch.h"
#include "MainDlg.h"
#include "DlgRadar.h"
#include <shellapi.h>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace {
constexpr UINT_PTR kTimerUi     = 1;
constexpr UINT_PTR kTimerStatus = 2;

LPCTSTR StateName(lnk::LinkState s)
{
    switch (s) {
    case lnk::LINK_IDLE:       return _T("Idle");
    case lnk::LINK_CONNECTING: return _T("Connecting");
    case lnk::LINK_SESSION:    return _T("Session");
    case lnk::LINK_STREAMING:  return _T("Streaming");
    case lnk::LINK_CLOSING:    return _T("Closing");
    }
    return _T("?");
}

CString Utf8(const std::string& s)
{
    return CString(CA2W(s.c_str(), CP_UTF8));
}
} // namespace

BEGIN_MESSAGE_MAP(CMainDlg, CDialogEx)
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_BN_CLICKED(IDC_BTN_ADD,    &CMainDlg::OnAdd)
    ON_BN_CLICKED(IDC_BTN_EDIT,   &CMainDlg::OnEdit)
    ON_BN_CLICKED(IDC_BTN_DEL,    &CMainDlg::OnDel)
    ON_BN_CLICKED(IDC_BTN_TOGGLE, &CMainDlg::OnToggle)
    ON_BN_CLICKED(IDC_BTN_START,  &CMainDlg::OnStartStop)
    ON_BN_CLICKED(IDC_BTN_CFG,    &CMainDlg::OnCfg)
    ON_BN_CLICKED(IDC_BTN_PKTS,   &CMainDlg::OnPkts)
    ON_BN_CLICKED(IDC_BTN_EVENTS, &CMainDlg::OnEvents)
END_MESSAGE_MAP()

CMainDlg::CMainDlg(CWnd* pParent) : CDialogEx(IDD_C2CENTER_DIALOG, pParent) {}

void CMainDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_RADAR, m_listRadar);
    DDX_Control(pDX, IDC_LIST_TRACK, m_listTrack);
    DDX_Control(pDX, IDC_ED_INFO,    m_edInfo);
    DDX_Control(pDX, IDC_MAP,        m_view);
}

// ------------------------------------------------------------------ khoi tao
BOOL CMainDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    SetWindowText(_T("C2Center - Trung tâm C2"));

    TCHAR mod[MAX_PATH] = {};
    GetModuleFileName(nullptr, mod, MAX_PATH);
    CString dir(mod);
    const int p = dir.ReverseFind(_T('\\'));
    dir = dir.Left(p + 1);
    m_iniPath = dir + _T("c2center.ini");
    m_statusPath = dir + _T("c2center_status.txt");
    CStringA iniA(m_iniPath);

    SetupColumns();
    m_hub.SetClock(&lnk::SystemClock());   // singleton: song lau hon C2Hub

    if (GetFileAttributes(m_iniPath) != INVALID_FILE_ATTRIBUTES) {
        m_hub.LoadIni(std::string((LPCSTR)iniA));
        char b[64] = {};
        GetPrivateProfileStringA("View", "CenterLat", "21.0285", b, sizeof(b), iniA);
        m_viewLat = atof(b);
        GetPrivateProfileStringA("View", "CenterLon", "105.8542", b, sizeof(b), iniA);
        m_viewLon = atof(b);
        GetPrivateProfileStringA("View", "RangeKm", "0", b, sizeof(b), iniA);
        m_viewRangeKm = atof(b);
    } else {
        lnk::CenterConfig cc;
        cc.uid = 2; cc.bindIp = "0.0.0.0"; cc.timeScale = 1.0;
        m_hub.SetCenter(cc);
        for (int i = 0; i < 3; ++i) {
            lnk::RadarConfig r;
            r.name = "Radar-" + std::to_string(i + 1);
            r.ip = "127.0.0.1";
            r.port = (uint16_t)(8000 + i * 100);
            r.enabled = true;
            m_hub.AddRadar(r);
        }
        SaveConfig();
    }
    m_view.SetConfig(m_viewLat, m_viewLon, m_viewRangeKm);

    bool anyEnabled = false;
    std::vector<lnk::LinkInfo> links = m_hub.Links();
    for (size_t i = 0; i < links.size(); ++i) anyEnabled = anyEnabled || links[i].cfg.enabled;
    if (anyEnabled && !m_hub.Start()) {
        AfxMessageBox(_T("Không thể khởi động trung tâm (BindIp sai)?"), MB_ICONERROR);
    }

    m_pEvents = new CDlgLog(&m_hub, 0, this);
    if (m_pEvents->Create(IDD_LOG_DIALOG, this)) m_pEvents->ShowWindow(SW_HIDE);
    m_pPkts = new CDlgLog(&m_hub, 1, this);
    if (m_pPkts->Create(IDD_LOG_DIALOG, this)) m_pPkts->ShowWindow(SW_HIDE);

    SetTimer(kTimerUi, 500, nullptr);
    SetTimer(kTimerStatus, 1000, nullptr);

    RefreshRadars(links);
    RefreshInfo(links);
    WriteStatus(links);                 // có file ngay từ lúc mở (không cần đợi 1s)
    return TRUE;
}

void CMainDlg::SetupColumns()
{
    struct { LPCTSTR name; int w; } rc[] = {
        { _T("Bật"), 35 }, { _T("Tên"), 70 }, { _T("IP:Port"), 95 }, { _T("Trạng thái"), 70 },
        { _T("SIC"), 35 }, { _T("Track"), 45 }, { _T("Offset(ms)"), 60 }, { _T("RTT(ms)"), 55 },
        { _T("Quality"), 55 }, { _T("Late"), 40 }, { _T("Dup"), 38 }, { _T("Gap"), 38 },
        { _T("ClockStep"), 60 },
    };
    for (int i = 0; i < _countof(rc); ++i) m_listRadar.InsertColumn(i, rc[i].name, LVCFMT_LEFT, rc[i].w);

    struct { LPCTSTR name; int w; } tc[] = {
        { _T("Radar"), 70 }, { _T("TN"), 45 }, { _T("Lat"), 75 }, { _T("Lon"), 75 },
        { _T("Alt"), 55 }, { _T("Hdg/Spd"), 75 }, { _T("Giờ radar"), 95 },
        { _T("Giờ hiệu chỉnh"), 100 }, { _T("Q"), 35 }, { _T("Epoch"), 50 },
    };
    for (int i = 0; i < _countof(tc); ++i) m_listTrack.InsertColumn(i, tc[i].name, LVCFMT_LEFT, tc[i].w);

    const DWORD ex = LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER;
    m_listRadar.SetExtendedStyle(m_listRadar.GetExtendedStyle() | ex);
    m_listTrack.SetExtendedStyle(m_listTrack.GetExtendedStyle() | ex);
}

// ------------------------------------------------------------------ doc snapshot -> UI
void CMainDlg::RefreshRadars(const std::vector<lnk::LinkInfo>& links)
{
    const int selected = SelectedLink();
    m_listRadar.DeleteAllItems();

    for (size_t i = 0; i < links.size(); ++i) {
        const lnk::LinkInfo& L = links[i];
        int r = m_listRadar.InsertItem(m_listRadar.GetItemCount(), _T(""));
        CString s;
        s.Format(_T("%d"), L.cfg.enabled ? 1 : 0);
        m_listRadar.SetItemText(r, 0, s);
        m_listRadar.SetItemText(r, 1, Utf8(L.cfg.name));
        s.Format(_T("%s:%u"), Utf8(L.cfg.ip).GetString(), (unsigned)L.cfg.port);
        m_listRadar.SetItemText(r, 2, s);
        m_listRadar.SetItemText(r, 3, StateName(L.state));
        s.Format(_T("%u"), (unsigned)L.sic);
        m_listRadar.SetItemText(r, 4, s);
        s.Format(_T("%u"), (unsigned)L.trackCount);
        m_listRadar.SetItemText(r, 5, s);
        s.Format(_T("%.0f"), L.sync.offsetMs);
        m_listRadar.SetItemText(r, 6, s);
        s.Format(_T("%.0f"), L.sync.rttMs);
        m_listRadar.SetItemText(r, 7, s);
        s.Format(_T("%d"), (int)L.sync.quality);
        m_listRadar.SetItemText(r, 8, s);
        s.Format(_T("%llu"), (unsigned long long)L.hist.late);
        m_listRadar.SetItemText(r, 9, s);
        s.Format(_T("%llu"), (unsigned long long)L.hist.dup);
        m_listRadar.SetItemText(r, 10, s);
        s.Format(_T("%llu"), (unsigned long long)L.hist.gap);
        m_listRadar.SetItemText(r, 11, s);
        s.Format(_T("%llu"), (unsigned long long)L.sync.clockSteps);
        m_listRadar.SetItemText(r, 12, s);
        m_listRadar.SetItemData(r, (DWORD_PTR)L.linkId);

        if (selected == L.linkId) {
            m_listRadar.SetItemState(r, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        }
    }
    if (m_listRadar.GetNextItem(-1, LVNI_SELECTED) < 0 && m_listRadar.GetItemCount() > 0) {
        m_listRadar.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        m_listRadar.EnsureVisible(0, FALSE);
    }
}

CString CMainDlg::FormatClock(double msOfDay)
{
    if (!(msOfDay >= 0.0)) msOfDay = 0.0;
    long long v = (long long)msOfDay;
    const long long day = (long long)lnk::MS_PER_DAY;
    v %= day;
    if (v < 0) v += day;
    int h = (int)(v / 3600000) % 24;
    int m = (int)(v / 60000) % 60;
    int s = (int)(v / 1000) % 60;
    int ms = (int)(v % 1000);
    CString out;
    out.Format(_T("%02d:%02d:%02d.%03d"), h, m, s, ms);
    return out;
}

void CMainDlg::RefreshTracks(const std::vector<lnk::MergedTrack>& merged,
                             const std::map<int, std::string>& names)
{
    m_listTrack.DeleteAllItems();
    for (size_t i = 0; i < merged.size(); ++i) {
        const lnk::HubTrack& h = merged[i].h;
        int r = m_listTrack.InsertItem(m_listTrack.GetItemCount(), _T(""));
        std::map<int, std::string>::const_iterator it = names.find(h.linkId);
        m_listTrack.SetItemText(r, 0, it == names.end() ? Utf8(std::string("L") + std::to_string(h.linkId)) : Utf8(it->second));
        CString s;
        s.Format(_T("%u"), (unsigned)h.t.tn);
        m_listTrack.SetItemText(r, 1, s);
        s.Format(_T("%.5f"), merged[i].latDeg);
        m_listTrack.SetItemText(r, 2, s);
        s.Format(_T("%.5f"), merged[i].lonDeg);
        m_listTrack.SetItemText(r, 3, s);
        if (h.t.hasAlt) s.Format(_T("%.0f"), h.t.altM);
        else            s = _T("-");
        m_listTrack.SetItemText(r, 4, s);
        if (h.t.hasVel) s.Format(_T("%.0f/%.1f"), h.t.headingDeg, h.t.speedMs);
        else            s = _T("-");
        m_listTrack.SetItemText(r, 5, s);
        // gio radar tho (Time128) mod ngay; correctedTimeMs da nam tren truc gio dia phuong
        const double rawMs = (double)h.rawRadarTime * lnk::MS_PER_TICK;
        m_listTrack.SetItemText(r, 6, FormatClock(rawMs));
        m_listTrack.SetItemText(r, 7, FormatClock(h.correctedTimeMs));
        s.Format(_T("%d"), (int)h.quality);
        m_listTrack.SetItemText(r, 8, s);
        s.Format(_T("%u"), (unsigned)h.epoch);
        m_listTrack.SetItemText(r, 9, s);
    }
    CString cnt;
    cnt.Format(_T("Số lượng: %u"), (unsigned)merged.size());
    SetDlgItemText(IDC_ST_COUNT, cnt);
    m_view.SetData(merged);
    m_view.Refresh();
}

void CMainDlg::RefreshInfo(const std::vector<lnk::LinkInfo>& links)
{
    const lnk::CenterConfig cc = m_hub.Center();
    CString s;
    s.Format(_T("Hub: %s\r\nLinks: %u  Tracks: %u\r\nPackets: %llu  Events: %llu\r\n")
             _T("Uid: %u  BindIp: %s\r\nTimeScale: %.3f\r\nView: %.4f, %.4f / %.0f km (0=auto)\r\n")
             _T("INI: %s\r\nStatus: %s"),
             m_hub.IsRunning() ? _T("running") : _T("stopped"),
             (unsigned)links.size(), (unsigned)m_hub.TrackCount(),
             (unsigned long long)m_hub.Packets().TotalAdded(),
             (unsigned long long)m_hub.Events().TotalAdded(),
             (unsigned)cc.uid, Utf8(cc.bindIp).GetString(), cc.timeScale,
             m_viewLat, m_viewLon, m_viewRangeKm,
             m_iniPath.GetString(), m_statusPath.GetString());
    m_edInfo.SetWindowText(s);
}

// ------------------------------------------------------------------ status.txt cho script nghiem thu
void CMainDlg::WriteStatus(const std::vector<lnk::LinkInfo>& links)
{
    CStringA pathA(m_statusPath);
    std::ofstream f((LPCSTR)pathA, std::ios::binary | std::ios::trunc);
    if (!f) return;
    std::ostringstream o;
    o.imbue(std::locale::classic());
    for (size_t i = 0; i < links.size(); ++i) {
        const lnk::LinkInfo& L = links[i];
        o << "link=" << L.linkId
          << " name=" << L.cfg.name
          << " state=" << (int)L.state
          << " ip=" << L.cfg.ip << ":" << L.cfg.port
          << " sic=" << (unsigned)L.sic
          << " tracks=" << L.trackCount
          << " offsetMs=" << (long long)llround(L.sync.offsetMs)
          << " rttMs=" << (long long)llround(L.sync.rttMs)
          << " q=" << (int)L.sync.quality
          << " late=" << L.hist.late
          << " dup=" << L.hist.dup
          << " gap=" << L.hist.gap
          << " clockStep=" << L.sync.clockSteps
          << "\r\n";
    }
    o << "TOTAL tracks=" << m_hub.TrackCount()
      << " links=" << links.size()
      << " packets=" << m_hub.Packets().TotalAdded() << "\r\n";
    const std::string text = o.str();
    f.write(text.data(), (std::streamsize)text.size());
    f.flush();
    f.close();
    CString tmpPath = m_statusPath + _T(".tmp");
    CStringA tmpA(tmpPath);
    ::MoveFileExA((LPCSTR)tmpA, (LPCSTR)pathA, MOVEFILE_REPLACE_EXISTING);
}

void CMainDlg::SaveConfig()
{
    CStringA iniA(m_iniPath);
    m_hub.SaveIni(std::string((LPCSTR)iniA));     // [Center] + [RadarN]
    // SaveIni khong giu [View] -> ghi lai rieng
    char b[64] = {};
    sprintf_s(b, sizeof(b), "%.6f", m_viewLat);
    WritePrivateProfileStringA("View", "CenterLat", b, iniA);
    sprintf_s(b, sizeof(b), "%.6f", m_viewLon);
    WritePrivateProfileStringA("View", "CenterLon", b, iniA);
    sprintf_s(b, sizeof(b), "%.6f", m_viewRangeKm);
    WritePrivateProfileStringA("View", "RangeKm", b, iniA);
}

// ------------------------------------------------------------------ su kien
int CMainDlg::SelectedLink() const
{
    POSITION p = m_listRadar.GetFirstSelectedItemPosition();
    if (!p) return 0;
    return (int)m_listRadar.GetItemData(m_listRadar.GetNextSelectedItem(p));
}

void CMainDlg::OnAdd()
{
    CDlgRadar dlg(nullptr, this);
    if (dlg.DoModal() != IDOK) return;
    lnk::RadarConfig r;
    r.name = dlg.name; r.ip = dlg.ip; r.port = dlg.port;
    r.enabled = dlg.enabled; r.localPort = dlg.localPort;
    if (m_hub.AddRadar(r) < 0) {
        AfxMessageBox(_T("Không thêm được radar (IP trùng hoặc sai, hoặc đã đủ 32 link)."), MB_ICONWARNING);
        return;
    }
    SaveConfig();
}

void CMainDlg::OnEdit()
{
    const int id = SelectedLink();
    if (id <= 0) return;
    lnk::LinkInfo li;
    if (!m_hub.GetLink(id, li)) return;
    CDlgRadar dlg(&li.cfg, this);
    if (dlg.DoModal() != IDOK) return;

    lnk::RadarConfig r;
    r.name = dlg.name; r.ip = dlg.ip; r.port = dlg.port;
    r.enabled = dlg.enabled; r.localPort = dlg.localPort;
    m_hub.RemoveRadar(id);                       // API khong co UpdateRadar
    if (m_hub.AddRadar(r) < 0) {
        m_hub.AddRadar(li.cfg);                   // khoi phuc neu cau hinh moi sai
        AfxMessageBox(_T("Không sửa được radar (IP trùng hoặc sai)."), MB_ICONWARNING);
        return;
    }
    SaveConfig();
}

void CMainDlg::OnDel()
{
    const int id = SelectedLink();
    if (id <= 0) return;
    m_hub.RemoveRadar(id);
    SaveConfig();
}

void CMainDlg::OnToggle()
{
    const int id = SelectedLink();
    if (id <= 0) return;
    lnk::LinkInfo li;
    if (!m_hub.GetLink(id, li)) return;
    m_hub.SetEnabled(id, !li.cfg.enabled);
    SaveConfig();
}

void CMainDlg::OnStartStop()
{
    if (m_hub.IsRunning()) {
        m_hub.Stop();
    } else if (!m_hub.Start()) {
        AfxMessageBox(_T("Không thể khởi động trung tâm (BindIp sai)?"), MB_ICONERROR);
    }
    SetDlgItemText(IDC_BTN_START, m_hub.IsRunning() ? _T("Tắt hub") : _T("Bật hub"));
}

void CMainDlg::OnCfg()
{
    if (GetFileAttributes(m_iniPath) == INVALID_FILE_ATTRIBUTES) SaveConfig();
    ShellExecute(GetSafeHwnd(), _T("open"), _T("notepad.exe"), m_iniPath, nullptr, SW_SHOWNORMAL);
}

void CMainDlg::ToggleLog(int mode)
{
    CDlgLog*& p = (mode == 0) ? m_pEvents : m_pPkts;
    if (!p) {
        p = new CDlgLog(&m_hub, mode, this);
        p->Create(IDD_LOG_DIALOG, this);
    }
    if (!p->GetSafeHwnd()) return;
    if (p->IsWindowVisible()) p->ShowWindow(SW_HIDE);
    else { p->ShowWindow(SW_SHOW); p->SetForegroundWindow(); p->Refresh(); }
}

void CMainDlg::OnPkts()   { ToggleLog(1); }
void CMainDlg::OnEvents() { ToggleLog(0); }

void CMainDlg::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == kTimerUi) {
        std::vector<lnk::LinkInfo> links = m_hub.Links();
        std::map<int, std::string> names;
        for (size_t i = 0; i < links.size(); ++i) names[links[i].linkId] = links[i].cfg.name;

        const double nowMs = lnk::SystemClock().Now().wallTicks * lnk::MS_PER_TICK;
        std::vector<lnk::MergedTrack> merged = m_hub.Merged(nowMs, 60000.0);

        RefreshRadars(links);
        RefreshTracks(merged, names);
        RefreshInfo(links);
        if (m_pEvents && m_pEvents->GetSafeHwnd() && m_pEvents->IsWindowVisible()) m_pEvents->Refresh();
        if (m_pPkts && m_pPkts->GetSafeHwnd() && m_pPkts->IsWindowVisible()) m_pPkts->Refresh();
        SetDlgItemText(IDC_BTN_START, m_hub.IsRunning() ? _T("Tắt hub") : _T("Bật hub"));
    } else if (nIDEvent == kTimerStatus) {
        WriteStatus(m_hub.Links());
    }
    CDialogEx::OnTimer(nIDEvent);
}

void CMainDlg::OnDestroy()
{
    KillTimer(kTimerUi);
    KillTimer(kTimerStatus);
    m_hub.Stop();                                // ngat sach TRUOC khi huy dialog con
    if (m_pEvents) { if (m_pEvents->GetSafeHwnd()) m_pEvents->DestroyWindow(); delete m_pEvents; m_pEvents = nullptr; }
    if (m_pPkts)   { if (m_pPkts->GetSafeHwnd())   m_pPkts->DestroyWindow();   delete m_pPkts; m_pPkts = nullptr; }
    CDialogEx::OnDestroy();
}
