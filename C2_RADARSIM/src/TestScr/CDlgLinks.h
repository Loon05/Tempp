#pragma once
#include "stdafx.h"
#include "resource.h"
#include "CLocal.h"

class TestScrDlg;

class CDlgLinks : public CDialogEx {
public:
    CDlgLinks(TestScrDlg* pParent = nullptr);

    enum { IDD = IDD_DLG_LINKS };

    void SetLocalConfig(C2_Local* pLocal) { m_pLocal = pLocal; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override {}
    virtual void OnCancel() override {}

    afx_msg void OnBnClickedApply();

    DECLARE_MESSAGE_MAP()

private:
    TestScrDlg* m_pParentDlg;
    C2_Local*   m_pLocal;

    CComboBox   m_comboHead;
    CComboBox   m_comboTimeBase;
};
