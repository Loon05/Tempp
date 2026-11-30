#pragma once
// DlgSess.h - CDlgSess: hien thi thong bao (lnk::EventLog) - modeless.
// Cot: Thoi gian | Link | Thong bao. Doc theo TotalAdded de chi chen ban ghi moi.
#include "Resource.h"
#include "CDefine.h"
#include "link/LinkLog.h"

class CDlgSess : public CDialogEx
{
public:
    CDlgSess(lnk::EventLog* events, CWnd* pParent = nullptr);
    enum { IDD = IDD_SESS_DIALOG };

    void Refresh();                       // goi khi mo dialog + timer noi bo

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnCancel() override;     // modeless: dong = DestroyWindow
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnClearLog();
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    CListCtrl        m_list;
    lnk::EventLog*   m_events;
    uint64_t         m_shown = 0;         // so ban ghi da hien (theo TotalAdded)
    uint64_t         m_lastTotal = 0;
    bool             m_rebuild = false;
};
