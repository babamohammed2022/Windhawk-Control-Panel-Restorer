#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <functional>
#include <string>
#include <vector>

namespace cpl::win {

struct ProcessResult {
    bool launched = false;
    bool timed_out = false;
    bool cancelled = false;
    DWORD win32_error = 0;
    int exit_code = -1;
    std::string stdout_utf8;
    std::string stderr_utf8;
};

using LineCallback = std::function<void(const std::string& line, bool is_stderr)>;

// Execute an executable directly via CreateProcessW (never cmd.exe) with
// concurrent stdout/stderr pipe readers, optional live line callback, timeout,
// and manual-reset cancel_event HANDLE.
ProcessResult run_process_capture(
    const std::vector<std::string>& argv,
    const std::string& working_dir,
    DWORD timeout_ms,
    HANDLE cancel_event,
    const LineCallback& on_line);

struct ElevateResult {
    bool launched = false;
    bool user_cancelled_uac = false;
    DWORD win32_error = 0;
    DWORD child_exit_code = 0;
    bool waited = false;
};

// Launch executable via ShellExecuteExW (optionally with verb "runas" for UAC).
// Cleanly classifies ERROR_CANCELLED (1223) when user declines the UAC prompt.
ElevateResult launch_shell_executable(
    HWND owner,
    const std::wstring& exe_path,
    const std::wstring& parameters,
    const std::wstring& working_dir,
    bool elevate_runas,
    bool wait_for_exit,
    int show_cmd = SW_SHOWNORMAL);

// Open a URL (http/https only) or safe shell command (control.exe / shell:::{GUID}).
bool open_url_safe(HWND owner, const std::string& url);
bool launch_control_panel_route(HWND owner, const std::string& route_cmd);

} // namespace cpl::win
