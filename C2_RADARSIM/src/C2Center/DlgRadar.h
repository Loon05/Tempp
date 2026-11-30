// DlgRadar.h - them/sua 1 radar (modal).
#pragma once
#include "Resource.h"
#include "link/C2Hub.h"

class CDlgRadar : public CDialogEx
{
public:
    explicit CDlgRadar(const lnk::RadarConfig* init, CWnd* pParent = nullptr);
    enum { IDD = IDD_RADAR_DIALOG };

    // ket qua sau DoModal() == IDOK
    std::string name;
    std::string ip;
    uint16_t    port = 8000;
    uint16_t    localPort = 0;
    bool        enabled = true;

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override;
    DECLARE_MESSAGE_MAP()

private:
    const lnk::RadarConfig* init_;
    CString m_name, m_ip;
    CString m_port, m_localPort;
    BOOL    m_enabled = TRUE;
};
