#pragma once
#include "stdafx.h"
#include <map>
#include "resource.h"
#include "CLocal.h"
#include "CSession.h"
#include "ast/Cat061.h"
#include "ast/Cat062.h"
#include "ast/Cat063.h"
#include "ast/SessionFsm.h"

class C2TestDlg : public CDialogEx {
public:
    C2TestDlg(CWnd* pParent = nullptr);

    enum { IDD = IDD_C2TEST_DIALOG };

    void ProcSessData(const CString& strFromAddr, UINT nFromPort, const uint8_t* pBuff, int nLen);

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override {}
    virtual void OnCancel() override;

    afx_msg void OnBnClickedStart();
    afx_msg void OnBnClickedSend();
    afx_msg void OnBnClickedClear();
    afx_msg void OnBnClickedPing();
    afx_msg void OnBnClickedCheckViewStr();
    afx_msg void OnBnClickedRadioMode();
    afx_msg void OnTimer(UINT_PTR nIDEvent);

    DECLARE_MESSAGE_MAP()

private:
    void UpdateUiState();
    void SaveUiToConfig();
    void LoadConfigToUi();
    void AppendSendLog(const CString& strText);
    void AppendRecvLog(const CString& strIp, UINT nPort, int nLen, const CString& strData);
    void UpdateTrackTable(const ast::TrackRec& rec);

    C2_Local       m_local;
    C2_Session     m_session;
    ast::SessionFsm m_fsm;

    CIPAddressCtrl m_ipLoc;
    CIPAddressCtrl m_ipRmt;
    CComboBox      m_comboMsg;
    CListBox       m_listSend;
    CListCtrl      m_listRecv;
    CListCtrl      m_listTracks;

    UINT_PTR       m_timerId;
    std::map<uint16_t, ast::TrackRec> m_activeTracks;
};
