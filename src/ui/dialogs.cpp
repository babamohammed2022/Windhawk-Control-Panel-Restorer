#include "dialogs.h"
#include "../core/mod_catalog.h"
#include "../core/text_util.h"
#include "../win/process_runner.h"
#include "../win/seh_guard.h"

#include <commdlg.h>
#include <shlobj.h>
#include <cstdio>
#include <sstream>

namespace cpl::ui {

namespace {

constexpr const wchar_t* kModalClass = L"WcprModalDialogWnd";

LRESULT CALLBACK modal_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

void ensure_modal_class_registered(HINSTANCE hinst) {
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = modal_wnd_proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kModalClass;
    RegisterClassExW(&wc);
    registered = true;
}

struct ModalLoopState {
    bool done = false;
    int code = IDCANCEL;
    HWND hwnd = nullptr;
    const Theme* th = nullptr;
    std::wstring banner_title;
    std::wstring banner_sub;
    bool banner_warn = false;
    int banner_h = 56;
    std::function<LRESULT(HWND, UINT, WPARAM, LPARAM)> handler;
};

LRESULT CALLBACK modal_wnd_proc_inner(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

LRESULT CALLBACK modal_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT ret = 0;
    bool ok = win::seh::run("modal_wnd_proc", [&]() {
        ret = modal_wnd_proc_inner(hwnd, msg, wp, lp);
    });
    if (!ok) {
        if (msg == WM_PAINT) ValidateRect(hwnd, nullptr);
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return ret;
}

LRESULT CALLBACK modal_wnd_proc_inner(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* st = reinterpret_cast<ModalLoopState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        st = reinterpret_cast<ModalLoopState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
        if (st) st->hwnd = hwnd;
        return TRUE;
    }
    if (!st) return DefWindowProcW(hwnd, msg, wp, lp);

    if (msg == WM_PAINT && st->th) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT crc{};
        GetClientRect(hwnd, &crc);
        HBRUSH bg = CreateSolidBrush(st->th->bg_window);
        FillRect(hdc, &crc, bg);
        DeleteObject(bg);

        // Top Win7 dialog banner (cerulean blue or pre-release amber)
        RECT brc = {0, 0, crc.right, st->banner_h};
        if (st->banner_warn && !st->th->high_contrast) {
            fill_gradient_v(hdc, brc, RGB(194, 118, 12), RGB(154, 86, 8));
        } else {
            fill_gradient_v(hdc, brc, st->th->header_top, st->th->header_bottom);
        }
        RECT line = {0, st->banner_h - 1, crc.right, st->banner_h};
        HBRUSH lb = CreateSolidBrush(st->banner_warn && !st->th->high_contrast ? RGB(116, 62, 4) : st->th->header_border);
        FillRect(hdc, &line, lb);
        DeleteObject(lb);

        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ of = SelectObject(hdc, st->th->font_section);
        SetTextColor(hdc, st->th->header_text);
        RECT tr1 = {st->th->sx(16), st->th->sx(10), crc.right - st->th->sx(16), st->th->sx(30)};
        DrawTextW(hdc, st->banner_title.c_str(), -1, &tr1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, st->th->font_ui_small);
        SetTextColor(hdc, st->banner_warn && !st->th->high_contrast ? RGB(255, 243, 214) : st->th->header_subtext);
        RECT tr2 = {st->th->sx(16), st->th->sx(30), crc.right - st->th->sx(16), st->banner_h - st->th->sx(6)};
        DrawTextW(hdc, st->banner_sub.c_str(), -1, &tr2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, of);

        if (st->handler) st->handler(hwnd, WM_APP + 1, reinterpret_cast<WPARAM>(hdc), 0);
        // Subtle inner frame for visual crispness
        draw_frame_rect(hdc, crc, st->th->card_border);
        EndPaint(hwnd, &ps);
        return 0;
    }

    if (msg == WM_CTLCOLORSTATIC && st->th) {
        HDC hdc = reinterpret_cast<HDC>(wp);
        HWND ctrl = reinterpret_cast<HWND>(lp);
        LONG_PTR tag = GetWindowLongPtrW(ctrl, GWLP_USERDATA);
        if (tag == 1) { // amber highlight notice
            SetBkColor(hdc, st->th->status_warn_bg);
            SetTextColor(hdc, st->th->status_warn_fg);
            return reinterpret_cast<LRESULT>(st->th->br_warn_bg);
        }
        if (tag == 2) { // white card/read-only edit
            SetBkColor(hdc, st->th->log_bg);
            SetTextColor(hdc, st->th->log_fg);
            return reinterpret_cast<LRESULT>(st->th->br_log);
        }
        SetBkColor(hdc, st->th->bg_window);
        SetTextColor(hdc, st->th->text_primary);
        return reinterpret_cast<LRESULT>(st->th->br_window);
    }

    if (msg == WM_CLOSE) {
        st->code = IDCANCEL;
        st->done = true;
        return 0;
    }

    if (st->handler) {
        LRESULT r = st->handler(hwnd, msg, wp, lp);
        if (r != -999999) return r;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int run_modal_window(HWND owner, const Theme& th, const std::wstring& win_title,
                     int client_w_96, int client_h_96, ModalLoopState& st,
                     const std::function<void(HWND, int cw, int ch)>& populate_fn) {
    HINSTANCE hinst = GetModuleHandleW(nullptr);
    ensure_modal_class_registered(hinst);

    st.th = &th;
    st.banner_h = th.sx(56);
    int cw = th.sx(client_w_96);
    int ch = th.sx(client_h_96);
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME;
    DWORD ex_style = WS_EX_DLGMODALFRAME;
    RECT wr = {0, 0, cw, ch};
    AdjustWindowRectEx(&wr, style, FALSE, ex_style);
    int ww = wr.right - wr.left;
    int wh = wr.bottom - wr.top;

    // Center over owner (clamped to work area)
    RECT orc{};
    if (owner && IsWindow(owner)) GetWindowRect(owner, &orc);
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &orc, 0);
    int x = orc.left + ((orc.right - orc.left) - ww) / 2;
    int y = orc.top + ((orc.bottom - orc.top) - wh) / 2;
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    if (x < wa.left) x = wa.left + 8;
    if (y < wa.top) y = wa.top + 8;
    if (x + ww > wa.right) x = wa.right - ww - 8;
    if (y + wh > wa.bottom) y = wa.bottom - wh - 8;

    HWND dlg = CreateWindowExW(ex_style, kModalClass, win_title.c_str(), style,
                               x, y, ww, wh, owner, nullptr, hinst, &st);
    if (!dlg) return IDCANCEL;

    populate_fn(dlg, cw, ch);

    if (owner && IsWindow(owner)) EnableWindow(owner, FALSE);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);

