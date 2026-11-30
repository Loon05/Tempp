// RadarView.h - CRadarView: do hoa PPI radar (vong do, phuong vi, tia quet xoay, blip quy dao)
// La CStatic subclass (DDX_Control) - khong can dang ky window class rieng.
#pragma once
#include "Resource.h"
#include "CTrack.h"

class CRadarView : public CStatic
{
public:
    // tracks: con tro danh sach quyzao (doc an toan qua Snapshot);  chua set = trong
    void SetTracks(CC_Track* tracks) { tracks_ = tracks; }
    // center/range tu radar.ini: 0 = AUTO (tinh tu du lieu). Don vi range: met.
    void SetConfig(double centerLat, double centerLon, double rangeM) {
        cfgLat_ = centerLat; cfgLon_ = centerLon; cfgRange_ = rangeM;
    }

protected:
    virtual void PreSubclassWindow() override;   // khoi tao timer quet + font
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    void Fit();                                  // tinh tam + range hien thi tu du lieu
    void Render(CDC& g, const CRect& rc);         // ve PPI len memDC

    CC_Track*             tracks_ = nullptr;
    std::vector<C2_Track> cache_;                // ban sao ve (cap nhat 1 lan/s)
    double cfgLat_ = 0, cfgLon_ = 0, cfgRange_ = 0;   // cau hinh (0 = auto)
    double cenLat_ = 21.0285, cenLon_ = 105.8542;     // tam hien thi hien tai
    double range_ = 50000.0;                         // ban kinh hien thi (m)
    double angle_ = 0.0;                             // goc tia quet (do, 0=Bac, CW)
    int    tick_ = 0;
    CFont  font_;
};
