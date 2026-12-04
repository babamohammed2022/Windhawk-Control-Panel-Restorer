#include "os_info.h"
#include "seh_guard.h"
#include "../core/text_util.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>

namespace cpl::win {

namespace {

using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOEXW*);
using WineGetVersionFn = const char*(CDECL*)();
using IsWow64Process2Fn = BOOL(WINAPI*)(HANDLE, USHORT*, USHORT*);

#ifndef IMAGE_FILE_MACHINE_ARM64
#define IMAGE_FILE_MACHINE_ARM64 0xAA64
#endif
#ifndef IMAGE_FILE_MACHINE_AMD64
#define IMAGE_FILE_MACHINE_AMD64 0x8664
#endif
#ifndef IMAGE_FILE_MACHINE_I386
#define IMAGE_FILE_MACHINE_I386 0x014c
#endif

std::string query_display_version_reg() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                      0, KEY_READ | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS) {
        return {};
    }
    wchar_t buf[128] = {};
    DWORD sz = sizeof(buf);
    DWORD type = 0;
    std::string out;
    if (RegQueryValueExW(hKey, L"DisplayVersion", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ)) {
        out = text::wide_to_utf8(buf);
    } else {
        sz = sizeof(buf);
        if (RegQueryValueExW(hKey, L"ReleaseId", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ)) {
            out = text::wide_to_utf8(buf);
        }
    }
    RegCloseKey(hKey);
    return text::trim(out);
}

} // namespace

bool is_process_elevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    TOKEN_ELEVATION elev{};
    DWORD len = 0;
    bool ok = GetTokenInformation(token, TokenElevation, &elev, sizeof(elev), &len) != 0;
    CloseHandle(token);
    return ok && elev.TokenIsElevated != 0;
}

bool is_high_contrast_enabled() {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)) {
        return (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    }
    return false;
}

i18n::Lang detect_default_ui_language() {
    LANGID lid = GetUserDefaultUILanguage();
    if (PRIMARYLANGID(lid) == LANG_ITALIAN) {
        return i18n::Lang::IT;
    }
    return i18n::Lang::EN;
}

std::string make_timestamp_compact() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04u%02u%02u-%02u%02u%02u",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

std::string make_log_time() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
    return buf;
}

std::string format_windows_label(uint32_t major, uint32_t minor, uint32_t build,
                                 bool is_server, bool is_wine, const std::string& wine_ver) {
    std::string label;
    if (major == 10 && minor == 0) {
        if (is_server) {
            if (build >= 26100) label = "Windows Server 2025";
            else if (build >= 20348) label = "Windows Server 2022";
            else if (build >= 17763) label = "Windows Server 2019";
            else label = "Windows Server 2016";
        } else if (build >= 22000) {
            label = "Windows 11";
            if (build >= 26200) label += " 25H2";
            else if (build >= 26100) label += " 24H2";
            else if (build >= 22631) label += " 23H2";
            else if (build >= 22621) label += " 22H2";
            else label += " 21H2";
        } else {
            label = "Windows 10";
            std::string dv = query_display_version_reg();
            if (!dv.empty()) {
                label += " " + dv;
            } else if (build >= 19045) label += " 22H2";
            else if (build >= 19044) label += " 21H2";
            else if (build >= 17763) label += " 1809";
            else if (build >= 16299) label += " 1709";
            else if (build >= 14393) label += " 1607";
        }
    } else if (major == 6 && minor == 3) {
        label = is_server ? "Windows Server 2012 R2" : "Windows 8.1";
    } else if (major == 6 && minor == 2) {
        label = is_server ? "Windows Server 2012" : "Windows 8";
    } else if (major == 6 && minor == 1) {
        label = is_server ? "Windows Server 2008 R2" : "Windows 7";
    } else {
        label = "Windows " + std::to_string(major) + "." + std::to_string(minor);
    }
    label += " (build " + std::to_string(build) + ")";
    if (is_wine) {
        label += " [Wine";
        if (!wine_ver.empty()) label += " " + wine_ver;
        label += "]";
    }
    return label;
}

conflicts::HostEnvironment detect_host_environment() {
    conflicts::HostEnvironment env;
    seh::run("detect_host_environment", [&]() {
        env.is_elevated = is_process_elevated();

        std::string wine_ver;
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (ntdll) {
            auto rtl_get_ver = reinterpret_cast<RtlGetVersionFn>(
                reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlGetVersion")));
            if (rtl_get_ver) {
                OSVERSIONINFOEXW osvi{};
                osvi.dwOSVersionInfoSize = sizeof(osvi);
                if (rtl_get_ver(&osvi) == 0) {
                    env.major = osvi.dwMajorVersion;
                    env.minor = osvi.dwMinorVersion;
                    env.build = osvi.dwBuildNumber;
                    env.is_server = (osvi.wProductType == VER_NT_SERVER ||
                                     osvi.wProductType == VER_NT_DOMAIN_CONTROLLER);
                }
            }
            auto wine_fn = reinterpret_cast<WineGetVersionFn>(
                reinterpret_cast<void*>(GetProcAddress(ntdll, "wine_get_version")));
            if (wine_fn) {
                env.is_wine = true;
                const char* wv = wine_fn();
                if (wv) wine_ver = wv;
            }
        }

        // Native architecture via IsWow64Process2 (available Win10 1709+) with GetNativeSystemInfo fallback.
        bool arch_set = false;
        HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
        if (k32) {
            auto wow2 = reinterpret_cast<IsWow64Process2Fn>(
                reinterpret_cast<void*>(GetProcAddress(k32, "IsWow64Process2")));
            if (wow2) {
                USHORT proc_m = 0, native_m = 0;
                if (wow2(GetCurrentProcess(), &proc_m, &native_m)) {
                    if (native_m == IMAGE_FILE_MACHINE_ARM64) { env.arch = conflicts::HostArch::ARM64; arch_set = true; }
                    else if (native_m == IMAGE_FILE_MACHINE_AMD64) { env.arch = conflicts::HostArch::X64; arch_set = true; }
                    else if (native_m == IMAGE_FILE_MACHINE_I386) { env.arch = conflicts::HostArch::X86; arch_set = true; }
                }
            }
        }
        if (!arch_set) {
            SYSTEM_INFO si{};
            GetNativeSystemInfo(&si);
            switch (si.wProcessorArchitecture) {
                case PROCESSOR_ARCHITECTURE_AMD64: env.arch = conflicts::HostArch::X64; break;
                case PROCESSOR_ARCHITECTURE_ARM64: env.arch = conflicts::HostArch::ARM64; break;
                case PROCESSOR_ARCHITECTURE_INTEL: env.arch = conflicts::HostArch::X86; break;
                default: env.arch = conflicts::HostArch::Unknown; break;
            }
        }

        env.display_os = format_windows_label(env.major, env.minor, env.build,
                                              env.is_server, env.is_wine, wine_ver);
    });
    if (env.display_os.empty()) {
        env.display_os = format_windows_label(env.major, env.minor, env.build,
                                              env.is_server, env.is_wine, "");
    }
    return env;
}

} // namespace cpl::win
