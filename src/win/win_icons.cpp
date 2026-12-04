#include "win_icons.h"
#include "embedded_icons.h"
#include "seh_guard.h"

#include <objbase.h>
#include <objidl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

using std::max;
using std::min;
#include <gdiplus.h>

namespace cpl::win {

using Gdiplus::Bitmap;
using Gdiplus::BitmapData;
using Gdiplus::Color;
using Gdiplus::CompositingModeSourceCopy;
using Gdiplus::CompositingModeSourceOver;
using Gdiplus::CompositingQualityHighQuality;
using Gdiplus::Graphics;
using Gdiplus::GraphicsPath;
using Gdiplus::ImageAttributes;
using Gdiplus::ImageLockModeRead;
using Gdiplus::ImageLockModeWrite;
using Gdiplus::InterpolationModeHighQualityBicubic;
using Gdiplus::LineCapRound;
using Gdiplus::LinearGradientBrush;
using Gdiplus::LinearGradientModeBackwardDiagonal;
using Gdiplus::LinearGradientModeForwardDiagonal;
using Gdiplus::LinearGradientModeHorizontal;
using Gdiplus::LinearGradientModeVertical;
using Gdiplus::LineJoinRound;
using Gdiplus::Pen;
using Gdiplus::PixelOffsetModeHighQuality;
using Gdiplus::PointF;
using Gdiplus::Rect;
using Gdiplus::RectF;
using Gdiplus::SmoothingModeHighQuality;
using Gdiplus::SolidBrush;
using Gdiplus::UnitPixel;
using Gdiplus::WrapModeTileFlipXY;

// ──────────────────────────────────────────────────────────────────────────────
// ScopedGdiPlus lifecycle
// ──────────────────────────────────────────────────────────────────────────────

namespace {
bool g_gdip_ready = false;
} // namespace

ScopedGdiPlus::ScopedGdiPlus() {
    seh::run("gdiplus_startup", [&]() {
        Gdiplus::GdiplusStartupInput input;
        input.GdiplusVersion = 1;
        ok_ = (Gdiplus::GdiplusStartup(&token_, &input, nullptr) == Gdiplus::Ok);
        if (ok_) g_gdip_ready = true;
    });
}

ScopedGdiPlus::~ScopedGdiPlus() {
    if (ok_) {
        g_gdip_ready = false;
        seh::run("gdiplus_shutdown", [&]() {
            Gdiplus::GdiplusShutdown(token_);
        });
        ok_ = false;
        token_ = 0;
    }
}

void GdipIcon::reset() {
    if (hicon) {
        DestroyIcon(hicon);
        hicon = nullptr;
    }
    if (hbmp_pargb) {
        DeleteObject(hbmp_pargb);
        hbmp_pargb = nullptr;
    }
    width = 0;
    height = 0;
}

namespace {

inline Color rgb_col(COLORREF c, BYTE a = 255) {
    return Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

void setup_hq(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeHighQuality);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetCompositingQuality(CompositingQualityHighQuality);
    g.SetCompositingMode(CompositingModeSourceOver);
}

void add_round_rect(GraphicsPath& path, float x, float y, float w, float h, float r) {
    if (w <= 0.1f || h <= 0.1f) return;
    float max_r = std::min(w, h) * 0.5f;
    r = std::clamp(r, 0.0f, max_r);
    if (r < 0.25f) {
        path.AddRectangle(RectF(x, y, w, h));
        return;
    }
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void add_top_round_rect(GraphicsPath& path, float x, float y, float w, float h, float r) {
    if (w <= 0.1f || h <= 0.1f) return;
    float max_r = std::min(w * 0.5f, h);
    r = std::clamp(r, 0.0f, max_r);
    if (r < 0.25f) {
        path.AddRectangle(RectF(x, y, w, h));
        return;
    }
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddLine(x + w, y + h, x, y + h);
    path.CloseFigure();
}

void add_uac_shield_path(GraphicsPath& path, float x, float y, float w, float h) {
    // Classic Windows 7 curved top edge + slightly tapered sides + pointed bottom tip.
    float cx = x + w * 0.5f;
    path.AddBezier(
        PointF(cx, y),
        PointF(x + w * 0.72f, y + h * 0.08f),
        PointF(x + w * 0.88f, y + h * 0.09f),
        PointF(x + w, y + h * 0.14f));
    path.AddBezier(
        PointF(x + w, y + h * 0.14f),
        PointF(x + w * 0.99f, y + h * 0.62f),
        PointF(x + w * 0.76f, y + h * 0.86f),
        PointF(cx, y + h));
    path.AddBezier(
        PointF(cx, y + h),
        PointF(x + w * 0.24f, y + h * 0.86f),
        PointF(x + w * 0.01f, y + h * 0.62f),
        PointF(x, y + h * 0.14f));
    path.AddBezier(
        PointF(x, y + h * 0.14f),
        PointF(x + w * 0.12f, y + h * 0.09f),
        PointF(x + w * 0.28f, y + h * 0.08f),
        PointF(cx, y));
    path.CloseFigure();
}

void draw_uac_shield_shape(Graphics& g, float x, float y, float w, float h) {
    // Subtle soft drop shadow
    GraphicsPath shadow;
    add_uac_shield_path(shadow, x + w * 0.04f, y + h * 0.06f, w, h);
    SolidBrush sh_br(Color(65, 10, 26, 48));
    g.FillPath(&sh_br, &shadow);

    // Outer metallic silver/chrome rim
    GraphicsPath outer;
    add_uac_shield_path(outer, x, y, w, h);
    LinearGradientBrush rim_br(RectF(x, y, std::max(1.0f, w), std::max(1.0f, h)),
                               Color(255, 245, 250, 255), Color(255, 128, 146, 168),
                               LinearGradientModeForwardDiagonal);
    g.FillPath(&rim_br, &outer);

    // Inner clipped 4-quadrant Windows 7 colors
    float pad = std::max(1.8f, w * 0.09f);
    GraphicsPath inner;
    add_uac_shield_path(inner, x + pad, y + pad, w - pad * 2.0f, h - pad * 2.15f);

    auto state = g.Save();
    g.SetClip(&inner);
    float cx = x + w * 0.5f;
    float cy = y + h * 0.49f;

    // Top-left: Azure Blue
    LinearGradientBrush tl_br(RectF(x, y, std::max(1.0f, w * 0.55f), std::max(1.0f, h * 0.55f)),
                              Color(255, 62, 168, 250), Color(255, 14, 98, 196),
                              LinearGradientModeVertical);
    g.FillRectangle(&tl_br, RectF(x, y, cx - x + 0.5f, cy - y + 0.5f));

    // Top-right: Warm Gold / Amber
    LinearGradientBrush tr_br(RectF(cx, y, std::max(1.0f, w * 0.55f), std::max(1.0f, h * 0.55f)),
                              Color(255, 255, 224, 92), Color(255, 224, 152, 12),
                              LinearGradientModeVertical);
    g.FillRectangle(&tr_br, RectF(cx - 0.5f, y, x + w - cx + 1.0f, cy - y + 0.5f));

    // Bottom-left: Rich Amber Gold
    LinearGradientBrush bl_br(RectF(x, cy, std::max(1.0f, w * 0.55f), std::max(1.0f, h * 0.55f)),
                              Color(255, 255, 212, 68), Color(255, 206, 132, 8),
                              LinearGradientModeVertical);
    g.FillRectangle(&bl_br, RectF(x, cy - 0.5f, cx - x + 0.5f, y + h - cy + 1.0f));

    // Bottom-right: Emerald Green
    LinearGradientBrush br_br(RectF(cx, cy, std::max(1.0f, w * 0.55f), std::max(1.0f, h * 0.55f)),
                              Color(255, 76, 208, 118), Color(255, 18, 126, 62),
                              LinearGradientModeVertical);
    g.FillRectangle(&br_br, RectF(cx - 0.5f, cy - 0.5f, x + w - cx + 1.0f, y + h - cy + 1.0f));

    // Crisp silver inner cross divider
    Pen cross_pen(Color(195, 236, 245, 252), std::max(1.2f, w * 0.045f));
    g.DrawLine(&cross_pen, cx, y, cx, y + h);
    g.DrawLine(&cross_pen, x, cy, x + w, cy);

    // Glossy diagonal Aero specular sheen on upper half
    GraphicsPath gloss;
    gloss.AddEllipse(x - w * 0.12f, y - h * 0.22f, w * 1.24f, h * 0.68f);
    LinearGradientBrush gl_br(RectF(x, y, std::max(1.0f, w), std::max(1.0f, h * 0.5f)),
                              Color(135, 255, 255, 255), Color(15, 255, 255, 255),
                              LinearGradientModeVertical);
    g.FillPath(&gl_br, &gloss);
    g.Restore(state);

    // Crisp dark slate outer contour
    Pen outer_pen(Color(235, 42, 66, 98), std::max(1.2f, w * 0.045f));
    outer_pen.SetLineJoin(LineJoinRound);
    g.DrawPath(&outer_pen, &outer);
}

void draw_cpl_board(Graphics& g, float x, float y, float w, float h) {
    // Ground drop shadow
    SolidBrush sh(Color(60, 12, 34, 62));
    g.FillEllipse(&sh, x + w * 0.06f, y + h * 0.87f, w * 0.88f, h * 0.16f);

    // Window Aero glass outer frame
    GraphicsPath frame;
    add_round_rect(frame, x, y, w, h * 0.90f, w * 0.10f);
    LinearGradientBrush frame_br(RectF(x, y, std::max(1.0f, w), std::max(1.0f, h * 0.90f)),
                                 Color(255, 92, 186, 238), Color(255, 18, 92, 158),
                                 LinearGradientModeVertical);
    g.FillPath(&frame_br, &frame);

    // Top inner bright rim
    Pen rim_hi(Color(175, 215, 245, 255), std::max(1.0f, w * 0.03f));
    GraphicsPath hi_path;
    add_round_rect(hi_path, x + w * 0.025f, y + w * 0.025f,
                   w - w * 0.05f, h * 0.90f - w * 0.05f, w * 0.085f);
    g.DrawPath(&rim_hi, &hi_path);

    // Tiny classic Win7 title-bar caption pill
    SolidBrush red_btn(Color(235, 224, 88, 76));
    GraphicsPath rb;
    add_round_rect(rb, x + w * 0.77f, y + h * 0.055f, w * 0.15f, h * 0.095f, w * 0.03f);
    g.FillPath(&red_btn, &rb);
    SolidBrush cap_bar(Color(150, 220, 244, 255));
    GraphicsPath cb;
    add_round_rect(cb, x + w * 0.09f, y + h * 0.075f, w * 0.42f, h * 0.055f, w * 0.025f);
    g.FillPath(&cap_bar, &cb);

    // Inner bright ivory/ice screen
    float ix = x + w * 0.08f;
    float iy = y + h * 0.21f;
    float iw = w * 0.84f;
    float ih = h * 0.61f;
    GraphicsPath screen;
    add_round_rect(screen, ix, iy, iw, ih, w * 0.045f);
    LinearGradientBrush scr_br(RectF(ix, iy, std::max(1.0f, iw), std::max(1.0f, ih)),
                               Color(255, 250, 253, 255), Color(255, 216, 234, 248),
                               LinearGradientModeVertical);
    g.FillPath(&scr_br, &screen);
    Pen scr_pen(Color(190, 24, 82, 138), std::max(1.0f, w * 0.025f));
    g.DrawPath(&scr_pen, &screen);

    // Left mini blue sidebar strip inside CPL window
    SolidBrush sb_br(Color(255, 200, 226, 246));
    g.FillRectangle(&sb_br, ix + iw * 0.03f, iy + ih * 0.06f, iw * 0.20f, ih * 0.88f);

    // Telemetry emerald & azure bars / gauges (iconic Control Panel look)
    struct Bar { float bx, bh; Color c1, c2; };
    Bar bars[] = {
        {0.31f, 0.36f, Color(255, 58, 194, 114), Color(255, 20, 128, 70)},
        {0.46f, 0.62f, Color(255, 42, 168, 230), Color(255, 16, 102, 174)},
        {0.61f, 0.48f, Color(255, 250, 192, 54), Color(255, 208, 126, 16)},
        {0.76f, 0.72f, Color(255, 38, 186, 152), Color(255, 14, 122, 102)},
    };
    float base_y = iy + ih * 0.86f;
    for (const auto& b : bars) {
        float bw = iw * 0.11f;
        float bh = ih * b.bh;
        float bx = ix + iw * b.bx;
        float by = base_y - bh;
        GraphicsPath bp;
        add_top_round_rect(bp, bx, by, bw, bh, bw * 0.25f);
        LinearGradientBrush bb(RectF(bx, by, std::max(1.0f, bw), std::max(1.0f, bh)),
                               b.c1, b.c2, LinearGradientModeVertical);
        g.FillPath(&bb, &bp);
    }

    // Diagonal glass gloss reflection over upper corner
    auto st = g.Save();
    g.SetClip(&frame);
    PointF tri[] = {
        PointF(x, y),
        PointF(x + w * 0.68f, y),
        PointF(x + w * 0.22f, y + h * 0.65f),
        PointF(x, y + h * 0.65f)
    };
    LinearGradientBrush gl(RectF(x, y, std::max(1.0f, w * 0.7f), std::max(1.0f, h * 0.65f)),
                           Color(82, 255, 255, 255), Color(0, 255, 255, 255),
                           LinearGradientModeForwardDiagonal);
    g.FillPolygon(&gl, tri, 4);
    g.Restore(st);

    // Crisp outer frame contour
    Pen outer_pen(Color(235, 13, 62, 114), std::max(1.1f, w * 0.032f));
    g.DrawPath(&outer_pen, &frame);
}

void draw_glossy_orb(Graphics& g, float cx, float cy, float r, Color top, Color bot, Color border) {
    // Soft shadow
    SolidBrush sh(Color(65, 10, 26, 44));
    g.FillEllipse(&sh, cx - r * 0.92f, cy - r * 0.74f + r * 0.16f, r * 1.84f, r * 1.84f);

    // Body gradient
    LinearGradientBrush body(RectF(cx - r, cy - r, std::max(1.0f, r * 2.0f), std::max(1.0f, r * 2.0f)),
                             top, bot, LinearGradientModeVertical);
    g.FillEllipse(&body, cx - r, cy - r, r * 2.0f, r * 2.0f);

    // Subtle bottom inner bounce glow
    SolidBrush bounce(Color(42, 255, 255, 255));
    g.FillEllipse(&bounce, cx - r * 0.56f, cy + r * 0.26f, r * 1.12f, r * 0.54f);

    // Top Aero glass dome highlight
    LinearGradientBrush dome(RectF(cx - r * 0.74f, cy - r * 0.90f,
                                   std::max(1.0f, r * 1.48f), std::max(1.0f, r * 0.96f)),
                             Color(185, 255, 255, 255), Color(12, 255, 255, 255),
                             LinearGradientModeVertical);
    g.FillEllipse(&dome, cx - r * 0.72f, cy - r * 0.88f, r * 1.44f, r * 0.92f);

    // Crisp outer border
    Pen pen(border, std::max(1.4f, r * 0.10f));
    g.DrawEllipse(&pen, cx - r, cy - r, r * 2.0f, r * 2.0f);
}

void draw_globe(Graphics& g, float cx, float cy, float r) {
    // Drop shadow
    SolidBrush sh(Color(55, 10, 32, 58));
    g.FillEllipse(&sh, cx - r * 0.88f, cy + r * 0.68f, r * 1.76f, r * 0.42f);

    // Ocean gradient
    GraphicsPath sphere;
    sphere.AddEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
    LinearGradientBrush ocean(RectF(cx - r, cy - r, std::max(1.0f, r * 2.0f), std::max(1.0f, r * 2.0f)),
                              Color(255, 76, 196, 250), Color(255, 14, 88, 174),
                              LinearGradientModeForwardDiagonal);
    g.FillPath(&ocean, &sphere);

    auto st = g.Save();
    g.SetClip(&sphere);

    // Subtle longitude/latitude grid
    Pen grid(Color(82, 215, 245, 255), std::max(0.9f, r * 0.055f));
    g.DrawEllipse(&grid, cx - r * 0.52f, cy - r, r * 1.04f, r * 2.0f);
    g.DrawLine(&grid, cx, cy - r, cx, cy + r);
    g.DrawLine(&grid, cx - r, cy, cx + r, cy);
    g.DrawArc(&grid, cx - r * 0.95f, cy - r * 0.72f, r * 1.90f, r * 0.55f, 10.0f, 160.0f);
    g.DrawArc(&grid, cx - r * 0.95f, cy + r * 0.18f, r * 1.90f, r * 0.55f, 190.0f, 160.0f);

    // Stylized emerald-green continents
    LinearGradientBrush land(RectF(cx - r, cy - r, std::max(1.0f, r * 2.0f), std::max(1.0f, r * 2.0f)),
                             Color(240, 106, 224, 118), Color(240, 26, 148, 66),
                             LinearGradientModeVertical);
    PointF c1[] = {
        PointF(cx - r * 0.78f, cy - r * 0.52f),
        PointF(cx - r * 0.20f, cy - r * 0.68f),
        PointF(cx - r * 0.05f, cy - r * 0.18f),
        PointF(cx - r * 0.34f, cy + r * 0.04f),
        PointF(cx - r * 0.18f, cy + r * 0.45f),
        PointF(cx - r * 0.46f, cy + r * 0.62f),
        PointF(cx - r * 0.72f, cy + r * 0.12f)
    };
    g.FillClosedCurve(&land, c1, 7);

    PointF c2[] = {
        PointF(cx + r * 0.16f, cy - r * 0.56f),
        PointF(cx + r * 0.76f, cy - r * 0.36f),
        PointF(cx + r * 0.66f, cy + r * 0.22f),
        PointF(cx + r * 0.26f, cy + r * 0.48f),
        PointF(cx + r * 0.08f, cy - r * 0.05f)
    };
    g.FillClosedCurve(&land, c2, 5);

    // Specular Aero glass dome
    LinearGradientBrush dome(RectF(cx - r * 0.76f, cy - r * 0.94f,
                                   std::max(1.0f, r * 1.52f), std::max(1.0f, r * 1.0f)),
                             Color(165, 255, 255, 255), Color(5, 255, 255, 255),
                             LinearGradientModeVertical);
    g.FillEllipse(&dome, cx - r * 0.72f, cy - r * 0.90f, r * 1.44f, r * 0.92f);

    g.Restore(st);

    // Crisp rim
    Pen rim(Color(235, 16, 68, 128), std::max(1.3f, r * 0.075f));
    g.DrawPath(&rim, &sphere);
}

void draw_star(Graphics& g, float cx, float cy, float ro, float ri) {
    PointF pts[10];
    constexpr float kPi = 3.14159265f;
    for (int i = 0; i < 10; ++i) {
        float ang = -kPi * 0.5f + i * (kPi / 5.0f);
        float rad = (i % 2 == 0) ? ro : ri;
        pts[i] = PointF(cx + std::cos(ang) * rad, cy + std::sin(ang) * rad);
    }
    // Shadow
    PointF sh_pts[10];
    for (int i = 0; i < 10; ++i) sh_pts[i] = PointF(pts[i].X + 1.2f, pts[i].Y + 1.8f);
    SolidBrush sh(Color(75, 40, 24, 0));
    g.FillPolygon(&sh, sh_pts, 10);

    LinearGradientBrush gold(RectF(cx - ro, cy - ro, ro * 2.0f, ro * 2.0f),
                             Color(255, 255, 236, 118), Color(255, 224, 138, 10),
                             LinearGradientModeVertical);
    g.FillPolygon(&gold, pts, 10);

    // Gloss inner top facets
    SolidBrush hi(Color(115, 255, 255, 230));
    PointF top_tri[] = {pts[0], pts[1], PointF(cx, cy), pts[9]};
    g.FillPolygon(&hi, top_tri, 4);

    Pen pen(Color(235, 152, 86, 6), 1.7f);
    pen.SetLineJoin(LineJoinRound);
    g.DrawPolygon(&pen, pts, 10);
}

// Draw crisp overlay badges onto a 64x64 normalized canvas (used for Revival & Redirect on real CPL icon)
void draw_revival_badge(Graphics& g, float cx, float cy, float r) {
    draw_glossy_orb(g, cx, cy, r,
                    Color(255, 90, 224, 138), Color(255, 14, 136, 68),
                    Color(245, 255, 255, 255));
    Pen ap(Color(255, 255, 255, 255), r * 0.25f);
    ap.SetStartCap(LineCapRound);
    ap.SetEndCap(LineCapRound);
    float ar = r * 0.50f;
    g.DrawArc(&ap, cx - ar, cy - ar, ar * 2.0f, ar * 2.0f, -45.0f, 265.0f);
    // Arrowhead at ~-45 deg
    PointF tip[] = {
        PointF(cx + r * 0.54f, cy - r * 0.22f),
        PointF(cx + r * 0.14f, cy - r * 0.22f),
        PointF(cx + r * 0.42f, cy - r * 0.58f)
    };
    SolidBrush wb(Color(255, 255, 255, 255));
    g.FillPolygon(&wb, tip, 3);
}

void draw_redirect_badge(Graphics& g, float cx, float cy, float r) {
    draw_glossy_orb(g, cx, cy, r,
                    Color(255, 62, 208, 240), Color(255, 12, 112, 168),
                    Color(245, 255, 255, 255));
    Pen ap(Color(255, 255, 255, 255), r * 0.26f);
    ap.SetStartCap(LineCapRound);
    ap.SetEndCap(LineCapRound);
    ap.SetLineJoin(LineJoinRound);
    g.DrawLine(&ap, cx - r * 0.44f, cy, cx + r * 0.34f, cy);
    PointF head[] = {
        PointF(cx + r * 0.04f, cy - r * 0.36f),
        PointF(cx + r * 0.44f, cy),
        PointF(cx + r * 0.04f, cy + r * 0.36f)
    };
    g.DrawLines(&ap, head, 3);
}

// Render every ModIconIndex in pure anti-aliased GDI+ on a normalized 64x64 virtual grid.
void render_vector_glyph_64(Graphics& g, ModIconIndex idx) {
    setup_hq(g);

    switch (idx) {
        case ICON_APPLET_CLASSIC: {
            draw_cpl_board(g, 5.0f, 7.0f, 54.0f, 52.0f);
            break;
        }
        case ICON_APPLET_EXTRA: {
            // Control Panel Revival: CPL board + glossy emerald refresh/unlock badge
            draw_cpl_board(g, 4.0f, 5.0f, 47.0f, 46.0f);
            draw_revival_badge(g, 46.0f, 46.0f, 14.5f);
            break;
        }
        case ICON_APPLET_REDIRECT: {
            // Redirect Settings -> Control Panel: subtle blue gear + CPL board + cyan redirect orb
            float gx = 19.0f, gy = 21.0f;
            SolidBrush gsh(Color(55, 12, 34, 62));
            g.FillEllipse(&gsh, gx - 13.0f, gy - 11.0f, 26.0f, 26.0f);
            Pen tooth(Color(255, 86, 124, 164), 4.8f);
            tooth.SetStartCap(LineCapRound);
            tooth.SetEndCap(LineCapRound);
            constexpr float kPi = 3.14159265f;
            for (int i = 0; i < 8; ++i) {
                float a = i * (kPi / 4.0f);
                g.DrawLine(&tooth,
                           gx + std::cos(a) * 8.0f, gy + std::sin(a) * 8.0f,
                           gx + std::cos(a) * 13.5f, gy + std::sin(a) * 13.5f);
            }
            LinearGradientBrush gbr(RectF(gx - 11.0f, gy - 11.0f, 22.0f, 22.0f),
                                    Color(255, 164, 198, 232), Color(255, 72, 108, 148),
                                    LinearGradientModeVertical);
            g.FillEllipse(&gbr, gx - 10.5f, gy - 10.5f, 21.0f, 21.0f);
            SolidBrush hole(Color(255, 240, 247, 253));
            g.FillEllipse(&hole, gx - 4.5f, gy - 4.5f, 9.0f, 9.0f);
            Pen gpen(Color(220, 44, 72, 106), 1.5f);
            g.DrawEllipse(&gpen, gx - 4.5f, gy - 4.5f, 9.0f, 9.0f);

            // Classic CPL board in front right
            draw_cpl_board(g, 19.0f, 16.0f, 41.0f, 40.0f);
            // Glossy teal arrow badge bridging left -> right
            draw_redirect_badge(g, 22.0f, 45.0f, 13.5f);
            break;
        }
        case ICON_STATUS_OK: {
            draw_glossy_orb(g, 32.0f, 32.0f, 26.0f,
                            Color(255, 92, 226, 134), Color(255, 16, 136, 66),
                            Color(240, 12, 92, 46));
            Pen sh(Color(90, 6, 60, 28), 6.2f);
            sh.SetStartCap(LineCapRound); sh.SetEndCap(LineCapRound); sh.SetLineJoin(LineJoinRound);
            PointF sp[] = {PointF(19.0f, 34.5f), PointF(28.5f, 44.0f), PointF(46.0f, 23.5f)};
            g.DrawLines(&sh, sp, 3);
            Pen ck(Color(255, 255, 255, 255), 5.8f);
            ck.SetStartCap(LineCapRound); ck.SetEndCap(LineCapRound); ck.SetLineJoin(LineJoinRound);
            PointF cp[] = {PointF(19.0f, 33.0f), PointF(28.5f, 42.5f), PointF(46.0f, 22.0f)};
            g.DrawLines(&ck, cp, 3);
            break;
        }
        case ICON_STATUS_DISABLED: {
            draw_glossy_orb(g, 32.0f, 32.0f, 26.0f,
                            Color(255, 218, 228, 238), Color(255, 118, 134, 150),
                            Color(240, 82, 96, 112));
            SolidBrush wb(Color(255, 255, 255, 255));
            GraphicsPath p1, p2;
            add_round_rect(p1, 21.0f, 19.0f, 7.5f, 26.0f, 3.0f);
            add_round_rect(p2, 35.5f, 19.0f, 7.5f, 26.0f, 3.0f);
            g.FillPath(&wb, &p1);
            g.FillPath(&wb, &p2);
            break;
        }
        case ICON_STATUS_UPDATE: {
            draw_glossy_orb(g, 32.0f, 32.0f, 26.0f,
                            Color(255, 92, 198, 255), Color(255, 14, 106, 192),
                            Color(240, 10, 74, 140));
            Pen ap(Color(255, 255, 255, 255), 5.6f);
            ap.SetStartCap(LineCapRound); ap.SetEndCap(LineCapRound); ap.SetLineJoin(LineJoinRound);
            g.DrawLine(&ap, 32.0f, 45.0f, 32.0f, 21.0f);
            PointF hd[] = {PointF(20.0f, 31.5f), PointF(32.0f, 19.5f), PointF(44.0f, 31.5f)};
            g.DrawLines(&ap, hd, 3);
            break;
        }
        case ICON_STATUS_WARN: {
            // Soft shadow
            PointF sh[] = {PointF(32.0f, 10.0f), PointF(58.0f, 56.0f), PointF(6.0f, 56.0f)};
            Pen shp(Color(65, 50, 30, 0), 7.5f);
            shp.SetLineJoin(LineJoinRound);
            g.DrawPolygon(&shp, sh, 3);

            GraphicsPath tri;
            tri.AddLine(32.0f, 9.0f, 56.0f, 53.0f);
            tri.AddLine(56.0f, 53.0f, 8.0f, 53.0f);
            tri.CloseFigure();

            Pen outer(Color(245, 162, 92, 4), 7.0f);
            outer.SetLineJoin(LineJoinRound);
            g.DrawPath(&outer, &tri);

            LinearGradientBrush fill(RectF(6.0f, 6.0f, 52.0f, 50.0f),
                                     Color(255, 255, 232, 108), Color(255, 232, 148, 12),
                                     LinearGradientModeVertical);
            g.FillPath(&fill, &tri);
            Pen inner_hi(Color(150, 255, 250, 210), 2.2f);
            inner_hi.SetLineJoin(LineJoinRound);
            g.DrawPath(&inner_hi, &tri);

            // Exclamation bar + dot
            SolidBrush dark(Color(255, 58, 36, 4));
            GraphicsPath bar;
            add_round_rect(bar, 28.8f, 22.0f, 6.4f, 17.5f, 3.0f);
            g.FillPath(&dark, &bar);
            g.FillEllipse(&dark, 28.5f, 43.2f, 7.0f, 7.0f);
            break;
        }
        case ICON_STATUS_ERR: {
            draw_glossy_orb(g, 32.0f, 32.0f, 26.0f,
                            Color(255, 255, 118, 126), Color(255, 178, 22, 34),
                            Color(240, 122, 14, 24));
            Pen xp(Color(255, 255, 255, 255), 5.8f);
            xp.SetStartCap(LineCapRound); xp.SetEndCap(LineCapRound);
            g.DrawLine(&xp, 21.0f, 21.0f, 43.0f, 43.0f);
            g.DrawLine(&xp, 43.0f, 21.0f, 21.0f, 43.0f);
            break;
        }
        case ICON_UAC_SHIELD: {
            draw_uac_shield_shape(g, 9.0f, 4.0f, 46.0f, 56.0f);
            break;
        }
        case ICON_MOD_DISPLAY: {
            // Ground shadow
            SolidBrush sh(Color(58, 12, 34, 62));
            g.FillEllipse(&sh, 14.0f, 53.0f, 36.0f, 7.0f);

            // Brushed silver stand neck & oval base
            LinearGradientBrush st_br(RectF(17.0f, 43.0f, 30.0f, 14.0f),
                                      Color(255, 212, 224, 236), Color(255, 108, 128, 148),
                                      LinearGradientModeVertical);
            g.FillRectangle(&st_br, 26.5f, 44.0f, 11.0f, 9.0f);
            GraphicsPath base;
            add_round_rect(base, 17.0f, 51.0f, 30.0f, 5.5f, 2.7f);
            g.FillPath(&st_br, &base);
            Pen st_pen(Color(220, 68, 86, 106), 1.4f);
            g.DrawPath(&st_pen, &base);

            // Glossy dark-slate widescreen bezel
            GraphicsPath bezel;
            add_round_rect(bezel, 4.0f, 9.0f, 56.0f, 38.0f, 4.5f);
            LinearGradientBrush bz_br(RectF(4.0f, 9.0f, 56.0f, 38.0f),
                                      Color(255, 92, 118, 146), Color(255, 32, 48, 68),
                                      LinearGradientModeVertical);
            g.FillPath(&bz_br, &bezel);
            Pen bz_pen(Color(240, 22, 34, 50), 1.6f);
            g.DrawPath(&bz_pen, &bezel);

            // Windows 7 Aurora sapphire-to-cyan screen
            GraphicsPath scr;
            add_round_rect(scr, 8.0f, 13.0f, 48.0f, 30.0f, 2.0f);
            LinearGradientBrush sc_br(RectF(8.0f, 13.0f, 48.0f, 30.0f),
                                      Color(255, 38, 172, 242), Color(255, 10, 74, 152),
                                      LinearGradientModeForwardDiagonal);
            g.FillPath(&sc_br, &scr);

            auto st = g.Save();
            g.SetClip(&scr);
            // Soft cyan aurora wave
            SolidBrush aur(Color(90, 126, 242, 255));
            g.FillEllipse(&aur, 22.0f, 22.0f, 42.0f, 24.0f);
            // Diagonal resize double-arrow representing DPI/resolution scaling
            Pen arr(Color(235, 255, 255, 255), 2.5f);
            arr.SetStartCap(LineCapRound); arr.SetEndCap(LineCapRound); arr.SetLineJoin(LineJoinRound);
            g.DrawLine(&arr, 19.0f, 35.0f, 45.0f, 20.0f);
            PointF a1[] = {PointF(37.5f, 19.2f), PointF(45.5f, 19.8f), PointF(42.5f, 27.0f)};
            PointF a2[] = {PointF(26.5f, 35.8f), PointF(18.5f, 35.2f), PointF(21.5f, 28.0f)};
            g.DrawLines(&arr, a1, 3);
            g.DrawLines(&arr, a2, 3);
            // Glass reflection
            PointF glp[] = {PointF(8.0f, 13.0f), PointF(38.0f, 13.0f), PointF(18.0f, 43.0f), PointF(8.0f, 43.0f)};
            SolidBrush gl(Color(52, 255, 255, 255));
            g.FillPolygon(&gl, glp, 4);
            g.Restore(st);

            // Power LED dot
            SolidBrush led(Color(255, 86, 232, 164));
            g.FillEllipse(&led, 30.3f, 44.1f, 3.4f, 2.2f);
            break;
        }
        case ICON_MOD_PERF: {
            // Iconic Windows 7 Performance Information & Tools speedometer gauge
            float cx = 32.0f, cy = 32.0f, r = 26.0f;
            SolidBrush sh(Color(65, 10, 28, 48));
            g.FillEllipse(&sh, cx - r * 0.9f, cy + r * 0.65f, r * 1.8f, r * 0.45f);

            // Brushed chrome/blue bezel
            LinearGradientBrush rim(RectF(cx - r, cy - r, r * 2.0f, r * 2.0f),
                                    Color(255, 224, 238, 252), Color(255, 58, 96, 138),
                                    LinearGradientModeForwardDiagonal);
            g.FillEllipse(&rim, cx - r, cy - r, r * 2.0f, r * 2.0f);
            Pen op(Color(235, 24, 56, 94), 1.8f);
            g.DrawEllipse(&op, cx - r, cy - r, r * 2.0f, r * 2.0f);

            // Crisp ivory-ice dial face
            float dr = r * 0.80f;
            LinearGradientBrush dial(RectF(cx - dr, cy - dr, dr * 2.0f, dr * 2.0f),
                                     Color(255, 252, 254, 255), Color(255, 206, 228, 246),
                                     LinearGradientModeVertical);
            g.FillEllipse(&dial, cx - dr, cy - dr, dr * 2.0f, dr * 2.0f);

            // Colored gauge arc: emerald -> azure -> warm amber -> ruby
            float ar = dr * 0.78f;
            Pen arc_g(Color(255, 34, 184, 96), 4.4f); arc_g.SetStartCap(LineCapRound);
            Pen arc_b(Color(255, 24, 152, 224), 4.4f);
            Pen arc_y(Color(255, 244, 174, 24), 4.4f);
            Pen arc_r(Color(255, 220, 56, 56), 4.4f); arc_r.SetEndCap(LineCapRound);
            g.DrawArc(&arc_g, cx - ar, cy - ar, ar * 2.0f, ar * 2.0f, 145.0f, 75.0f);
            g.DrawArc(&arc_b, cx - ar, cy - ar, ar * 2.0f, ar * 2.0f, 220.0f, 68.0f);
            g.DrawArc(&arc_y, cx - ar, cy - ar, ar * 2.0f, ar * 2.0f, 288.0f, 52.0f);
            g.DrawArc(&arc_r, cx - ar, cy - ar, ar * 2.0f, ar * 2.0f, 340.0f, 55.0f);

            // Tick marks
            Pen tick(Color(180, 50, 74, 102), 1.6f);
            constexpr float kPi = 3.14159265f;
            for (int i = 0; i <= 6; ++i) {
                float deg = 145.0f + i * (250.0f / 6.0f);
                float rad = deg * kPi / 180.0f;
                g.DrawLine(&tick,
                           cx + std::cos(rad) * (ar - 5.2f), cy + std::sin(rad) * (ar - 5.2f),
                           cx + std::cos(rad) * (ar - 1.8f), cy + std::sin(rad) * (ar - 1.8f));
            }

            // Sharp azure/crimson needle pointing toward high score (~-28 deg)
            PointF ndl[] = {
                PointF(cx - 2.6f, cy + 2.8f),
                PointF(cx + 14.5f, cy - 11.2f),
                PointF(cx + 2.6f, cy + 3.6f)
            };
            SolidBrush nb(Color(255, 18, 108, 198));
            g.FillPolygon(&nb, ndl, 3);
            Pen np(Color(255, 10, 62, 128), 1.0f);
            g.DrawPolygon(&np, ndl, 3);

            // Metallic center hub cap
            SolidBrush hub(Color(255, 36, 72, 114));
            g.FillEllipse(&hub, cx - 4.4f, cy - 4.4f, 8.8f, 8.8f);
            SolidBrush hub_hi(Color(220, 196, 228, 255));
            g.FillEllipse(&hub_hi, cx - 2.2f, cy - 2.5f, 3.6f, 3.6f);

            // Glossy mini WEI blue chip at bottom
            GraphicsPath chip;
            add_round_rect(chip, cx - 9.0f, cy + 10.5f, 18.0f, 7.0f, 2.5f);
            LinearGradientBrush ch_br(RectF(cx - 9.0f, cy + 10.5f, 18.0f, 7.0f),
                                      Color(255, 42, 152, 232), Color(255, 12, 86, 166),
                                      LinearGradientModeVertical);
            g.FillPath(&ch_br, &chip);
            SolidBrush ch_dot(Color(235, 255, 255, 255));
            g.FillRectangle(&ch_dot, cx - 5.2f, cy + 13.0f, 10.4f, 2.0f);

            // Top glass dome
            LinearGradientBrush dome(RectF(cx - dr, cy - dr, dr * 2.0f, dr * 1.1f),
                                     Color(125, 255, 255, 255), Color(0, 255, 255, 255),
                                     LinearGradientModeVertical);
            g.FillEllipse(&dome, cx - dr * 0.85f, cy - dr * 0.92f, dr * 1.7f, dr * 0.95f);
            break;
        }
        case ICON_MOD_UPDATE: {
            // Windows Update: glossy azure/emerald globe with swirling Aero refresh arrows
            draw_glossy_orb(g, 32.0f, 32.0f, 25.0f,
                            Color(255, 64, 192, 252), Color(255, 12, 102, 196),
                            Color(235, 10, 68, 134));
            // Top emerald arc
            Pen p1(Color(255, 255, 255, 255), 5.0f);
            p1.SetStartCap(LineCapRound); p1.SetEndCap(LineCapRound);
            g.DrawArc(&p1, 16.5f, 16.5f, 31.0f, 31.0f, 195.0f, 130.0f);
            PointF h1[] = {PointF(48.5f, 26.5f), PointF(37.5f, 25.5f), PointF(45.5f, 16.0f)};
            SolidBrush wb(Color(255, 255, 255, 255));
            g.FillPolygon(&wb, h1, 3);

            // Bottom emerald-mint arc
            Pen p2(Color(255, 152, 255, 188), 5.0f);
            p2.SetStartCap(LineCapRound); p2.SetEndCap(LineCapRound);
            g.DrawArc(&p2, 16.5f, 16.5f, 31.0f, 31.0f, 15.0f, 130.0f);
            PointF h2[] = {PointF(15.5f, 37.5f), PointF(26.5f, 38.5f), PointF(18.5f, 48.0f)};
            SolidBrush eb(Color(255, 152, 255, 188));
            g.FillPolygon(&eb, h2, 3);
            break;
        }
        case ICON_MOD_REGION: {
            // Region & Language: glossy Earth globe + crisp analog clock overlay
            draw_globe(g, 27.0f, 27.0f, 21.5f);

            // Overlapping white/chrome analog clock in lower-right
            float cx = 44.5f, cy = 44.5f, cr = 14.5f;
            SolidBrush sh(Color(75, 10, 26, 48));
            g.FillEllipse(&sh, cx - cr + 1.0f, cy - cr + 1.8f, cr * 2.0f, cr * 2.0f);
            LinearGradientBrush rim(RectF(cx - cr, cy - cr, cr * 2.0f, cr * 2.0f),
                                    Color(255, 232, 242, 252), Color(255, 76, 108, 142),
                                    LinearGradientModeForwardDiagonal);
            g.FillEllipse(&rim, cx - cr, cy - cr, cr * 2.0f, cr * 2.0f);
            SolidBrush face(Color(255, 252, 254, 255));
            g.FillEllipse(&face, cx - cr * 0.78f, cy - cr * 0.78f, cr * 1.56f, cr * 1.56f);
            Pen cp(Color(235, 32, 62, 98), 1.5f);
            g.DrawEllipse(&cp, cx - cr, cy - cr, cr * 2.0f, cr * 2.0f);
            Pen hand(Color(255, 24, 58, 98), 2.3f);
            hand.SetStartCap(LineCapRound); hand.SetEndCap(LineCapRound);
            g.DrawLine(&hand, cx, cy, cx, cy - cr * 0.50f);
            g.DrawLine(&hand, cx, cy, cx + cr * 0.42f, cy + cr * 0.14f);
            SolidBrush dot(Color(255, 18, 120, 200));
            g.FillEllipse(&dot, cx - 2.0f, cy - 2.0f, 4.0f, 4.0f);
            break;
        }
        case ICON_MOD_USER: {
            // Classic Windows 7 User Account framed glossy portrait
            GraphicsPath card;
            add_round_rect(card, 7.0f, 6.0f, 50.0f, 52.0f, 7.0f);
            SolidBrush sh(Color(55, 10, 30, 56));
            GraphicsPath card_sh;
            add_round_rect(card_sh, 8.5f, 8.5f, 50.0f, 52.0f, 7.0f);
            g.FillPath(&sh, &card_sh);

            LinearGradientBrush bg(RectF(7.0f, 6.0f, 50.0f, 52.0f),
                                   Color(255, 232, 245, 255), Color(255, 174, 214, 246),
                                   LinearGradientModeVertical);
            g.FillPath(&bg, &card);

            auto st = g.Save();
            g.SetClip(&card);
            // Soft shoulder silhouette
            GraphicsPath body;
            body.AddEllipse(11.0f, 36.0f, 42.0f, 34.0f);
            LinearGradientBrush bbr(RectF(11.0f, 36.0f, 42.0f, 26.0f),
                                    Color(255, 58, 174, 244), Color(255, 12, 92, 178),
                                    LinearGradientModeVertical);
            g.FillPath(&bbr, &body);
            Pen bp(Color(220, 12, 66, 130), 1.6f);
            g.DrawPath(&bp, &body);

            // Glossy head orb
            draw_glossy_orb(g, 32.0f, 24.5f, 11.2f,
                            Color(255, 96, 198, 255), Color(255, 18, 108, 196),
                            Color(220, 14, 72, 138));
            // Subtle white shirt collar chevron
            SolidBrush col(Color(225, 240, 249, 255));
            PointF cp[] = {PointF(25.5f, 38.0f), PointF(32.0f, 46.5f), PointF(38.5f, 38.0f)};
            g.FillPolygon(&col, cp, 3);
            g.Restore(st);

            // Frosted Aero border
            Pen frame_in(Color(210, 255, 255, 255), 2.4f);
            g.DrawPath(&frame_in, &card);
            Pen frame_out(Color(220, 48, 104, 158), 1.6f);
            g.DrawPath(&frame_out, &card);
            break;
        }
        case ICON_MOD_HOMEGROUP: {
            // Cozy Windows 7 HomeGroup house + connected teal bottom bar
            SolidBrush sh(Color(55, 12, 32, 56));
            g.FillEllipse(&sh, 10.0f, 51.0f, 44.0f, 8.0f);

            // House wall body
            GraphicsPath wall;
            add_round_rect(wall, 13.0f, 28.0f, 38.0f, 25.0f, 3.0f);
            LinearGradientBrush wbr(RectF(13.0f, 28.0f, 38.0f, 25.0f),
                                    Color(255, 255, 250, 236), Color(255, 224, 214, 190),
                                    LinearGradientModeVertical);
            g.FillPath(&wbr, &wall);
            Pen wpen(Color(225, 122, 108, 86), 1.5f);
            g.DrawPath(&wpen, &wall);

            // Chimney
            SolidBrush chm(Color(255, 76, 118, 162));
            g.FillRectangle(&chm, 41.0f, 12.0f, 7.0f, 14.0f);

            // Warm glowing front door & window panes
            GraphicsPath door;
            add_top_round_rect(door, 27.0f, 37.5f, 10.0f, 15.5f, 2.0f);
            LinearGradientBrush dbr(RectF(27.0f, 37.5f, 10.0f, 15.5f),
                                    Color(255, 214, 148, 72), Color(255, 148, 86, 28),
                                    LinearGradientModeVertical);
            g.FillPath(&dbr, &door);
            SolidBrush win_glow(Color(255, 255, 224, 110));
            Pen win_pen(Color(220, 74, 110, 148), 1.3f);
            g.FillRectangle(&win_glow, 17.5f, 36.5f, 6.8f, 6.8f);
            g.DrawRectangle(&win_pen, 17.5f, 36.5f, 6.8f, 6.8f);
            g.FillRectangle(&win_glow, 39.7f, 36.5f, 6.8f, 6.8f);
            g.DrawRectangle(&win_pen, 39.7f, 36.5f, 6.8f, 6.8f);

            // Sloped glossy blue-slate roof
            PointF roof[] = {PointF(32.0f, 8.0f), PointF(57.5f, 30.0f), PointF(51.5f, 32.5f),
                             PointF(32.0f, 15.5f), PointF(12.5f, 32.5f), PointF(6.5f, 30.0f)};
            LinearGradientBrush rbr(RectF(6.0f, 8.0f, 52.0f, 26.0f),
                                    Color(255, 68, 164, 232), Color(255, 20, 88, 158),
                                    LinearGradientModeVertical);
            g.FillPolygon(&rbr, roof, 6);
            Pen rpen(Color(235, 14, 62, 116), 1.6f);
            rpen.SetLineJoin(LineJoinRound);
            g.DrawPolygon(&rpen, roof, 6);

            // Connected teal network cable line & center node at bottom
            Pen net(Color(255, 24, 168, 142), 2.8f);
            g.DrawLine(&net, 10.0f, 56.5f, 54.0f, 56.5f);
            SolidBrush node(Color(255, 38, 196, 166));
            g.FillEllipse(&node, 27.5f, 52.0f, 9.0f, 9.0f);
            Pen np(Color(240, 255, 255, 255), 1.3f);
            g.DrawEllipse(&np, 27.5f, 52.0f, 9.0f, 9.0f);
            break;
        }
        case ICON_MOD_FAMILY: {
            // Golden protective backdrop shield + warm parent & child silhouettes
            GraphicsPath sh_bg;
            add_uac_shield_path(sh_bg, 10.0f, 4.0f, 44.0f, 55.0f);
            LinearGradientBrush sbr(RectF(10.0f, 4.0f, 44.0f, 55.0f),
                                    Color(255, 255, 236, 136), Color(255, 232, 160, 28),
                                    LinearGradientModeVertical);
            g.FillPath(&sbr, &sh_bg);
            Pen spen(Color(230, 164, 102, 12), 2.0f);
            g.DrawPath(&spen, &sh_bg);

            // Inner white/cream sheen
            GraphicsPath sh_in;
            add_uac_shield_path(sh_in, 14.0f, 8.0f, 36.0f, 46.5f);
            LinearGradientBrush ibr(RectF(14.0f, 8.0f, 36.0f, 46.5f),
                                    Color(255, 255, 252, 236), Color(255, 248, 224, 152),
                                    LinearGradientModeVertical);
            g.FillPath(&ibr, &sh_in);

            auto st = g.Save();
            g.SetClip(&sh_in);
            // Adult (blue)
            LinearGradientBrush ab(RectF(16.0f, 16.0f, 20.0f, 34.0f),
                                   Color(255, 42, 154, 232), Color(255, 14, 86, 162),
                                   LinearGradientModeVertical);
            g.FillEllipse(&ab, 20.0f, 16.5f, 11.5f, 11.5f);
            GraphicsPath ator;
            add_top_round_rect(ator, 16.5f, 30.0f, 18.5f, 24.0f, 8.5f);
            g.FillPath(&ab, &ator);

            // Child (emerald teal)
            LinearGradientBrush cb(RectF(31.0f, 24.0f, 18.0f, 28.0f),
                                   Color(255, 58, 204, 134), Color(255, 18, 126, 74),
                                   LinearGradientModeVertical);
            g.FillEllipse(&cb, 34.5f, 25.0f, 9.5f, 9.5f);
            GraphicsPath ctor;
            add_top_round_rect(ctor, 31.5f, 36.0f, 15.5f, 20.0f, 7.0f);
            g.FillPath(&cb, &ctor);
            g.Restore(st);
            break;
        }
        case ICON_MOD_LANGUAGE: {
            // Dual overlapping glossy Windows 7 Aero character tiles ("A" + calligraphic glyph)
            GraphicsPath back_tile;
            add_round_rect(back_tile, 22.0f, 8.0f, 35.0f, 35.0f, 6.0f);
            LinearGradientBrush bbr(RectF(22.0f, 8.0f, 35.0f, 35.0f),
                                    Color(255, 76, 198, 212), Color(255, 14, 122, 146),
                                    LinearGradientModeVertical);
            g.FillPath(&bbr, &back_tile);
            Pen bp(Color(235, 10, 82, 102), 1.6f);
            g.DrawPath(&bp, &back_tile);
            // Stylized "文" strokes on back tile
            Pen wp(Color(255, 255, 255, 255), 2.8f);
            wp.SetStartCap(LineCapRound); wp.SetEndCap(LineCapRound);
            g.DrawLine(&wp, 41.0f, 15.0f, 41.0f, 18.5f);
            g.DrawLine(&wp, 33.0f, 19.5f, 49.5f, 19.5f);
            g.DrawLine(&wp, 45.5f, 20.0f, 36.0f, 32.5f);
            g.DrawLine(&wp, 36.8f, 23.0f, 48.0f, 33.5f);

            // Drop shadow under front tile
            SolidBrush sh(Color(70, 10, 26, 48));
            GraphicsPath shp;
            add_round_rect(shp, 8.5f, 23.0f, 35.0f, 35.0f, 6.0f);
            g.FillPath(&sh, &shp);

            // Front royal-azure "A" tile
            GraphicsPath front_tile;
            add_round_rect(front_tile, 6.0f, 20.0f, 35.0f, 35.0f, 6.0f);
            LinearGradientBrush fbr(RectF(6.0f, 20.0f, 35.0f, 35.0f),
                                    Color(255, 74, 176, 250), Color(255, 16, 92, 186),
                                    LinearGradientModeVertical);
            g.FillPath(&fbr, &front_tile);
            // Gloss top strip
            GraphicsPath gl;
            add_top_round_rect(gl, 7.5f, 21.5f, 32.0f, 14.0f, 5.0f);
            SolidBrush glb(Color(65, 255, 255, 255));
            g.FillPath(&glb, &gl);
            Pen fp(Color(240, 14, 62, 128), 1.6f);
            g.DrawPath(&fp, &front_tile);

            // Crisp vector capital "A"
            Pen ap(Color(255, 255, 255, 255), 3.6f);
            ap.SetStartCap(LineCapRound); ap.SetEndCap(LineCapRound); ap.SetLineJoin(LineJoinRound);
            PointF a_pts[] = {PointF(15.0f, 47.0f), PointF(23.5f, 27.5f), PointF(32.0f, 47.0f)};
            g.DrawLines(&ap, a_pts, 3);
            g.DrawLine(&ap, 18.2f, 40.5f, 28.8f, 40.5f);
            break;
        }
        case ICON_MOD_LOCATION: {
            // Crisp tilted folded map base + vibrant glossy crimson GPS teardrop pin
            PointF map_sh[] = {PointF(7.0f, 46.0f), PointF(24.0f, 36.0f), PointF(41.0f, 41.0f),
                               PointF(58.0f, 35.0f), PointF(56.0f, 53.0f), PointF(40.0f, 58.0f),
                               PointF(22.0f, 54.0f), PointF(6.0f, 59.0f)};
            SolidBrush msh(Color(50, 12, 30, 52));
            g.FillPolygon(&msh, map_sh, 8);

            PointF map_p[] = {PointF(6.0f, 43.0f), PointF(23.0f, 33.5f), PointF(40.0f, 38.5f),
                              PointF(57.5f, 32.5f), PointF(55.0f, 50.5f), PointF(39.0f, 56.0f),
                              PointF(21.5f, 51.0f), PointF(5.5f, 56.5f)};
            LinearGradientBrush mbr(RectF(5.0f, 32.0f, 53.0f, 25.0f),
                                    Color(255, 232, 246, 224), Color(255, 178, 218, 198),
                                    LinearGradientModeHorizontal);
            g.FillPolygon(&mbr, map_p, 8);
            Pen road(Color(210, 62, 162, 230), 2.8f);
            g.DrawLine(&road, 9.0f, 51.0f, 53.5f, 38.0f);
            Pen mpen(Color(210, 66, 118, 98), 1.5f);
            mpen.SetLineJoin(LineJoinRound);
            g.DrawPolygon(&mpen, map_p, 8);

            // Pin shadow on map
            SolidBrush psh(Color(95, 20, 40, 30));
            g.FillEllipse(&psh, 24.0f, 43.0f, 16.0f, 6.0f);

            // Glossy crimson-coral teardrop pin
            float cx = 32.0f, cy = 22.0f, pr = 14.5f;
            GraphicsPath pin;
            pin.AddArc(cx - pr, cy - pr, pr * 2.0f, pr * 2.0f, 145.0f, 250.0f);
            pin.AddBezier(
                PointF(cx + pr * 0.82f, cy + pr * 0.57f),
                PointF(cx + pr * 0.45f, cy + pr * 1.18f),
                PointF(cx + 2.5f, 43.5f),
                PointF(cx, 46.5f));
            pin.AddBezier(
                PointF(cx, 46.5f),
                PointF(cx - 2.5f, 43.5f),
                PointF(cx - pr * 0.45f, cy + pr * 1.18f),
                PointF(cx - pr * 0.82f, cy + pr * 0.57f));
            pin.CloseFigure();

            LinearGradientBrush pbr(RectF(cx - pr, cy - pr, pr * 2.0f, 42.0f),
                                    Color(255, 255, 104, 98), Color(255, 186, 24, 38),
                                    LinearGradientModeVertical);
            g.FillPath(&pbr, &pin);
            Pen ppen(Color(235, 126, 14, 24), 1.6f);
            g.DrawPath(&ppen, &pin);

            // Glossy highlight dot inside pin
            SolidBrush hole(Color(255, 255, 250, 250));
            g.FillEllipse(&hole, cx - 5.8f, cy - 5.8f, 11.6f, 11.6f);
            Pen hpen(Color(150, 166, 26, 36), 1.2f);
            g.DrawEllipse(&hpen, cx - 5.8f, cy - 5.8f, 11.6f, 11.6f);
            break;
        }
        case ICON_MOD_BIOMETRIC: {
            // Emerald-teal glossy security fingerprint scanner pill
            GraphicsPath pill;
            add_round_rect(pill, 11.0f, 5.0f, 42.0f, 54.0f, 20.0f);
            SolidBrush sh(Color(55, 8, 36, 36));
            GraphicsPath psh;
            add_round_rect(psh, 12.5f, 7.5f, 42.0f, 54.0f, 20.0f);
            g.FillPath(&sh, &psh);

            LinearGradientBrush bg(RectF(11.0f, 5.0f, 42.0f, 54.0f),
                                   Color(255, 42, 194, 178), Color(255, 10, 104, 118),
                                   LinearGradientModeVertical);
            g.FillPath(&bg, &pill);

            auto st = g.Save();
            g.SetClip(&pill);
            // Concentric anti-aliased fingerprint ridge arcs
            Pen ridge(Color(238, 224, 255, 252), 2.6f);
            ridge.SetStartCap(LineCapRound); ridge.SetEndCap(LineCapRound);
            g.DrawArc(&ridge, 16.5f, 13.0f, 31.0f, 38.0f, 200.0f, 140.0f);
            g.DrawArc(&ridge, 16.5f, 13.0f, 31.0f, 38.0f, 15.0f, 125.0f);
            g.DrawArc(&ridge, 21.0f, 18.0f, 22.0f, 28.0f, 175.0f, 210.0f);
            g.DrawArc(&ridge, 21.0f, 18.0f, 22.0f, 28.0f, 55.0f, 95.0f);
            g.DrawArc(&ridge, 25.5f, 23.0f, 13.0f, 18.0f, 185.0f, 270.0f);
            g.DrawLine(&ridge, 32.0f, 29.0f, 32.0f, 40.0f);

            // Subtle cyan horizontal laser scan glow
            LinearGradientBrush scan(RectF(11.0f, 29.0f, 42.0f, 8.0f),
                                     Color(12, 170, 255, 245), Color(115, 210, 255, 250),
                                     LinearGradientModeVertical);
            g.FillRectangle(&scan, 11.0f, 29.0f, 42.0f, 6.0f);
            Pen sline(Color(220, 255, 255, 255), 1.4f);
            g.DrawLine(&sline, 12.0f, 34.5f, 52.0f, 34.5f);

            // Top dome reflection
            LinearGradientBrush dome(RectF(12.0f, 6.0f, 40.0f, 22.0f),
                                     Color(115, 255, 255, 255), Color(0, 255, 255, 255),
                                     LinearGradientModeVertical);
            g.FillEllipse(&dome, 14.0f, 5.0f, 36.0f, 20.0f);
            g.Restore(st);

            Pen rim(Color(235, 8, 72, 86), 1.8f);
            g.DrawPath(&rim, &pill);
            break;
        }
        case ICON_MOD_DEFAULTS: {
            // Classic Windows 7 application window + bold golden 5-point Aero star
            GraphicsPath win;
            add_round_rect(win, 5.0f, 8.0f, 46.0f, 38.0f, 5.0f);
            SolidBrush sh(Color(55, 12, 32, 56));
            GraphicsPath wsh;
            add_round_rect(wsh, 7.0f, 10.5f, 46.0f, 38.0f, 5.0f);
            g.FillPath(&sh, &wsh);

            LinearGradientBrush wbr(RectF(5.0f, 8.0f, 46.0f, 38.0f),
                                    Color(255, 248, 252, 255), Color(255, 212, 229, 246),
                                    LinearGradientModeVertical);
            g.FillPath(&wbr, &win);
            GraphicsPath bar;
            add_top_round_rect(bar, 5.0f, 8.0f, 46.0f, 11.5f, 5.0f);
            LinearGradientBrush tbr(RectF(5.0f, 8.0f, 46.0f, 11.5f),
                                    Color(255, 86, 178, 242), Color(255, 24, 108, 184),
                                    LinearGradientModeVertical);
            g.FillPath(&tbr, &bar);
            Pen wp(Color(230, 26, 86, 148), 1.6f);
            g.DrawPath(&wp, &win);

            // Subtle checklist lines inside window
            SolidBrush ln(Color(165, 116, 152, 188));
            g.FillRectangle(&ln, 12.0f, 26.0f, 18.0f, 2.8f);
            g.FillRectangle(&ln, 12.0f, 33.0f, 14.0f, 2.8f);

            // Golden Aero star pinned on bottom-right
            draw_star(g, 41.0f, 41.0f, 18.5f, 8.0f);
            break;
        }
        case ICON_MOD_PLEASEWAIT: {
            // Classic Windows 7 Aurora teal/cerulean welcome backdrop + frosted "Please wait" pill & spinner
            GraphicsPath bg;
            add_round_rect(bg, 4.0f, 9.0f, 56.0f, 46.0f, 7.0f);
            LinearGradientBrush bbr(RectF(4.0f, 9.0f, 56.0f, 46.0f),
                                    Color(255, 18, 128, 178), Color(255, 8, 62, 116),
                                    LinearGradientModeForwardDiagonal);
            g.FillPath(&bbr, &bg);

            auto st = g.Save();
            g.SetClip(&bg);
            SolidBrush ray1(Color(70, 96, 232, 212));
            g.FillEllipse(&ray1, -12.0f, 28.0f, 54.0f, 34.0f);
            SolidBrush ray2(Color(55, 146, 224, 255));
            g.FillEllipse(&ray2, 24.0f, -4.0f, 46.0f, 28.0f);
            g.Restore(st);

            Pen bp(Color(235, 8, 48, 92), 1.7f);
            g.DrawPath(&bp, &bg);

            // Centered classic Win7 compact translucent box
            GraphicsPath box;
            add_round_rect(box, 12.0f, 22.0f, 40.0f, 20.0f, 4.5f);
            LinearGradientBrush xbr(RectF(12.0f, 22.0f, 40.0f, 20.0f),
                                    Color(240, 248, 253, 255), Color(230, 214, 234, 248),
                                    LinearGradientModeVertical);
            g.FillPath(&xbr, &box);
            Pen xp(Color(220, 255, 255, 255), 1.4f);
            g.DrawPath(&xp, &box);

            // Aero spinning cyan ring on left + text line strokes on right
            Pen ring_bg(Color(75, 42, 142, 212), 2.8f);
            g.DrawEllipse(&ring_bg, 17.5f, 26.5f, 11.0f, 11.0f);
            Pen ring_fg(Color(255, 22, 146, 226), 2.9f);
            ring_fg.SetStartCap(LineCapRound); ring_fg.SetEndCap(LineCapRound);
            g.DrawArc(&ring_fg, 17.5f, 26.5f, 11.0f, 11.0f, -60.0f, 220.0f);

            SolidBrush txt1(Color(215, 28, 78, 126));
            SolidBrush txt2(Color(150, 74, 114, 152));
            g.FillRectangle(&txt1, 32.5f, 28.5f, 14.0f, 2.8f);
            g.FillRectangle(&txt2, 32.5f, 33.8f, 10.0f, 2.3f);
            break;
        }
        case ICON_MOD_TASKBAR_PROPS: {
            // Classic Windows 7 Taskbar & Start Menu Properties fallback glyph (Start panel + Aero bar + Start orb)
            GraphicsPath menu;
            add_round_rect(menu, 9.0f, 7.0f, 32.0f, 39.0f, 4.0f);
            LinearGradientBrush mbr(RectF(9.0f, 7.0f, 32.0f, 39.0f),
                                    Color(245, 210, 218, 226), Color(245, 138, 148, 158),
                                    LinearGradientModeHorizontal);
            g.FillPath(&mbr, &menu);
            SolidBrush left_col(Color(255, 250, 252, 255));
            g.FillRectangle(&left_col, 11.5f, 10.0f, 17.0f, 33.0f);
            Pen mp(Color(230, 86, 96, 108), 1.5f);
            g.DrawPath(&mp, &menu);

            // Subtle taskbar strip along the bottom
            LinearGradientBrush tbr(RectF(6.0f, 44.0f, 52.0f, 13.0f),
                                    Color(255, 96, 104, 112), Color(255, 48, 54, 60),
                                    LinearGradientModeVertical);
            g.FillRectangle(&tbr, 6.0f, 44.0f, 52.0f, 13.0f);
            Pen tp(Color(220, 32, 38, 44), 1.3f);
            g.DrawRectangle(&tp, 6.0f, 44.0f, 52.0f, 13.0f);

            // Glossy Aero blue Start orb
            LinearGradientBrush obr(RectF(8.0f, 40.0f, 19.0f, 19.0f),
                                    Color(255, 62, 172, 238), Color(255, 14, 72, 132),
                                    LinearGradientModeVertical);
            g.FillEllipse(&obr, 8.0f, 40.0f, 19.0f, 19.0f);
            Pen op(Color(235, 190, 232, 255), 1.2f);
            g.DrawEllipse(&op, 8.5f, 40.5f, 18.0f, 18.0f);
            break;
        }
        case ICON_MOD_NETWORK_FLYOUT: {
            // Optional mod #1: Windows 7 floating Aero Network Flyout (glass card + cyan globe + emerald signal bars)
            SolidBrush sh(Color(62, 10, 32, 58));
            GraphicsPath shp;
            add_round_rect(shp, 7.0f, 8.5f, 52.0f, 48.0f, 7.5f);
            g.FillPath(&sh, &shp);

            // Aero glass flyout panel
            GraphicsPath card;
            add_round_rect(card, 5.0f, 6.0f, 52.0f, 48.0f, 7.5f);
            LinearGradientBrush cbr(RectF(5.0f, 6.0f, 52.0f, 48.0f),
                                    Color(255, 214, 240, 255), Color(255, 134, 198, 238),
                                    LinearGradientModeVertical);
            g.FillPath(&cbr, &card);

            // Inner white Win7 flyout content card
            GraphicsPath inner;
            add_round_rect(inner, 9.5f, 12.0f, 43.0f, 36.5f, 4.0f);
            LinearGradientBrush ibr(RectF(9.5f, 12.0f, 43.0f, 36.5f),
                                    Color(255, 252, 254, 255), Color(255, 224, 239, 252),
                                    LinearGradientModeVertical);
            g.FillPath(&ibr, &inner);
            Pen ip(Color(190, 86, 144, 194), 1.3f);
            g.DrawPath(&ip, &inner);

            // Soft teal connected row highlight inside flyout
            SolidBrush row_hi(Color(110, 178, 228, 255));
            g.FillRectangle(&row_hi, 11.5f, 16.5f, 39.0f, 14.0f);

            // 5 rising Windows 7 emerald-to-cyan Wi-Fi signal bars (right side)
            for (int i = 0; i < 5; ++i) {
                float bw = 3.9f;
                float bh = 5.5f + i * 4.4f;
                float bx = 28.0f + i * 4.6f;
                float by = 42.5f - bh;
                GraphicsPath bp;
                add_top_round_rect(bp, bx, by, bw, bh, 1.3f);
                LinearGradientBrush bb(RectF(bx, by, bw, bh),
                                       (i < 4) ? Color(255, 68, 218, 118) : Color(255, 184, 206, 224),
                                       (i < 4) ? Color(255, 16, 138, 66)  : Color(255, 138, 162, 184),
                                       LinearGradientModeVertical);
                g.FillPath(&bb, &bp);
            }

            // Outer Aero glass contour
            Pen cpen(Color(235, 22, 92, 152), 1.7f);
            g.DrawPath(&cpen, &card);

            // Glowing Earth globe pinned cleanly on lower-left (classic Win7 "Internet access" badge)
            draw_globe(g, 19.0f, 39.5f, 13.0f);
            break;
        }
        case ICON_MOD_ACTION_CENTER: {
            // Optional mod #2: Classic Windows 7/8.1 waving Action Center flag
            SolidBrush sh(Color(58, 12, 32, 58));
            g.FillEllipse(&sh, 10.0f, 52.0f, 32.0f, 7.0f);

            // Soft azure-to-ice-blue Aero backdrop disc for high contrast on white/light rows
            draw_glossy_orb(g, 33.0f, 31.0f, 25.0f,
                            Color(255, 72, 178, 246), Color(255, 16, 94, 176),
                            Color(235, 12, 66, 128));

            // Angled polished chrome flagpole
            Pen pole_sh(Color(80, 8, 38, 76), 4.0f);
            pole_sh.SetStartCap(LineCapRound); pole_sh.SetEndCap(LineCapRound);
            g.DrawLine(&pole_sh, 21.5f, 18.0f, 16.5f, 48.0f);
            Pen pole(Color(255, 236, 246, 255), 3.2f);
            pole.SetStartCap(LineCapRound); pole.SetEndCap(LineCapRound);
            g.DrawLine(&pole, 20.5f, 17.0f, 15.5f, 47.0f);
            SolidBrush finial(Color(255, 255, 255, 255));
            g.FillEllipse(&finial, 17.8f, 13.5f, 5.5f, 5.5f);

            // Billowing waving Windows 7 white-silver flag banner
            GraphicsPath flag;
            flag.AddBezier(PointF(21.5f, 17.5f), PointF(31.5f, 11.5f), PointF(40.5f, 24.5f), PointF(51.5f, 18.0f));
            flag.AddLine(51.5f, 18.0f, 47.0f, 39.5f);
            flag.AddBezier(PointF(47.0f, 39.5f), PointF(36.0f, 46.0f), PointF(27.0f, 33.0f), PointF(17.5f, 38.5f));
            flag.CloseFigure();

            // Flag drop shadow
            auto st = g.Save();
            g.TranslateTransform(1.5f, 2.2f);
            SolidBrush fsh(Color(75, 8, 36, 72));
            g.FillPath(&fsh, &flag);
            g.Restore(st);

            LinearGradientBrush fbr(RectF(17.0f, 14.0f, 35.0f, 30.0f),
                                    Color(255, 255, 255, 255), Color(255, 198, 224, 246),
                                    LinearGradientModeHorizontal);
            g.FillPath(&fbr, &flag);

            // Subtle wave fold shading stripe
            auto st2 = g.Save();
            g.SetClip(&flag);
            LinearGradientBrush fold(RectF(29.0f, 14.0f, 11.0f, 32.0f),
                                     Color(0, 120, 168, 212), Color(78, 92, 144, 196),
                                     LinearGradientModeHorizontal);
            g.FillRectangle(&fold, 29.0f, 12.0f, 10.5f, 34.0f);
            g.Restore(st2);

            Pen fpen(Color(235, 26, 76, 128), 1.5f);
            fpen.SetLineJoin(LineJoinRound);
            g.DrawPath(&fpen, &flag);
            break;
        }
        case ICON_MOD_UAC_PROMPT: {
            // Optional mod #3: Windows 7/8.1/10 Aero UAC consent dialog + bold 4-quadrant shield
            SolidBrush sh(Color(58, 12, 30, 56));
            GraphicsPath dsh;
            add_round_rect(dsh, 6.5f, 10.5f, 48.0f, 37.0f, 5.5f);
            g.FillPath(&sh, &dsh);

            // Mini UAC dialog card
            GraphicsPath dlg;
            add_round_rect(dlg, 4.5f, 8.0f, 48.0f, 37.0f, 5.5f);
            LinearGradientBrush dbr(RectF(4.5f, 8.0f, 48.0f, 37.0f),
                                    Color(255, 250, 253, 255), Color(255, 222, 234, 246),
                                    LinearGradientModeVertical);
            g.FillPath(&dbr, &dlg);

            // Iconic Windows 7 blue/teal verified-publisher banner strip
            GraphicsPath hdr;
            add_top_round_rect(hdr, 4.5f, 8.0f, 48.0f, 13.5f, 5.5f);
            LinearGradientBrush hbr(RectF(4.5f, 8.0f, 48.0f, 13.5f),
                                    Color(255, 42, 152, 224), Color(255, 16, 98, 174),
                                    LinearGradientModeHorizontal);
            g.FillPath(&hbr, &hdr);

            // Subtle prompt body lines + mini "Yes / No" buttons
            SolidBrush tx(Color(165, 92, 122, 154));
            g.FillRectangle(&tx, 10.5f, 26.5f, 21.0f, 2.8f);
            g.FillRectangle(&tx, 10.5f, 31.8f, 15.0f, 2.3f);
            SolidBrush bt(Color(210, 186, 208, 230));
            GraphicsPath b1;
            add_round_rect(b1, 10.5f, 37.5f, 11.5f, 4.5f, 1.5f);
            g.FillPath(&bt, &b1);

            Pen dpen(Color(235, 24, 78, 134), 1.6f);
            g.DrawPath(&dpen, &dlg);

            // Prominent glossy 4-quadrant UAC shield anchored bottom-right
            draw_uac_shield_shape(g, 28.5f, 22.5f, 31.0f, 38.0f);
            break;
        }
        case ICON_TOOL_DOWNLOAD: {
            // Crisp blue downward install/download arrow (mirrors shell32.dll,-231)
            GraphicsPath base;
            add_round_rect(base, 8.0f, 46.0f, 48.0f, 11.0f, 3.5f);
            LinearGradientBrush bbr(RectF(8.0f, 46.0f, 48.0f, 11.0f),
                                    Color(255, 224, 234, 246), Color(255, 166, 186, 208),
                                    LinearGradientModeVertical);
            g.FillPath(&bbr, &base);
            Pen bpen(Color(235, 82, 108, 138), 2.0f);
            g.DrawPath(&bpen, &base);

            GraphicsPath arr;
            PointF pts[] = {
                PointF(24.0f, 7.0f), PointF(40.0f, 7.0f),
                PointF(40.0f, 27.0f), PointF(51.0f, 27.0f),
                PointF(32.0f, 47.0f), PointF(13.0f, 27.0f),
                PointF(24.0f, 27.0f)
            };
            arr.AddPolygon(pts, 7);
            LinearGradientBrush abr(RectF(13.0f, 7.0f, 38.0f, 40.0f),
                                    Color(255, 68, 174, 248), Color(255, 14, 96, 188),
                                    LinearGradientModeVertical);
            g.FillPath(&abr, &arr);
            Pen apen(Color(240, 10, 68, 140), 2.0f);
            apen.SetLineJoin(LineJoinRound);
            g.DrawPath(&apen, &arr);
            break;
        }
        case ICON_TOOL_SAVE: {
            // Classic silver/blue floppy save disk (mirrors shell32.dll,-16761)
            GraphicsPath body;
            PointF pts[] = {
                PointF(9.0f, 8.0f), PointF(47.0f, 8.0f), PointF(56.0f, 17.0f),
                PointF(56.0f, 56.0f), PointF(9.0f, 56.0f)
            };
            body.AddPolygon(pts, 5);
            LinearGradientBrush fbr(RectF(9.0f, 8.0f, 47.0f, 48.0f),
                                    Color(255, 88, 146, 206), Color(255, 42, 92, 152),
                                    LinearGradientModeVertical);
            g.FillPath(&fbr, &body);
            // White label area
            SolidBrush lbl(Color(255, 246, 250, 255));
            g.FillRectangle(&lbl, 16.0f, 33.0f, 33.0f, 20.0f);
            SolidBrush line_br(Color(200, 120, 156, 196));
            g.FillRectangle(&line_br, 20.0f, 39.0f, 25.0f, 2.8f);
            g.FillRectangle(&line_br, 20.0f, 45.0f, 19.0f, 2.8f);
            // Metallic shutter
            LinearGradientBrush sbr(RectF(18.0f, 9.0f, 26.0f, 18.0f),
                                    Color(255, 242, 246, 252), Color(255, 174, 188, 204),
                                    LinearGradientModeVertical);
            g.FillRectangle(&sbr, 18.0f, 9.5f, 25.0f, 17.0f);
            SolidBrush slot(Color(255, 52, 86, 128));
            g.FillRectangle(&slot, 34.0f, 12.5f, 5.5f, 11.0f);
            Pen fpen(Color(240, 28, 62, 108), 2.2f);
            fpen.SetLineJoin(LineJoinRound);
            g.DrawPath(&fpen, &body);
            break;
        }
        case ICON_TOOL_RESTORE: {
            // Crisp blue curved undo/restore arrow (mirrors shell32.dll,-16803)
            Pen arc_pen(Color(255, 22, 118, 208), 8.0f);
            arc_pen.SetStartCap(LineCapRound);
            arc_pen.SetEndCap(LineCapRound);
            g.DrawArc(&arc_pen, 15.0f, 18.0f, 36.0f, 34.0f, 255.0f, 210.0f);
            GraphicsPath head;
            PointF pts[] = {
                PointF(8.0f, 22.0f), PointF(28.0f, 9.0f), PointF(28.0f, 33.0f)
            };
            head.AddPolygon(pts, 3);
            LinearGradientBrush hbr(RectF(8.0f, 9.0f, 22.0f, 24.0f),
                                    Color(255, 64, 172, 248), Color(255, 14, 98, 188),
                                    LinearGradientModeVertical);
            g.FillPath(&hbr, &head);
            Pen hpen(Color(235, 10, 72, 144), 1.8f);
            hpen.SetLineJoin(LineJoinRound);
            g.DrawPath(&hpen, &head);
            break;
        }
        case ICON_TOOL_SCRIPT: {
            // Classic Windows script/batch sheet with gear dots (mirrors shell32.dll,-153)
            GraphicsPath win;
            add_round_rect(win, 7.0f, 10.0f, 50.0f, 44.0f, 4.0f);
            LinearGradientBrush wbr(RectF(7.0f, 10.0f, 50.0f, 44.0f),
                                    Color(255, 252, 254, 255), Color(255, 222, 232, 244),
                                    LinearGradientModeVertical);
            g.FillPath(&wbr, &win);
            GraphicsPath top;
            add_top_round_rect(top, 7.0f, 10.0f, 50.0f, 11.0f, 4.0f);
            LinearGradientBrush tbr(RectF(7.0f, 10.0f, 50.0f, 11.0f),
                                    Color(255, 92, 144, 198), Color(255, 56, 104, 158),
                                    LinearGradientModeVertical);
            g.FillPath(&tbr, &top);
            // Script prompt chevron `>_`
            Pen cpen(Color(255, 42, 86, 134), 3.6f);
            cpen.SetStartCap(LineCapRound); cpen.SetEndCap(LineCapRound); cpen.SetLineJoin(LineJoinRound);
            PointF chev[] = {PointF(16.0f, 29.0f), PointF(26.0f, 36.0f), PointF(16.0f, 43.0f)};
            g.DrawLines(&cpen, chev, 3);
            g.DrawLine(&cpen, 31.0f, 43.0f, 45.0f, 43.0f);
            Pen wpen(Color(235, 76, 104, 136), 2.1f);
            g.DrawPath(&wpen, &win);
            break;
        }
        case ICON_TOOL_FOLDER: {
            // Classic open golden Windows folder (mirrors shell32.dll,-5)
            GraphicsPath back;
            PointF bpts[] = {
                PointF(6.0f, 14.0f), PointF(24.0f, 14.0f), PointF(30.0f, 20.0f),
                PointF(54.0f, 20.0f), PointF(54.0f, 51.0f), PointF(6.0f, 51.0f)
            };
            back.AddPolygon(bpts, 6);
            LinearGradientBrush bbr(RectF(6.0f, 14.0f, 48.0f, 37.0f),
                                    Color(255, 248, 206, 92), Color(255, 214, 158, 34),
                                    LinearGradientModeVertical);
            g.FillPath(&bbr, &back);
            GraphicsPath front;
            PointF fpts[] = {
                PointF(11.0f, 26.0f), PointF(59.0f, 26.0f),
                PointF(54.0f, 52.0f), PointF(6.0f, 52.0f)
            };
            front.AddPolygon(fpts, 4);
            LinearGradientBrush fbr(RectF(6.0f, 26.0f, 53.0f, 26.0f),
                                    Color(255, 255, 232, 136), Color(255, 238, 182, 52),
                                    LinearGradientModeVertical);
            g.FillPath(&fbr, &front);
            Pen fpen(Color(235, 168, 118, 22), 2.0f);
            fpen.SetLineJoin(LineJoinRound);
            g.DrawPath(&fpen, &back);
            g.DrawPath(&fpen, &front);
            break;
        }
        default:
            draw_cpl_board(g, 5.0f, 7.0f, 54.0f, 52.0f);
            break;
    }
}

// Convert a PixelFormat32bppPARGB Gdiplus::Bitmap into both a premultiplied HBITMAP
// (for crisp AlphaBlend) and a matching straight-alpha HICON (for WM_SETICON/dialogs).
GdipIcon bitmap_pargb_to_gdip_icon(Bitmap& bmp) {
    GdipIcon out;
    const int w = static_cast<int>(bmp.GetWidth());
    const int h = static_cast<int>(bmp.GetHeight());
    if (w <= 0 || h <= 0) return out;

    Rect lock_rc(0, 0, w, h);
    BitmapData bd{};
    if (bmp.LockBits(&lock_rc, ImageLockModeRead, PixelFormat32bppPARGB, &bd) != Gdiplus::Ok) {
        return out;
    }

    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = w;
    bi.bV5Height = -h; // top-down
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    HDC screen = GetDC(nullptr);
    void* pargb_bits = nullptr;
    HBITMAP hbmp_pargb = CreateDIBSection(screen, reinterpret_cast<BITMAPINFO*>(&bi),
                                          DIB_RGB_COLORS, &pargb_bits, nullptr, 0);

    void* icon_bits = nullptr;
    HBITMAP hbmp_icon = CreateDIBSection(screen, reinterpret_cast<BITMAPINFO*>(&bi),
                                         DIB_RGB_COLORS, &icon_bits, nullptr, 0);
    ReleaseDC(nullptr, screen);

    if (hbmp_pargb && pargb_bits && hbmp_icon && icon_bits) {
        const auto* src_base = static_cast<const uint8_t*>(bd.Scan0);
        auto* dst_pargb = static_cast<uint8_t*>(pargb_bits);
        auto* dst_icon = static_cast<uint8_t*>(icon_bits);

        for (int y = 0; y < h; ++y) {
            const uint8_t* sp = src_base + y * bd.Stride;
            uint8_t* dp = dst_pargb + y * w * 4;
            uint8_t* di = dst_icon + y * w * 4;
            std::memcpy(dp, sp, static_cast<size_t>(w) * 4);

            // Un-premultiply for Win32 32-bit HICON straight alpha
            for (int x = 0; x < w; ++x) {
                uint8_t pb = sp[x * 4 + 0];
                uint8_t pg = sp[x * 4 + 1];
                uint8_t pr = sp[x * 4 + 2];
                uint8_t a  = sp[x * 4 + 3];
                if (a == 0) {
                    di[x * 4 + 0] = 0;
                    di[x * 4 + 1] = 0;
                    di[x * 4 + 2] = 0;
                    di[x * 4 + 3] = 0;
                } else if (a == 255) {
                    di[x * 4 + 0] = pb;
                    di[x * 4 + 1] = pg;
                    di[x * 4 + 2] = pr;
                    di[x * 4 + 3] = 255;
                } else {
                    di[x * 4 + 0] = static_cast<uint8_t>(std::min(255, (pb * 255 + a / 2) / a));
                    di[x * 4 + 1] = static_cast<uint8_t>(std::min(255, (pg * 255 + a / 2) / a));
                    di[x * 4 + 2] = static_cast<uint8_t>(std::min(255, (pr * 255 + a / 2) / a));
                    di[x * 4 + 3] = a;
                }
            }
        }

        // Clean 1-bpp AND mask (alpha thresholded for Win32 compatibility)
        const int mask_stride = ((w + 15) / 16) * 2;
        std::vector<uint8_t> mask_bytes(static_cast<size_t>(mask_stride) * static_cast<size_t>(h), 0);
        for (int y = 0; y < h; ++y) {
            const uint8_t* sp = src_base + y * bd.Stride;
            for (int x = 0; x < w; ++x) {
                if (sp[x * 4 + 3] < 8) {
                    mask_bytes[static_cast<size_t>(y) * mask_stride + (x >> 3)] |=
                        static_cast<uint8_t>(0x80u >> (x & 7));
                }
            }
        }
        HBITMAP hmask = CreateBitmap(w, h, 1, 1, mask_bytes.data());
        if (hmask) {
            ICONINFO ii{};
            ii.fIcon = TRUE;
            ii.hbmColor = hbmp_icon;
            ii.hbmMask = hmask;
            out.hicon = CreateIconIndirect(&ii);
            DeleteObject(hmask);
        }
        DeleteObject(hbmp_icon);
        out.hbmp_pargb = hbmp_pargb;
        out.width = w;
        out.height = h;
    } else {
        if (hbmp_pargb) DeleteObject(hbmp_pargb);
        if (hbmp_icon) DeleteObject(hbmp_icon);
    }

    bmp.UnlockBits(&bd);
    return out;
}

// Convert a Win32 HICON (including 256x256 PNG-backed frames or legacy 24bpp masked icons)
// into a clean straight-alpha 32bpp ARGB Gdiplus::Bitmap.
std::unique_ptr<Bitmap> hicon_to_argb_bitmap(HICON hicon) {
    if (!hicon) return nullptr;
    ICONINFO ii{};
    if (!GetIconInfo(hicon, &ii)) return nullptr;

    std::unique_ptr<Bitmap> result;
    if (ii.hbmColor) {
        BITMAP bm{};
        if (GetObjectW(ii.hbmColor, sizeof(bm), &bm) &&
            bm.bmWidth > 0 && bm.bmWidth <= 1024 &&
            bm.bmHeight != 0 && std::abs(bm.bmHeight) <= 1024) {
            const int w = bm.bmWidth;
            const int h = std::abs(bm.bmHeight);

            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h; // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;

            std::vector<uint8_t> col(static_cast<size_t>(w) * h * 4, 0);
            HDC screen = GetDC(nullptr);
            int got = screen ? GetDIBits(screen, ii.hbmColor, 0, static_cast<UINT>(h), col.data(), &bi, DIB_RGB_COLORS) : 0;

            bool any_alpha = false;
            for (size_t i = 3; i < col.size(); i += 4) {
                if (col[i] != 0) { any_alpha = true; break; }
            }

            if (screen && got > 0 && !any_alpha && ii.hbmMask) {
                std::vector<uint8_t> msk(static_cast<size_t>(w) * h * 4, 0);
                if (GetDIBits(screen, ii.hbmMask, 0, static_cast<UINT>(h), msk.data(), &bi, DIB_RGB_COLORS) > 0) {
                    for (size_t p = 0; p < static_cast<size_t>(w) * h; ++p) {
                        bool transparent = (msk[p * 4] != 0);
                        col[p * 4 + 3] = transparent ? 0 : 255;
                        if (transparent) {
                            col[p * 4 + 0] = col[p * 4 + 1] = col[p * 4 + 2] = 0;
                        }
                    }
                    any_alpha = true;
                }
            }
            if (screen) ReleaseDC(nullptr, screen);

            bool any_visible = false;
            for (size_t i = 3; i < col.size(); i += 4) {
                if (col[i] > 16) { any_visible = true; break; }
            }

            if (got > 0 && any_alpha && any_visible) {
                auto bmp = std::make_unique<Bitmap>(w, h, PixelFormat32bppPARGB);
                Rect rc(0, 0, w, h);
                BitmapData bd{};
                if (bmp->LockBits(&rc, ImageLockModeWrite, PixelFormat32bppPARGB, &bd) == Gdiplus::Ok) {
                    auto* dst_base = static_cast<uint8_t*>(bd.Scan0);
                    for (int y = 0; y < h; ++y) {
                        const uint8_t* sp = col.data() + static_cast<size_t>(y) * w * 4;
                        uint8_t* dp = dst_base + y * bd.Stride;
                        for (int x = 0; x < w; ++x) {
                            uint8_t b = sp[x * 4 + 0];
                            uint8_t g = sp[x * 4 + 1];
                            uint8_t r = sp[x * 4 + 2];
                            uint8_t a = sp[x * 4 + 3];
                            dp[x * 4 + 0] = static_cast<uint8_t>((b * a + 127) / 255);
                            dp[x * 4 + 1] = static_cast<uint8_t>((g * a + 127) / 255);
                            dp[x * 4 + 2] = static_cast<uint8_t>((r * a + 127) / 255);
                            dp[x * 4 + 3] = a;
                        }
                    }
                    bmp->UnlockBits(&bd);
                    result = std::move(bmp);
                }
            }
        }
    }

    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    return result;
}

// High-quality GDI+ bicubic downsample with WrapModeTileFlipXY (no border black fringe).
std::unique_ptr<Bitmap> resample_bicubic(Bitmap& src, int target_px) {
    auto dst = std::make_unique<Bitmap>(target_px, target_px, PixelFormat32bppPARGB);
    Graphics g(dst.get());
    setup_hq(g);
    g.SetCompositingMode(CompositingModeSourceCopy);
    g.Clear(Color(0, 0, 0, 0));
    g.SetCompositingMode(CompositingModeSourceOver);

    ImageAttributes attrs;
    attrs.SetWrapMode(WrapModeTileFlipXY);
    g.DrawImage(&src,
                RectF(0.0f, 0.0f, static_cast<float>(target_px), static_cast<float>(target_px)),
                0.0f, 0.0f,
                static_cast<float>(src.GetWidth()),
                static_cast<float>(src.GetHeight()),
                UnitPixel, &attrs);
    return dst;
}

#ifndef LOAD_LIBRARY_AS_IMAGE_RESOURCE
#define LOAD_LIBRARY_AS_IMAGE_RESOURCE 0x00000020
#endif

#pragma pack(push, 2)
struct GrpIconDirHeader {
    uint16_t reserved;
    uint16_t type;
    uint16_t count;
};
struct GrpIconDirEntry {
    uint8_t  width;       // 0 means 256 px
    uint8_t  height;      // 0 means 256 px
    uint8_t  color_count;
    uint8_t  reserved;
    uint16_t planes;
    uint16_t bit_count;
    uint32_t bytes_in_res;
    uint16_t icon_id;
};
#pragma pack(pop)

static_assert(sizeof(GrpIconDirHeader) == 6, "GRPICONDIR header size");
static_assert(sizeof(GrpIconDirEntry) == 14, "GRPICONDIRENTRY size");

bool is_png_signature(const uint8_t* data, size_t len) {
    static constexpr uint8_t kSig[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    return data && len >= 8 && std::memcmp(data, kSig, 8) == 0;
}

// Reject completely empty / blank placeholder system icons (e.g. Win 11 removed CLSID slots).
bool bitmap_has_visible_pixels(Bitmap& bmp) {
    const int w = static_cast<int>(bmp.GetWidth());
    const int h = static_cast<int>(bmp.GetHeight());
    if (w < 8 || h < 8 || w > 1024 || h > 1024) return false;
    Rect rc(0, 0, w, h);
    BitmapData bd{};
    if (bmp.LockBits(&rc, ImageLockModeRead, PixelFormat32bppPARGB, &bd) != Gdiplus::Ok) {
        return false;
    }
    int visible = 0;
    const auto* base = static_cast<const uint8_t*>(bd.Scan0);
    for (int y = 0; y < h && visible < 4; ++y) {
        const uint8_t* row = base + y * bd.Stride;
        for (int x = 0; x < w; ++x) {
            if (row[x * 4 + 3] > 20) {
                if (++visible >= 4) break;
            }
        }
    }
    bmp.UnlockBits(&bd);
    return visible >= 4;
}

// Copy an owned PixelFormat32bppPARGB clone at exact 1:1 dimensions (zero filtering blur)
// or high-quality bicubic resample when dimensions differ.
std::unique_ptr<Bitmap> finalize_icon_bitmap(Bitmap& src, int target_px) {
    const int sw = static_cast<int>(src.GetWidth());
    const int sh = static_cast<int>(src.GetHeight());
    if (sw <= 0 || sh <= 0) return nullptr;
    if (sw == target_px && sh == target_px) {
        auto dst = std::make_unique<Bitmap>(target_px, target_px, PixelFormat32bppPARGB);
        Graphics g(dst.get());
        g.SetCompositingMode(CompositingModeSourceCopy);
        g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g.DrawImage(&src, 0, 0, target_px, target_px);
        return bitmap_has_visible_pixels(*dst) ? std::move(dst) : nullptr;
    }
    auto dst = resample_bicubic(src, target_px);
    return (dst && bitmap_has_visible_pixels(*dst)) ? std::move(dst) : nullptr;
}

// Decode raw PNG bytes from memory via IStream + GDI+ into an owned PARGB Bitmap.
std::unique_ptr<Bitmap> load_png_bytes_bitmap(const uint8_t* data, size_t len, int target_px) {
    if (!g_gdip_ready || !data || len < 24 || !is_png_signature(data, len)) return nullptr;
    std::unique_ptr<Bitmap> out;
    seh::run("load_png_bytes", [&]() {
        HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, len);
        if (!hmem) return;
        void* ptr = GlobalLock(hmem);
        if (!ptr) {
            GlobalFree(hmem);
            return;
        }
        std::memcpy(ptr, data, len);
        GlobalUnlock(hmem);

        IStream* stm = nullptr;
        if (FAILED(CreateStreamOnHGlobal(hmem, TRUE, &stm)) || !stm) {
            GlobalFree(hmem);
            return;
        }
        {
            Bitmap src(stm, FALSE);
            if (src.GetLastStatus() == Gdiplus::Ok && src.GetWidth() > 0 && src.GetHeight() > 0) {
                out = finalize_icon_bitmap(src, target_px);
            }
        }
        stm->Release();
    });
    return out;
}

// Pure-C++ RFC 4648 Base64 decoder (zero extra DLL imports, bounds-safe).
std::vector<uint8_t> decode_base64(const char* b64) {
    std::vector<uint8_t> out;
    if (!b64) return out;
    const size_t len = std::strlen(b64);
    if (len < 4) return out;
    out.reserve((len / 4) * 3);

    auto val = [](unsigned char c) noexcept -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };

    uint32_t acc = 0;
    int bits = -8;
    for (size_t i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(b64[i]);
        if (c == '=') break;
        const int v = val(c);
        if (v < 0) continue; // ignore whitespace if any
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<uint8_t>((acc >> bits) & 0xFFu));
            bits -= 8;
        }
    }
    return out;
}