    MSG msg{};
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            st.code = IDCANCEL;
            st.done = true;
            break;
        }
        if (IsDialogMessageW(dlg, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (owner && IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    DestroyWindow(dlg);
    return st.code;
}

HWND mk_ctrl(HWND parent, const wchar_t* cls, const std::string& text_utf8,
             DWORD style, DWORD ex_style, int x, int y, int w, int h,
             int id, HFONT font, LONG_PTR color_tag = 0) {
    std::wstring wt = text::utf8_to_wide(text_utf8);
    HWND hw = CreateWindowExW(ex_style, cls, wt.c_str(), WS_CHILD | WS_VISIBLE | style,
                              x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                              GetModuleHandleW(nullptr), nullptr);
    if (hw && font) SendMessageW(hw, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
    if (hw && color_tag != 0) SetWindowLongPtrW(hw, GWLP_USERDATA, color_tag);
    return hw;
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

std::string format_mb(uint64_t bytes) {
    char buf[48];
    double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    std::snprintf(buf, sizeof(buf), "%.1f MB (%llu B)", mb, static_cast<unsigned long long>(bytes));
    return buf;
}

std::string get_edit_utf8(HWND hedit) {
    int len = GetWindowTextLengthW(hedit);
    if (len <= 0) return {};
    std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
    GetWindowTextW(hedit, buf.data(), len + 1);
    buf.resize(static_cast<size_t>(len));
    return text::wide_to_utf8(buf);
}

} // namespace

InstallWindhawkChoice show_install_windhawk_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const cli::WindhawkInstall& current_install,
    const release::WindhawkReleaseAsset& online_asset_in,
    const release::WindhawkReleaseAsset& offline_asset_in,
    const std::function<bool(bool prefer_offline, release::WindhawkReleaseAsset& out, std::string& status_msg)>& check_live_fn) {

    using i18n::tr;
    InstallWindhawkChoice result;
    release::WindhawkReleaseAsset online_asset = online_asset_in;
    release::WindhawkReleaseAsset offline_asset = offline_asset_in;
    result.portable_dir = "C:\\Windhawk";

    enum {
        ID_RAD_ONLINE = 2001, ID_RAD_OFFLINE,
        ID_RAD_WIZARD, ID_RAD_SILENT_STD, ID_RAD_SILENT_PORT,
        ID_EDIT_PORTDIR, ID_BTN_PORTBROWSE,
        ID_EDIT_ASSETINFO, ID_BTN_CHECKLIVE, ID_BTN_OPENGH,
        ID_CHK_CONFIRM, ID_BTN_GO, ID_BTN_CANCEL
    };

    HWND hRadOnline = nullptr, hRadOffline = nullptr;
    HWND hRadWizard = nullptr, hRadStd = nullptr, hRadPort = nullptr;
    HWND hEditPort = nullptr, hBtnPort = nullptr;
    HWND hInfo = nullptr, hChk = nullptr, hBtnGo = nullptr, hLblLive = nullptr;

    auto update_info = [&]() {
        bool off = (SendMessageW(hRadOffline, BM_GETCHECK, 0, 0) == BST_CHECKED);
        const auto& a = off ? offline_asset : online_asset;
        std::ostringstream os;
        os << tr(lang, "Release ufficiale: ", "Official release: ") << a.tag_name
           << (a.prerelease ? tr(lang, "  [PRE-RELEASE]", "  [PRE-RELEASE]") : "")
           << (a.from_live_api ? tr(lang, " (verificata online)", " (live API)") : tr(lang, " (pinned verificata)", " (verified pinned)"))
           << "\n";
        os << tr(lang, "Pubblicata: ", "Published: ") << a.published_at << "\n";
        os << tr(lang, "File: ", "File: ") << a.asset_name << "  —  " << format_mb(a.size_bytes) << "\n";
        os << "URL: " << a.download_url << "\n";
        os << "SHA-256: " << (a.sha256_hex.empty() ? tr(lang, "(non esposto dall'API)", "(not provided by API)") : a.sha256_hex) << "\n";
        bool port_mode = (SendMessageW(hRadPort, BM_GETCHECK, 0, 0) == BST_CHECKED);
        bool std_mode  = (SendMessageW(hRadStd, BM_GETCHECK, 0, 0) == BST_CHECKED);
        if (std_mode) {
            os << tr(lang, "Comando: ", "Command: ") << a.asset_name << " /S /STANDARD  "
               << tr(lang, "(richiede UAC Amministratore)", "(requires UAC Administrator)");
        } else if (port_mode) {
            std::string pd = text::trim(get_edit_utf8(hEditPort));
            if (pd.empty()) pd = "C:\\Windhawk";
            os << tr(lang, "Comando: ", "Command: ") << a.asset_name << " /S /PORTABLE /D=" << pd
               << "  " << tr(lang, "(/D= ultimo parametro NSIS senza virgolette)", "(/D= last unquoted NSIS arg)");
        } else {
            os << tr(lang, "Comando: ", "Command: ") << a.asset_name
               << tr(lang, "  (procedura guidata interattiva ufficiale)", "  (official interactive installer wizard)");
        }
        std::wstring ws = text::utf8_to_wide(to_crlf(os.str()));
        SetWindowTextW(hInfo, ws.c_str());

        EnableWindow(hEditPort, port_mode ? TRUE : FALSE);
        EnableWindow(hBtnPort, port_mode ? TRUE : FALSE);
        bool ack = (SendMessageW(hChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EnableWindow(hBtnGo, ack ? TRUE : FALSE);
    };

    ModalLoopState st;
    st.banner_warn = true;
    st.banner_title = text::utf8_to_wide(tr(lang,
        "Attenzione: installazione Windhawk 2.0 (PRE-RELEASE)",
        "Warning: Install Windhawk 2.0 (PRE-RELEASE)"));
    st.banner_sub = text::utf8_to_wide(tr(lang,
        "Fonte ufficiale: github.com/ramensoftware/windhawk/releases · Richiede Windows 10/11 64-bit",
        "Official source: github.com/ramensoftware/windhawk/releases · Requires Windows 10/11 64-bit"));

    st.handler = [&](HWND hwnd, UINT msg, WPARAM wp, LPARAM) -> LRESULT {
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == ID_RAD_ONLINE || id == ID_RAD_OFFLINE ||
                id == ID_RAD_WIZARD || id == ID_RAD_SILENT_STD || id == ID_RAD_SILENT_PORT ||
                id == ID_CHK_CONFIRM) {
                update_info();
                return 0;
            }
            if (id == ID_EDIT_PORTDIR && HIWORD(wp) == EN_CHANGE) {
                update_info();
                return 0;
            }
            if (id == ID_BTN_PORTBROWSE) {
                std::string picked = browse_for_folder(
                    hwnd,
                    text::utf8_to_wide(tr(lang, "Scegli cartella installazione portatile Windhawk",
                                          "Choose portable Windhawk installation folder")),
                    get_edit_utf8(hEditPort));
                if (!picked.empty()) {
                    SetWindowTextW(hEditPort, text::utf8_to_wide(picked).c_str());
                    update_info();
                }
                return 0;
            }
            if (id == ID_BTN_CHECKLIVE && check_live_fn) {
                SetWindowTextW(hLblLive, text::utf8_to_wide(tr(lang, "Verifica GitHub API in corso...", "Querying GitHub API...")).c_str());
                UpdateWindow(hLblLive);
                release::WindhawkReleaseAsset fetched_on, fetched_off;
                std::string msg_on, msg_off;
                bool ok_on = check_live_fn(false, fetched_on, msg_on);
                bool ok_off = check_live_fn(true, fetched_off, msg_off);
                if (ok_on) online_asset = fetched_on;
                if (ok_off) offline_asset = fetched_off;
                SetWindowTextW(hLblLive, text::utf8_to_wide(ok_on ? msg_on : msg_off).c_str());
                update_info();
                return 0;
            }
            if (id == ID_BTN_OPENGH) {
                result.open_releases_only = true;
                win::open_url_safe(hwnd, release::kOfficialReleasesPage);
                return 0;
            }
            if (id == ID_BTN_GO) {
                if (SendMessageW(hChk, BM_GETCHECK, 0, 0) != BST_CHECKED) return 0;
                result.confirmed = true;
                result.use_offline_installer = (SendMessageW(hRadOffline, BM_GETCHECK, 0, 0) == BST_CHECKED);
                result.asset = result.use_offline_installer ? offline_asset : online_asset;
                if (SendMessageW(hRadStd, BM_GETCHECK, 0, 0) == BST_CHECKED) {
                    result.mode = WindhawkInstallMode::SilentStandard;
                } else if (SendMessageW(hRadPort, BM_GETCHECK, 0, 0) == BST_CHECKED) {
                    result.mode = WindhawkInstallMode::SilentPortable;
                    result.portable_dir = text::trim(get_edit_utf8(hEditPort));
                    if (result.portable_dir.empty()) result.portable_dir = "C:\\Windhawk";
                } else {
                    result.mode = WindhawkInstallMode::InteractiveWizard;
                }
                st.code = IDOK;
                st.done = true;
                return 0;
            }
            if (id == ID_BTN_CANCEL) {
                st.code = IDCANCEL;
                st.done = true;
                return 0;
            }
        }
        return -999999;
    };

    run_modal_window(
        owner, th,
        text::utf8_to_wide(tr(lang, "Installa Windhawk 2.0 (Pre-release)", "Install Windhawk 2.0 (Pre-release)")),
        636, 540, st,
        [&](HWND dlg, int cw, int ch) {
            int m = th.sx(16);
            int y = st.banner_h + th.sx(12);
            int inner_w = cw - 2 * m;

            std::string warn_txt;
            if (current_install.status == cli::InstallStatus::LegacyV1) {
                warn_txt = tr(lang,
                    "RILEVATO WINDHAWK 1.x (senza windhawk-cli.exe).\n"
                    "Windhawk 2.0 è attualmente una versione PRE-RELEASE (beta): la release stabile è v1.7.3 ma non include windhawk-cli.exe. "
                    "Secondo le note ufficiali di rilascio, l'aggiornamento da 1.x preserva mod e impostazioni esistenti; si consiglia comunque di verificare prima un backup.",
                    "DETECTED WINDHAWK 1.x (missing windhawk-cli.exe).\n"
                    "Windhawk 2.0 is currently a PRE-RELEASE (beta): the latest stable release is v1.7.3, which does not ship windhawk-cli.exe. "
                    "Per official release notes, upgrading from 1.x preserves existing mods and settings; backing up first is still recommended.");
            } else {
                warn_txt = tr(lang,
                    "AVVISO PRE-RELEASE: Windhawk 2.0 è una versione beta / di anteprima (non ancora release stabile; l'ultima stabile è v1.7.3 ma non include windhawk-cli.exe).\n"
                    "L'installer viene scaricato esclusivamente tramite HTTPS dal repository ufficiale GitHub ramensoftware/windhawk e verificato con SHA-256 prima dell'avvio. "
                    "Nota: Windhawk 2.0 non include gli strumenti di compilazione locale di default (~40 MB), usando mod precompilate ufficiali.",
                    "PRE-RELEASE WARNING: Windhawk 2.0 is currently a beta/preview release (not yet stable; latest stable is v1.7.3, which lacks windhawk-cli.exe).\n"
                    "The installer is downloaded strictly over HTTPS from the official ramensoftware/windhawk GitHub repository and verified via SHA-256 before launching. "
                    "Note: Windhawk 2.0 omits local compiler dev tools by default (~40 MB) and uses official precompiled mods.");
            }
            mk_ctrl(dlg, L"STATIC", warn_txt, SS_LEFT | WS_BORDER, 0,
                    m, y, inner_w, th.sx(74), 0, th.font_ui_small, 1);
            y += th.sx(82);

            // Package selection
            mk_ctrl(dlg, L"STATIC", tr(lang, "1. Pacchetto installer ufficiale:", "1. Official installer package:"),
                    SS_LEFT, 0, m, y, inner_w, th.sx(18), 0, th.font_ui_bold);
            y += th.sx(20);
            hRadOnline = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Installer online: windhawk_setup.exe (~17.8 MB, consigliato)",
                         "Online installer: windhawk_setup.exe (~17.8 MB, recommended)"),
                BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 0, m + th.sx(8), y, inner_w - th.sx(8), th.sx(20),
                ID_RAD_ONLINE, th.font_ui);
            y += th.sx(22);
            hRadOffline = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Installer offline: windhawk_setup_offline.exe (~170.5 MB)",
                         "Offline installer: windhawk_setup_offline.exe (~170.5 MB)"),
                BS_AUTORADIOBUTTON | WS_TABSTOP, 0, m + th.sx(8), y, inner_w - th.sx(8), th.sx(20),
                ID_RAD_OFFLINE, th.font_ui);
            SendMessageW(hRadOnline, BM_SETCHECK, BST_CHECKED, 0);
            y += th.sx(28);

            // Install mode
            mk_ctrl(dlg, L"STATIC", tr(lang, "2. Modalità di avvio installer:", "2. Installer launch mode:"),
                    SS_LEFT, 0, m, y, inner_w, th.sx(18), 0, th.font_ui_bold);
            y += th.sx(20);
            hRadWizard = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Procedura guidata interattiva (consigliata — scegli ogni opzione nell'installer)",
                         "Interactive wizard (recommended — review every option inside the setup UI)"),
                BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 0, m + th.sx(8), y, inner_w - th.sx(8), th.sx(20),
                ID_RAD_WIZARD, th.font_ui);
            y += th.sx(22);
            hRadStd = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Silenziosa Standard (/S /STANDARD — C:\\Program Files\\Windhawk, richiede UAC)",
                         "Silent Standard (/S /STANDARD — C:\\Program Files\\Windhawk, requires UAC)"),
                BS_AUTORADIOBUTTON | WS_TABSTOP, 0, m + th.sx(8), y, inner_w - th.sx(8), th.sx(20),
                ID_RAD_SILENT_STD, th.font_ui);
            y += th.sx(22);
            hRadPort = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Silenziosa Portatile (/S /PORTABLE) in cartella:",
                         "Silent Portable (/S /PORTABLE) into folder:"),
                BS_AUTORADIOBUTTON | WS_TABSTOP, 0, m + th.sx(8), y, th.sx(275), th.sx(20),
                ID_RAD_SILENT_PORT, th.font_ui);
            hEditPort = mk_ctrl(dlg, L"EDIT", result.portable_dir,
                ES_AUTOHSCROLL | WS_TABSTOP, WS_EX_CLIENTEDGE,
                m + th.sx(285), y - th.sx(2), inner_w - th.sx(355), th.sx(22),
                ID_EDIT_PORTDIR, th.font_ui_small);
            hBtnPort = mk_ctrl(dlg, L"BUTTON", "...", BS_PUSHBUTTON | WS_TABSTOP, 0,
                m + inner_w - th.sx(62), y - th.sx(2), th.sx(62), th.sx(22),
                ID_BTN_PORTBROWSE, th.font_ui_small);
            SendMessageW(hRadWizard, BM_SETCHECK, BST_CHECKED, 0);
            y += th.sx(30);

            // Release details + SHA-256 preview
            mk_ctrl(dlg, L"STATIC", tr(lang, "3. Dettagli download e verifica integrità (SHA-256):",
                                             "3. Download & integrity verification details (SHA-256):"),
                    SS_LEFT | SS_NOPREFIX, 0, m, y, th.sx(390), th.sx(18), 0, th.font_ui_bold);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Controlla GitHub API", "Check GitHub API"),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(145), y - th.sx(3), th.sx(145), th.sx(22),
                    ID_BTN_CHECKLIVE, th.font_ui_small);
            y += th.sx(22);

            hInfo = mk_ctrl(dlg, L"EDIT", "",
                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, WS_EX_CLIENTEDGE,
                m, y, inner_w, th.sx(88), ID_EDIT_ASSETINFO, th.font_mono, 2);
            y += th.sx(94);

            hLblLive = mk_ctrl(dlg, L"STATIC",
                tr(lang, "Digest pre-verificato su github.com/ramensoftware/windhawk (tag 2.0.0-beta.1).",
                         "Digest pre-verified from github.com/ramensoftware/windhawk (tag 2.0.0-beta.1)."),
                SS_LEFT | SS_NOPREFIX, 0, m, y, inner_w, th.sx(18), 0, th.font_ui_small);
            y += th.sx(24);

            // Mandatory explicit confirmation checkbox (double '&&' prevents Win32 mnemonic underscore)
            hChk = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Confermo di aver capito che Windhawk 2.0 è una PRE-RELEASE e autorizzo download e avvio dell'installer ufficiale.",
                         "I understand Windhawk 2.0 is a PRE-RELEASE and authorize downloading && launching the official installer."),
                BS_AUTOCHECKBOX | BS_MULTILINE | WS_TABSTOP, 0,
                m, y, inner_w, th.sx(38), ID_CHK_CONFIRM, th.font_ui_bold);

            // Bottom buttons
            int by = ch - th.sx(44);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Apri GitHub Releases", "Open GitHub Releases"),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, m, by, th.sx(155), th.sx(28), ID_BTN_OPENGH, th.font_ui_small);
            hBtnGo = mk_ctrl(dlg, L"BUTTON",
                    tr(lang, "Scarica e avvia installer", "Download && launch setup"),
                    BS_DEFPUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(285), by, th.sx(185), th.sx(28),
                    ID_BTN_GO, th.font_ui_bold);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Annulla", "Cancel"),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(92), by, th.sx(92), th.sx(28),
                    ID_BTN_CANCEL, th.font_ui);

            update_info();
        });

    return result;
}

