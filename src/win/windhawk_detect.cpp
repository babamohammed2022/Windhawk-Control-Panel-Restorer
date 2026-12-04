#include "windhawk_detect.h"
#include "process_runner.h"
#include "seh_guard.h"
#include "../core/text_util.h"
#include "../core/windhawk_ini.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>

#include <cstdio>
#include <set>

namespace cpl::win {

namespace {

bool file_exists_w(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool dir_exists_w(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring strip_trailing_slash(std::wstring s) {
    while (s.size() > 3 && (s.back() == L'\\' || s.back() == L'/')) {
        s.pop_back();
    }
    return s;
}

std::wstring parent_dir_w(const std::wstring& p) {
    std::wstring s = strip_trailing_slash(p);
    size_t pos = s.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return {};
    if (pos == 2 && s[1] == L':') return s.substr(0, 3);
    return s.substr(0, pos);
}

std::wstring join_path_w(const std::wstring& a, const wchar_t* b) {
    if (a.empty()) return b;
    std::wstring r = a;
    if (r.back() != L'\\' && r.back() != L'/') r.push_back(L'\\');
    r += b;
    return r;
}

std::wstring get_env_w(const wchar_t* name) {
    DWORD n = GetEnvironmentVariableW(name, nullptr, 0);
    if (n == 0) return {};
    std::wstring out(n, L'\0');
    DWORD got = GetEnvironmentVariableW(name, out.data(), n);
    if (got == 0) return {};
    out.resize(got);
    return out;
}

bool read_file_bytes_w(const std::wstring& path, std::vector<uint8_t>& out, size_t max_bytes = 256 * 1024) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER li{};
    if (!GetFileSizeEx(h, &li) || li.QuadPart < 0 || static_cast<uint64_t>(li.QuadPart) > max_bytes) {
        CloseHandle(h);
        return false;
    }
    out.resize(static_cast<size_t>(li.QuadPart));
    DWORD got = 0;
    BOOL ok = out.empty() ? TRUE : ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &got, nullptr);
    CloseHandle(h);
    if (!ok) { out.clear(); return false; }
    out.resize(got);
    return true;
}

// Extract executable directory from a quoted or unquoted command line string
// e.g. `"C:\Program Files\Windhawk\uninstall.exe" /S` -> `C:\Program Files\Windhawk`
std::wstring extract_dir_from_reg_path(std::wstring raw) {
    while (!raw.empty() && (raw.front() == L' ' || raw.front() == L'\t')) raw.erase(raw.begin());
    if (raw.empty()) return {};
    std::wstring path;
    if (raw.front() == L'"') {
        size_t endq = raw.find(L'"', 1);
        if (endq == std::wstring::npos) return {};
        path = raw.substr(1, endq - 1);
    } else {
        size_t comma = raw.find(L',');
        size_t exe_pos = raw.find(L".exe");
        if (exe_pos == std::wstring::npos) exe_pos = raw.find(L".EXE");
        if (exe_pos != std::wstring::npos) {
            path = raw.substr(0, exe_pos + 4);
        } else if (comma != std::wstring::npos) {
            path = raw.substr(0, comma);
        } else {
            path = raw;
        }
    }
    while (!path.empty() && (path.back() == L' ' || path.back() == L'\t' || path.back() == L'"')) path.pop_back();
    if (path.size() >= 4) {
        std::wstring ext = path.substr(path.size() - 4);
        for (auto& c : ext) if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c + 32);
        if (ext == L".exe" || ext == L".ico" || ext == L".dll") {
            return parent_dir_w(path);
        }
    }
    return strip_trailing_slash(path);
}

std::wstring query_reg_string(HKEY root, const wchar_t* subkey, const wchar_t* value, REGSAM wow_flag) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ | wow_flag, &hKey) != ERROR_SUCCESS) {
        return {};
    }
    DWORD type = 0, sz = 0;
    std::wstring out;
    if (RegQueryValueExW(hKey, value, nullptr, &type, nullptr, &sz) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && sz >= sizeof(wchar_t) && sz < 8192) {
        out.resize(sz / sizeof(wchar_t));
        if (RegQueryValueExW(hKey, value, nullptr, &type, reinterpret_cast<LPBYTE>(out.data()), &sz) == ERROR_SUCCESS) {
            while (!out.empty() && out.back() == L'\0') out.pop_back();
            if (type == REG_EXPAND_SZ) {
                DWORD exp_n = ExpandEnvironmentStringsW(out.c_str(), nullptr, 0);
                if (exp_n > 0 && exp_n < 4096) {
                    std::wstring exp(exp_n, L'\0');
                    ExpandEnvironmentStringsW(out.c_str(), exp.data(), exp_n);
                    while (!exp.empty() && exp.back() == L'\0') exp.pop_back();
                    out = std::move(exp);
                }
            }
        } else {
            out.clear();
        }
    }
    RegCloseKey(hKey);
    return out;
}

} // namespace

