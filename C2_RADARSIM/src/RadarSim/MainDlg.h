// MainDlg.h - cua so chinh RadarSim: 1 cua so lon 4 vung
//   [Khai bao IP] [Thong tin he thong + nut + RADAR PPI]
//   [Bang phien]  [Bang du lieu muc tieu]
// Mang do lnk::PurServer + lnk::TrackStore (LinkLib) lo; UI chi dong bo 1 chieu.
#pragma once
#include <cmath>
#include "Resource.h"
#include "CTrack.h"
#include "CBlock.h"          // C2_Dir (khong con dung mang, giu de tuong thich include)
#include "CDefine.h"
#include "CLocal.h"
#include "RadarView.h"
#include "DlgSess.h"
#include "DlgBlock.h"
#include "link/TrackStore.h"
#include "link/PurServer.h"
#include "link/LinkLog.h"
#include "link/ClockSync.h"

class CDlgTrack;

// Dong ho boc SystemClock + ClockOffsetSec (chi de mo phong lech gio).
// NGUOI SO HUU: MainDlg; phai song lau hon m_server (ke ca sau Stop()).
class CClockOffset : public lnk::IClock
{
public:
    explicit CClockOffset(double offSec = 0.0) : offSec_(offSec) {}
    void SetOffset(double s) { offSec_ = s; }
    lnk::Stamp Now() const override {
        lnk::Stamp s = lnk::SystemClock().Now();
        s.wallTicks += (int64_t)std::llround(offSec_ * 128.0);
        return s;
    }
private:
    double offSec_;
};

class CMainDlg : public CDialogEx
{
public:
    explicit CMainDlg(CWnd* pParent = nullptr);
    enum { IDD = IDD_RADARSIM_DIALOG };

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;

    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnDestroy();
    afx_msg void OnAdd();
    afx_msg void OnEdit();
    afx_msg void OnDel();
    afx_msg void OnLinks();            // mo CDlgLinks - cau hinh ket noi
    afx_msg void OnSessToggle();       // mo/an CDlgSess - thong bao
    afx_msg void OnBlockToggle();      // mo/an CDlgBlock - goi tin hex
    DECLARE_MESSAGE_MAP()

private:
    void SetupColumns();
    void RefreshTracks();
    void RefreshSessions();
    void RefreshIPInfo();
    void RefreshInfo();
    void SeedTracks(int n);            // SeedTracks=N: tao N track demo quanh CenterLat/CenterLon
    void SyncStore();                  // day toan bo track chua xoa vao TrackStore (1 chieu)
    void LogicTick();                  // 1 s: motion 10 s, bounds, GC deleted
    void RemoveTrack(uint16_t tn);     // danh dau xoa + Remove khoi store ngay (PurServer gui TSE)
    uint32_t NowTime128() const;       // gio local luc tinh vi tri (offset + mod ngay)

    // ---- Controls ----
    CListCtrl  m_listTrack;
    CListCtrl  m_listSess;
    CEdit      m_edIPInfo;
    CEdit      m_edInfo;
    CRadarView m_radar;

    // ---- Dialog mo rong (modeless, tao 1 lan) ----
    CDlgSess*  m_pSess  = nullptr;
    CDlgBlock* m_pBlock = nullptr;

    // ---- Du lieu + mang (thu tu QUAN TRONG: m_clock phai huy SAU m_server) ----
    C2_Local          m_local;
    CC_Track          m_tracks;
    CClockOffset      m_clock;
    lnk::TrackStore   m_store;
    lnk::EventLog     m_events{ 500 };
    lnk::PacketLog    m_packets{ 5000 };
    lnk::PurServer    m_server;

    CString   m_iniPath;
    CString   m_startError;            // LastError() neu Start that bai
    int       m_tick500  = 0;          // dem nhip 500 ms -> 1 s
    int       m_motionSec = 0;         // dem giay -> C2_MOTION_SEC
};
