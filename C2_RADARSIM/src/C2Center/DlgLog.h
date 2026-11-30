// DlgLog.h - CDlgLog: 2 list (su kien + goi hex) + nut Xoa log; modeless.
// mode 0 = mo theo su kien, 1 = mo theo goi tin (chi doi tieu de/focus).
#pragma once
#include "Resource.h"
#include "link/C2Hub.h"

class CDlgLog : public CDialogEx
{
public:
    CDlgLog(lnk::C2Hub* hub, int mode, CWnd* pParent = nullptr);
    enum { IDD = IDD_LOG_DIALOG };

    void Refresh();

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnCancel() override;
    afx_msg void OnClearLog();
    DECLARE_MESSAGE_MAP()

private:
    lnk::C2Hub* m_hub = nullptr;
    int         m_mode = 0;
    CListCtrl   m_events, m_packets;
};
