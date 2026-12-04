#include "process_runner.h"
#include "seh_guard.h"
#include "../core/text_util.h"

#include <shellapi.h>
#include <vector>

namespace cpl::win {

namespace {

struct PipeReaderCtx {
    HANDLE pipe = nullptr;
    bool is_stderr = false;
    std::string buffer;
    LineCallback cb;
    static constexpr size_t kMaxCaptureBytes = 4 * 1024 * 1024; // 4 MB cap
};

DWORD WINAPI pipe_reader_proc(LPVOID param) {
    seh::run("pipe_reader_proc", [&]() {
        auto* ctx = static_cast<PipeReaderCtx*>(param);
        if (!ctx || !ctx->pipe) return;
        char chunk[4096];
        std::string pending_line;
        DWORD read_bytes = 0;

        while (ReadFile(ctx->pipe, chunk, sizeof(chunk), &read_bytes, nullptr) && read_bytes > 0) {
            if (ctx->buffer.size() < PipeReaderCtx::kMaxCaptureBytes) {
                size_t avail = PipeReaderCtx::kMaxCaptureBytes - ctx->buffer.size();
                ctx->buffer.append(chunk, read_bytes < avail ? read_bytes : avail);
            }
            if (ctx->cb) {
                for (DWORD i = 0; i < read_bytes; ++i) {
                    char c = chunk[i];
                    if (c == '\n') {
                        if (!pending_line.empty() && pending_line.back() == '\r') {
                            pending_line.pop_back();
                        }
                        if (!pending_line.empty()) {
                            ctx->cb(pending_line, ctx->is_stderr);
                        }
                        pending_line.clear();
                    } else {
                        pending_line.push_back(c);
                    }
                }
            }
        }
        if (ctx->cb && !pending_line.empty()) {
            if (pending_line.back() == '\r') pending_line.pop_back();
            if (!pending_line.empty()) ctx->cb(pending_line, ctx->is_stderr);
        }
    });
    return 0;
}

} // namespace

ProcessResult run_process_capture(
    const std::vector<std::string>& argv,
    const std::string& working_dir,
    DWORD timeout_ms,
    HANDLE cancel_event,
    const LineCallback& on_line) {

    ProcessResult res;
    if (argv.empty()) {
        res.win32_error = ERROR_INVALID_PARAMETER;
        return res;
    }

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE out_rd = nullptr, out_wr = nullptr;
    HANDLE err_rd = nullptr, err_wr = nullptr;
    if (!CreatePipe(&out_rd, &out_wr, &sa, 0)) {
        res.win32_error = GetLastError();
        return res;
    }
    if (!CreatePipe(&err_rd, &err_wr, &sa, 0)) {
        res.win32_error = GetLastError();
        CloseHandle(out_rd);
        CloseHandle(out_wr);
        return res;
    }

    // Only write ends should be inherited by child process
    SetHandleInformation(out_rd, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(err_rd, HANDLE_FLAG_INHERIT, 0);

    std::vector<std::wstring> wargv;
    wargv.reserve(argv.size());
    for (const auto& s : argv) wargv.push_back(text::utf8_to_wide(s));

    std::wstring exe_w = wargv[0];
    if (exe_w.empty()) {
        res.win32_error = ERROR_INVALID_PARAMETER;
        CloseHandle(out_rd); CloseHandle(out_wr);
        CloseHandle(err_rd); CloseHandle(err_wr);
        return res;
    }
    // Fail cleanly when an explicit executable path is missing (e.g. deleted/moved while open).
    if (exe_w.find(L'\\') != std::wstring::npos || exe_w.find(L'/') != std::wstring::npos ||
        (exe_w.size() >= 2 && exe_w[1] == L':')) {
        DWORD ea = GetFileAttributesW(exe_w.c_str());
        if (ea == INVALID_FILE_ATTRIBUTES || (ea & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            res.win32_error = ERROR_FILE_NOT_FOUND;
            CloseHandle(out_rd); CloseHandle(out_wr);
            CloseHandle(err_rd); CloseHandle(err_wr);
            return res;
        }
    }
    std::wstring cmd_w = text::build_win32_cmdline_w(wargv);
    std::vector<wchar_t> cmd_buf(cmd_w.begin(), cmd_w.end());
    cmd_buf.push_back(L'\0');

    std::wstring cwd_w = text::utf8_to_wide(working_dir);
    if (!cwd_w.empty()) {
        DWORD ca = GetFileAttributesW(cwd_w.c_str());
        if (ca == INVALID_FILE_ATTRIBUTES || (ca & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            cwd_w.clear(); // fall back to current directory if working_dir disappeared
        }
    }
    LPCWSTR cwd_ptr = cwd_w.empty() ? nullptr : cwd_w.c_str();

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = out_wr;
    si.hStdError = err_wr;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi{};
    DWORD flags = CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP;
    BOOL ok = CreateProcessW(
        exe_w.c_str(),
        cmd_buf.data(),
        nullptr,
        nullptr,
        TRUE,
        flags,
        nullptr,
        cwd_ptr,
        &si,
        &pi);

    // Parent must close write ends immediately so ReadFile terminates on child exit
    CloseHandle(out_wr);
    CloseHandle(err_wr);

    if (!ok) {
        res.win32_error = GetLastError();
        CloseHandle(out_rd);
        CloseHandle(err_rd);
        return res;
    }

    res.launched = true;

    PipeReaderCtx out_ctx{out_rd, false, {}, on_line};
    PipeReaderCtx err_ctx{err_rd, true, {}, on_line};
    HANDLE t_out = CreateThread(nullptr, 0, pipe_reader_proc, &out_ctx, 0, nullptr);
    HANDLE t_err = CreateThread(nullptr, 0, pipe_reader_proc, &err_ctx, 0, nullptr);

    ULONGLONG start_tick = GetTickCount64();
    for (;;) {
        DWORD slice = 100;
        if (timeout_ms != INFINITE) {
            ULONGLONG elapsed = GetTickCount64() - start_tick;
            if (elapsed >= timeout_ms) {
                res.timed_out = true;
                TerminateProcess(pi.hProcess, 124);
                break;
            }
            ULONGLONG rem = timeout_ms - elapsed;
            if (rem < slice) slice = static_cast<DWORD>(rem);
        }

        HANDLE wait_handles[2] = {pi.hProcess, cancel_event};
        DWORD count = cancel_event ? 2 : 1;
        DWORD wr = WaitForMultipleObjects(count, wait_handles, FALSE, slice);
        if (wr == WAIT_OBJECT_0) {
            break; // process exited cleanly
        }
        if (cancel_event && wr == WAIT_OBJECT_0 + 1) {
            res.cancelled = true;
            // Try gentle Ctrl+Break first so windhawk-cli can cancel async ops cleanly (exit 9)
            GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, pi.dwProcessId);
            if (WaitForSingleObject(pi.hProcess, 1500) != WAIT_OBJECT_0) {
                TerminateProcess(pi.hProcess, 9);
            }
            break;
        }
    }

    WaitForSingleObject(pi.hProcess, 3000);
    DWORD exit_dw = 1;
    GetExitCodeProcess(pi.hProcess, &exit_dw);
    res.exit_code = res.cancelled ? 9 : static_cast<int>(exit_dw);

    if (t_out) {
        WaitForSingleObject(t_out, 5000);
        CloseHandle(t_out);
    }
    if (t_err) {
        WaitForSingleObject(t_err, 5000);
        CloseHandle(t_err);
    }

    CloseHandle(out_rd);
    CloseHandle(err_rd);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    res.stdout_utf8 = std::move(out_ctx.buffer);
    res.stderr_utf8 = std::move(err_ctx.buffer);
    return res;
}

ElevateResult launch_shell_executable(
    HWND owner,
    const std::wstring& exe_path,
    const std::wstring& parameters,
    const std::wstring& working_dir,
    bool elevate_runas,
    bool wait_for_exit,
    int show_cmd) {

    ElevateResult r;
    if (exe_path.empty()) {
        r.win32_error = ERROR_INVALID_PARAMETER;
        return r;
    }
    if (exe_path.find(L'\\') != std::wstring::npos || exe_path.find(L'/') != std::wstring::npos ||
        (exe_path.size() >= 2 && exe_path[1] == L':')) {
        DWORD ea = GetFileAttributesW(exe_path.c_str());
        if (ea == INVALID_FILE_ATTRIBUTES || (ea & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            r.win32_error = ERROR_FILE_NOT_FOUND;
            return r;
        }
    }

    bool seh_ok = seh::run("launch_shell_executable", [&]() {
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_NOASYNC | (wait_for_exit ? SEE_MASK_NOCLOSEPROCESS : 0);
        sei.hwnd = owner;
        sei.lpVerb = elevate_runas ? L"runas" : L"open";
        sei.lpFile = exe_path.c_str();
        sei.lpParameters = parameters.empty() ? nullptr : parameters.c_str();
        sei.lpDirectory = working_dir.empty() ? nullptr : working_dir.c_str();
        sei.nShow = show_cmd;

        if (!ShellExecuteExW(&sei)) {
            DWORD err = GetLastError();
            r.win32_error = err;
            r.user_cancelled_uac = (err == ERROR_CANCELLED);
            return;
        }

        r.launched = true;
        if (wait_for_exit && sei.hProcess) {
            WaitForSingleObject(sei.hProcess, INFINITE);
            GetExitCodeProcess(sei.hProcess, &r.child_exit_code);
            CloseHandle(sei.hProcess);
            r.waited = true;
        }
    });
    if (!seh_ok && !r.launched && r.win32_error == 0) {
        r.win32_error = ERROR_UNHANDLED_EXCEPTION;
    }
    return r;
}

bool open_url_safe(HWND owner, const std::string& url) {
    if (!text::starts_with(url, "https://") && !text::starts_with(url, "http://")) {
        return false;
    }
    return seh::run_or<bool>("open_url_safe", false, [&]() {
        std::wstring wurl = text::utf8_to_wide(url);
        HINSTANCE hi = ShellExecuteW(owner, L"open", wurl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<INT_PTR>(hi) > 32;
    });
}

bool launch_control_panel_route(HWND owner, const std::string& route_cmd) {
    if (route_cmd.empty()) return false;
    return seh::run_or<bool>("launch_control_panel_route", false, [&]() {
        if (text::starts_with(route_cmd, "shell:::{") ||
            text::starts_with_icase(route_cmd, "ms-settings:")) {
            std::wstring arg = text::utf8_to_wide(route_cmd);
            HINSTANCE hi = ShellExecuteW(owner, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
            return reinterpret_cast<INT_PTR>(hi) > 32;
        }
        if (text::starts_with_icase(route_cmd, "control.exe")) {
            std::string rest = text::trim(route_cmd.substr(11));
            std::wstring wparams = text::utf8_to_wide(rest);
            HINSTANCE hi = ShellExecuteW(owner, L"open", L"control.exe",
                                         wparams.empty() ? nullptr : wparams.c_str(),
                                         nullptr, SW_SHOWNORMAL);
            return reinterpret_cast<INT_PTR>(hi) > 32;
        }
        if (text::iequals_ascii(route_cmd, "UserAccountControlSettings.exe")) {
            HINSTANCE hi = ShellExecuteW(owner, L"open", L"UserAccountControlSettings.exe",
                                         nullptr, nullptr, SW_SHOWNORMAL);
            return reinterpret_cast<INT_PTR>(hi) > 32;
        }
        return false;
    });
}

} // namespace cpl::win
