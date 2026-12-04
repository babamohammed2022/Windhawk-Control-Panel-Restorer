#include "theme.h"
#include "../win/win_icons.h"
#include <algorithm>
#include <cstring>

namespace cpl::ui {

namespace {

bool font_exists(const wchar_t* face) {
    struct Probe { const wchar_t* target; bool found; } p{face, false};
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    HDC hdc = GetDC(nullptr);
    if (!hdc) return false;
    auto cb = [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) -> int {
        reinterpret_cast<Probe*>(lp)->found = true;
        return 0;
    };
    EnumFontFamiliesExW(hdc, &lf, cb, reinterpret_cast<LPARAM>(&p), 0);
    ReleaseDC(nullptr, hdc);
    return p.found;
}

const wchar_t* pick_ui_font_face() {
    static const wchar_t* cached = nullptr;
    if (cached) return cached;
    for (const wchar_t* f : {L"Segoe UI", L"Liberation Sans", L"DejaVu Sans", L"Tahoma"}) {
        if (font_exists(f)) { cached = f; return cached; }
    }
    cached = L"MS Shell Dlg 2";
    return cached;
}

const wchar_t* pick_mono_font_face() {
    static const wchar_t* cached = nullptr;
    if (cached) return cached;
    for (const wchar_t* f : {L"Consolas", L"DejaVu Sans Mono", L"Liberation Mono", L"Courier New"}) {
        if (font_exists(f)) { cached = f; return cached; }
    }
    cached = L"Courier New";
    return cached;
}

HFONT make_font(const wchar_t* face, float pt, int weight, UINT dpi) {
    LOGFONTW lf{};
    lf.lfHeight = -static_cast<LONG>((pt * static_cast<float>(dpi)) / 72.0f + 0.5f);
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfOutPrecision = OUT_DEFAULT_PRECIS;
    lf.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    lf.lfQuality = CLEARTYPE_QUALITY;
    lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    return CreateFontIndirectW(&lf);
}

} // namespace

UINT get_window_dpi_safe(HWND hwnd) {
    // 1. Windows 10 1607+ (GetDpiForWindow)
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 && hwnd) {
        auto fn = reinterpret_cast<GetDpiForWindowFn>(
            reinterpret_cast<void*>(GetProcAddress(u32, "GetDpiForWindow")));
        if (fn) {
            UINT d = fn(hwnd);
            if (d >= 72 && d <= 480) return d;
        }
    }
    // 2. Windows 8.1+ (GetDpiForMonitor via shcore.dll, dynamically loaded)
    if (hwnd) {
        using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
        HMODULE shcore = GetModuleHandleW(L"shcore.dll");
        bool owned = false;
        if (!shcore) {
            shcore = LoadLibraryW(L"shcore.dll");
            owned = (shcore != nullptr);
        }
        UINT mon_dpi = 0;
        if (shcore) {
            auto fn = reinterpret_cast<GetDpiForMonitorFn>(
                reinterpret_cast<void*>(GetProcAddress(shcore, "GetDpiForMonitor")));
            if (fn) {
                HMONITOR hmon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                UINT dx = 0, dy = 0;
                // MDT_EFFECTIVE_DPI == 0
                if (hmon && SUCCEEDED(fn(hmon, 0, &dx, &dy)) && dx >= 72 && dx <= 480) {
                    mon_dpi = dx;
                }
            }
            if (owned) FreeLibrary(shcore);
        }
        if (mon_dpi != 0) return mon_dpi;
    }
    // 3. Universal Win32 fallback (Vista / 7 / Wine / pre-window init)
    HDC hdc = GetDC(hwnd);
    UINT d = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
    if (hdc) ReleaseDC(hwnd, hdc);
    return (d >= 72 && d <= 480) ? d : 96;
}

void Theme::destroy_gdi() {
    auto del_f = [](HFONT& f) { if (f) { DeleteObject(f); f = nullptr; } };
    auto del_b = [](HBRUSH& b) { if (b) { DeleteObject(b); b = nullptr; } };
    del_f(font_ui);
    del_f(font_ui_bold);
    del_f(font_ui_small);
    del_f(font_ui_sm_bold);
    del_f(font_section);
    del_f(font_title);
    del_f(font_subtitle);
    del_f(font_mono);
    del_b(br_window);
    del_b(br_card);
    del_b(br_log);
    del_b(br_side);
    del_b(br_warn_bg);
}

