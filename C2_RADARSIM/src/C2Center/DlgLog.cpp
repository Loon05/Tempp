// DlgLog.cpp - doc snapshot tu C2Hub (thread-safe) tren UI thread; khong goi network thread.
#include "pch.h"
#include "DlgLog.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace {
constexpr int kMaxEvents  = 300;
constexpr int kMaxPackets = 500;

CString HexOf(const std::vector<uint8_t>& d)
{
    CString s;
    const size_t n = (std::min)(d.size(), (size_t)64);
    for (size_t i = 0; i < n; ++i) {
        CString b;
        b.Format(_T("%02X "), (unsigned)d[i]);
        s += b;
    }
    if (d.size() > n) s += _T("...");
    return s;
}
} // namespace

CDlgLog::CDlgLog(lnk::C2Hub* hub, int mode, CWnd* pParent)
    : CDialogEx(IDD_LOG_DIALOG, pParent), m_hub(hub), m_mode(mode) {}

BEGIN_MESSAGE_MAP(CDlgLog, CDialogEx)
    ON_BN_CLICKED(IDC_BTN_CLEARLOG, &CDlgLog::OnClearLog)
END_MESSAGE_MAP()

void CDlgLog::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_EVENTS, m_events);
    DDX_Control(pDX, IDC_LIST_PACKETS, m_packets);
}

BOOL CDlgLog::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    SetWindowText(m_mode == 0 ? _T("Nhat ky su kien") : _T("Nhat ky goi tin (Hex)"));

    struct { LPCTSTR name; int w; } ec[] = {
        { _T("Gior (s)"), 90 }, { _T("Link"), 55 }, { _T("Noi dung"), 330 },
    };
    for (int i = 0; i < _countof(ec); ++i) m_events.InsertColumn(i, ec[i].name, LVCFMT_LEFT, ec[i].w);
    struct { LPCTSTR name; int w; } pc[] = {
        { _T("Gior (s)"), 70 }, { _T("Dir"), 40 }, { _T("Link"), 45 },
        { _T("IP:Port"), 105 }, { _T("Hex"), 600 },
    };
    for (int i = 0; i < _countof(pc); ++i) m_packets.InsertColumn(i, pc[i].name, LVCFMT_LEFT, pc[i].w);
    m_events.SetExtendedStyle(m_events.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_packets.SetExtendedStyle(m_packets.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    Refresh();
    return TRUE;
}

void CDlgLog::Refresh()
{
    if (!m_hub || !m_events.GetSafeHwnd()) return;

    std::vector<lnk::LinkEvent> ev = m_hub->Events().Snapshot();
    m_events.DeleteAllItems();
    const size_t from = ev.size() > (size_t)kMaxEvents ? ev.size() - (size_t)kMaxEvents : 0;
    for (size_t i = from; i < ev.size(); ++i) {
        int r = m_events.InsertItem(0, _T(""));
        CString s;
        s.Format(_T("%.3f"), (double)ev[i].tMs / 1000.0);
        m_events.SetItemText(r, 0, s);
        s.Format(_T("%d"), ev[i].linkId);
        m_events.SetItemText(r, 1, s);
        m_events.SetItemText(r, 2, CString(CA2W(ev[i].text.c_str(), CP_UTF8)));
    }

    std::vector<lnk::PacketRec> pk = m_hub->Packets().Snapshot();
    m_packets.DeleteAllItems();
    const size_t pf = pk.size() > (size_t)kMaxPackets ? pk.size() - (size_t)kMaxPackets : 0;
    for (size_t i = pf; i < pk.size(); ++i) {
        int r = m_packets.InsertItem(0, _T(""));
        const lnk::PacketRec& p = pk[i];
        CString s;
        s.Format(_T("%.3f"), (double)p.tMs / 1000.0);
        m_packets.SetItemText(r, 0, s);
        m_packets.SetItemText(r, 1, p.tx ? _T("Tx") : _T("Rx"));
        s.Format(_T("%d"), p.linkId);
        m_packets.SetItemText(r, 2, s);
        s.Format(_T("%s:%u"), CString(CA2W(p.ip.c_str(), CP_UTF8)).GetString(), (unsigned)p.port);
        m_packets.SetItemText(r, 3, s);
        m_packets.SetItemText(r, 4, HexOf(p.data));
    }
}

void CDlgLog::OnClearLog()
{
    if (m_hub) {
        m_hub->Events().Clear();
        m_hub->Packets().Clear();
    }
    Refresh();
}

void CDlgLog::OnCancel()
{
    if (GetSafeHwnd()) ShowWindow(SW_HIDE);
}
