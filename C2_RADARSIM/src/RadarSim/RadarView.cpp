// RadarView.cpp - ve man hinh PPI: nen den-xanh, vong do, phuong vi, tia quet xoay, blip quyzao
// Double-buffer (CreateCompatibleDC + BitBlt) -> khong nhap nhay.
// Timer 40ms = 25 fps, tia quet 90 do/s = 4s/vong; cache du lieu + fit range 1 lan/s.
#include "pch.h"
#include "RadarView.h"
#include <cmath>
#include <algorithm>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace {
constexpr double kPi              = 3.14159265358979323846;
constexpr int    kTimerId         = 1;
constexpr int    kTimerMs         = 40;        // 25 fps
constexpr double kSweepDegPerSec  = 90.0;      // 360 do / 4s
constexpr int    kFitEveryTicks   = 25;        // moi 1s: cap nhat cache + tam/range
constexpr double kTrailDeg        = 60.0;      // do dai vet cung sau tia

// lam tron "dep" len 1/2/5 x 10^k (vd 37km -> 50km)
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

BEGIN_MESSAGE_MAP(CRadarView, CStatic)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_TIMER()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

void CRadarView::PreSubclassWindow()
{
    CStatic::PreSubclassWindow();
    font_.CreateFont(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                     ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                     ANTIALIASED_QUALITY, FF_DONTCARE, _T("Consolas"));
    SetTimer(kTimerId, kTimerMs, nullptr);
    Fit();
}

void CRadarView::OnDestroy()
{
    KillTimer(kTimerId);
    CStatic::OnDestroy();
}

// ---- tinh tam + range: center 0 = centroid; range 0 = tu fit du lieu ----
void CRadarView::Fit()
{
    if (!tracks_) return;
    cache_ = tracks_->Snapshot(false);          // khong gom "bia mo" da xoa

    const bool cfgPos = (cfgLat_ != 0.0 || cfgLon_ != 0.0);
    if (cfgPos) { cenLat_ = cfgLat_; cenLon_ = cfgLon_; }

    if (cache_.empty()) {
        if (!cfgPos) { cenLat_ = 21.0285; cenLon_ = 105.8542; }
        if (cfgRange_ > 0) range_ = cfgRange_;
        return;
    }

    if (!cfgPos) {                               // centroid cua toan bo quyzao
        double sa = 0, so = 0;
        for (const auto& t : cache_) { sa += t.d.lat; so += t.d.lon; }
        cenLat_ = sa / (double)cache_.size();
        cenLon_ = so / (double)cache_.size();
    }

    if (cfgRange_ > 0) {                         // range cau hinh -> co dinh
        range_ = cfgRange_;
        return;
    }

    // auto-range: ban kinh bao gon tat ca, x1.2 va lam tron "dep"
    double cosLat = std::cos(cenLat_ * kPi / 180.0);
    double maxd = 0;
    for (const auto& t : cache_) {
        double dn = (t.d.lat - cenLat_) * 111320.0;
        double de = (t.d.lon - cenLon_) * 111320.0 * cosLat;
        maxd = (std::max)(maxd, std::hypot(dn, de));
    }
    range_ = NiceRange(maxd * 1.2);
}

void CRadarView::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == kTimerId) {
        angle_ += kSweepDegPerSec * (kTimerMs / 1000.0);
        if (angle_ >= 360.0) angle_ -= 360.0;
        if (++tick_ >= kFitEveryTicks) { tick_ = 0; Fit(); }
        Invalidate(FALSE);                       // chi repaint, khong xoa background
    }
    CStatic::OnTimer(nIDEvent);
}

void CRadarView::OnPaint()
{
    CPaintDC dc(this);
    CRect rc;
    GetClientRect(&rc);
    if (rc.IsRectEmpty() || rc.Width() < 40 || rc.Height() < 40) return;

    // ---- double-buffer ----
    CDC memDC;
    CBitmap bmp;
    if (!memDC.CreateCompatibleDC(&dc)) return;
    if (!bmp.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height())) return;
    CBitmap* oldBmp = memDC.SelectObject(&bmp);

    Render(memDC, rc);                           // ve het len memDC

    dc.BitBlt(0, 0, rc.Width(), rc.Height(), &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(oldBmp);
}