// Decode an embedded authentic Windows 7 Base64 PNG asset at the best pixel-hinted frame.
std::unique_ptr<Bitmap> load_embedded_win7_bitmap(embedded::IconAsset asset, int target_px) {
    target_px = std::clamp(target_px, 12, 256);
    const char* b64 = embedded::select_best_b64(asset, target_px);
    if (!b64) return nullptr;
    auto bytes = decode_base64(b64);
    if (bytes.size() < 24) return nullptr;
    return load_png_bytes_bitmap(bytes.data(), bytes.size(), target_px);
}

bool embedded_asset_for_glyph(ModIconIndex idx, embedded::IconAsset& out_asset) noexcept {
    using A = embedded::IconAsset;
    switch (idx) {
        case ICON_APPLET_CLASSIC:     out_asset = A::ControlPanel;  return true;
        case ICON_APPLET_EXTRA:       out_asset = A::ControlPanel;  return true;
        case ICON_APPLET_REDIRECT:    out_asset = A::SettingsGears; return true;
        case ICON_MOD_DISPLAY:        out_asset = A::Display;       return true;
        case ICON_MOD_PERF:           out_asset = A::Performance;   return true;
        case ICON_MOD_UPDATE:         out_asset = A::WindowsUpdate; return true;
        case ICON_MOD_REGION:         out_asset = A::Region;        return true;
        case ICON_MOD_USER:           out_asset = A::UserAccounts;  return true;
        case ICON_MOD_HOMEGROUP:      out_asset = A::Homegroup;     return true;
        case ICON_MOD_FAMILY:         out_asset = A::FamilySafety;  return true;
        case ICON_MOD_LANGUAGE:       out_asset = A::Language;      return true;
        case ICON_MOD_LOCATION:       out_asset = A::Location;      return true;
        case ICON_MOD_BIOMETRIC:      out_asset = A::Biometric;     return true;
        case ICON_MOD_DEFAULTS:       out_asset = A::DefaultProgs;  return true;
        case ICON_MOD_TASKBAR_PROPS:  out_asset = A::TaskbarProps;  return true;
        case ICON_MOD_PLEASEWAIT:     out_asset = A::PleaseWait;    return true;
        case ICON_MOD_NETWORK_FLYOUT: out_asset = A::NetworkFlyout; return true;
        case ICON_MOD_ACTION_CENTER:  out_asset = A::ActionCenter;  return true;
        case ICON_MOD_UAC_PROMPT:
        case ICON_UAC_SHIELD:         out_asset = A::UacShield;     return true;
        case ICON_TOOL_DOWNLOAD:      out_asset = A::ToolDownload;  return true;
        case ICON_TOOL_SAVE:          out_asset = A::ToolSave;      return true;
        case ICON_TOOL_RESTORE:       out_asset = A::ToolRestore;   return true;
        case ICON_TOOL_SCRIPT:        out_asset = A::ToolScript;    return true;
        case ICON_TOOL_FOLDER:        out_asset = A::ToolFolder;    return true;
        case ICON_STATUS_OK:          out_asset = A::StatusOk;      return true;
        case ICON_STATUS_WARN:        out_asset = A::StatusWarn;    return true;
        case ICON_STATUS_ERR:         out_asset = A::StatusErr;     return true;
        case ICON_STATUS_UPDATE:      out_asset = A::StatusUpdate;  return true;
        default: return false;
    }
}

