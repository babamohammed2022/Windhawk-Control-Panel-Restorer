#include "seh_guard.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

#if defined(_MSC_VER)
#include <malloc.h>
#endif

// ──────────────────────────────────────────────────────────────────────────────
// Strictly SEH (Structured Exception Handling) — NEVER VEH.
//
// On MSVC: uses compiler-native __try / __except.
// On MinGW-w64 x86_64: emits a standalone Win64 ABI function with real
//   .pdata / .xdata unwind tables bound to __C_specific_handler (the exact
//   same frame-based SEH dispatcher MSVC uses, unwound via RtlUnwindEx).
//   Out-record pointer lives inside the function's own stack frame at
//   [EstablisherFrame + 0x20], so nested and multi-threaded SEH calls are
//   100% re-entrant without globals or TLS.
// ──────────────────────────────────────────────────────────────────────────────

namespace {

constexpr DWORD kCppExcMsvc            = 0xE06D7363u; // MSVC C++ exception
constexpr DWORD kCppExcGcc             = 0x20474343u; // GCC/MinGW C++ (" GCC")
constexpr DWORD kCppExcGccForced       = 0x20474344u; // GCC forced unwind variant
constexpr DWORD kCppExcClr             = 0xE0434352u; // .NET CLR
constexpr DWORD kExcThreadName         = 0x406D1388u; // Debugger thread naming
constexpr DWORD kExcDbgPrintA          = 0x40010006u; // OutputDebugStringA
constexpr DWORD kExcDbgPrintW          = 0x4001000Au; // OutputDebugStringW
constexpr DWORD kStatusDllNotFound     = 0xC0000135u;
constexpr DWORD kStatusOrdinalNotFound = 0xC0000138u;
constexpr DWORD kStatusEntryNotFound   = 0xC0000139u;
constexpr DWORD kStatusNoMemory        = 0xC0000017u;
constexpr DWORD kStatusAssertionFail   = 0xC0000420u;
constexpr DWORD kStatusInvalidParam    = 0xC000000Du;
constexpr DWORD kStatusStackBuffer     = 0xC0000409u;
constexpr DWORD kStatusHeapCorruption  = 0xC0000374u;

struct SehRawRecord {
    DWORD code;
    uint64_t address;
    uint64_t av_access_type;
    uint64_t av_target_address;
    int has_av_details;
    int caught;
};

bool should_catch_seh_code(DWORD code) {
    // Never intercept language exceptions (let C++ try/catch unwind destructors normally)
    // or debugger / informational notifications.
    switch (code) {
        case kCppExcMsvc:
        case kCppExcGcc:
        case kCppExcGccForced:
        case kCppExcClr:
        case kExcThreadName:
        case kExcDbgPrintA:
        case kExcDbgPrintW:
        case EXCEPTION_BREAKPOINT:
        case EXCEPTION_SINGLE_STEP:
            return false;
        // Fast-fail / severe process corruption cannot be safely resumed via frame SEH.
        case kStatusStackBuffer:
        case kStatusHeapCorruption:
            return false;
        default:
            break;
    }

    // Explicitly catch standard hardware, memory, file-backing, and loader SEH faults.
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_IN_PAGE_ERROR:
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        case EXCEPTION_DATATYPE_MISALIGNMENT:
        case EXCEPTION_FLT_DENORMAL_OPERAND:
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:
        case EXCEPTION_FLT_INEXACT_RESULT:
        case EXCEPTION_FLT_INVALID_OPERATION:
        case EXCEPTION_FLT_OVERFLOW:
        case EXCEPTION_FLT_STACK_CHECK:
        case EXCEPTION_FLT_UNDERFLOW:
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
        case EXCEPTION_INT_OVERFLOW:
        case EXCEPTION_INVALID_DISPOSITION:
        case EXCEPTION_INVALID_HANDLE:
        case EXCEPTION_NONCONTINUABLE_EXCEPTION:
        case EXCEPTION_PRIV_INSTRUCTION:
        case EXCEPTION_STACK_OVERFLOW:
        case kStatusDllNotFound:
        case kStatusOrdinalNotFound:
        case kStatusEntryNotFound:
        case kStatusNoMemory:
        case kStatusInvalidParam:
        case kStatusAssertionFail:
            return true;
        default:
            // Catch other NT error-severity (0xCxxxxxxx) hardware/OS faults, while
            // letting custom application/language exceptions (0xExxxxxxx) search up.
            return (code & 0xF0000000u) == 0xC0000000u;
    }
}

