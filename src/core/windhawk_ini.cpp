#include "windhawk_ini.h"
#include "text_util.h"

#include <cstdlib>
#include <sstream>

namespace cpl::ini {

namespace {

void append_utf8_cp(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out += "\xEF\xBF\xBD";
    }
}

// Mirrors parse_leading_int() in windhawk_ini.rs: optional +/- then ASCII digits,
// ignoring trailing junk (e.g. "1 ; portable" -> 1). Non-numeric -> 0.
int64_t parse_leading_int(const std::string& raw) {
    std::string s = text::trim(raw);
    if (s.empty()) return 0;
    size_t start = (s[0] == '+' || s[0] == '-') ? 1 : 0;
    size_t end = start;
    while (end < s.size() && s[end] >= '0' && s[end] <= '9') ++end;
    if (end == start) return 0;
    return std::strtoll(s.substr(0, end).c_str(), nullptr, 10);
}

} // namespace

std::string decode_windhawk_ini_bytes(const std::vector<uint8_t>& bytes) {
    // UTF-16LE with BOM (standard Windows PrivateProfile / Windhawk installer format)
    if (bytes.size() >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        std::string out;
        out.reserve(bytes.size() / 2);
        size_t count = (bytes.size() - 2) / 2;
        for (size_t i = 0; i < count; ++i) {
            uint16_t u1 = static_cast<uint16_t>(bytes[2 + i * 2] | (bytes[2 + i * 2 + 1] << 8));
            if (u1 >= 0xD800 && u1 <= 0xDBFF && i + 1 < count) {
                uint16_t u2 = static_cast<uint16_t>(bytes[2 + (i + 1) * 2] | (bytes[2 + (i + 1) * 2 + 1] << 8));
                if (u2 >= 0xDC00 && u2 <= 0xDFFF) {
                    uint32_t cp = 0x10000u + (((u1 - 0xD800u) << 10) | (u2 - 0xDC00u));
                    append_utf8_cp(out, cp);
                    ++i;
                    continue;
                }
            }
            if (u1 >= 0xD800 && u1 <= 0xDFFF) {
                append_utf8_cp(out, 0xFFFD);
            } else {
                append_utf8_cp(out, u1);
            }
        }
        return out;
    }
    // UTF-8 with optional BOM
    size_t off = 0;
    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        off = 3;
    }
    return std::string(reinterpret_cast<const char*>(bytes.data() + off), bytes.size() - off);
}

WindhawkIniInfo parse_windhawk_ini(const std::string& decoded_text) {
    WindhawkIniInfo info;
    bool in_storage = false;
    std::istringstream iss(decoded_text);
    std::string line;
    while (std::getline(iss, line)) {
        line = text::trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.size() >= 2 && line.front() == '[' && line.back() == ']') {
            std::string sec = text::trim(line.substr(1, line.size() - 2));
            in_storage = text::iequals_ascii(sec, "Storage");
            if (in_storage) info.parsed = true;
            continue;
        }
        if (!in_storage) continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = text::trim(line.substr(0, eq));
        std::string val = text::trim(line.substr(eq + 1));
        if (text::iequals_ascii(key, "Portable")) {
            info.portable = (parse_leading_int(val) != 0);
        } else if (text::iequals_ascii(key, "AppDataPath")) {
            info.app_data_path = val;
        } else if (text::iequals_ascii(key, "RegistryKey")) {
            info.registry_key = val;
        } else if (text::iequals_ascii(key, "EnginePath")) {
            info.engine_path = val;
        } else if (text::iequals_ascii(key, "CompilerPath")) {
            info.compiler_path = val;
        } else if (text::iequals_ascii(key, "UIPath")) {
            info.ui_path = val;
        }
    }
    return info;
}

WindhawkIniInfo parse_windhawk_ini_bytes(const std::vector<uint8_t>& bytes) {
    return parse_windhawk_ini(decode_windhawk_ini_bytes(bytes));
}

} // namespace cpl::ini
