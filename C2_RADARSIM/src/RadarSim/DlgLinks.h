#pragma once
// DlgLinks.h - CDlgLinks: cau hinh ket noi (BindIp, RequestPort, AllowedUids, TimeScale).
// Ghi radar.ini; ap dung sau khi khoi dong lai. SAC/SIC chi doc.
#include "Resource.h"
#include "CLocal.h"

class CDlgLinks : public CDialogEx
{
public:
    CDlgLinks(C2_Local* local, const CString& iniPath, CWnd* pParent = nullptr);
    enum { IDD = IDD_LINKS_DIALOG };

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override;
    DECLARE_MESSAGE_MAP()

private:
    C2_Local* m_local;
    CString   m_iniPath;
    CString   m_sBindIp, m_sPort, m_sUids, m_sScale, m_sSacSic;
};