void Theme::rebuild(UINT new_dpi, bool is_high_contrast) {
    destroy_gdi();
    dpi = std::clamp(new_dpi, 96u, 384u);
    high_contrast = is_high_contrast;

    if (high_contrast) {
        COLORREF win_bg = GetSysColor(COLOR_WINDOW);
        COLORREF win_fg = GetSysColor(COLOR_WINDOWTEXT);
        COLORREF btn_bg = GetSysColor(COLOR_BTNFACE);
        COLORREF btn_fg = GetSysColor(COLOR_BTNTEXT);
        COLORREF hi_bg  = GetSysColor(COLOR_HIGHLIGHT);
        COLORREF hi_fg  = GetSysColor(COLOR_HIGHLIGHTTEXT);
        COLORREF hot    = GetSysColor(COLOR_HOTLIGHT);
        COLORREF gray   = GetSysColor(COLOR_GRAYTEXT);

        header_top = header_mid = header_bottom = header_sheen = hi_bg;
        header_border = win_fg;
        header_text = header_subtext = hi_fg;

        cmd_top = cmd_bottom = btn_bg;
        cmd_border = win_fg;
        cmd_text = btn_fg;

        side_top = side_mid = side_bottom = win_bg;
        side_border = side_rule = win_fg;
        side_heading = win_fg;
        side_link = side_link_hover = hot;
        side_hover_bg = side_active_bg = hi_bg;
        side_hover_rim = side_active_bar = hi_fg;

        bg_window = btn_bg;
        bg_card = win_bg;
        bg_card_hdr_top = bg_card_hdr_bot = btn_bg;
        card_border = win_fg;
        text_primary = win_fg;
        text_muted = gray;
        text_section = hot;

        row_alt = win_bg;
        row_sel_bg = hi_bg;
        row_sel_text = hi_fg;

        status_ok_fg = status_info_fg = status_warn_fg = status_err_fg = win_fg;
        status_ok_bg = status_info_bg = status_warn_bg = status_err_bg = win_bg;
        status_ok_rim = status_info_rim = status_warn_rim = status_err_rim = win_fg;
        status_ok_bar = status_info_bar = status_warn_bar = status_err_bar = hi_bg;
        status_dis_fg = gray;

        btn_pri_top = btn_pri_bot = btn_pri_hov_top = btn_pri_hov_bot = hi_bg;
        btn_pri_rim = win_fg;
        btn_pri_dis_bg = btn_bg;
        btn_pri_dis_fg = gray;

        log_bg = win_bg;
        log_fg = win_fg;
        log_hdr_top = log_hdr_bot = btn_bg;
    } else {
        // Restore authentic Windows 7 Control Panel defaults
        *this = Theme{};
        dpi = std::clamp(new_dpi, 96u, 384u);
        high_contrast = false;
    }

    const wchar_t* ui_face = pick_ui_font_face();
    const wchar_t* mono_face = pick_mono_font_face();

    font_ui         = make_font(ui_face, 9.0f, FW_NORMAL, dpi);
    font_ui_bold    = make_font(ui_face, 9.0f, FW_SEMIBOLD, dpi);
    font_ui_small   = make_font(ui_face, 8.2f, FW_NORMAL, dpi);
    font_ui_sm_bold = make_font(ui_face, 8.2f, FW_BOLD, dpi);
    font_section    = make_font(ui_face, 9.6f, FW_BOLD, dpi);
    font_title      = make_font(ui_face, 13.0f, FW_SEMIBOLD, dpi);
    font_subtitle   = make_font(ui_face, 8.6f, FW_NORMAL, dpi);
    font_mono       = make_font(mono_face, 8.3f, FW_NORMAL, dpi);

    br_window  = CreateSolidBrush(bg_window);
    br_card    = CreateSolidBrush(bg_card);
    br_log     = CreateSolidBrush(log_bg);
    br_side    = CreateSolidBrush(side_mid);
    br_warn_bg = CreateSolidBrush(status_warn_bg);
}