void capture_exception_record(const EXCEPTION_RECORD* rec, SehRawRecord* out) {
    if (!out) return;
    out->caught = 1;
    if (!rec) return;
    out->code = rec->ExceptionCode;
    out->address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(rec->ExceptionAddress));
    if ((rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION ||
         rec->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
        rec->NumberParameters >= 2) {
        out->has_av_details = 1;
        out->av_access_type = static_cast<uint64_t>(rec->ExceptionInformation[0]);
        out->av_target_address = static_cast<uint64_t>(rec->ExceptionInformation[1]);
    } else {
        out->has_av_details = 0;
        out->av_access_type = 0;
        out->av_target_address = 0;
    }
}

bool try_reset_stack_overflow() {
#if defined(_MSC_VER)
    return _resetstkoflw() != 0;
#else
    using ResetStkFn = int(__cdecl*)();
    HMODULE crt = GetModuleHandleW(L"msvcrt.dll");
    if (!crt) return false;
    auto fn = reinterpret_cast<ResetStkFn>(
        reinterpret_cast<void*>(GetProcAddress(crt, "_resetstkoflw")));
    return fn ? (fn() != 0) : false;
#endif
}

std::atomic<bool> g_italian_ui{false};
std::atomic<uint32_t> g_recovered_count{0};
std::atomic<uint32_t> g_logged_count{0};
std::atomic<DWORD> g_last_logged_code{0};
std::atomic<uint64_t> g_last_logged_addr{0};
std::atomic<bool> g_in_fatal_handler{false};
std::atomic<bool> g_guards_installed{false};

CRITICAL_SECTION g_log_cs;
bool g_log_cs_ready = false;
cpl::win::seh::FaultNotifyFn g_notify_fn = nullptr;
void* g_notify_user = nullptr;
char g_last_log_path_utf8[MAX_PATH * 3] = {};

void ensure_log_cs() {
    static std::atomic<int> state{0}; // 0=uninit, 1=initing, 2=ready
    int expected = 0;
    if (state.compare_exchange_strong(expected, 1)) {
        InitializeCriticalSection(&g_log_cs);
        g_log_cs_ready = true;
        state.store(2, std::memory_order_release);
    } else {
        while (state.load(std::memory_order_acquire) != 2) {
            Sleep(0);
        }
    }
}

void resolve_module_for_address(uint64_t addr, char* name_buf, size_t name_cap, uint64_t* out_offset) {
    if (name_buf && name_cap > 0) name_buf[0] = '\0';
    if (out_offset) *out_offset = 0;
    if (addr == 0) return;

    HMODULE hmod = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(addr)),
            &hmod) || !hmod) {
        return;
    }

    uint64_t base = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(hmod));
    if (out_offset && addr >= base) {
        *out_offset = addr - base;
    }

    wchar_t path[MAX_PATH] = {};
    DWORD n = GetModuleFileNameW(hmod, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;

    const wchar_t* leaf = path;
    for (DWORD i = 0; i < n; ++i) {
        if (path[i] == L'\\' || path[i] == L'/') leaf = path + i + 1;
    }
    if (name_buf && name_cap > 0) {
        int written = WideCharToMultiByte(CP_UTF8, 0, leaf, -1, name_buf, static_cast<int>(name_cap), nullptr, nullptr);
        if (written <= 0) name_buf[0] = '\0';
    }
}

