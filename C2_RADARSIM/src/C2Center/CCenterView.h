// CCenterView.h - ban do/PPI cua trung tam: double-buffer, vong khoang cach, 4 huong,
// blip mau theo linkId + nhan TN, track ngoai suy = hinh thoi rong.
// CStatic subclass (DDX_Control), khong timer rieng: CMainDlg goi SetData() + Refresh().
#pragma once
#include "Resource.h"
#include "link/Merge.h"

class CCenterView : public CStatic
{
public:
    void SetData(std::vector<lnk::MergedTrack> data) { data_.swap(data); }
    void SetConfig(double centerLat, double centerLon, double rangeKm) {
        cfgLat_ = centerLat; cfgLon_ = centerLon; cfgRangeKm_ = rangeKm;
    }
    void Refresh() { Fit(); Invalidate(FALSE); }

protected:
    virtual void PreSubclassWindow() override;
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    DECLARE_MESSAGE_MAP()

private:
    void Fit();
    void Render(CDC& g, const CRect& rc);

    std::vector<lnk::MergedTrack> data_;
    double cfgLat_ = 0.0, cfgLon_ = 0.0, cfgRangeKm_ = 0.0;  // 0 = auto-fit
    double cenLat_ = 21.0285, cenLon_ = 105.8542, rangeM_ = 50000.0;
    CFont  font_;
};
