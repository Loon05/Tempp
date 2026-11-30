// CCenterView.cpp - ve ban do PPI bang GDI double-buffer (khong nhap nhay).
#include "pch.h"
#include "CCenterView.h"
#include <algorithm>
#include <cmath>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace {
constexpr double kPi = 3.14159265358979323846;
const COLORREF kPalette[8] = {
    RGB(0, 255, 90),  RGB(255, 128, 0), RGB(80, 180, 255), RGB(255, 80, 180),
    RGB(255, 220, 0), RGB(0, 230, 230), RGB(200, 120, 255), RGB(150, 255, 120)
};

double NiceRange(double d)
{
    if (d < 1000.0) d = 1000.0;
    double km = d / 1000.0;
    double p  = std::pow(10.0, std::floor(std::log10(km)));
    double n  = km / p;
    double s  = n <= 1.0 ? 1.0 : (n <= 2.0 ? 2.0 : (n <= 5.0 ? 5.0 : 10.0));
    return s * p * 1000.0;
}
} // namespace

BEGIN_MESSAGE_MAP(CCenterView, CStatic)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

void CCenterView::PreSubclassWindow()
{
    CStatic::PreSubclassWindow();
    font_.CreateFont(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                     ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                     ANTIALIASED_QUALITY, FF_DONTCARE, _T("Consolas"));
}

// ---- tam/range: [View] CenterLat/CenterLon = 0 -> centroid; RangeKm = 0 -> auto-fit ----
void CCenterView::Fit()
{
    const bool cfgPos = (cfgLat_ != 0.0 || cfgLon_ != 0.0);
    if (cfgPos) { cenLat_ = cfgLat_; cenLon_ = cfgLon_; }
    if (cfgRangeKm_ > 0.0) rangeM_ = cfgRangeKm_ * 1000.0;

    if (data_.empty()) {
        if (!cfgPos) { cenLat_ = 21.0285; cenLon_ = 105.8542; }
        return;
    }
    if (!cfgPos) {
        double sa = 0.0, so = 0.0;
        for (size_t i = 0; i < data_.size(); ++i) {
            sa += data_[i].latDeg; so += data_[i].lonDeg;
        }
        cenLat_ = sa / (double)data_.size();
        cenLon_ = so / (double)data_.size();
    }
    if (cfgRangeKm_ > 0.0) return;

    double cosLat = std::cos(cenLat_ * kPi / 180.0);
    double maxd = 0.0;
    for (size_t i = 0; i < data_.size(); ++i) {
        double dn = (data_[i].latDeg - cenLat_) * 111320.0;
        double de = (data_[i].lonDeg - cenLon_) * 111320.0 * cosLat;
        maxd = (std::max)(maxd, std::hypot(dn, de));
    }
    rangeM_ = NiceRange(maxd * 1.2);
}

void CCenterView::OnPaint()
{
    CPaintDC dc(this);
    CRect rc;
    GetClientRect(&rc);
    if (rc.IsRectEmpty() || rc.Width() < 40 || rc.Height() < 40) return;

    CDC memDC;
    CBitmap bmp;
    if (!memDC.CreateCompatibleDC(&dc)) return;
    if (!bmp.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height())) return;
    CBitmap* oldBmp = memDC.SelectObject(&bmp);

    Render(memDC, rc);

    dc.BitBlt(0, 0, rc.Width(), rc.Height(), &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(oldBmp);
}

void CCenterView::Render(CDC& g, const CRect& rc)
{
    g.FillSolidRect(&rc, RGB(3, 14, 8));

    CPoint c = rc.CenterPoint();
    int R = (std::min)(rc.Width(), rc.Height()) / 2 - 16;
    if (R < 20) return;

    CPen ring(PS_SOLID, 1, RGB(0, 110, 0));
    CPen axis(PS_SOLID, 1, RGB(0, 70, 0));
    CPen pens[8];
    for (int i = 0; i < 8; ++i) pens[i].CreatePen(PS_SOLID, 1, kPalette[i]);
    CBrush* nullBr = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));
    CPen* oldPen = g.SelectObject(&ring);
    CBrush* oldBr = g.SelectObject(nullBr);
    CFont* oldFont = font_.GetSafeHandle() ? g.SelectObject(&font_) : nullptr;
    g.SetBkMode(TRANSPARENT);

    // vong khoang cach 1/3, 2/3, 1.0
    for (int k = 1; k <= 3; ++k) {
        int r = R * k / 3;
        g.Ellipse(c.x - r, c.y - r, c.x + r, c.y + r);
    }
    // 4 huong + cheo
    g.SelectObject(&axis);
    g.MoveTo(c.x - R, c.y); g.LineTo(c.x + R, c.y);
    g.MoveTo(c.x, c.y - R); g.LineTo(c.x, c.y + R);
    int d45 = (int)(R * 0.7071);
    g.MoveTo(c.x - d45, c.y - d45); g.LineTo(c.x + d45, c.y + d45);
    g.MoveTo(c.x + d45, c.y - d45); g.LineTo(c.x - d45, c.y + d45);

    // blip + nhan TN (mau theo linkId); ngoai suy = hinh thoi rong
    const double cosLat = std::cos(cenLat_ * kPi / 180.0);
    const double range = rangeM_ > 0.0 ? rangeM_ : 50000.0;
    for (size_t i = 0; i < data_.size(); ++i) {
        const lnk::MergedTrack& mt = data_[i];
        double dn = (mt.latDeg - cenLat_) * 111320.0;
        double de = (mt.lonDeg - cenLon_) * 111320.0 * cosLat;
        double dist = std::hypot(dn, de);
        double x = c.x + de / range * R;
        double y = c.y - dn / range * R;
        bool out = (dist > range);
        if (out) {
            double s = (R - 6) / (dist > 1 ? dist : 1);
            x = c.x + de * s; y = c.y - dn * s;
        }
        int ix = (int)x, iy = (int)y;
        int idx = ((mt.h.linkId - 1) % 8 + 8) % 8;
        g.SelectObject(&pens[idx]);
        if (mt.extrapolated) {
            g.MoveTo(ix, iy - 5); g.LineTo(ix + 5, iy);
            g.LineTo(ix, iy + 5); g.LineTo(ix - 5, iy);
            g.LineTo(ix, iy - 5);
        } else {
            g.Ellipse(ix - 3, iy - 3, ix + 3, iy + 3);
        }
        g.SetTextColor(out ? RGB(140, 160, 140) : kPalette[idx]);
        CString lab;
        lab.Format(_T("TN%u"), (unsigned)mt.h.t.tn);
        g.TextOut(ix + 6, iy - 7, lab);
    }

    g.SelectObject(&axis);
    g.SetTextColor(RGB(0, 170, 0));
    g.TextOut(c.x - 3, c.y - R - 14, _T("N"));
    g.TextOut(c.x - 3, c.y + R + 4,  _T("S"));
    g.TextOut(c.x + R + 5, c.y - 7,  _T("E"));
    g.TextOut(c.x - R - 12, c.y - 7, _T("W"));

    CString s;
    if (range >= 1000.0) s.Format(_T("Range: %.0f km"), range / 1000.0);
    else                 s.Format(_T("Range: %.0f m"), range);
    g.SetTextColor(RGB(0, 150, 0));
    g.TextOut(4, rc.bottom - 16, s);
    s.Format(_T("%.4f, %.4f  [%u tracks]"), cenLat_, cenLon_, (unsigned)data_.size());
    g.TextOut(4, 3, s);

    if (oldFont) g.SelectObject(oldFont);
    g.SelectObject(oldBr);
    g.SelectObject(oldPen);
}
