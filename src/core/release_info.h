#pragma once

#include "text_util.h"
#include <cstdint>
#include <string>

namespace cpl::release {

// Official repository allowlist constants
constexpr const char* kOfficialReleasesPage = "https://github.com/ramensoftware/windhawk/releases";
constexpr const char* kOfficialReleasesApi  = "https://api.github.com/repos/ramensoftware/windhawk/releases?per_page=15";
constexpr const char* kOfficialDownloadPrefix = "https://github.com/ramensoftware/windhawk/releases/download/";
constexpr const char* kOfficialWebsite = "https://windhawk.net/";
constexpr const char* kWinClassicThreadUrl = "https://winclassic.net/thread/3817/secure-restoration-control-applets-windows";

struct WindhawkReleaseAsset {
    std::string tag_name;
    std::string display_name;
    std::string published_at;
    bool prerelease = true;
    std::string html_url;
    std::string asset_name;
    std::string download_url;
    std::string sha256_hex; // lowercase 64 hex chars, empty if GitHub omits digest
    uint64_t size_bytes = 0;
    bool from_live_api = false;
};

// Verified fallback pinned to official GitHub release 2.0.0-beta.1 (published 2026-11-28)
WindhawkReleaseAsset pinned_windhawk_2_0_beta1(bool offline_installer = false);

// Strict URL validation: only allows HTTPS downloads directly from ramensoftware/windhawk releases.
bool is_official_download_url(const std::string& url);

// Parse GitHub /repos/ramensoftware/windhawk/releases JSON array and pick the highest valid 2.x release.
// Falls back to pinned 2.0.0-beta.1 if none passes validation.
bool select_latest_v2_release_from_api(const std::string& releases_json,
                                       bool prefer_offline,
                                       WindhawkReleaseAsset& out_asset,
                                       std::string& out_error);

} // namespace cpl::release