// Extract the single best native RT_ICON frame from an RT_GROUP_ICON inside a PE resource
// module (.mun or .dll) loaded as a datafile — avoiding PrivateExtractIconsW's blurry
// intermediate upscaling (e.g. 48 -> 256 -> 32).
std::unique_ptr<Bitmap> extract_group_icon_from_pe(const std::wstring& pe_path,
                                                   uint16_t res_id, int target_px) {
    DWORD attrs = GetFileAttributesW(pe_path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) return nullptr;

    HMODULE hmod = LoadLibraryExW(pe_path.c_str(), nullptr,
                                  LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!hmod) return nullptr;

    std::unique_ptr<Bitmap> out;
    HRSRC hgrp = FindResourceW(hmod, MAKEINTRESOURCEW(res_id), RT_GROUP_ICON);
    if (hgrp) {
        DWORD grp_sz = SizeofResource(hmod, hgrp);
        HGLOBAL hres = (grp_sz >= sizeof(GrpIconDirHeader)) ? LoadResource(hmod, hgrp) : nullptr;
        const auto* raw_grp = hres ? static_cast<const uint8_t*>(LockResource(hres)) : nullptr;
        if (raw_grp && grp_sz >= sizeof(GrpIconDirHeader)) {
            GrpIconDirHeader hdr{};
            std::memcpy(&hdr, raw_grp, sizeof(hdr));
            const size_t max_entries = (grp_sz - sizeof(GrpIconDirHeader)) / sizeof(GrpIconDirEntry);
            const size_t count = std::min<size_t>(hdr.count, std::min<size_t>(max_entries, 64));

            struct ScoredFrame {
                int score = std::numeric_limits<int>::min();
                uint16_t icon_id = 0;
                int dim = 0;
            } best;

            for (size_t i = 0; i < count; ++i) {
                GrpIconDirEntry ent{};
                std::memcpy(&ent, raw_grp + sizeof(GrpIconDirHeader) + i * sizeof(GrpIconDirEntry), sizeof(ent));
                const int w = (ent.width == 0) ? 256 : static_cast<int>(ent.width);
                const int h = (ent.height == 0) ? 256 : static_cast<int>(ent.height);
                if (w != h || w < 12) continue;

                // Inspect actual RT_ICON payload header to tell PNG vs 32bpp vs legacy low-color
                HRSRC hi_rsrc = FindResourceW(hmod, MAKEINTRESOURCEW(ent.icon_id), RT_ICON);
                if (!hi_rsrc) continue;
                DWORD hi_sz = SizeofResource(hmod, hi_rsrc);
                if (hi_sz < 16) continue;
                HGLOBAL hi_mem = LoadResource(hmod, hi_rsrc);
                const auto* hi_raw = hi_mem ? static_cast<const uint8_t*>(LockResource(hi_mem)) : nullptr;
                if (!hi_raw) continue;

                bool is_png = is_png_signature(hi_raw, hi_sz);
                int bpp = static_cast<int>(ent.bit_count);
                if (is_png) {
                    bpp = 32;
                } else if (hi_sz >= sizeof(BITMAPINFOHEADER)) {
                    BITMAPINFOHEADER bih{};
                    std::memcpy(&bih, hi_raw, sizeof(bih));
                    if (bih.biSize >= 40 && bih.biBitCount > 0) bpp = bih.biBitCount;
                }

                // Score: strongly prefer 32bpp RGBA/PNG; exact native size wins (1:1 hinted!),
                // else smallest frame >= target_px (gentle downsample), else largest available.
                int score = 0;
                if (bpp >= 32) score += 100000;
                else if (bpp >= 24) score += 40000;
                else if (bpp >= 8) score += 10000;
                else continue; // skip 1-bit / 4-bit Win95 masks when possible

                if (w == target_px) {
                    score += 50000; // exact pixel-hinted match!
                } else if (w > target_px) {
                    // Prefer closest downsample (e.g. 48 -> 36 beats 256 -> 36; 256 -> 64 is great)
                    score += 30000 - (w - target_px) * 10;
                    if (is_png) score += 200;
                } else {
                    // Upscaling penalty — still prefer the largest smaller frame
                    score += w * 100 - (target_px - w) * 200;
                }

                if (score > best.score) {
                    best = {score, ent.icon_id, w};
                }
            }

            if (best.icon_id != 0) {
                HRSRC hi_rsrc = FindResourceW(hmod, MAKEINTRESOURCEW(best.icon_id), RT_ICON);
                DWORD hi_sz = hi_rsrc ? SizeofResource(hmod, hi_rsrc) : 0;
                HGLOBAL hi_mem = (hi_rsrc && hi_sz >= 16) ? LoadResource(hmod, hi_rsrc) : nullptr;
                const auto* hi_raw = hi_mem ? static_cast<const uint8_t*>(LockResource(hi_mem)) : nullptr;
                if (hi_raw) {
                    if (is_png_signature(hi_raw, hi_sz)) {
                        out = load_png_bytes_bitmap(hi_raw, hi_sz, target_px);
                    } else {
                        // CreateIconFromResourceEx requires a writable pointer per Win32 signature
                        HICON hi = CreateIconFromResourceEx(
                            const_cast<PBYTE>(hi_raw), hi_sz, TRUE, 0x00030000,
                            best.dim, best.dim, LR_DEFAULTCOLOR);
                        if (hi) {
                            auto src = hicon_to_argb_bitmap(hi);
                            DestroyIcon(hi);
                            if (src) out = finalize_icon_bitmap(*src, target_px);
                        }
                    }
                }
            }
        }
    }

    FreeLibrary(hmod);
    return out;
}

