#pragma once
#include "stdafx.h"
#include "resource.h"
#include "CCSenso.h"

class TestScrDlg;

class CDlgSenso : public CDialogEx {
public:
    CDlgSenso(TestScrDlg* pParent = nullptr);

    enum { IDD = IDD_DLG_SENSO };

    void SetSensorManager(CC_Senso* pSensoMgr) { m_pSensoMgr = pSensoMgr; }
    void RefreshSensorList();

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override {}
    virtual void OnCancel() override {}

    afx_msg void OnBnClickedAdd();
    afx_msg void OnBnClickedDel();
    afx_msg void OnBnClickedSave();
    afx_msg void OnItemChangedList(NMHDR* pNMHDR, LRESULT* pResult);

    DECLARE_MESSAGE_MAP()

private:
    TestScrDlg*    m_pParentDlg;
    CC_Senso*      m_pSensoMgr;

    CListCtrl      m_listRadar;
    CComboBox      m_comboType;
    CIPAddressCtrl m_ipAddr;
};
