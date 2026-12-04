#include "release_info.h"
#include "json_lite.h"

namespace cpl::release {

WindhawkReleaseAsset pinned_windhawk_2_0_beta1(bool offline_installer) {
    WindhawkReleaseAsset a;
    a.tag_name = "2.0.0-beta.1";
    a.display_name = "Windhawk 2.0 beta 1";
    a.published_at = "2026-11-28T20:54:11Z";
    a.prerelease = true;
    a.html_url = "https://github.com/ramensoftware/windhawk/releases/tag/2.0.0-beta.1";
    a.from_live_api = false;
    if (offline_installer) {
        a.asset_name = "windhawk_setup_offline.exe";
        a.download_url = "https://github.com/ramensoftware/windhawk/releases/download/2.0.0-beta.1/windhawk_setup_offline.exe";
        a.sha256_hex = "fd17e069bf60bba069b40b08801f9d1482f3538274d2de5097ee9af73ae03d83";
        a.size_bytes = 178779488ULL;
    } else {
        a.asset_name = "windhawk_setup.exe";
        a.download_url = "https://github.com/ramensoftware/windhawk/releases/download/2.0.0-beta.1/windhawk_setup.exe";
        a.sha256_hex = "c1b437e0a4684966aafa19a61f74994d069f72d602df273d7ebf7b6bc0fce4f4";
        a.size_bytes = 18638520ULL;
    }
    return a;
}

bool is_official_download_url(const std::string& url) {
    if (!text::starts_with(url, kOfficialDownloadPrefix)) return false;
    // Reject path traversal, whitespace, control chars, or query redirection tricks
    if (url.find("..") != std::string::npos) return false;
    for (unsigned char c : url) {
        if (c <= 0x20 || c == '"' || c == '\'' || c == '<' || c == '>' || c == '\\') return false;
    }
    return text::iequals_ascii(url.size() >= 4 ? url.substr(url.size() - 4) : "", ".exe");
}

bool select_latest_v2_release_from_api(const std::string& releases_json,
                                       bool prefer_offline,
                                       WindhawkReleaseAsset& out_asset,
                                       std::string& out_error) {
    auto pr = json::parse(releases_json);
    if (!pr.ok || !pr.value.is_array()) {
        out_error = pr.error.empty() ? "GitHub API response is not an array" : pr.error;
        return false;
    }

    const std::string wanted_name = prefer_offline ? "windhawk_setup_offline.exe" : "windhawk_setup.exe";
    bool found = false;
    text::SemVer best_ver;
    WindhawkReleaseAsset best;

    for (const auto& rel : pr.value.arr_val) {
        if (!rel.is_object()) continue;
        if (rel.get("draft") && rel.get("draft")->as_bool(false)) continue;
        std::string tag = rel.get("tag_name") ? rel.get("tag_name")->as_string() : "";
        auto sv = text::parse_semver(tag);
        if (!sv.valid || sv.major < 2) continue;

        const auto* assets = rel.get("assets");
        if (!assets || !assets->is_array()) continue;

        for (const auto& item : assets->arr_val) {
            if (!item.is_object()) continue;
            std::string name = item.get("name") ? item.get("name")->as_string() : "";
            if (!text::iequals_ascii(name, wanted_name)) continue;
            std::string dl = item.get("browser_download_url") ? item.get("browser_download_url")->as_string() : "";
            if (!is_official_download_url(dl)) continue;

            if (!found || sv.compare(best_ver) > 0) {
                found = true;
                best_ver = sv;
                best = WindhawkReleaseAsset{};
                best.tag_name = tag;
                best.display_name = rel.get("name") ? rel.get("name")->as_string(tag) : tag;
                best.published_at = rel.get("published_at") ? rel.get("published_at")->as_string() : "";
                best.prerelease = rel.get("prerelease") ? rel.get("prerelease")->as_bool(true) : true;
                best.html_url = rel.get("html_url") ? rel.get("html_url")->as_string(kOfficialReleasesPage) : kOfficialReleasesPage;
                best.asset_name = name;
                best.download_url = dl;
                best.size_bytes = item.get("size") ? static_cast<uint64_t>(item.get("size")->as_int(0)) : 0ULL;
                best.from_live_api = true;
                if (const auto* dig = item.get("digest"); dig && dig->is_string()) {
                    std::string norm;
                    if (text::normalize_sha256(dig->str_val, norm)) {
                        best.sha256_hex = norm;
                    }
                }
                // Fill pinned hash if this matches our verified 2.0.0-beta.1 release
                if (best.sha256_hex.empty() && tag == "2.0.0-beta.1") {
                    best.sha256_hex = pinned_windhawk_2_0_beta1(prefer_offline).sha256_hex;
                }
            }
        }
    }

    if (!found) {
        out_error = "No official Windhawk 2.x release asset found in API response";
        return false;
    }
    out_asset = std::move(best);
    return true;
}

} // namespace cpl::release
