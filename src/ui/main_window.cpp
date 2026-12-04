#include "main_window.h"
#include "../../res/resource.h"
#include "../core/text_util.h"
#include "../win/downloader.h"
#include "../win/os_info.h"
#include "../win/process_runner.h"
#include "../win/seh_guard.h"
#include "../win/win_icons.h"
#include "../win/windhawk_detect.h"

#include <shellapi.h>
#include <shlobj.h>
#include <uxtheme.h>
#include <windowsx.h>
#include <algorithm>
#include <cstdio>
#include <sstream>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

namespace cpl::ui {

namespace {

constexpr const wchar_t* kMainWndClass = L"WindhawkControlPanelRestorerWnd";

enum : UINT {
    WM_APP_LOG_LINE        = WM_APP + 100,
    WM_APP_PROGRESS        = WM_APP + 101,
    WM_APP_REFRESH_DONE    = WM_APP + 102,
    WM_APP_PLAN_DONE       = WM_APP + 103,
    WM_APP_INSTALLER_DONE  = WM_APP + 104,
    WM_APP_BACKUP_DONE     = WM_APP + 105
};

enum CtrlId : int {
    IDC_LANG_IT = 1001,
    IDC_LANG_EN,
    IDC_BTN_REFRESH,
    IDC_BTN_ABOUT,
    IDC_EDIT_SEARCH,

    IDC_NAV_ALL,
    IDC_NAV_AVAILABLE,
    IDC_NAV_INSTALLED,
    IDC_NAV_WARNINGS,
    IDC_NAV_OPTIONAL,

    IDC_TOOL_INSTALL_WH,
    IDC_TOOL_BACKUP,
    IDC_TOOL_RESTORE,
    IDC_TOOL_EXPORT,
    IDC_TOOL_BROWSE_WH,
    IDC_TOOL_ELEVATE,
    IDC_TOOL_OPEN_CPL,

    IDC_BANNER_PRIMARY,
    IDC_BANNER_SECONDARY,

    IDC_PRE_SAFE,
    IDC_PRE_APPLETS,
    IDC_PRE_CLEAR,

    IDC_LIST_MODS,
    IDC_EDIT_DETAIL,
    IDC_CHK_TECH_DETAILS,
    IDC_BTN_MOD_COMPANION,
    IDC_BTN_MOD_SINGLE_INST,
    IDC_BTN_MOD_TOGGLE,
    IDC_BTN_MOD_REMOVE,
    IDC_BTN_MOD_LAUNCH,
    IDC_BTN_MOD_WEB,

    IDC_LBL_SELECTION,
    IDC_PROGRESS,
    IDC_BTN_APPLY,
    IDC_BTN_CANCEL,

    IDC_LOG_TOGGLE,
    IDC_LOG_COPY,
    IDC_LOG_SAVE,
    IDC_LOG_CLEAR,
    IDC_EDIT_LOG,
    IDC_STATUS_BAR
};

// Friendly human-readable titles & crisp 1-line descriptions for every user
struct FriendlyCopy {
    const char* id;
    const char* title_it;
    const char* title_en;
    const char* sub_it;
    const char* sub_en;
};

const FriendlyCopy kFriendlyTable[] = {
    {"win7-legacy-applet-restorer",
     "Applet classiche di Vista e Windows 7", "Classic Vista & Windows 7 Applets",
     "Mostra di nuovo i collegamenti e le voci classiche nascoste",
     "Restores hidden classic Control Panel links and legacy pages"},
    {"win7-display-control-panel-restorer",
     "Schermo classico", "Classic Display Settings",
     "Dimensione testo, ClearType e personalizzazione schermo Win 7",
     "Classic text scaling, ClearType and display customization"},
    {"performance-info-tools-restorer",
     "Prestazioni e strumenti", "Performance Information & Tools",
     "Ripristina la pagina indice prestazioni e strumenti di Windows 7",
     "Brings back the Windows Experience Index and tools page"},
    {"windows-update-control-panel-restorer",
     "Windows Update classico", "Classic Windows Update",
     "Rimette la pagina classica degli aggiornamenti di Windows 8.1",
     "Restores the classic Windows Update Control Panel page"},
    {"win7-intl-control-panel-restorer",
     "Paese e lingua (Windows 7)", "Region and Language (Win 7)",
     "Finestra classica per formati data, valuta e tastiera",
     "Classic dialog for date, currency and keyboard formats"},
    {"win7-user-account-page-restorer",
     "Account utente", "User Accounts",
     "Pagina classica per gestire password, tipo account e immagine",
     "Classic page to manage passwords, account type and picture"},
    {"win11-home-group-restorer",
     "Gruppo Home (solo estetico)", "HomeGroup (visual only)",
     "Mostra la pagina classica di Gruppo Home a scopo visivo",
     "Displays the classic HomeGroup page for visual nostalgia"},
    {"win8-family-safety-applet-restorer",
     "Controllo genitori / Family Safety", "Parental Controls / Family Safety",
     "Ripristina la pagina classica sicurezza famiglia (usa svchost)",
     "Restores the classic Family Safety page (uses svchost)"},
    {"language-applet-restorer",
     "Lingua (Windows 10 classico)", "Language (Classic Win 10)",
     "Aggiungi lingue e layout tastiera dalla vecchia finestra",
     "Add languages and keyboard layouts in the classic window"},
    {"win81-location-settings-restorer",
     "Impostazioni posizione", "Location Settings",
     "Ripristina il pannello classico per i servizi di posizione",
     "Restores the classic Windows location settings applet"},
    {"win7-biometric-devices-restorer",
     "Dispositivi biometrici", "Biometric Devices",
     "Mostra il pannello classico lettori impronte (usa svchost)",
     "Shows the classic fingerprint/biometric applet (uses svchost)"},
    {"win7-default-programs-applet-restorer",
     "Programmi predefiniti", "Default Programs",
     "Scegli browser e app predefinite dalla schermata classica",
     "Pick default apps and file types in the classic window"},
    {"control-panel-revival",
     "Sblocco Pannello di controllo", "Unblock Control Panel Pages",
     "Impedisce a Windows di deviare verso le nuove Impostazioni",
     "Stops Windows from redirecting classic links to Settings"},
    {"win7-please-wait-restorer",
     "Schermata \"Attendere...\"", "Classic \"Please Wait\" Screen",
     "Ripristina lo stile classico durante il cambio tema o colore",
     "Restores the classic overlay while switching themes/colors"},
    {"settings-to-control-panel",
     "Reindirizza Impostazioni al Pannello", "Redirect Settings to Control Panel",
     "Apre automaticamente il Pannello classico al posto di Impostazioni",
     "Automatically opens Control Panel instead of modern Settings"},
    // 3 optional Windows 7/8.1/10 shell/flyout/UAC recreation mods
    {"win7-network-flyout-recreation",
     "Flyout Rete (stile Windows 7)", "Network Flyout (Windows 7 style)",
     "Menu rete classico nella tray e mappa Centro connessioni di rete",
     "Classic Windows 7 network tray flyout & Network Center map"},
    {"win7-action-center-recreation",
     "Centro operativo (Win 7/8.1)", "Action Center (Win 7/8.1 style)",
     "Bandierina e flyout sicurezza + link Risoluzione problemi / Ripristino",
     "Classic Action Center flag & flyout + Troubleshooting / Recovery links"},
    {"win7-uac-recreation",
     "Finestra UAC (Win 7/8.1/10)", "UAC Prompt (Win 7/8.1/10 style)",
     "Ricrea l'aspetto del prompt UAC (5 temi, richiede consent.exe)",
     "Recreates classic UAC elevation dialog (5 skins, needs consent.exe)"},
};

const FriendlyCopy* find_friendly(const std::string& id) {
    for (const auto& f : kFriendlyTable) {
        if (id == f.id) return &f;
    }
    return nullptr;
}

std::string friendly_title(const catalog::ModEntry& m, i18n::Lang lang) {
    if (const auto* f = find_friendly(m.id)) {
        return lang == i18n::Lang::IT ? f->title_it : f->title_en;
    }
    return m.display_name;
}

std::string friendly_sub(const catalog::ModEntry& m, i18n::Lang lang) {
    if (const auto* f = find_friendly(m.id)) {
        return lang == i18n::Lang::IT ? f->sub_it : f->sub_en;
    }
    return i18n::tr(lang, m.summary);
}

struct RefreshPayload {
    cli::WindhawkInstall install;
    std::map<std::string, cli::InstalledModState> mods;
    bool cli_ok = false;
    bool needs_uac = false;
    std::string error_text;
};

struct PlanResultPayload {
    std::string op_title;
    int total_exec = 0;
    int succeeded = 0;
    int failed = 0;
    int skipped = 0;
    bool cancelled = false;
    bool restart_required = false;
    bool needs_uac = false;
    std::vector<std::string> error_lines;
};

struct InstallerPayload {
    bool downloaded = false;
    bool sha_verified = false;
    bool sha_mismatch = false;
    bool cancelled = false;
    std::wstring file_path;
    std::string computed_sha;
    std::string expected_sha;
    win::AuthenticodeResult auth;
    InstallWindhawkChoice choice;
    std::string error_text;
};

struct BackupPayload {
    bool is_import = false;
    bool ok = false;
    bool cancelled = false;
    bool needs_uac = false;
    bool restart_required = false;
    std::string summary;
};

bool is_sidebar_ctrl(int id) { return id >= IDC_NAV_ALL && id <= IDC_TOOL_OPEN_CPL; }
bool is_header_pill_ctrl(int id) { return id >= IDC_LANG_IT && id <= IDC_BTN_ABOUT; }
bool is_preset_pill_ctrl(int id) { return id >= IDC_PRE_SAFE && id <= IDC_PRE_CLEAR; }

COLORREF lerp_color(COLORREF a, COLORREF b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return RGB(
        static_cast<BYTE>(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
        static_cast<BYTE>(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
        static_cast<BYTE>(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

std::string to_crlf(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 64);
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\n' && (i == 0 || s[i - 1] != '\r')) out.push_back('\r');
        out.push_back(s[i]);
    }
    return out;
}

std::string get_default_backup_dir() {
    wchar_t docs[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, docs))) {
        return text::wide_to_utf8(std::wstring(docs) + L"\\WindhawkControlPanelRestorer-Backups");
    }
    wchar_t tmp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp);
    return text::wide_to_utf8(std::wstring(tmp) + L"WindhawkControlPanelRestorer-Backups");
}

void ensure_dir_exists_utf8(const std::string& dir_utf8) {
    if (!dir_utf8.empty()) {
        SHCreateDirectoryExW(nullptr, text::utf8_to_wide(dir_utf8).c_str(), nullptr);
    }
}

bool write_utf8_file(const std::string& path_utf8, const std::string& content, bool with_bom) {
    HANDLE h = CreateFileW(text::utf8_to_wide(path_utf8).c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = TRUE;
    if (with_bom) {
        static const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
        ok = WriteFile(h, bom, 3, &written, nullptr);
    }
    if (ok && !content.empty()) {
        ok = WriteFile(h, content.data(), static_cast<DWORD>(content.size()), &written, nullptr)
             && written == content.size();
    }
    CloseHandle(h);
    return ok != FALSE;
}

void post_log(HWND hwnd, const std::string& msg) {
    if (!hwnd || !IsWindow(hwnd)) return;
    auto* s = new std::string("[" + win::make_log_time() + "] " + msg);
    if (!PostMessageW(hwnd, WM_APP_LOG_LINE, 0, reinterpret_cast<LPARAM>(s))) delete s;
}

void post_progress(HWND hwnd, int pct, const std::string& status = "") {
    if (!hwnd || !IsWindow(hwnd)) return;
    std::string* s = status.empty() ? nullptr : new std::string(status);
    if (!PostMessageW(hwnd, WM_APP_PROGRESS, static_cast<WPARAM>(std::clamp(pct, 0, 100)),
                      reinterpret_cast<LPARAM>(s))) {
        delete s;
    }
}

void draw_pill(HDC hdc, const RECT& rc, const std::wstring& txt, COLORREF bg, COLORREF rim, COLORREF fg, HFONT font, int rad) {
    win::gdip_fill_round_rect(hdc, rc, static_cast<float>(rad), bg, 255, rim, 255, 1.0f);
    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ of = SelectObject(hdc, font);
    SetTextColor(hdc, fg);
    RECT tr = rc;
    DrawTextW(hdc, txt.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, of);
}

void draw_checkbox(HDC hdc, const RECT& rc, bool checked, bool hovered, const Theme& th) {
    if (!th.high_contrast) {
        win::gdip_draw_checkbox(hdc, rc, checked, hovered, false);
        return;
    }
    COLORREF fill = GetSysColor(COLOR_WINDOW);
    COLORREF rim  = GetSysColor(COLOR_WINDOWTEXT);
    win::gdip_fill_round_rect(hdc, rc, static_cast<float>(th.sx(2)), fill, 255, rim, 255, 1.2f);
    if (checked) {
        HPEN pen = CreatePen(PS_SOLID, 2, GetSysColor(COLOR_WINDOWTEXT));
        HGDIOBJ op = SelectObject(hdc, pen);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        MoveToEx(hdc, rc.left + w / 4, rc.top + h / 2, nullptr);
        LineTo(hdc, rc.left + w * 45 / 100, rc.top + h * 72 / 100);
        LineTo(hdc, rc.left + w * 78 / 100, rc.top + h * 28 / 100);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
}

void paint_preset_pill(HDC hdc, const RECT& rc, const wchar_t* text, bool accent,
                       bool hovered, bool pressed, bool focused, const Theme& th) {
    COLORREF top, bot, rim, fg;
    if (th.high_contrast) {
        top = bot = GetSysColor(COLOR_BTNFACE);
        rim = GetSysColor(COLOR_WINDOWTEXT);
        fg  = GetSysColor(COLOR_BTNTEXT);
    } else if (accent) {
        top = pressed ? RGB(204, 232, 250) : (hovered ? RGB(224, 242, 255) : RGB(214, 236, 252));
        bot = pressed ? RGB(222, 240, 252) : (hovered ? RGB(192, 224, 248) : RGB(182, 218, 245));
        rim = RGB(96, 158, 208);
        fg  = RGB(12, 66, 122);
    } else {
        top = pressed ? RGB(228, 236, 244) : (hovered ? RGB(248, 252, 255) : RGB(246, 249, 253));
        bot = pressed ? RGB(242, 246, 250) : (hovered ? RGB(226, 238, 248) : RGB(226, 234, 242));
        rim = hovered ? RGB(116, 166, 206) : RGB(172, 192, 212);
        fg  = RGB(32, 54, 78);
    }
    if (!th.high_contrast) {
        fill_gradient_v(hdc, rc, th.bg_card_hdr_top, th.bg_card_hdr_bot);
    }
    win::gdip_fill_round_gradient(hdc, rc, static_cast<float>(th.sx(4)),
                                  top, bot, rim, 255, 1.0f, !th.high_contrast && !pressed);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ of = SelectObject(hdc, accent ? th.font_ui_sm_bold : th.font_ui_small);
    SetTextColor(hdc, fg);
    RECT tr = rc;
    DrawTextW(hdc, text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(hdc, of);

    if (focused) {
        RECT fr = rc; InflateRect(&fr, -2, -2);
        DrawFocusRect(hdc, &fr);
    }
}

} // namespace

MainWindow::MainWindow(const AppStartupOptions& opts)
    : startup_(opts) {
    host_ = win::detect_host_environment();
    lang_ = opts.lang_overridden ? opts.lang : win::detect_default_ui_language();
    log_expanded_ = !opts.start_log_collapsed;
    default_backup_dir_ = get_default_backup_dir();
    cancel_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    const auto& cat = catalog::get_catalog();
    if (!cat.empty()) focused_mod_id_ = cat.front().id;
}

MainWindow::~MainWindow() {
    win::seh::set_fault_notify_callback(nullptr, nullptr);
    wait_and_cleanup_worker();
    destroy_mod_icons();
    if (cancel_event_) { CloseHandle(cancel_event_); cancel_event_ = nullptr; }
    icon_shield_.reset();
    icon_banner_.reset();
    icon_app_hdr_.reset();
    icon_tool_install_.reset();
    icon_tool_backup_.reset();
    icon_tool_restore_.reset();
    icon_tool_export_.reset();
    icon_tool_browse_.reset();
    icon_tool_cpl_.reset();
    if (hicon_app_big_) { DestroyIcon(hicon_app_big_); hicon_app_big_ = nullptr; }
    if (hicon_app_small_) { DestroyIcon(hicon_app_small_); hicon_app_small_ = nullptr; }
}

void MainWindow::destroy_mod_icons() {
    for (auto& [k, ic] : mod_icons_28_) ic.reset();
    for (auto& [k, ic] : mod_icons_36_) ic.reset();
    mod_icons_28_.clear();
    mod_icons_36_.clear();
}

bool MainWindow::create(HINSTANCE hinst, int show_cmd) {
    hinst_ = hinst;

    UINT init_dpi = get_window_dpi_safe(nullptr);
    th_.rebuild(init_dpi, win::is_high_contrast_enabled());

    // Load the REAL Windows Control Panel icon (high-res 256px bicubic-resampled via GDI+)
    // or our 3x supersampled GDI+ Windows 7 Control Panel vector icon under Wine / fallback.
    hicon_app_big_   = win::load_real_control_panel_icon(hinst_, IDI_APP_ICON, 32, host_.is_wine);
    hicon_app_small_ = win::load_real_control_panel_icon(hinst_, IDI_APP_ICON, 16, host_.is_wine);
    if (!hicon_app_big_) {
        hicon_app_big_ = static_cast<HICON>(LoadImageW(hinst_, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    }
    if (!hicon_app_small_) {
        hicon_app_small_ = static_cast<HICON>(LoadImageW(hinst_, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    }
    icon_app_hdr_    = win::create_real_control_panel_icon(hinst_, IDI_APP_ICON, th_.sx(48), host_.is_wine);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc_static;
    wc.hInstance = hinst_;
    wc.hIcon = hicon_app_big_;
    wc.hIconSm = hicon_app_small_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kMainWndClass;
    RegisterClassExW(&wc);

    int init_w = th_.sx(1160);
    int init_h = th_.sx(740);
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int wa_w = wa.right - wa.left;
    int wa_h = wa.bottom - wa.top;
    if (init_w > wa_w - 24) init_w = std::max(840, wa_w - 24);
    if (init_h > wa_h - 24) init_h = std::max(580, wa_h - 24);
    int x = wa.left + (wa_w - init_w) / 2;
    int y = wa.top + (wa_h - init_h) / 2;

    std::wstring title = L"Windhawk Control Panel Restorer";

    hwnd_ = CreateWindowExW(
        WS_EX_APPWINDOW, kMainWndClass, title.c_str(),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        x, y, init_w, init_h,
        nullptr, nullptr, hinst_, this);
    if (!hwnd_) return false;

    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hicon_app_big_));
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hicon_app_small_));

    win::seh::set_crash_ui_language(lang_ == i18n::Lang::IT);
    win::seh::set_fault_notify_callback([](const win::seh::FaultInfo& fi, void* user) {
        auto* mw = static_cast<MainWindow*>(user);
        if (!mw || !mw->hwnd() || !IsWindow(mw->hwnd())) return;
        bool it = (mw->lang_ == i18n::Lang::IT);
        post_log(mw->hwnd(), win::seh::format_fault_summary(fi, it));
    }, this);

    ShowWindow(hwnd_, show_cmd);
    UpdateWindow(hwnd_);

    start_refresh_worker();
    return true;
}

LRESULT CALLBACK MainWindow::wnd_proc_static(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = cs ? static_cast<MainWindow*>(cs->lpCreateParams) : nullptr;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self) self->hwnd_ = hwnd;
        return TRUE;
    }
    self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    LRESULT ret = 0;
    bool ok = win::seh::run("MainWindow::wnd_proc", [&]() {
        ret = self->wnd_proc(msg, wp, lp);
    });
    if (!ok) {
        // Prevent infinite WM_PAINT / WM_ERASEBKGND repaint fault storms.
        if (msg == WM_PAINT) ValidateRect(hwnd, nullptr);
        if (msg == WM_DESTROY || msg == WM_NCDESTROY) return 0;
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return ret;
}

LRESULT CALLBACK MainWindow::hover_btn_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                                UINT_PTR, DWORD_PTR ref) {
    LRESULT ret = 0;
    bool ok = win::seh::run("hover_btn_subclass", [&]() {
        auto* self = reinterpret_cast<MainWindow*>(ref);
        if (self) {
            if (msg == WM_MOUSEMOVE) {
                if (self->hovered_btn_ != hwnd) {
                    HWND prev = self->hovered_btn_;
                    self->hovered_btn_ = hwnd;
                    if (prev && IsWindow(prev)) InvalidateRect(prev, nullptr, FALSE);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
                    TrackMouseEvent(&tme);
                }
            } else if (msg == WM_MOUSELEAVE) {
                if (self->hovered_btn_ == hwnd) {
                    self->hovered_btn_ = nullptr;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
        }
        ret = DefSubclassProc(hwnd, msg, wp, lp);
    });
    return ok ? ret : DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT CALLBACK MainWindow::mod_list_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                               UINT_PTR, DWORD_PTR ref) {
    LRESULT ret = 0;
    bool ok = win::seh::run("mod_list_subclass", [&]() {
        auto* self = reinterpret_cast<MainWindow*>(ref);
        if (!self) { ret = DefSubclassProc(hwnd, msg, wp, lp); return; }

        if (msg == WM_LBUTTONDOWN && !self->busy_) {
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            DWORD hit = static_cast<DWORD>(SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, MAKELPARAM(x, y)));
            int idx = LOWORD(hit);
            bool outside = HIWORD(hit) != 0;
            if (!outside && idx >= 0 && idx < static_cast<int>(self->visible_mod_ids_.size())) {
                SetFocus(hwnd);
                SendMessageW(hwnd, LB_SETCURSEL, idx, 0);
                self->focused_mod_id_ = self->visible_mod_ids_[static_cast<size_t>(idx)];
                // Clicking on the generous left checkbox zone toggles selection immediately!
                if (x <= self->th_.sx(42)) {
                    self->toggle_mod_checked(self->focused_mod_id_);
                    ret = 0;
                    return;
                }
                self->update_detail_pane();
                InvalidateRect(hwnd, nullptr, FALSE);
                ret = 0;
                return;
            }
        } else if (msg == WM_LBUTTONDBLCLK && !self->busy_) {
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            DWORD hit = static_cast<DWORD>(SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, MAKELPARAM(x, y)));
            int idx = LOWORD(hit);
            if (HIWORD(hit) == 0 && idx >= 0 && idx < static_cast<int>(self->visible_mod_ids_.size())) {
                self->toggle_mod_checked(self->visible_mod_ids_[static_cast<size_t>(idx)]);
                ret = 0;
                return;
            }
        } else if (msg == WM_KEYDOWN && wp == VK_SPACE && !self->busy_) {
            int idx = static_cast<int>(SendMessageW(hwnd, LB_GETCURSEL, 0, 0));
            if (idx >= 0 && idx < static_cast<int>(self->visible_mod_ids_.size())) {
                self->toggle_mod_checked(self->visible_mod_ids_[static_cast<size_t>(idx)]);
                ret = 0;
                return;
            }
        } else if (msg == WM_MOUSEMOVE) {
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            DWORD hit = static_cast<DWORD>(SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, MAKELPARAM(x, y)));
            int idx = (HIWORD(hit) == 0) ? static_cast<int>(LOWORD(hit)) : -1;
            if (idx != self->hovered_row_) {
                int old_r = self->hovered_row_;
                self->hovered_row_ = idx;
                RECT rr{};
                if (old_r >= 0 && SendMessageW(hwnd, LB_GETITEMRECT, old_r, reinterpret_cast<LPARAM>(&rr)) != LB_ERR)
                    InvalidateRect(hwnd, &rr, FALSE);
                if (idx >= 0 && SendMessageW(hwnd, LB_GETITEMRECT, idx, reinterpret_cast<LPARAM>(&rr)) != LB_ERR)
                    InvalidateRect(hwnd, &rr, FALSE);
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
            }
        } else if (msg == WM_MOUSELEAVE) {
            if (self->hovered_row_ >= 0) {
                int old_r = self->hovered_row_;
                self->hovered_row_ = -1;
                RECT rr{};
                if (SendMessageW(hwnd, LB_GETITEMRECT, old_r, reinterpret_cast<LPARAM>(&rr)) != LB_ERR)
                    InvalidateRect(hwnd, &rr, FALSE);
            }
        }
        ret = DefSubclassProc(hwnd, msg, wp, lp);
    });
    return ok ? ret : DefSubclassProc(hwnd, msg, wp, lp);
}

void MainWindow::create_controls() {
    auto mk = [&](const wchar_t* cls, DWORD style, DWORD ex_style, int id) -> HWND {
        return CreateWindowExW(ex_style, cls, L"", WS_CHILD | WS_VISIBLE | style,
                               0, 0, 10, 10, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                               hinst_, nullptr);
    };
    auto mk_owner_btn = [&](int id) -> HWND {
        HWND b = mk(L"BUTTON", BS_OWNERDRAW | WS_TABSTOP, 0, id);
        SetWindowSubclass(b, hover_btn_subclass, 1, reinterpret_cast<DWORD_PTR>(this));
        return b;
    };

    // Header pill buttons (clean & minimal)
    hBtnLangIT_  = mk_owner_btn(IDC_LANG_IT);
    hBtnLangEN_  = mk_owner_btn(IDC_LANG_EN);
    hBtnRefresh_ = mk_owner_btn(IDC_BTN_REFRESH);
    hBtnAbout_   = mk_owner_btn(IDC_BTN_ABOUT);

    // Search box in step bar
    hEditSearch_ = mk(L"EDIT", ES_AUTOHSCROLL | WS_TABSTOP, WS_EX_CLIENTEDGE, IDC_EDIT_SEARCH);

    // Streamlined Sidebar task links (2 tidy sections instead of clutter!)
    hNavAll_       = mk_owner_btn(IDC_NAV_ALL);
    hNavAvailable_ = mk_owner_btn(IDC_NAV_AVAILABLE);
    hNavInstalled_ = mk_owner_btn(IDC_NAV_INSTALLED);
    hNavWarnings_  = mk_owner_btn(IDC_NAV_WARNINGS);
    hNavOptional_  = mk_owner_btn(IDC_NAV_OPTIONAL);

    hToolInstallWh_ = mk_owner_btn(IDC_TOOL_INSTALL_WH);
    hToolBackup_    = mk_owner_btn(IDC_TOOL_BACKUP);
    hToolRestore_   = mk_owner_btn(IDC_TOOL_RESTORE);
    hToolExport_    = mk_owner_btn(IDC_TOOL_EXPORT);
    hToolBrowseWh_  = mk_owner_btn(IDC_TOOL_BROWSE_WH);
    hToolElevate_   = mk_owner_btn(IDC_TOOL_ELEVATE);
    hToolOpenCpl_   = mk_owner_btn(IDC_TOOL_OPEN_CPL);

    // Status Banner buttons
    hBtnBannerPrimary_   = mk_owner_btn(IDC_BANNER_PRIMARY);
    hBtnBannerSecondary_ = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_BANNER_SECONDARY);