ApplyModsChoice show_apply_mods_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const cli::WindhawkInstall& install,
    const std::vector<std::string>& ordered_selected_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    const conflicts::AnalysisReport& report,
    const planner::InstallOptions& initial_opts,
    const std::string& default_backup_path) {

    using i18n::tr;
    ApplyModsChoice result;
    result.options = initial_opts;
    result.options.allow_reinstall_existing = false; // ALWAYS start safe (non-overwriting)
    result.options.allow_replace_external = false;
    if (result.options.backup_out_path.empty()) {
        result.options.backup_out_path = default_backup_path;
    }

    bool has_hard_errors = (report.error_count > 0);

    enum {
        ID_CHK_BACKUP = 3001, ID_CHK_UPDATE, ID_CHK_REINSTALL, ID_CHK_REPLACE,
        ID_CHK_DISABLED, ID_CHK_NOPRECOMP, ID_CHK_CONTINUE, ID_CHK_ACK_CONFLICT,
        ID_EDIT_PREVIEW, ID_BTN_EXP_PS1, ID_BTN_EXP_CMD, ID_BTN_RUN, ID_BTN_CANCEL
    };

    HWND hBackup = nullptr, hUpdate = nullptr, hReinstall = nullptr, hReplace = nullptr;
    HWND hDisabled = nullptr, hNoPre = nullptr, hCont = nullptr, hAckErr = nullptr;
    HWND hSummary = nullptr, hPreview = nullptr, hBtnRun = nullptr;

    auto read_opts = [&]() {
        result.options.create_backup_first      = (SendMessageW(hBackup, BM_GETCHECK, 0, 0) == BST_CHECKED);
        result.options.update_if_available      = (SendMessageW(hUpdate, BM_GETCHECK, 0, 0) == BST_CHECKED);
        result.options.allow_reinstall_existing = (SendMessageW(hReinstall, BM_GETCHECK, 0, 0) == BST_CHECKED);
        result.options.allow_replace_external   = (SendMessageW(hReplace, BM_GETCHECK, 0, 0) == BST_CHECKED);
        result.options.install_disabled         = (SendMessageW(hDisabled, BM_GETCHECK, 0, 0) == BST_CHECKED);
        result.options.no_precompiled           = (SendMessageW(hNoPre, BM_GETCHECK, 0, 0) == BST_CHECKED);
        result.continue_on_error                = (SendMessageW(hCont, BM_GETCHECK, 0, 0) == BST_CHECKED);
    };

    auto refresh_preview = [&]() {
        read_opts();
        auto plan = planner::build_install_plan(
            install.cli_path.empty() ? "windhawk-cli.exe" : install.cli_path,
            install.root_dir,
            ordered_selected_ids,
            installed_mods,
            result.options,
            lang);

        std::ostringstream ss;
        ss << tr(lang, "Nuove installazioni: ", "New installs: ") << plan.install_count
           << "   |   " << tr(lang, "Aggiornamenti: ", "Updates: ") << plan.update_count
           << "   |   " << tr(lang, "Reinstallazioni: ", "Reinstalls: ") << plan.reinstall_count
           << "   |   " << tr(lang, "Saltate (già presenti): ", "Skipped (existing): ") << plan.skip_count;
        if (report.warning_count > 0 || report.error_count > 0) {
            ss << "\n" << tr(lang, "Diagnostica attiva: ", "Active diagnostics: ")
               << report.error_count << tr(lang, " conflitti critici, ", " critical conflicts, ")
               << report.warning_count << tr(lang, " avvisi.", " warnings.");
        }
        if (plan.skip_count > 0 && !result.options.allow_reinstall_existing) {
            ss << "\n" << tr(lang,
                "Protezione configurazioni attiva: le mod già installate saranno saltate finché non spunti la reinstallazione.",
                "Config protection active: existing installed mods will be skipped unless you explicitly check reinstall.");
        }
        SetWindowTextW(hSummary, text::utf8_to_wide(ss.str()).c_str());

        std::string preview = planner::render_plan_preview(plan, lang);
        SetWindowTextW(hPreview, text::utf8_to_wide(to_crlf(preview)).c_str());

        bool conflict_ok = !has_hard_errors || (hAckErr && SendMessageW(hAckErr, BM_GETCHECK, 0, 0) == BST_CHECKED);
        bool has_work = plan.executable_step_count() > 0 && install.can_run_cli();
        EnableWindow(hBtnRun, (has_work && conflict_ok) ? TRUE : FALSE);
    };

    ModalLoopState st;
    st.banner_warn = has_hard_errors;
    st.banner_title = text::utf8_to_wide(tr(lang,
        "Conferma esecuzione comandi Windhawk CLI",
        "Confirm Windhawk CLI execution"));
    st.banner_sub = text::utf8_to_wide(tr(lang,
        "Verifica i comandi esatti prima dell'avvio · Nessuna modifica diretta a file di sistema o registro",
        "Review exact commands before running · No direct system file or registry edits"));

    st.handler = [&](HWND, UINT msg, WPARAM wp, LPARAM) -> LRESULT {
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id >= ID_CHK_BACKUP && id <= ID_CHK_ACK_CONFLICT) {
                refresh_preview();
                return 0;
            }
            if (id == ID_BTN_EXP_PS1) {
                read_opts();
                result.export_ps1 = true;
                st.code = IDOK;
                st.done = true;
                return 0;
            }
            if (id == ID_BTN_EXP_CMD) {
                read_opts();
                result.export_cmd = true;
                st.code = IDOK;
                st.done = true;
                return 0;
            }
            if (id == ID_BTN_RUN) {
                read_opts();
                result.confirmed = true;
                st.code = IDOK;
                st.done = true;
                return 0;
            }
            if (id == ID_BTN_CANCEL) {
                st.code = IDCANCEL;
                st.done = true;
                return 0;
            }
        }
        return -999999;
    };

    run_modal_window(
        owner, th,
        text::utf8_to_wide(tr(lang, "Conferma installazione mod", "Confirm mod installation")),
        680, has_hard_errors ? 560 : 515, st,
        [&](HWND dlg, int cw, int ch) {
            int m = th.sx(16);
            int y = st.banner_h + th.sx(10);
            int iw = cw - 2 * m;

            hSummary = mk_ctrl(dlg, L"STATIC", "", SS_LEFT | WS_BORDER, 0,
                               m, y, iw, th.sx(48), 0, th.font_ui_small, 1);
            y += th.sx(56);

            int col_w = (iw - th.sx(12)) / 2;
            hBackup = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Esporta backup prima (data export)", "Export backup first (data export)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, col_w, th.sx(20), ID_CHK_BACKUP, th.font_ui_small);
            hUpdate = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Aggiorna mod con update disponibile", "Update mods with available update"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m + col_w + th.sx(12), y, col_w, th.sx(20), ID_CHK_UPDATE, th.font_ui_small);
            y += th.sx(22);

            hReinstall = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Reinstalla mod già installate (conferma)", "Reinstall existing mods (explicit opt-in)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, col_w, th.sx(20), ID_CHK_REINSTALL, th.font_ui_small);
            hReplace = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Sostituisci varianti external@ (--replace)", "Replace external@ variants (--replace)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m + col_w + th.sx(12), y, col_w, th.sx(20), ID_CHK_REPLACE, th.font_ui_small);
            y += th.sx(22);

            hDisabled = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Installa come disabilitate (--disabled)", "Install as disabled (--disabled)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, col_w, th.sx(20), ID_CHK_DISABLED, th.font_ui_small);
            hNoPre = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Compila localmente (--no-precompiled)", "Compile locally (--no-precompiled)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m + col_w + th.sx(12), y, col_w, th.sx(20), ID_CHK_NOPRECOMP, th.font_ui_small);
            y += th.sx(22);

            hCont = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Continua con le mod successive se una singola installazione fallisce",
                         "Continue with remaining mods if a single installation fails"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, iw, th.sx(20), ID_CHK_CONTINUE, th.font_ui_small);
            y += th.sx(28);

            SendMessageW(hBackup, BM_SETCHECK, result.options.create_backup_first ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(hUpdate, BM_SETCHECK, result.options.update_if_available ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(hDisabled, BM_SETCHECK, result.options.install_disabled ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(hNoPre, BM_SETCHECK, result.options.no_precompiled ? BST_CHECKED : BST_UNCHECKED, 0);
            if (!install.has_compiler && !install.is_mock_cli) {
                // Keep checkbox selectable in case user installed compiler elsewhere, just note it in preview
            }

            mk_ctrl(dlg, L"STATIC",
                tr(lang, "Anteprima esatta dei comandi windhawk-cli.exe:",
                         "Exact windhawk-cli.exe command preview:"),
                SS_LEFT, 0, m, y, iw, th.sx(18), 0, th.font_ui_bold);
            y += th.sx(20);

            int bottom_reserve = has_hard_errors ? th.sx(96) : th.sx(56);
            int prev_h = ch - y - bottom_reserve;
            hPreview = mk_ctrl(dlg, L"EDIT", "",
                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL,
                WS_EX_CLIENTEDGE, m, y, iw, prev_h, ID_EDIT_PREVIEW, th.font_mono, 2);
            y += prev_h + th.sx(8);

            if (has_hard_errors) {
                hAckErr = mk_ctrl(dlg, L"BUTTON",
                    tr(lang, "Ho esaminato i conflitti critici segnalati (es. restore-classic-cpls / piattaforma) e desidero comunque procedere.",
                             "I have reviewed the critical conflicts (e.g. restore-classic-cpls / platform) and still wish to proceed."),
                    BS_AUTOCHECKBOX | BS_MULTILINE | WS_TABSTOP, 0, m, y, iw, th.sx(34), ID_CHK_ACK_CONFLICT, th.font_ui_sm_bold);
            }

            int by = ch - th.sx(44);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Esporta .ps1...", "Export .ps1..."),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, m, by, th.sx(112), th.sx(28), ID_BTN_EXP_PS1, th.font_ui_small);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Esporta .cmd...", "Export .cmd..."),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, m + th.sx(118), by, th.sx(112), th.sx(28), ID_BTN_EXP_CMD, th.font_ui_small);

            hBtnRun = mk_ctrl(dlg, L"BUTTON",
                    tr(lang, "Conferma ed esegui", "Confirm && run"),
                    BS_DEFPUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(265), by, th.sx(165), th.sx(28),
                    ID_BTN_RUN, th.font_ui_bold);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Annulla", "Cancel"),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(92), by, th.sx(92), th.sx(28),
                    ID_BTN_CANCEL, th.font_ui);

            refresh_preview();
        });

    return result;
}

