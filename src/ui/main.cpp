#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>

#include "main_window.h"
#include "../win/os_info.h"
#include "../win/seh_guard.h"
#include "../win/win_icons.h"
#include "../core/text_util.h"

namespace {

cpl::ui::AppStartupOptions parse_startup_args() {
    cpl::ui::AppStartupOptions opts;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return opts;

    for (int i = 1; i < argc; ++i) {
        std::string arg = cpl::text::to_lower_ascii(cpl::text::wide_to_utf8(argv[i]));
        if (arg == "--lang" && i + 1 < argc) {
            std::string val = cpl::text::to_lower_ascii(cpl::text::wide_to_utf8(argv[++i]));
            if (val == "it" || val == "it-it") {
                opts.lang_overridden = true;
                opts.lang = cpl::i18n::Lang::IT;
            } else if (val == "en" || val == "en-us" || val == "en-gb") {
                opts.lang_overridden = true;
                opts.lang = cpl::i18n::Lang::EN;
            }
        } else if ((arg == "--windhawk-dir" || arg == "--app-root") && i + 1 < argc) {
            opts.windhawk_dir_override = cpl::text::wide_to_utf8(argv[++i]);
        } else if (arg == "--no-default-probe") {
            opts.allow_default_probe = false;
        } else if (arg == "--log-collapsed") {
            opts.start_log_collapsed = true;
        } else if (arg == "--log-expanded") {
            opts.start_log_collapsed = false;
        }
    }
    LocalFree(argv);
    return opts;
}

void enable_per_monitor_dpi_fallback() {
    // 1. Windows 10 1703+ (Per-Monitor V2)
    using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        auto fn = reinterpret_cast<SetDpiCtxFn>(
            reinterpret_cast<void*>(GetProcAddress(u32, "SetProcessDpiAwarenessContext")));
        if (fn) {
            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == (HANDLE)-4
            if (fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)))) return;
        }
    }
    // 2. Windows 8.1+ (Per-Monitor DPI via shcore.dll, dynamically loaded so Win7 never fails)
    using SetProcessDpiAwarenessFn = HRESULT(WINAPI*)(int);
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        auto fn = reinterpret_cast<SetProcessDpiAwarenessFn>(
            reinterpret_cast<void*>(GetProcAddress(shcore, "SetProcessDpiAwareness")));
        bool done = false;
        if (fn) {
            // PROCESS_PER_MONITOR_DPI_AWARE == 2 (E_ACCESSDENIED means manifest already set it)
            HRESULT hr = fn(2);
            done = SUCCEEDED(hr) || hr == E_ACCESSDENIED;
        }
        FreeLibrary(shcore);
        if (done) return;
    }
    // 3. Windows Vista / 7 fallback (System DPI aware)
    SetProcessDPIAware();
}

} // namespace

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, PWSTR, int show_cmd) {
    // Install strictly SEH (non-VEH) process guards and suppress OS missing-DLL/file modal popups.
    const bool default_it = (cpl::win::detect_default_ui_language() == cpl::i18n::Lang::IT);
    cpl::win::seh::install_process_guards(default_it);

    cpl::win::seh::run("dpi_init", []() { enable_per_monitor_dpi_fallback(); });

    auto opts = cpl::win::seh::run_or<cpl::ui::AppStartupOptions>(
        "parse_args", cpl::ui::AppStartupOptions{}, []() { return parse_startup_args(); });
    if (opts.lang_overridden) {
        cpl::win::seh::set_crash_ui_language(opts.lang == cpl::i18n::Lang::IT);
    }

    int exit_code = 0;
    cpl::win::seh::FaultInfo top_fault;
    bool ran_ok = cpl::win::seh::run("wWinMain", [&]() {
        // Initialize COM (STA) for SHBrowseForFolderW / ShellExecuteExW
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

        // Initialize GDI+ for crisp anti-aliased icons, checkboxes, orbs, and rounded UI elements
        cpl::win::ScopedGdiPlus gdip_guard;

        INITCOMMONCONTROLSEX icc{};
        icc.dwSize = sizeof(icc);
        icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES;
        InitCommonControlsEx(&icc);

        {
            cpl::ui::MainWindow win(opts);
            if (!win.create(hinst, show_cmd)) {
                bool is_it = opts.lang_overridden ? (opts.lang == cpl::i18n::Lang::IT) : default_it;
                MessageBoxW(nullptr,
                            is_it ? L"Impossibile creare la finestra principale." : L"Failed to create main window.",
                            L"Windhawk Control Panel Restorer", MB_OK | MB_ICONERROR);
                exit_code = 1;
            } else {
                MSG msg{};
                for (;;) {
                    BOOL gm = GetMessageW(&msg, nullptr, 0, 0);
                    if (gm == 0) {
                        exit_code = static_cast<int>(msg.wParam);
                        break;
                    }
                    if (gm == -1) {
                        // Invalid window handle error: exit message loop cleanly instead of spinning.
                        exit_code = 1;
                        break;
                    }
                    cpl::win::seh::run("msg_dispatch", [&]() {
                        if (win.hwnd() && IsWindow(win.hwnd()) && IsDialogMessageW(win.hwnd(), &msg)) {
                            return;
                        }
                        TranslateMessage(&msg);
                        DispatchMessageW(&msg);
                    });
                }
            }
        }

        if (SUCCEEDED(hr)) CoUninitialize();
    }, &top_fault, true);

    if (!ran_ok) {
        exit_code = 1;
        bool is_it = opts.lang_overridden ? (opts.lang == cpl::i18n::Lang::IT) : default_it;
        std::string summary = cpl::win::seh::format_fault_summary(top_fault, is_it);
        if (!top_fault.log_path.empty()) {
            summary += is_it ? ("\n\nLog salvato in:\n" + top_fault.log_path)
                             : ("\n\nLog saved to:\n" + top_fault.log_path);
        }
        MessageBoxW(nullptr, cpl::text::utf8_to_wide(summary).c_str(),
                    L"Windhawk Control Panel Restorer", MB_OK | MB_ICONERROR);
    }

    return exit_code;
}
