// MainDlg.h - cua so chinh C2Center (danh sach radar, bang track hop nhat, ban do, log).
#pragma once
#include "Resource.h"
#include "link/C2Hub.h"
#include "CCenterView.h"
#include "DlgLog.h"

class CMainDlg : public CDialogEx
{
public:
    explicit CMainDlg(CWnd* pParent = nullptr);
    enum { IDD = IDD_C2CENTER_DIALOG };

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnDestroy();
    afx_msg void OnAdd();
    afx_msg void OnEdit();
    afx_msg void OnDel();
    afx_msg void OnToggle();
    afx_msg void OnStartStop();
    afx_msg void OnCfg();
    afx_msg void OnPkts();
    afx_msg void OnEvents();
    DECLARE_MESSAGE_MAP()

private:
    void SetupColumns();
    void RefreshRadars(const std::vector<lnk::LinkInfo>& links);
    void RefreshTracks(const std::vector<lnk::MergedTrack>& merged,
                       const std::map<int, std::string>& names);
    void RefreshInfo(const std::vector<lnk::LinkInfo>& links);
    void WriteStatus(const std::vector<lnk::LinkInfo>& links);
    void SaveConfig();
    void ToggleLog(int mode);
    int  SelectedLink() const;
    static CString FormatClock(double msOfDay);

    lnk::C2Hub  m_hub;
    CListCtrl   m_listRadar, m_listTrack;
    CEdit       m_edInfo;
    CCenterView m_view;
    CDlgLog*    m_pEvents = nullptr;
    CDlgLog*    m_pPkts   = nullptr;
    CString     m_iniPath, m_statusPath;
    double      m_viewLat = 21.0285, m_viewLon = 105.8542, m_viewRangeKm = 0.0;
};
