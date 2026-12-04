#pragma once

#include "i18n.h"
#include <cstdint>
#include <string>
#include <vector>

namespace cpl::catalog {

enum class Category {
    ClassicApplet,    // Restores classic Control Panel applets/pages
    RedirectUnblock,  // Prevents redirect to Settings or redirects ms-settings:
    VisualExtra,      // Theme/UI companion effect
    OptionalShell     // Optional Windows 7 shell/flyout/UAC recreations
};

enum class ArchSupport {
    X64Only,          // x64 Intel/AMD only (ARM64 skipped / unsupported)
    X64AndArm64,      // 64-bit x64 and ARM64
    Any64             // No @architecture restriction in header (Windhawk 2.0 supports Win10+ 64-bit)
};

struct ModEntry {
    std::string id;
    std::string display_name;       // Official Windhawk name (EN)
    i18n::BiText short_title;       // Friendly localized subtitle/title
    std::string catalog_version;    // Verified snapshot version (2026-12-04)
    std::string author;
    std::string url;                // https://windhawk.net/mods/<id>
    Category category = Category::ClassicApplet;
    ArchSupport arch = ArchSupport::X64Only;
    std::string header_arch_tag;    // Exact @architecture value from .wh.cpp

    uint32_t min_win10_build = 10240; // Minimum Windows 10/11 build (10240=1507, 14393=1607, 16299=1709, 17134=1803, 22631=Win11 23H2)
    bool target_win11_23h2_only = false; // Specifically aimed at Win11 23H2+
    bool server_unsupported = false;     // Explicitly unsupported on Windows Server

    std::vector<std::string> target_processes; // Exact @include list
    bool requires_svchost = false;
    bool downloads_ms_symbols = false;
    bool no_crash_guard_legacy_bin = false;
    bool persistent_user_changes = false;
    bool cosmetic_only = false;
    bool preset_win10 = false;
    bool preset_win11 = false;
    bool preset_safe = false;

    std::string direct_launch_cmd;  // e.g. "shell:::{...}" or "control.exe /name ..."
    i18n::BiText compat_badge;      // Compact table label
    i18n::BiText tested_builds;     // Verified tested builds from README
    i18n::BiText summary;           // Short description
    i18n::BiText details;           // Rich description for details inspector
    i18n::BiText download_note;     // Details of first-run msdl.microsoft.com binaries
    i18n::BiText skins_settings_note;
    i18n::BiText special_caution;   // Specific caveat (svchost, UserChoice, no crash guard, cosmetic)

    bool optional_extra = false;              // Optional companion recreation (outside core 15 CPL list / presets)
    bool requires_consent_inclusion = false;  // Needs consent.exe in Windhawk process inclusion list
};

// Returns all 18 verified Windhawk mods (15 core Control Panel mods + 3 optional Win7 recreations).
const std::vector<ModEntry>& get_catalog();

// Counts core Control Panel mods (15) vs optional recreation mods (3).
size_t core_catalog_count();
size_t optional_catalog_count();

// Find mod by exact ID, or nullptr if not found.
const ModEntry* find_mod(const std::string& id);

const char* category_label(Category cat, i18n::Lang lang);
const char* arch_label(ArchSupport arch, i18n::Lang lang);

} // namespace cpl::catalog