RemoveModChoice show_remove_mod_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const std::string& cli_path,
    const std::string& app_root,
    const std::vector<std::string>& mod_ids) {

    using i18n::tr;
    RemoveModChoice out;
    if (mod_ids.empty()) return out;

    enum { ID_CHK_BK = 4001, ID_BTN_DEL, ID_BTN_CANCEL };
    HWND hBk = nullptr;

    ModalLoopState st;
    st.banner_warn = true;
    st.banner_title = text::utf8_to_wide(tr(lang, "Conferma rimozione mod Windhawk", "Confirm Windhawk mod removal"));
    st.banner_sub = text::utf8_to_wide(tr(lang,
        "Operazione distruttiva: esegue windhawk-cli --yes mod remove <id>",
        "Destructive operation: executes windhawk-cli --yes mod remove <id>"));

    st.handler = [&](HWND, UINT msg, WPARAM wp, LPARAM) -> LRESULT {
        if (msg == WM_COMMAND) {
            if (LOWORD(wp) == ID_BTN_DEL) {
                out.confirmed = true;
                out.create_backup_first = (SendMessageW(hBk, BM_GETCHECK, 0, 0) == BST_CHECKED);
                st.code = IDOK;
                st.done = true;
                return 0;
            }
            if (LOWORD(wp) == ID_BTN_CANCEL) {
                st.code = IDCANCEL;
                st.done = true;
                return 0;
            }
        }
        return -999999;
    };

    run_modal_window(
        owner, th,
        text::utf8_to_wide(tr(lang, "Rimuovi mod", "Remove mod")),
        540, 315, st,
        [&](HWND dlg, int cw, int ch) {
            int m = th.sx(16);
            int y = st.banner_h + th.sx(12);
            int iw = cw - 2 * m;

            mk_ctrl(dlg, L"STATIC",
                tr(lang,
                   "La rimozione elimina la mod selezionata da Windhawk (binario compilato e registrazione). "
                   "Le eventuali impostazioni utente salvate nei mod che scrivono nel registro (es. Location o Default Programs) non vengono modificate automaticamente.",
                   "Removing deletes the selected mod from Windhawk (compiled binary and registration). "
                   "Any user choices persisted directly by mods (e.g. Location or Default Programs) remain in place."),
                SS_LEFT, 0, m, y, iw, th.sx(44), 0, th.font_ui_small);
            y += th.sx(50);

            std::ostringstream cmds;
            for (const auto& id : mod_ids) {
                auto args = cli::build_args_mod_remove(cli_path, app_root, id, true);
                for (size_t i = 0; i < args.size(); ++i) {
                    if (i) cmds << ' ';
                    cmds << text::quote_win32_arg(args[i]);
                }
                cmds << '\n';
            }
            mk_ctrl(dlg, L"EDIT", to_crlf(cmds.str()),
                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, WS_EX_CLIENTEDGE,
                m, y, iw, th.sx(82), 0, th.font_mono, 2);
            y += th.sx(90);

            hBk = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Crea prima un backup con windhawk-cli data export (consigliato)",
                         "Create a backup first with windhawk-cli data export (recommended)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, iw, th.sx(22), ID_CHK_BK, th.font_ui_small);
            SendMessageW(hBk, BM_SETCHECK, BST_CHECKED, 0);

            int by = ch - th.sx(42);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Rimuovi definitivamente", "Remove permanently"),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(270), by, th.sx(170), th.sx(28),
                    ID_BTN_DEL, th.font_ui_bold);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Annulla", "Cancel"),
                    BS_DEFPUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(92), by, th.sx(92), th.sx(28),
                    ID_BTN_CANCEL, th.font_ui);
        });

    return out;
}

