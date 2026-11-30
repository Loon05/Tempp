// DlgLinks.cpp - sua BindIp / RequestPort / AllowedUids / TimeScale; ghi radar.ini.
#include "pch.h"
#include "DlgLinks.h"
#include <sstream>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

CDlgLinks::CDlgLinks(C2_Local* local, const CString& iniPath, CWnd* pParent)
    : CDialogEx(IDD_LINKS_DIALOG, pParent), m_local(local), m_iniPath(iniPath) {}

BEGIN_MESSAGE_MAP(CDlgLinks, CDialogEx)
END_MESSAGE_MAP()

void CDlgLinks::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Text(pDX, IDC_ED_BINDIP,   m_sBindIp);
    DDX_Text(pDX, IDC_ED_PORT,     m_sPort);
    DDX_Text(pDX, IDC_ED_UIDS,     m_sUids);
    DDX_Text(pDX, IDC_ED_TIMESCALE,m_sScale);
}

BOOL CDlgLinks::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    m_sBindIp = CString(m_local->bindIp.c_str());
    m_sPort.Format(_T("%u"), (unsigned)m_local->requestPort);
    // vector<uint8_t> -> CSV
    m_sUids = CString(m_local->AllowedUidsCsv().c_str());
    m_sScale.Format(_T("%g"), m_local->timeScale);
    m_sSacSic.Format(_T("%u / %u"), (unsigned)m_local->sac, (unsigned)m_local->sic);
    SetDlgItemText(IDC_ST_SACSIC, m_sSacSic);
    UpdateData(FALSE);
    return TRUE;
}

static bool ParseUnsigned(const CString& sIn, unsigned lo, unsigned hi, unsigned& out)
{
    CString s(sIn); s.Trim();
    if (s.IsEmpty()) return false;
    TCHAR* end = nullptr;
    unsigned long v = _tcstoul(s, &end, 10);
    if (!end || *end != 0 || v < lo || v > hi) return false;
    out = (unsigned)v;
    return true;
}

void CDlgLinks::OnOK()
{
    UpdateData(TRUE);
    m_sBindIp.Trim(); m_sUids.Trim(); m_sScale.Trim();

    // ---- BindIp: rong = INADDR_ANY; nguoc lai phai la IPv4 hop le ----
    CStringA bindA(m_sBindIp);
    std::string bindIp((LPCSTR)bindA);
    if (!bindIp.empty()) {
        IN_ADDR a;
        if (InetPtonA(AF_INET, bindIp.c_str(), &a) != 1) {
            AfxMessageBox(_T("BindIp không hợp lệ (IPv4 hoặc để rỗng)."), MB_ICONWARNING);
            GetDlgItem(IDC_ED_BINDIP)->SetFocus();
            return;
        }
    }

    // ---- RequestPort 1..65535 ----
    unsigned port = 0;
    if (!ParseUnsigned(m_sPort, 1, 65535, port)) {
        AfxMessageBox(_T("RequestPort phải trong 1..65535."), MB_ICONWARNING);
        GetDlgItem(IDC_ED_PORT)->SetFocus();
        return;
    }

    // ---- AllowedUids: CSV cac so 1..255 (rong = mac dinh {1,2,3,4}) ----
    std::vector<uint8_t> uids;
    CStringA uidsA(m_sUids);
    std::stringstream ss((LPCSTR)uidsA); std::string tok;
    while (std::getline(ss, tok, ',')) {
        while (!tok.empty() && (tok.front() == ' ' || tok.front() == '\t')) tok.erase(tok.begin());
        while (!tok.empty() && (tok.back() == ' ' || tok.back() == '\t')) tok.pop_back();
        if (tok.empty()) continue;
        unsigned u = 0;
        if (!ParseUnsigned(CString(tok.c_str()), 1, 255, u)) {
            AfxMessageBox(_T("AllowedUids chỉ chứa số 1..255, cách nhau dấu phẩy."), MB_ICONWARNING);
            GetDlgItem(IDC_ED_UIDS)->SetFocus();
            return;
        }
        uids.push_back((uint8_t)u);
    }

    // ---- TimeScale > 0 ----
    TCHAR* end = nullptr;
    double scale = _tcstod(m_sScale, &end);
    if (m_sScale.IsEmpty() || !end || *end != 0 || scale <= 0.0 || scale > 1000.0) {
        AfxMessageBox(_T("TimeScale phải là số > 0 (ví dụ 1; 10 = nhanh gấp 10)."), MB_ICONWARNING);
        GetDlgItem(IDC_ED_TIMESCALE)->SetFocus();
        return;
    }

    // ---- Ghi radar.ini ([Radar]) ----
    CStringA iniA(m_iniPath);
    const char* ini = (LPCSTR)iniA;
    auto WriteKey = [&](const char* key, const CString& val) {
        CStringA v(val);
        WritePrivateProfileStringA("Radar", key, (LPCSTR)v, ini);
    };
    WriteKey("BindIp", m_sBindIp);
    CString sPort; sPort.Format(_T("%u"), port);
    WriteKey("RequestPort", sPort);
    WriteKey("AllowedUids", m_sUids);
    CString sScale; sScale.Format(_T("%g"), scale);
    WriteKey("TimeScale", sScale);

    // Cap nhat ban trong bo nho de vung khai bao IP phan anh cau hinh moi.
    m_local->bindIp = bindIp;
    m_local->requestPort = (uint16_t)port;
    m_local->allowedUids = uids;
    m_local->timeScale = scale;

    CDialogEx::OnOK();
}