    // One-click Preset Toolbar right above the list
    hBtnPreSafe_    = mk_owner_btn(IDC_PRE_SAFE);
    hBtnPreApplets_ = mk_owner_btn(IDC_PRE_APPLETS);
    hBtnPreClear_   = mk_owner_btn(IDC_PRE_CLEAR);

    // Spacious owner-drawn 2-line applet list
    hList_ = mk(L"LISTBOX",
                LBS_OWNERDRAWFIXED | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY | WS_VSCROLL | WS_TABSTOP | WS_BORDER,
                0, IDC_LIST_MODS);
    SetWindowSubclass(hList_, mod_list_subclass, 2, reinterpret_cast<DWORD_PTR>(this));

    // Friendly Right Detail Card
    hEditDetail_ = mk(L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, 0, IDC_EDIT_DETAIL);
    SendMessageW(hEditDetail_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(th_.sx(12), th_.sx(12)));
    hChkTechDetails_      = mk(L"BUTTON", BS_AUTOCHECKBOX | WS_TABSTOP, 0, IDC_CHK_TECH_DETAILS);
    hBtnModCompanion_     = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_BTN_MOD_COMPANION);
    ShowWindow(hBtnModCompanion_, SW_HIDE);
    hBtnModSingleInstall_ = mk_owner_btn(IDC_BTN_MOD_SINGLE_INST);
    hBtnModToggle_        = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_BTN_MOD_TOGGLE);
    hBtnModRemove_        = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_BTN_MOD_REMOVE);
    hBtnModLaunch_        = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_BTN_MOD_LAUNCH);
    hBtnModWeb_           = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_BTN_MOD_WEB);

    // Primary bottom Action Bar
    hLblSelection_ = mk(L"STATIC", SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, 0, IDC_LBL_SELECTION);
    hProgress_     = mk(PROGRESS_CLASSW, PBS_SMOOTH, 0, IDC_PROGRESS);
    ShowWindow(hProgress_, SW_HIDE);
    hBtnApply_     = mk_owner_btn(IDC_BTN_APPLY);
    hBtnCancel_    = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_BTN_CANCEL);
    ShowWindow(hBtnCancel_, SW_HIDE);

    // Collapsible technical CLI log drawer (collapsed by default!)
    hBtnLogToggle_ = mk(L"BUTTON", BS_PUSHBUTTON | BS_LEFT | WS_TABSTOP, 0, IDC_LOG_TOGGLE);
    hBtnLogCopy_   = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_LOG_COPY);
    hBtnLogSave_   = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_LOG_SAVE);
    hBtnLogClear_  = mk(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_LOG_CLEAR);
    hEditLog_      = mk(L"EDIT",
                        ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL,
                        WS_EX_CLIENTEDGE, IDC_EDIT_LOG);
    SendMessageW(hEditLog_, EM_SETLIMITTEXT, 512 * 1024, 0);
    SendMessageW(hEditLog_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(th_.sx(6), th_.sx(6)));
    ShowWindow(hEditLog_, log_expanded_ ? SW_SHOW : SW_HIDE);
    ShowWindow(hBtnLogCopy_, log_expanded_ ? SW_SHOW : SW_HIDE);
    ShowWindow(hBtnLogSave_, log_expanded_ ? SW_SHOW : SW_HIDE);
    ShowWindow(hBtnLogClear_, log_expanded_ ? SW_SHOW : SW_HIDE);

    // Status bar
    hStatus_ = mk(STATUSCLASSNAMEW, SBARS_SIZEGRIP, 0, IDC_STATUS_BAR);

    apply_fonts_and_icons();
    update_localized_labels();
    rebuild_analysis();
    repopulate_list(false);
    update_detail_pane();
    update_banner_controls();
    update_action_bar_state();

    append_log(i18n::tr_s(lang_,
        "Avvio Windhawk Control Panel Restorer v1.0.0 — " + host_.display_os +
        (host_.is_elevated ? " [Admin]" : " [Standard]"),
        "Started Windhawk Control Panel Restorer v1.0.0 — " + host_.display_os +
        (host_.is_elevated ? " [Admin]" : " [Standard]")));
    if (host_.is_wine) {
        append_log(i18n::tr(lang_,
            "Ambiente Wine rilevato: icona incorporata stile Windows 7 attiva; su Windows reale viene caricata direttamente l'icona di sistema da imageres.dll / control.exe.",
            "Wine detected: using embedded Win7 Control Panel icon; on real Windows the native system icon is extracted from imageres.dll / control.exe."));
    }
}

void MainWindow::apply_fonts_and_icons() {
    auto sf = [](HWND h, HFONT f) {
        if (h && f) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
    };
    sf(hEditSearch_, th_.font_ui_small);
    sf(hList_, th_.font_ui);
    sf(hEditDetail_, th_.font_ui_small);
    SendMessageW(hEditDetail_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(th_.sx(10), th_.sx(10)));
    sf(hChkTechDetails_, th_.font_ui_small);
    sf(hBtnBannerSecondary_, th_.font_ui_small);
    sf(hBtnModCompanion_, th_.font_ui_sm_bold);
    sf(hBtnModToggle_, th_.font_ui_small);
    sf(hBtnModRemove_, th_.font_ui_small);
    sf(hBtnModLaunch_, th_.font_ui_small);
    sf(hBtnModWeb_, th_.font_ui_small);
    sf(hLblSelection_, th_.font_ui_bold);
    sf(hBtnCancel_, th_.font_ui_small);
    sf(hBtnLogToggle_, th_.font_ui_small);
    sf(hBtnLogCopy_, th_.font_ui_small);
    sf(hBtnLogSave_, th_.font_ui_small);
    sf(hBtnLogClear_, th_.font_ui_small);
    sf(hEditLog_, th_.font_mono);
    sf(hStatus_, th_.font_ui_small);

    // Row height for spacious 2-line applet cards with exact canonical 32x32 native icons
    SendMessageW(hList_, LB_SETITEMHEIGHT, 0, th_.sx(48));

    icon_app_hdr_.reset();
    icon_app_hdr_ = win::create_real_control_panel_icon(hinst_, IDI_APP_ICON, th_.sx(48), host_.is_wine);

    const int tool_px = th_.sx(16);
    icon_shield_.reset();
    icon_shield_ = win::create_ui_icon(win::ICON_UAC_SHIELD, tool_px, host_.is_wine);

    icon_tool_install_.reset();
    icon_tool_install_ = win::create_ui_icon(win::ICON_TOOL_DOWNLOAD, tool_px, host_.is_wine);
    icon_tool_backup_.reset();
    icon_tool_backup_  = win::create_ui_icon(win::ICON_TOOL_SAVE, tool_px, host_.is_wine);
    icon_tool_restore_.reset();
    icon_tool_restore_ = win::create_ui_icon(win::ICON_TOOL_RESTORE, tool_px, host_.is_wine);
    icon_tool_export_.reset();
    icon_tool_export_  = win::create_ui_icon(win::ICON_TOOL_SCRIPT, tool_px, host_.is_wine);
    icon_tool_browse_.reset();
    icon_tool_browse_  = win::create_ui_icon(win::ICON_TOOL_FOLDER, tool_px, host_.is_wine);
    icon_tool_cpl_.reset();
    icon_tool_cpl_     = win::create_ui_icon(win::ICON_APPLET_CLASSIC, tool_px, host_.is_wine);

    // Reload crisp canonical-size per-applet icons (32x32 list, 48x48 detail header):
    // exact 1:1 native shell32.dll (.mun/System32) frames on Windows, authentic UAC shield
    // and Action Center flag extracted from win7-action-center-recreation, GDI+ fallback under Wine.
    destroy_mod_icons();
    for (const auto& m : catalog::get_catalog()) {
        mod_icons_28_[m.id] = win::create_mod_applet_icon(hinst_, IDI_APP_ICON, m.id, th_.sx(32), host_.is_wine);
        mod_icons_36_[m.id] = win::create_mod_applet_icon(hinst_, IDI_APP_ICON, m.id, th_.sx(48), host_.is_wine);
    }

    update_banner_controls();
}