std::string read_pe_version_string(const std::wstring& file_path) {
    if (file_path.empty() || !file_exists_w(file_path)) return {};
    std::string out;
    seh::run("read_pe_version_string", [&]() {
        DWORD handle = 0;
        DWORD sz = GetFileVersionInfoSizeW(file_path.c_str(), &handle);
        if (sz == 0 || sz > 1024 * 1024) return;
        std::vector<BYTE> data(sz);
        if (!GetFileVersionInfoW(file_path.c_str(), 0, sz, data.data())) return;

        // Try ProductVersion string first (preserves "-beta.1" suffix from embed-resource)
        struct LangCp { WORD lang; WORD cp; };
        LangCp* trans = nullptr;
        UINT trans_len = 0;
        if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<LPVOID*>(&trans), &trans_len) &&
            trans && trans_len >= sizeof(LangCp)) {
            wchar_t query[96];
            std::swprintf(query, 96, L"\\StringFileInfo\\%04x%04x\\ProductVersion", trans[0].lang, trans[0].cp);
            LPWSTR str = nullptr;
            UINT slen = 0;
            if (VerQueryValueW(data.data(), query, reinterpret_cast<LPVOID*>(&str), &slen) && str && slen > 0) {
                // Bound string length by slen in case a malformed version resource lacks NUL terminator.
                size_t safe_len = 0;
                while (safe_len < slen && str[safe_len] != L'\0') ++safe_len;
                std::string s = text::trim(text::wide_to_utf8(std::wstring(str, safe_len)));
                if (!s.empty()) { out = std::move(s); return; }
            }
        }

        // Fallback to fixed VS_FIXEDFILEINFO
        VS_FIXEDFILEINFO* ffi = nullptr;
        UINT flen = 0;
        if (VerQueryValueW(data.data(), L"\\", reinterpret_cast<LPVOID*>(&ffi), &flen) && ffi && flen >= sizeof(VS_FIXEDFILEINFO)) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%u.%u.%u",
                          static_cast<unsigned>(HIWORD(ffi->dwProductVersionMS)),
                          static_cast<unsigned>(LOWORD(ffi->dwProductVersionMS)),
                          static_cast<unsigned>(HIWORD(ffi->dwProductVersionLS)));
            out = buf;
        }
    });
    return out;
}