// Extract native Windows system icon from %SystemRoot%\SystemResources\<dll>.mun
// (Windows 10 1903+ / Windows 11) or %SystemRoot%\System32\<dll> (Win 7 / 8.1 / 10)
// at the exact best native frame, falling back to PrivateExtractIconsW.
std::unique_ptr<Bitmap> extract_real_sys_icon_bitmap(const wchar_t* dll_name, int icon_index, int target_px) {
    if (!g_gdip_ready || !dll_name) return nullptr;
    std::unique_ptr<Bitmap> out;
    seh::run("extract_sys_icon", [&]() {
        wchar_t windir[MAX_PATH]{};
        UINT wn = GetWindowsDirectoryW(windir, MAX_PATH);
        wchar_t sysdir[MAX_PATH]{};
        UINT sn = GetSystemDirectoryW(sysdir, MAX_PATH);
        if (sn == 0 || sn >= MAX_PATH - 40) return;

        // Negative icon_index is a stable Win32 RT_GROUP_ICON resource ID.
        if (icon_index < 0 && icon_index > -65536) {
            const uint16_t res_id = static_cast<uint16_t>(-icon_index);
            // 1. Windows 10 1903+ / Windows 11 MUI-neutral resource container (.mun)
            if (wn > 0 && wn < MAX_PATH - 64) {
                std::wstring mun_path = std::wstring(windir) + L"\\SystemResources\\" + dll_name + L".mun";
                if (auto bmp = extract_group_icon_from_pe(mun_path, res_id, target_px)) {
                    out = std::move(bmp);
                    return;
                }
            }
            // 2. Classic System32 PE resource table (Win 7 / 8.1 / 10 / un-mun'd CPL & DLLs)
            std::wstring dll_path = std::wstring(sysdir) + L"\\" + dll_name;
            if (auto bmp = extract_group_icon_from_pe(dll_path, res_id, target_px)) {
                out = std::move(bmp);
                return;
            }
        }

        // 3. Fallback via PrivateExtractIconsW (handles positive ordinals like control.exe,0
        //    and automatic OS .mun redirection) at the closest canonical Windows icon size.
        std::wstring path = std::wstring(sysdir) + L"\\" + dll_name;
        DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) return;

        int canonical = 32;
        if (target_px <= 16) canonical = 16;
        else if (target_px <= 24) canonical = 24;
        else if (target_px <= 32) canonical = 32;
        else if (target_px <= 48) canonical = 48;
        else if (target_px <= 64) canonical = 64;
        else canonical = 256;

        const int reqs[] = {canonical, 48, 32, 256};
        for (int req : reqs) {
            HICON hi = nullptr;
            UINT id = 0;
            UINT got = PrivateExtractIconsW(path.c_str(), icon_index, req, req, &hi, &id, 1, LR_DEFAULTCOLOR);
            if (got >= 1 && hi) {
                auto src = hicon_to_argb_bitmap(hi);
                DestroyIcon(hi);
                if (src) {
                    if (auto fin = finalize_icon_bitmap(*src, target_px)) {
                        out = std::move(fin);
                        return;
                    }
                }
            }
        }
    });
    return out;
}

