#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <functional>
#include <string>

namespace cpl::win {

using DownloadProgressCb = std::function<void(uint64_t bytes_received, uint64_t total_bytes)>;

struct HttpGetResult {
    bool ok = false;
    bool cancelled = false;
    DWORD status_code = 0;
    DWORD win32_error = 0;
    std::string body;
    std::string error_text;
};

struct DownloadFileResult {
    bool ok = false;
    bool cancelled = false;
    DWORD status_code = 0;
    DWORD win32_error = 0;
    uint64_t bytes_written = 0;
    std::string sha256_hex;
    std::string error_text;
};

enum class AuthenticodeStatus {
    ValidTrusted,
    Unsigned,
    UntrustedOrInvalid,
    CheckUnavailable
};

struct AuthenticodeResult {
    AuthenticodeStatus status = AuthenticodeStatus::CheckUnavailable;
    LONG trust_code = 0;
    std::string summary;
};

// HTTPS GET small payload (e.g. GitHub Releases API JSON) via WinHTTP.
// Rejects non-allowlisted hosts before connecting.
HttpGetResult https_get_string(
    const std::string& url,
    size_t max_bytes,
    HANDLE cancel_event);

// HTTPS download to a workspace/temp file, streaming SHA-256 via Windows CNG (BCrypt).
// Enforces HTTPS and official Windhawk GitHub host allowlist on URL and redirects.
// Writes to <dest>.part first and moves atomically only on complete transfer.
DownloadFileResult https_download_file(
    const std::string& url,
    const std::wstring& dest_path,
    HANDLE cancel_event,
    const DownloadProgressCb& on_progress);

// Compute lowercase SHA-256 hex of an existing file via Windows CNG (BCrypt).
bool compute_file_sha256(const std::wstring& file_path, std::string& out_hex, std::string& out_err);

// Probe Authenticode digital signature using WinVerifyTrust (dynamically loaded).
AuthenticodeResult verify_authenticode_signature(const std::wstring& file_path);

} // namespace cpl::win
