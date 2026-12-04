#pragma once

#include "../core/windhawk_cli_model.h"
#include <string>
#include <vector>

namespace cpl::win {

// Strictly READ-ONLY Windhawk 2.0 discovery.
// Never creates or writes files or registry keys.
//
// Search order:
//   1. explicit_override_dir (from --windhawk-dir CLI arg or Browse dialog)
//   2. %WINDHAWK_APP_ROOT% environment variable
//   3. %WINDHAWK_UI_PATH% (dirname(dirname(x)), then x — mirrors app_root.rs)
//   4. Uninstall registry keys (HKLM/HKCU/WOW6432) and windhawk:// protocol handler (read-only)
//   5. Default install folders (%ProgramW6432%\Windhawk, %ProgramFiles%\Windhawk, %LocalAppData%\Programs\Windhawk, %ProgramFiles(x86)%\Windhawk)
//   6. SearchPathW("windhawk-cli.exe") on PATH
cli::WindhawkInstall detect_windhawk_installation(
    const std::string& explicit_override_dir = "",
    bool allow_default_probe = true);

// Probe one specific directory strictly read-only.
cli::WindhawkInstall inspect_windhawk_dir(
    const std::string& dir_utf8,
    const std::string& source_label);

// Read Windows VERSIONINFO ProductVersion/FileVersion from a PE executable (read-only).
std::string read_pe_version_string(const std::wstring& file_path);

} // namespace cpl::win
