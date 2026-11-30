#pragma once
#include "stdafx.h"
#include "resource.h"
#include "CLocal.h"
#include "CCSenso.h"
#include "CCSession.h"
#include "ast/TrackSim.h"
#include "CDlgLinks.h"
#include "CDlgSenso.h"
#include "CDlgSsion.h"
#include "CDlgSim.h"

class TestScrDlg : public CDialogEx {
public:
    TestScrDlg(CWnd* pParent = nullptr);
    virtual ~TestScrDlg();

    enum { IDD = IDD_TESTSCR_DIALOG };

    void ApplyNetworkSettings();
    void OnSessionsChanged(bool trackServiceJustOpened = false);
    void BroadcastImmediateTracks();

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override {}
    virtual void OnCancel() override;

    afx_msg void OnBnClickedBtnLinks();
    afx_msg void OnBnClickedBtnSenso();
    afx_msg void OnBnClickedBtnSsion();
    afx_msg void OnBnClickedBtnSim();
    afx_msg void OnTimer(UINT_PTR nIDEvent);

    DECLARE_MESSAGE_MAP()

private:
    void ShowSubDialog(int tabIndex);
    void UpdateMainStatusText();

    C2_Local       m_local;
    CC_Senso       m_sensoMgr;
    CC_Session     m_sessMgr;
    ast::TrackSim  m_trackSim;

    CDlgLinks      m_dlgLinks;
    CDlgSenso      m_dlgSenso;
    CDlgSsion      m_dlgSsion;
    CDlgSim        m_dlgSim;

    UINT_PTR       m_timerTrack;  // 1000ms
    UINT_PTR       m_timerLink;   // 5000ms
    UINT_PTR       m_timerStatus; // 60000ms
    double         m_simTimeS;
    bool           m_isListening;
};
