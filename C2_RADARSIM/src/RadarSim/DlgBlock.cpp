// DlgBlock.cpp - cua so Hex: doc lnk::PacketLog theo TotalAdded, chi chen ban ghi moi.
#include "pch.h"
#include "DlgBlock.h"
#include <ctime>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

CDlgBlock::CDlgBlock(lnk::PacketLog* packets, CWnd* pParent)
    : CDialogEx(IDD_BLOCK_DIALOG, pParent), m_packets(packets) {}

BEGIN_MESSAGE_MAP(CDlgBlock, CDialogEx)
    ON_WM_TIMER()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

void CDlgBlock::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_HEX, m_list);
}

BOOL CDlgBlock::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    struct { LPCTSTR name; int w; } cols[] = {
        { _T("Thời gian"), 100 }, { _T("Dir"), 45 }, { _T("IP:Port"), 130 },
        { _T("Cat"), 45 }, { _T("Hex"), 400 },
    };
    for (int i = 0; i < _countof(cols); ++i) m_list.InsertColumn(i, cols[i].name, LVCFMT_LEFT, cols[i].w);
    m_list.SetExtendedStyle(m_list.GetExtendedStyle() | LVS_EX_FULLROWSELECT);
    SetTimer(1, 500, nullptr);
    Refresh();
    return TRUE;
}

// tMs la dong ho don dieu (NowMs) -> doi ve gio tuong luc xay ra.
static CString BlockTimeOf(int64_t tMs)
{
    int64_t ageMs = lnk::NowMs() - tMs;
    if (ageMs < 0) ageMs = 0;
    std::time_t tt = std::time(nullptr) - (std::time_t)(ageMs / 1000);
    struct tm tmv; localtime_s(&tmv, &tt);
    wchar_t buf[32] = {};
    wcsftime(buf, 32, L"%H:%M:%S", &tmv);
    return CString(buf);
}

// CAT cua goi = byte dau (61/62/63 la CAT-061/062/063).
static unsigned CatOf(const std::vector<uint8_t>& d)
{
    if (d.empty()) return 0;
    unsigned b = d[0];
    switch (b) {
    case 61: case 62: case 63: return b;
    default: return b;
    }
}

static CString HexOf(const std::vector<uint8_t>& d, size_t maxBytes = 64)
{
    static const char* h = "0123456789ABCDEF";
    std::string s;
    for (size_t i = 0; i < d.size() && i < maxBytes; ++i) { s += h[d[i] >> 4]; s += h[d[i] & 15]; s += ' '; }
    if (d.size() > maxBytes) s += "...";
    return CString(s.c_str());
}

void CDlgBlock::Refresh()
{
    if (!m_packets) return;
    std::vector<lnk::PacketRec> snap = m_packets->Snapshot();
    uint64_t total = m_packets->TotalAdded();
    uint64_t first = total - (uint64_t)snap.size();
    if (m_shown < first || m_shown > total) {          // ring day ban cu
        m_list.DeleteAllItems();
        m_shown = first;
    }
    if (m_shown == total) return;

    m_list.SetRedraw(FALSE);
    for (uint64_t i = m_shown - first; i < (uint64_t)snap.size(); ++i) {
        const lnk::PacketRec& r = snap[(size_t)i];
        int row = m_list.GetItemCount();
        m_list.InsertItem(row, BlockTimeOf(r.tMs));
        m_list.SetItemText(row, 1, r.tx ? _T("Tx") : _T("Rx"));
        CString s;
        s.Format(_T("%s:%u"), CString(r.ip.c_str()).GetString(), (unsigned)r.port);
        m_list.SetItemText(row, 2, s);
        s.Format(_T("%u"), CatOf(r.data));
        m_list.SetItemText(row, 3, s);
        m_list.SetItemText(row, 4, HexOf(r.data));
    }
    m_shown = total;
    while (m_list.GetItemCount() > 5000) m_list.DeleteItem(0);
    m_list.SetRedraw(TRUE);
    m_list.Invalidate();
    if (m_list.GetItemCount() > 0) m_list.EnsureVisible(m_list.GetItemCount() - 1, FALSE);
}

void CDlgBlock::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == 1) Refresh();
    CDialogEx::OnTimer(nIDEvent);
}

void CDlgBlock::OnDestroy() { KillTimer(1); CDialogEx::OnDestroy(); }

void CDlgBlock::OnCancel()                              // dong modeless = an di
{
    if (GetSafeHwnd()) ShowWindow(SW_HIDE);
}