void fill_gradient_v(HDC hdc, const RECT& rc, COLORREF top, COLORREF bottom) {
    if (rc.right <= rc.left || rc.bottom <= rc.top) return;
    TRIVERTEX tv[2]{};
    tv[0].x     = rc.left;
    tv[0].y     = rc.top;
    tv[0].Red   = static_cast<COLOR16>(GetRValue(top) << 8);
    tv[0].Green = static_cast<COLOR16>(GetGValue(top) << 8);
    tv[0].Blue  = static_cast<COLOR16>(GetBValue(top) << 8);
    tv[1].x     = rc.right;
    tv[1].y     = rc.bottom;
    tv[1].Red   = static_cast<COLOR16>(GetRValue(bottom) << 8);
    tv[1].Green = static_cast<COLOR16>(GetGValue(bottom) << 8);
    tv[1].Blue  = static_cast<COLOR16>(GetBValue(bottom) << 8);
    GRADIENT_RECT gr{0, 1};
    GradientFill(hdc, tv, 2, &gr, 1, GRADIENT_FILL_RECT_V);
}

void fill_gradient_h(HDC hdc, const RECT& rc, COLORREF left, COLORREF right) {
    if (rc.right <= rc.left || rc.bottom <= rc.top) return;
    TRIVERTEX tv[2]{};
    tv[0].x     = rc.left;
    tv[0].y     = rc.top;
    tv[0].Red   = static_cast<COLOR16>(GetRValue(left) << 8);
    tv[0].Green = static_cast<COLOR16>(GetGValue(left) << 8);
    tv[0].Blue  = static_cast<COLOR16>(GetBValue(left) << 8);
    tv[1].x     = rc.right;
    tv[1].y     = rc.bottom;
    tv[1].Red   = static_cast<COLOR16>(GetRValue(right) << 8);
    tv[1].Green = static_cast<COLOR16>(GetGValue(right) << 8);
    tv[1].Blue  = static_cast<COLOR16>(GetBValue(right) << 8);
    GRADIENT_RECT gr{0, 1};
    GradientFill(hdc, tv, 2, &gr, 1, GRADIENT_FILL_RECT_H);
}

void draw_frame_rect(HDC hdc, const RECT& rc, COLORREF color) {
    HBRUSH br = CreateSolidBrush(color);
    FrameRect(hdc, &rc, br);
    DeleteObject(br);
}

void draw_round_box(HDC hdc, const RECT& rc, int radius, COLORREF fill, COLORREF border) {
    // Win32 RoundRect takes ellipse diameter; convert cleanly to GDI+ corner radius.
    float rad = std::max(0.0f, static_cast<float>(radius) * 0.55f);
    win::gdip_fill_round_rect(hdc, rc, rad, fill, 255, border, 255, 1.0f);
}

