#pragma once

#include "i18n.h"
#include "mod_catalog.h"
#include "windhawk_cli_model.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace cpl::conflicts {

enum class HostArch {
    X64,
    ARM64,
    X86,
    Unknown
};

struct HostEnvironment {
    uint32_t major = 10;
    uint32_t minor = 0;
    uint32_t build = 26100;
    bool is_server = false;
    bool is_wine = false;
    bool is_elevated = false;
    HostArch arch = HostArch::X64;
    std::string display_os; // e.g. "Windows 11 (build 26100)"

    bool is_win81() const { return major == 6 && minor == 3; }
    bool is_win10_or_newer() const { return major >= 10 && build >= 10240; }
    bool is_win11() const { return major >= 10 && build >= 22000; }
    bool is_win11_23h2_or_newer() const { return major >= 10 && build >= 22631; }
    bool is_64bit() const { return arch == HostArch::X64 || arch == HostArch::ARM64; }

    // Compact sidebar OS label accurate for Windows 7 / 8 / 8.1 / 10 / 11 and Server editions.
    std::string short_os_label() const;
};

enum class Severity {
    Info,
    Warning,
    Error   // Hard conflict or unsupported platform
};

struct Diagnostic {
    Severity severity = Severity::Info;
    std::string code;                     // Machine-readable code for tests
    std::vector<std::string> mod_ids;     // Related catalog or external mod IDs
    std::string title;
    std::string message;
    std::string suggested_add_mod_id;     // e.g. "control-panel-revival"
};

struct AnalysisReport {
    std::vector<Diagnostic> items;
    int error_count = 0;
    int warning_count = 0;
    int info_count = 0;
    int symbol_dl_mod_count = 0;
    int svchost_mod_count = 0;
};

// Analyze all active + selected mods against the host OS/architecture and installed Windhawk state.
AnalysisReport analyze_selection(
    const std::set<std::string>& selected_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    const HostEnvironment& host,
    i18n::Lang lang);

// Collect diagnostics relevant to a single mod (for row badge & details pane).
std::vector<Diagnostic> diagnostics_for_mod(const AnalysisReport& report, const std::string& mod_id);

// Short badge text for the ListView "Warnings" column for one mod.
std::string mod_warning_badge(const catalog::ModEntry& mod,
                              const AnalysisReport& report,
                              const std::map<std::string, cli::InstalledModState>& installed_mods,
                              i18n::Lang lang,
                              Severity& out_max_severity);

} // namespace cpl::conflicts