void MainWindow::update_localized_labels() {
    using i18n::tr;
    auto sw = [](HWND h, const std::string& u) {
        if (h) SetWindowTextW(h, text::utf8_to_wide(u).c_str());
    };

    SetWindowTextW(hwnd_, L"Windhawk Control Panel Restorer");

    sw(hBtnLangIT_, "IT");
    sw(hBtnLangEN_, "EN");
    sw(hBtnRefresh_, tr(lang_, "Aggiorna", "Refresh"));
    sw(hBtnAbout_,   tr(lang_, "Info", "About"));

    std::wstring cue = text::utf8_to_wide(tr(lang_, "Cerca una funzione...", "Search a feature..."));
    SendMessageW(hEditSearch_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(cue.c_str()));
    InvalidateRect(hEditSearch_, nullptr, TRUE);

    const auto& cat = catalog::get_catalog();
    int n_inst = 0, n_avail = 0, n_warn = 0, n_opt = 0;
    for (const auto& m : cat) {
        if (installed_mods_.count(m.id)) ++n_inst;
        else ++n_avail;
        if (m.optional_extra) ++n_opt;
        conflicts::Severity sev = conflicts::Severity::Info;
        conflicts::mod_warning_badge(m, report_, installed_mods_, lang_, sev);
        bool pre_c = (m.id == "win7-legacy-applet-restorer" && installed_mods_.count("restore-classic-cpls") > 0) ||
                     (installed_mods_.count("external@" + m.id) > 0);
        if (sev >= conflicts::Severity::Warning || pre_c) ++n_warn;
    }

    sw(hNavAll_,       tr(lang_, "Tutte (", "All (") + std::to_string(cat.size()) + ")");
    sw(hNavAvailable_, tr(lang_, "Da installare (", "Available (") + std::to_string(n_avail) + ")");
    sw(hNavInstalled_, tr(lang_, "Già installate (", "Installed (") + std::to_string(n_inst) + ")");
    sw(hNavWarnings_,  tr(lang_, "Con avvisi (", "With notices (") + std::to_string(n_warn) + ")");
    sw(hNavOptional_,  tr(lang_, "Opzionali (", "Optional (") + std::to_string(n_opt) + ")");

    sw(hToolInstallWh_, tr(lang_, "Installa Windhawk 2.0...", "Install Windhawk 2.0..."));
    sw(hToolBackup_,    tr(lang_, "Salva backup...", "Save backup..."));
    sw(hToolRestore_,   tr(lang_, "Ripristina backup...", "Restore backup..."));
    sw(hToolExport_,    tr(lang_, "Esporta script...", "Export script..."));
    sw(hToolBrowseWh_,  tr(lang_, "Scegli cartella...", "Choose folder..."));
    sw(hToolElevate_,   host_.is_elevated
        ? tr(lang_, "Modalità Admin attiva", "Running as Admin")
        : tr(lang_, "Avvia come Admin", "Run as Admin"));
    EnableWindow(hToolElevate_, host_.is_elevated ? FALSE : TRUE);
    sw(hToolOpenCpl_,   tr(lang_, "Apri Pannello di controllo", "Open Control Panel"));

    // Friendly 1-click preset pills
    sw(hBtnPreSafe_,    tr(lang_, "Consigliate (sicure)", "Recommended (safe)"));
    sw(hBtnPreApplets_, tr(lang_, "Tutte le applet", "All classic applets"));
    sw(hBtnPreClear_,   tr(lang_, "Nessuna", "Clear"));

    // Detail card labels
    sw(hChkTechDetails_, tr(lang_, "Mostra dettagli tecnici", "Show technical details"));
    sw(hBtnModSingleInstall_, tr(lang_, "Installa solo questa...", "Install this one..."));
    sw(hBtnModRemove_, tr(lang_, "Disinstalla...", "Uninstall..."));
    sw(hBtnModLaunch_, tr(lang_, "Apri applet", "Open applet"));
    sw(hBtnModWeb_,    tr(lang_, "Pagina ufficiale", "Official page"));

    sw(hBtnCancel_, tr(lang_, "Annulla", "Cancel"));

    sw(hBtnLogToggle_, log_expanded_
        ? tr(lang_, "v  Nascondi log comandi tecnici (windhawk-cli.exe)", "v  Hide technical command log (windhawk-cli.exe)")
        : tr(lang_, ">  Mostra log comandi tecnici (windhawk-cli.exe)",  ">  Show technical command log (windhawk-cli.exe)"));
    sw(hBtnLogCopy_,  tr(lang_, "Copia", "Copy"));
    sw(hBtnLogSave_,  tr(lang_, "Salva...", "Save..."));
    sw(hBtnLogClear_, tr(lang_, "Pulisci", "Clear"));

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::layout(int cw, int ch) {
    if (cw <= 0 || ch <= 0) return;

    SendMessageW(hStatus_, WM_SIZE, 0, 0);
    RECT sb_rc{};
    GetWindowRect(hStatus_, &sb_rc);
    int sb_h = std::max(th_.sx(22), static_cast<int>(sb_rc.bottom - sb_rc.top));
    int parts[3] = {cw - th_.sx(470), cw - th_.sx(265), -1};
    if (parts[0] < th_.sx(160)) { parts[0] = cw / 2; parts[1] = (cw * 3) / 4; }
    SendMessageW(hStatus_, SB_SETPARTS, 3, reinterpret_cast<LPARAM>(parts));

    int hdr_h  = th_.sx(68);
    int step_h = th_.sx(34);
    int side_w = th_.sx(202);
    int pad    = th_.sx(12);

    rc_header_  = {0, 0, cw, hdr_h};
    rc_steps_   = {0, hdr_h, cw, hdr_h + step_h};
    rc_sidebar_ = {0, hdr_h + step_h, side_w, ch - sb_h};

    // Header right pills
    int hy = th_.sx(21);
    int bh = th_.sx(26);
    int rx = cw - th_.sx(14);
    auto place_hdr = [&](HWND h, int w) {
        rx -= w;
        MoveWindow(h, rx, hy, w, bh, TRUE);
        rx -= th_.sx(6);
    };
    place_hdr(hBtnAbout_, th_.sx(52));
    place_hdr(hBtnRefresh_, th_.sx(78));
    rx -= th_.sx(4);
    place_hdr(hBtnLangEN_, th_.sx(34));
    rx += th_.sx(4);
    place_hdr(hBtnLangIT_, th_.sx(34));

    // Search box in step strip
    int sw_box = std::min(th_.sx(235), std::max(th_.sx(130), cw / 4));
    MoveWindow(hEditSearch_, cw - sw_box - th_.sx(12), hdr_h + th_.sx(6), sw_box, th_.sx(22), TRUE);

    // Streamlined Sidebar links
    int sy = hdr_h + step_h + th_.sx(32);
    int sx0 = th_.sx(8);
    int sw_btn = side_w - th_.sx(16);
    int lh = th_.sx(26);
    auto place_nav = [&](HWND h) {
        MoveWindow(h, sx0, sy, sw_btn, lh, TRUE);
        sy += lh + th_.sx(3);
    };
    place_nav(hNavAll_);
    place_nav(hNavAvailable_);
    place_nav(hNavInstalled_);
    place_nav(hNavWarnings_);
    place_nav(hNavOptional_);

    sy += th_.sx(30);
    place_nav(hToolInstallWh_);
    place_nav(hToolBackup_);
    place_nav(hToolRestore_);
    place_nav(hToolExport_);
    place_nav(hToolBrowseWh_);
    place_nav(hToolElevate_);
    place_nav(hToolOpenCpl_);

    // Compact bottom info pill in sidebar
    int info_h = th_.sx(54);
    if (ch - sb_h - sy >= info_h + th_.sx(12)) {
        rc_side_info_ = {sx0, ch - sb_h - info_h - th_.sx(10), side_w - th_.sx(8), ch - sb_h - th_.sx(10)};
    } else {
        rc_side_info_ = {0, 0, 0, 0};
    }

    // Main content column
    int cx = side_w + pad;
    int cr = cw - pad;
    int content_w = std::max(th_.sx(400), cr - cx);

    // Friendly Windhawk Status Banner
    int banner_h = th_.sx(54);
    int by0 = hdr_h + step_h + pad;
    rc_banner_ = {cx, by0, cr, by0 + banner_h};
    int bbtn_h = th_.sx(28);
    int bbtn_y = by0 + (banner_h - bbtn_h) / 2;
    int bbtn_r = cr - th_.sx(10);
    if (IsWindowVisible(hBtnBannerSecondary_)) {
        int w2 = th_.sx(92);
        bbtn_r -= w2;
        MoveWindow(hBtnBannerSecondary_, bbtn_r, bbtn_y, w2, bbtn_h, TRUE);
        bbtn_r -= th_.sx(6);
    }
    if (IsWindowVisible(hBtnBannerPrimary_)) {
        int w1 = th_.sx(188);
        bbtn_r -= w1;
        MoveWindow(hBtnBannerPrimary_, bbtn_r, bbtn_y, w1, bbtn_h, TRUE);
    }

    // Collapsible technical log drawer at bottom
    int log_hdr_h = th_.sx(24);
    int log_body_h = log_expanded_ ? std::min(th_.sx(128), std::max(th_.sx(84), (ch - hdr_h) / 5)) : 0;
    int log_top = ch - sb_h - th_.sx(8) - log_body_h - log_hdr_h;
    rc_log_hdr_ = {cx, log_top, cr, log_top + log_hdr_h};

    if (log_expanded_) {
        int lbx = cr - th_.sx(3);
        auto place_lb = [&](HWND h, int w) {
            lbx -= w;
            MoveWindow(h, lbx, log_top + th_.sx(2), w, log_hdr_h - th_.sx(4), TRUE);
            lbx -= th_.sx(4);
        };
        place_lb(hBtnLogClear_, th_.sx(56));
        place_lb(hBtnLogSave_,  th_.sx(60));
        place_lb(hBtnLogCopy_,  th_.sx(52));
        MoveWindow(hBtnLogToggle_, cx + th_.sx(2), log_top + th_.sx(2),
                   std::max(th_.sx(150), lbx - cx - th_.sx(6)), log_hdr_h - th_.sx(4), TRUE);
        MoveWindow(hEditLog_, cx, log_top + log_hdr_h, content_w, log_body_h, TRUE);
    } else {
        MoveWindow(hBtnLogToggle_, cx + th_.sx(2), log_top + th_.sx(2),
                   content_w - th_.sx(4), log_hdr_h - th_.sx(4), TRUE);
    }

    // Big unmistakable Primary Action Bar
    int act_h = th_.sx(48);
    int act_top = log_top - th_.sx(8) - act_h;
    rc_action_bar_ = {cx, act_top, cr, act_top + act_h};

    int ab_r = cr - th_.sx(10);
    int ab_btn_h = th_.sx(34);
    int ab_btn_y = act_top + (act_h - ab_btn_h) / 2;
    if (busy_) {
        int w_cancel = th_.sx(88);
        ab_r -= w_cancel;
        MoveWindow(hBtnCancel_, ab_r, ab_btn_y, w_cancel, ab_btn_h, TRUE);
        ShowWindow(hBtnCancel_, SW_SHOW);
        ab_r -= th_.sx(8);
    } else {
        ShowWindow(hBtnCancel_, SW_HIDE);
    }
    int w_apply = th_.sx(226);
    ab_r -= w_apply;
    MoveWindow(hBtnApply_, ab_r, ab_btn_y, w_apply, ab_btn_h, TRUE);

    int left_avail = std::max(th_.sx(140), ab_r - cx - th_.sx(18));
    if (busy_) {
        int pw = std::min(th_.sx(210), left_avail / 2);
        MoveWindow(hLblSelection_, cx + th_.sx(12), act_top + th_.sx(13), left_avail - pw - th_.sx(12), th_.sx(22), TRUE);
        MoveWindow(hProgress_, cx + th_.sx(12) + left_avail - pw, act_top + th_.sx(16), pw, th_.sx(16), TRUE);
        ShowWindow(hProgress_, SW_SHOW);
    } else {
        ShowWindow(hProgress_, SW_HIDE);
        MoveWindow(hLblSelection_, cx + th_.sx(12), act_top + th_.sx(13), left_avail, th_.sx(22), TRUE);
    }

    // Center Split: Left = Preset Bar + 2-Line Applet Cards (~61%), Right = Friendly Detail Card (~39%)
    int mid_top = rc_banner_.bottom + pad;
    int mid_bot = act_top - th_.sx(10);
    int mid_h = std::max(th_.sx(180), mid_bot - mid_top);
    int gap = th_.sx(12);
    int detail_w = std::clamp(content_w * 37 / 100, th_.sx(290), th_.sx(385));
    int list_w = std::max(th_.sx(300), content_w - detail_w - gap);

    int pre_h = th_.sx(36);
    rc_preset_bar_ = {cx, mid_top, cx + list_w, mid_top + pre_h};
    rc_list_card_  = {cx, mid_top + pre_h - 1, cx + list_w, mid_top + mid_h};
    MoveWindow(hList_, rc_list_card_.left, rc_list_card_.top, list_w, rc_list_card_.bottom - rc_list_card_.top, TRUE);

    // Preset pills neatly lined up inside rc_preset_bar_
    int px = cx + th_.sx(112);
    int py = mid_top + th_.sx(6);
    int ph = th_.sx(24);
    int w_safe = th_.sx(142), w_app = th_.sx(114), w_clr = th_.sx(74);
    if (px + w_safe + w_app + w_clr + th_.sx(20) > cx + list_w) {
        w_safe = th_.sx(118); w_app = th_.sx(96); w_clr = th_.sx(64);
    }
    MoveWindow(hBtnPreSafe_,    px, py, w_safe, ph, TRUE); px += w_safe + th_.sx(6);
    MoveWindow(hBtnPreApplets_, px, py, w_app,  ph, TRUE); px += w_app + th_.sx(6);
    MoveWindow(hBtnPreClear_,   px, py, w_clr,  ph, TRUE);

    // Friendly Right Detail Card
    rc_detail_card_ = {cx + list_w + gap, mid_top, cr, mid_top + mid_h};
    int dh_h = th_.sx(64);
    rc_detail_hdr_ = {rc_detail_card_.left + 1, rc_detail_card_.top + 1,
                      rc_detail_card_.right - 1, rc_detail_card_.top + dh_h};

    bool is_inst = installed_mods_.count(focused_mod_id_) > 0;
    bool has_comp = !suggested_companion_id_.empty();
    int comp_h = has_comp ? th_.sx(29) : 0;
    int tech_chk_h = th_.sx(22);
    int rbh = th_.sx(28);
    int rbh2 = th_.sx(26);
    int pad_top_btn = th_.sx(6);
    int pad_bot_btn = th_.sx(8);
    int btn_block_h = pad_top_btn + tech_chk_h + th_.sx(4) + comp_h + rbh + th_.sx(6) + rbh2 + pad_bot_btn;
    int edit_h = std::max(th_.sx(20), mid_h - dh_h - btn_block_h - th_.sx(2));

    MoveWindow(hEditDetail_, rc_detail_card_.left + 1, rc_detail_card_.top + dh_h + 1,
               detail_w - 2, edit_h, TRUE);

    int dbx = rc_detail_card_.left + th_.sx(10);
    int dbw = detail_w - th_.sx(20);
    // Anchor strictly upward from card bottom so buttons can never spill out on compact heights
    int dby = rc_detail_card_.bottom - btn_block_h + pad_top_btn;

    MoveWindow(hChkTechDetails_, dbx, dby, dbw, th_.sx(18), TRUE);
    dby += tech_chk_h + th_.sx(4);

    if (has_comp) {
        ShowWindow(hBtnModCompanion_, SW_SHOW);
        MoveWindow(hBtnModCompanion_, dbx, dby, dbw, th_.sx(24), TRUE);
        dby += th_.sx(29);
    } else {
        ShowWindow(hBtnModCompanion_, SW_HIDE);
    }

    int half_w = (dbw - th_.sx(6)) / 2;
    if (is_inst) {
        ShowWindow(hBtnModSingleInstall_, SW_HIDE);
        ShowWindow(hBtnModToggle_, SW_SHOW);
        ShowWindow(hBtnModRemove_, SW_SHOW);
        MoveWindow(hBtnModToggle_, dbx, dby, half_w, rbh, TRUE);
        MoveWindow(hBtnModRemove_, dbx + half_w + th_.sx(6), dby, dbw - half_w - th_.sx(6), rbh, TRUE);
    } else {
        ShowWindow(hBtnModToggle_, SW_HIDE);
        ShowWindow(hBtnModRemove_, SW_HIDE);
        ShowWindow(hBtnModSingleInstall_, SW_SHOW);
        MoveWindow(hBtnModSingleInstall_, dbx, dby, dbw, rbh, TRUE);
    }
    dby += rbh + th_.sx(6);
    MoveWindow(hBtnModLaunch_, dbx, dby, half_w, rbh2, TRUE);
    MoveWindow(hBtnModWeb_,    dbx + half_w + th_.sx(6), dby, dbw - half_w - th_.sx(6), rbh2, TRUE);

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::paint_chrome(HDC hdc, int cw, int ch) {
    using i18n::tr;
    RECT full = {0, 0, cw, ch};
    FillRect(hdc, &full, th_.br_window);

    // 1. Authentic Windows 7 Control Panel Header Band with BIG real Control Panel icon
    {
        int mid_y = rc_header_.bottom * 56 / 100;
        fill_gradient_v(hdc, {0, 0, cw, mid_y}, th_.header_top, th_.header_mid);
        fill_gradient_v(hdc, {0, mid_y, cw, rc_header_.bottom}, th_.header_mid, th_.header_bottom);
        if (!th_.high_contrast) {
            win::gdip_draw_header_aero_sheen(hdc, rc_header_);
            fill_gradient_h(hdc, {cw / 3, rc_header_.bottom - th_.sx(3), cw, rc_header_.bottom - 1},
                            th_.header_bottom, th_.header_sheen);
            HBRUSH hl = CreateSolidBrush(RGB(115, 184, 228));
            RECT hlr = {0, 0, cw, 1}; FillRect(hdc, &hlr, hl); DeleteObject(hl);
        }
        HBRUSH bl = CreateSolidBrush(th_.header_border);
        RECT blr = {0, rc_header_.bottom - 1, cw, rc_header_.bottom}; FillRect(hdc, &blr, bl); DeleteObject(bl);

        int isz = th_.sx(48);
        int ix = th_.sx(14);
        int iy = (rc_header_.bottom - isz) / 2;
        if (icon_app_hdr_.valid()) {
            win::draw_gdip_icon(hdc, icon_app_hdr_, ix, iy, isz);
        }

        int tx = ix + isz + th_.sx(12);
        int tr_right = cw - th_.sx(230);
        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ of = SelectObject(hdc, th_.font_title);
        SetTextColor(hdc, th_.header_text);
        RECT rt = {tx, th_.sx(12), tr_right, th_.sx(38)};
        DrawTextW(hdc, L"Windhawk Control Panel Restorer",
            -1, &rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(hdc, th_.font_subtitle);
        SetTextColor(hdc, th_.header_subtext);
        RECT rs = {tx, th_.sx(39), tr_right, th_.sx(57)};
        DrawTextW(hdc, text::utf8_to_wide(tr(lang_,
            "Ripristina facilmente le vecchie impostazioni su Windows 10 e 11 (via Windhawk 2.0)",
            "Easily restore classic Windows 7/8 applets on Windows 10 & 11 (via Windhawk 2.0)")).c_str(),
            -1, &rs, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, of);
    }

    // 2. Guided 3-Step Strip (1. Windhawk 2.0  >  2. Scegli funzioni  >  3. Installa)
    {
        fill_gradient_v(hdc, rc_steps_, th_.cmd_top, th_.cmd_bottom);
        HBRUSH lb = CreateSolidBrush(th_.cmd_border);
        RECT lr = {0, rc_steps_.bottom - 1, cw, rc_steps_.bottom}; FillRect(hdc, &lr, lb); DeleteObject(lb);

        bool step1_done = install_.can_run_cli();
        bool step2_done = step1_done && !selected_ids_.empty();
        int active_step = !step1_done ? 1 : (!step2_done ? 2 : 3);

        int x = th_.sx(14);
        int max_x = cw - th_.sx(260);
        int cy = (rc_steps_.top + rc_steps_.bottom) / 2;
        int br = th_.sx(9);

        auto draw_step = [&](int num, bool done, bool active, const char* label_utf8, bool with_arrow) {
            if (x > max_x - th_.sx(60)) return;
            wchar_t nbuf[4] = {static_cast<wchar_t>(L'0' + num), 0};
            win::gdip_draw_step_orb(hdc, x + br, cy, br * 2 + 1, done, active, nbuf, th_.font_ui_sm_bold);
            x += br * 2 + th_.sx(7);

            SetBkMode(hdc, TRANSPARENT);
            HGDIOBJ of = SelectObject(hdc, active ? th_.font_ui_sm_bold : th_.font_ui_small);
            std::wstring wl = text::utf8_to_wide(label_utf8);
            SetTextColor(hdc, done ? th_.status_ok_fg : (active ? th_.side_heading : th_.text_muted));
            SIZE sz{};
            GetTextExtentPoint32W(hdc, wl.c_str(), static_cast<int>(wl.size()), &sz);
            RECT tr = {x, rc_steps_.top, std::min<int>(max_x, x + static_cast<int>(sz.cx) + 4), rc_steps_.bottom};
            DrawTextW(hdc, wl.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            x += sz.cx + th_.sx(10);

            if (with_arrow && x + th_.sx(18) < max_x) {
                win::gdip_draw_chevron_right(hdc, x + th_.sx(7), cy, th_.sx(8), RGB(112, 144, 174));
                x += th_.sx(18);
            }
            SelectObject(hdc, of);
        };

        draw_step(1, step1_done, active_step == 1,
                  tr(lang_, "Installa Windhawk 2.0", "Install Windhawk 2.0"), true);
        draw_step(2, step2_done, active_step == 2,
                  tr(lang_, "Scegli cosa ripristinare", "Pick features to restore"), true);
        draw_step(3, false, active_step == 3,
                  tr(lang_, "Clicca Installa", "Click Install"), false);
    }

    // 3. Classic Win7 Left Sidebar (seamless blue-cyan vertical wash)
    {
        int mid_y = rc_sidebar_.top + (rc_sidebar_.bottom - rc_sidebar_.top) / 2;
        fill_gradient_v(hdc, {rc_sidebar_.left, rc_sidebar_.top, rc_sidebar_.right, mid_y}, th_.side_top, th_.side_mid);
        fill_gradient_v(hdc, {rc_sidebar_.left, mid_y, rc_sidebar_.right, rc_sidebar_.bottom}, th_.side_mid, th_.side_bottom);
        HBRUSH rbb = CreateSolidBrush(th_.side_border);
        RECT rbr = {rc_sidebar_.right - 1, rc_sidebar_.top, rc_sidebar_.right, rc_sidebar_.bottom};
        FillRect(hdc, &rbr, rbb);
        DeleteObject(rbb);

        auto draw_side_hdr = [&](HWND first_btn, const char* label, bool rule) {
            RECT br{};
            GetWindowRect(first_btn, &br);
            MapWindowPoints(nullptr, hwnd_, reinterpret_cast<LPPOINT>(&br), 2);
            if (rule) {
                HBRUSH rb = CreateSolidBrush(th_.side_rule);
                RECT rr = {th_.sx(12), br.top - th_.sx(25), rc_sidebar_.right - th_.sx(12), br.top - th_.sx(24)};
                FillRect(hdc, &rr, rb);
                DeleteObject(rb);
            }
            SetBkMode(hdc, TRANSPARENT);
            HGDIOBJ of = SelectObject(hdc, th_.font_ui_sm_bold);
            SetTextColor(hdc, th_.side_heading);
            RECT hr = {th_.sx(12), br.top - th_.sx(20), rc_sidebar_.right - th_.sx(10), br.top - th_.sx(3)};
            DrawTextW(hdc, text::utf8_to_wide(label).c_str(), -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(hdc, of);
        };
        draw_side_hdr(hNavAll_,        tr(lang_, "Mostra", "Show"), false);
        draw_side_hdr(hToolInstallWh_, tr(lang_, "Strumenti", "Tools"), true);

        if (rc_side_info_.bottom > rc_side_info_.top) {
            draw_round_box(hdc, rc_side_info_, th_.sx(4), th_.bg_card, th_.side_border);
            const char* arch_s = host_.arch == conflicts::HostArch::X64 ? "64-bit"
                               : host_.arch == conflicts::HostArch::ARM64 ? "ARM64" : "32-bit";
            SetBkMode(hdc, TRANSPARENT);
            HGDIOBJ of = SelectObject(hdc, th_.font_ui_sm_bold);
            SetTextColor(hdc, th_.side_heading);
            std::string os_short = host_.short_os_label();
            RECT r1 = {rc_side_info_.left + th_.sx(8), rc_side_info_.top + th_.sx(7),
                       rc_side_info_.right - th_.sx(6), rc_side_info_.top + th_.sx(24)};
            DrawTextW(hdc, text::utf8_to_wide(os_short).c_str(), -1, &r1,
                      DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(hdc, th_.font_ui_small);
            SetTextColor(hdc, th_.text_muted);
            std::string l2 = std::string(arch_s) + " · " +
                             (host_.is_elevated ? "Admin" : tr(lang_, "Utente standard", "Standard user"));
            RECT r2 = {rc_side_info_.left + th_.sx(8), rc_side_info_.top + th_.sx(27),
                       rc_side_info_.right - th_.sx(6), rc_side_info_.top + th_.sx(44)};
            DrawTextW(hdc, text::utf8_to_wide(l2).c_str(), -1, &r2,
                      DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(hdc, of);
        }
    }

    // 4. Friendly Windhawk 2.0 Status Banner
    {
        COLORREF bg = th_.status_warn_bg, rim = th_.status_warn_rim, bar = th_.status_warn_bar, fg = th_.status_warn_fg;
        std::string headline, detail;
        int cat_inst = 0;
        for (const auto& m : catalog::get_catalog()) if (installed_mods_.count(m.id)) ++cat_inst;

        if (install_.can_run_cli()) {
            bool need_uac = (install_.writes_require_admin() && !host_.is_elevated) || last_mod_list_needs_uac_;
            if (need_uac) {
                bg = th_.status_info_bg; rim = th_.status_info_rim; bar = th_.status_info_bar; fg = th_.status_info_fg;
                headline = tr(lang_, "Windhawk 2.0 pronto — servono permessi Amministratore per installare",
                                     "Windhawk 2.0 ready — Administrator permission needed to install");
                detail = tr(lang_, "Clicca 'Avvia come Admin' a destra oppure usa un'installazione portatile.",
                                   "Click 'Run as Admin' on the right, or use a portable installation.");
            } else {
                bg = th_.status_ok_bg; rim = th_.status_ok_rim; bar = th_.status_ok_bar; fg = th_.status_ok_fg;
                headline = tr(lang_, "Tutto pronto! Windhawk 2.0 è attivo",
                                     "Ready to go! Windhawk 2.0 is active");
                if (install_.is_mock_cli) headline += "  [TEST MOCK]";
                std::string ver = install_.version.valid
                    ? (std::to_string(install_.version.major) + "." + std::to_string(install_.version.minor) + "." +
                       std::to_string(install_.version.patch) + (install_.version.prerelease.empty() ? "" : "-" + install_.version.prerelease))
                    : "2.0";
                detail = "v" + ver + " · " +
                         (install_.portable ? tr(lang_, "Portatile", "Portable") : tr(lang_, "Standard (Admin)", "Standard (Admin)")) +
                         " · " + std::to_string(cat_inst) + "/" + std::to_string(catalog::get_catalog().size()) + " " +
                         tr(lang_, "funzioni installate (15 applet + 3 opzionali).",
                                   "features installed (15 applets + 3 optional).");
            }
            if (!last_mod_list_err_.empty()) detail = last_mod_list_err_;
        } else if (!host_.is_win10_or_newer()) {
            bg = th_.status_info_bg; rim = th_.status_info_rim; bar = th_.status_info_bar; fg = th_.status_info_fg;
            std::string os_tag = host_.is_win81()
                ? (host_.is_server ? "Windows Server 2012 R2" : "Windows 8.1")
                : host_.short_os_label();
            if (install_.status == cli::InstallStatus::LegacyV1) {
                std::string ver = install_.version.valid
                    ? ("v" + std::to_string(install_.version.major) + "." +
                       std::to_string(install_.version.minor) + "." +
                       std::to_string(install_.version.patch))
                    : "1.x";
                headline = tr(lang_,
                    ("Modalità compatibilità (" + os_tag + ") — Windhawk " + ver + " rilevato").c_str(),
                    ("Compatibility mode (" + os_tag + ") — Windhawk " + ver + " detected").c_str());
                detail = tr(lang_,
                    "Windhawk 2.0 CLI richiede Windows 10+. Non aggiornare a 2.0: apri le pagine delle mod e installale da Windhawk 1.x.",
                    "Windhawk 2.0 CLI requires Windows 10+. Keep Windhawk 1.x and install compatible mods manually from its UI.");
            } else {
                headline = tr(lang_,
                    ("Modalità compatibilità (" + os_tag + ") — consultazione sicura").c_str(),
                    ("Compatibility mode (" + os_tag + ") — safe browsing mode").c_str());
                detail = tr(lang_,
                    "Windhawk 2.0 CLI richiede Windows 10+ (64-bit). Su questo sistema usa Windhawk 1.7.3 (UI) dalle release ufficiali.",
                    "Windhawk 2.0 CLI requires 64-bit Windows 10+. On this OS, use Windhawk 1.7.3 (UI) from official GitHub releases.");
            }
        } else if (install_.status == cli::InstallStatus::LegacyV1) {
            headline = tr(lang_, "Passo 1: aggiorna Windhawk da 1.x a 2.0 (pre-release)",
                                 "Step 1: Upgrade Windhawk from 1.x to 2.0 (pre-release)");
            detail = tr(lang_, "Le tue mod esistenti restano salvate. Serve la versione 2.0 perché include windhawk-cli.exe.",
                               "Your existing mods stay safe. Version 2.0 is needed because it includes windhawk-cli.exe.");
        } else if (install_.status == cli::InstallStatus::IncompleteNoIni ||
                   install_.status == cli::InstallStatus::IncompleteNoCore) {
            bg = th_.status_err_bg; rim = th_.status_err_rim; bar = th_.status_err_bar; fg = th_.status_err_fg;
            headline = tr(lang_, "Cartella Windhawk incompleta", "Incomplete Windhawk folder");
            detail = install_.warning_note;
        } else {
            headline = tr(lang_, "Passo 1: installa Windhawk 2.0 (versione beta / pre-release)",
                                 "Step 1: Install Windhawk 2.0 (beta / pre-release)");
            detail = tr(lang_, "Programma gratuito ufficiale necessario per ripristinare le applet senza toccare i file di Windows.",
                               "Free official tool needed to restore classic applets safely without altering Windows files.");
        }

        draw_round_box(hdc, rc_banner_, th_.sx(8), bg, rim);
        RECT st = {rc_banner_.left + 2, rc_banner_.top + 3, rc_banner_.left + th_.sx(6), rc_banner_.bottom - 3};
        win::gdip_fill_round_rect(hdc, st, static_cast<float>(th_.sx(2)), bar, 255);

        int bx = rc_banner_.left + th_.sx(14);
        if (icon_banner_.valid()) {
            int isz = th_.sx(24);
            win::draw_gdip_icon(hdc, icon_banner_, bx,
                                rc_banner_.top + (rc_banner_.bottom - rc_banner_.top - isz) / 2, isz);
            bx += isz + th_.sx(10);
        }

        int text_r = rc_banner_.right - th_.sx(12);
        auto clamp_btn = [&](HWND b) {
            if (IsWindowVisible(b)) {
                RECT br{}; GetWindowRect(b, &br);
                MapWindowPoints(nullptr, hwnd_, reinterpret_cast<LPPOINT>(&br), 2);
                text_r = std::min(text_r, static_cast<int>(br.left) - th_.sx(10));
            }
        };
        clamp_btn(hBtnBannerPrimary_);
        clamp_btn(hBtnBannerSecondary_);

        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ of = SelectObject(hdc, th_.font_ui_bold);
        SetTextColor(hdc, fg);
        RECT r1 = {bx, rc_banner_.top + th_.sx(8), text_r, rc_banner_.top + th_.sx(27)};
        DrawTextW(hdc, text::utf8_to_wide(headline).c_str(), -1, &r1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, th_.font_ui_small);
        SetTextColor(hdc, th_.text_primary);
        RECT r2 = {bx, rc_banner_.top + th_.sx(28), text_r, rc_banner_.bottom - th_.sx(7)};
        DrawTextW(hdc, text::utf8_to_wide(detail).c_str(), -1, &r2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, of);
    }

    // 5. One-click Preset Strip directly above list
    {
        fill_gradient_v(hdc, rc_preset_bar_, th_.bg_card_hdr_top, th_.bg_card_hdr_bot);
        draw_frame_rect(hdc, rc_preset_bar_, th_.card_border);
        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ of = SelectObject(hdc, th_.font_ui_sm_bold);
        SetTextColor(hdc, th_.side_heading);
        RECT lr = {rc_preset_bar_.left + th_.sx(10), rc_preset_bar_.top,
                   rc_preset_bar_.left + th_.sx(110), rc_preset_bar_.bottom};
        DrawTextW(hdc, text::utf8_to_wide(tr(lang_, "Scelta rapida:", "Quick pick:")).c_str(),
                  -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, of);
    }

    // 6. Right Friendly Detail Card chrome (with crisp 34x34 applet icon!)
    {
        FillRect(hdc, &rc_detail_card_, th_.br_card);
        draw_frame_rect(hdc, rc_detail_card_, th_.card_border);
        fill_gradient_v(hdc, rc_detail_hdr_, th_.bg_card_hdr_top, th_.bg_card_hdr_bot);
        HBRUSH hlb = CreateSolidBrush(th_.card_border);
        RECT hlr = {rc_detail_hdr_.left, rc_detail_hdr_.bottom - 1, rc_detail_hdr_.right, rc_detail_hdr_.bottom};
        FillRect(hdc, &hlr, hlb); DeleteObject(hlb);

        const auto* mod = catalog::find_mod(focused_mod_id_);
        int tx = rc_detail_hdr_.left + th_.sx(12);
        if (mod) {
            auto ic = mod_icons_36_.find(mod->id);
            if (ic != mod_icons_36_.end() && ic->second.valid()) {
                int isz = th_.sx(48);
                win::draw_gdip_icon(hdc, ic->second, tx,
                                    rc_detail_hdr_.top + (rc_detail_hdr_.bottom - rc_detail_hdr_.top - isz) / 2, isz);
                tx += isz + th_.sx(10);
            }
        }
        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ of = SelectObject(hdc, th_.font_section);
        SetTextColor(hdc, th_.text_section);
        std::string title = mod ? friendly_title(*mod, lang_) : tr(lang_, "Dettagli", "Details");
        RECT rt = {tx, rc_detail_hdr_.top + th_.sx(10), rc_detail_hdr_.right - th_.sx(10), rc_detail_hdr_.top + th_.sx(32)};
        DrawTextW(hdc, text::utf8_to_wide(title).c_str(), -1, &rt,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(hdc, th_.font_ui_small);
        std::string status_line;
        COLORREF scol = th_.text_muted;
        if (mod) {
            auto it = installed_mods_.find(mod->id);
            if (it != installed_mods_.end()) {
                if (it->second.is_nuked()) {
                    status_line = tr(lang_, "Bloccata da Windhawk", "Blocked by Windhawk");
                    scol = th_.status_err_fg;
                } else if (it->second.update_available) {
                    status_line = tr(lang_, "Installata · Aggiornamento disponibile", "Installed · Update available");
                    scol = th_.status_info_fg;
                } else if (it->second.enabled) {
                    status_line = tr(lang_, "Installata e attiva", "Installed & active");
                    scol = th_.status_ok_fg;
                } else {
                    status_line = tr(lang_, "Installata (in pausa)", "Installed (paused)");
                    scol = th_.status_dis_fg;
                }
            } else {
                status_line = tr(lang_, "Non ancora installata", "Not installed yet");
            }
            if (mod->optional_extra) {
                status_line = std::string(tr(lang_, "Mod opzionale · ", "Optional mod · ")) + status_line;
            }
        }
        SetTextColor(hdc, scol);
        RECT rs = {tx, rc_detail_hdr_.top + th_.sx(33), rc_detail_hdr_.right - th_.sx(10), rc_detail_hdr_.bottom - th_.sx(6)};
        DrawTextW(hdc, text::utf8_to_wide(status_line).c_str(), -1, &rs,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, of);

        RECT eb{};
        GetWindowRect(hEditDetail_, &eb);
        MapWindowPoints(nullptr, hwnd_, reinterpret_cast<LPPOINT>(&eb), 2);
        HBRUSH sb = CreateSolidBrush(th_.side_rule);
        RECT sr = {rc_detail_card_.left + 1, eb.bottom, rc_detail_card_.right - 1, eb.bottom + 1};
        FillRect(hdc, &sr, sb); DeleteObject(sb);
    }

    // 7. Primary bottom Action Bar chrome
    fill_gradient_v(hdc, rc_action_bar_, RGB(236, 244, 252), RGB(218, 234, 248));
    draw_frame_rect(hdc, rc_action_bar_, th_.card_border);

    // 8. Collapsible Log Drawer header chrome
    fill_gradient_v(hdc, rc_log_hdr_, th_.log_hdr_top, th_.log_hdr_bot);
    draw_frame_rect(hdc, rc_log_hdr_, th_.card_border);
}

void MainWindow::paint_mod_row(const DRAWITEMSTRUCT* dis) {
    using i18n::tr;
    if (!dis || dis->itemID == static_cast<UINT>(-1)) return;
    int row = static_cast<int>(dis->itemID);
    if (row < 0 || row >= static_cast<int>(visible_mod_ids_.size())) return;

    const std::string& id = visible_mod_ids_[static_cast<size_t>(row)];
    const auto* mod = catalog::find_mod(id);
    if (!mod) return;

    RECT rc = dis->rcItem;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    // Double-buffer each item row to guarantee zero flicker
    HDC mem = CreateCompatibleDC(dis->hDC);
    HBITMAP bmp = CreateCompatibleBitmap(dis->hDC, w, h);
    HGDIOBJ obmp = SelectObject(mem, bmp);
    RECT lrc = {0, 0, w, h};

    bool selected = (dis->itemState & ODS_SELECTED) != 0;
    bool hovered  = (hovered_row_ == row);
    bool checked  = selected_ids_.count(id) > 0;

    COLORREF bg = th_.high_contrast ? (selected ? GetSysColor(COLOR_HIGHLIGHT) : GetSysColor(COLOR_WINDOW))
                : selected ? RGB(214, 234, 251)
                : hovered  ? RGB(236, 246, 254)
                : checked  ? RGB(242, 249, 255)
                : (row % 2 == 1 ? RGB(249, 252, 254) : RGB(255, 255, 255));
    HBRUSH bgb = CreateSolidBrush(bg);
    FillRect(mem, &lrc, bgb);
    DeleteObject(bgb);

    // Selected left accent bar
    if (selected && !th_.high_contrast) {
        HBRUSH ab = CreateSolidBrush(th_.side_active_bar);
        RECT ar = {0, 1, th_.sx(3), h - 1};
        FillRect(mem, &ar, ab);
        DeleteObject(ab);
    }

    // Subtle bottom hairline divider
    HBRUSH divb = CreateSolidBrush(th_.high_contrast ? GetSysColor(COLOR_WINDOWTEXT) : RGB(226, 236, 244));
    RECT divr = {th_.sx(10), h - 1, w - th_.sx(10), h};
    FillRect(mem, &divr, divb);
    DeleteObject(divb);

    // 1. Crisp 18x18 Win7 checkbox
    int csz = th_.sx(17);
    int cx = th_.sx(12);
    int cy = (h - csz) / 2;
    draw_checkbox(mem, {cx, cy, cx + csz, cy + csz}, checked, hovered, th_);

    // 2. Crisp canonical 32x32 per-applet icon (exact 1:1 native shell32 frame at 100% DPI)
    int ix = cx + csz + th_.sx(10);
    int isz = th_.sx(32);
    int iy = (h - isz) / 2;
    auto ic = mod_icons_28_.find(id);
    if (ic != mod_icons_28_.end() && ic->second.valid()) {
        win::draw_gdip_icon(mem, ic->second, ix, iy, isz);
    }

    // 3. Right-side clean rounded status pill (+ optional conflict/notice pill)
    int right_edge = w - th_.sx(10);
    int pill_h = th_.sx(20);
    int pill_y = (h - pill_h) / 2;

    auto inst_it = installed_mods_.find(id);
    std::string st_label;
    COLORREF st_bg = RGB(240, 244, 248), st_rim = RGB(196, 208, 220), st_fg = th_.text_muted;
    if (inst_it != installed_mods_.end()) {
        if (inst_it->second.is_nuked()) {
            st_label = tr(lang_, "Bloccata", "Blocked");
            st_bg = th_.status_err_bg; st_rim = th_.status_err_rim; st_fg = th_.status_err_fg;
        } else if (inst_it->second.update_available) {
            st_label = tr(lang_, "Aggiorna", "Update");
            st_bg = th_.status_info_bg; st_rim = th_.status_info_rim; st_fg = th_.status_info_fg;
        } else if (inst_it->second.enabled) {
            st_label = tr(lang_, "Attiva", "Active");
            st_bg = th_.status_ok_bg; st_rim = th_.status_ok_rim; st_fg = th_.status_ok_fg;
        } else {
            st_label = tr(lang_, "In pausa", "Paused");
            st_bg = RGB(236, 240, 244); st_rim = RGB(176, 186, 198); st_fg = th_.status_dis_fg;
        }
    } else if (checked) {
        st_label = tr(lang_, "Da installare", "Selected");
        st_bg = th_.status_info_bg; st_rim = th_.status_info_rim; st_fg = th_.status_info_fg;
    }

    if (!st_label.empty()) {
        std::wstring wst = text::utf8_to_wide(st_label);
        HGDIOBJ of = SelectObject(mem, th_.font_ui_sm_bold);
        SIZE sz{};
        GetTextExtentPoint32W(mem, wst.c_str(), static_cast<int>(wst.size()), &sz);
        SelectObject(mem, of);
        int pw = sz.cx + th_.sx(14);
        RECT pr = {right_edge - pw, pill_y, right_edge, pill_y + pill_h};
        draw_pill(mem, pr, wst, st_bg, st_rim, st_fg, th_.font_ui_sm_bold, th_.sx(9));
        right_edge -= pw + th_.sx(6);
    }

    // Show clean human warning/conflict pill ONLY when there is a real Warning or Error
    // (including pre-installed incompatible mods like restore-classic-cpls even before ticking!)
    conflicts::Severity sev = conflicts::Severity::Info;
    conflicts::mod_warning_badge(*mod, report_, installed_mods_, lang_, sev);
    bool pre_conflict = (id == "win7-legacy-applet-restorer" && installed_mods_.count("restore-classic-cpls") > 0) ||
                        (installed_mods_.count("external@" + id) > 0);
    if (pre_conflict) sev = conflicts::Severity::Error;
    if (sev >= conflicts::Severity::Warning) {
        bool is_err = (sev == conflicts::Severity::Error);
        std::wstring wt = text::utf8_to_wide(is_err ? tr(lang_, "! Conflitto", "! Conflict")
                                                    : tr(lang_, "! Avviso",    "! Notice"));
        HGDIOBJ of = SelectObject(mem, th_.font_ui_sm_bold);
        SIZE sz{};
        GetTextExtentPoint32W(mem, wt.c_str(), static_cast<int>(wt.size()), &sz);
        SelectObject(mem, of);
        int pw = sz.cx + th_.sx(12);
        RECT pr = {right_edge - pw, pill_y, right_edge, pill_y + pill_h};
        draw_pill(mem, pr, wt,
                  is_err ? th_.status_err_bg : th_.status_warn_bg,
                  is_err ? th_.status_err_rim : th_.status_warn_rim,
                  is_err ? th_.status_err_fg : th_.status_warn_fg,
                  th_.font_ui_sm_bold, th_.sx(9));
        right_edge -= pw + th_.sx(6);
    }

    // Subtle soft lavender-indigo pill on the 3 optional Win7 shell/flyout/UAC mods
    if (mod->optional_extra) {
        std::wstring wo = text::utf8_to_wide(tr(lang_, "Opzionale", "Optional"));
        HGDIOBJ of = SelectObject(mem, th_.font_ui_sm_bold);
        SIZE sz{};
        GetTextExtentPoint32W(mem, wo.c_str(), static_cast<int>(wo.size()), &sz);
        SelectObject(mem, of);
        int pw = sz.cx + th_.sx(12);
        RECT pr = {right_edge - pw, pill_y, right_edge, pill_y + pill_h};
        draw_pill(mem, pr, wo,
                  RGB(238, 236, 252), RGB(178, 170, 224), RGB(74, 58, 146),
                  th_.font_ui_sm_bold, th_.sx(9));
        right_edge -= pw + th_.sx(6);
    }

    // 4. Two-line friendly text: Bold Title + 1-line human description
    int tx = ix + isz + th_.sx(11);
    int tr_max = std::max(tx + th_.sx(40), right_edge - th_.sx(4));
    SetBkMode(mem, TRANSPARENT);

    HGDIOBJ of = SelectObject(mem, th_.font_ui_bold);
    SetTextColor(mem, th_.high_contrast && selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : th_.text_primary);
    RECT r_title = {tx, th_.sx(5), tr_max, h / 2 + th_.sx(1)};
    DrawTextW(mem, text::utf8_to_wide(friendly_title(*mod, lang_)).c_str(), -1, &r_title,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    SelectObject(mem, th_.font_ui_small);
    SetTextColor(mem, th_.high_contrast && selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : th_.text_muted);
    RECT r_sub = {tx, h / 2, tr_max, h - th_.sx(5)};
    DrawTextW(mem, text::utf8_to_wide(friendly_sub(*mod, lang_)).c_str(), -1, &r_sub,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(mem, of);

    if (dis->itemState & ODS_FOCUS) {
        RECT fr = {2, 2, w - 2, h - 2};
        DrawFocusRect(mem, &fr);
    }

    BitBlt(dis->hDC, rc.left, rc.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, obmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

LRESULT MainWindow::wnd_proc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            create_controls();
            return 0;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = th_.sx(840);
            mmi->ptMinTrackSize.y = th_.sx(540);
            return 0;
        }

        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) layout(LOWORD(lp), HIWORD(lp));
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            RECT crc{};
            GetClientRect(hwnd_, &crc);
            if (crc.right > 0 && crc.bottom > 0) {
                HDC mem = CreateCompatibleDC(hdc);
                HBITMAP bmp = CreateCompatibleBitmap(hdc, crc.right, crc.bottom);
                HGDIOBJ old = SelectObject(mem, bmp);
                paint_chrome(mem, crc.right, crc.bottom);
                BitBlt(hdc, 0, 0, crc.right, crc.bottom, mem, 0, 0, SRCCOPY);
                SelectObject(mem, old);
                DeleteObject(bmp);
                DeleteDC(mem);
            }
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_DPICHANGED: {
            UINT new_dpi = HIWORD(wp);
            if (new_dpi < 72 || new_dpi > 480) new_dpi = get_window_dpi_safe(hwnd_);
            th_.rebuild(new_dpi, win::is_high_contrast_enabled());
            apply_fonts_and_icons();
            if (auto* s = reinterpret_cast<RECT*>(lp)) {
                SetWindowPos(hwnd_, nullptr, s->left, s->top,
                             s->right - s->left, s->bottom - s->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            RECT crc{}; GetClientRect(hwnd_, &crc);
            layout(crc.right, crc.bottom);
            return 0;
        }

        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED: {
            bool hc = win::is_high_contrast_enabled();
            if (hc != th_.high_contrast) {
                th_.rebuild(th_.dpi, hc);
                apply_fonts_and_icons();
                InvalidateRect(hwnd_, nullptr, TRUE);
            }
            return 0;
        }

        case WM_MEASUREITEM: {
            auto* mi = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
            if (mi && mi->CtlID == IDC_LIST_MODS) {
                mi->itemHeight = static_cast<UINT>(th_.sx(46));
                return TRUE;
            }
            break;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            HWND ctrl = reinterpret_cast<HWND>(lp);
            if (ctrl == hEditDetail_ || ctrl == hChkTechDetails_) {
                SetBkColor(hdc, th_.bg_card);
                SetTextColor(hdc, ctrl == hChkTechDetails_ ? th_.text_muted : th_.text_primary);
                return reinterpret_cast<LRESULT>(th_.br_card);
            }
            if (ctrl == hEditLog_) {
                SetBkColor(hdc, th_.log_bg);
                SetTextColor(hdc, th_.log_fg);
                return reinterpret_cast<LRESULT>(th_.br_log);
            }
            if (ctrl == hLblSelection_) {
                COLORREF mid = th_.high_contrast ? th_.bg_window : RGB(227, 239, 250);
                SetBkColor(hdc, mid);
                SetTextColor(hdc, th_.side_heading);
                static HBRUSH s_ab = nullptr;
                static COLORREF s_ac = 0;
                if (!s_ab || s_ac != mid) {
                    if (s_ab) DeleteObject(s_ab);
                    s_ac = mid; s_ab = CreateSolidBrush(mid);
                }
                return reinterpret_cast<LRESULT>(s_ab);
            }
            SetBkColor(hdc, th_.bg_window);
            SetTextColor(hdc, th_.text_primary);
            return reinterpret_cast<LRESULT>(th_.br_window);
        }

        case WM_CTLCOLORLISTBOX:
            if (reinterpret_cast<HWND>(lp) == hList_) {
                return reinterpret_cast<LRESULT>(th_.br_card);
            }
            break;

        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (!dis) break;
            if (dis->CtlType == ODT_LISTBOX && dis->CtlID == IDC_LIST_MODS) {
                paint_mod_row(dis);
                return TRUE;
            }
            if (dis->CtlType != ODT_BUTTON) break;

            int id = static_cast<int>(dis->CtlID);
            wchar_t txt[256] = {};
            GetWindowTextW(dis->hwndItem, txt, 255);
            bool hovered  = (hovered_btn_ == dis->hwndItem);
            bool pressed  = (dis->itemState & ODS_SELECTED) != 0;
            bool disabled = (dis->itemState & ODS_DISABLED) != 0;
            bool focused  = (dis->itemState & ODS_FOCUS) != 0;

            if (is_sidebar_ctrl(id)) {
                // Blend each sidebar link seamlessly against the vertical Win7 gradient!
                RECT wr{}; GetWindowRect(dis->hwndItem, &wr);
                MapWindowPoints(nullptr, hwnd_, reinterpret_cast<LPPOINT>(&wr), 2);
                int sh = std::max(1, static_cast<int>(rc_sidebar_.bottom - rc_sidebar_.top));
                float t0 = static_cast<float>(wr.top - rc_sidebar_.top) / sh;
                float t1 = static_cast<float>(wr.bottom - rc_sidebar_.top) / sh;
                auto sample = [&](float t) {
                    return t < 0.5f ? lerp_color(th_.side_top, th_.side_mid, t * 2.0f)
                                    : lerp_color(th_.side_mid, th_.side_bottom, (t - 0.5f) * 2.0f);
                };
                fill_gradient_v(dis->hDC, dis->rcItem, sample(t0), sample(t1));

                bool active = (id == IDC_NAV_ALL && filter_ == SidebarFilter::All) ||
                              (id == IDC_NAV_AVAILABLE && filter_ == SidebarFilter::Available) ||
                              (id == IDC_NAV_INSTALLED && filter_ == SidebarFilter::Installed) ||
                              (id == IDC_NAV_WARNINGS && filter_ == SidebarFilter::WithWarnings) ||
                              (id == IDC_NAV_OPTIONAL && filter_ == SidebarFilter::Optional);
                if (!disabled && (active || hovered || pressed)) {
                    RECT pill = dis->rcItem;
                    InflateRect(&pill, -th_.sx(2), -1);
                    draw_round_box(dis->hDC, pill, th_.sx(6),
                                   (active || pressed) ? th_.side_active_bg : th_.side_hover_bg,
                                   th_.side_hover_rim);
                    if (active) {
                        HBRUSH b = CreateSolidBrush(th_.side_active_bar);
                        RECT bar = {pill.left + 1, pill.top + 3, pill.left + th_.sx(4), pill.bottom - 3};
                        FillRect(dis->hDC, &bar, b); DeleteObject(b);
                    }
                }
                int lp_x = th_.sx(10);
                const win::GdipIcon* side_ic = nullptr;
                switch (id) {
                    case IDC_TOOL_INSTALL_WH: side_ic = &icon_tool_install_; break;
                    case IDC_TOOL_BACKUP:     side_ic = &icon_tool_backup_;  break;
                    case IDC_TOOL_RESTORE:    side_ic = &icon_tool_restore_; break;
                    case IDC_TOOL_EXPORT:     side_ic = &icon_tool_export_;  break;
                    case IDC_TOOL_BROWSE_WH:  side_ic = &icon_tool_browse_;  break;
                    case IDC_TOOL_ELEVATE:    side_ic = &icon_shield_;       break;
                    case IDC_TOOL_OPEN_CPL:   side_ic = &icon_tool_cpl_;     break;
                    default: break;
                }
                if (side_ic && side_ic->valid()) {
                    int isz = th_.sx(16);
                    win::draw_gdip_icon(dis->hDC, *side_ic, dis->rcItem.left + lp_x,
                                        (dis->rcItem.bottom - dis->rcItem.top - isz) / 2, isz);
                    lp_x += isz + th_.sx(6);
                }
                SetBkMode(dis->hDC, TRANSPARENT);
                HGDIOBJ of = SelectObject(dis->hDC, active ? th_.font_ui_sm_bold : th_.font_ui_small);
                SetTextColor(dis->hDC, disabled ? th_.text_muted
                                     : (active ? th_.side_heading : (hovered ? th_.side_link_hover : th_.side_link)));
                RECT tr = {dis->rcItem.left + lp_x, dis->rcItem.top, dis->rcItem.right - th_.sx(6), dis->rcItem.bottom};
                DrawTextW(dis->hDC, txt, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                SelectObject(dis->hDC, of);
                if (focused && !disabled) {
                    RECT fr = dis->rcItem; InflateRect(&fr, -th_.sx(3), -2);
                    DrawFocusRect(dis->hDC, &fr);
                }
                return TRUE;
            }
            if (is_header_pill_ctrl(id)) {
                bool active = (id == IDC_LANG_IT && lang_ == i18n::Lang::IT) ||
                              (id == IDC_LANG_EN && lang_ == i18n::Lang::EN);
                paint_header_pill_button(dis->hDC, dis->rcItem, txt, hovered, pressed, active, focused, th_);
                return TRUE;
            }
            if (is_preset_pill_ctrl(id)) {
                paint_preset_pill(dis->hDC, dis->rcItem, txt, id == IDC_PRE_SAFE, hovered, pressed, focused, th_);
                return TRUE;
            }
            if (id == IDC_BTN_APPLY || id == IDC_BANNER_PRIMARY || id == IDC_BTN_MOD_SINGLE_INST) {
                bool show_shield = install_.can_run_cli() && install_.writes_require_admin() && !host_.is_elevated &&
                                   (id == IDC_BANNER_PRIMARY || id == IDC_BTN_APPLY);
                paint_primary_button(dis->hDC, dis->rcItem, txt, hovered, pressed, disabled, focused,
                                     show_shield ? icon_shield_.hicon : nullptr, th_);
                return TRUE;
            }
            break;
        }

        case WM_COMMAND:
            on_command(LOWORD(wp), HIWORD(wp));
            return 0;

        case WM_APP_LOG_LINE:
        case WM_APP_PROGRESS:
        case WM_APP_REFRESH_DONE:
        case WM_APP_PLAN_DONE:
        case WM_APP_INSTALLER_DONE:
        case WM_APP_BACKUP_DONE:
            handle_worker_message(msg, wp, lp);
            return 0;

        case WM_CLOSE:
            if (busy_) {
                int r = MessageBoxW(hwnd_,
                    text::utf8_to_wide(i18n::tr(lang_,
                        "Un'operazione è ancora in corso. Vuoi annullarla e uscire?",
                        "An operation is still running. Cancel it and exit?")).c_str(),
                    L"Windhawk Control Panel Restorer", MB_YESNO | MB_ICONWARNING);
                if (r != IDYES) return 0;
                if (cancel_event_) SetEvent(cancel_event_);
            }
            wait_and_cleanup_worker();
            DestroyWindow(hwnd_);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

void MainWindow::rebuild_analysis() {
    report_ = conflicts::analyze_selection(selected_ids_, installed_mods_, host_, lang_);
}

void MainWindow::repopulate_list(bool preserve_focus) {
    if (preserve_focus) {
        std::string cur = focused_mod_id();
        if (!cur.empty()) focused_mod_id_ = cur;
    }

    int top_idx = static_cast<int>(SendMessageW(hList_, LB_GETTOPINDEX, 0, 0));
    SendMessageW(hList_, WM_SETREDRAW, FALSE, 0);
    SendMessageW(hList_, LB_RESETCONTENT, 0, 0);
    visible_mod_ids_.clear();

    std::string q = text::to_lower_ascii(text::trim(search_query_));
    int focus_row = -1;
    for (const auto& m : catalog::get_catalog()) {
        bool is_inst = installed_mods_.count(m.id) > 0;
        conflicts::Severity sev = conflicts::Severity::Info;
        conflicts::mod_warning_badge(m, report_, installed_mods_, lang_, sev);

        if (filter_ == SidebarFilter::Available && is_inst) continue;
        if (filter_ == SidebarFilter::Installed && !is_inst) continue;
        if (filter_ == SidebarFilter::WithWarnings && sev < conflicts::Severity::Warning) continue;
        if (filter_ == SidebarFilter::Optional && !m.optional_extra) continue;

        if (!q.empty()) {
            bool hit = text::contains_icase(friendly_title(m, lang_), q) ||
                       text::contains_icase(friendly_sub(m, lang_), q) ||
                       text::contains_icase(m.display_name, q) ||
                       text::contains_icase(m.id, q);
            if (!hit) continue;
        }

        int row = static_cast<int>(visible_mod_ids_.size());
        visible_mod_ids_.push_back(m.id);
        if (m.id == focused_mod_id_) focus_row = row;
        SendMessageW(hList_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L""));
    }

    if (focus_row < 0 && !visible_mod_ids_.empty()) {
        focus_row = 0;
        focused_mod_id_ = visible_mod_ids_[0];
    }
    if (focus_row >= 0) SendMessageW(hList_, LB_SETCURSEL, focus_row, 0);
    if (top_idx > 0 && top_idx < static_cast<int>(visible_mod_ids_.size())) {
        SendMessageW(hList_, LB_SETTOPINDEX, top_idx, 0);
    }

    SendMessageW(hList_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hList_, nullptr, TRUE);
}

void MainWindow::toggle_mod_checked(const std::string& id) {
    if (selected_ids_.count(id)) selected_ids_.erase(id);
    else selected_ids_.insert(id);
    rebuild_analysis();
    InvalidateRect(hList_, nullptr, FALSE);
    update_localized_labels();
    update_detail_pane();
    update_action_bar_state();
}

std::string MainWindow::focused_mod_id() const {
    int idx = static_cast<int>(SendMessageW(hList_, LB_GETCURSEL, 0, 0));
    if (idx >= 0 && idx < static_cast<int>(visible_mod_ids_.size())) {
        return visible_mod_ids_[static_cast<size_t>(idx)];
    }
    return focused_mod_id_;
}

std::vector<std::string> MainWindow::ordered_selected_ids() const {
    std::vector<std::string> out;
    for (const auto& m : catalog::get_catalog()) {
        if (selected_ids_.count(m.id)) out.push_back(m.id);
    }
    return out;
}

void MainWindow::update_detail_pane() {
    using i18n::tr;
    const auto* mod = catalog::find_mod(focused_mod_id_);
    suggested_companion_id_.clear();

    if (!mod) {
        SetWindowTextW(hEditDetail_, text::utf8_to_wide(tr(lang_,
            "Clicca su una funzione nell'elenco per leggere cosa fa.\nSpunta la casella a sinistra per sceglierla.",
            "Click any item in the list to see what it does.\nTick the checkbox on the left to select it.")).c_str());
        EnableWindow(hBtnModSingleInstall_, FALSE);
        EnableWindow(hBtnModToggle_, FALSE);
        EnableWindow(hBtnModRemove_, FALSE);
        EnableWindow(hBtnModWeb_, FALSE);
        EnableWindow(hBtnModLaunch_, FALSE);
        return;
    }

    auto it = installed_mods_.find(mod->id);
    bool is_installed = (it != installed_mods_.end());

    std::ostringstream ss;
    // Plain-language explanation first!
    ss << tr(lang_, mod->details) << "\n\n";

    // Simple, friendly bullet highlights (only what a regular user actually cares about)
    ss << tr(lang_, "In breve:\n", "Good to know:\n");
    ss << "• " << tr(lang_, "Non modifica i file di sistema di Windows (100% reversibile).",
                            "Does not edit Windows system files (100% reversible).") << "\n";
    if (mod->downloads_ms_symbols) {
        ss << "• " << tr(lang_, "Al primo avvio scarica in automatico i file originali Microsoft (verificati).",
                                "On first run, automatically downloads verified original Microsoft files.") << "\n";
    }
    if (mod->requires_svchost) {
        ss << "• " << tr(lang_, "Usa il servizio di sistema svchost.exe (lascialo attivo in Windhawk).",
                                "Uses the svchost.exe system process (keep it allowed in Windhawk).") << "\n";
    }
    if (mod->persistent_user_changes) {
        ss << "• " << tr(lang_, "Le preferenze che salvi al suo interno restano salvate nel tuo profilo.",
                                "Preferences you save inside this applet remain saved in your profile.") << "\n";
    }
    if (mod->cosmetic_only) {
        ss << "• " << tr(lang_, "Puramente visiva: Gruppo Home è stato rimosso da Windows 10 1803.",
                                "Visual only: Microsoft removed HomeGroup in Windows 10 1803.") << "\n";
    }
    if (mod->no_crash_guard_legacy_bin) {
        ss << "• " << tr(lang_, "Usa binari classici senza protezione anti-crash (non adatta a Windows Server).",
                                "Uses legacy binaries without crash guard (not for Windows Server).") << "\n";
    }
    if (mod->optional_extra) {
        ss << "• " << tr(lang_, "Mod extra opzionale (non inclusa nei preset automatici del Pannello di controllo).",
                                "Optional extra mod (not included in automatic Control Panel presets).") << "\n";
    }
    if (mod->requires_consent_inclusion) {
        ss << "\n" << tr(lang_, "PASSAGGIO OBBLIGATORIO IN WINDHAWK:", "REQUIRED WINDHAWK STEP:") << "\n"
           << tr(lang_,
                 "Windhawk esclude consent.exe di default. Dopo l'installazione apri Windhawk -> "
                 "Impostazioni -> Impostazioni avanzate -> Altre impostazioni avanzate e aggiungi "
                 "\"consent.exe\" alla Process inclusion list, altrimenti la mod non avrà effetto.\n"
                 "Scorciatoia di emergenza: Ctrl+Shift+F10 ripristina subito il prompt UAC nativo.",
                 "Windhawk excludes consent.exe by default. After installing, open Windhawk -> "
                 "Settings -> Advanced settings -> More advanced settings and add \"consent.exe\" "
                 "to the Process inclusion list, otherwise the mod has no effect.\n"
                 "Emergency hotkey: Ctrl+Shift+F10 immediately returns to the native UAC prompt.")
           << "\n";
    } else if (mod->optional_extra && !std::string(tr(lang_, mod->special_caution)).empty()) {
        ss << "• " << tr(lang_, mod->special_caution) << "\n";
    }

    // Active conflicts & companion tips in plain, clear words
    auto diags = conflicts::diagnostics_for_mod(report_, mod->id);
    bool pre_legacy_conflict = (mod->id == "win7-legacy-applet-restorer" &&
                                installed_mods_.count("restore-classic-cpls") > 0 &&
                                !selected_ids_.count(mod->id));
    if (pre_legacy_conflict) {
        ss << "\n" << tr(lang_, "AVVISO CONFLITTO:", "CONFLICT NOTICE:") << "\n"
           << tr(lang_,
                 "Hai già installata la vecchia mod 'restore-classic-cpls', che è incompatibile con questa. "
                 "Per sicurezza 'Consigliate (sicure)' la salta in automatico: rimuovi prima la vecchia mod se vuoi usarla.",
                 "You already have the older 'restore-classic-cpls' mod installed, which conflicts with this one. "
                 "For safety, 'Recommended (safe)' skips it automatically: remove the old mod first if you want to use it.")
           << "\n";
    }
    if (!diags.empty()) {
        ss << "\n" << tr(lang_, "AVVISI:", "NOTICES:") << "\n";
        for (const auto& d : diags) {
            if (d.severity == conflicts::Severity::Info && !show_tech_details_ && d.suggested_add_mod_id.empty()) {
                continue;
            }
            const char* tag = d.severity == conflicts::Severity::Error   ? tr(lang_, "[CONFLITTO] ", "[CONFLICT] ")
                            : d.severity == conflicts::Severity::Warning ? tr(lang_, "[NOTA] ",      "[NOTICE] ")
                                                                         : tr(lang_, "[CONSIGLIO] ", "[TIP] ");
            ss << tag << d.title << "\n" << d.message << "\n\n";
            if (!d.suggested_add_mod_id.empty() &&
                !selected_ids_.count(d.suggested_add_mod_id) &&
                !installed_mods_.count(d.suggested_add_mod_id)) {
                suggested_companion_id_ = d.suggested_add_mod_id;
            }
        }
    }

    // Optional technical details block (hidden by default for maximum simplicity!)
    if (show_tech_details_) {
        ss << "\n──────────────────────────────\n";
        ss << tr(lang_, "DETTAGLI TECNICI", "TECHNICAL DETAILS") << "\n";
        ss << "• ID: " << mod->id << "\n";
        ss << "• " << tr(lang_, "Nome Windhawk: ", "Windhawk name: ") << mod->display_name << "\n";
        ss << "• " << tr(lang_, "Autore: ", "Author: ") << mod->author << " · v" << mod->catalog_version << "\n";
        ss << "• " << tr(lang_, "Architettura: ", "Architecture: ") << catalog::arch_label(mod->arch, lang_) << "\n";
        ss << "• " << tr(lang_, "Build testate: ", "Tested builds: ") << tr(lang_, mod->tested_builds) << "\n";
        ss << "• @include: ";
        for (size_t i = 0; i < mod->target_processes.size(); ++i) {
            if (i) ss << ", ";
            ss << mod->target_processes[i];
        }
        ss << "\n";
        if (!mod->direct_launch_cmd.empty()) {
            ss << "• " << tr(lang_, "Comando apertura: ", "Launch command: ") << mod->direct_launch_cmd << "\n";
        }
        if (std::string dl = tr(lang_, mod->download_note); !dl.empty()) {
            ss << "• " << dl << "\n";
        }
        ss << "• URL: " << mod->url << "\n";
    }

    SetWindowTextW(hEditDetail_, text::utf8_to_wide(to_crlf(ss.str())).c_str());

    if (!suggested_companion_id_.empty()) {
        std::string label = tr(lang_, "+ Aggiungi anche Sblocco Pannello", "+ Add Unblock Control Panel too");
        SetWindowTextW(hBtnModCompanion_, text::utf8_to_wide(label).c_str());
    }

    bool can_cli = install_.can_run_cli() && !busy_;
    SetWindowTextW(hBtnModToggle_, text::utf8_to_wide(
        is_installed && it->second.enabled
            ? tr(lang_, "Disattiva", "Pause")
            : tr(lang_, "Riattiva", "Enable")).c_str());
    SetWindowTextW(hBtnModSingleInstall_, text::utf8_to_wide(
        install_.can_run_cli()
            ? tr(lang_, "Installa solo questa...", "Install this one...")
            : tr(lang_, "Installa prima Windhawk 2.0", "Install Windhawk 2.0 first")).c_str());
    EnableWindow(hBtnModSingleInstall_, (install_.can_run_cli() && !busy_) ? TRUE : FALSE);
    EnableWindow(hBtnModToggle_, (can_cli && is_installed) ? TRUE : FALSE);
    EnableWindow(hBtnModRemove_, (can_cli && is_installed) ? TRUE : FALSE);
    EnableWindow(hBtnModWeb_, TRUE);
    EnableWindow(hBtnModLaunch_, !mod->direct_launch_cmd.empty() ? TRUE : FALSE);

    // Sync button visibility / layout cleanly
    RECT crc{};
    GetClientRect(hwnd_, &crc);
    if (crc.right > 0 && crc.bottom > 0) layout(crc.right, crc.bottom);
}

void MainWindow::update_banner_controls() {
    using i18n::tr;
    icon_banner_.reset();

    if (install_.can_run_cli()) {
        bool need_uac = (install_.writes_require_admin() && !host_.is_elevated) || last_mod_list_needs_uac_;
        icon_banner_ = win::create_ui_icon(need_uac ? win::ICON_UAC_SHIELD : win::ICON_STATUS_OK, th_.sx(24), host_.is_wine);
        if (need_uac) {
            SetWindowTextW(hBtnBannerPrimary_, text::utf8_to_wide(tr(lang_, "Avvia come Admin", "Run as Admin")).c_str());
            ShowWindow(hBtnBannerPrimary_, SW_SHOW);
            EnableWindow(hBtnBannerPrimary_, !busy_);
        } else {
            ShowWindow(hBtnBannerPrimary_, SW_HIDE);
        }
        ShowWindow(hBtnBannerSecondary_, SW_HIDE); // kept tidy in sidebar "Scegli cartella..."
    } else if (!host_.is_win10_or_newer()) {
        icon_banner_ = win::create_ui_icon(win::ICON_STATUS_WARN, th_.sx(24), host_.is_wine);
        SetWindowTextW(hBtnBannerPrimary_, text::utf8_to_wide(
            tr(lang_, "Release Windhawk...", "Windhawk releases...")).c_str());
        ShowWindow(hBtnBannerPrimary_, SW_SHOW);
        EnableWindow(hBtnBannerPrimary_, !busy_);
        SetWindowTextW(hBtnBannerSecondary_, text::utf8_to_wide(tr(lang_, "Sfoglia...", "Browse...")).c_str());
        ShowWindow(hBtnBannerSecondary_, SW_SHOW);
        EnableWindow(hBtnBannerSecondary_, !busy_);
    } else if (install_.status == cli::InstallStatus::IncompleteNoIni ||
               install_.status == cli::InstallStatus::IncompleteNoCore) {
        icon_banner_ = win::create_ui_icon(win::ICON_STATUS_ERR, th_.sx(24), host_.is_wine);
        SetWindowTextW(hBtnBannerPrimary_, text::utf8_to_wide(tr(lang_, "Reinstalla Windhawk 2.0...", "Install Windhawk 2.0...")).c_str());
        ShowWindow(hBtnBannerPrimary_, SW_SHOW);
        EnableWindow(hBtnBannerPrimary_, !busy_);
        SetWindowTextW(hBtnBannerSecondary_, text::utf8_to_wide(tr(lang_, "Sfoglia...", "Browse...")).c_str());
        ShowWindow(hBtnBannerSecondary_, SW_SHOW);
        EnableWindow(hBtnBannerSecondary_, !busy_);
    } else {
        icon_banner_ = win::create_ui_icon(win::ICON_STATUS_WARN, th_.sx(24), host_.is_wine);
        SetWindowTextW(hBtnBannerPrimary_, text::utf8_to_wide(
            install_.status == cli::InstallStatus::LegacyV1
                ? tr(lang_, "Aggiorna a 2.0...", "Upgrade to 2.0...")
                : tr(lang_, "Installa Windhawk 2.0...", "Install Windhawk 2.0...")).c_str());
        ShowWindow(hBtnBannerPrimary_, SW_SHOW);
        EnableWindow(hBtnBannerPrimary_, !busy_);
        SetWindowTextW(hBtnBannerSecondary_, text::utf8_to_wide(tr(lang_, "Ho già la cartella", "Browse...")).c_str());
        ShowWindow(hBtnBannerSecondary_, SW_SHOW);
        EnableWindow(hBtnBannerSecondary_, !busy_);
    }

    EnableWindow(hToolBackup_,  (install_.can_run_cli() && !busy_) ? TRUE : FALSE);
    EnableWindow(hToolRestore_, (install_.can_run_cli() && !busy_) ? TRUE : FALSE);

    RECT crc{};
    GetClientRect(hwnd_, &crc);
    if (crc.right > 0 && crc.bottom > 0) layout(crc.right, crc.bottom);
}

void MainWindow::update_action_bar_state() {
    using i18n::tr;
    size_t nsel = selected_ids_.size();
    int n_new = 0, n_upd = 0;
    for (const auto& id : selected_ids_) {
        auto it = installed_mods_.find(id);
        if (it == installed_mods_.end()) ++n_new;
        else if (it->second.update_available) ++n_upd;
    }

    if (!busy_) {
        std::ostringstream ss;
        if (nsel == 0) {
            ss << tr(lang_,
                "Spunta le funzioni da ripristinare, oppure clicca \"Consigliate (sicure)\".",
                "Tick the features you want to restore, or click \"Recommended (safe)\".");
        } else {
            ss << nsel << (nsel == 1 ? tr(lang_, " funzione selezionata", " feature selected")
                                     : tr(lang_, " funzioni selezionate", " features selected"));
            if (report_.error_count > 0) {
                ss << "  ·  " << report_.error_count
                   << (report_.error_count == 1 ? tr(lang_, " conflitto da verificare", " conflict to review")
                                                : tr(lang_, " conflitti da verificare", " conflicts to review"));
            } else if (report_.warning_count > 0) {
                ss << "  ·  " << report_.warning_count
                   << (report_.warning_count == 1 ? tr(lang_, " avviso", " notice")
                                                  : tr(lang_, " avvisi", " notices"));
            } else {
                ss << tr(lang_, "  ·  Nessun conflitto", "  ·  No conflicts");
            }
        }
        SetWindowTextW(hLblSelection_, text::utf8_to_wide(ss.str()).c_str());
    }

    std::string btn_txt;
    if (nsel == 0) {
        btn_txt = tr(lang_, "Scegli cosa installare", "Select items to install");
    } else if (n_new > 0 && n_upd > 0) {
        btn_txt = tr(lang_, "Installa / Aggiorna (", "Install / Update (") + std::to_string(n_new + n_upd) + ")...";
    } else if (n_upd > 0 && n_new == 0) {
        btn_txt = tr(lang_, "Aggiorna ", "Update ") + std::to_string(n_upd) + "...";
    } else {
        btn_txt = tr(lang_, "Installa ", "Install ") + std::to_string(nsel) +
                  (nsel == 1 ? tr(lang_, " selezionata...", " selected...")
                             : tr(lang_, " selezionate...", " selected..."));
    }
    SetWindowTextW(hBtnApply_, text::utf8_to_wide(btn_txt).c_str());
    EnableWindow(hBtnApply_, (!busy_ && nsel > 0) ? TRUE : FALSE);
    InvalidateRect(hBtnApply_, nullptr, FALSE);
    InvalidateRect(hwnd_, &rc_steps_, FALSE);
    update_status_bar();
}

void MainWindow::update_status_bar(const std::string& left_msg) {
    using i18n::tr;
    if (!left_msg.empty()) last_status_msg_ = left_msg;
    std::string p0 = last_status_msg_.empty()
        ? (install_.can_run_cli()
            ? tr(lang_, "Pronto. Backup automatico attivo prima delle modifiche.",
                        "Ready. Automatic backup enabled before changes.")
            : tr(lang_, "Installa Windhawk 2.0 (pre-release) per iniziare.",
                        "Install Windhawk 2.0 (pre-release) to begin."))
        : last_status_msg_;
    int cat_inst = 0;
    for (const auto& m : catalog::get_catalog()) if (installed_mods_.count(m.id)) ++cat_inst;
    std::string p1 = tr(lang_, "Selezionate: ", "Selected: ") + std::to_string(selected_ids_.size()) +
                     "  |  " + tr(lang_, "Installate: ", "Installed: ") + std::to_string(cat_inst) + "/" +
                     std::to_string(catalog::get_catalog().size());
    if (static_cast<int>(installed_mods_.size()) > cat_inst) {
        p1 += " (" + std::to_string(installed_mods_.size()) + " tot.)";
    }
    SendMessageW(hStatus_, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(text::utf8_to_wide(p0).c_str()));
    SendMessageW(hStatus_, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(text::utf8_to_wide(p1).c_str()));
    SendMessageW(hStatus_, SB_SETTEXTW, 2, reinterpret_cast<LPARAM>(text::utf8_to_wide(host_.display_os).c_str()));
}

void MainWindow::set_log_expanded(bool expanded) {
    if (log_expanded_ == expanded) return;
    log_expanded_ = expanded;
    ShowWindow(hEditLog_, log_expanded_ ? SW_SHOW : SW_HIDE);
    ShowWindow(hBtnLogCopy_, log_expanded_ ? SW_SHOW : SW_HIDE);
    ShowWindow(hBtnLogSave_, log_expanded_ ? SW_SHOW : SW_HIDE);
    ShowWindow(hBtnLogClear_, log_expanded_ ? SW_SHOW : SW_HIDE);
    update_localized_labels();
    RECT crc{}; GetClientRect(hwnd_, &crc);
    layout(crc.right, crc.bottom);
}

void MainWindow::append_log(const std::string& line) {
    std::string entry = line + "\r\n";
    if (log_buffer_.size() > 320 * 1024) log_buffer_.erase(0, 128 * 1024);
    log_buffer_ += entry;
    int len = GetWindowTextLengthW(hEditLog_);
    if (len > 300000) {
        SetWindowTextW(hEditLog_, text::utf8_to_wide(log_buffer_).c_str());
        len = GetWindowTextLengthW(hEditLog_);
    } else {
        SendMessageW(hEditLog_, EM_SETSEL, len, len);
        std::wstring we = text::utf8_to_wide(entry);
        SendMessageW(hEditLog_, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(we.c_str()));
    }
    SendMessageW(hEditLog_, EM_SCROLLCARET, 0, 0);
}

void MainWindow::clear_log() { log_buffer_.clear(); SetWindowTextW(hEditLog_, L""); }

void MainWindow::copy_log_to_clipboard() {
    std::wstring w = text::utf8_to_wide(log_buffer_);
    if (w.empty() || !OpenClipboard(hwnd_)) return;
    EmptyClipboard();
    size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool copied = false;
    if (hg) {
        void* dst = GlobalLock(hg);
        if (dst) {
            memcpy(dst, w.c_str(), bytes);
            GlobalUnlock(hg);
            if (SetClipboardData(CF_UNICODETEXT, hg)) {
                copied = true;
            } else {
                GlobalFree(hg);
            }
        } else {
            GlobalFree(hg);
        }
    }
    CloseClipboard();
    update_status_bar(copied
        ? i18n::tr(lang_, "Log copiato negli appunti.", "Log copied to clipboard.")
        : i18n::tr(lang_, "Impossibile copiare il log negli appunti.", "Unable to copy log to clipboard."));
}

void MainWindow::save_log_to_file() {
    using i18n::tr;
    std::string path = browse_save_file(hwnd_,
        text::utf8_to_wide(tr(lang_, "Salva log tecnico", "Save technical log")).c_str(),
        L"Text files (*.txt;*.log)\0*.txt;*.log\0All files (*.*)\0*.*\0\0",
        L"txt", text::utf8_to_wide("windhawk-cpl-log-" + win::make_timestamp_compact() + ".txt"));
    if (path.empty()) return;
    if (write_utf8_file(path, log_buffer_, true)) {
        update_status_bar(tr(lang_, "Log salvato.", "Log saved."));
    } else {
        std::string msg = std::string(tr(lang_,
            "Impossibile salvare il file di log (cartella mancante, protetta o disco pieno):\n",
            "Unable to save the log file (missing folder, read-only target, or disk full):\n")) + path;
        append_log("[ERROR] " + msg);
        MessageBoxW(hwnd_, text::utf8_to_wide(msg).c_str(),
                    L"Windhawk Control Panel Restorer", MB_OK | MB_ICONWARNING);
    }
}

void MainWindow::on_command(int id, int code) {
    if (id == IDC_LIST_MODS && code == LBN_SELCHANGE) {
        int idx = static_cast<int>(SendMessageW(hList_, LB_GETCURSEL, 0, 0));
        if (idx >= 0 && idx < static_cast<int>(visible_mod_ids_.size())) {
            focused_mod_id_ = visible_mod_ids_[static_cast<size_t>(idx)];
            update_detail_pane();
        }
        return;
    }

    switch (id) {
        case IDC_LANG_IT: on_toggle_language(i18n::Lang::IT); break;
        case IDC_LANG_EN: on_toggle_language(i18n::Lang::EN); break;
        case IDC_BTN_REFRESH: if (!busy_) start_refresh_worker(); break;
        case IDC_BTN_ABOUT: show_about_dialog(hwnd_, th_, lang_, host_, install_); break;

        case IDC_EDIT_SEARCH:
            if (code == EN_CHANGE) {
                int len = GetWindowTextLengthW(hEditSearch_);
                std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
                GetWindowTextW(hEditSearch_, buf.data(), len + 1);
                buf.resize(static_cast<size_t>(len));
                search_query_ = text::wide_to_utf8(buf);
                repopulate_list(true);
                update_detail_pane();
            }
            break;

        case IDC_NAV_ALL:
        case IDC_NAV_AVAILABLE:
        case IDC_NAV_INSTALLED:
        case IDC_NAV_WARNINGS:
        case IDC_NAV_OPTIONAL:
            filter_ = (id == IDC_NAV_ALL)       ? SidebarFilter::All
                    : (id == IDC_NAV_AVAILABLE) ? SidebarFilter::Available
                    : (id == IDC_NAV_INSTALLED) ? SidebarFilter::Installed
                    : (id == IDC_NAV_WARNINGS)  ? SidebarFilter::WithWarnings
                                                : SidebarFilter::Optional;
            repopulate_list();
            update_detail_pane();
            for (HWND hb : {hNavAll_, hNavAvailable_, hNavInstalled_, hNavWarnings_, hNavOptional_}) {
                if (hb) InvalidateRect(hb, nullptr, FALSE);
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;

        case IDC_PRE_SAFE:    on_preset_recommended_safe(); break;
        case IDC_PRE_APPLETS: on_preset_all_applets(); break;
        case IDC_PRE_CLEAR:   on_clear_selection(); break;

        case IDC_TOOL_INSTALL_WH: if (!busy_) on_install_windhawk(); break;
        case IDC_TOOL_BACKUP:     if (!busy_) on_backup_export(); break;
        case IDC_TOOL_RESTORE:    if (!busy_) on_backup_restore(); break;
        case IDC_TOOL_EXPORT: {
            using i18n::tr;
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 1, text::utf8_to_wide(tr(lang_, "Script PowerShell (.ps1)...", "PowerShell script (.ps1)...")).c_str());
            AppendMenuW(menu, MF_STRING, 2, text::utf8_to_wide(tr(lang_, "Script Batch (.cmd)...", "Batch script (.cmd)...")).c_str());
            RECT br{}; GetWindowRect(hToolExport_, &br);
            int pick = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, br.right, br.top, 0, hwnd_, nullptr);
            DestroyMenu(menu);
            if (pick == 1) on_export_script(true);
            else if (pick == 2) on_export_script(false);
            break;
        }
        case IDC_TOOL_BROWSE_WH:  if (!busy_) on_browse_windhawk_dir(); break;
        case IDC_TOOL_ELEVATE:    if (!host_.is_elevated) on_relaunch_elevated(); break;
        case IDC_TOOL_OPEN_CPL:   win::launch_control_panel_route(hwnd_, "control.exe"); break;

        case IDC_BANNER_PRIMARY:
            if (busy_) break;
            if (install_.can_run_cli() && install_.writes_require_admin() && !host_.is_elevated) on_relaunch_elevated();
            else on_install_windhawk();
            break;
        case IDC_BANNER_SECONDARY:
            if (!busy_) on_browse_windhawk_dir();
            break;

        case IDC_CHK_TECH_DETAILS:
            show_tech_details_ = (SendMessageW(hChkTechDetails_, BM_GETCHECK, 0, 0) == BST_CHECKED);
            update_detail_pane();
            break;
        case IDC_BTN_MOD_COMPANION:   on_add_companion_mod(); break;
        case IDC_BTN_MOD_SINGLE_INST: if (!busy_) on_install_single_focused(); break;
        case IDC_BTN_MOD_TOGGLE:      if (!busy_) on_toggle_enable_focused(); break;
        case IDC_BTN_MOD_REMOVE:      if (!busy_) on_remove_focused(); break;
        case IDC_BTN_MOD_LAUNCH:      on_launch_focused_applet(); break;
        case IDC_BTN_MOD_WEB:         on_open_focused_url(); break;

        case IDC_BTN_APPLY:  if (!busy_) on_apply_selected(); break;
        case IDC_BTN_CANCEL: on_cancel_worker(); break;

        case IDC_LOG_TOGGLE: set_log_expanded(!log_expanded_); break;
        case IDC_LOG_COPY:   copy_log_to_clipboard(); break;
        case IDC_LOG_SAVE:   save_log_to_file(); break;
        case IDC_LOG_CLEAR:  clear_log(); break;
    }
}

void MainWindow::on_toggle_language(i18n::Lang new_lang) {
    if (lang_ == new_lang) return;
    lang_ = new_lang;
    win::seh::set_crash_ui_language(lang_ == i18n::Lang::IT);
    last_status_msg_.clear();
    rebuild_analysis();
    update_localized_labels();
    InvalidateRect(hList_, nullptr, FALSE);
    update_detail_pane();
    update_banner_controls();
    update_action_bar_state();
}

// Smart conflict-free recommended preset for effortless 1-click setup!
void MainWindow::on_preset_recommended_safe() {
    using i18n::tr;
    selected_ids_.clear();
    const bool has_ext_rcc = installed_mods_.count("restore-classic-cpls") > 0;
    const bool arm64 = (host_.arch == conflicts::HostArch::ARM64);

    // Core clean set with ZERO internal overlaps and zero svchost/no-guard quirks
    const char* safe_ids[] = {
        "win7-legacy-applet-restorer",           // skipped automatically if restore-classic-cpls is present
        "win7-display-control-panel-restorer",
        "performance-info-tools-restorer",
        "windows-update-control-panel-restorer",
        "win7-user-account-page-restorer",
        "language-applet-restorer",
        "win7-default-programs-applet-restorer",
        "control-panel-revival",                 // avoids Settings redirects & pairs cleanly with Default Programs
        "win7-please-wait-restorer"
    };
    bool skipped_legacy_for_conflict = false;
    for (const char* id : safe_ids) {
        if (std::string(id) == "win7-legacy-applet-restorer" && has_ext_rcc) {
            skipped_legacy_for_conflict = true;
            continue;
        }
        const auto* m = catalog::find_mod(id);
        if (!m) continue;
        if (arm64 && m->arch == catalog::ArchSupport::X64Only) continue;
        if (host_.is_server && m->server_unsupported) continue;
        // Skip already up-to-date installed mods so the user only sees new/updatable work!
        auto it = installed_mods_.find(id);
        if (it != installed_mods_.end() && !it->second.update_available) continue;
        selected_ids_.insert(id);
    }

    rebuild_analysis();
    repopulate_list(true);
    update_localized_labels();
    update_detail_pane();
    update_action_bar_state();

    if (skipped_legacy_for_conflict) {
        update_status_bar(tr(lang_,
            "Selezionate le consigliate (esclusa Legacy Applet per conflitto con restore-classic-cpls).",
            "Recommended selected (skipped Legacy Applet to avoid conflict with restore-classic-cpls)."));
    } else {
        update_status_bar(tr(lang_,
            "Selezionate le funzioni consigliate senza conflitti!",
            "Selected conflict-free recommended features!"));
    }
}

void MainWindow::on_preset_all_applets() {
    selected_ids_.clear();
    for (const auto& m : catalog::get_catalog()) {
        if (m.category == catalog::Category::ClassicApplet) {
            if (host_.arch == conflicts::HostArch::ARM64 && m.arch == catalog::ArchSupport::X64Only) continue;
            if (host_.is_server && m.server_unsupported) continue;
            selected_ids_.insert(m.id);
        }
    }
    rebuild_analysis();
    repopulate_list(true);
    update_localized_labels();
    update_detail_pane();
    update_action_bar_state();
    update_status_bar(i18n::tr(lang_, "Selezionate tutte le applet classiche.", "Selected all classic applets."));
}

void MainWindow::on_clear_selection() {
    selected_ids_.clear();
    rebuild_analysis();
    repopulate_list(true);
    update_localized_labels();
    update_detail_pane();
    update_action_bar_state();
    update_status_bar(i18n::tr(lang_, "Selezione azzerata.", "Selection cleared."));
}

void MainWindow::on_add_companion_mod() {
    if (suggested_companion_id_.empty()) return;
    selected_ids_.insert(suggested_companion_id_);
    rebuild_analysis();
    repopulate_list(true);
    update_localized_labels();
    update_detail_pane();
    update_action_bar_state();
}

void MainWindow::on_open_focused_url() {
    if (const auto* m = catalog::find_mod(focused_mod_id())) win::open_url_safe(hwnd_, m->url);
}

void MainWindow::on_launch_focused_applet() {
    using i18n::tr;
    if (const auto* m = catalog::find_mod(focused_mod_id())) {
        if (!m->direct_launch_cmd.empty()) {
            append_log("Launch: " + m->direct_launch_cmd);
            if (!win::launch_control_panel_route(hwnd_, m->direct_launch_cmd)) {
                append_log(tr(lang_,
                    "[AVVISO] Impossibile aprire l'applet richiesta (file o route non disponibile su questo sistema).",
                    "[WARN] Unable to open the requested applet (file or route unavailable on this system)."));
                update_status_bar(tr(lang_,
                    "Applet non disponibile su questo sistema.",
                    "Applet unavailable on this system."));
            }
        }
    }
}

void MainWindow::on_install_single_focused() {
    std::string id = focused_mod_id();
    if (!id.empty()) on_apply_mods({id});
}

void MainWindow::on_apply_selected() {
    auto ids = ordered_selected_ids();
    if (!ids.empty()) on_apply_mods(ids);
}

void MainWindow::on_apply_mods(const std::vector<std::string>& ids) {
    using i18n::tr;
    if (ids.empty()) return;

    if (!install_.can_run_cli()) {
        if (!host_.is_win10_or_newer()) {
            const auto* first_mod = catalog::find_mod(ids.front());
            int ans = MessageBoxW(hwnd_,
                text::utf8_to_wide(tr(lang_,
                    "L'installazione automatica richiede Windhawk 2.0 (windhawk-cli.exe), che supporta solo Windows 10 e Windows 11 a 64-bit.\n\n"
                    "Su questo sistema (es. Windows 8.1) puoi installare manualmente le mod compatibili usando Windhawk 1.7.3:\n"
                    "• Premi SÌ per aprire nel browser la pagina ufficiale della mod selezionata.\n"
                    "• Premi NO per vedere comunque l'anteprima comandi ed esportare uno script per un PC Windows 10/11.",
                    "Automated installation requires Windhawk 2.0 (windhawk-cli.exe), which only supports 64-bit Windows 10 and Windows 11.\n\n"
                    "On this OS (such as Windows 8.1), you can install compatible mods manually using Windhawk 1.7.3:\n"
                    "• Click YES to open the selected mod's official Windhawk page in your browser.\n"
                    "• Click NO to preview commands and export a script for a Windows 10/11 PC.")).c_str(),
                text::utf8_to_wide(tr(lang_, "Modalità compatibilità OS", "OS compatibility mode")).c_str(),
                MB_YESNOCANCEL | MB_ICONINFORMATION);
            if (ans == IDYES) {
                win::open_url_safe(hwnd_, first_mod ? first_mod->url : std::string(release::kOfficialReleasesPage));
                return;
            }
            if (ans != IDNO) return;
        } else {
            int ans = MessageBoxW(hwnd_,
                text::utf8_to_wide(tr(lang_,
                    "Prima di installare le funzioni serve Windhawk 2.0 (pre-release).\n\n"
                    "• Premi SÌ per scaricare e installare Windhawk 2.0 dalla fonte ufficiale.\n"
                    "• Premi NO per vedere comunque i comandi ed esportare uno script.",
                    "Windhawk 2.0 (pre-release) is required before installing features.\n\n"
                    "• Click YES to download and install Windhawk 2.0 from the official source.\n"
                    "• Click NO to preview commands anyway and export a script.")).c_str(),
                text::utf8_to_wide(tr(lang_, "Serve Windhawk 2.0", "Windhawk 2.0 needed")).c_str(),
                MB_YESNOCANCEL | MB_ICONINFORMATION);
            if (ans == IDYES) { on_install_windhawk(); return; }
            if (ans != IDNO) return;
        }
    }

    std::set<std::string> target_set(ids.begin(), ids.end());
    auto sub_report = conflicts::analyze_selection(target_set, installed_mods_, host_, lang_);

    planner::InstallOptions init_opts;
    init_opts.create_backup_first = install_.can_run_cli() && !installed_mods_.empty();
    init_opts.update_if_available = true;
    init_opts.allow_reinstall_existing = false;
    init_opts.allow_replace_external = false;
    std::string def_bk = default_backup_dir_ + "\\windhawk-backup-" + win::make_timestamp_compact() + ".json";

    auto choice = show_apply_mods_dialog(hwnd_, th_, lang_, install_, ids, installed_mods_, sub_report, init_opts, def_bk);
    if (choice.export_ps1) { on_export_script(true, &choice.options); return; }
    if (choice.export_cmd) { on_export_script(false, &choice.options); return; }
    if (!choice.confirmed) return;

    if (install_.writes_require_admin() && !host_.is_elevated && !install_.is_mock_cli) {
        int r = MessageBoxW(hwnd_,
            text::utf8_to_wide(tr(lang_,
                "Per installare le mod servono i permessi di Amministratore (UAC).\n\nVuoi riavviare l'app come Amministratore adesso?",
                "Administrator permission (UAC) is needed to install mods.\n\nRestart as Administrator now?")).c_str(),
            text::utf8_to_wide(tr(lang_, "Permessi Amministratore", "Administrator permission")).c_str(),
            MB_YESNOCANCEL | MB_ICONWARNING);
        if (r == IDYES) { on_relaunch_elevated(); return; }
        if (r != IDNO) return;
    }

    if (choice.options.create_backup_first) ensure_dir_exists_utf8(default_backup_dir_);

    if (install_.can_run_cli()) {
        DWORD cli_attr = GetFileAttributesW(text::utf8_to_wide(install_.cli_path).c_str());
        if (cli_attr == INVALID_FILE_ATTRIBUTES || (cli_attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            MessageBoxW(hwnd_, text::utf8_to_wide(tr(lang_,
                "Il file windhawk-cli.exe non è più presente nella cartella rilevata. Verrà eseguito un nuovo controllo.",
                "windhawk-cli.exe is no longer present in the detected folder. A refresh will now run.")).c_str(),
                L"Windhawk Control Panel Restorer", MB_OK | MB_ICONWARNING);
            start_refresh_worker();
            return;
        }
    }

    auto plan = planner::build_install_plan(
        install_.cli_path, install_.root_dir, ids, installed_mods_, choice.options, lang_);
    if (plan.executable_step_count() == 0) {
        MessageBoxW(hwnd_,
            text::utf8_to_wide(tr(lang_,
                "Le funzioni scelte sono già installate e aggiornate.\nPer reinstallarle spunta l'opzione di reinstallazione nella finestra di conferma.",
                "Selected features are already installed and up to date.\nTick the reinstall option in the confirmation dialog if you want to reinstall them.")).c_str(),
            L"Windhawk Control Panel Restorer", MB_OK | MB_ICONINFORMATION);
        return;
    }

    // Automatically open log drawer while executing so user can watch live progress
    set_log_expanded(true);
    start_plan_worker(plan, choice.continue_on_error, tr(lang_, "Installazione funzioni", "Installing features"));
}

void MainWindow::on_export_script(bool as_powershell, const planner::InstallOptions* custom_opts) {
    using i18n::tr;
    auto ids = ordered_selected_ids();
    if (ids.empty()) {
        int ans = MessageBoxW(hwnd_,
            text::utf8_to_wide(tr(lang_,
                "Non hai selezionato nessuna funzione. Vuoi esportare lo script con quelle consigliate?",
                "No items selected. Export a script with the recommended safe set?")).c_str(),
            L"Windhawk Control Panel Restorer", MB_YESNO | MB_ICONQUESTION);
        if (ans != IDYES) return;
        ids = {
            "win7-display-control-panel-restorer", "performance-info-tools-restorer",
            "windows-update-control-panel-restorer", "win7-user-account-page-restorer",
            "language-applet-restorer", "win7-default-programs-applet-restorer",
            "control-panel-revival", "win7-please-wait-restorer"
        };
    }

    planner::InstallOptions opts;
    if (custom_opts) opts = *custom_opts;
    else {
        opts.update_if_available = true;
        opts.allow_reinstall_existing = false;
        opts.create_backup_first = true;
        opts.backup_out_path = ".\\windhawk-backup.json";
    }

    std::string cli_p = install_.cli_path.empty() ? "C:\\Program Files\\Windhawk\\windhawk-cli.exe" : install_.cli_path;
    std::string root_p = install_.root_dir.empty() ? "C:\\Program Files\\Windhawk" : install_.root_dir;
    std::string body = as_powershell
        ? planner::generate_powershell_script(cli_p, root_p, install_.portable, ids, opts, lang_)
        : planner::generate_batch_script(cli_p, root_p, install_.portable, ids, opts, lang_);

    std::string dest = browse_save_file(hwnd_,
        text::utf8_to_wide(as_powershell ? tr(lang_, "Salva script PowerShell", "Save PowerShell script")
                                         : tr(lang_, "Salva script Batch", "Save Batch script")).c_str(),
        as_powershell ? L"PowerShell (*.ps1)\0*.ps1\0All (*.*)\0*.*\0\0"
                      : L"Batch (*.cmd)\0*.cmd\0All (*.*)\0*.*\0\0",
        as_powershell ? L"ps1" : L"cmd",
        as_powershell ? L"install-classic-cpl-mods.ps1" : L"install-classic-cpl-mods.cmd");
    if (dest.empty()) return;
    if (write_utf8_file(dest, body, as_powershell)) {
        append_log(tr(lang_, "Script salvato: ", "Script saved: ") + dest);
        update_status_bar(tr(lang_, "Script salvato con successo!", "Script saved successfully!"));
    } else {
        std::string msg = std::string(tr(lang_,
            "Impossibile salvare lo script (cartella mancante, sola lettura o disco pieno):\n",
            "Unable to save the script (missing folder, read-only target, or disk full):\n")) + dest;
        append_log("[ERROR] " + msg);
        MessageBoxW(hwnd_, text::utf8_to_wide(msg).c_str(),
                    L"Windhawk Control Panel Restorer", MB_OK | MB_ICONWARNING);
    }
}

void MainWindow::on_toggle_enable_focused() {
    using i18n::tr;
    if (!install_.can_run_cli()) return;
    std::string id = focused_mod_id();
    auto it = installed_mods_.find(id);
    if (it == installed_mods_.end()) return;
    auto op = it->second.enabled ? planner::StepKind::Disable : planner::StepKind::Enable;
    auto plan = planner::build_lifecycle_plan(install_.cli_path, install_.root_dir, op, {id},
                                              installed_mods_, false, "", false, lang_);
    if (plan.executable_step_count() > 0) {
        start_plan_worker(plan, false, op == planner::StepKind::Disable
            ? tr(lang_, "Disattivazione funzione", "Pausing feature")
            : tr(lang_, "Riattivazione funzione", "Enabling feature"));
    }
}

void MainWindow::on_remove_focused() {
    using i18n::tr;
    if (!install_.can_run_cli()) return;
    std::string id = focused_mod_id();
    if (!installed_mods_.count(id)) return;
    auto ch = show_remove_mod_dialog(hwnd_, th_, lang_, install_.cli_path, install_.root_dir, {id});
    if (!ch.confirmed) return;
    std::string bk;
    if (ch.create_backup_first) {
        ensure_dir_exists_utf8(default_backup_dir_);
        bk = default_backup_dir_ + "\\pre-remove-" + id + "-" + win::make_timestamp_compact() + ".json";
    }
    auto plan = planner::build_lifecycle_plan(install_.cli_path, install_.root_dir,
        planner::StepKind::Remove, {id}, installed_mods_, ch.create_backup_first, bk, true, lang_);
    set_log_expanded(true);
    start_plan_worker(plan, false, tr(lang_, "Disinstallazione funzione", "Uninstalling feature"));
}

void MainWindow::on_install_windhawk() {
    using i18n::tr;
    if (!host_.is_win10_or_newer()) {
        int ans = MessageBoxW(hwnd_,
            text::utf8_to_wide(tr(lang_,
                "Windhawk 2.0 ha rimosso il supporto a Windows 7, 8 e 8.1 e richiede Windows 10 o 11 a 64-bit.\n\n"
                "Per evitare di danneggiare o fallire l'installazione su questo sistema, l'installer automatico di Windhawk 2.0 è disattivato.\n"
                "Vuoi aprire la pagina ufficiale delle release GitHub di Windhawk (dove puoi scaricare Windhawk 1.7.3 per Windows 7/8/8.1)?",
                "Windhawk 2.0 dropped support for Windows 7, 8, and 8.1 and requires 64-bit Windows 10 or 11.\n\n"
                "To avoid a broken installation on this OS, the automated Windhawk 2.0 installer is disabled.\n"
                "Do you want to open Windhawk's official GitHub Releases page (where Windhawk 1.7.3 for Windows 7/8/8.1 is available)?")).c_str(),
            text::utf8_to_wide(tr(lang_, "Windhawk 2.0 richiede Windows 10+", "Windhawk 2.0 requires Windows 10+")).c_str(),
            MB_YESNO | MB_ICONWARNING);
        if (ans == IDYES) {
            win::open_url_safe(hwnd_, release::kOfficialReleasesPage);
        }
        return;
    }
    auto on_pin  = release::pinned_windhawk_2_0_beta1(false);
    auto off_pin = release::pinned_windhawk_2_0_beta1(true);
    auto check_live = [&](bool prefer_offline, release::WindhawkReleaseAsset& out, std::string& msg) -> bool {
        auto r = win::https_get_string(release::kOfficialReleasesApi, 2 * 1024 * 1024, nullptr);
        if (!r.ok) {
            msg = std::string(tr(lang_, "GitHub non raggiungibile (uso 2.0.0-beta.1 verificata): ",
                                        "GitHub unreachable (using verified 2.0.0-beta.1): ")) + r.error_text;
            return false;
        }
        std::string err;
        if (!release::select_latest_v2_release_from_api(r.body, prefer_offline, out, err)) {
            msg = err;
            return false;
        }
        msg = std::string(tr(lang_, "Verificata online: ", "Verified online: ")) + out.tag_name;
        return true;
    };
    auto ch = show_install_windhawk_dialog(hwnd_, th_, lang_, install_, on_pin, off_pin, check_live);
    if (!ch.confirmed) return;
    if (!release::is_official_download_url(ch.asset.download_url)) return;
    set_log_expanded(true);
    start_download_installer_worker(ch);
}

void MainWindow::on_browse_windhawk_dir() {
    using i18n::tr;
    std::string dir = browse_for_folder(hwnd_,
        text::utf8_to_wide(tr(lang_, "Scegli la cartella di Windhawk 2.0", "Choose your Windhawk 2.0 folder")),
        install_.root_dir);
    if (dir.empty()) return;
    startup_.windhawk_dir_override = dir;
    append_log("Folder: " + dir);
    start_refresh_worker();
}

void MainWindow::on_backup_export() {
    using i18n::tr;
    if (!install_.can_run_cli()) return;
    DWORD cli_attr = GetFileAttributesW(text::utf8_to_wide(install_.cli_path).c_str());
    if (cli_attr == INVALID_FILE_ATTRIBUTES || (cli_attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        MessageBoxW(hwnd_, text::utf8_to_wide(tr(lang_,
            "Il file windhawk-cli.exe non è più presente nella cartella rilevata. Verrà eseguito un nuovo controllo.",
            "windhawk-cli.exe is no longer present in the detected folder. A refresh will now run.")).c_str(),
            L"Windhawk Control Panel Restorer", MB_OK | MB_ICONWARNING);
        start_refresh_worker();
        return;
    }
    ensure_dir_exists_utf8(default_backup_dir_);
    std::string dest = browse_save_file(hwnd_,
        text::utf8_to_wide(tr(lang_, "Salva backup Windhawk", "Save Windhawk backup")).c_str(),
        L"Windhawk Backup (*.json;*.zip)\0*.json;*.zip\0All (*.*)\0*.*\0\0",
        L"json", text::utf8_to_wide("windhawk-backup-" + win::make_timestamp_compact() + ".json"));
    if (!dest.empty()) start_backup_export_worker(dest);
}

void MainWindow::on_backup_restore() {
    using i18n::tr;
    if (!install_.can_run_cli()) return;
    DWORD cli_attr = GetFileAttributesW(text::utf8_to_wide(install_.cli_path).c_str());
    if (cli_attr == INVALID_FILE_ATTRIBUTES || (cli_attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        MessageBoxW(hwnd_, text::utf8_to_wide(tr(lang_,
            "Il file windhawk-cli.exe non è più presente nella cartella rilevata. Verrà eseguito un nuovo controllo.",
            "windhawk-cli.exe is no longer present in the detected folder. A refresh will now run.")).c_str(),
            L"Windhawk Control Panel Restorer", MB_OK | MB_ICONWARNING);
        start_refresh_worker();
        return;
    }
    std::string src = browse_open_file(hwnd_,
        text::utf8_to_wide(tr(lang_, "Scegli un backup salvato", "Choose a saved backup")).c_str(),
        L"Windhawk Backup (*.json;*.zip)\0*.json;*.zip\0All (*.*)\0*.*\0\0");
    if (src.empty()) return;

    DWORD src_attr = GetFileAttributesW(text::utf8_to_wide(src).c_str());
    if (src_attr == INVALID_FILE_ATTRIBUTES || (src_attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        MessageBoxW(hwnd_, text::utf8_to_wide(std::string(tr(lang_,
            "Il file di backup selezionato non esiste più o non è accessibile:\n",
            "The selected backup file no longer exists or cannot be accessed:\n")) + src).c_str(),
            L"Windhawk Control Panel Restorer", MB_OK | MB_ICONWARNING);
        return;
    }

    auto args = cli::build_args_data_inspect(install_.cli_path, src);
    auto pr = win::run_process_capture(args, install_.root_dir, 10000, nullptr, nullptr);
    cli::ArchiveManifestSummary manifest;
    std::string note;
    if (pr.launched && pr.exit_code == 0) {
        auto env = cli::parse_cli_envelope(pr.stdout_utf8);
        if (env.parsed && env.success) manifest = cli::parse_data_inspect_data(env.data);
        else note = env.error.message;
    } else {
        note = "Inspect exit " + std::to_string(pr.exit_code);
    }
    auto ch = show_restore_backup_dialog(hwnd_, th_, lang_, src, manifest, note);
    if (ch.confirmed) start_backup_import_worker(src, ch.overwrite_conflicts, ch.confirm_restart);
}

void MainWindow::on_relaunch_elevated() {
    using i18n::tr;
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::vector<std::wstring> params = {L"--lang", lang_ == i18n::Lang::IT ? L"it" : L"en"};
    if (!startup_.windhawk_dir_override.empty()) {
        params.push_back(L"--windhawk-dir");
        params.push_back(text::utf8_to_wide(startup_.windhawk_dir_override));
    }
    if (!startup_.allow_default_probe) params.push_back(L"--no-default-probe");
    std::wstring ps;
    for (size_t i = 0; i < params.size(); ++i) {
        if (i) ps.push_back(L' ');
        ps += text::quote_win32_arg_w(params[i]);
    }
    auto r = win::launch_shell_executable(hwnd_, exe, ps, L"", true, false);
    if (r.launched) PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    else if (r.user_cancelled_uac) update_status_bar(tr(lang_, "Richiesta Amministratore annullata.", "Admin prompt cancelled."));
}

void MainWindow::on_cancel_worker() {
    if (!busy_ || !cancel_event_) return;
    SetEvent(cancel_event_);
    EnableWindow(hBtnCancel_, FALSE);
    update_status_bar(i18n::tr(lang_, "Annullamento in corso...", "Cancelling..."));
}

void MainWindow::set_busy(bool busy, const std::string& status_text, bool marquee) {
    busy_ = busy;
    if (busy) {
        ResetEvent(cancel_event_);
        LONG_PTR st = GetWindowLongPtrW(hProgress_, GWL_STYLE);
        if (marquee) {
            SetWindowLongPtrW(hProgress_, GWL_STYLE, st | PBS_MARQUEE);
            SendMessageW(hProgress_, PBM_SETMARQUEE, TRUE, 35);
        } else {
            SendMessageW(hProgress_, PBM_SETMARQUEE, FALSE, 0);
            SetWindowLongPtrW(hProgress_, GWL_STYLE, st & ~PBS_MARQUEE);
            SendMessageW(hProgress_, PBM_SETRANGE32, 0, 100);
            SendMessageW(hProgress_, PBM_SETPOS, 0, 0);
        }
        SetWindowTextW(hLblSelection_, text::utf8_to_wide(status_text).c_str());
        update_status_bar(status_text);
    } else {
        SendMessageW(hProgress_, PBM_SETMARQUEE, FALSE, 0);
    }
    EnableWindow(hBtnRefresh_, !busy);
    EnableWindow(hBtnPreSafe_, !busy);
    EnableWindow(hBtnPreApplets_, !busy);
    EnableWindow(hBtnPreClear_, !busy);
    EnableWindow(hToolInstallWh_, !busy);
    EnableWindow(hToolBrowseWh_, !busy);
    EnableWindow(hList_, !busy);
    EnableWindow(hBtnCancel_, busy);
    update_banner_controls();
    update_detail_pane();
    update_action_bar_state();
}

void MainWindow::wait_and_cleanup_worker() {
    if (worker_thread_) {
        if (cancel_event_) SetEvent(cancel_event_);
        WaitForSingleObject(worker_thread_, 5000);
        CloseHandle(worker_thread_);
        worker_thread_ = nullptr;
    }
}

void MainWindow::start_refresh_worker() {
    if (busy_) return;
    wait_and_cleanup_worker();
    struct Ctx { HWND hwnd; HANDLE cancel; std::string ov; bool def; i18n::Lang lang; };
    auto* ctx = new Ctx{hwnd_, cancel_event_, startup_.windhawk_dir_override, startup_.allow_default_probe, lang_};
    set_busy(true, i18n::tr(lang_, "Controllo Windhawk 2.0...", "Checking Windhawk 2.0..."), true);

    worker_thread_ = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        auto* out = new RefreshPayload();
        win::seh::FaultInfo fi;
        bool ok = win::seh::run("worker_refresh", [&]() {
            out->install = win::detect_windhawk_installation(c->ov, c->def);
            if (out->install.can_run_cli()) {
                post_log(c->hwnd, "Windhawk CLI: " + out->install.cli_path + " (" + out->install.discovery_source + ")");
                auto args = cli::build_args_mod_list(out->install.cli_path, out->install.root_dir);
                post_log(c->hwnd, "$ " + text::build_win32_cmdline(args));
                auto pr = win::run_process_capture(args, out->install.root_dir, 15000, c->cancel,
                    [&](const std::string& l, bool err) { if (err) post_log(c->hwnd, "  [stderr] " + l); });
                if (pr.launched) {
                    auto env = cli::parse_cli_envelope(pr.stdout_utf8);
                    if (pr.exit_code == 0 && env.parsed && env.success) {
                        cli::parse_mod_list_data(env.data, out->mods);
                        out->cli_ok = true;
                        post_log(c->hwnd, "  -> OK (" + std::to_string(out->mods.size()) + " mod)");
                    } else {
                        out->needs_uac = env.parsed && env.error.needs_elevation();
                        out->error_text = cli::explain_exit_code(pr.exit_code, env.parsed ? &env.error : nullptr, c->lang);
                        post_log(c->hwnd, "  -> exit " + std::to_string(pr.exit_code) + ": " + out->error_text);
                    }
                } else {
                    out->error_text = "CreateProcessW error " + std::to_string(pr.win32_error);
                }
            } else {
                post_log(c->hwnd, "Windhawk 2.0 not detected (read-only check).");
            }
        }, &fi);
        if (!ok) {
            out->cli_ok = false;
            out->error_text = win::seh::format_fault_summary(fi, c->lang == i18n::Lang::IT);
        }
        if (!PostMessageW(c->hwnd, WM_APP_REFRESH_DONE, 0, reinterpret_cast<LPARAM>(out))) delete out;
        delete c;
        return 0;
    }, ctx, 0, nullptr);
    if (!worker_thread_) {
        delete ctx;
        set_busy(false, i18n::tr(lang_, "Impossibile avviare il thread di controllo.", "Unable to start refresh worker."));
    }
}

void MainWindow::start_plan_worker(const planner::ActionPlan& plan, bool cont, const std::string& title) {
    if (busy_) return;
    wait_and_cleanup_worker();
    struct Ctx { HWND hwnd; HANDLE cancel; std::string root; planner::ActionPlan plan; bool cont; std::string title; i18n::Lang lang; };
    auto* ctx = new Ctx{hwnd_, cancel_event_, install_.root_dir, plan, cont, title, lang_};
    set_busy(true, title + "...", false);

    worker_thread_ = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        auto* res = new PlanResultPayload();
        res->op_title = c->title;
        res->total_exec = c->plan.executable_step_count();
        res->skipped = c->plan.skip_count;

        win::seh::FaultInfo fi;
        bool ok = win::seh::run("worker_plan", [&]() {
            int done = 0;
            for (const auto& step : c->plan.steps) {
                if (step.kind == planner::StepKind::SkipExisting || step.argv.empty()) {
                    post_log(c->hwnd, "[SKIP] " + step.mod_id + " — " + step.reason);
                    continue;
                }
                if (WaitForSingleObject(c->cancel, 0) == WAIT_OBJECT_0) { res->cancelled = true; break; }

                std::string step_name = step.mod_id.empty()
                    ? i18n::tr(c->lang, "Backup sicurezza...", "Safety backup...")
                    : step.mod_id;
                if (const auto* cm = catalog::find_mod(step.mod_id)) step_name = friendly_title(*cm, c->lang);
                std::string lbl = "[" + std::to_string(done + 1) + "/" + std::to_string(res->total_exec) + "] " + step_name;
                post_progress(c->hwnd, res->total_exec > 0 ? (done * 100) / res->total_exec : 0, lbl);
                post_log(c->hwnd, "$ " + text::build_win32_cmdline(step.argv));

                auto pr = win::run_process_capture(step.argv, c->root, 600000, c->cancel,
                    [&](const std::string& l, bool err) { if (err) post_log(c->hwnd, "  [stderr] " + l); });
                if (pr.cancelled) { res->cancelled = true; post_log(c->hwnd, "  -> CANCELLED"); break; }
                if (!pr.launched) {
                    ++res->failed;
                    res->error_lines.push_back(step_name + ": Win32 " + std::to_string(pr.win32_error));
                    if (!c->cont) break;
                    ++done; continue;
                }
                auto env = cli::parse_cli_envelope(pr.stdout_utf8);
                if (pr.exit_code == 0 && (!env.parsed || env.success)) {
                    ++res->succeeded;
                    post_log(c->hwnd, "  -> OK (exit 0)");
                } else if (pr.exit_code == static_cast<int>(cli::ExitCode::RestartRequired)) {
                    ++res->succeeded; res->restart_required = true;
                    post_log(c->hwnd, "  -> OK (restart required, exit 8)");
                } else {
                    ++res->failed;
                    if (env.parsed && env.error.needs_elevation()) res->needs_uac = true;
                    std::string d = cli::explain_exit_code(pr.exit_code, env.parsed ? &env.error : nullptr, c->lang);
                    res->error_lines.push_back(step_name + ": " + d);
                    post_log(c->hwnd, "  -> FAILED (exit " + std::to_string(pr.exit_code) + "): " + d);
                    if (res->needs_uac || !c->cont) break;
                }
                ++done;
                post_progress(c->hwnd, res->total_exec > 0 ? (done * 100) / res->total_exec : 100);
            }
        }, &fi);
        if (!ok) {
            ++res->failed;
            res->error_lines.push_back(win::seh::format_fault_summary(fi, c->lang == i18n::Lang::IT));
        }
        if (!PostMessageW(c->hwnd, WM_APP_PLAN_DONE, 0, reinterpret_cast<LPARAM>(res))) delete res;
        delete c;
        return 0;
    }, ctx, 0, nullptr);
    if (!worker_thread_) {
        delete ctx;
        set_busy(false, i18n::tr(lang_, "Impossibile avviare il thread operativo.", "Unable to start operation worker."));
    }
}

void MainWindow::start_download_installer_worker(const InstallWindhawkChoice& choice) {
    if (busy_) return;
    wait_and_cleanup_worker();
    struct Ctx { HWND hwnd; HANDLE cancel; InstallWindhawkChoice ch; i18n::Lang lang; };
    auto* ctx = new Ctx{hwnd_, cancel_event_, choice, lang_};
    set_busy(true, i18n::tr(lang_, "Download Windhawk 2.0...", "Downloading Windhawk 2.0..."), false);

    worker_thread_ = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        auto* out = new InstallerPayload();
        out->choice = c->ch;
        win::seh::FaultInfo fi;
        bool ok = win::seh::run("worker_download_installer", [&]() {
            text::normalize_sha256(c->ch.asset.sha256_hex, out->expected_sha);
            wchar_t tmp[MAX_PATH] = {}; GetTempPathW(MAX_PATH, tmp);
            std::wstring dir = std::wstring(tmp) + L"WindhawkControlPanelRestorer";
            SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
            out->file_path = dir + L"\\" + text::utf8_to_wide(c->ch.asset.asset_name);

            post_log(c->hwnd, "HTTPS GET " + c->ch.asset.download_url);
            auto dl = win::https_download_file(c->ch.asset.download_url, out->file_path, c->cancel,
                [&](uint64_t got, uint64_t tot) {
                    uint64_t d = tot ? tot : c->ch.asset.size_bytes;
                    int pct = d > 0 ? static_cast<int>((got * 100) / d) : 0;
                    char buf[64];
                    std::snprintf(buf, sizeof(buf), "Download: %.1f / %.1f MB (%d%%)",
                                  got / (1024.0 * 1024.0), d / (1024.0 * 1024.0), pct);
                    post_progress(c->hwnd, pct, buf);
                });
            if (dl.cancelled) out->cancelled = true;
            else if (!dl.ok) out->error_text = dl.error_text;
            else {
                out->downloaded = true;
                text::normalize_sha256(dl.sha256_hex, out->computed_sha);
                post_log(c->hwnd, "SHA-256: " + out->computed_sha);
                if (!out->expected_sha.empty()) {
                    if (out->computed_sha == out->expected_sha) {
                        out->sha_verified = true;
                        post_log(c->hwnd, "SHA-256 OK!");
                    } else {
                        out->sha_mismatch = true;
                        out->error_text = "SHA-256 mismatch!";
                        DeleteFileW(out->file_path.c_str());
                    }
                }
                if (!out->sha_mismatch) {
                    out->auth = win::verify_authenticode_signature(out->file_path);
                    post_log(c->hwnd, "Authenticode: " + out->auth.summary);
                }
            }
        }, &fi);
        if (!ok) {
            out->downloaded = false;
            out->error_text = win::seh::format_fault_summary(fi, c->lang == i18n::Lang::IT);
        }
        if (!PostMessageW(c->hwnd, WM_APP_INSTALLER_DONE, 0, reinterpret_cast<LPARAM>(out))) delete out;
        delete c;
        return 0;
    }, ctx, 0, nullptr);
    if (!worker_thread_) {
        delete ctx;
        set_busy(false, i18n::tr(lang_, "Impossibile avviare il thread di download.", "Unable to start download worker."));
    }
}

void MainWindow::start_backup_export_worker(const std::string& dest_file) {
    if (busy_) return;
    wait_and_cleanup_worker();
    struct Ctx { HWND hwnd; HANDLE cancel; std::string cli, root, dest; i18n::Lang lang; };
    auto* ctx = new Ctx{hwnd_, cancel_event_, install_.cli_path, install_.root_dir, dest_file, lang_};
    set_busy(true, i18n::tr(lang_, "Salvataggio backup...", "Saving backup..."), true);

    worker_thread_ = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        auto* out = new BackupPayload();
        win::seh::FaultInfo fi;
        bool ok = win::seh::run("worker_backup_export", [&]() {
            auto args = cli::build_args_data_export(c->cli, c->root, c->dest, true);
            post_log(c->hwnd, "$ " + text::build_win32_cmdline(args));
            auto pr = win::run_process_capture(args, c->root, 60000, c->cancel, nullptr);
            out->cancelled = pr.cancelled;
            auto env = cli::parse_cli_envelope(pr.stdout_utf8);
            if (pr.launched && pr.exit_code == 0 && (!env.parsed || env.success)) {
                out->ok = true;
                out->summary = std::string(i18n::tr(c->lang, "Backup salvato:\n", "Backup saved:\n")) + c->dest;
            } else {
                out->needs_uac = env.parsed && env.error.needs_elevation();
                out->summary = cli::explain_exit_code(pr.exit_code, env.parsed ? &env.error : nullptr, c->lang);
            }
        }, &fi);
        if (!ok) {
            out->ok = false;
            out->summary = win::seh::format_fault_summary(fi, c->lang == i18n::Lang::IT);
        }
        if (!PostMessageW(c->hwnd, WM_APP_BACKUP_DONE, 0, reinterpret_cast<LPARAM>(out))) delete out;
        delete c;
        return 0;
    }, ctx, 0, nullptr);
    if (!worker_thread_) {
        delete ctx;
        set_busy(false, i18n::tr(lang_, "Impossibile avviare il thread di backup.", "Unable to start backup worker."));
    }
}

void MainWindow::start_backup_import_worker(const std::string& src_file, bool ov, bool rst) {
    if (busy_) return;
    wait_and_cleanup_worker();
    struct Ctx { HWND hwnd; HANDLE cancel; std::string cli, root, src; bool ov, rst; i18n::Lang lang; };
    auto* ctx = new Ctx{hwnd_, cancel_event_, install_.cli_path, install_.root_dir, src_file, ov, rst, lang_};
    set_busy(true, i18n::tr(lang_, "Ripristino backup...", "Restoring backup..."), true);

    worker_thread_ = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        auto* out = new BackupPayload();
        out->is_import = true;
        win::seh::FaultInfo fi;
        bool ok = win::seh::run("worker_backup_import", [&]() {
            auto args = cli::build_args_data_import(c->cli, c->root, c->src, c->ov, c->rst, true);
            post_log(c->hwnd, "$ " + text::build_win32_cmdline(args));
            auto pr = win::run_process_capture(args, c->root, 120000, c->cancel, nullptr);
            out->cancelled = pr.cancelled;
            auto env = cli::parse_cli_envelope(pr.stdout_utf8);
            if (pr.launched && (pr.exit_code == 0 || pr.exit_code == 8)) {
                out->ok = true; out->restart_required = (pr.exit_code == 8);
                out->summary = i18n::tr(c->lang, "Backup ripristinato con successo!", "Backup restored successfully!");
            } else {
                out->needs_uac = env.parsed && env.error.needs_elevation();
                out->summary = cli::explain_exit_code(pr.exit_code, env.parsed ? &env.error : nullptr, c->lang);
            }
        }, &fi);
        if (!ok) {
            out->ok = false;
            out->summary = win::seh::format_fault_summary(fi, c->lang == i18n::Lang::IT);
        }
        if (!PostMessageW(c->hwnd, WM_APP_BACKUP_DONE, 0, reinterpret_cast<LPARAM>(out))) delete out;
        delete c;
        return 0;
    }, ctx, 0, nullptr);
    if (!worker_thread_) {
        delete ctx;
        set_busy(false, i18n::tr(lang_, "Impossibile avviare il thread di ripristino.", "Unable to start restore worker."));
    }
}

void MainWindow::prompt_uac_relaunch_if_needed(const std::string& reason) {
    using i18n::tr;
    if (host_.is_elevated) return;
    std::string msg = reason + "\n\n" + tr(lang_,
        "Servono i permessi di Amministratore (UAC). Vuoi riavviare l'app come Amministratore?",
        "Administrator permission (UAC) is required. Restart as Administrator?");
    if (MessageBoxW(hwnd_, text::utf8_to_wide(msg).c_str(),
                    L"Windhawk Control Panel Restorer", MB_YESNO | MB_ICONWARNING) == IDYES) {
        on_relaunch_elevated();
    }
}

void MainWindow::handle_worker_message(UINT msg, WPARAM wp, LPARAM lp) {
    using i18n::tr;
    if (msg == WM_APP_LOG_LINE) {
        auto* s = reinterpret_cast<std::string*>(lp);
        if (s) { append_log(*s); delete s; }
        return;
    }
    if (msg == WM_APP_PROGRESS) {
        SendMessageW(hProgress_, PBM_SETPOS, wp, 0);
        auto* s = reinterpret_cast<std::string*>(lp);
        if (s) {
            SetWindowTextW(hLblSelection_, text::utf8_to_wide(*s).c_str());
            update_status_bar(*s);
            delete s;
        }
        return;
    }

    if (worker_thread_) {
        WaitForSingleObject(worker_thread_, 1000);
        CloseHandle(worker_thread_);
        worker_thread_ = nullptr;
    }

    if (msg == WM_APP_REFRESH_DONE) {
        auto* p = reinterpret_cast<RefreshPayload*>(lp);
        if (!p) return;
        install_ = std::move(p->install);
        installed_mods_ = std::move(p->mods);
        last_mod_list_err_ = p->cli_ok ? "" : p->error_text;
        last_mod_list_needs_uac_ = p->needs_uac;
        delete p;

        rebuild_analysis();
        set_busy(false);
        update_localized_labels();
        repopulate_list(true);
        update_detail_pane();
        update_banner_controls();
        update_action_bar_state();
        update_status_bar(install_.can_run_cli()
            ? tr(lang_, "Pronto. Backup automatico attivo prima delle modifiche.",
                        "Ready. Automatic backup enabled before changes.")
            : tr(lang_, "Installa Windhawk 2.0 (pre-release) per iniziare.",
                        "Install Windhawk 2.0 (pre-release) to begin."));
        return;
    }

    if (msg == WM_APP_PLAN_DONE) {
        auto* r = reinterpret_cast<PlanResultPayload*>(lp);
        if (!r) return;
        set_busy(false);
        // Deselect installed items after a completely clean run so step state resets cleanly
        if (r->failed == 0 && !r->cancelled) selected_ids_.clear();

        std::ostringstream ss;
        if (r->failed == 0 && !r->cancelled) {
            ss << tr(lang_, "Fatto! Operazione completata con successo.\n\n", "All done! Completed successfully.\n\n");
        } else {
            ss << r->op_title << "\n\n";
        }
        ss << tr(lang_, "Completate: ", "Completed: ") << r->succeeded << " / " << r->total_exec << "\n";
        if (r->skipped > 0) ss << tr(lang_, "Saltate (già installate): ", "Skipped (already installed): ") << r->skipped << "\n";
        if (r->failed > 0)  ss << tr(lang_, "Errori: ", "Errors: ") << r->failed << "\n";
        if (r->restart_required) {
            ss << "\n" << tr(lang_, "Riavvia Windhawk o il PC per completare l'attivazione.",
                                    "Restart Windhawk or your PC to finish activating.") << "\n";
        }
        for (const auto& e : r->error_lines) ss << "• " << e << "\n";

        if (r->needs_uac && !host_.is_elevated) prompt_uac_relaunch_if_needed(ss.str());
        else MessageBoxW(hwnd_, text::utf8_to_wide(ss.str()).c_str(),
                         text::utf8_to_wide(r->op_title).c_str(),
                         MB_OK | (r->failed > 0 ? MB_ICONWARNING : MB_ICONINFORMATION));
        delete r;
        start_refresh_worker();
        return;
    }

    if (msg == WM_APP_INSTALLER_DONE) {
        auto* p = reinterpret_cast<InstallerPayload*>(lp);
        if (!p) return;
        set_busy(false);
        if (p->cancelled) { delete p; return; }
        if (!p->downloaded || p->sha_mismatch) {
            MessageBoxW(hwnd_, text::utf8_to_wide(p->error_text).c_str(),
                        L"Windhawk Control Panel Restorer", MB_OK | MB_ICONERROR);
            delete p; return;
        }
        if (p->auth.status == win::AuthenticodeStatus::UntrustedOrInvalid ||
            p->auth.status == win::AuthenticodeStatus::Unsigned) {
            std::string wm = "SHA-256: " + std::string(p->sha_verified ? "OK" : "N/A") +
                             "\nAuthenticode: " + p->auth.summary + "\n\n" +
                             tr(lang_, "Avviare comunque l'installer ufficiale?", "Launch the official installer anyway?");
            if (MessageBoxW(hwnd_, text::utf8_to_wide(wm).c_str(), L"Windhawk Control Panel Restorer",
                            MB_YESNO | MB_ICONWARNING) != IDYES) {
                delete p; return;
            }
        }
        std::wstring params; bool elev = false;
        if (p->choice.mode == WindhawkInstallMode::SilentStandard) { params = L"/S /STANDARD"; elev = !host_.is_elevated; }
        else if (p->choice.mode == WindhawkInstallMode::SilentPortable) { params = L"/S /PORTABLE /D=" + text::utf8_to_wide(p->choice.portable_dir); }
        auto lr = win::launch_shell_executable(hwnd_, p->file_path, params, L"", elev, true);
        if (lr.launched) {
            if (p->choice.mode == WindhawkInstallMode::SilentPortable && !p->choice.portable_dir.empty())
                startup_.windhawk_dir_override = p->choice.portable_dir;
            delete p;
            start_refresh_worker();
            return;
        }
        delete p;
        return;
    }

    if (msg == WM_APP_BACKUP_DONE) {
        auto* p = reinterpret_cast<BackupPayload*>(lp);
        if (!p) return;
        set_busy(false);
        if (p->needs_uac && !host_.is_elevated) prompt_uac_relaunch_if_needed(p->summary);
        else if (!p->cancelled) {
            MessageBoxW(hwnd_, text::utf8_to_wide(p->summary).c_str(),
                        L"Windhawk Control Panel Restorer", MB_OK | (p->ok ? MB_ICONINFORMATION : MB_ICONERROR));
        }
        bool refresh = p->is_import && p->ok;
        delete p;
        if (refresh) start_refresh_worker();
    }
}

} // namespace cpl::ui
