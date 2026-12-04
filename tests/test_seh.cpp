#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "../src/win/seh_guard.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int g_pass = 0;
int g_fail = 0;

void check(bool cond, const char* expr, int line) {
    if (cond) {
        ++g_pass;
    } else {
        ++g_fail;
        std::fprintf(stderr, "FAIL line %d: %s\n", line, expr);
    }
}

#define EXPECT(expr) check((expr), #expr, __LINE__)

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
int trigger_null_read(volatile int* p) {
    return *p;
}

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
void trigger_null_write(volatile int* p) {
    *p = 0x12345678;
}

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
int trigger_int_div_zero(volatile int a, volatile int b) {
    return a / b;
}

struct RaiiTracker {
    bool* destroyed;
    explicit RaiiTracker(bool* flag) : destroyed(flag) { *destroyed = false; }
    ~RaiiTracker() { *destroyed = true; }
};

void test_normal_execution_and_nonvolatile_regs() {
    volatile uint64_t r1 = 0xCAFEBABE11223344ull;
    volatile uint64_t r2 = 0xDEADBEEF55667788ull;
    int sum = 0;
    cpl::win::seh::FaultInfo fi;
    bool ok = cpl::win::seh::run("normal", [&]() {
        sum = 40 + 2;
    }, &fi, false);
    EXPECT(ok);
    EXPECT(fi.ok());
    EXPECT(sum == 42);
    EXPECT(r1 == 0xCAFEBABE11223344ull);
    EXPECT(r2 == 0xDEADBEEF55667788ull);

    int val = cpl::win::seh::run_or<int>("run_or_ok", -1, []() { return 99; });
    EXPECT(val == 99);
}

void test_access_violation_read_and_write() {
    uint64_t keep_a = 0x1111222233334444ull;
    uint64_t keep_b = 0xAAAABBBBCCCCDDDDull;
    cpl::win::seh::FaultInfo fi_read;
    volatile int sink = 0;
    bool ok1 = cpl::win::seh::run("av_read", [&]() {
        sink = trigger_null_read(nullptr);
    }, &fi_read, false);
    (void)sink;
    EXPECT(!ok1);
    EXPECT(fi_read.kind == cpl::win::seh::FaultKind::Seh);
    EXPECT(fi_read.code == EXCEPTION_ACCESS_VIOLATION);
    EXPECT(fi_read.has_av_details);
    EXPECT(fi_read.av_access_type == 0); // read
    EXPECT(fi_read.av_target_address == 0);
    EXPECT(fi_read.address != 0);
    EXPECT(fi_read.context_tag == "av_read");
    EXPECT(keep_a == 0x1111222233334444ull);
    EXPECT(keep_b == 0xAAAABBBBCCCCDDDDull);

    cpl::win::seh::FaultInfo fi_write;
    bool ok2 = cpl::win::seh::run("av_write", [&]() {
        trigger_null_write(reinterpret_cast<volatile int*>(static_cast<uintptr_t>(0x10)));
    }, &fi_write, false);
    EXPECT(!ok2);
    EXPECT(fi_write.kind == cpl::win::seh::FaultKind::Seh);
    EXPECT(fi_write.code == EXCEPTION_ACCESS_VIOLATION);
    EXPECT(fi_write.has_av_details);
    EXPECT(fi_write.av_access_type == 1); // write
    EXPECT(fi_write.av_target_address == 0x10);

    int fallback = cpl::win::seh::run_or<int>("av_fallback", -7, [&]() -> int {
        return trigger_null_read(nullptr);
    });
    EXPECT(fallback == -7);
}

void test_div_zero_and_missing_dll_and_in_page_error() {
    cpl::win::seh::FaultInfo fi_div;
    volatile int zero = 0;
    volatile int out = 0;
    bool ok1 = cpl::win::seh::run("div_zero", [&]() {
        out = trigger_int_div_zero(100, zero);
    }, &fi_div, false);
    (void)out;
    EXPECT(!ok1);
    EXPECT(fi_div.kind == cpl::win::seh::FaultKind::Seh);
    EXPECT(fi_div.code == EXCEPTION_INT_DIVIDE_BY_ZERO);

    // Simulated missing DLL / missing entry point / file-backing IN_PAGE_ERROR
    cpl::win::seh::FaultInfo fi_dll;
    bool ok2 = cpl::win::seh::run("dll_missing", [&]() {
        RaiseException(0xC0000135u, 0, 0, nullptr); // STATUS_DLL_NOT_FOUND
    }, &fi_dll, false);
    EXPECT(!ok2);
    EXPECT(fi_dll.code == 0xC0000135u);
    EXPECT(std::strcmp(cpl::win::seh::exception_code_name(fi_dll.code), "STATUS_DLL_NOT_FOUND") == 0);

    cpl::win::seh::FaultInfo fi_page;
    bool ok3 = cpl::win::seh::run("in_page_error", [&]() {
        ULONG_PTR params[3] = {0, 0xDEAD0000u, 0xC000000Eu};
        RaiseException(EXCEPTION_IN_PAGE_ERROR, 0, 3, params);
    }, &fi_page, false);
    EXPECT(!ok3);
    EXPECT(fi_page.code == EXCEPTION_IN_PAGE_ERROR);
    EXPECT(fi_page.has_av_details);
    EXPECT(fi_page.av_target_address == 0xDEAD0000u);
}

