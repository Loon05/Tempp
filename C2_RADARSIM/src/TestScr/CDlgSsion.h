#pragma once
#include "stdafx.h"
#include "resource.h"
#include "CCSession.h"

class TestScrDlg;

class CDlgSsion : public CDialogEx {
public:
    CDlgSsion(TestScrDlg* pParent = nullptr);

    enum { IDD = IDD_DLG_SSION };

    void SetSessionManager(CC_Session* pSessionMgr) { m_pSessionMgr = pSessionMgr; }
    void RefreshSessionList();

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override {}
    virtual void OnCancel() override {}

    afx_msg void OnBnClickedDisconn();

    DECLARE_MESSAGE_MAP()

private:
    TestScrDlg* m_pParentDlg;
    CC_Session* m_pSessionMgr;
    CListCtrl   m_listSessions;
};