struct SysIconCandidate {
    const wchar_t* dll;
    int idx;
};

template <size_t N>
std::unique_ptr<Bitmap> extract_first_sys_icon(const SysIconCandidate (&cands)[N], int size_px) {
    for (const auto& c : cands) {
        if (auto bmp = extract_real_sys_icon_bitmap(c.dll, c.idx, size_px)) {
            return bmp;
        }
    }
    return nullptr;
}

// Composite a crisp GDI+ overlay badge onto an icon bitmap (drawn at 2x then resampled).
enum class BadgeKind { None, Revival, Redirect, MiniShield };

std::unique_ptr<Bitmap> composite_badge_onto_embedded(embedded::IconAsset asset,
                                                      int size_px, BadgeKind badge) {
    if (badge == BadgeKind::None) {
        return load_embedded_win7_bitmap(asset, size_px);
    }
    const int super_px = std::clamp(size_px * 2, 64, 128);
    auto base = load_embedded_win7_bitmap(asset, super_px);
    if (!base) return nullptr;
    seh::run("composite_embedded_badge", [&]() {
        Graphics g(base.get());
        setup_hq(g);
        float scale = static_cast<float>(super_px) / 64.0f;
        g.ScaleTransform(scale, scale);
        if (badge == BadgeKind::Revival) {
            draw_revival_badge(g, 46.5f, 46.5f, 15.0f);
        } else if (badge == BadgeKind::Redirect) {
            draw_redirect_badge(g, 46.5f, 46.5f, 15.0f);
        } else if (badge == BadgeKind::MiniShield) {
            draw_uac_shield_shape(g, 36.0f, 30.0f, 25.0f, 31.0f);
        }
    });
    return resample_bicubic(*base, size_px);
}

