// DlgTrack.h - dialog Them / Sua 1 quyzao
#pragma once
#include "Resource.h"
#include "RadarTrack.h"

class CDlgTrack : public CDialogEx
{
public:
    CDlgTrack(CWnd* pParent = nullptr);
    enum { IDD = IDD_TRACK_DIALOG };

    // ---- Du lieu dua vao/dialog (edit: TN chi doc) ----
    CString m_sTn, m_sLat, m_sLon, m_sHdg, m_sSpd, m_sAlt, m_sIden;
    int     m_type = 0;              // 0=Unknown 1=Fixed-wing 2=Heli 3=UAV 4=Ship 5=Other
    CString m_sTq;

    // ---- Ket qua parse hop le (sau OK) ----
    double  m_lat = 0, m_lon = 0, m_hdg = 0, m_spd = 0, m_alt = 0;
    uint8_t m_typeVal = 0, m_tqVal = 0;
    std::string m_idenVal;

    static const int kMaxIden = 8;

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnOK() override;
    DECLARE_MESSAGE_MAP()

private:
    CComboBox m_cbType;
    void ToTrack(RadarTrack& t) const;   // nap du lieu da parse vao RadarTrack
    friend class CMainDlg;
};
