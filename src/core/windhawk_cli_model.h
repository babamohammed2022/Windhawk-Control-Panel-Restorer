#pragma once

#include "json_lite.h"
#include "text_util.h"
#include "i18n.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cpl::cli {

// Verified exit codes from ramensoftware/windhawk/src/windhawk-core/cli/src/error.rs (2.0.0-beta.1)
enum class ExitCode : int {
    Success                 = 0,
    Generic                 = 1,
    Usage                   = 2,
    EnvInvalid              = 3,  // Also covers APP_ROOT_INVALID and DEV_TOOLS_MISSING
    ModNotInstalled         = 4,
    ModNotInRepo            = 5,
    RepoUnreachable         = 6,
    CompileFailed           = 7,
    RestartRequired         = 8,
    Cancelled               = 9,
    UpdateInProgress        = 10,
    IoFailed                = 11,
    RegistryFailed          = 12,
    InvalidRequest          = 13,
    Internal                = 14,
    HotkeyCaptureUnavailable= 15,
    ModNuked                = 16,
    SourceHashMismatch      = 17
};

constexpr uint32_t kWin32ErrorAccessDenied = 5;

struct CliErrorInfo {
    std::string code;          // e.g. "IO_FAILED", "REGISTRY_FAILED", "COMPILE_FAILED"
    std::string message;
    bool has_os_error = false;
    uint32_t os_error = 0;     // error.details.osError
    std::string compile_target;
    int compile_exit_code = 0;
    std::string compile_stdout;
    std::string compile_stderr;

    bool needs_elevation() const {
        return has_os_error && os_error == kWin32ErrorAccessDenied;
    }
};

struct EnvelopeResult {
    bool parsed = false;
    int schema_version = 0;
    bool success = false;
    json::Value data;
    CliErrorInfo error;
    std::string parse_error;
};

struct InstalledModState {
    std::string id;
    std::string version;
    std::string name;
    std::string author;
    bool enabled = false;
    bool disabled_flag = false;
    bool update_available = false;
    std::string nuked_reason;
    bool is_external = false;
    bool is_local = false;
    std::vector<std::string> include_list;
    std::vector<std::string> include_custom;
    std::vector<std::string> exclude_custom;
    bool include_exclude_custom_only = false;

    bool is_nuked() const { return !nuked_reason.empty(); }
};

struct RepoModSummary {
    std::string id;
    std::string version;
    std::string name;
    std::string author;
    std::string description;
    bool installed = false;
};

struct ArchiveManifestSummary {
    bool valid = false;
    int format_version = 0;
    std::string created_at;
    bool has_app_settings = false;
    std::vector<std::string> mod_ids;
};

enum class InstallStatus {
    NotFound,
    LegacyV1,          // windhawk.exe found (1.x), no windhawk-cli.exe
    IncompleteNoIni,   // windhawk-cli.exe found, windhawk.ini missing
    IncompleteNoCore,  // windhawk-cli.exe found, windhawk-core.dll missing (may still run if mock)
    ReadyV2            // windhawk-cli.exe + windhawk.ini present and version >= 2.0
};

struct WindhawkInstall {
    InstallStatus status = InstallStatus::NotFound;
    std::string root_dir;        // Directory containing windhawk.ini
    std::string cli_path;        // Full path to windhawk-cli.exe
    std::string exe_path;        // Full path to windhawk.exe (if present)
    std::string core_dll_path;   // Full path to windhawk-core.dll (if present)
    std::string discovery_source;// e.g. "cli-arg", "env:WINDHAWK_UI_PATH", "registry:Uninstall", "default:ProgramFiles", "PATH", "browse"
    text::SemVer version;
    std::string raw_version_output;
    bool has_windhawk_ini = false;
    bool has_core_dll = false;
    bool has_compiler = false;
    bool portable = false;
    bool is_mock_cli = false;
    std::string app_data_path;
    std::string registry_key;
    std::string warning_note;

    bool can_run_cli() const {
        return !cli_path.empty() && has_windhawk_ini &&
               (status == InstallStatus::ReadyV2 || (status == InstallStatus::IncompleteNoCore && is_mock_cli));
    }
    bool writes_require_admin() const {
        return !portable;
    }
};

// Parse `--json` envelope emitted on stdout by windhawk-cli.exe
EnvelopeResult parse_cli_envelope(const std::string& stdout_utf8);

// Parse `mod list --json` data into map keyed by mod ID
bool parse_mod_list_data(const json::Value& data, std::map<std::string, InstalledModState>& out_mods);

// Parse `repo list --json` data into map keyed by mod ID
bool parse_repo_list_data(const json::Value& data, std::map<std::string, RepoModSummary>& out_repo);

// Parse `data inspect --json` data
ArchiveManifestSummary parse_data_inspect_data(const json::Value& data);

// Localized human-readable description & recovery hint for CLI exit codes / errors
std::string explain_exit_code(int exit_code, const CliErrorInfo* err, i18n::Lang lang);

// Canonical argument vector builders (never invoke shell; passed directly to CreateProcessW)
std::vector<std::string> build_args_version(const std::string& cli_path);
std::vector<std::string> build_args_mod_list(const std::string& cli_path, const std::string& app_root);
std::vector<std::string> build_args_mod_install(const std::string& cli_path, const std::string& app_root,
                                                const std::string& mod_id, bool disabled,
                                                bool no_precompiled, bool replace_family);
std::vector<std::string> build_args_mod_update(const std::string& cli_path, const std::string& app_root,
                                               const std::string& mod_id, bool disabled,
                                               bool no_precompiled);
std::vector<std::string> build_args_mod_enable(const std::string& cli_path, const std::string& app_root,
                                               const std::string& mod_id);
std::vector<std::string> build_args_mod_disable(const std::string& cli_path, const std::string& app_root,
                                                const std::string& mod_id);
std::vector<std::string> build_args_mod_remove(const std::string& cli_path, const std::string& app_root,
                                               const std::string& mod_id, bool confirmed_yes);
std::vector<std::string> build_args_repo_list(const std::string& cli_path, const std::string& app_root,
                                              bool with_installed);
std::vector<std::string> build_args_data_export(const std::string& cli_path, const std::string& app_root,
                                                const std::string& out_path, bool force_overwrite);
std::vector<std::string> build_args_data_inspect(const std::string& cli_path, const std::string& archive_path);
std::vector<std::string> build_args_data_import(const std::string& cli_path, const std::string& app_root,
                                                const std::string& archive_path, bool overwrite_conflicts,
                                                bool confirm_restart, bool confirmed_yes);

} // namespace cpl::cli