// Render an icon into a target_px x target_px PARGB Bitmap: prefers the embedded
// authentic Windows 7 Base64 PNG frame, falling back to the 3x supersampled GDI+ glyph.
std::unique_ptr<Bitmap> render_glyph_bitmap(ModIconIndex idx, int target_px) {
    if (!g_gdip_ready) return nullptr;
    int clamped = std::clamp(target_px, 12, 256);

    embedded::IconAsset asset{};
    if (embedded_asset_for_glyph(idx, asset)) {
        BadgeKind badge = BadgeKind::None;
        if (idx == ICON_APPLET_EXTRA) badge = BadgeKind::Revival;
        else if (idx == ICON_APPLET_REDIRECT) badge = BadgeKind::Redirect;
        if (auto b = composite_badge_onto_embedded(asset, clamped, badge)) return b;
    }

    std::unique_ptr<Bitmap> out;
    seh::run("render_glyph_bitmap", [&]() {
        const int super_px = std::clamp(clamped * 3, 96, 256);
        Bitmap hi(super_px, super_px, PixelFormat32bppPARGB);
        {
            Graphics g(&hi);
            g.Clear(Color(0, 0, 0, 0));
            float scale = static_cast<float>(super_px) / 64.0f;
            g.ScaleTransform(scale, scale);
            render_vector_glyph_64(g, idx);
        }
        out = resample_bicubic(hi, clamped);
    });
    return out;
}

