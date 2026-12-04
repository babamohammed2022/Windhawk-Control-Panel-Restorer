// Cross-platform unit test suite for Windhawk Control Panel Restorer core modules.
// Compiles & runs both natively on Linux (g++) and on Windows/Wine (MinGW/MSVC).

#include "../src/core/conflict_engine.h"
#include "../src/core/json_lite.h"
#include "../src/core/mod_catalog.h"
#include "../src/core/planner.h"
#include "../src/core/release_info.h"
#include "../src/core/text_util.h"
#include "../src/core/windhawk_cli_model.h"
#include "../src/core/windhawk_ini.h"

#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace {

int g_pass = 0;
int g_fail = 0;

void check(bool cond, const char* expr, const char* file, int line) {
    if (cond) {
        ++g_pass;
    } else {
        ++g_fail;
        std::cerr << "[FAIL] " << file << ":" << line << " — " << expr << "\n";
    }
}

#define EXPECT(expr) check((expr), #expr, __FILE__, __LINE__)

void test_catalog_completeness() {
    const auto& cat = cpl::catalog::get_catalog();
    EXPECT(cat.size() == 19);
    EXPECT(cpl::catalog::core_catalog_count() == 16);
    EXPECT(cpl::catalog::optional_catalog_count() == 3);

    const std::vector<std::string> expected_ids = {
        "win7-legacy-applet-restorer",
        "win7-display-control-panel-restorer",
        "performance-info-tools-restorer",
        "windows-update-control-panel-restorer",
        "win7-intl-control-panel-restorer",
        "win7-user-account-page-restorer",
        "win11-home-group-restorer",
        "win8-family-safety-applet-restorer",
        "language-applet-restorer",
        "win81-location-settings-restorer",
        "win7-biometric-devices-restorer",
        "win7-default-programs-applet-restorer",
        "classic-taskbar-properties",
        "control-panel-revival",
        "win7-please-wait-restorer",
        "settings-to-control-panel",
        // 3 optional Windows 7 shell/flyout/UAC recreations
        "win7-network-flyout-recreation",
        "win7-action-center-recreation",
        "win7-uac-recreation"
    };

    std::set<std::string> seen;
    int sym_dl = 0, svchost = 0;
    for (const auto& id : expected_ids) {
        const auto* m = cpl::catalog::find_mod(id);
        EXPECT(m != nullptr);
        if (!m) continue;
        EXPECT(seen.insert(m->id).second);
        EXPECT(cpl::text::is_valid_mod_id(m->id));
        EXPECT(m->url == "https://windhawk.net/mods/" + id);
        EXPECT(m->summary.it != nullptr && m->summary.it[0] != '\0');
        EXPECT(m->summary.en != nullptr && m->summary.en[0] != '\0');
        EXPECT(m->details.it != nullptr && m->details.it[0] != '\0');
        EXPECT(m->details.en != nullptr && m->details.en[0] != '\0');
        EXPECT(!m->target_processes.empty());
        if (m->downloads_ms_symbols) ++sym_dl;
        if (m->requires_svchost) ++svchost;
    }
    EXPECT(sym_dl == 11);
    EXPECT(svchost == 2);

    // Spot-check verified mod attributes
    const auto* intl = cpl::catalog::find_mod("win7-intl-control-panel-restorer");
    EXPECT(intl && intl->server_unsupported && intl->no_crash_guard_legacy_bin);
    const auto* hg = cpl::catalog::find_mod("win11-home-group-restorer");
    EXPECT(hg && hg->cosmetic_only);
    const auto* dp = cpl::catalog::find_mod("win7-default-programs-applet-restorer");
    EXPECT(dp && dp->persistent_user_changes);
    const auto* loc = cpl::catalog::find_mod("win81-location-settings-restorer");
    EXPECT(loc && loc->persistent_user_changes);
    const auto* tb = cpl::catalog::find_mod("classic-taskbar-properties");
    EXPECT(tb && !tb->optional_extra && tb->preset_safe && !tb->downloads_ms_symbols);
    EXPECT(tb && tb->category == cpl::catalog::Category::ClassicApplet);
    EXPECT(tb && tb->arch == cpl::catalog::ArchSupport::Any64);
    EXPECT(tb && tb->direct_launch_cmd == "ms-settings:taskbar");

    // Spot-check the 3 optional Windows 7 recreation mods
    const auto* net_fly = cpl::catalog::find_mod("win7-network-flyout-recreation");
    EXPECT(net_fly && net_fly->optional_extra && !net_fly->preset_safe && !net_fly->downloads_ms_symbols);
    EXPECT(net_fly && net_fly->category == cpl::catalog::Category::OptionalShell);
    EXPECT(net_fly && net_fly->arch == cpl::catalog::ArchSupport::Any64);

    const auto* act_ctr = cpl::catalog::find_mod("win7-action-center-recreation");
    EXPECT(act_ctr && act_ctr->optional_extra && !act_ctr->preset_safe && !act_ctr->downloads_ms_symbols);
    EXPECT(act_ctr && act_ctr->category == cpl::catalog::Category::OptionalShell);
    EXPECT(act_ctr && act_ctr->arch == cpl::catalog::ArchSupport::X64Only);

    const auto* uac_rec = cpl::catalog::find_mod("win7-uac-recreation");
    EXPECT(uac_rec && uac_rec->optional_extra && uac_rec->requires_consent_inclusion && !uac_rec->preset_safe);
    EXPECT(uac_rec && !uac_rec->downloads_ms_symbols && uac_rec->arch == cpl::catalog::ArchSupport::X64Only);
}