void test_nested_seh_reentrancy() {
    cpl::win::seh::FaultInfo outer_fi, inner_fi;
    bool reached_after_inner = false;
    bool outer_ok = cpl::win::seh::run("outer", [&]() {
        bool inner_ok = cpl::win::seh::run("inner", [&]() {
            trigger_null_write(nullptr);
        }, &inner_fi, false);
        EXPECT(!inner_ok);
        EXPECT(inner_fi.code == EXCEPTION_ACCESS_VIOLATION);
        EXPECT(inner_fi.context_tag == "inner");
        reached_after_inner = true;

        // Now fault in outer frame after inner recovered
        RaiseException(0xC0000139u, 0, 0, nullptr); // STATUS_ENTRYPOINT_NOT_FOUND
    }, &outer_fi, false);

    EXPECT(reached_after_inner);
    EXPECT(!outer_ok);
    EXPECT(outer_fi.code == 0xC0000139u);
    EXPECT(outer_fi.context_tag == "outer");
}

void test_cpp_exception_passthrough_and_raii() {
    // 1. Inner C++ try/catch catches C++ exception normally (SEH filter MUST return CONTINUE_SEARCH)
    bool inner_dtor = false;
    bool inner_caught = false;
    cpl::win::seh::FaultInfo fi1;
    bool ok1 = cpl::win::seh::run("cpp_inner", [&]() {
        try {
            RaiiTracker guard(&inner_dtor);
            throw std::runtime_error("missing file foo.ini");
        } catch (const std::runtime_error& e) {
            inner_caught = (std::string(e.what()) == "missing file foo.ini");
        }
    }, &fi1, false);
    EXPECT(ok1);
    EXPECT(inner_dtor);
    EXPECT(inner_caught);

    // 2. Uncaught C++ exception inside seh::run is captured cleanly as CppException with RAII unwind
    bool outer_dtor = false;
    cpl::win::seh::FaultInfo fi2;
    bool ok2 = cpl::win::seh::run("cpp_outer", [&]() {
        RaiiTracker guard(&outer_dtor);
        throw std::runtime_error("corrupt backup archive");
    }, &fi2, false);
    EXPECT(!ok2);
    EXPECT(outer_dtor);
    EXPECT(fi2.kind == cpl::win::seh::FaultKind::CppException);
    EXPECT(fi2.detail == "corrupt backup archive");
}

void test_multithreaded_concurrent_seh() {
    constexpr int kThreads = 4;
    std::atomic<int> threads_ok{0};
    HANDLE hs[kThreads] = {};
    for (int t = 0; t < kThreads; ++t) {
        hs[t] = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
            auto* counter = static_cast<std::atomic<int>*>(p);
            bool all_good = true;
            for (int i = 0; i < 8; ++i) {
                cpl::win::seh::FaultInfo fi;
                bool ok = cpl::win::seh::run("mt_av", [&]() {
                    trigger_null_read(reinterpret_cast<volatile int*>(static_cast<uintptr_t>(i * 8)));
                }, &fi, false);
                if (ok || fi.code != EXCEPTION_ACCESS_VIOLATION) {
                    all_good = false;
                    break;
                }
            }
            if (all_good) counter->fetch_add(1);
            return 0;
        }, &threads_ok, 0, nullptr);
    }
    WaitForMultipleObjects(kThreads, hs, TRUE, 10000);
    for (HANDLE h : hs) if (h) CloseHandle(h);
    EXPECT(threads_ok.load() == kThreads);
}

void test_logging_and_notify_callback() {
    std::atomic<int> notified{0};
    DWORD last_code = 0;
    auto cb = [](const cpl::win::seh::FaultInfo& fi, void* user) {
        auto* pair = static_cast<std::pair<std::atomic<int>*, DWORD*>*>(user);
        *pair->second = fi.code;
        pair->first->fetch_add(1);
    };
    std::pair<std::atomic<int>*, DWORD*> ctx{&notified, &last_code};
    cpl::win::seh::set_fault_notify_callback(cb, &ctx);

    cpl::win::seh::FaultInfo fi;
    bool ok = cpl::win::seh::run("logged_fault", [&]() {
        RaiseException(0xC0000138u, 0, 0, nullptr); // STATUS_ORDINAL_NOT_FOUND
    }, &fi, true);

    cpl::win::seh::set_fault_notify_callback(nullptr, nullptr);

    EXPECT(!ok);
    EXPECT(notified.load() == 1);
    EXPECT(last_code == 0xC0000138u);
    EXPECT(!fi.log_path.empty());
    std::string it_sum = cpl::win::seh::format_fault_summary(fi, true);
    std::string en_sum = cpl::win::seh::format_fault_summary(fi, false);
    EXPECT(it_sum.find("SEH/Anti-crash") != std::string::npos);
    EXPECT(en_sum.find("STATUS_ORDINAL_NOT_FOUND") != std::string::npos);
    EXPECT(cpl::win::seh::recovered_fault_count() >= 1);
}

} // namespace

int main() {
    cpl::win::seh::install_process_guards(false);

    test_normal_execution_and_nonvolatile_regs();
    test_access_violation_read_and_write();
    test_div_zero_and_missing_dll_and_in_page_error();
    test_nested_seh_reentrancy();
    test_cpp_exception_passthrough_and_raii();
    test_multithreaded_concurrent_seh();
    test_logging_and_notify_callback();

    std::printf("Windows SEH (non-VEH) tests: %d passed, %d failed.\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