cli::WindhawkInstall inspect_windhawk_dir(const std::string& dir_utf8, const std::string& source_label) {
    cli::WindhawkInstall info;
    info.discovery_source = source_label;
    std::wstring dir = strip_trailing_slash(text::utf8_to_wide(text::trim(dir_utf8)));
    if (dir.empty() || !dir_exists_w(dir)) {
        return info;
    }

    info.root_dir = text::wide_to_utf8(dir);
    std::wstring cli_w  = join_path_w(dir, L"windhawk-cli.exe");
    std::wstring exe_w  = join_path_w(dir, L"windhawk.exe");
    std::wstring ini_w  = join_path_w(dir, L"windhawk.ini");
    std::wstring core_w = join_path_w(dir, L"windhawk-core.dll");

    bool has_cli = file_exists_w(cli_w);
    bool has_exe = file_exists_w(exe_w);
    info.has_windhawk_ini = file_exists_w(ini_w);
    info.has_core_dll = file_exists_w(core_w);

    if (has_cli) info.cli_path = text::wide_to_utf8(cli_w);
    if (has_exe) info.exe_path = text::wide_to_utf8(exe_w);
    if (info.has_core_dll) info.core_dll_path = text::wide_to_utf8(core_w);

    if (info.has_windhawk_ini) {
        std::vector<uint8_t> raw;
        if (read_file_bytes_w(ini_w, raw)) {
            auto parsed = ini::parse_windhawk_ini_bytes(raw);
            info.portable = parsed.portable;
            info.app_data_path = parsed.app_data_path;
            info.registry_key = parsed.registry_key;
            std::wstring comp_rel = text::utf8_to_wide(parsed.compiler_path.empty() ? "Compiler" : parsed.compiler_path);
            std::wstring comp_dir = (comp_rel.size() >= 2 && comp_rel[1] == L':')
                ? comp_rel
                : join_path_w(dir, comp_rel.c_str());
            info.has_compiler = dir_exists_w(comp_dir);
        }
    }

    if (has_cli) {
        // Query `windhawk-cli.exe --version` (verified in args.rs: prints "windhawk-cli 2.0.0-beta.1", exit 0)
        auto pr = run_process_capture(
            cli::build_args_version(info.cli_path),
            info.root_dir,
            5000,
            nullptr,
            nullptr);
        if (pr.launched && pr.exit_code == 0) {
            info.raw_version_output = text::trim(pr.stdout_utf8);
            info.version = text::parse_semver(info.raw_version_output);
            if (text::contains_icase(info.raw_version_output, "mock")) {
                info.is_mock_cli = true;
            }
        }
        if (!info.version.valid) {
            std::string pe_ver = read_pe_version_string(cli_w);
            if (!pe_ver.empty()) {
                info.raw_version_output = pe_ver;
                info.version = text::parse_semver(pe_ver);
            }
        }

        if (!info.has_windhawk_ini) {
            info.status = cli::InstallStatus::IncompleteNoIni;
            info.warning_note = "windhawk.ini missing next to windhawk-cli.exe (CLI requires app root with windhawk.ini, exit 3 ENV_INVALID).";
        } else if (!info.has_core_dll && !info.is_mock_cli) {
            info.status = cli::InstallStatus::IncompleteNoCore;
            info.warning_note = "windhawk-core.dll missing next to windhawk-cli.exe.";
        } else if (info.version.valid && info.version.major < 2) {
            info.status = cli::InstallStatus::LegacyV1;
        } else {
            info.status = cli::InstallStatus::ReadyV2;
        }
        return info;
    }

    if (has_exe) {
        std::string pe_ver = read_pe_version_string(exe_w);
        info.raw_version_output = pe_ver;
        info.version = text::parse_semver(pe_ver);
        info.status = cli::InstallStatus::LegacyV1;
        return info;
    }

    return info;
}

