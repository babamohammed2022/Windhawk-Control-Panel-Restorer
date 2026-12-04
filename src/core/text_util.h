#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cpl::text {

// UTF-8 <-> UTF-16 (std::wstring on Windows; portable helper everywhere)
std::string trim(const std::string& s);
std::string to_lower_ascii(const std::string& s);
bool iequals_ascii(const std::string& a, const std::string& b);
bool starts_with(const std::string& s, const std::string& prefix);
bool starts_with_icase(const std::string& s, const std::string& prefix);
bool contains_icase(const std::string& haystack, const std::string& needle);
std::string join(const std::vector<std::string>& items, const std::string& sep);
std::string replace_all(std::string s, const std::string& from, const std::string& to);

// Proper Windows CommandLineToArgvW / CreateProcessW argument quoting.
// Safe against spaces, tabs, embedded quotes, and trailing backslashes.
std::string quote_win32_arg(const std::string& arg);
std::string build_win32_cmdline(const std::vector<std::string>& argv);

// PowerShell single-quoted string literal ('...' with '' escaping)
std::string quote_powershell_literal(const std::string& s);

// CMD.EXE double-quoted argument escaping
std::string quote_cmd_arg(const std::string& s);

// Semantic version parser supporting "v2.0.0-beta.1", "windhawk-cli 2.0.0-beta.1", "1.7.3"
struct SemVer {
    bool valid = false;
    int major = 0;
    int minor = 0;
    int patch = 0;
    std::string prerelease; // e.g. "beta.1", "alpha.8", or "" if stable
    std::string raw;

    bool is_prerelease() const { return !prerelease.empty(); }
    // Returns <0 if *this < other, 0 if equal, >0 if *this > other
    int compare(const SemVer& other) const;
};

SemVer parse_semver(const std::string& input);

// Validates a Windhawk mod ID (bare, "external@<id>", or "local@<id>")
// Allows only ASCII [a-z0-9-] for the bare segment to prevent argument injection.
bool is_valid_mod_id(const std::string& id);
std::string bare_mod_id(const std::string& id);
bool is_external_mod_id(const std::string& id);

// Normalize SHA-256 hex digest (strip optional "sha256:" prefix, lowercase, verify 64 hex chars)
bool normalize_sha256(const std::string& input, std::string& out_hex);

#ifdef _WIN32
std::wstring utf8_to_wide(const std::string& utf8);
std::string wide_to_utf8(const std::wstring& wide);
std::wstring quote_win32_arg_w(const std::wstring& arg);
std::wstring build_win32_cmdline_w(const std::vector<std::wstring>& argv);
#endif

} // namespace cpl::text
