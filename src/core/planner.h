#pragma once

#include "i18n.h"
#include "windhawk_cli_model.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace cpl::planner {

enum class StepKind {
    BackupExport,   // data export --out <file>
    Install,        // mod install <id> [--disabled] [--no-precompiled] [--replace]
    Update,         // mod update <id> [--disabled] [--no-precompiled]
    Reinstall,      // mod install <id> (only when explicitly confirmed!)
    Enable,         // mod enable <id>
    Disable,        // mod disable <id>
    Remove,         // --yes mod remove <id>
    SkipExisting    // No-op: already installed and overwrite not confirmed
};

struct InstallOptions {
    bool install_disabled = false;       // pass --disabled on fresh installs
    bool no_precompiled = false;         // pass --no-precompiled (local compile; needs dev tools)
    bool update_if_available = true;     // run `mod update` if installed mod has updateAvailable
    bool allow_reinstall_existing = false; // MUST be explicitly confirmed by user!
    bool allow_replace_external = false;   // MUST be explicitly confirmed by user (`--replace`)!
    bool create_backup_first = false;    // run `data export` prior to mutating commands
    std::string backup_out_path;
    bool backup_force_overwrite = false;
};

struct PlannedStep {
    StepKind kind = StepKind::SkipExisting;
    std::string mod_id;
    std::string reason;
    std::vector<std::string> argv;       // Empty for SkipExisting
    bool mutates_existing_config = false;
};

struct ActionPlan {
    std::vector<PlannedStep> steps;
    int install_count = 0;
    int update_count = 0;
    int reinstall_count = 0;
    int skip_count = 0;
    int enable_count = 0;
    int disable_count = 0;
    int remove_count = 0;
    bool has_backup = false;
    bool has_existing_conflicts = false; // true if any selected mod is already installed or external@ exists

    int executable_step_count() const {
        int n = 0;
        for (const auto& s : steps) {
            if (s.kind != StepKind::SkipExisting && !s.argv.empty()) ++n;
        }
        return n;
    }
};

// Build a safe install/update plan. Never overwrites existing mods unless opts.allow_reinstall_existing == true.
ActionPlan build_install_plan(
    const std::string& cli_path,
    const std::string& app_root,
    const std::vector<std::string>& ordered_selected_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    const InstallOptions& opts,
    i18n::Lang lang);

// Build lifecycle plan (enable / disable / remove) for selected installed mods.
ActionPlan build_lifecycle_plan(
    const std::string& cli_path,
    const std::string& app_root,
    StepKind op, // Enable, Disable, or Remove
    const std::vector<std::string>& ordered_target_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    bool create_backup_first,
    const std::string& backup_out_path,
    bool confirmed_remove_yes,
    i18n::Lang lang);

// Render human-readable command list preview.
std::string render_plan_preview(const ActionPlan& plan, i18n::Lang lang);

// Export standalone, commented PowerShell 5.1+ (.ps1) script using official windhawk-cli.exe.
std::string generate_powershell_script(
    const std::string& cli_path,
    const std::string& app_root,
    bool portable_install,
    const std::vector<std::string>& mod_ids,
    const InstallOptions& opts,
    i18n::Lang lang);

// Export standalone, commented Windows Batch (.cmd) script using official windhawk-cli.exe.
std::string generate_batch_script(
    const std::string& cli_path,
    const std::string& app_root,
    bool portable_install,
    const std::vector<std::string>& mod_ids,
    const InstallOptions& opts,
    i18n::Lang lang);

} // namespace cpl::planner
