#pragma once

#include "../core/conflict_engine.h"
#include "../core/i18n.h"
#include <string>

namespace cpl::win {

// Detect real Windows version via RtlGetVersion (unaffected by manifest lies),
// native architecture via IsWow64Process2 / GetNativeSystemInfo, elevation status,
// and whether running under Wine.
conflicts::HostEnvironment detect_host_environment();

// Returns true if current process holds an elevated administrator token.
bool is_process_elevated();

// Returns true if Windows High Contrast mode is enabled.
bool is_high_contrast_enabled();

// Auto-detect preferred UI language from GetUserDefaultUILanguage() (IT if Italian, else EN).
i18n::Lang detect_default_ui_language();

// Current timestamp string "YYYYMMDD-HHMMSS" for backup filenames.
std::string make_timestamp_compact();

// Current wall-clock time string "HH:MM:SS" for log entries.
std::string make_log_time();

// Friendly Windows edition/release label from build number (e.g. "Windows 11 24H2").
std::string format_windows_label(uint32_t major, uint32_t minor, uint32_t build,
                                 bool is_server, bool is_wine, const std::string& wine_ver);

} // namespace cpl::win