void test_json_and_envelope() {
    std::string raw = R"({"schemaVersion":1,"success":true,"data":{"mods":[
        {"id":"control-panel-revival","version":"1.0","name":"Control Panel Revival","author":"test","enabled":true,"updateAvailable":false,"config":{"disabled":false}},
        {"id":"win7-legacy-applet-restorer","version":"1.0.0","enabled":false,"updateAvailable":true,"config":{"disabled":true,"nuked":"crash"}}
    ]}})";
    auto env = cpl::cli::parse_cli_envelope(raw);
    EXPECT(env.parsed && env.success && env.schema_version == 1);

    std::map<std::string, cpl::cli::InstalledModState> mods;
    EXPECT(cpl::cli::parse_mod_list_data(env.data, mods));
    EXPECT(mods.size() == 2);
    EXPECT(mods["control-panel-revival"].enabled == true);
    EXPECT(mods["win7-legacy-applet-restorer"].enabled == false);
    EXPECT(mods["win7-legacy-applet-restorer"].disabled_flag == true);
    EXPECT(mods["win7-legacy-applet-restorer"].update_available == true);
    EXPECT(mods["win7-legacy-applet-restorer"].is_nuked());

    // Error envelope with osError: 5 -> triggers UAC detection
    std::string err_raw = R"({"schemaVersion":1,"success":false,"error":{"code":"REGISTRY_FAILED","message":"Access is denied","details":{"osError":5}}})";
    auto e2 = cpl::cli::parse_cli_envelope(err_raw);
    EXPECT(e2.parsed && !e2.success);
    EXPECT(e2.error.code == "REGISTRY_FAILED");
    EXPECT(e2.error.needs_elevation());

    // Malformed JSON fails safely
    auto e3 = cpl::cli::parse_cli_envelope("{not valid json");
    EXPECT(!e3.parsed);

    // Envelope preceded by stray noise line
    std::string noisy = "warn: something\n" + err_raw + "\n";
    auto e4 = cpl::cli::parse_cli_envelope(noisy);
    EXPECT(e4.parsed && e4.error.needs_elevation());
}

