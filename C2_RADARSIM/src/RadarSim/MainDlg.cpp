// MainDlg.cpp - cua so chinh RadarSim: khai bao IP, thong tin he thong, radar PPI,
// bang phien, bang quy dao + 3 dialog mo rong (DlgLinks, DlgSess, DlgBlock).
// Mang do lnk::PurServer (LinkLib) lo; UI -> TrackStore la 1 chieu.
#include "pch.h"
#include "MainDlg.h"
#include "DlgTrack.h"
#include "DlgLinks.h"
#include <ctime>
#include <cstdlib>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CMainDlg, CDialogEx)
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_BN_CLICKED(IDC_BTN_ADD,   &CMainDlg::OnAdd)
    ON_BN_CLICKED(IDC_BTN_EDIT,  &CMainDlg::OnEdit)
    ON_BN_CLICKED(IDC_BTN_DEL,   &CMainDlg::OnDel)
    ON_BN_CLICKED(IDC_BTN_LINKS, &CMainDlg::OnLinks)
    ON_BN_CLICKED(IDC_BTN_SESS,  &CMainDlg::OnSessToggle)
    ON_BN_CLICKED(IDC_BTN_BLOCK, &CMainDlg::OnBlockToggle)
END_MESSAGE_MAP()


CMainDlg::CMainDlg(CWnd* pParent) : CDialogEx(IDD_RADARSIM_DIALOG, pParent) {}

void CMainDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_TRACK, m_listTrack);
    DDX_Control(pDX, IDC_LIST_SESS,  m_listSess);
    DDX_Control(pDX, IDC_ED_IPINFO,  m_edIPInfo);
    DDX_Control(pDX, IDC_ED_INFO,    m_edInfo);
    DDX_Control(pDX, IDC_RADAR,      m_radar);
}

// ------------------------------------------------------------------ khoi tao
BOOL CMainDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    SetWindowText(_T("RadarSim - Trạm radar giả lập"));

    // radar.ini ke ben .exe
    TCHAR mod[MAX_PATH] = {};
    GetModuleFileName(nullptr, mod, MAX_PATH);
    CString dir(mod);
    int p = dir.ReverseFind(_T('\\'));
    m_iniPath = dir.Left(p + 1) + _T("radar.ini");
    CStringA iniA(m_iniPath);
    m_local.Load(std::string((LPCSTR)iniA));

    SetupColumns();
    m_clock.SetOffset(m_local.clockOffsetSec);

    // Radar PPI: tam + range (0 = auto)
    double cLat = m_local.centerLat, cLon = m_local.centerLon;
    if (cLat == 0.0) cLat = 21.0285;
    if (cLon == 0.0) cLon = 105.8542;
    m_radar.SetConfig(cLat, cLon, m_local.rangeKm > 0 ? m_local.rangeKm * 1000.0 : 0.0);
    m_radar.SetTracks(&m_tracks);

    SeedTracks(m_local.seedTracks);       // SeedTracks=N: N track demo (script nghiem thu dung N=4)
    SyncStore();
    // ---- PurServer: cong yeu cau + cong phien base+1..+10 ----
    lnk::PurConfig cfg;
    cfg.bindIp              = m_local.bindIp;
    cfg.requestPort         = m_local.requestPort;
    cfg.sac                 = m_local.sac;
    cfg.sic                 = m_local.sic;
    cfg.allowedUids         = m_local.allowedUids;
    cfg.maxSessions         = lnk::MAX_PUR_SESSIONS;
    cfg.timeScale           = m_local.timeScale;
    cfg.trackUpdatePeriodSec= m_local.trackUpdatePeriodSec;
    cfg.clock               = &m_clock;   // dong ho da cong ClockOffsetSec
    cfg.tseRepeat           = 2;

    if (!m_server.Start(cfg, &m_store, &m_events, &m_packets)) {
        m_startError = CString(m_server.LastError().c_str());
        CString msg;
        msg.Format(_T("Không mở được cổng UDP %u (RequestPort)!\n%s"),
                   (unsigned)m_local.requestPort, m_startError.GetString());
        AfxMessageBox(msg, MB_ICONERROR);
    }

    // Dialog mo rong (modeless): tao 1 lan, an di, nut ben tren dung de toggle
    m_pSess = new CDlgSess(&m_events, this);
    if (m_pSess->Create(IDD_SESS_DIALOG, this)) {
        m_pSess->ShowWindow(SW_HIDE);
        m_pSess->SetWindowText(_T("Thông báo kết nối / phiên"));
    }
    m_pBlock = new CDlgBlock(&m_packets, this);
    if (m_pBlock->Create(IDD_BLOCK_DIALOG, this)) m_pBlock->ShowWindow(SW_HIDE);

    SetTimer(1, 500, nullptr);            // UI 500 ms; logic 1 s
    RefreshTracks();
    RefreshSessions();
    RefreshIPInfo();
    RefreshInfo();
    return TRUE;
}