// Extract the REAL Windows Control Panel icon (shell32.dll,-22 / imageres.dll,-27 /
// shell32.dll,-137 / control.exe,0) into a crisp GDI+ PARGB bitmap (nullptr under Wine).
std::unique_ptr<Bitmap> load_real_cpl_bitmap(int size_px, bool is_wine) {
    if (is_wine) return nullptr;
    static constexpr SysIconCandidate kCands[] = {
        {L"shell32.dll", -22},
        {L"imageres.dll", -27},
        {L"shell32.dll", -137},
        {L"control.exe", 0},
    };
    return extract_first_sys_icon(kCands, size_px);
}

std::unique_ptr<Bitmap> load_sys_icon_with_badge(const SysIconCandidate* cands, size_t count,
                                                 int size_px, BadgeKind badge) {
    if (badge == BadgeKind::None) {
        for (size_t i = 0; i < count; ++i) {
            if (auto bmp = extract_real_sys_icon_bitmap(cands[i].dll, cands[i].idx, size_px)) {
                return bmp;
            }
        }
        return nullptr;
    }

    const int super_px = std::clamp(size_px * 2, 64, 192);
    std::unique_ptr<Bitmap> base;
    for (size_t i = 0; i < count; ++i) {
        if (auto bmp = extract_real_sys_icon_bitmap(cands[i].dll, cands[i].idx, super_px)) {
            base = std::move(bmp);
            break;
        }
    }
    if (!base) return nullptr;

    seh::run("composite_icon_badge", [&]() {
        Graphics g(base.get());
        setup_hq(g);
        float scale = static_cast<float>(super_px) / 64.0f;
        g.ScaleTransform(scale, scale);
        if (badge == BadgeKind::Revival) {
            draw_revival_badge(g, 46.5f, 46.5f, 15.0f);
        } else if (badge == BadgeKind::Redirect) {
            draw_redirect_badge(g, 46.5f, 46.5f, 15.0f);
        } else if (badge == BadgeKind::MiniShield) {
            draw_uac_shield_shape(g, 36.0f, 30.0f, 25.0f, 31.0f);
        }
    });
    return resample_bicubic(*base, size_px);
}

} // namespace

// ──────────────────────────────────────────────────────────────────────────────
// Public Icon API
// ──────────────────────────────────────────────────────────────────────────────

ModIconIndex icon_index_for_mod(const std::string& mod_id) {
    if (mod_id == "win7-legacy-applet-restorer") return ICON_APPLET_CLASSIC;
    if (mod_id == "control-panel-revival") return ICON_APPLET_EXTRA;
    if (mod_id == "settings-to-control-panel") return ICON_APPLET_REDIRECT;
    if (mod_id == "win7-display-control-panel-restorer") return ICON_MOD_DISPLAY;
    if (mod_id == "performance-info-tools-restorer") return ICON_MOD_PERF;
    if (mod_id == "windows-update-control-panel-restorer") return ICON_MOD_UPDATE;
    if (mod_id == "win7-intl-control-panel-restorer") return ICON_MOD_REGION;
    if (mod_id == "win7-user-account-page-restorer") return ICON_MOD_USER;
    if (mod_id == "win11-home-group-restorer") return ICON_MOD_HOMEGROUP;
    if (mod_id == "win8-family-safety-applet-restorer") return ICON_MOD_FAMILY;
    if (mod_id == "language-applet-restorer") return ICON_MOD_LANGUAGE;
    if (mod_id == "win81-location-settings-restorer") return ICON_MOD_LOCATION;
    if (mod_id == "win7-biometric-devices-restorer") return ICON_MOD_BIOMETRIC;
    if (mod_id == "win7-default-programs-applet-restorer") return ICON_MOD_DEFAULTS;
    if (mod_id == "classic-taskbar-properties") return ICON_MOD_TASKBAR_PROPS;
    if (mod_id == "win7-please-wait-restorer") return ICON_MOD_PLEASEWAIT;
    if (mod_id == "win7-network-flyout-recreation") return ICON_MOD_NETWORK_FLYOUT;
    if (mod_id == "win7-action-center-recreation") return ICON_MOD_ACTION_CENTER;
    if (mod_id == "win7-uac-recreation") return ICON_MOD_UAC_PROMPT;
    return ICON_APPLET_CLASSIC;
}

GdipIcon create_real_control_panel_icon(HINSTANCE /*hinst*/, int /*resource_id*/, int size_px, bool is_wine) {
    if (!g_gdip_ready) return {};
    size_px = std::clamp(size_px, 12, 256);
    // 1. Authentic embedded Windows 7 Control Panel (imageres.dll,-27) at exact pixel-hinted size.
    if (auto bmp = load_embedded_win7_bitmap(embedded::IconAsset::ControlPanel, size_px)) {
        return bitmap_pargb_to_gdip_icon(*bmp);
    }
    // 2. Host OS PE fallback, then 3x GDI+ vector glyph.
    if (auto real_bmp = load_real_cpl_bitmap(size_px, is_wine)) {
        return bitmap_pargb_to_gdip_icon(*real_bmp);
    }
    return create_glyph_icon(ICON_APPLET_CLASSIC, size_px);
}

HICON load_real_control_panel_icon(HINSTANCE hinst, int resource_id, int size_px, bool is_wine) {
    GdipIcon ic = create_real_control_panel_icon(hinst, resource_id, size_px, is_wine);
    HICON h = ic.hicon;
    ic.hicon = nullptr; // transfer ownership to caller
    ic.reset();
    return h;
}

GdipIcon create_mod_applet_icon(HINSTANCE /*hinst*/, int /*app_icon_res_id*/,
                                const std::string& mod_id, int size_px, bool is_wine) {
    if (!g_gdip_ready) return {};
    size_px = std::clamp(size_px, 12, 256);

    // 1. Authentic embedded Windows 7 Aero Base64 PNG icons (pixel-hinted exact frames)
    //    so all 19 mods render consistently with classic Windows 7 icons on Win 8.1/10/11 & Wine
    //    instead of flat or remapped Windows 11 shell32.dll.mun replacements.
    const ModIconIndex gidx = icon_index_for_mod(mod_id);
    embedded::IconAsset asset{};
    if (embedded_asset_for_glyph(gidx, asset)) {
        BadgeKind badge = BadgeKind::None;
        if (mod_id == "control-panel-revival") badge = BadgeKind::Revival;
        else if (mod_id == "settings-to-control-panel") badge = BadgeKind::Redirect;
        if (auto bmp = composite_badge_onto_embedded(asset, size_px, badge)) {
            return bitmap_pargb_to_gdip_icon(*bmp);
        }
    }

    // 2. Native host system DLL fallback (if embedded PNG decode ever fails).
    if (!is_wine) {
        std::unique_ptr<Bitmap> native_bmp;
        if (mod_id == "win7-legacy-applet-restorer") {
            native_bmp = load_real_cpl_bitmap(size_px, false);
        } else if (mod_id == "control-panel-revival") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -22}, {L"imageres.dll", -27}, {L"shell32.dll", -137},
            };
            native_bmp = load_sys_icon_with_badge(k, 3, size_px, BadgeKind::Revival);
        } else if (mod_id == "settings-to-control-panel") {
            // shell32.dll,-16826 is the official Settings gear on Win 10/11; falls back to CPL on Win 8.1.
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -16826}, {L"shell32.dll", -22}, {L"imageres.dll", -114},
            };
            native_bmp = load_sys_icon_with_badge(k, 3, size_px, BadgeKind::Redirect);
        } else if (mod_id == "win7-display-control-panel-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -16}, {L"imageres.dll", -109}, {L"shell32.dll", -35},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "performance-info-tools-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"perfcentercpl.dll", -1}, {L"imageres.dll", -150}, {L"shell32.dll", -167}, {L"imageres.dll", -111},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "windows-update-control-panel-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -16739}, {L"shell32.dll", -47}, {L"imageres.dll", -147},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win7-intl-control-panel-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -276}, {L"imageres.dll", -144}, {L"shell32.dll", -18},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win7-user-account-page-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -269}, {L"imageres.dll", -88}, {L"imageres.dll", -1029},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win11-home-group-restorer") {
            // shell32.dll,-259 is the crisp classic Home Network house on Win 7/8.1/10/11
            // (unlike imageres.dll,-1013 which became blank on Windows 11).
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -259}, {L"shell32.dll", -267},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win8-family-safety-applet-restorer") {
            // shell32.dll,-16811 (two users + green safety check) is distinct from User Accounts on Win 8.1/10/11.
            static constexpr SysIconCandidate kPrimary[] = {
                {L"shell32.dll", -16811},
            };
            native_bmp = extract_first_sys_icon(kPrimary, size_px);
            if (!native_bmp) {
                static constexpr SysIconCandidate kFallback[] = {
                    {L"shell32.dll", -279}, {L"shell32.dll", -269},
                };
                native_bmp = load_sys_icon_with_badge(kFallback, 2, size_px, BadgeKind::MiniShield);
            }
        } else if (mod_id == "language-applet-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -39}, {L"imageres.dll", -77},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win81-location-settings-restorer") {
            // shell32.dll,-244 (Earth globe + direction arrow) stays intact across Win 7/8.1/10/11.
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -244}, {L"shell32.dll", -18},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win7-biometric-devices-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"biocpl.dll", -1}, {L"shell32.dll", -48}, {L"imageres.dll", -59}, {L"shell32.dll", -45},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win7-default-programs-applet-restorer") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -322}, {L"shell32.dll", -274}, {L"imageres.dll", -80}, {L"shell32.dll", -271},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "classic-taskbar-properties") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -40}, {L"taskbarcpl.dll", -1}, {L"imageres.dll", -80},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win7-please-wait-restorer") {
            // shell32.dll,-16741 (clock + spinning green arrow) stays consistent on Win 7/8.1/10/11
            // (unlike shell32.dll,-16771 which became a box icon on Windows 11).
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -16741}, {L"shell32.dll", -35},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        } else if (mod_id == "win7-network-flyout-recreation") {
            static constexpr SysIconCandidate k[] = {
                {L"shell32.dll", -18}, {L"shell32.dll", -273}, {L"imageres.dll", -25}, {L"shell32.dll", -175},
            };
            native_bmp = extract_first_sys_icon(k, size_px);
        }

        if (native_bmp) {
            return bitmap_pargb_to_gdip_icon(*native_bmp);
        }
    }

    // 3. Clean 3x supersampled GDI+ Windows 7 Aero fallback (used under Wine or if a DLL resource is absent).
    return create_glyph_icon(icon_index_for_mod(mod_id), size_px);
}