void test_windhawk_ini_parsing() {
    // 1. UTF-8 standard (Portable=0)
    std::string utf8_std = "[Storage]\r\nPortable=0\r\nAppDataPath=%ProgramData%\\Windhawk\r\nRegistryKey=HKLM\\SOFTWARE\\Windhawk\r\n";
    std::vector<uint8_t> b1(utf8_std.begin(), utf8_std.end());
    auto p1 = cpl::ini::parse_windhawk_ini_bytes(b1);
    EXPECT(!p1.portable);
    EXPECT(p1.registry_key == "HKLM\\SOFTWARE\\Windhawk");

    // 2. UTF-16LE with BOM (Portable=1 trailing comment parity with windhawk_ini.rs leading-int)
    std::string ascii_port = "[Storage]\r\nPortable=1 ; enabled\r\nAppDataPath=Data\r\nCompilerPath=Compiler\r\n";
    std::vector<uint8_t> b2 = {0xFF, 0xFE};
    for (unsigned char c : ascii_port) {
        b2.push_back(c);
        b2.push_back(0x00);
    }
    auto p2 = cpl::ini::parse_windhawk_ini_bytes(b2);
    EXPECT(p2.portable);
    EXPECT(p2.app_data_path == "Data");
    EXPECT(p2.compiler_path == "Compiler");

    // 3. Leading zero non-portable ("0abc" -> 0)
    std::string utf8_z = "[Storage]\nPortable=0abc\n";
    std::vector<uint8_t> b3(utf8_z.begin(), utf8_z.end());
    EXPECT(!cpl::ini::parse_windhawk_ini_bytes(b3).portable);
}

void test_text_quoting_and_semver() {
    auto v1 = cpl::text::parse_semver("windhawk-cli 2.0.0-beta.1");
    auto v2 = cpl::text::parse_semver("2.0.0");
    auto v0 = cpl::text::parse_semver("1.7.3");
    EXPECT(v1.valid && v1.major == 2 && v1.minor == 0 && v1.patch == 0 && v1.prerelease == "beta.1");
    EXPECT(v2.valid && v2.prerelease.empty());
    EXPECT(v0.compare(v1) < 0);
    EXPECT(v1.compare(v2) < 0); // pre-release < stable release of same triple

    EXPECT(cpl::text::quote_win32_arg("simple") == "simple");
    EXPECT(cpl::text::quote_win32_arg("C:\\Program Files\\Windhawk\\windhawk-cli.exe") ==
           "\"C:\\Program Files\\Windhawk\\windhawk-cli.exe\"");
    EXPECT(cpl::text::quote_win32_arg("C:\\Path With Space\\") ==
           "\"C:\\Path With Space\\\\\"");

    EXPECT(cpl::text::is_valid_mod_id("win7-legacy-applet-restorer"));
    EXPECT(!cpl::text::is_valid_mod_id("bad;id"));
    EXPECT(!cpl::text::is_valid_mod_id("../escape"));
    EXPECT(!cpl::text::is_valid_mod_id(""));

    std::string norm_sha;
    EXPECT(cpl::text::normalize_sha256("sha256:C1B437E0A4684966AAFA19A61F74994D069F72D602DF273D7EBF7B6BC0FCE4F4", norm_sha));
    EXPECT(norm_sha == "c1b437e0a4684966aafa19a61f74994d069f72d602df273d7ebf7b6bc0fce4f4");
    EXPECT(!cpl::text::normalize_sha256("short", norm_sha));
}

