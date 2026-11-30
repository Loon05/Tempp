// DlgSess.cpp - bang thong bao (Thoi gian | Link | Thong bao), doc lnk::EventLog thread-safe.
#include "pch.h"
#include "DlgSess.h"
#include <ctime>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

CDlgSess::CDlgSess(lnk::EventLog* events, CWnd* pParent)
    : CDialogEx(IDD_SESS_DIALOG, pParent), m_events(events) {}

BEGIN_MESSAGE_MAP(CDlgSess, CDialogEx)
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_BN_CLICKED(IDC_BTN_CLREVT, &CDlgSess::OnClearLog)
END_MESSAGE_MAP()

void CDlgSess::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST_EVENT, m_list);
}

BOOL CDlgSess::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    m_list.InsertColumn(0, _T("Thời gian"), LVCFMT_LEFT, 100);
    m_list.InsertColumn(1, _T("Link"), LVCFMT_LEFT, 45);
    m_list.InsertColumn(2, _T("Thông báo"), LVCFMT_LEFT, 290);
    m_list.SetExtendedStyle(m_list.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    SetTimer(1, 500, nullptr);
    Refresh();
    return TRUE;
}

// tMs cua LinkLib la dong ho don dieu (NowMs) -> doi ve gio tuong cua may luc xay ra su kien.
static CString WallTimeOf(int64_t tMs)
{
    int64_t ageMs = lnk::NowMs() - tMs;
    if (ageMs < 0) ageMs = 0;
    std::time_t tt = std::time(nullptr) - (std::time_t)(ageMs / 1000);
    struct tm tmv; localtime_s(&tmv, &tt);
    wchar_t buf[32] = {};
    wcsftime(buf, 32, L"%H:%M:%S", &tmv);
    return CString(buf);
}

void CDlgSess::Refresh()
{
    if (!m_events) return;
    std::vector<lnk::LinkEvent> snap = m_events->Snapshot();
    uint64_t total = m_events->TotalAdded();
    if (total == m_lastTotal && !m_rebuild) return;

    if (m_rebuild) {                                   // sau "Xoa log"
        m_list.DeleteAllItems();
        m_rebuild = false;
    }
    uint64_t first = total - (uint64_t)snap.size();
    if (m_shown < first || m_shown > total) {          // ring da day ban cu / log bi xoa
        m_list.DeleteAllItems();
        m_shown = first;
    }
    for (uint64_t i = m_shown - first; i < (uint64_t)snap.size(); ++i) {
        const lnk::LinkEvent& e = snap[(size_t)i];
        int row = m_list.GetItemCount();
        m_list.InsertItem(row, WallTimeOf(e.tMs));
        CString lk; lk.Format(_T("%d"), e.linkId);
        m_list.SetItemText(row, 1, lk);
        m_list.SetItemText(row, 2, CString(e.text.c_str()));
    }
    m_shown = total;
    m_lastTotal = total;
    if (m_list.GetItemCount() > 0) m_list.EnsureVisible(m_list.GetItemCount() - 1, FALSE);
}

void CDlgSess::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == 1) Refresh();
    CDialogEx::OnTimer(nIDEvent);
}

void CDlgSess::OnClearLog()
{
    if (m_events) m_events->Clear();
    m_rebuild = true;
    Refresh();
}

void CDlgSess::OnDestroy() { KillTimer(1); CDialogEx::OnDestroy(); }

void CDlgSess::OnCancel()                              // dong modeless (khong delete o day)
{
    if (GetSafeHwnd()) ShowWindow(SW_HIDE);
}
