#include "text_util.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace cpl::text {

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string to_lower_ascii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    return out;
}

bool iequals_ascii(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char ca = (a[i] >= 'A' && a[i] <= 'Z') ? static_cast<char>(a[i] + 32) : a[i];
        char cb = (b[i] >= 'A' && b[i] <= 'Z') ? static_cast<char>(b[i] + 32) : b[i];
        if (ca != cb) return false;
    }
    return true;
}

bool starts_with(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool starts_with_icase(const std::string& s, const std::string& prefix) {
    if (s.size() < prefix.size()) return false;
    return iequals_ascii(s.substr(0, prefix.size()), prefix);
}

bool contains_icase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    std::string h = to_lower_ascii(haystack);
    std::string n = to_lower_ascii(needle);
    return h.find(n) != std::string::npos;
}

std::string join(const std::vector<std::string>& items, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += sep;
        out += items[i];
    }
    return out;
}

std::string replace_all(std::string s, const std::string& from, const std::string& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

// Implements Microsoft's exact CommandLineToArgvW quoting rule (Twisty Little Passages).
std::string quote_win32_arg(const std::string& arg) {
    if (!arg.empty() && arg.find_first_of(" \t\n\v\"") == std::string::npos) {
        return arg;
    }
    std::string out;
    out.reserve(arg.size() + 4);
    out.push_back('"');
    for (size_t i = 0; i < arg.size(); ++i) {
        size_t backslashes = 0;
        while (i < arg.size() && arg[i] == '\\') {
            ++backslashes;
            ++i;
        }
        if (i == arg.size()) {
            // Double trailing backslashes so they don't escape the closing quote.
            out.append(backslashes * 2, '\\');
            break;
        }
        if (arg[i] == '"') {
            out.append(backslashes * 2 + 1, '\\');
            out.push_back('"');
        } else {
            out.append(backslashes, '\\');
            out.push_back(arg[i]);
        }
    }
    out.push_back('"');
    return out;
}

std::string build_win32_cmdline(const std::vector<std::string>& argv) {
    std::string out;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i > 0) out.push_back(' ');
        out += quote_win32_arg(argv[i]);
    }
    return out;
}

std::string quote_powershell_literal(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

std::string quote_cmd_arg(const std::string& s) {
    // Strip CR/LF defensively, double any % to avoid unintended env expansion in .cmd files.
    std::string clean;
    clean.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '\r' || c == '\n') continue;
        if (c == '%') clean += "%%";
        else if (c == '"') clean += "\\\"";
        else clean.push_back(c);
    }
    if (!clean.empty() && clean.find_first_of(" \t&|<>^()!;=") == std::string::npos) {
        return clean;
    }
    // Avoid trailing backslash escaping the closing quote
    size_t bs = 0;
    for (auto it = clean.rbegin(); it != clean.rend() && *it == '\\'; ++it) ++bs;
    clean.append(bs, '\\');
    return "\"" + clean + "\"";
}

namespace {

int compare_prerelease_id(const std::string& a, const std::string& b) {
    auto is_num = [](const std::string& x) {
        if (x.empty()) return false;
        for (char c : x) {
            if (c < '0' || c > '9') return false;
        }
        return true;
    };
    bool na = is_num(a);
    bool nb = is_num(b);
    if (na && nb) {
        long long va = std::strtoll(a.c_str(), nullptr, 10);
        long long vb = std::strtoll(b.c_str(), nullptr, 10);
        if (va < vb) return -1;
        if (va > vb) return 1;
        return 0;
    }
    if (na != nb) return na ? -1 : 1; // SemVer 2.0: numeric < non-numeric
    std::string la = to_lower_ascii(a);
    std::string lb = to_lower_ascii(b);
    if (la < lb) return -1;
    if (la > lb) return 1;
    return 0;
}

std::vector<std::string> split_dots(const std::string& s) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= s.size()) {
        size_t dot = s.find('.', start);
        if (dot == std::string::npos) {
            parts.push_back(s.substr(start));
            break;
        }
        parts.push_back(s.substr(start, dot - start));
        start = dot + 1;
    }
    return parts;
}

} // namespace

int SemVer::compare(const SemVer& other) const {
    if (valid != other.valid) return valid ? 1 : -1;
    if (!valid) return 0;
    if (major != other.major) return major < other.major ? -1 : 1;
    if (minor != other.minor) return minor < other.minor ? -1 : 1;
    if (patch != other.patch) return patch < other.patch ? -1 : 1;
    if (prerelease.empty() && other.prerelease.empty()) return 0;
    if (prerelease.empty()) return 1;        // stable > prerelease
    if (other.prerelease.empty()) return -1; // prerelease < stable
    auto pa = split_dots(prerelease);
    auto pb = split_dots(other.prerelease);
    size_t n = std::min(pa.size(), pb.size());
    for (size_t i = 0; i < n; ++i) {
        int c = compare_prerelease_id(pa[i], pb[i]);
        if (c != 0) return c;
    }
    if (pa.size() < pb.size()) return -1;
    if (pa.size() > pb.size()) return 1;
    return 0;
}