void test_release_allowlist_and_selector() {
    auto pin_on = cpl::release::pinned_windhawk_2_0_beta1(false);
    auto pin_off = cpl::release::pinned_windhawk_2_0_beta1(true);
    EXPECT(pin_on.tag_name == "2.0.0-beta.1" && pin_on.prerelease);
    EXPECT(pin_on.size_bytes == 18638520);
    EXPECT(pin_off.size_bytes == 178779488);
    EXPECT(cpl::release::is_official_download_url(pin_on.download_url));
    EXPECT(cpl::release::is_official_download_url(pin_off.download_url));

    // Reject untrusted / spoofed URLs
    EXPECT(!cpl::release::is_official_download_url("http://github.com/ramensoftware/windhawk/releases/download/2.0.0/windhawk_setup.exe"));
    EXPECT(!cpl::release::is_official_download_url("https://github.com/evil/windhawk/releases/download/2.0.0/windhawk_setup.exe"));
    EXPECT(!cpl::release::is_official_download_url("https://github.com/ramensoftware/windhawk/releases/download/../../evil.exe"));
    EXPECT(!cpl::release::is_official_download_url("https://example.com/windhawk_setup.exe"));

    // Select highest valid 2.x release from mock GitHub API response
    std::string api_json = R"([
        {"tag_name":"v1.7.3","prerelease":false,"draft":false,"published_at":"2026-09-01T00:00:00Z",
         "html_url":"https://github.com/ramensoftware/windhawk/releases/tag/v1.7.3",
         "assets":[{"name":"windhawk_setup.exe","size":100,"browser_download_url":"https://github.com/ramensoftware/windhawk/releases/download/v1.7.3/windhawk_setup.exe"}]},
        {"tag_name":"2.0.0-beta.2","prerelease":true,"draft":false,"published_at":"2026-12-02T00:00:00Z",
         "html_url":"https://github.com/ramensoftware/windhawk/releases/tag/2.0.0-beta.2",
         "assets":[{"name":"windhawk_setup.exe","size":19000000,"digest":"sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                    "browser_download_url":"https://github.com/ramensoftware/windhawk/releases/download/2.0.0-beta.2/windhawk_setup.exe"}]},
        {"tag_name":"2.0.0-beta.1","prerelease":true,"draft":false,"published_at":"2026-11-28T20:54:11Z",
         "html_url":"https://github.com/ramensoftware/windhawk/releases/tag/2.0.0-beta.1",
         "assets":[{"name":"windhawk_setup.exe","size":18638520,
                    "browser_download_url":"https://github.com/ramensoftware/windhawk/releases/download/2.0.0-beta.1/windhawk_setup.exe"}]}
    ])";
    cpl::release::WindhawkReleaseAsset picked;
    std::string err;
    EXPECT(cpl::release::select_latest_v2_release_from_api(api_json, false, picked, err));
    EXPECT(picked.tag_name == "2.0.0-beta.2");
    EXPECT(picked.from_live_api);
    EXPECT(picked.sha256_hex == "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
}

void test_conflict_engine() {
    cpl::conflicts::HostEnvironment host_w11;
    host_w11.major = 10; host_w11.minor = 0; host_w11.build = 26100;
    host_w11.arch = cpl::conflicts::HostArch::X64;

    // 1. Hard conflict with external restore-classic-cpls
    std::map<std::string, cpl::cli::InstalledModState> inst;
    cpl::cli::InstalledModState rcc;
    rcc.id = "restore-classic-cpls"; rcc.enabled = true; rcc.version = "1.0";
    inst[rcc.id] = rcc;

    auto rep1 = cpl::conflicts::analyze_selection({"win7-legacy-applet-restorer"}, inst, host_w11, cpl::i18n::Lang::IT);
    EXPECT(rep1.error_count >= 1);

    // 2. Pairwise overlap + Win11 23H2+ companion recommendation
    inst.clear();
    auto rep2 = cpl::conflicts::analyze_selection(
        {"win7-default-programs-applet-restorer", "win7-display-control-panel-restorer", "settings-to-control-panel"},
        inst, host_w11, cpl::i18n::Lang::EN);
    EXPECT(rep2.warning_count >= 1);
    bool found_companion = false;
    for (const auto& d : rep2.items) {
        if (d.suggested_add_mod_id == "control-panel-revival") found_companion = true;
    }
    EXPECT(found_companion);

    // 2b. Taskbar redirect info note when pairing classic-taskbar-properties with settings-to-control-panel
    auto rep_tb = cpl::conflicts::analyze_selection(
        {"classic-taskbar-properties", "settings-to-control-panel"},
        inst, host_w11, cpl::i18n::Lang::IT);
    bool found_tb_note = false;
    for (const auto& d : rep_tb.items) {
        if (d.code == "OVERLAP_TASKBAR_SETTINGS") found_tb_note = true;
    }
    EXPECT(found_tb_note);

    // 3. ARM64 incompatibility on x64-only mod + Windows Server check on intl mod
    cpl::conflicts::HostEnvironment host_arm_srv = host_w11;
    host_arm_srv.arch = cpl::conflicts::HostArch::ARM64;
    host_arm_srv.is_server = true;
    auto rep3 = cpl::conflicts::analyze_selection({"win7-intl-control-panel-restorer"}, inst, host_arm_srv, cpl::i18n::Lang::IT);
    EXPECT(rep3.error_count >= 1);

    // 4. Optional mods: consent.exe inclusion warning for win7-uac-recreation + Win11 taskbar tips
    auto rep4 = cpl::conflicts::analyze_selection(
        {"win7-uac-recreation", "win7-network-flyout-recreation", "win7-action-center-recreation"},
        inst, host_w11, cpl::i18n::Lang::IT);
    EXPECT(rep4.error_count == 0);
    EXPECT(rep4.warning_count >= 1);
    bool found_consent = false;
    int win11_tb_tips = 0;
    for (const auto& d : rep4.items) {
        if (d.code == "REQUIRES_CONSENT_INCLUSION") found_consent = true;
        if (d.code == "WIN11_CLASSIC_TASKBAR_NOTE") ++win11_tb_tips;
    }
    EXPECT(found_consent);
    EXPECT(win11_tb_tips == 2);

    cpl::conflicts::Severity uac_sev = cpl::conflicts::Severity::Info;
    std::string uac_badge = cpl::conflicts::mod_warning_badge(
        *cpl::catalog::find_mod("win7-uac-recreation"), rep4, inst, cpl::i18n::Lang::IT, uac_sev);
    EXPECT(uac_sev == cpl::conflicts::Severity::Warning);
    EXPECT(uac_badge.find("consent.exe") != std::string::npos);

    // 5. Windows 8.1 / Server 2012 R2 / Windows 8 / Windows 7 compatibility checks & short labels
    cpl::conflicts::HostEnvironment host_w81;
    host_w81.major = 6; host_w81.minor = 3; host_w81.build = 9600;
    host_w81.arch = cpl::conflicts::HostArch::X64;
    EXPECT(host_w81.is_win81());
    EXPECT(!host_w81.is_win10_or_newer());
    EXPECT(!host_w81.is_win11());
    EXPECT(!host_w81.is_win11_23h2_or_newer());
    EXPECT(host_w81.short_os_label() == "Windows 8.1 · build 9600");

    cpl::conflicts::HostEnvironment host_srv2012r2 = host_w81;
    host_srv2012r2.is_server = true;
    EXPECT(host_srv2012r2.short_os_label() == "Win Server 2012 R2 · 9600");

    cpl::conflicts::HostEnvironment host_w8;
    host_w8.major = 6; host_w8.minor = 2; host_w8.build = 9200;
    EXPECT(host_w8.short_os_label() == "Windows 8 · build 9200");

    cpl::conflicts::HostEnvironment host_w7;
    host_w7.major = 6; host_w7.minor = 1; host_w7.build = 7601;
    EXPECT(host_w7.short_os_label() == "Windows 7 · build 7601");

    auto rep_w81 = cpl::conflicts::analyze_selection(
        {"performance-info-tools-restorer", "win7-legacy-applet-restorer", "win7-network-flyout-recreation"},
        inst, host_w81, cpl::i18n::Lang::IT);
    bool found_os_too_old = false;
    bool false_win11_note = false;
    for (const auto& d : rep_w81.items) {
        if (d.code == "OS_TOO_OLD") {
            found_os_too_old = true;
            EXPECT(d.severity == cpl::conflicts::Severity::Error);
            EXPECT(d.message.find("8.1") != std::string::npos);
            EXPECT(d.message.find("1.7.3") != std::string::npos);
        }
        if (d.code == "WIN11_CLASSIC_TASKBAR_NOTE" || d.code == "COMPANION_CONTROL_PANEL_REVIVAL" ||
            d.code == "BUILD_TOO_OLD" || d.code == "TARGET_WIN11_23H2") {
            false_win11_note = true;
        }
    }
    EXPECT(found_os_too_old);
    EXPECT(!false_win11_note);

    // Every catalog mod produces a clean warning badge on Windows 8.1 without crashing
    for (const auto& m : cpl::catalog::get_catalog()) {
        cpl::conflicts::Severity sv = cpl::conflicts::Severity::Info;
        std::string b = cpl::conflicts::mod_warning_badge(m, rep_w81, inst, cpl::i18n::Lang::EN, sv);
        EXPECT(!b.empty());
    }
}

void test_planner_non_overwrite_and_scripts() {
    std::map<std::string, cpl::cli::InstalledModState> inst;
    cpl::cli::InstalledModState existing;
    existing.id = "control-panel-revival"; existing.version = "1.0"; existing.enabled = true; existing.update_available = false;
    inst[existing.id] = existing;

    cpl::cli::InstalledModState updatable;
    updatable.id = "win7-please-wait-restorer"; updatable.version = "1.0"; updatable.enabled = true; updatable.update_available = true;
    inst[updatable.id] = updatable;

    // Default safe options: existing mod MUST be skipped!
    cpl::planner::InstallOptions opts;
    opts.create_backup_first = true;
    opts.backup_out_path = "C:\\backup.zip";
    opts.allow_reinstall_existing = false;
    opts.update_if_available = false;

    auto p_skip = cpl::planner::build_install_plan(
        "C:\\Program Files\\Windhawk\\windhawk-cli.exe",
        "C:\\Program Files\\Windhawk",
        {"control-panel-revival"},
        inst, opts, cpl::i18n::Lang::IT);
    EXPECT(p_skip.skip_count == 1);
    EXPECT(p_skip.executable_step_count() == 0); // Backup dropped when there are no mutations!

    // Mix of existing (skip) + updatable (update) + new (install)
    opts.update_if_available = true;
    auto p_mix = cpl::planner::build_install_plan(
        "C:\\Program Files\\Windhawk\\windhawk-cli.exe",
        "C:\\Program Files\\Windhawk",
        {"control-panel-revival", "win7-please-wait-restorer", "language-applet-restorer"},
        inst, opts, cpl::i18n::Lang::EN);
    EXPECT(p_mix.has_backup);
    EXPECT(p_mix.skip_count == 1);
    EXPECT(p_mix.update_count == 1);
    EXPECT(p_mix.install_count == 1);
    EXPECT(p_mix.executable_step_count() == 3); // backup + update + install

    // Explicit opt-in reinstall
    opts.allow_reinstall_existing = true;
    auto p_re = cpl::planner::build_install_plan(
        "windhawk-cli.exe", "C:\\Windhawk",
        {"control-panel-revival"}, inst, opts, cpl::i18n::Lang::IT);
    EXPECT(p_re.reinstall_count == 1);

    // Lifecycle remove requires confirmed_yes
    auto p_rm = cpl::planner::build_lifecycle_plan(
        "windhawk-cli.exe", "C:\\Windhawk",
        cpl::planner::StepKind::Remove, {"control-panel-revival"}, inst,
        false, "", true, cpl::i18n::Lang::IT);
    EXPECT(p_rm.remove_count == 1);
    bool saw_yes = false;
    for (const auto& a : p_rm.steps[0].argv) if (a == "--yes") saw_yes = true;
    EXPECT(saw_yes);

    // Generated PowerShell & Batch scripts contain official CLI flags and non-overwrite guard
    opts.allow_reinstall_existing = false;
    std::string ps1 = cpl::planner::generate_powershell_script(
        "C:\\Program Files\\Windhawk\\windhawk-cli.exe", "C:\\Program Files\\Windhawk",
        false, {"control-panel-revival", "language-applet-restorer"}, opts, cpl::i18n::Lang::IT);
    EXPECT(ps1.find("windhawk-cli.exe") != std::string::npos);
    EXPECT(ps1.find("control-panel-revival") != std::string::npos);
    EXPECT(ps1.find("$cliArgs += 'install'") != std::string::npos);
    EXPECT(ps1.find("data export") != std::string::npos);

    std::string cmd = cpl::planner::generate_batch_script(
        "C:\\Program Files\\Windhawk\\windhawk-cli.exe", "C:\\Program Files\\Windhawk",
        false, {"control-panel-revival"}, opts, cpl::i18n::Lang::EN);
    EXPECT(cmd.find("mod config get") != std::string::npos);
    EXPECT(cmd.find("chcp 65001") != std::string::npos);
}

} // namespace

int main() {
    test_catalog_completeness();
    test_json_and_envelope();
    test_windhawk_ini_parsing();
    test_text_quoting_and_semver();
    test_release_allowlist_and_selector();
    test_conflict_engine();
    test_planner_non_overwrite_and_scripts();

    std::cout << "Core unit tests: " << g_pass << " passed, " << g_fail << " failed.\n";
    return g_fail == 0 ? 0 : 1;
}