void CMainDlg::SetupColumns()
{
    struct { LPCTSTR name; int w; } tcols[] = {
        { _T("TN"), 45 }, { _T("Position (Lat-Lon)"), 150 }, { _T("Hdg-Spd"), 105 },
        { _T("Alti"), 55 }, { _T("Type"), 90 }, { _T("Iden"), 70 }, { _T("TQ"), 40 },
    };
    for (int i = 0; i < _countof(tcols); ++i)
        m_listTrack.InsertColumn(i, tcols[i].name, LVCFMT_LEFT, tcols[i].w);

    struct { LPCTSTR name; int w; } scols[] = {
        { _T("ID"), 35 }, { _T("Cổng phiên"), 70 }, { _T("UID"), 40 },
        { _T("Client IP:port"), 140 }, { _T("Dịch vụ"), 80 }, { _T("Idle (s)"), 65 },
    };
    for (int i = 0; i < _countof(scols); ++i)
        m_listSess.InsertColumn(i, scols[i].name, LVCFMT_LEFT, scols[i].w);

    m_listTrack.SetExtendedStyle(m_listTrack.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_listSess.SetExtendedStyle(m_listSess.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
}

static LPCTSTR TypeName(uint8_t t)
{
    switch (t) {
    case 1: return _T("1 - Fixed-wing");
    case 2: return _T("2 - Heli");
    case 3: return _T("3 - UAV");
    case 4: return _T("4 - Ship");
    case 5: return _T("5 - Other");
    default: return _T("0 - Unknown");
    }
}

// ------------------------------------------------------------------ track <-> store
uint32_t CMainDlg::NowTime128() const
{
    int64_t w = m_clock.Now().wallTicks;               // dong ho da cong ClockOffsetSec
    int64_t m = w % lnk::TICKS_PER_DAY;
    if (m < 0) m += lnk::TICKS_PER_DAY;
    return (uint32_t)m;
}

void CMainDlg::SyncStore()
{
    std::vector<C2_Track> snap = m_tracks.Snapshot(false);
    for (size_t i = 0; i < snap.size(); ++i) {
        const C2_Track& t = snap[i];
        lnk::LinkTrack lt;
        lt.tn = t.d.tn;
        lt.latDeg = t.d.lat; lt.lonDeg = t.d.lon;
        lt.hasAlt = true; lt.altM = t.d.altM;
        lt.hasVel = true; lt.speedMs = t.d.spd; lt.headingDeg = t.d.hdg;
        lt.hasTime = true; lt.time128 = t.time128;     // gio LUC TINH VI TRI, khong phai luc gui
        lt.type = t.d.type;
        lt.hasTq = true; lt.tq = t.d.tq;
        m_store.Upsert(lt);
    }
}

void CMainDlg::SeedTracks(int n)
{
    if (n < 1) return;
    if (n > C2_MAX_TRACK) n = C2_MAX_TRACK;

    double cLat = m_local.centerLat, cLon = m_local.centerLon;
    if (cLat == 0.0) cLat = 21.0285;
    if (cLon == 0.0) cLon = 105.8542;
    double la0, la1, lo0, lo1;
    m_local.GetBounds(la0, la1, lo0, lo1);

    for (int i = 0; i < n; ++i) {
        double lat = cLat + 0.0001 * (i + 1);          // lech nhe de nhieu track khong trung nhau
        double lon = cLon;
        if (!m_local.InBounds(lat, lon)) {              // ngoai vung -> kep ve giua vung
            lat = (la0 + la1) / 2.0;
            lon = (lo0 + lo1) / 2.0;
        }
        C2_Track t;
        t.d.tn  = (uint16_t)(i + 1);
        t.d.lat = lat; t.d.lon = lon;
        t.d.hdg = 0; t.d.spd = 250; t.d.altM = 3000;
        t.d.type = 1; t.d.tq = 10;
        t.d.iden = "SEED" + std::to_string(i + 1);
        t.time128 = NowTime128();
        m_tracks.Add(t);
    }
}

void CMainDlg::RemoveTrack(uint16_t tn)
{
    m_tracks.Remove(tn);        // danh dau "bia mo" (GC sau 40 s)
    m_store.Remove(tn);         // PurServer thay quy dao bien mat -> tu gui TSE 2 lan
}

// ------------------------------------------------------------------ refresh
void CMainDlg::RefreshTracks()
{
    std::vector<C2_Track> snap = m_tracks.Snapshot(false);   // khong hien "bia mo"
    std::sort(snap.begin(), snap.end(), [](const C2_Track& a, const C2_Track& b) { return a.d.tn < b.d.tn; });

    uint16_t selTn = 0;
    int sel = m_listTrack.GetNextItem(-1, LVNI_SELECTED);
    if (sel >= 0) selTn = (uint16_t)m_listTrack.GetItemData(sel);

    bool needRebuild = ((int)snap.size() != m_listTrack.GetItemCount());
    if (!needRebuild)
        for (int i = 0; i < (int)snap.size(); ++i)
            if ((uint16_t)m_listTrack.GetItemData(i) != snap[i].d.tn) { needRebuild = true; break; }

    if (needRebuild) {
        m_listTrack.SetRedraw(FALSE);
        m_listTrack.DeleteAllItems();
        for (int i = 0; i < (int)snap.size(); ++i) {
            m_listTrack.InsertItem(i, _T(""));
            m_listTrack.SetItemData(i, (DWORD_PTR)snap[i].d.tn);
        }
        m_listTrack.SetRedraw(TRUE);
        m_listTrack.Invalidate();
    }

    for (int i = 0; i < (int)snap.size(); ++i) {
        const RadarTrack& d = snap[i].d;
        CString s;
        s.Format(_T("%u"), (unsigned)d.tn);                     m_listTrack.SetItemText(i, 0, s);
        s.Format(_T("%.6f, %.6f"), d.lat, d.lon);               m_listTrack.SetItemText(i, 1, s);
        s.Format(_T("%.1f° / %.1f m/s"), d.hdg, d.spd);         m_listTrack.SetItemText(i, 2, s);
        s.Format(_T("%.0f"), d.altM);                           m_listTrack.SetItemText(i, 3, s);
        m_listTrack.SetItemText(i, 4, TypeName(d.type));
        m_listTrack.SetItemText(i, 5, CString(d.iden.c_str()));
        s.Format(_T("%u"), (unsigned)d.tq);                     m_listTrack.SetItemText(i, 6, s);
    }

    if (selTn) {
        for (int i = 0; i < m_listTrack.GetItemCount(); ++i)
            if ((uint16_t)m_listTrack.GetItemData(i) == selTn) {
                m_listTrack.SetItemState(i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                m_listTrack.EnsureVisible(i, FALSE);
                break;
            }
    }

    CString c;
    c.Format(_T("Số lượng: %d/%d"), (int)snap.size(), C2_MAX_TRACK);
    SetDlgItemText(IDC_ST_COUNT, c);
}

void CMainDlg::RefreshSessions()
{
    std::vector<lnk::PurSessionInfo> snap = m_server.Sessions();
    std::sort(snap.begin(), snap.end(),
              [](const lnk::PurSessionInfo& a, const lnk::PurSessionInfo& b) { return a.id < b.id; });

    if ((int)snap.size() != m_listSess.GetItemCount()) {
        m_listSess.SetRedraw(FALSE);
        m_listSess.DeleteAllItems();
        for (int i = 0; i < (int)snap.size(); ++i) m_listSess.InsertItem(i, _T(""));
        m_listSess.SetRedraw(TRUE);
        m_listSess.Invalidate();
    }
    for (int i = 0; i < (int)snap.size(); ++i) {
        const lnk::PurSessionInfo& s = snap[i];
        CString v;
        v.Format(_T("%d"), s.id);                                m_listSess.SetItemText(i, 0, v);
        v.Format(_T("%u"), (unsigned)s.sessionPort);             m_listSess.SetItemText(i, 1, v);
        v.Format(_T("%u"), (unsigned)s.uid);                     m_listSess.SetItemText(i, 2, v);
        v.Format(_T("%s:%u"), CString(s.clientIp.c_str()).GetString(), (unsigned)s.clientPort);
        m_listSess.SetItemText(i, 3, v);
        m_listSess.SetItemText(i, 4, s.serviceOpen ? _T("Quỹ đạo") : _T("—"));
        v.Format(_T("%.0f"), s.idleSec);                         m_listSess.SetItemText(i, 5, v);
    }
}

void CMainDlg::RefreshIPInfo()
{
    double la0, la1, lo0, lo1;
    m_local.GetBounds(la0, la1, lo0, lo1);
    std::string uids = m_local.AllowedUidsCsv();
    CString s;
    s.Format(
        _T("Bind UDP: %s:%u\r\n")
        _T("Cổng phiên: %u..%u\r\n")
        _T("SAC/SIC: %u/%u  (%s)\r\n")
        _T("AllowedUids: %s\r\n")
        _T("Vùng giới hạn: %.4f..%.4f / %.4f..%.4f"),
        m_local.bindIp.empty() ? _T("0.0.0.0") : CString(m_local.bindIp.c_str()).GetString(),
        (unsigned)m_local.requestPort,
        (unsigned)m_local.requestPort + 1, (unsigned)m_local.requestPort + lnk::MAX_PUR_SESSIONS,
        (unsigned)m_local.sac, (unsigned)m_local.sic, CString(m_local.name.c_str()).GetString(),
        uids.empty() ? _T("(mặc định 1,2,3,4)") : CString(uids.c_str()).GetString(),
        la0, la1, lo0, lo1);
    m_edIPInfo.SetWindowText(s);
}

void CMainDlg::RefreshInfo()
{
    lnk::PurStats st = m_server.Stats();
    CString s;
    s.Format(
        _T("SAC/SIC: %u/%u · %s\r\n")
        _T("Server: %s · phiên: %d\r\n")
        _T("Quỹ đạo: %d / %d · TimeScale: %g\r\n")
        _T("062: %llu block, %llu rec, %llu TSE · 063: %llu\r\n")
        _T("Rx: %llu gói (%llu lỗi) · Tx: %llu gói, %llu từ chối"),
        (unsigned)m_local.sac, (unsigned)m_local.sic, CString(m_local.name.c_str()).GetString(),
        m_server.IsRunning() ? _T("RUN") : _T("STOP"), (int)m_server.SessionCount(),
        (int)m_tracks.Size(), C2_MAX_TRACK, m_local.timeScale,
        (unsigned long long)st.tx062Blocks, (unsigned long long)st.tx062Records,
        (unsigned long long)st.tx062Terminations, (unsigned long long)st.tx063,
        (unsigned long long)st.rxPackets, (unsigned long long)st.rxBad,
        (unsigned long long)st.txPackets, (unsigned long long)st.txRej);
    if (!m_startError.IsEmpty()) s += _T("\r\nLỖI KHỞI ĐỘNG: ") + m_startError;
    m_edInfo.SetWindowText(s);
}

// ------------------------------------------------------------------ timer + logic
void CMainDlg::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == 1) {
        ++m_tick500;
        if (m_tick500 % 2 == 0) LogicTick();          // 1 s
        RefreshTracks();
        RefreshSessions();
        RefreshIPInfo();
        RefreshInfo();
    }
    CDialogEx::OnTimer(nIDEvent);
}

void CMainDlg::LogicTick()
{
    if (++m_motionSec >= C2_MOTION_SEC) {             // motion 5 s: tinh vi tri + dat time128
        m_motionSec = 0;
        uint32_t t128 = NowTime128();
        m_tracks.Advance((double)C2_MOTION_SEC, t128);
    }

    // Ra ngoai vung -> xoa TRUOC khi day vao store (PurServer tu gui TSE); 40 s sau GC khoi CC_Track.
    std::vector<C2_Track> snap = m_tracks.Snapshot(true);
    for (size_t i = 0; i < snap.size(); ++i)
        if (!snap[i].deleted && !m_local.InBounds(snap[i].d.lat, snap[i].d.lon))
            RemoveTrack(snap[i].d.tn);

    SyncStore();
    m_tracks.GcDeleted(C2_Clock::now());
}

// ------------------------------------------------------------------ Them / Sua / Xoa
void CMainDlg::OnAdd()
{
    uint16_t tn = m_tracks.NextTn();
    if (tn == 0) {
        AfxMessageBox(_T("Danh sách đã đầy (300 quỹ đạo)."), MB_ICONWARNING);
        return;
    }
    CDlgTrack dlg(this);
    dlg.m_sTn.Format(_T("%u"), (unsigned)tn);
    dlg.m_sLat = _T("21.0285"); dlg.m_sLon = _T("105.8542");
    dlg.m_sHdg = _T("0");       dlg.m_sSpd = _T("200");
    dlg.m_sAlt = _T("9000");    dlg.m_sTq  = _T("10");
    dlg.m_type = 1;
    if (dlg.DoModal() != IDOK) return;

    C2_Track t;
    t.d.tn = (uint16_t)_ttoi(dlg.m_sTn);
    dlg.ToTrack(t.d);
    t.time128 = NowTime128();                      // gio local LUC TINH vi tri
    if (!m_tracks.Add(t)) {
        AfxMessageBox(_T("Không thêm được: danh sách đã đủ 300 quỹ đạo\nhoặc TN đã tồn tại."),
                      MB_ICONWARNING);
        return;
    }
    SyncStore();
    RefreshTracks(); RefreshInfo();
}

void CMainDlg::OnEdit()
{
    int sel = m_listTrack.GetNextItem(-1, LVNI_SELECTED);
    if (sel < 0) { AfxMessageBox(_T("Hãy chọn một quỹ đạo trong bảng."), MB_ICONINFORMATION); return; }
    uint16_t tn = (uint16_t)m_listTrack.GetItemData(sel);

    C2_Track cur;
    bool found = false;
    m_tracks.Edit(tn, [&](C2_Track& x) { cur = x; found = true; });   // chi doc
    if (!found) return;

    CDlgTrack dlg(this);
    dlg.m_sTn.Format(_T("%u"), (unsigned)cur.d.tn);
    dlg.m_sLat.Format(_T("%.6f"), cur.d.lat);
    dlg.m_sLon.Format(_T("%.6f"), cur.d.lon);
    dlg.m_sHdg.Format(_T("%.1f"), cur.d.hdg);
    dlg.m_sSpd.Format(_T("%.1f"), cur.d.spd);
    dlg.m_sAlt.Format(_T("%.0f"), cur.d.altM);
    dlg.m_sTq.Format(_T("%u"), (unsigned)cur.d.tq);
    dlg.m_sIden = CString(cur.d.iden.c_str());
    dlg.m_type = cur.d.type <= 5 ? cur.d.type : 0;
    if (dlg.DoModal() != IDOK) return;

    uint32_t t128 = NowTime128();
    m_tracks.Edit(tn, [&](C2_Track& x) { dlg.ToTrack(x.d); x.time128 = t128; });
    SyncStore();
    RefreshTracks();
}

void CMainDlg::OnDel()
{
    int sel = m_listTrack.GetNextItem(-1, LVNI_SELECTED);
    if (sel < 0) { AfxMessageBox(_T("Hãy chọn một quỹ đạo trong bảng."), MB_ICONINFORMATION); return; }
    uint16_t tn = (uint16_t)m_listTrack.GetItemData(sel);

    if (AfxMessageBox(_T("Xóa quỹ đạo này?\nTrung tâm sẽ nhận thông báo TSE."),
                      MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    RemoveTrack(tn);               // Remove khoi store ngay -> PurServer tu gui TSE
    RefreshTracks(); RefreshInfo();
}

// ------------------------------------------------------------------ dialog mo rong
void CMainDlg::OnLinks()
{
    CDlgLinks dlg(&m_local, m_iniPath, this);
    if (dlg.DoModal() == IDOK) RefreshIPInfo();
}

void CMainDlg::OnSessToggle()
{
    if (!m_pSess) return;
    if (!::IsWindow(m_pSess->GetSafeHwnd())) { m_pSess = nullptr; return; }
    if (m_pSess->IsWindowVisible()) m_pSess->ShowWindow(SW_HIDE);
    else { m_pSess->ShowWindow(SW_SHOW); m_pSess->SetForegroundWindow(); m_pSess->Refresh(); }
}

void CMainDlg::OnBlockToggle()
{
    if (!m_pBlock) return;
    if (!::IsWindow(m_pBlock->GetSafeHwnd())) { m_pBlock = nullptr; return; }
    if (m_pBlock->IsWindowVisible()) m_pBlock->ShowWindow(SW_HIDE);
    else { m_pBlock->ShowWindow(SW_SHOW); m_pBlock->SetForegroundWindow(); m_pBlock->Refresh(); }
}

// ------------------------------------------------------------------ dong cua so
void CMainDlg::OnDestroy()
{
    KillTimer(1);
    m_server.Stop();               // dung thread mang TRUOC khi huy dialog con (khong post nua)
    if (m_pSess && ::IsWindow(m_pSess->GetSafeHwnd())) m_pSess->DestroyWindow();
    if (m_pBlock && ::IsWindow(m_pBlock->GetSafeHwnd())) m_pBlock->DestroyWindow();
    delete m_pSess;  m_pSess = nullptr;
    delete m_pBlock; m_pBlock = nullptr;
    CDialogEx::OnDestroy();
}
