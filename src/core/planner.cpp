#include "planner.h"
#include "text_util.h"

#include <sstream>

namespace cpl::planner {

ActionPlan build_install_plan(
    const std::string& cli_path,
    const std::string& app_root,
    const std::vector<std::string>& ordered_selected_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    const InstallOptions& opts,
    i18n::Lang lang) {

    const bool it = (lang == i18n::Lang::IT);
    ActionPlan plan;

    if (opts.create_backup_first && !opts.backup_out_path.empty()) {
        PlannedStep bs;
        bs.kind = StepKind::BackupExport;
        bs.reason = it ? ("Backup configurazione Windhawk -> " + opts.backup_out_path)
                       : ("Backup Windhawk configuration -> " + opts.backup_out_path);
        bs.argv = cli::build_args_data_export(cli_path, app_root, opts.backup_out_path, opts.backup_force_overwrite);
        plan.steps.push_back(std::move(bs));
        plan.has_backup = true;
    }

    for (const auto& id : ordered_selected_ids) {
        if (!text::is_valid_mod_id(id)) {
            continue; // defensive guard against malformed mod IDs
        }
        auto it_inst = installed_mods.find(id);
        std::string ext_id = "external@" + id;
        bool has_ext = (installed_mods.find(ext_id) != installed_mods.end());

        if (it_inst != installed_mods.end()) {
            plan.has_existing_conflicts = true;
            const auto& st = it_inst->second;
            if (opts.update_if_available && st.update_available) {
                PlannedStep s;
                s.kind = StepKind::Update;
                s.mod_id = id;
                s.mutates_existing_config = true;
                s.reason = it ? ("Aggiorna da v" + st.version + " (impostazioni migrate da Windhawk)")
                              : ("Update from v" + st.version + " (settings migrated by Windhawk)");
                s.argv = cli::build_args_mod_update(cli_path, app_root, id, opts.install_disabled, opts.no_precompiled);
                plan.steps.push_back(std::move(s));
                ++plan.update_count;
            } else if (opts.allow_reinstall_existing) {
                PlannedStep s;
                s.kind = StepKind::Reinstall;
                s.mod_id = id;
                s.mutates_existing_config = true;
                s.reason = it ? ("Reinstalla v" + st.version + " (confermato; impostazioni migrate)")
                              : ("Reinstall v" + st.version + " (confirmed; settings migrated)");
                s.argv = cli::build_args_mod_install(cli_path, app_root, id, opts.install_disabled, opts.no_precompiled, false);
                plan.steps.push_back(std::move(s));
                ++plan.reinstall_count;
            } else {
                PlannedStep s;
                s.kind = StepKind::SkipExisting;
                s.mod_id = id;
                s.reason = it ? ("Già installata (v" + st.version + ") — saltata per proteggere la configurazione esistente")
                              : ("Already installed (v" + st.version + ") — skipped to protect existing configuration");
                plan.steps.push_back(std::move(s));
                ++plan.skip_count;
            }
        } else if (has_ext) {
            plan.has_existing_conflicts = true;
            if (opts.allow_replace_external) {
                PlannedStep s;
                s.kind = StepKind::Install;
                s.mod_id = id;
                s.mutates_existing_config = true;
                s.reason = it ? ("Sostituisce " + ext_id + " con --replace (mantiene impostazioni e file)")
                              : ("Replaces " + ext_id + " via --replace (keeps settings and stored files)");
                s.argv = cli::build_args_mod_install(cli_path, app_root, id, opts.install_disabled, opts.no_precompiled, true);
                plan.steps.push_back(std::move(s));
                ++plan.install_count;
            } else {
                PlannedStep s;
                s.kind = StepKind::SkipExisting;
                s.mod_id = id;
                s.reason = it ? ("Presente " + ext_id + " — saltata finché non confermi la sostituzione (--replace)")
                              : (ext_id + " is installed — skipped until replacement (--replace) is confirmed");
                plan.steps.push_back(std::move(s));
                ++plan.skip_count;
            }
        } else {
            PlannedStep s;
            s.kind = StepKind::Install;
            s.mod_id = id;
            s.reason = opts.install_disabled
                ? (it ? "Nuova installazione (disattivata)" : "Fresh install (disabled)")
                : (it ? "Nuova installazione (attiva)" : "Fresh install (enabled)");
            s.argv = cli::build_args_mod_install(cli_path, app_root, id, opts.install_disabled, opts.no_precompiled, false);
            plan.steps.push_back(std::move(s));
            ++plan.install_count;
        }
    }

    // If backup is the ONLY step (nothing to install/update/reinstall), drop unnecessary backup
    if (plan.has_backup && plan.install_count == 0 && plan.update_count == 0 && plan.reinstall_count == 0) {
        plan.steps.erase(plan.steps.begin());
        plan.has_backup = false;
    }

    return plan;
}

ActionPlan build_lifecycle_plan(
    const std::string& cli_path,
    const std::string& app_root,
    StepKind op,
    const std::vector<std::string>& ordered_target_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    bool create_backup_first,
    const std::string& backup_out_path,
    bool confirmed_remove_yes,
    i18n::Lang lang) {

    const bool it = (lang == i18n::Lang::IT);
    ActionPlan plan;

    if (op == StepKind::Remove && create_backup_first && !backup_out_path.empty()) {
        PlannedStep bs;
        bs.kind = StepKind::BackupExport;
        bs.reason = it ? ("Backup pre-rimozione -> " + backup_out_path)
                       : ("Pre-removal backup -> " + backup_out_path);
        bs.argv = cli::build_args_data_export(cli_path, app_root, backup_out_path, false);
        plan.steps.push_back(std::move(bs));
        plan.has_backup = true;
    }

    for (const auto& id : ordered_target_ids) {
        if (!text::is_valid_mod_id(id)) continue;
        auto it_inst = installed_mods.find(id);
        if (it_inst == installed_mods.end()) {
            PlannedStep s;
            s.kind = StepKind::SkipExisting;
            s.mod_id = id;
            s.reason = it ? "Non installata — saltata" : "Not installed — skipped";
            plan.steps.push_back(std::move(s));
            ++plan.skip_count;
            continue;
        }
        const auto& st = it_inst->second;
        if (op == StepKind::Enable) {
            if (st.enabled) {
                PlannedStep s{StepKind::SkipExisting, id, it ? "Già attiva" : "Already enabled", {}, false};
                plan.steps.push_back(std::move(s));
                ++plan.skip_count;
            } else {
                PlannedStep s;
                s.kind = StepKind::Enable;
                s.mod_id = id;
                s.reason = it ? "Attiva mod" : "Enable mod";
                s.argv = cli::build_args_mod_enable(cli_path, app_root, id);
                plan.steps.push_back(std::move(s));
                ++plan.enable_count;
            }
        } else if (op == StepKind::Disable) {
            if (!st.enabled && st.disabled_flag) {
                PlannedStep s{StepKind::SkipExisting, id, it ? "Già disattivata" : "Already disabled", {}, false};
                plan.steps.push_back(std::move(s));
                ++plan.skip_count;
            } else {
                PlannedStep s;
                s.kind = StepKind::Disable;
                s.mod_id = id;
                s.reason = it ? "Disattiva mod" : "Disable mod";
                s.argv = cli::build_args_mod_disable(cli_path, app_root, id);
                plan.steps.push_back(std::move(s));
                ++plan.disable_count;
            }
        } else if (op == StepKind::Remove) {
            PlannedStep s;
            s.kind = StepKind::Remove;
            s.mod_id = id;
            s.mutates_existing_config = true;
            s.reason = it ? "Rimuove configurazione, sorgente, DLL e voce profilo"
                          : "Removes config, source, DLLs, and profile entry";
            s.argv = cli::build_args_mod_remove(cli_path, app_root, id, confirmed_remove_yes);
            plan.steps.push_back(std::move(s));
            ++plan.remove_count;
        }
    }

    if (plan.has_backup && plan.remove_count == 0) {
        plan.steps.erase(plan.steps.begin());
        plan.has_backup = false;
    }

    return plan;
}

std::string render_plan_preview(const ActionPlan& plan, i18n::Lang lang) {
    const bool it = (lang == i18n::Lang::IT);
    std::ostringstream oss;
    int idx = 1;
    for (const auto& s : plan.steps) {
        if (s.kind == StepKind::SkipExisting) {
            oss << "[SKIP] " << s.mod_id << " — " << s.reason << "\r\n";
        } else {
            const char* tag = "RUN";
            switch (s.kind) {
                case StepKind::BackupExport: tag = "BACKUP"; break;
                case StepKind::Install:      tag = "INSTALL"; break;
                case StepKind::Update:       tag = "UPDATE"; break;
                case StepKind::Reinstall:    tag = "REINSTALL"; break;
                case StepKind::Enable:       tag = "ENABLE"; break;
                case StepKind::Disable:      tag = "DISABLE"; break;
                case StepKind::Remove:       tag = "REMOVE"; break;
                case StepKind::SkipExisting: tag = "SKIP"; break;
            }
            oss << idx++ << ". [" << tag << "] " << (s.mod_id.empty() ? (it ? "Dati Windhawk" : "Windhawk data") : s.mod_id)
                << " (" << s.reason << ")\r\n   "
                << text::build_win32_cmdline(s.argv) << "\r\n";
        }
    }
    return oss.str();
}

std::string generate_powershell_script(
    const std::string& cli_path,
    const std::string& app_root,
    bool portable_install,
    const std::vector<std::string>& mod_ids,
    const InstallOptions& opts,
    i18n::Lang lang) {

    const bool it = (lang == i18n::Lang::IT);
    std::string effective_cli = cli_path.empty() ? "C:\\Program Files\\Windhawk\\windhawk-cli.exe" : cli_path;
    std::string effective_root = app_root.empty() ? "C:\\Program Files\\Windhawk" : app_root;

    std::ostringstream oss;
    oss << "#Requires -Version 5.1\r\n";
    oss << "<#\r\n";
    if (it) {
        oss << ".SYNOPSIS\r\n"
            << "  Installa le mod Windhawk selezionate tramite la CLI ufficiale windhawk-cli.exe (Windhawk 2.0+).\r\n"
            << ".DESCRIPTION\r\n"
            << "  Generato da Windhawk Control Panel Restorer.\r\n"
            << "  Non modifica direttamente file di sistema né chiavi di registro.\r\n"
            << "  Di default SALTA le mod già installate per non sovrascrivere configurazioni esistenti.\r\n"
            << "  Usa -Reinstall per reinstallare mod già presenti o -SkipBackup per saltare l'esportazione iniziale.\r\n";
    } else {
        oss << ".SYNOPSIS\r\n"
            << "  Installs selected Windhawk mods via the official windhawk-cli.exe (Windhawk 2.0+).\r\n"
            << ".DESCRIPTION\r\n"
            << "  Generated by Windhawk Control Panel Restorer.\r\n"
            << "  Does not directly modify Windows system files or registry keys.\r\n"
            << "  Skips already-installed mods by default to preserve existing configurations.\r\n"
            << "  Pass -Reinstall to reinstall existing mods or -SkipBackup to skip the initial backup.\r\n";
    }
    oss << "#>\r\n"
        << "[CmdletBinding(SupportsShouldProcess)]\r\n"
        << "param(\r\n"
        << "    [string]$WindhawkCli = " << text::quote_powershell_literal(effective_cli) << ",\r\n"
        << "    [string]$AppRoot     = " << text::quote_powershell_literal(effective_root) << ",\r\n"
        << "    [switch]$Disabled    = " << (opts.install_disabled ? "$true" : "$false") << ",\r\n"
        << "    [switch]$NoPrecompiled = " << (opts.no_precompiled ? "$true" : "$false") << ",\r\n"
        << "    [switch]$UpdateExisting = " << (opts.update_if_available ? "$true" : "$false") << ",\r\n"
        << "    [switch]$Reinstall   = " << (opts.allow_reinstall_existing ? "$true" : "$false") << ",\r\n"
        << "    [switch]$SkipBackup\r\n"
        << ")\r\n\r\n"
        << "Set-StrictMode -Version Latest\r\n"
        << "$ErrorActionPreference = 'Stop'\r\n\r\n"
        << "if (-not (Test-Path -LiteralPath $WindhawkCli)) {\r\n"
        << "    Write-Error " << text::quote_powershell_literal(
               it ? "windhawk-cli.exe non trovato. Installa Windhawk 2.0 (pre-release) da https://github.com/ramensoftware/windhawk/releases"
                  : "windhawk-cli.exe not found. Install Windhawk 2.0 (pre-release) from https://github.com/ramensoftware/windhawk/releases")
        << "\r\n    exit 3\r\n}\r\n\r\n";

    if (!portable_install) {
        oss << "$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)\r\n"
            << "if (-not $isAdmin) {\r\n"
            << "    Write-Warning " << text::quote_powershell_literal(
                   it ? "Installazione standard rilevata: le operazioni di scrittura richiedono privilegi di amministratore (UAC)."
                      : "Standard install detected: write operations require Administrator privileges (UAC).")
            << "\r\n}\r\n\r\n";
    }

    oss << "$modIds = @(\r\n";
    for (const auto& id : mod_ids) {
        if (text::is_valid_mod_id(id)) {
            oss << "    " << text::quote_powershell_literal(id) << "\r\n";
        }
    }
    oss << ")\r\n\r\n";

    oss << "Write-Host ('Windhawk CLI: ' + (& $WindhawkCli --version)) -ForegroundColor Cyan\r\n\r\n"
        << "# Query installed mods via official --json contract (schemaVersion 1)\r\n"
        << "$listRaw = & $WindhawkCli --app-root $AppRoot --json mod list\r\n"
        << "if ($LASTEXITCODE -ne 0) { Write-Error \"mod list failed (exit $LASTEXITCODE): $listRaw\"; exit $LASTEXITCODE }\r\n"
        << "$listEnv = $listRaw | ConvertFrom-Json\r\n"
        << "$installed = @{}\r\n"
        << "foreach ($m in $listEnv.data.mods) { $installed[$m.id] = $m }\r\n\r\n"
        << "if (-not $SkipBackup -and $installed.Count -gt 0) {\r\n"
        << "    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'\r\n"
        << "    $backupFile = Join-Path $PSScriptRoot \"windhawk-backup-$stamp.json\"\r\n"
        << "    if ($PSCmdlet.ShouldProcess($backupFile, 'windhawk-cli data export')) {\r\n"
        << "        Write-Host \"[BACKUP] -> $backupFile\" -ForegroundColor Yellow\r\n"
        << "        & $WindhawkCli --app-root $AppRoot --json data export --out $backupFile | Out-Null\r\n"
        << "        if ($LASTEXITCODE -ne 0) { Write-Warning \"Backup failed (exit $LASTEXITCODE)\" }\r\n"
        << "    }\r\n"
        << "}\r\n\r\n"
        << "$ok = 0; $skipped = 0; $failed = 0\r\n"
        << "foreach ($id in $modIds) {\r\n"
        << "    $cliArgs = @('--app-root', $AppRoot, '--json', 'mod')\r\n"
        << "    if ($installed.ContainsKey($id)) {\r\n"
        << "        $cur = $installed[$id]\r\n"
        << "        if ($UpdateExisting -and $cur.updateAvailable) {\r\n"
        << "            $cliArgs += 'update'\r\n"
        << "        } elseif ($Reinstall) {\r\n"
        << "            $cliArgs += 'install'\r\n"
        << "        } else {\r\n"
        << "            Write-Host \"[SKIP] $id (v$($cur.version))\" -ForegroundColor DarkGray\r\n"
        << "            $skipped++; continue\r\n"
        << "        }\r\n"
        << "    } else {\r\n"
        << "        $cliArgs += 'install'\r\n"
        << "    }\r\n"
        << "    if ($Disabled) { $cliArgs += '--disabled' }\r\n"
        << "    if ($NoPrecompiled) { $cliArgs += '--no-precompiled' }\r\n"
        << "    $cliArgs += $id\r\n"
        << "    if (-not $PSCmdlet.ShouldProcess($id, \"windhawk-cli $($cliArgs -join ' ')\")) { continue }\r\n"
        << "    Write-Host \"[RUN] $id ...\" -ForegroundColor Cyan\r\n"
        << "    $out = & $WindhawkCli @cliArgs\r\n"
        << "    $code = $LASTEXITCODE\r\n"
        << "    if ($code -eq 0) {\r\n"
        << "        Write-Host \"  [OK] $id\" -ForegroundColor Green\r\n"
        << "        $ok++\r\n"
        << "    } else {\r\n"
        << "        Write-Host \"  [FAIL exit $code] $id : $out\" -ForegroundColor Red\r\n"
        << "        $failed++\r\n"
        << "    }\r\n"
        << "}\r\n\r\n"
        << "Write-Host \"`nSummary: OK=$ok  Skipped=$skipped  Failed=$failed\" -ForegroundColor White\r\n"
        << "if ($failed -gt 0) { exit 1 }\r\n";

    return oss.str();
}

std::string generate_batch_script(
    const std::string& cli_path,
    const std::string& app_root,
    bool portable_install,
    const std::vector<std::string>& mod_ids,
    const InstallOptions& opts,
    i18n::Lang lang) {

    const bool it = (lang == i18n::Lang::IT);
    std::string effective_cli = cli_path.empty() ? "C:\\Program Files\\Windhawk\\windhawk-cli.exe" : cli_path;
    std::string effective_root = app_root.empty() ? "C:\\Program Files\\Windhawk" : app_root;

    std::ostringstream oss;
    oss << "@echo off\r\n"
        << "setlocal EnableExtensions EnableDelayedExpansion\r\n"
        << "chcp 65001 >nul\r\n"
        << "REM Generated by Windhawk Control Panel Restorer (Windhawk 2.0 CLI)\r\n"
        << "REM " << (it ? "Usa solo windhawk-cli.exe ufficiale. Nessuna modifica diretta a file di sistema o registro."
                         : "Uses official windhawk-cli.exe only. No direct system file or registry changes.") << "\r\n\r\n"
        << "set \"WH_CLI=" << effective_cli << "\"\r\n"
        << "set \"WH_ROOT=" << effective_root << "\"\r\n\r\n"
        << "if not exist \"%WH_CLI%\" (\r\n"
        << "    echo [ERROR] " << (it ? "windhawk-cli.exe non trovato in: %WH_CLI%"
                                       : "windhawk-cli.exe not found at: %WH_CLI%") << "\r\n"
        << "    echo " << (it ? "Scarica Windhawk 2.0 (pre-release) da https://github.com/ramensoftware/windhawk/releases"
                              : "Download Windhawk 2.0 (pre-release) from https://github.com/ramensoftware/windhawk/releases") << "\r\n"
        << "    exit /b 3\r\n"
        << ")\r\n\r\n";

    if (!portable_install) {
        oss << "net session >nul 2>&1\r\n"
            << "if errorlevel 1 (\r\n"
            << "    echo [WARN] " << (it ? "Installazione standard: eseguire come Amministratore se compaiono errori di accesso negato."
                                          : "Standard install: run as Administrator if access denied errors occur.") << "\r\n"
            << ")\r\n\r\n";
    }

    oss << "\"%WH_CLI%\" --version\r\n"
        << "echo.\r\n"
        << "set \"FLAGS=\"\r\n";
    if (opts.install_disabled) oss << "set \"FLAGS=!FLAGS! --disabled\"\r\n";
    if (opts.no_precompiled)   oss << "set \"FLAGS=!FLAGS! --no-precompiled\"\r\n";
    oss << "\r\n"
        << "set /a OK=0\r\n"
        << "set /a SKIP=0\r\n"
        << "set /a FAIL=0\r\n\r\n";

    for (const auto& id : mod_ids) {
        if (!text::is_valid_mod_id(id)) continue;
        oss << "call :install_mod " << id << "\r\n";
    }

    oss << "\r\n"
        << "echo.\r\n"
        << "echo Summary: OK=!OK!  Skipped=!SKIP!  Failed=!FAIL!\r\n"
        << "if !FAIL! gtr 0 exit /b 1\r\n"
        << "exit /b 0\r\n\r\n"
        << ":install_mod\r\n"
        << "set \"MOD_ID=%~1\"\r\n";
    if (!opts.allow_reinstall_existing) {
        oss << "\"%WH_CLI%\" --app-root \"%WH_ROOT%\" mod config get \"%MOD_ID%\" version >nul 2>&1\r\n"
            << "if !errorlevel! equ 0 (\r\n"
            << "    echo [SKIP] %MOD_ID% ^(already installed^)\r\n"
            << "    set /a SKIP+=1\r\n"
            << "    exit /b 0\r\n"
            << ")\r\n";
    }
    oss << "echo [INSTALL] %MOD_ID%...\r\n"
        << "\"%WH_CLI%\" --app-root \"%WH_ROOT%\" mod install!FLAGS! \"%MOD_ID%\"\r\n"
        << "if errorlevel 1 (\r\n"
        << "    echo   [FAIL exit !errorlevel!] %MOD_ID%\r\n"
        << "    set /a FAIL+=1\r\n"
        << ") else (\r\n"
        << "    echo   [OK] %MOD_ID%\r\n"
        << "    set /a OK+=1\r\n"
        << ")\r\n"
        << "exit /b 0\r\n";

    return oss.str();
}

} // namespace cpl::planner
