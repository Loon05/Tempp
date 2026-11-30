// DlgTrack.cpp - dialog Them / Sua quyzao: parse + validate cac o nhap
#include "pch.h"
#include "DlgTrack.h"
#include <cmath>
#include <tchar.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CDlgTrack, CDialogEx)
END_MESSAGE_MAP()

CDlgTrack::CDlgTrack(CWnd* pParent) : CDialogEx(IDD_TRACK_DIALOG, pParent) {}

void CDlgTrack::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Text(pDX, IDC_ED_TN,  m_sTn);
    DDX_Text(pDX, IDC_ED_LAT, m_sLat);
    DDX_Text(pDX, IDC_ED_LON, m_sLon);
    DDX_Text(pDX, IDC_ED_HDG, m_sHdg);
    DDX_Text(pDX, IDC_ED_SPD, m_sSpd);
    DDX_Text(pDX, IDC_ED_ALT, m_sAlt);
    DDX_Text(pDX, IDC_ED_IDEN, m_sIden);
    DDX_Text(pDX, IDC_ED_TQ, m_sTq);
    DDX_Control(pDX, IDC_CB_TYPE, m_cbType);
}

BOOL CDlgTrack::OnInitDialog()
{
    CDialogEx::OnInitDialog();
    static const LPCTSTR kTypes[] = {
        _T("0 - Unknown"), _T("1 - Fixed-wing"), _T("2 - Heli"),
        _T("3 - UAV"), _T("4 - Ship"), _T("5 - Other")
    };
    for (auto s : kTypes) m_cbType.AddString(s);
    m_cbType.SetCurSel(m_type);
    return TRUE;
}

// Parse 1 o so thuc; loi -> bao nhan, fowcus lai o do, tra false
static bool ParseNum(CWnd* dlg, int id, double& out, double lo, double hi, LPCTSTR name, LPCTSTR rangeTxt)
{
    CString s; dlg->GetDlgItemText(id, s);
    s.Trim();
    TCHAR* end = nullptr;
    double v = _tcstod(s, &end);
    if (!end || *end != 0 || s.IsEmpty() || !std::isfinite(v) || v < lo || v > hi) {
        CString msg; msg.Format(_T("%s không hợp lệ (%s)."), name, rangeTxt);
        AfxMessageBox(msg, MB_ICONWARNING);
        dlg->GetDlgItem(id)->SetFocus();
        return false;
    }
    out = v;
    return true;
}

void CDlgTrack::OnOK()
{
    UpdateData(TRUE);                          // lay chuoi tu o nhap

    if (!ParseNum(this, IDC_ED_LAT, m_lat, -89.9, 89.9, _T("Lat"), _T("-89.9..89.9")))  return;
    if (!ParseNum(this, IDC_ED_LON, m_lon, -180.0, 180.0, _T("Lon"), _T("-180..180"))) return;
    if (!ParseNum(this, IDC_ED_HDG, m_hdg, 0.0, 360.0, _T("Hdg"), _T("0..360")))    return;
    if (!ParseNum(this, IDC_ED_SPD, m_spd, 0.0, 3000.0, _T("Spd"), _T("0..3000")))   return;
    if (!ParseNum(this, IDC_ED_ALT, m_alt, -500.0, 30000.0, _T("Alti"), _T("-500..30000"))) return;

    double tq = 0;
    if (!ParseNum(this, IDC_ED_TQ, tq, 0.0, 15.0, _T("TQ"), _T("0..15"))) return;
    m_tqVal = (uint8_t)std::lround(tq);

    CStringA idenA(m_sIden);
    m_idenVal = std::string((LPCSTR)idenA);
    if (m_idenVal.size() > (size_t)kMaxIden) {
        AfxMessageBox(_T("Iden tối đa 8 ký tự."), MB_ICONWARNING);
        GetDlgItem(IDC_ED_IDEN)->SetFocus();
        return;
    }

    m_type = m_cbType.GetCurSel();
    if (m_type < 0) m_type = 0;
    m_typeVal = (uint8_t)m_type;

    CDialogEx::OnOK();
}

void CDlgTrack::ToTrack(RadarTrack& t) const
{
    t.lat = m_lat; t.lon = m_lon;
    t.hdg = m_hdg; t.spd = m_spd; t.altM = m_alt;
    t.type = m_typeVal; t.tq = m_tqVal;
    t.iden = m_idenVal;
}