void paint_sidebar_button(HDC hdc, const RECT& rc, const wchar_t* text,
                          bool active, bool hovered, bool pressed, bool disabled,
                          bool focused, const win::GdipIcon* opt_icon, const Theme& th) {
    // Match underlying vertical sidebar tone seamlessly
    fill_gradient_v(hdc, rc, th.side_mid, th.side_mid);

    if (!disabled && (active || hovered || pressed)) {
        COLORREF fill = active ? th.side_active_bg : (pressed ? th.side_active_bg : th.side_hover_bg);
        COLORREF rim  = th.side_hover_rim;
        RECT pill = rc;
        InflateRect(&pill, -th.sx(2), -1);
        draw_round_box(hdc, pill, th.sx(4), fill, rim);
        if (active) {
            RECT bar = {pill.left + 1, pill.top + 2, pill.left + th.sx(4), pill.bottom - 2};
            HBRUSH b = CreateSolidBrush(th.side_active_bar);
            FillRect(hdc, &bar, b);
            DeleteObject(b);
        }
    }

    int left_pad = th.sx(10);
    if (opt_icon && opt_icon->valid()) {
        int isz = th.sx(16);
        int iy = rc.top + (rc.bottom - rc.top - isz) / 2;
        win::draw_gdip_icon(hdc, *opt_icon, rc.left + left_pad, iy, isz);
        left_pad += isz + th.sx(6);
    }

    RECT trc = {rc.left + left_pad, rc.top, rc.right - th.sx(6), rc.bottom};
    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ old_f = SelectObject(hdc, active ? th.font_ui_sm_bold : th.font_ui_small);
    COLORREF fg = disabled ? th.text_muted
                : (th.high_contrast && (active || hovered)) ? GetSysColor(COLOR_HIGHLIGHTTEXT)
                : (active ? th.side_heading : (hovered ? th.side_link_hover : th.side_link));
    SetTextColor(hdc, fg);
    DrawTextW(hdc, text, -1, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(hdc, old_f);

    if (focused && !disabled) {
        RECT frc = rc;
        InflateRect(&frc, -th.sx(3), -2);
        DrawFocusRect(hdc, &frc);
    }
}

void paint_primary_button(HDC hdc, const RECT& rc, const wchar_t* text,
                          bool hovered, bool pressed, bool disabled,
                          bool focused, const win::GdipIcon* opt_icon, const Theme& th) {
    if (disabled) {
        win::gdip_fill_round_rect(hdc, rc, static_cast<float>(th.sx(4)),
                                  th.btn_pri_dis_bg, 255, th.card_border, 255, 1.0f);
    } else if (th.high_contrast) {
        win::gdip_fill_round_rect(hdc, rc, static_cast<float>(th.sx(3)),
                                  GetSysColor(COLOR_HIGHLIGHT), 255, GetSysColor(COLOR_WINDOWTEXT), 255, 1.0f);
    } else {
        COLORREF top = pressed ? th.btn_pri_bot : (hovered ? th.btn_pri_hov_top : th.btn_pri_top);
        COLORREF bot = pressed ? th.btn_pri_top : (hovered ? th.btn_pri_hov_bot : th.btn_pri_bot);
        win::gdip_fill_round_gradient(hdc, rc, static_cast<float>(th.sx(4)),
                                      top, bot, th.btn_pri_rim, 255, 1.0f, !pressed);
    }

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ old_f = SelectObject(hdc, th.font_ui_bold);
    SetTextColor(hdc, disabled ? th.btn_pri_dis_fg : RGB(255, 255, 255));

    RECT trc = rc;
    if (opt_icon && opt_icon->valid()) {
        int isz = th.sx(16);
        SIZE tsz{};
        GetTextExtentPoint32W(hdc, text, static_cast<int>(wcslen(text)), &tsz);
        int total_w = isz + th.sx(6) + tsz.cx;
        int start_x = rc.left + std::max(th.sx(8), (static_cast<int>(rc.right - rc.left) - total_w) / 2);
        int iy = rc.top + (rc.bottom - rc.top - isz) / 2;
        win::draw_gdip_icon(hdc, *opt_icon, start_x, iy, isz);
        trc.left = start_x + isz + th.sx(6);
        DrawTextW(hdc, text, -1, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    } else {
        DrawTextW(hdc, text, -1, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    SelectObject(hdc, old_f);

    if (focused && !disabled) {
        RECT frc = rc;
        InflateRect(&frc, -3, -3);
        DrawFocusRect(hdc, &frc);
    }
}

void paint_header_pill_button(HDC hdc, const RECT& rc, const wchar_t* text,
                              bool hovered, bool pressed, bool active,
                              bool focused, const Theme& th) {
    COLORREF top = th.high_contrast ? GetSysColor(COLOR_BTNFACE)
                 : active  ? RGB(56, 152, 206)
                 : pressed ? RGB(20, 72, 116)
                 : hovered ? RGB(48, 138, 194)
                           : RGB(28, 96, 148);
    COLORREF bot = th.high_contrast ? GetSysColor(COLOR_BTNFACE)
                 : active  ? RGB(32, 116, 170)
                 : pressed ? RGB(26, 92, 144)
                 : hovered ? RGB(30, 108, 162)
                           : RGB(20, 76, 122);
    COLORREF rim = th.high_contrast ? GetSysColor(COLOR_WINDOWTEXT) : RGB(134, 202, 238);

    // Fill outer corners cleanly with surrounding header tone so rounded button edges stay silky
    if (!th.high_contrast) {
        fill_gradient_v(hdc, rc, th.header_mid, th.header_mid);
    }
    win::gdip_fill_round_gradient(hdc, rc, static_cast<float>(th.sx(4)),
                                  top, bot, rim, 230, 1.0f, !th.high_contrast && !pressed);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ old_f = SelectObject(hdc, active ? th.font_ui_sm_bold : th.font_ui_small);
    SetTextColor(hdc, th.high_contrast ? GetSysColor(COLOR_BTNTEXT) : RGB(255, 255, 255));
    RECT trc = rc;
    DrawTextW(hdc, text, -1, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, old_f);

    if (focused) {
        RECT frc = rc;
        InflateRect(&frc, -2, -2);
        DrawFocusRect(hdc, &frc);
    }
}

} // namespace cpl::ui