// ---- ve PPI tren CDC g (da la memDC). Tat ca GDI object o day, restore truoc khi huy ----
void CRadarView::Render(CDC& g, const CRect& rc)
{
    g.FillSolidRect(&rc, RGB(3, 14, 8));         // nen den-xanh rat sam

    CPoint c = rc.CenterPoint();
    int R = (std::min)(rc.Width(), rc.Height()) / 2 - 10;
    if (R < 20) return;

    // ---- khai bao tat ca o function scope: chon/truyen de, restore cuoi -> khong leak GDI ----
    CPen nullPen(PS_SOLID, 1, RGB(0, 0, 0));
    CPen ring(PS_SOLID, 1, RGB(0, 110, 0));
    CPen axis(PS_SOLID, 1, RGB(0, 70, 0));
    CPen lead(PS_SOLID, 2, RGB(90, 255, 120));
    CBrush* nullBr = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));  // stock -> khong delete
    CBrush blip(RGB(0, 255, 90));
    CBrush blipOut(RGB(130, 150, 130));          // muc ngoai range

    CPen*  oldPen = g.SelectObject(&nullPen);
    CBrush* oldBr = g.SelectObject(nullBr);
    CFont* oldF  = font_.GetSafeHandle() ? g.SelectObject(&font_) : nullptr;
    g.SetBkMode(TRANSPARENT);

    // ---- vong do (range rings) 1/3, 2/3, 1.0 ----
    g.SelectObject(&ring);
    for (int k = 1; k <= 3; ++k) {
        int r = R * k / 3;
        g.Ellipse(c.x - r, c.y - r, c.x + r, c.y + r);
    }

    // ---- truc phuong vi + cheo 45 do ----
    g.SelectObject(&axis);
    g.MoveTo(c.x - R, c.y); g.LineTo(c.x + R, c.y);
    g.MoveTo(c.x, c.y - R); g.LineTo(c.x, c.y + R);
    int d45 = (int)(R * 0.7071);
    g.MoveTo(c.x - d45, c.y - d45); g.LineTo(c.x + d45, c.y + d45);
    g.MoveTo(c.x + d45, c.y - d45); g.LineTo(c.x - d45, c.y + d45);

    // ---- vet quet: cung hoi sang sau tia (ve tu cu sang dan; GDI khong alpha -> dot mau)
    // Moi tia: CPen trong vong + restore TRUOC khi destructor -> khong leak GDI handle
    const int kSeg = 30;
    for (int i = 0; i < kSeg; ++i) {
        double a0 = (angle_ - kTrailDeg) + kTrailDeg * (i + 1) / kSeg;
        double f  = (double)(i + 1) / kSeg;                   // 0 = cuoi vet, 1 = gan tia
        int grn = 8 + (int)(150 * f * f);
        CPen beam(PS_SOLID, 1, RGB(0, grn, 0));
        CPen* prev = g.SelectObject(&beam);
        double r = a0 * kPi / 180.0;
        g.MoveTo(c.x, c.y);
        g.LineTo(c.x + (int)(R * std::sin(r)), c.y - (int)(R * std::cos(r)));
        g.SelectObject(prev);                                 // beam ra khoi DC truoc khi huy
    }

    // ---- tia quet chinh ----
    g.SelectObject(&lead);
    {
        double r = angle_ * kPi / 180.0;
        g.MoveTo(c.x, c.y);
        g.LineTo(c.x + (int)(R * std::sin(r)), c.y - (int)(R * std::cos(r)));
    }

    // ---- blip quyzao (vi tri tu cache, projection equirectangular) ----
    const double cosLat = std::cos(cenLat_ * kPi / 180.0);
    g.SelectObject(&nullPen);
    for (const auto& t : cache_) {
        double dn = (t.d.lat - cenLat_) * 111320.0;
        double de = (t.d.lon - cenLon_) * 111320.0 * cosLat;
        double dist = std::hypot(dn, de);
        double x = c.x + de / range_ * R;
        double y = c.y - dn / range_ * R;
        bool out = (dist > range_);
        if (out) {                              // ngoai range -> ganh vao vien, mau xam
            double s = (R - 5) / (dist > 1 ? dist : 1);
            x = c.x + de * s; y = c.y - dn * s;
        }
        int ix = (int)x, iy = (int)y;
        g.SelectObject(out ? &blipOut : &blip);
        g.Ellipse(ix - 3, iy - 3, ix + 3, iy + 3);
        g.SetTextColor(out ? RGB(140, 160, 140) : RGB(110, 255, 150));
        CString lab;
        lab.Format(_T("%u"), (unsigned)t.d.tn);
        g.TextOut(ix + 5, iy - 6, lab);
    }

    // ---- nhan: chu phuong vi + range + tam ----
    g.SetTextColor(RGB(0, 170, 0));
    g.TextOut(c.x - 3, c.y - R - 14, _T("N"));
    g.TextOut(c.x - 3, c.y + R + 4,  _T("S"));
    g.TextOut(c.x + R + 5, c.y - 7,  _T("E"));
    g.TextOut(c.x - R - 12, c.y - 7, _T("W"));

    CString rng;
    if (range_ >= 1000.0) rng.Format(_T("Range: %.0f km"), range_ / 1000.0);
    else                  rng.Format(_T("Range: %.0f m"), range_);
    g.SetTextColor(RGB(0, 150, 0));
    g.TextOut(4, rc.bottom - 16, rng);
    CString pos;
    pos.Format(_T("%.4f, %.4f"), cenLat_, cenLon_);
    g.TextOut(4, 3, pos);

    // ---- restore truoc khi cac object local bi huy ----
    if (oldF) g.SelectObject(oldF);
    g.SelectObject(oldBr);
    g.SelectObject(oldPen);
}