RestoreBackupChoice show_restore_backup_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const std::string& archive_path,
    const cli::ArchiveManifestSummary& manifest,
    const std::string& raw_inspect_note) {

    using i18n::tr;
    RestoreBackupChoice out;
    enum { ID_CHK_OVER = 4101, ID_CHK_RESTART, ID_CHK_ACK, ID_BTN_IMP, ID_BTN_CANCEL };
    HWND hOver = nullptr, hRst = nullptr, hAck = nullptr, hBtnImp = nullptr;

    ModalLoopState st;
    st.banner_warn = true;
    st.banner_title = text::utf8_to_wide(tr(lang, "Ripristina backup Windhawk (data import)", "Restore Windhawk backup (data import)"));
    st.banner_sub = text::utf8_to_wide(tr(lang,
        "Attenzione: può sovrascrivere configurazioni e mod Windhawk esistenti",
        "Warning: may overwrite existing Windhawk settings and mods"));

    st.handler = [&](HWND, UINT msg, WPARAM wp, LPARAM) -> LRESULT {
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == ID_CHK_ACK) {
                EnableWindow(hBtnImp, SendMessageW(hAck, BM_GETCHECK, 0, 0) == BST_CHECKED ? TRUE : FALSE);
                return 0;
            }
            if (id == ID_BTN_IMP) {
                if (SendMessageW(hAck, BM_GETCHECK, 0, 0) != BST_CHECKED) return 0;
                out.confirmed = true;
                out.overwrite_conflicts = (SendMessageW(hOver, BM_GETCHECK, 0, 0) == BST_CHECKED);
                out.confirm_restart = (SendMessageW(hRst, BM_GETCHECK, 0, 0) == BST_CHECKED);
                st.code = IDOK;
                st.done = true;
                return 0;
            }
            if (id == ID_BTN_CANCEL) {
                st.code = IDCANCEL;
                st.done = true;
                return 0;
            }
        }
        return -999999;
    };

    run_modal_window(
        owner, th,
        text::utf8_to_wide(tr(lang, "Ripristina backup", "Restore backup")),
        560, 365, st,
        [&](HWND dlg, int cw, int ch) {
            int m = th.sx(16);
            int y = st.banner_h + th.sx(12);
            int iw = cw - 2 * m;

            std::ostringstream info;
            info << tr(lang, "Archivio: ", "Archive: ") << archive_path << "\n";
            if (manifest.valid) {
                info << tr(lang, "Formato: v", "Format: v") << manifest.format_version
                     << "   |   " << tr(lang, "Creato: ", "Created: ") << manifest.created_at << "\n";
                info << tr(lang, "Impostazioni app incluse: ", "Includes app settings: ")
                     << (manifest.has_app_settings ? tr(lang, "Sì", "Yes") : "No") << "\n";
                info << tr(lang, "Mod nell'archivio (", "Mods in archive (") << manifest.mod_ids.size() << "): ";
                for (size_t i = 0; i < manifest.mod_ids.size(); ++i) {
                    if (i) info << ", ";
                    info << manifest.mod_ids[i];
                }
            } else {
                info << raw_inspect_note;
            }
            mk_ctrl(dlg, L"EDIT", to_crlf(info.str()),
                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, WS_EX_CLIENTEDGE,
                m, y, iw, th.sx(108), 0, th.font_mono, 2);
            y += th.sx(116);

            hOver = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Sovrascrivi mod/impostazioni in conflitto (--on-conflict overwrite)",
                         "Overwrite conflicting mods/settings (--on-conflict overwrite)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, iw, th.sx(20), ID_CHK_OVER, th.font_ui_small);
            y += th.sx(22);

            hRst = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Consenti riavvio servizio Windhawk se richiesto (--confirm-restart)",
                         "Allow Windhawk service restart if required (--confirm-restart)"),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, iw, th.sx(20), ID_CHK_RESTART, th.font_ui_small);
            SendMessageW(hRst, BM_SETCHECK, BST_CHECKED, 0);
            y += th.sx(28);

            hAck = mk_ctrl(dlg, L"BUTTON",
                tr(lang, "Confermo di voler importare questo backup nella configurazione Windhawk corrente.",
                         "I confirm importing this backup into the current Windhawk configuration."),
                BS_AUTOCHECKBOX | WS_TABSTOP, 0, m, y, iw, th.sx(22), ID_CHK_ACK, th.font_ui_bold);

            int by = ch - th.sx(42);
            hBtnImp = mk_ctrl(dlg, L"BUTTON", tr(lang, "Importa backup", "Import backup"),
                    BS_PUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(245), by, th.sx(145), th.sx(28),
                    ID_BTN_IMP, th.font_ui_bold);
            EnableWindow(hBtnImp, FALSE);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Annulla", "Cancel"),
                    BS_DEFPUSHBUTTON | WS_TABSTOP, 0, cw - m - th.sx(92), by, th.sx(92), th.sx(28),
                    ID_BTN_CANCEL, th.font_ui);
        });

    return out;
}

