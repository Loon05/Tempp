// DlgRadar.cpp - form them/sua radar.
#include "pch.h"
#include "DlgRadar.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

CDlgRadar::CDlgRadar(const lnk::RadarConfig* init, CWnd* pParent)
    : CDialogEx(IDD_RADAR_DIALOG, pParent), init_(init) {}

BEGIN_MESSAGE_MAP(CDlgRadar, CDialogEx)
END_MESSAGE_MAP()

void CDlgRadar::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Text(pDX, IDC_ED_NAME, m_name);
    DDX_Text(pDX, IDC_ED_IP, m_ip);
    DDX_Text(pDX, IDC_ED_PORT, m_port);
    DDX_Text(pDX, IDC_ED_LOCALPORT, m_localPort);
    DDX_Check(pDX, IDC_CHK_ENABLED, m_enabled);
}

BOOL CDlgRadar::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    if (init_) {
        m_name = CA2W(init_->name.c_str(), CP_UTF8);
        m_ip = CA2W(init_->ip.c_str(), CP_UTF8);
        m_port.Format(_T("%u"), (unsigned)init_->port);
        m_localPort.Format(_T("%u"), (unsigned)init_->localPort);
        m_enabled = init_->enabled ? TRUE : FALSE;
    } else {
        m_name = _T("Radar-moi");
        m_ip = _T("127.0.0.1");
        m_port = _T("8000");
        m_localPort = _T("0");
        m_enabled = TRUE;
    }
    UpdateData(FALSE);
    return TRUE;
}

void CDlgRadar::OnOK()
{
    if (!UpdateData(TRUE)) return;

    CW2A nameUtf8(m_name.GetString(), CP_UTF8);
    CW2A ipUtf8(m_ip.GetString(), CP_UTF8);
    name = std::string((LPCSTR)nameUtf8);
    ip = std::string((LPCSTR)ipUtf8);
    unsigned p = 0, lp = 0;
    if (swscanf_s(m_port.GetString(), _T("%u"), &p) != 1 || p < 1 || p > 65535 ||
        (!m_localPort.IsEmpty() && (swscanf_s(m_localPort.GetString(), _T("%u"), &lp) != 1 || lp > 65535)) ||
        ip.empty()) {
        AfxMessageBox(_T("IP hoac cong khong hop le (cong 1..65535)."), MB_ICONWARNING);
        return;
    }
    port = (uint16_t)p;
    localPort = (uint16_t)lp;
    enabled = (m_enabled != FALSE);
    CDialogEx::OnOK();
}