cli::WindhawkInstall detect_windhawk_installation(
    const std::string& explicit_override_dir,
    bool allow_default_probe) {

    std::vector<std::pair<std::string, std::string>> candidates;
    std::set<std::string> seen;
    auto add_candidate = [&](const std::string& dir, const std::string& src) {
        std::string trimmed = text::trim(dir);
        while (trimmed.size() > 3 && (trimmed.back() == '\\' || trimmed.back() == '/')) trimmed.pop_back();
        if (trimmed.empty()) return;
        std::string key = text::to_lower_ascii(trimmed);
        if (seen.insert(key).second) {
            candidates.emplace_back(trimmed, src);
        }
    };

    // 1. Explicit override (CLI flag or user Browse)
    if (!explicit_override_dir.empty()) {
        auto direct = inspect_windhawk_dir(explicit_override_dir, "override");
        if (direct.status != cli::InstallStatus::NotFound || !allow_default_probe) {
            return direct;
        }
        add_candidate(explicit_override_dir, "override");
    }

    if (!allow_default_probe) {
        return {};
    }

    // 2. WINDHAWK_APP_ROOT env var
    if (auto env_root = get_env_w(L"WINDHAWK_APP_ROOT"); !env_root.empty()) {
        add_candidate(text::wide_to_utf8(env_root), "env:WINDHAWK_APP_ROOT");
    }

    // 3. WINDHAWK_UI_PATH (exact precedence of app_root.rs: parent(parent(x)), then x)
    if (auto ui = get_env_w(L"WINDHAWK_UI_PATH"); !ui.empty()) {
        auto pp = parent_dir_w(parent_dir_w(ui));
        if (!pp.empty()) add_candidate(text::wide_to_utf8(pp), "env:WINDHAWK_UI_PATH(parent^2)");
        add_candidate(text::wide_to_utf8(ui), "env:WINDHAWK_UI_PATH");
    }

    // 4. Read-only Registry lookup (Uninstall keys + Windhawk 2.0 windhawk:// URL scheme)
    struct RegProbe { HKEY root; const wchar_t* subkey; REGSAM flag; const char* label; };
    const RegProbe probes[] = {
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windhawk", KEY_WOW64_64KEY, "registry:HKLM\\Uninstall"},
        {HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windhawk", 0,               "registry:HKCU\\Uninstall"},
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windhawk", KEY_WOW64_32KEY, "registry:HKLM\\WOW6432\\Uninstall"},
    };
    for (const auto& p : probes) {
        for (const wchar_t* val : {L"InstallLocation", L"DisplayIcon", L"UninstallString"}) {
            auto s = query_reg_string(p.root, p.subkey, val, p.flag);
            auto d = extract_dir_from_reg_path(s);
            if (!d.empty()) add_candidate(text::wide_to_utf8(d), p.label);
        }
    }
    {
        auto cmd = query_reg_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\windhawk\\shell\\open\\command", nullptr, KEY_WOW64_64KEY);
        auto d = extract_dir_from_reg_path(cmd);
        if (!d.empty()) add_candidate(text::wide_to_utf8(d), "registry:windhawk://");
    }

    // 5. Standard default installation folders
    for (const wchar_t* env_pf : {L"ProgramW6432", L"ProgramFiles"}) {
        auto pf = get_env_w(env_pf);
        if (!pf.empty()) {
            add_candidate(text::wide_to_utf8(join_path_w(pf, L"Windhawk")), "default:ProgramFiles");
        }
    }
    if (auto lad = get_env_w(L"LocalAppData"); !lad.empty()) {
        add_candidate(text::wide_to_utf8(join_path_w(lad, L"Programs\\Windhawk")), "default:LocalAppData");
    }
    if (auto pf86 = get_env_w(L"ProgramFiles(x86)"); !pf86.empty()) {
        add_candidate(text::wide_to_utf8(join_path_w(pf86, L"Windhawk")), "default:ProgramFiles(x86)");
    }

    // 6. PATH search for windhawk-cli.exe
    wchar_t found_buf[MAX_PATH] = {};
    DWORD sp = SearchPathW(nullptr, L"windhawk-cli.exe", nullptr, MAX_PATH, found_buf, nullptr);
    if (sp > 0 && sp < MAX_PATH) {
        auto d = parent_dir_w(found_buf);
        if (!d.empty()) add_candidate(text::wide_to_utf8(d), "PATH");
    }

    // Evaluate candidates: prefer ReadyV2, otherwise remember best fallback (Incomplete / LegacyV1)
    cli::WindhawkInstall best_fallback;
    for (const auto& [dir, src] : candidates) {
        auto r = inspect_windhawk_dir(dir, src);
        if (r.status == cli::InstallStatus::ReadyV2) {
            return r;
        }
        if (r.status == cli::InstallStatus::IncompleteNoCore && r.is_mock_cli) {
            return r;
        }
        if (r.status != cli::InstallStatus::NotFound && best_fallback.status == cli::InstallStatus::NotFound) {
            best_fallback = std::move(r);
        }
    }
    return best_fallback;
}

} // namespace cpl::win
