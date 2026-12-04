#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <functional>
#include <string>

namespace cpl::win::seh {

enum class FaultKind {
    None = 0,
    Seh,
    CppException
};

struct FaultInfo {
    FaultKind kind = FaultKind::None;
    DWORD code = 0;
    uint64_t address = 0;
    uint64_t av_access_type = 0;    // 0 = read, 1 = write, 8 = DEP/execute
    uint64_t av_target_address = 0;
    bool has_av_details = false;
    bool stack_restored = false;
    std::string context_tag;
    std::string module_name;
    uint64_t module_offset = 0;
    std::string detail;
    std::string log_path;

    bool ok() const { return kind == FaultKind::None; }
};

using FaultNotifyFn = void(*)(const FaultInfo& fault, void* user_data);

// Configure process-wide error handling using strictly frame/top-level SEH
// (SetUnhandledExceptionFilter) — never VEH (AddVectoredExceptionHandler).
// Also calls SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX) to
// suppress OS popups for missing DLLs, drives, or files.
void install_process_guards(bool italian_ui);

// Update preferred UI language for the final SEH crash dialog (safe to call on toggle).
void set_crash_ui_language(bool italian_ui);

// Optional listener invoked whenever a guarded block recovers from a fault
// (e.g. to mirror recovered notices into the GUI technical log drawer).
void set_fault_notify_callback(FaultNotifyFn fn, void* user_data);

// Human-readable name for common Windows SEH exception codes.
const char* exception_code_name(DWORD code);

// Format a compact one-line summary suitable for logs and status messages.
std::string format_fault_summary(const FaultInfo& fault, bool italian);

// Append a recovered fault entry to %TEMP%\WindhawkControlPanelRestorer-faults.log
// (rate-limited and deduplicated to prevent disk spam during repeated UI events).
std::string record_fault_to_log(const FaultInfo& fault);

// Low-level frame-based SEH + C++ exception trampoline.
// Returns true if fn(ctx) finished cleanly, false if a recoverable SEH fault
// or C++ exception was caught (populated in out_fault if non-null).
// Uses native MSVC __try/__except or native Win64 .pdata/.xdata __C_specific_handler
// under MinGW-w64 x86_64 — NEVER Vectored Exception Handling (VEH).
bool invoke_guarded(const char* context_tag,
                    void (*fn)(void*),
                    void* ctx,
                    FaultInfo* out_fault = nullptr,
                    bool notify_and_log = true);

// Convenience RAII-safe template wrapper for lambdas/callables.
template <typename Fn>
bool run(const char* context_tag, Fn&& fn, FaultInfo* out_fault = nullptr, bool notify_and_log = true) {
    struct Binder {
        Fn* target;
        static void call(void* p) {
            (*static_cast<Binder*>(p)->target)();
        }
    };
    Binder b{&fn};
    return invoke_guarded(context_tag, &Binder::call, &b, out_fault, notify_and_log);
}

// Convenience wrapper returning a default value when a fault is caught.
template <typename T, typename Fn>
T run_or(const char* context_tag, T fallback, Fn&& fn, FaultInfo* out_fault = nullptr) {
    T value = std::move(fallback);
    run(context_tag, [&]() { value = fn(); }, out_fault, true);
    return value;
}

// Returns the path of the most recent fault/crash log written in this process, if any.
std::string last_fault_log_path();

// Total number of faults caught and recovered via frame-based SEH in this session.
uint32_t recovered_fault_count();

} // namespace cpl::win::seh