SemVer parse_semver(const std::string& input) {
    SemVer v;
    v.raw = trim(input);
    if (v.raw.empty()) return v;

    // Locate first digit token (handles "windhawk-cli 2.0.0-beta.1", "v1.7.3", "2.0.0.0")
    size_t pos = 0;
    while (pos < v.raw.size()) {
        if (v.raw[pos] >= '0' && v.raw[pos] <= '9') {
            if (pos == 0 || v.raw[pos - 1] == ' ' || v.raw[pos - 1] == '\t' ||
                v.raw[pos - 1] == 'v' || v.raw[pos - 1] == 'V' || v.raw[pos - 1] == ':') {
                break;
            }
        }
        ++pos;
    }
    if (pos >= v.raw.size()) return v;

    auto read_uint = [&](int& out) -> bool {
        if (pos >= v.raw.size() || v.raw[pos] < '0' || v.raw[pos] > '9') return false;
        long long acc = 0;
        while (pos < v.raw.size() && v.raw[pos] >= '0' && v.raw[pos] <= '9') {
            acc = acc * 10 + (v.raw[pos] - '0');
            if (acc > 999999) return false;
            ++pos;
        }
        out = static_cast<int>(acc);
        return true;
    };

    size_t tok_start = pos;
    if (!read_uint(v.major)) return v;
    if (pos < v.raw.size() && v.raw[pos] == '.') {
        ++pos;
        if (!read_uint(v.minor)) return v;
    } else {
        return v; // require at least major.minor
    }
    if (pos < v.raw.size() && v.raw[pos] == '.') {
        ++pos;
        if (!read_uint(v.patch)) return v;
    }
    // Ignore optional 4th Windows file-version component (e.g. 2.0.0.0)
    if (pos < v.raw.size() && v.raw[pos] == '.') {
        size_t save = pos;
        ++pos;
        int dummy = 0;
        if (!read_uint(dummy)) pos = save;
    }
    if (pos < v.raw.size() && v.raw[pos] == '-') {
        ++pos;
        size_t pre_start = pos;
        while (pos < v.raw.size() &&
               (std::isalnum(static_cast<unsigned char>(v.raw[pos])) ||
                v.raw[pos] == '.' || v.raw[pos] == '-')) {
            ++pos;
        }
        v.prerelease = v.raw.substr(pre_start, pos - pre_start);
    }
    // Extract canonical raw version substring
    v.raw = v.raw.substr(tok_start, pos - tok_start);
    v.valid = true;
    return v;
}

bool is_external_mod_id(const std::string& id) {
    return starts_with(id, "external@");
}

std::string bare_mod_id(const std::string& id) {
    if (starts_with(id, "external@")) return id.substr(9);
    if (starts_with(id, "local@")) return id.substr(6);
    return id;
}

bool is_valid_mod_id(const std::string& id) {
    std::string b = bare_mod_id(id);
    if (b.empty() || b.size() > 120) return false;
    if (b.front() == '-' || b.back() == '-') return false;
    for (char c : b) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) {
            return false;
        }
    }
    return true;
}

bool normalize_sha256(const std::string& input, std::string& out_hex) {
    std::string s = trim(input);
    if (starts_with_icase(s, "sha256:")) {
        s = trim(s.substr(7));
    }
    if (s.size() != 64) return false;
    std::string out;
    out.reserve(64);
    for (char c : s) {
        if (c >= '0' && c <= '9') out.push_back(c);
        else if (c >= 'a' && c <= 'f') out.push_back(c);
        else if (c >= 'A' && c <= 'F') out.push_back(static_cast<char>(c + 32));
        else return false;
    }
    out_hex = std::move(out);
    return true;
}

#ifdef _WIN32
std::wstring utf8_to_wide(const std::string& utf8) {
    if (utf8.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

std::string wide_to_utf8(const std::wstring& wide) {
    if (wide.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring quote_win32_arg_w(const std::wstring& arg) {
    return utf8_to_wide(quote_win32_arg(wide_to_utf8(arg)));
}

std::wstring build_win32_cmdline_w(const std::vector<std::wstring>& argv) {
    std::wstring out;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i > 0) out.push_back(L' ');
        out += quote_win32_arg_w(argv[i]);
    }
    return out;
}
#endif

} // namespace cpl::text