GdipIcon create_ui_icon(ModIconIndex idx, int size_px, bool is_wine) {
    if (!g_gdip_ready) return {};
    size_px = std::clamp(size_px, 12, 256);

    // 1. Authentic embedded Windows 7 Aero Base64 PNG icons (pixel-hinted exact frames:
    //    16x16 sidebar tools & UAC button shield, 24x24 status banners, 48x48 Control Panel).
    embedded::IconAsset asset{};
    if (embedded_asset_for_glyph(idx, asset)) {
        BadgeKind badge = BadgeKind::None;
        if (idx == ICON_APPLET_EXTRA) badge = BadgeKind::Revival;
        else if (idx == ICON_APPLET_REDIRECT) badge = BadgeKind::Redirect;
        if (auto bmp = composite_badge_onto_embedded(asset, size_px, badge)) {
            return bitmap_pargb_to_gdip_icon(*bmp);
        }
    }

    if (!is_wine) {
        std::unique_ptr<Bitmap> native_bmp;
        switch (idx) {
            case ICON_APPLET_CLASSIC:
                native_bmp = load_real_cpl_bitmap(size_px, false);
                break;
            case ICON_TOOL_DOWNLOAD: {
                static constexpr SysIconCandidate k[] = {{L"shell32.dll", -231}, {L"imageres.dll", -184}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_TOOL_SAVE: {
                static constexpr SysIconCandidate k[] = {{L"shell32.dll", -16761}, {L"shell32.dll", -165}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_TOOL_RESTORE: {
                static constexpr SysIconCandidate k[] = {{L"shell32.dll", -16803}, {L"shell32.dll", -16741}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_TOOL_SCRIPT: {
                static constexpr SysIconCandidate k[] = {{L"shell32.dll", -153}, {L"shell32.dll", -151}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_TOOL_FOLDER: {
                static constexpr SysIconCandidate k[] = {{L"shell32.dll", -5}, {L"imageres.dll", -4}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_STATUS_OK: {
                static constexpr SysIconCandidate k[] = {{L"imageres.dll", -1400}, {L"shell32.dll", -16810}, {L"imageres.dll", -106}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_STATUS_WARN: {
                static constexpr SysIconCandidate k[] = {{L"imageres.dll", -84}, {L"shell32.dll", -16747}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_STATUS_ERR: {
                static constexpr SysIconCandidate k[] = {{L"imageres.dll", -98}, {L"shell32.dll", -240}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            case ICON_STATUS_UPDATE: {
                static constexpr SysIconCandidate k[] = {{L"shell32.dll", -16739}, {L"shell32.dll", -47}};
                native_bmp = extract_first_sys_icon(k, size_px);
                break;
            }
            default:
                break;
        }
        if (native_bmp) {
            return bitmap_pargb_to_gdip_icon(*native_bmp);
        }
    }

    return create_glyph_icon(idx, size_px);
}

GdipIcon create_glyph_icon(ModIconIndex idx, int size_px) {
    if (!g_gdip_ready) return {};
    auto bmp = render_glyph_bitmap(idx, size_px);
    if (!bmp) return {};
    return bitmap_pargb_to_gdip_icon(*bmp);
}

HICON create_glyph_hicon(ModIconIndex idx, int size_px) {
    GdipIcon ic = create_glyph_icon(idx, size_px);
    HICON h = ic.hicon;
    ic.hicon = nullptr;
    ic.reset();
    return h;
}

void draw_gdip_icon(HDC hdc, const GdipIcon& ic, int x, int y, int dst_size) {
    if (!hdc || !ic.valid()) return;
    const int dw = (dst_size > 0) ? dst_size : ic.width;
    const int dh = (dst_size > 0) ? dst_size : ic.height;
    if (ic.hbmp_pargb && ic.width > 0 && ic.height > 0) {
        // When scaling is needed and GDI+ is active, draw with GDI+ HighQualityBicubic
        // wrapped with TileFlipXY to eliminate edge halos and GDI nearest/bilinear jaggies.
        if (g_gdip_ready && (dw != ic.width || dh != ic.height)) {
            DIBSECTION ds{};
            if (GetObjectW(ic.hbmp_pargb, sizeof(ds), &ds) == sizeof(ds) && ds.dsBm.bmBits) {
                const int stride = ic.width * 4;
                Bitmap src(ic.width, ic.height, stride, PixelFormat32bppPARGB,
                           static_cast<BYTE*>(ds.dsBm.bmBits));
                if (src.GetLastStatus() == Gdiplus::Ok) {
                    Graphics g(hdc);
                    g.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
                    g.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
                    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
                    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    Gdiplus::ImageAttributes ia;
                    ia.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
                    g.DrawImage(&src, Gdiplus::Rect(x, y, dw, dh), 0, 0, ic.width, ic.height, Gdiplus::UnitPixel, &ia);
                    return;
                }
            }
        }
        // Exact 1:1 premultiplied 32bpp ARGB GDI+ bitmap blit via AlphaBlend (lossless, zero blur).
        HDC mem = CreateCompatibleDC(hdc);
        if (mem) {
            HGDIOBJ old = SelectObject(mem, ic.hbmp_pargb);
            BLENDFUNCTION bf{};
            bf.BlendOp = AC_SRC_OVER;
            bf.BlendFlags = 0;
            bf.SourceConstantAlpha = 255;
            bf.AlphaFormat = AC_SRC_ALPHA;
            AlphaBlend(hdc, x, y, dw, dh, mem, 0, 0, ic.width, ic.height, bf);
            SelectObject(mem, old);
            DeleteDC(mem);
            return;
        }
    }
    if (g_gdip_ready && ic.hicon) {
        Gdiplus::Bitmap src(ic.hicon);
        if (src.GetLastStatus() == Gdiplus::Ok) {
            Gdiplus::Graphics g(hdc);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            g.DrawImage(&src, Gdiplus::Rect(x, y, dw, dh));
            return;
        }
    }
    if (ic.hicon) {
        DrawIconEx(hdc, x, y, ic.hicon, dw, dh, 0, nullptr, DI_NORMAL);
    }
}

HIMAGELIST create_mod_imagelist(int icon_px) {
    icon_px = std::clamp(icon_px, 16, 64);
    HIMAGELIST iml = ImageList_Create(icon_px, icon_px, ILC_COLOR32 | ILC_MASK, ICON_COUNT, 4);
    if (!iml) return nullptr;
    for (int i = 0; i < ICON_COUNT; ++i) {
        HICON hi = create_glyph_hicon(static_cast<ModIconIndex>(i), icon_px);
        if (hi) {
            ImageList_AddIcon(iml, hi);
            DestroyIcon(hi);
        }
    }
    return iml;
}

// ──────────────────────────────────────────────────────────────────────────────
// Reusable Anti-Aliased GDI+ UI Vector Helpers
// ──────────────────────────────────────────────────────────────────────────────

void gdip_fill_round_rect(HDC hdc, const RECT& r, float radius,
                          COLORREF fill_rgb, BYTE fill_alpha,
                          COLORREF border_rgb, BYTE border_alpha, float border_w) {
    const float w = static_cast<float>(r.right - r.left);
    const float h = static_cast<float>(r.bottom - r.top);
    if (!hdc || w <= 1.0f || h <= 1.0f) return;
    if (!g_gdip_ready) {
        if (fill_alpha > 0) {
            HBRUSH b = CreateSolidBrush(fill_rgb);
            FillRect(hdc, &r, b);
            DeleteObject(b);
        }
        if (border_alpha > 0) {
            HBRUSH b = CreateSolidBrush(border_rgb);
            FrameRect(hdc, &r, b);
            DeleteObject(b);
        }
        return;
    }

    Graphics g(hdc);
    setup_hq(g);

    float inset = (border_alpha > 0) ? (border_w * 0.5f) : 0.0f;
    GraphicsPath path;
    add_round_rect(path, static_cast<float>(r.left) + inset, static_cast<float>(r.top) + inset,
                   std::max(1.0f, w - inset * 2.0f - 0.5f),
                   std::max(1.0f, h - inset * 2.0f - 0.5f), radius);

    if (fill_alpha > 0) {
        SolidBrush br(rgb_col(fill_rgb, fill_alpha));
        g.FillPath(&br, &path);
    }
    if (border_alpha > 0) {
        Pen pen(rgb_col(border_rgb, border_alpha), border_w);
        g.DrawPath(&pen, &path);
    }
}

void gdip_fill_round_gradient(HDC hdc, const RECT& r, float radius,
                              COLORREF top_rgb, COLORREF bot_rgb,
                              COLORREF border_rgb, BYTE border_alpha, float border_w,
                              bool aero_glass_gloss) {
    const float w = static_cast<float>(r.right - r.left);
    const float h = static_cast<float>(r.bottom - r.top);
    if (!hdc || w <= 1.0f || h <= 1.0f) return;
    if (!g_gdip_ready) {
        gdip_fill_round_rect(hdc, r, radius, top_rgb, 255, border_rgb, border_alpha, border_w);
        return;
    }

    Graphics g(hdc);
    setup_hq(g);

    float inset = border_w * 0.5f;
    float x = static_cast<float>(r.left) + inset;
    float y = static_cast<float>(r.top) + inset;
    float rw = std::max(1.0f, w - inset * 2.0f - 0.5f);
    float rh = std::max(1.0f, h - inset * 2.0f - 0.5f);

    GraphicsPath path;
    add_round_rect(path, x, y, rw, rh, radius);

    LinearGradientBrush br(RectF(x, y, rw, rh),
                           rgb_col(top_rgb, 255), rgb_col(bot_rgb, 255),
                           LinearGradientModeVertical);
    g.FillPath(&br, &path);

    if (aero_glass_gloss && rh >= 8.0f) {
        auto st = g.Save();
        g.SetClip(&path);
        LinearGradientBrush gloss(RectF(x, y, rw, std::max(1.0f, rh * 0.48f)),
                                  Color(78, 255, 255, 255), Color(16, 255, 255, 255),
                                  LinearGradientModeVertical);
        g.FillRectangle(&gloss, x, y, rw, rh * 0.48f);
        Pen hi(Color(95, 255, 255, 255), 1.0f);
        GraphicsPath inner;
        add_round_rect(inner, x + 1.0f, y + 1.0f, std::max(1.0f, rw - 2.0f),
                       std::max(1.0f, rh - 2.0f), std::max(0.0f, radius - 1.0f));
        g.DrawPath(&hi, &inner);
        g.Restore(st);
    }

    if (border_alpha > 0) {
        Pen pen(rgb_col(border_rgb, border_alpha), border_w);
        g.DrawPath(&pen, &path);
    }
}

void gdip_draw_checkbox(HDC hdc, const RECT& r, bool checked, bool hover, bool disabled) {
    if (!hdc || !g_gdip_ready) return;
    const float x = static_cast<float>(r.left) + 0.5f;
    const float y = static_cast<float>(r.top) + 0.5f;
    const float w = std::max(10.0f, static_cast<float>(r.right - r.left) - 1.0f);
    const float h = std::max(10.0f, static_cast<float>(r.bottom - r.top) - 1.0f);
    const float rad = std::max(2.5f, w * 0.19f);

    Graphics g(hdc);
    setup_hq(g);

    // Subtle soft Aero glow on hover
    if (hover && !disabled) {
        GraphicsPath glow;
        add_round_rect(glow, x - 1.4f, y - 1.4f, w + 2.8f, h + 2.8f, rad + 1.2f);
        SolidBrush gbr(Color(55, 58, 168, 240));
        g.FillPath(&gbr, &glow);
    }

    GraphicsPath box;
    add_round_rect(box, x, y, w, h, rad);

    if (checked) {
        Color c_top = disabled ? Color(255, 162, 180, 198)
                               : (hover ? Color(255, 56, 174, 246) : Color(255, 34, 146, 224));
        Color c_bot = disabled ? Color(255, 134, 152, 170)
                               : (hover ? Color(255, 18, 114, 194) : Color(255, 11, 92, 172));
        LinearGradientBrush br(RectF(x, y, w, h), c_top, c_bot, LinearGradientModeVertical);
        g.FillPath(&br, &box);

        // Aero top specular sheen
        auto st = g.Save();
        g.SetClip(&box);
        SolidBrush shine(Color(56, 255, 255, 255));
        g.FillRectangle(&shine, x, y, w, h * 0.45f);
        g.Restore(st);

        Pen rim(disabled ? Color(255, 118, 134, 150) : Color(255, 10, 72, 138), 1.15f);
        g.DrawPath(&rim, &box);

        // Smooth anti-aliased white checkmark
        Pen ck(Color(255, 255, 255, 255), std::max(1.9f, w * 0.135f));
        ck.SetStartCap(LineCapRound);
        ck.SetEndCap(LineCapRound);
        ck.SetLineJoin(LineJoinRound);
        PointF pts[] = {
            PointF(x + w * 0.22f, y + h * 0.53f),
            PointF(x + w * 0.43f, y + h * 0.74f),
            PointF(x + w * 0.79f, y + h * 0.28f)
        };
        g.DrawLines(&ck, pts, 3);
    } else {
        Color c_top = disabled ? Color(255, 236, 240, 244)
                               : (hover ? Color(255, 242, 250, 255) : Color(255, 255, 255, 255));
        Color c_bot = disabled ? Color(255, 224, 230, 236)
                               : (hover ? Color(255, 214, 236, 252) : Color(255, 236, 243, 250));
        LinearGradientBrush br(RectF(x, y, w, h), c_top, c_bot, LinearGradientModeVertical);
        g.FillPath(&br, &box);

        Color bcol = disabled ? Color(255, 178, 190, 202)
                              : (hover ? Color(255, 36, 134, 206) : Color(255, 128, 156, 184));
        Pen rim(bcol, 1.15f);
        g.DrawPath(&rim, &box);
    }
}

void gdip_draw_step_orb(HDC hdc, int cx, int cy, int diameter, bool done, bool active,
                        const wchar_t* num_label, HFONT num_font) {
    if (!hdc || !g_gdip_ready) return;
    float r = static_cast<float>(diameter) * 0.5f - 0.6f;
    float fcx = static_cast<float>(cx);
    float fcy = static_cast<float>(cy);

    Graphics g(hdc);
    setup_hq(g);

    if (done) {
        draw_glossy_orb(g, fcx, fcy, r,
                        Color(255, 76, 212, 122), Color(255, 15, 126, 62),
                        Color(240, 12, 92, 46));
        Pen ck(Color(255, 255, 255, 255), std::max(1.8f, r * 0.24f));
        ck.SetStartCap(LineCapRound); ck.SetEndCap(LineCapRound); ck.SetLineJoin(LineJoinRound);
        PointF pts[] = {
            PointF(fcx - r * 0.42f, fcy + r * 0.04f),
            PointF(fcx - r * 0.10f, fcy + r * 0.36f),
            PointF(fcx + r * 0.44f, fcy - r * 0.32f)
        };
        g.DrawLines(&ck, pts, 3);
        return;
    }

    if (active) {
        draw_glossy_orb(g, fcx, fcy, r,
                        Color(255, 58, 172, 244), Color(255, 10, 92, 168),
                        Color(240, 8, 66, 128));
    } else {
        LinearGradientBrush br(RectF(fcx - r, fcy - r, r * 2.0f, r * 2.0f),
                               Color(255, 232, 240, 248), Color(255, 198, 212, 226),
                               LinearGradientModeVertical);
        g.FillEllipse(&br, fcx - r, fcy - r, r * 2.0f, r * 2.0f);
        Pen rim(Color(255, 148, 170, 194), 1.1f);
        g.DrawEllipse(&rim, fcx - r, fcy - r, r * 2.0f, r * 2.0f);
    }

    if (num_label && *num_label) {
        int rad_i = diameter / 2 + 1;
        RECT tr{cx - rad_i, cy - rad_i, cx + rad_i, cy + rad_i};
        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ old_f = num_font ? SelectObject(hdc, num_font) : nullptr;
        SetTextColor(hdc, active ? RGB(255, 255, 255) : RGB(62, 86, 112));
        DrawTextW(hdc, num_label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (old_f) SelectObject(hdc, old_f);
    }
}

void gdip_draw_header_aero_sheen(HDC hdc, const RECT& hdr) {
    if (!hdc || !g_gdip_ready) return;
    const float w = static_cast<float>(hdr.right - hdr.left);
    const float h = static_cast<float>(hdr.bottom - hdr.top);
    if (w <= 4.0f || h <= 4.0f) return;

    Graphics g(hdc);
    setup_hq(g);

    g.SetClip(RectF(static_cast<float>(hdr.left), static_cast<float>(hdr.top), w, h));

    // Upper Aero glass horizontal reflection band
    LinearGradientBrush top_gl(RectF(0.0f, 0.0f, w, std::max(1.0f, h * 0.48f)),
                               Color(44, 255, 255, 255), Color(4, 255, 255, 255),
                               LinearGradientModeVertical);
    g.FillRectangle(&top_gl, static_cast<float>(hdr.left), static_cast<float>(hdr.top), w, h * 0.48f);

    // Classic Windows 7 Control Panel diagonal turquoise-cyan light streaks
    PointF streak1[] = {
        PointF(w * 0.08f, 0.0f),
        PointF(w * 0.34f, 0.0f),
        PointF(w * 0.20f, h),
        PointF(w * -0.02f, h)
    };
    LinearGradientBrush s1(RectF(0.0f, 0.0f, w * 0.38f, h),
                           Color(28, 178, 246, 255), Color(0, 178, 246, 255),
                           LinearGradientModeVertical);
    g.FillPolygon(&s1, streak1, 4);

    PointF streak2[] = {
        PointF(w * 0.56f, 0.0f),
        PointF(w * 0.74f, 0.0f),
        PointF(w * 0.62f, h),
        PointF(w * 0.44f, h)
    };
    LinearGradientBrush s2(RectF(w * 0.44f, 0.0f, w * 0.30f, h),
                           Color(22, 130, 236, 255), Color(0, 130, 236, 255),
                           LinearGradientModeVertical);
    g.FillPolygon(&s2, streak2, 4);

    // Soft bright cyan highlight wave near top-left icon
    SolidBrush halo(Color(28, 168, 242, 255));
    g.FillEllipse(&halo, -20.0f, -26.0f, h * 2.4f, h * 1.6f);
}

void gdip_draw_chevron_right(HDC hdc, int cx, int cy, int size, COLORREF rgb) {
    if (!hdc || !g_gdip_ready) return;
    Graphics g(hdc);
    setup_hq(g);
    float s = static_cast<float>(size) * 0.5f;
    Pen pen(rgb_col(rgb, 210), std::max(1.4f, s * 0.34f));
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    PointF pts[] = {
        PointF(static_cast<float>(cx) - s * 0.45f, static_cast<float>(cy) - s),
        PointF(static_cast<float>(cx) + s * 0.45f, static_cast<float>(cy)),
        PointF(static_cast<float>(cx) - s * 0.45f, static_cast<float>(cy) + s)
    };
    g.DrawLines(&pen, pts, 3);
}

} // namespace cpl::win
