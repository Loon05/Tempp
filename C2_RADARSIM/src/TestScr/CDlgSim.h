#pragma once
#include "stdafx.h"
#include "resource.h"
#include "ast/TrackSim.h"

class TestScrDlg;

class CDlgSim : public CDialogEx {
public:
    CDlgSim(TestScrDlg* pParent = nullptr);

    enum { IDD = IDD_DLG_SIM };

    void SetSimulator(ast::TrackSim* pSim) { m_pSim = pSim; }
    void RefreshTrackList();
    bool IsSimRunning() const { return m_bRunning; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override {}
    virtual void OnCancel() override {}

    afx_msg void OnBnClickedStart();
    afx_msg void OnBnClickedStop();
    afx_msg void OnBnClickedAddTrk();
    afx_msg void OnBnClickedDelTrk();
    afx_msg void OnCbnSelchangeScenario();

    DECLARE_MESSAGE_MAP()

private:
    TestScrDlg*    m_pParentDlg;
    ast::TrackSim* m_pSim;
    bool           m_bRunning;

    CComboBox      m_comboScenario;
    CListCtrl      m_listTracks;
};