void show_about_dialog(HWND owner, const Theme& th, i18n::Lang lang,
                       const conflicts::HostEnvironment& host,
                       const cli::WindhawkInstall& install) {
    using i18n::tr;
    enum { ID_BTN_WH = 4201, ID_BTN_WC, ID_BTN_OK };
    ModalLoopState st;
    st.banner_title = text::utf8_to_wide(tr(lang,
        "Informazioni — Windhawk Control Panel Restorer",
        "About — Windhawk Control Panel Restorer"));
    st.banner_sub = L"v1.0.0 · Native Win32 C++17 · MIT License";
    st.handler = [&](HWND hwnd, UINT msg, WPARAM wp, LPARAM) -> LRESULT {
        if (msg == WM_COMMAND) {
            if (LOWORD(wp) == ID_BTN_WH) { win::open_url_safe(hwnd, release::kOfficialReleasesPage); return 0; }
            if (LOWORD(wp) == ID_BTN_WC) { win::open_url_safe(hwnd, release::kWinClassicThreadUrl); return 0; }
            if (LOWORD(wp) == ID_BTN_OK) { st.code = IDOK; st.done = true; return 0; }
        }
        return -999999;
    };

    run_modal_window(
        owner, th,
        text::utf8_to_wide(tr(lang, "Informazioni", "About")),
        540, 330, st,
        [&](HWND dlg, int cw, int ch) {
            int m = th.sx(16);
            int y = st.banner_h + th.sx(12);
            int iw = cw - 2 * m;

            std::ostringstream ss;
            ss << tr(lang,
                "Applicazione nativa Win32 (icone renderizzate con GDI+) che semplifica l'installazione e la gestione di 16 mod Windhawk per il ripristino delle applet classiche del Pannello di controllo, più 3 mod opzionali stile Windows 7 (Flyout Rete, Centro operativo, UAC).\n\n"
                "Principi di sicurezza:\n"
                "• Usa esclusivamente la CLI ufficiale windhawk-cli.exe (nessuna modifica diretta a file di sistema o registro).\n"
                "• Contratto CLI verificato sui sorgenti ufficiali ramensoftware/windhawk 2.0.0-beta.1 (2026-11-28, schemaVersion 1, codici di uscita 0–17).\n"
                "• Non sovrascrive mod o configurazioni esistenti senza conferma esplicita.\n"
                "• Download installer Windhawk 2.0 bloccato su host ufficiali GitHub con verifica SHA-256 (CNG) e controllo Authenticode.\n"
                "• Progetto open-source indipendente (licenza MIT), non affiliato ufficialmente a Windhawk / ramensoftware o Microsoft.\n\n",
                "Native Win32 application (GDI+-rendered icons) simplifying installation and management of 16 Windhawk mods that restore classic Control Panel applets, plus 3 optional Windows 7 recreation mods (Network Flyout, Action Center, UAC).\n\n"
                "Safety principles:\n"
                "• Uses exclusively the official windhawk-cli.exe (no direct system file or registry edits).\n"
                "• CLI contract verified against official ramensoftware/windhawk 2.0.0-beta.1 source code (2026-11-28, schemaVersion 1, exit codes 0–17).\n"
                "• Never overwrites existing mods or configs without explicit confirmation.\n"
                "• Windhawk 2.0 installer downloads locked to official GitHub URLs with SHA-256 (CNG) & Authenticode checks.\n"
                "• Independent open-source community project (MIT License), not officially affiliated with Windhawk / ramensoftware or Microsoft.\n\n");
            ss << tr(lang, "Ambiente rilevato: ", "Detected environment: ") << host.display_os << "\n";
            ss << tr(lang, "Privilegi: ", "Privileges: ") << (host.is_elevated ? "Administrator (Elevated)" : "Standard User") << "\n";
            ss << "Windhawk CLI: " << (install.cli_path.empty() ? tr(lang, "(non rilevato)", "(not detected)") : install.cli_path);
            if (install.is_mock_cli) ss << " [MOCK TEST MODE]";

            mk_ctrl(dlg, L"EDIT", to_crlf(ss.str()),
                ES_MULTILINE | ES_READONLY | WS_VSCROLL, WS_EX_CLIENTEDGE,
                m, y, iw, ch - y - th.sx(54), 0, th.font_ui_small, 2);

            int by = ch - th.sx(42);
            mk_ctrl(dlg, L"BUTTON", "GitHub Windhawk", BS_PUSHBUTTON | WS_TABSTOP, 0,
                    m, by, th.sx(130), th.sx(28), ID_BTN_WH, th.font_ui_small);
            mk_ctrl(dlg, L"BUTTON", "WinClassic Thread", BS_PUSHBUTTON | WS_TABSTOP, 0,
                    m + th.sx(138), by, th.sx(130), th.sx(28), ID_BTN_WC, th.font_ui_small);
            mk_ctrl(dlg, L"BUTTON", tr(lang, "Chiudi", "Close"), BS_DEFPUSHBUTTON | WS_TABSTOP, 0,
                    cw - m - th.sx(90), by, th.sx(90), th.sx(28), ID_BTN_OK, th.font_ui);
        });
}

