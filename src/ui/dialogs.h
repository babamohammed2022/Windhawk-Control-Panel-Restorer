#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "../core/conflict_engine.h"
#include "../core/i18n.h"
#include "../core/planner.h"
#include "../core/release_info.h"
#include "../core/windhawk_cli_model.h"
#include "theme.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace cpl::ui {

enum class WindhawkInstallMode {
    InteractiveWizard, // Recommended: launches official NSIS GUI so user controls every screen
    SilentStandard,    // /S /STANDARD (requires UAC admin; default C:\Program Files\Windhawk)
    SilentPortable     // /S /PORTABLE /D=<dir>
};

struct InstallWindhawkChoice {
    bool confirmed = false;
    bool open_releases_only = false;
    bool use_offline_installer = false;
    WindhawkInstallMode mode = WindhawkInstallMode::InteractiveWizard;
    std::string portable_dir;
    release::WindhawkReleaseAsset asset;
};

// Shows explicit pre-release warning & confirmation dialog before downloading/installing Windhawk 2.0.
// The confirm button stays disabled until the user ticks the pre-release acknowledgement checkbox.
InstallWindhawkChoice show_install_windhawk_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const cli::WindhawkInstall& current_install,
    const release::WindhawkReleaseAsset& online_asset,
    const release::WindhawkReleaseAsset& offline_asset,
    const std::function<bool(bool prefer_offline, release::WindhawkReleaseAsset& out, std::string& status_msg)>& check_live_fn);

struct ApplyModsChoice {
    bool confirmed = false;
    bool export_ps1 = false;
    bool export_cmd = false;
    bool continue_on_error = false;
    planner::InstallOptions options;
};

// Shows apply/install confirmation dialog with non-overwriting safety defaults,
// explicit opt-in checkboxes to reinstall existing mods / replace external@,
// hard-conflict acknowledgement gate, and live updating windhawk-cli command preview.
ApplyModsChoice show_apply_mods_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const cli::WindhawkInstall& install,
    const std::vector<std::string>& ordered_selected_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    const conflicts::AnalysisReport& report,
    const planner::InstallOptions& initial_opts,
    const std::string& default_backup_path);

struct RemoveModChoice {
    bool confirmed = false;
    bool create_backup_first = true;
};

// Explicit confirmation dialog before `windhawk-cli --yes mod remove <id>`.
RemoveModChoice show_remove_mod_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const std::string& cli_path,
    const std::string& app_root,
    const std::vector<std::string>& mod_ids);

struct RestoreBackupChoice {
    bool confirmed = false;
    bool overwrite_conflicts = false;
    bool confirm_restart = true;
};

// Explicit warning & confirmation dialog before `windhawk-cli --yes data import <zip>`.
RestoreBackupChoice show_restore_backup_dialog(
    HWND owner,
    const Theme& th,
    i18n::Lang lang,
    const std::string& archive_path,
    const cli::ArchiveManifestSummary& manifest,
    const std::string& raw_inspect_note);

// Browse for a directory (returns empty string if cancelled).
std::string browse_for_folder(HWND owner, const std::wstring& title, const std::string& initial_dir = "");

// Save / Open file common dialogs (returns empty string if cancelled).
std::string browse_save_file(HWND owner, const wchar_t* title, const wchar_t* filter,
                             const wchar_t* default_ext, const std::wstring& default_name);
std::string browse_open_file(HWND owner, const wchar_t* title, const wchar_t* filter);

// About & CLI verification reference dialog.
void show_about_dialog(HWND owner, const Theme& th, i18n::Lang lang,
                       const conflicts::HostEnvironment& host,
                       const cli::WindhawkInstall& install);

} // namespace cpl::ui