void build_temp_log_path_w(wchar_t* out_w, size_t cap, bool unique_fatal) {
    wchar_t tmp[MAX_PATH] = {};
    DWORD n = GetTempPathW(MAX_PATH, tmp);
    if (n == 0 || n >= MAX_PATH - 64) {
        wcscpy(tmp, L".\\");
    }
    if (unique_fatal) {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        std::swprintf(out_w, cap,
                      L"%lsWindhawkControlPanelRestorer-crash-%04u%02u%02u-%02u%02u%02u.log",
                      tmp, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    } else {
        std::swprintf(out_w, cap, L"%lsWindhawkControlPanelRestorer-faults.log", tmp);
    }
}

void write_bytes_to_file_w(const wchar_t* path_w, const char* text, bool append) {
    if (!path_w || !text) return;
    HANDLE hf = CreateFileW(
        path_w,
        append ? FILE_APPEND_DATA : GENERIC_WRITE,
        FILE_SHARE_READ,
        nullptr,
        append ? OPEN_ALWAYS : CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (hf == INVALID_HANDLE_VALUE) return;
    DWORD len = static_cast<DWORD>(std::strlen(text));
    DWORD written = 0;
    if (len > 0) {
        WriteFile(hf, text, len, &written, nullptr);
    }
    CloseHandle(hf);
}

void store_last_log_path_w(const wchar_t* path_w) {
    if (!path_w) return;
    WideCharToMultiByte(CP_UTF8, 0, path_w, -1, g_last_log_path_utf8,
                        static_cast<int>(sizeof(g_last_log_path_utf8)), nullptr, nullptr);
}

// Stack-only emergency crash writer used by final top-level SEH / std::terminate.
void write_fatal_crash_report_and_notify(const char* kind_label, DWORD code,
                                         const EXCEPTION_RECORD* rec, const char* extra) {
    if (g_in_fatal_handler.exchange(true)) {
        return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);
    uint64_t addr = rec ? static_cast<uint64_t>(reinterpret_cast<uintptr_t>(rec->ExceptionAddress)) : 0;
    char mod_name[128] = {};
    uint64_t mod_off = 0;
    resolve_module_for_address(addr, mod_name, sizeof(mod_name), &mod_off);

    char body[1536] = {};
    int pos = std::snprintf(
        body, sizeof(body),
        "=== Windhawk Control Panel Restorer Crash Report ===\r\n"
        "Timestamp : %04u-%02u-%02u %02u:%02u:%02u\r\n"
        "Handler   : %s (SEH, non-VEH)\r\n"
        "Code      : 0x%08lX (%s)\r\n"
        "Address   : 0x%016llX",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
        kind_label ? kind_label : "UnhandledSEH",
        static_cast<unsigned long>(code),
        cpl::win::seh::exception_code_name(code),
        static_cast<unsigned long long>(addr));

    if (mod_name[0] != '\0' && pos > 0 && static_cast<size_t>(pos) < sizeof(body)) {
        pos += std::snprintf(body + pos, sizeof(body) - static_cast<size_t>(pos),
                             " (%s + 0x%llX)", mod_name, static_cast<unsigned long long>(mod_off));
    }
    if (pos > 0 && static_cast<size_t>(pos) < sizeof(body)) {
        pos += std::snprintf(body + pos, sizeof(body) - static_cast<size_t>(pos), "\r\n");
    }
    if (rec && (rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION ||
                rec->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
        rec->NumberParameters >= 2 && pos > 0 && static_cast<size_t>(pos) < sizeof(body)) {
        const char* op = rec->ExceptionInformation[0] == 1 ? "WRITE"
                       : rec->ExceptionInformation[0] == 8 ? "EXECUTE" : "READ";
        pos += std::snprintf(body + pos, sizeof(body) - static_cast<size_t>(pos),
                             "FaultOp   : %s at 0x%016llX\r\n",
                             op, static_cast<unsigned long long>(rec->ExceptionInformation[1]));
    }
    if (extra && extra[0] != '\0' && pos > 0 && static_cast<size_t>(pos) < sizeof(body)) {
        std::snprintf(body + pos, sizeof(body) - static_cast<size_t>(pos), "Detail    : %s\r\n", extra);
    }

    wchar_t log_w[MAX_PATH + 64] = {};
    build_temp_log_path_w(log_w, MAX_PATH + 64, true);
    write_bytes_to_file_w(log_w, body, false);
    store_last_log_path_w(log_w);

    // Notify user unless running unattended with suppressed UI or no desktop.
    wchar_t msg_w[1024] = {};
    if (g_italian_ui.load(std::memory_order_relaxed)) {
        std::swprintf(
            msg_w, 1024,
            L"Si è verificato un errore critico imprevisto (0x%08lX — %hs).\n\n"
            L"Nessun file di sistema di Windows è stato modificato.\n"
            L"Un report diagnostico è stato salvato in:\n%ls",
            static_cast<unsigned long>(code),
            cpl::win::seh::exception_code_name(code),
            log_w);
    } else {
        std::swprintf(
            msg_w, 1024,
            L"An unexpected critical error occurred (0x%08lX — %hs).\n\n"
            L"No Windows system files were modified.\n"
            L"A diagnostic report has been saved to:\n%ls",
            static_cast<unsigned long>(code),
            cpl::win::seh::exception_code_name(code),
            log_w);
    }
    MessageBoxW(nullptr, msg_w, L"Windhawk Control Panel Restorer",
                MB_OK | MB_ICONERROR | MB_TASKMODAL | MB_SETFOREGROUND);
}

LONG WINAPI top_level_seh_filter(EXCEPTION_POINTERS* ptrs) {
    const EXCEPTION_RECORD* rec = ptrs ? ptrs->ExceptionRecord : nullptr;
    DWORD code = rec ? rec->ExceptionCode : 0;
    if (code == EXCEPTION_BREAKPOINT || code == EXCEPTION_SINGLE_STEP) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    write_fatal_crash_report_and_notify("SetUnhandledExceptionFilter", code, rec, nullptr);
    return EXCEPTION_EXECUTE_HANDLER;
}

void on_cpp_terminate() {
    const char* what_str = "std::terminate invoked";
    char buf[256] = {};
    if (auto ep = std::current_exception()) {
        try {
            std::rethrow_exception(ep);
        } catch (const std::exception& e) {
            if (e.what()) {
                std::snprintf(buf, sizeof(buf), "std::exception: %.220s", e.what());
                what_str = buf;
            }
        } catch (...) {
            what_str = "Unknown unhandled C++ exception";
        }
    }
    write_fatal_crash_report_and_notify("std::terminate", 0xE0000001u, nullptr, what_str);
    ExitProcess(1);
}

#if defined(_MSC_VER)
void __cdecl on_msvc_invalid_parameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {
    // Log as a recovered fault without terminating the process unless fatal.
    cpl::win::seh::FaultInfo fi;
    fi.kind = cpl::win::seh::FaultKind::Seh;
    fi.code = kStatusInvalidParam;
    fi.context_tag = "crt_invalid_parameter";
    fi.detail = "Invalid parameter rejected by CRT";
    cpl::win::seh::record_fault_to_log(fi);
}

void __cdecl on_msvc_purecall() {
    write_fatal_crash_report_and_notify("_purecall", kStatusAssertionFail, nullptr, "Pure virtual call");
    ExitProcess(1);
}
#endif

} // namespace

// ──────────────────────────────────────────────────────────────────────────────
// Frame-based SEH thunk (MSVC __try/__except  OR  MinGW-w64 x64 .pdata/.xdata)
// ──────────────────────────────────────────────────────────────────────────────

#if defined(_MSC_VER)

static LONG cpl_seh_filter_msvc(DWORD code, EXCEPTION_POINTERS* ptrs, SehRawRecord* out_rec) {
    if (!should_catch_seh_code(code)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    capture_exception_record(ptrs ? ptrs->ExceptionRecord : nullptr, out_rec);
    if (out_rec && out_rec->code == 0) out_rec->code = code;
    return EXCEPTION_EXECUTE_HANDLER;
}

extern "C" int cpl_seh_invoke_raw(void (*fn)(void*), void* ctx, SehRawRecord* out_rec) {
    __try {
        fn(ctx);
        return 1;
    } __except (cpl_seh_filter_msvc(GetExceptionCode(), GetExceptionInformation(), out_rec)) {
        return 0;
    }
}

#elif defined(__x86_64__) && defined(__SEH__)

extern "C" __attribute__((used))
LONG cpl_seh_filter_x64(PEXCEPTION_POINTERS ptrs, ULONG64 establisher_frame) {
    const EXCEPTION_RECORD* rec = ptrs ? ptrs->ExceptionRecord : nullptr;
    DWORD code = rec ? rec->ExceptionCode : 0;
    if (!should_catch_seh_code(code)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    // Retrieve the per-invocation SehRawRecord* saved at [rsp + 0x20] inside cpl_seh_invoke_raw.
    auto* slot = reinterpret_cast<SehRawRecord* const*>(
        static_cast<uintptr_t>(establisher_frame + 0x20u));
    SehRawRecord* out_rec = slot ? *slot : nullptr;
    capture_exception_record(rec, out_rec);
    return EXCEPTION_EXECUTE_HANDLER;
}

extern "C" int cpl_seh_invoke_raw(void (*fn)(void*), void* ctx, SehRawRecord* out_rec);

// Real Windows x64 table-based SEH (.pdata + .xdata -> __C_specific_handler).
// Stack layout after prologue (sub $40, %rsp):
//   [rsp + 0x00 .. 0x1F] : 32-byte Win64 home/shadow space for call *%rax
//   [rsp + 0x20]         : saved r8 (SehRawRecord* out_rec)
//   [rsp + 0x28]         : caller return address (16-byte aligned before call)
__asm__(
    ".text\n"
    ".globl cpl_seh_invoke_raw\n"
    ".def cpl_seh_invoke_raw; .scl 2; .type 32; .endef\n"
    ".seh_proc cpl_seh_invoke_raw\n"
    "cpl_seh_invoke_raw:\n"
    "    subq $40, %rsp\n"
    "    .seh_stackalloc 40\n"
    "    .seh_endprologue\n"
    "    movq %r8, 32(%rsp)\n"
    ".Lcpl_seh_try_begin:\n"
    "    movq %rcx, %rax\n"
    "    movq %rdx, %rcx\n"
    "    call *%rax\n"
    "    movl $1, %eax\n"
    "    jmp .Lcpl_seh_done\n"
    ".Lcpl_seh_try_end:\n"
    "    nop\n"
    ".Lcpl_seh_except:\n"
    "    xorl %eax, %eax\n"
    ".Lcpl_seh_done:\n"
    "    addq $40, %rsp\n"
    "    ret\n"
    "    .seh_handler __C_specific_handler, @except\n"
    "    .seh_handlerdata\n"
    "    .long 1\n"
    "    .rva .Lcpl_seh_try_begin\n"
    "    .rva .Lcpl_seh_try_end\n"
    "    .rva cpl_seh_filter_x64\n"
    "    .rva .Lcpl_seh_except\n"
    "    .text\n"
    "    .seh_endproc\n"
);

#else

extern "C" int cpl_seh_invoke_raw(void (*fn)(void*), void* ctx, SehRawRecord* /*out_rec*/) {
    fn(ctx);
    return 1;
}

#endif

// ──────────────────────────────────────────────────────────────────────────────
// Public C++ API
// ──────────────────────────────────────────────────────────────────────────────

namespace cpl::win::seh {

namespace {

struct CppCatchBox {
    void (*fn)(void*);
    void* ctx;
    bool threw_cpp = false;
    std::string what;
};

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
void run_with_cpp_catch(void* raw) {
    auto* box = static_cast<CppCatchBox*>(raw);
    try {
        box->fn(box->ctx);
    } catch (const std::exception& e) {
        box->threw_cpp = true;
        box->what = e.what() ? e.what() : "std::exception";
    } catch (...) {
        box->threw_cpp = true;
        box->what = "Unknown C++ exception";
    }
}

} // namespace

void install_process_guards(bool italian_ui) {
    g_italian_ui.store(italian_ui, std::memory_order_relaxed);
    ensure_log_cs();

    if (g_guards_installed.exchange(true)) {
        return;
    }

    // Suppress Windows system popups for missing DLLs, missing disks, or bad files.
    const UINT err_mode = SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX;
    SetErrorMode(err_mode);

    using SetThreadErrorModeFn = BOOL(WINAPI*)(DWORD, LPDWORD);
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    if (k32) {
        auto fn = reinterpret_cast<SetThreadErrorModeFn>(
            reinterpret_cast<void*>(GetProcAddress(k32, "SetThreadErrorMode")));
        if (fn) {
            DWORD prev = 0;
            fn(err_mode, &prev);
        }
    }

    // Top-level SEH fallback (NOT VEH: only runs if no frame SEH handler handles the fault).
    SetUnhandledExceptionFilter(&top_level_seh_filter);

    // Fallback for unguarded noexcept termination.
    std::set_terminate(&on_cpp_terminate);

#if defined(_MSC_VER)
    _set_invalid_parameter_handler(&on_msvc_invalid_parameter);
    _set_purecall_handler(&on_msvc_purecall);
#endif
}

void set_crash_ui_language(bool italian_ui) {
    g_italian_ui.store(italian_ui, std::memory_order_relaxed);
}

void set_fault_notify_callback(FaultNotifyFn fn, void* user_data) {
    ensure_log_cs();
    EnterCriticalSection(&g_log_cs);
    g_notify_fn = fn;
    g_notify_user = user_data;
    LeaveCriticalSection(&g_log_cs);
}

const char* exception_code_name(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:         return "EXCEPTION_ACCESS_VIOLATION";
        case EXCEPTION_IN_PAGE_ERROR:            return "EXCEPTION_IN_PAGE_ERROR";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:    return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
        case EXCEPTION_DATATYPE_MISALIGNMENT:    return "EXCEPTION_DATATYPE_MISALIGNMENT";
        case EXCEPTION_FLT_DENORMAL_OPERAND:     return "EXCEPTION_FLT_DENORMAL_OPERAND";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:       return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
        case EXCEPTION_FLT_INEXACT_RESULT:       return "EXCEPTION_FLT_INEXACT_RESULT";
        case EXCEPTION_FLT_INVALID_OPERATION:    return "EXCEPTION_FLT_INVALID_OPERATION";
        case EXCEPTION_FLT_OVERFLOW:             return "EXCEPTION_FLT_OVERFLOW";
        case EXCEPTION_FLT_STACK_CHECK:          return "EXCEPTION_FLT_STACK_CHECK";
        case EXCEPTION_FLT_UNDERFLOW:            return "EXCEPTION_FLT_UNDERFLOW";
        case EXCEPTION_ILLEGAL_INSTRUCTION:      return "EXCEPTION_ILLEGAL_INSTRUCTION";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:       return "EXCEPTION_INT_DIVIDE_BY_ZERO";
        case EXCEPTION_INT_OVERFLOW:             return "EXCEPTION_INT_OVERFLOW";
        case EXCEPTION_INVALID_DISPOSITION:      return "EXCEPTION_INVALID_DISPOSITION";
        case EXCEPTION_INVALID_HANDLE:           return "EXCEPTION_INVALID_HANDLE";
        case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
        case EXCEPTION_PRIV_INSTRUCTION:         return "EXCEPTION_PRIV_INSTRUCTION";
        case EXCEPTION_STACK_OVERFLOW:           return "EXCEPTION_STACK_OVERFLOW";
        case kStatusDllNotFound:                 return "STATUS_DLL_NOT_FOUND";
        case kStatusOrdinalNotFound:             return "STATUS_ORDINAL_NOT_FOUND";
        case kStatusEntryNotFound:               return "STATUS_ENTRYPOINT_NOT_FOUND";
        case kStatusNoMemory:                    return "STATUS_NO_MEMORY";
        case kStatusInvalidParam:                return "STATUS_INVALID_PARAMETER";
        case kStatusAssertionFail:               return "STATUS_ASSERTION_FAILURE";
        case kStatusStackBuffer:                 return "STATUS_STACK_BUFFER_OVERRUN";
        case kStatusHeapCorruption:              return "STATUS_HEAP_CORRUPTION";
        case 0xE0000001u:                        return "CPP_TERMINATE";
        default:                                 return "UNKNOWN_EXCEPTION";
    }
}

std::string format_fault_summary(const FaultInfo& fault, bool italian) {
    char buf[384] = {};
    const char* tag = fault.context_tag.empty() ? "unknown" : fault.context_tag.c_str();
    if (fault.kind == FaultKind::CppException) {
        std::snprintf(buf, sizeof(buf),
                      italian ? "[SEH/Anti-crash] Eccezione C++ recuperata in %s: %.200s"
                              : "[SEH/Anti-crash] Recovered C++ exception in %s: %.200s",
                      tag, fault.detail.c_str());
        return buf;
    }
    if (fault.kind == FaultKind::Seh) {
        if (!fault.module_name.empty()) {
            std::snprintf(buf, sizeof(buf),
                          italian ? "[SEH/Anti-crash] Errore 0x%08lX (%s) recuperato in %s [%s+0x%llX]"
                                  : "[SEH/Anti-crash] Recovered fault 0x%08lX (%s) in %s [%s+0x%llX]",
                          static_cast<unsigned long>(fault.code),
                          exception_code_name(fault.code),
                          tag,
                          fault.module_name.c_str(),
                          static_cast<unsigned long long>(fault.module_offset));
        } else {
            std::snprintf(buf, sizeof(buf),
                          italian ? "[SEH/Anti-crash] Errore 0x%08lX (%s) recuperato in %s @ 0x%llX"
                                  : "[SEH/Anti-crash] Recovered fault 0x%08lX (%s) in %s @ 0x%llX",
                          static_cast<unsigned long>(fault.code),
                          exception_code_name(fault.code),
                          tag,
                          static_cast<unsigned long long>(fault.address));
        }
        return buf;
    }
    return {};
}

std::string record_fault_to_log(const FaultInfo& fault) {
    constexpr uint32_t kMaxLoggedFaults = 32;
    if (g_logged_count.load(std::memory_order_relaxed) >= kMaxLoggedFaults) {
        return last_fault_log_path();
    }

    // Deduplicate identical consecutive SEH faults (e.g. repeated WM_PAINT).
    if (fault.kind == FaultKind::Seh &&
        g_last_logged_code.load(std::memory_order_relaxed) == fault.code &&
        g_last_logged_addr.load(std::memory_order_relaxed) == fault.address &&
        g_logged_count.load(std::memory_order_relaxed) > 0) {
        return last_fault_log_path();
    }

    ensure_log_cs();
    EnterCriticalSection(&g_log_cs);

    wchar_t path_w[MAX_PATH + 64] = {};
    build_temp_log_path_w(path_w, MAX_PATH + 64, false);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[768] = {};
    if (fault.kind == FaultKind::CppException) {
        std::snprintf(line, sizeof(line),
                      "[%04u-%02u-%02u %02u:%02u:%02u] [CPP] ctx=%s detail=%s\r\n",
                      st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                      fault.context_tag.c_str(), fault.detail.c_str());
    } else {
        const char* av_op = fault.av_access_type == 1 ? "WRITE"
                          : fault.av_access_type == 8 ? "EXEC" : "READ";
        if (fault.has_av_details) {
            std::snprintf(line, sizeof(line),
                          "[%04u-%02u-%02u %02u:%02u:%02u] [SEH] ctx=%s code=0x%08lX(%s) addr=0x%llX mod=%s+0x%llX op=%s target=0x%llX\r\n",
                          st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                          fault.context_tag.c_str(),
                          static_cast<unsigned long>(fault.code),
                          exception_code_name(fault.code),
                          static_cast<unsigned long long>(fault.address),
                          fault.module_name.empty() ? "?" : fault.module_name.c_str(),
                          static_cast<unsigned long long>(fault.module_offset),
                          av_op,
                          static_cast<unsigned long long>(fault.av_target_address));
        } else {
            std::snprintf(line, sizeof(line),
                          "[%04u-%02u-%02u %02u:%02u:%02u] [SEH] ctx=%s code=0x%08lX(%s) addr=0x%llX mod=%s+0x%llX\r\n",
                          st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                          fault.context_tag.c_str(),
                          static_cast<unsigned long>(fault.code),
                          exception_code_name(fault.code),
                          static_cast<unsigned long long>(fault.address),
                          fault.module_name.empty() ? "?" : fault.module_name.c_str(),
                          static_cast<unsigned long long>(fault.module_offset));
        }
    }

    write_bytes_to_file_w(path_w, line, true);
    store_last_log_path_w(path_w);
    g_logged_count.fetch_add(1, std::memory_order_relaxed);
    if (fault.kind == FaultKind::Seh) {
        g_last_logged_code.store(fault.code, std::memory_order_relaxed);
        g_last_logged_addr.store(fault.address, std::memory_order_relaxed);
    }

    std::string out_utf8(g_last_log_path_utf8);
    LeaveCriticalSection(&g_log_cs);
    return out_utf8;
}

bool invoke_guarded(const char* context_tag,
                    void (*fn)(void*),
                    void* ctx,
                    FaultInfo* out_fault,
                    bool notify_and_log) {
    if (out_fault) *out_fault = FaultInfo{};
    if (!fn) return true;

    CppCatchBox box{fn, ctx, false, {}};
    SehRawRecord raw{};
    int ok = cpl_seh_invoke_raw(&run_with_cpp_catch, &box, &raw);

    if (ok && !box.threw_cpp) {
        return true;
    }

    FaultInfo info;
    info.context_tag = context_tag ? context_tag : "guarded";
    if (!ok) {
        info.kind = FaultKind::Seh;
        info.code = raw.code;
        info.address = raw.address;
        info.has_av_details = (raw.has_av_details != 0);
        info.av_access_type = raw.av_access_type;
        info.av_target_address = raw.av_target_address;
        if (raw.code == EXCEPTION_STACK_OVERFLOW) {
            info.stack_restored = try_reset_stack_overflow();
        }
        char mod_name[128] = {};
        resolve_module_for_address(info.address, mod_name, sizeof(mod_name), &info.module_offset);
        info.module_name = mod_name;
        info.detail = exception_code_name(info.code);
    } else {
        info.kind = FaultKind::CppException;
        info.detail = box.what;
    }

    g_recovered_count.fetch_add(1, std::memory_order_relaxed);

    if (notify_and_log) {
        info.log_path = record_fault_to_log(info);
        FaultNotifyFn cb = nullptr;
        void* cb_user = nullptr;
        if (g_log_cs_ready) {
            EnterCriticalSection(&g_log_cs);
            cb = g_notify_fn;
            cb_user = g_notify_user;
            LeaveCriticalSection(&g_log_cs);
        }
        if (cb) {
            // Protect against recursive faults inside the notification callback itself.
            static thread_local bool in_notify = false;
            if (!in_notify) {
                in_notify = true;
                cb(info, cb_user);
                in_notify = false;
            }
        }
    }

    if (out_fault) *out_fault = std::move(info);
    return false;
}

std::string last_fault_log_path() {
    if (!g_log_cs_ready) return std::string(g_last_log_path_utf8);
    EnterCriticalSection(&g_log_cs);
    std::string s(g_last_log_path_utf8);
    LeaveCriticalSection(&g_log_cs);
    return s;
}

uint32_t recovered_fault_count() {
    return g_recovered_count.load(std::memory_order_relaxed);
}

} // namespace cpl::win::seh
