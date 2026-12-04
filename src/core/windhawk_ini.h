#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cpl::ini {

struct WindhawkIniInfo {
    bool parsed = false;
    bool portable = false;
    std::string app_data_path;
    std::string registry_key;
    std::string engine_path;
    std::string compiler_path;
    std::string ui_path;
};

// Decode raw windhawk.ini bytes: UTF-16LE BOM (0xFF 0xFE, standard on Windows)
// or UTF-8 (with optional BOM 0xEF 0xBB 0xBF).
// Matches ramensoftware/windhawk/src/windhawk-core/core-host/src/windhawk_ini.rs.
std::string decode_windhawk_ini_bytes(const std::vector<uint8_t>& bytes);

// Parse [Storage] section from decoded UTF-8 windhawk.ini text.
// Portable uses leading base-10 integer != 0 (exact match to core's parseInt).
WindhawkIniInfo parse_windhawk_ini(const std::string& decoded_text);

// Convenience helper reading directly from raw bytes.
WindhawkIniInfo parse_windhawk_ini_bytes(const std::vector<uint8_t>& bytes);

} // namespace cpl::ini
