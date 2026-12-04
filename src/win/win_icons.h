#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>

#include <string>

namespace cpl::win {

// RAII wrapper for GdiplusStartup / GdiplusShutdown. Instantiate once in wWinMain
// before creating windows and let it outlive all window/icon destruction.
class ScopedGdiPlus {
public:
    ScopedGdiPlus();
    ~ScopedGdiPlus();
    ScopedGdiPlus(const ScopedGdiPlus&) = delete;
    ScopedGdiPlus& operator=(const ScopedGdiPlus&) = delete;
    bool ok() const { return ok_; }
private:
    ULONG_PTR token_ = 0;
    bool ok_ = false;
};

// Dual-surface crisp 32-bit icon rendered via GDI+ (2x supersampled vector or
// high-resolution bicubic-resampled native icon):
// - hbmp_pargb: exact-size 32bpp premultiplied ARGB DIB for zero-artifact AlphaBlend()
// - hicon:      matching 32bpp straight-alpha HICON for WM_SETICON / dialogs / ImageList
struct GdipIcon {
    HICON hicon = nullptr;
    HBITMAP hbmp_pargb = nullptr;
    int width = 0;
    int height = 0;

    void reset();
    bool valid() const { return hbmp_pargb != nullptr || hicon != nullptr; }
};

// Status / UI / per-mod Aero vector glyph indices (drawn with GDI+ anti-aliasing).
enum ModIconIndex : int {
    ICON_APPLET_CLASSIC = 0,     // Classic Win7 Control Panel telemetry board
    ICON_APPLET_REDIRECT = 1,    // Redirect Settings -> Control Panel (gear + teal arrow + CPL)
    ICON_APPLET_EXTRA = 2,       // Control Panel Revival (CPL board + emerald refresh/unlock badge)
    ICON_STATUS_OK = 3,          // Emerald green check orb
    ICON_STATUS_DISABLED = 4,    // Silver pause orb
    ICON_STATUS_UPDATE = 5,      // Sky-blue up-arrow orb
    ICON_STATUS_WARN = 6,        // Amber rounded warning triangle
    ICON_STATUS_ERR = 7,         // Ruby error/conflict orb
    ICON_UAC_SHIELD = 8,         // Classic 4-quadrant beveled UAC shield
    // Distinct per-applet classic Win7 Aero vector icons (core 16)
    ICON_MOD_DISPLAY = 9,        // Widescreen Aero LCD monitor
    ICON_MOD_PERF = 10,          // Performance Experience Index tachometer gauge
    ICON_MOD_UPDATE = 11,        // Windows Update dual arrows + globe
    ICON_MOD_REGION = 12,        // Region globe + analog clock
    ICON_MOD_USER = 13,          // User account glossy Aero portrait
    ICON_MOD_HOMEGROUP = 14,     // HomeGroup cozy house + network pill
    ICON_MOD_FAMILY = 15,        // Family Safety silhouettes + gold shield
    ICON_MOD_LANGUAGE = 16,      // Language dual character tiles (A / 文)
    ICON_MOD_LOCATION = 17,      // Location map sheet + crimson pin
    ICON_MOD_BIOMETRIC = 18,     // Biometric fingerprint scanner pill
    ICON_MOD_DEFAULTS = 19,      // Default Programs window + golden star
    ICON_MOD_PLEASEWAIT = 20,    // Classic Win7 Aero Welcome / Please wait tile
    // Distinct icons for the 3 optional Windows 7 recreation mods
    ICON_MOD_NETWORK_FLYOUT = 21,// Win7 floating Aero network flyout (globe + signal bars)
    ICON_MOD_ACTION_CENTER = 22, // Classic Win7 waving Action Center flag (extracted PNG)
    ICON_MOD_UAC_PROMPT = 23,    // Classic Win7 Aero UAC shield (extracted PNG)
    // Crisp 16x16 sidebar tool link icons (shell32.dll native on Windows; GDI+ fallback)
    ICON_TOOL_DOWNLOAD = 24,     // Install Windhawk 2.0 (shell32.dll,-231)
    ICON_TOOL_SAVE = 25,         // Save backup (shell32.dll,-16761)
    ICON_TOOL_RESTORE = 26,      // Restore backup (shell32.dll,-16803)
    ICON_TOOL_SCRIPT = 27,       // Export script (shell32.dll,-153)
    ICON_TOOL_FOLDER = 28,       // Browse folder (shell32.dll,-5)
    ICON_MOD_TASKBAR_PROPS = 29, // Taskbar and Start Menu Properties (shell32.dll,-40)
    ICON_COUNT = 30
};

// Map a catalog mod ID to its dedicated GDI+ vector glyph index.
ModIconIndex icon_index_for_mod(const std::string& mod_id);

// Load the REAL Windows Control Panel icon (shell32.dll,-22 / imageres.dll,-27 /
// shell32.dll,-137 / control.exe,0) directly from the exact native RT_GROUP_ICON frame
// (supporting Windows 10 1903+/11 SystemResources\*.mun containers without double-scaling).
// Under Wine (stub icons) or if extraction fails, renders our 3x supersampled GDI+ icon.
GdipIcon create_real_control_panel_icon(HINSTANCE hinst, int resource_id, int size_px, bool is_wine);

// Legacy HICON convenience wrapper (caller must DestroyIcon).
HICON load_real_control_panel_icon(HINSTANCE hinst, int resource_id, int size_px, bool is_wine);

// Load a crisp icon for a specific Windhawk mod ID:
// - win7-uac-recreation: authentic Windows 7/8.1 UAC shield PNG extracted from
//   win7-action-center-recreation (16x16 pixel-hinted at <=16px; 64x64 bicubic above).
// - win7-action-center-recreation: authentic 32x32 waving blue Action Center flag PNG
//   extracted from win7-action-center-recreation.
// - All other 16 mods on real Windows (!is_wine): verified cross-version native icons
//   extracted from shell32.dll (.mun / System32) and companion system DLLs at exact
//   canonical RT_GROUP_ICON frame sizes (16/24/32/48/256), with blank-icon rejection
//   and crisp GDI+ badges where needed for instant distinction.
// - Under Wine or if a system DLL resource is missing: 3x supersampled GDI+ Aero vector icons.
GdipIcon create_mod_applet_icon(HINSTANCE hinst, int app_icon_res_id,
                                const std::string& mod_id, int size_px, bool is_wine);

// Render a crisp UI / status / sidebar tool icon using native shell32.dll / imageres.dll
// resources on real Windows (!is_wine) — and ALWAYS the extracted authentic Windows 7/8.1
// UAC shield PNG for ICON_UAC_SHIELD — with 3x supersampled GDI+ fallback.
GdipIcon create_ui_icon(ModIconIndex idx, int size_px, bool is_wine);

// Render the authentic extracted UAC shield PNG (for ICON_UAC_SHIELD), extracted Action
// Center flag PNG (for ICON_MOD_ACTION_CENTER), or a 3x supersampled GDI+ Aero vector glyph.
GdipIcon create_glyph_icon(ModIconIndex idx, int size_px);

// Standalone HICON helper for small buttons/dialogs (caller must DestroyIcon).
HICON create_glyph_hicon(ModIconIndex idx, int size_px);

// Blit a GdipIcon onto an HDC with full premultiplied per-pixel alpha (zero aliasing/fringe).
void draw_gdip_icon(HDC hdc, const GdipIcon& ic, int x, int y, int dst_size = 0);

// Create a crisp DPI-scaled 32-bit ARGB HIMAGELIST with classic Win7 GDI+ glyphs.
HIMAGELIST create_mod_imagelist(int icon_px);

// ── Reusable anti-aliased GDI+ UI vector helpers (for Win7 Aero polish in main_window) ──

void gdip_fill_round_rect(HDC hdc, const RECT& r, float radius,
                          COLORREF fill_rgb, BYTE fill_alpha,
                          COLORREF border_rgb = 0, BYTE border_alpha = 0, float border_w = 1.0f);

void gdip_fill_round_gradient(HDC hdc, const RECT& r, float radius,
                              COLORREF top_rgb, COLORREF bot_rgb,
                              COLORREF border_rgb, BYTE border_alpha = 255, float border_w = 1.0f,
                              bool aero_glass_gloss = false);

// Draw a crisp anti-aliased Windows 7 Aero checkbox (unchecked / checked / hover / disabled).
void gdip_draw_checkbox(HDC hdc, const RECT& r, bool checked, bool hover, bool disabled);

// Draw a smooth anti-aliased circular step orb (done = emerald + crisp checkmark, active = blue, idle = slate).
void gdip_draw_step_orb(HDC hdc, int cx, int cy, int diameter, bool done, bool active,
                        const wchar_t* num_label, HFONT num_font);

// Draw the soft diagonal Windows 7 Control Panel Aero glass sweep across the header banner.
void gdip_draw_header_aero_sheen(HDC hdc, const RECT& hdr);

// Draw a crisp anti-aliased right chevron (e.g., between steps 1 › 2 › 3).
void gdip_draw_chevron_right(HDC hdc, int cx, int cy, int size, COLORREF rgb);

} // namespace cpl::win