std::string browse_for_folder(HWND owner, const std::wstring& title, const std::string& initial_dir) {
    return win::seh::run_or<std::string>("browse_for_folder", {}, [&]() -> std::string {
        BROWSEINFOW bi{};
        bi.hwndOwner = owner;
        bi.lpszTitle = title.c_str();
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
        std::wstring init_w = text::utf8_to_wide(initial_dir);
        if (!init_w.empty()) {
            DWORD da = GetFileAttributesW(init_w.c_str());
            if (da != INVALID_FILE_ATTRIBUTES && (da & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                bi.lParam = reinterpret_cast<LPARAM>(init_w.c_str());
                bi.lpfn = [](HWND hwnd, UINT uMsg, LPARAM, LPARAM lpData) -> int {
                    if (uMsg == BFFM_INITIALIZED && lpData) {
                        SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, lpData);
                    }
                    return 0;
                };
            }
        }
        PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
        if (!pidl) return {};
        wchar_t path[MAX_PATH] = {};
        std::string out;
        if (SHGetPathFromIDListW(pidl, path)) {
            out = text::wide_to_utf8(path);
        }
        CoTaskMemFree(pidl);
        return out;
    });
}

std::string browse_save_file(HWND owner, const wchar_t* title, const wchar_t* filter,
                             const wchar_t* default_ext, const std::wstring& default_name) {
    return win::seh::run_or<std::string>("browse_save_file", {}, [&]() -> std::string {
        wchar_t buf[MAX_PATH] = {};
        wcsncpy(buf, default_name.c_str(), MAX_PATH - 1);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = owner;
        ofn.lpstrTitle = title;
        ofn.lpstrFilter = filter;
        ofn.lpstrDefExt = default_ext;
        ofn.lpstrFile = buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetSaveFileNameW(&ofn)) return {};
        return text::wide_to_utf8(buf);
    });
}

std::string browse_open_file(HWND owner, const wchar_t* title, const wchar_t* filter) {
    return win::seh::run_or<std::string>("browse_open_file", {}, [&]() -> std::string {
        wchar_t buf[MAX_PATH] = {};
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = owner;
        ofn.lpstrTitle = title;
        ofn.lpstrFilter = filter;
        ofn.lpstrFile = buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&ofn)) return {};
        return text::wide_to_utf8(buf);
    });
}

} // namespace cpl::ui
