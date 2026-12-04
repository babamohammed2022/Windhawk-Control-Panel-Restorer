#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace cpl::win { struct GdipIcon; }

namespace cpl::ui {

// Windows 7 Control Panel inspired palette with automatic High-Contrast system-color fallback.
struct Theme {
    UINT dpi = 96;
    bool high_contrast = false;

    // Header gradient (Win7 Control Panel cerulean-blue to teal-cyan)
    COLORREF header_top       = RGB(24, 84, 140);
    COLORREF header_mid       = RGB(35, 118, 178);
    COLORREF header_bottom    = RGB(22, 102, 146);
    COLORREF header_sheen     = RGB(62, 166, 198);
    COLORREF header_border    = RGB(16, 62, 104);
    COLORREF header_text      = RGB(255, 255, 255);
    COLORREF header_subtext   = RGB(214, 238, 250);

    // Command / breadcrumb bar
    COLORREF cmd_top          = RGB(242, 247, 252);
    COLORREF cmd_bottom       = RGB(223, 236, 247);
    COLORREF cmd_border       = RGB(176, 202, 224);
    COLORREF cmd_text         = RGB(30, 57, 91);

    // Left Control Panel sidebar (classic Win7 blue-cyan wash)
    COLORREF side_top         = RGB(238, 246, 252);
    COLORREF side_mid         = RGB(216, 235, 247);
    COLORREF side_bottom      = RGB(191, 221, 238);
    COLORREF side_border      = RGB(164, 194, 218);
    COLORREF side_heading     = RGB(0, 51, 102);
    COLORREF side_link        = RGB(0, 102, 204);
    COLORREF side_link_hover  = RGB(0, 68, 153);
    COLORREF side_hover_bg    = RGB(206, 229, 247);
    COLORREF side_hover_rim   = RGB(126, 178, 218);
    COLORREF side_active_bg   = RGB(194, 224, 246);
    COLORREF side_active_bar  = RGB(14, 107, 168);
    COLORREF side_rule        = RGB(175, 205, 228);

    // Workspace & cards
    COLORREF bg_window        = RGB(244, 248, 252);
    COLORREF bg_card          = RGB(255, 255, 255);
    COLORREF bg_card_hdr_top  = RGB(238, 246, 252);
    COLORREF bg_card_hdr_bot  = RGB(220, 235, 247);
    COLORREF card_border      = RGB(172, 196, 218);
    COLORREF text_primary     = RGB(24, 34, 46);
    COLORREF text_muted       = RGB(82, 98, 114);
    COLORREF text_section     = RGB(0, 51, 153); // Classic Win7 Control Panel green/blue heading

    // ListView row accents
    COLORREF row_alt          = RGB(246, 250, 253);
    COLORREF row_sel_bg       = RGB(209, 232, 250);
    COLORREF row_sel_text     = RGB(12, 34, 58);

    // Status text & notification banners
    COLORREF status_ok_fg     = RGB(19, 115, 51);
    COLORREF status_ok_bg     = RGB(235, 248, 240);
    COLORREF status_ok_rim    = RGB(118, 191, 147);
    COLORREF status_ok_bar    = RGB(27, 138, 72);

    COLORREF status_info_fg   = RGB(16, 86, 158);
    COLORREF status_info_bg   = RGB(232, 244, 253);
    COLORREF status_info_rim  = RGB(116, 173, 219);
    COLORREF status_info_bar  = RGB(24, 110, 178);

    COLORREF status_warn_fg   = RGB(138, 78, 0);
    COLORREF status_warn_bg   = RGB(255, 248, 224);
    COLORREF status_warn_rim  = RGB(217, 168, 62);
    COLORREF status_warn_bar  = RGB(198, 124, 10);

    COLORREF status_err_fg    = RGB(168, 28, 28);
    COLORREF status_err_bg    = RGB(254, 238, 238);
    COLORREF status_err_rim   = RGB(218, 126, 126);
    COLORREF status_err_bar   = RGB(190, 38, 38);

    COLORREF status_dis_fg    = RGB(94, 106, 118);

    // Primary Win7 glossy button
    COLORREF btn_pri_top      = RGB(64, 156, 222);
    COLORREF btn_pri_bot      = RGB(24, 104, 172);
    COLORREF btn_pri_hov_top  = RGB(82, 174, 238);
    COLORREF btn_pri_hov_bot  = RGB(32, 120, 192);
    COLORREF btn_pri_rim      = RGB(16, 76, 130);
    COLORREF btn_pri_dis_bg   = RGB(204, 214, 224);
    COLORREF btn_pri_dis_fg   = RGB(122, 134, 146);

    // Log drawer
    COLORREF log_bg           = RGB(247, 250, 253);
    COLORREF log_fg           = RGB(24, 42, 60);
    COLORREF log_hdr_top      = RGB(230, 240, 249);
    COLORREF log_hdr_bot      = RGB(212, 228, 242);

    // Owned GDI fonts & brushes
    HFONT font_ui          = nullptr; // 9pt regular
    HFONT font_ui_bold     = nullptr; // 9pt semibold/bold
    HFONT font_ui_small    = nullptr; // 8.2pt regular
    HFONT font_ui_sm_bold  = nullptr; // 8.2pt bold
    HFONT font_section     = nullptr; // 10pt bold
    HFONT font_title       = nullptr; // 13pt bold
    HFONT font_subtitle    = nullptr; // 8.8pt regular
    HFONT font_mono        = nullptr; // 8.5pt monospace

    HBRUSH br_window       = nullptr;
    HBRUSH br_card         = nullptr;
    HBRUSH br_log          = nullptr;
    HBRUSH br_side         = nullptr;
    HBRUSH br_warn_bg      = nullptr;

    ~Theme() { destroy_gdi(); }

    void rebuild(UINT new_dpi, bool is_high_contrast);
    void destroy_gdi();

    int sx(int px_at_96) const {
        return MulDiv(px_at_96, static_cast<int>(dpi), 96);
    }
};

// Query per-monitor DPI safely (Windows 10 1607+ GetDpiForWindow with GetDeviceCaps fallback).
UINT get_window_dpi_safe(HWND hwnd);

// GDI gradient fill helper using GradientFill (msimg32).
void fill_gradient_v(HDC hdc, const RECT& rc, COLORREF top, COLORREF bottom);
void fill_gradient_h(HDC hdc, const RECT& rc, COLORREF left, COLORREF right);
void draw_frame_rect(HDC hdc, const RECT& rc, COLORREF color);
void draw_round_box(HDC hdc, const RECT& rc, int radius, COLORREF fill, COLORREF border);

// Owner-draw helpers for Win7 sidebar link button and Win7 primary blue button (icons rendered via GDI+).
void paint_sidebar_button(HDC hdc, const RECT& rc, const wchar_t* text,
                          bool active, bool hovered, bool pressed, bool disabled,
                          bool focused, const win::GdipIcon* opt_icon, const Theme& th);
void paint_primary_button(HDC hdc, const RECT& rc, const wchar_t* text,
                          bool hovered, bool pressed, bool disabled,
                          bool focused, const win::GdipIcon* opt_icon, const Theme& th);
void paint_header_pill_button(HDC hdc, const RECT& rc, const wchar_t* text,
                              bool hovered, bool pressed, bool active,
                              bool focused, const Theme& th);

} // namespace cpl::ui
