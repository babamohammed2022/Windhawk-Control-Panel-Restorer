#include "downloader.h"
#include "seh_guard.h"
#include "../core/release_info.h"
#include "../core/text_util.h"

#include <winhttp.h>
#include <bcrypt.h>
#include <softpub.h>
#include <wincrypt.h>

#include <cstdio>
#include <vector>

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 0x00000800
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif

namespace cpl::win {

namespace {

bool is_cancelled(HANDLE cancel_event) {
    return cancel_event != nullptr && WaitForSingleObject(cancel_event, 0) == WAIT_OBJECT_0;
}

std::string bytes_to_hex_lower(const uint8_t* data, size_t len) {
    static const char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out.push_back(kHex[(data[i] >> 4) & 0xF]);
        out.push_back(kHex[data[i] & 0xF]);
    }
    return out;
}

struct ParsedUrl {
    bool ok = false;
    std::wstring host;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    std::wstring path_and_query;
};

ParsedUrl crack_https_url(const std::string& url) {
    ParsedUrl p;
    std::wstring wurl = text::utf8_to_wide(url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host_buf[512] = {};
    wchar_t path_buf[2048] = {};
    wchar_t extra_buf[2048] = {};
    uc.lpszHostName = host_buf;
    uc.dwHostNameLength = 512;
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra_buf;
    uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &uc)) {
        return p;
    }
    if (uc.nScheme != INTERNET_SCHEME_HTTPS) return p;
    p.host = std::wstring(uc.lpszHostName, uc.dwHostNameLength);
    p.port = uc.nPort;
    p.path_and_query = std::wstring(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0) {
        p.path_and_query.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    }
    if (p.path_and_query.empty()) p.path_and_query = L"/";
    p.ok = !p.host.empty();
    return p;
}

HINTERNET open_session() {
    const wchar_t* ua = L"WindhawkControlPanelRestorer/1.0 (Win32; WinHTTP)";
    HINTERNET s = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) {
        s = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (s) {
        WinHttpSetTimeouts(s, 10000, 15000, 30000, 30000);
        DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
        if (!WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof(tls))) {
            tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
            WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof(tls));
        }
    }
    return s;
}

bool is_allowed_api_or_release_url(const std::string& url) {
    if (release::is_official_download_url(url)) return true;
    auto lower = text::to_lower_ascii(url);
    return text::starts_with(lower, "https://api.github.com/repos/ramensoftware/windhawk/releases");
}

bool is_allowed_host_for_redirect(const std::string& url) {
    // Allow GitHub's official release asset CDN hosts during 302 redirects
    if (is_allowed_api_or_release_url(url)) return true;
    auto lower = text::to_lower_ascii(url);
    if (text::starts_with(lower, "https://objects.githubusercontent.com/") ||
        text::starts_with(lower, "https://release-assets.githubusercontent.com/") ||
        text::starts_with(lower, "https://github-releases.githubusercontent.com/")) {
        return true;
    }
    return false;
}

std::string query_header_location(HINTERNET req) {
    DWORD sz = 0;
    WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &sz, WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || sz == 0 || sz > 8192) return {};
    std::wstring buf(sz / sizeof(wchar_t), L'\0');
    if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, buf.data(), &sz, WINHTTP_NO_HEADER_INDEX)) {
        return {};
    }
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    return text::wide_to_utf8(buf);
}

struct Sha256Hasher {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::vector<uint8_t> hash_obj;
    bool valid = false;

    bool init() {
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return false;
        DWORD obj_len = 0, got = 0;
        if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&obj_len), sizeof(obj_len), &got, 0) < 0) {
            cleanup();
            return false;
        }
        hash_obj.resize(obj_len);
        if (BCryptCreateHash(alg, &hash, hash_obj.data(), obj_len, nullptr, 0, 0) < 0) {
            cleanup();
            return false;
        }
        valid = true;
        return true;
    }

    bool update(const uint8_t* data, size_t len) {
        if (!valid) return false;
        if (len == 0) return true;
        return BCryptHashData(hash, const_cast<PUCHAR>(data), static_cast<ULONG>(len), 0) >= 0;
    }

    bool finish(std::string& hex_out) {
        if (!valid) return false;
        uint8_t digest[32] = {};
        bool ok = BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0;
        cleanup();
        if (!ok) return false;
        hex_out = bytes_to_hex_lower(digest, sizeof(digest));
        return true;
    }

    void cleanup() {
        if (hash) { BCryptDestroyHash(hash); hash = nullptr; }
        if (alg) { BCryptCloseAlgorithmProvider(alg, 0); alg = nullptr; }
        valid = false;
    }

    ~Sha256Hasher() { cleanup(); }
};

std::string format_win32_err(DWORD code) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "Win32/WinHTTP error %lu (0x%08lX)",
                  static_cast<unsigned long>(code), static_cast<unsigned long>(code));
    return buf;
}

} // namespace

HttpGetResult https_get_string(
    const std::string& url,
    size_t max_bytes,
    HANDLE cancel_event) {

    HttpGetResult res;
    if (!is_allowed_api_or_release_url(url)) {
        res.error_text = "Blocked non-official URL: " + url;
        return res;
    }

    HINTERNET session = open_session();
    if (!session) {
        res.win32_error = GetLastError();
        res.error_text = "WinHttpOpen failed: " + format_win32_err(res.win32_error);
        return res;
    }

    std::string cur_url = url;
    for (int redir = 0; redir < 5; ++redir) {
        if (is_cancelled(cancel_event)) {
            res.cancelled = true;
            res.error_text = "Cancelled";
            break;
        }
        auto pu = crack_https_url(cur_url);
        if (!pu.ok) {
            res.error_text = "Invalid HTTPS URL";
            break;
        }
        HINTERNET conn = WinHttpConnect(session, pu.host.c_str(), pu.port, 0);
        if (!conn) {
            res.win32_error = GetLastError();
            res.error_text = "WinHttpConnect failed: " + format_win32_err(res.win32_error);
            break;
        }
        HINTERNET req = WinHttpOpenRequest(conn, L"GET", pu.path_and_query.c_str(),
                                           nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           WINHTTP_FLAG_SECURE);
        if (!req) {
            res.win32_error = GetLastError();
            res.error_text = "WinHttpOpenRequest failed: " + format_win32_err(res.win32_error);
            WinHttpCloseHandle(conn);
            break;
        }

        // Handle redirects manually so every target host passes the allowlist
        DWORD redir_policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &redir_policy, sizeof(redir_policy));

        const wchar_t* hdrs = L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
        BOOL ok = WinHttpSendRequest(req, hdrs, static_cast<DWORD>(-1),
                                     WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
               && WinHttpReceiveResponse(req, nullptr);
        if (!ok) {
            res.win32_error = GetLastError();
            res.error_text = "HTTPS request failed: " + format_win32_err(res.win32_error);
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            break;
        }

        DWORD status = 0, slen = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &slen, WINHTTP_NO_HEADER_INDEX);
        res.status_code = status;

        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            std::string loc = query_header_location(req);
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            if (!is_allowed_host_for_redirect(loc)) {
                res.error_text = "Blocked redirect to untrusted host: " + loc;
                break;
            }
            cur_url = loc;
            continue;
        }

        if (status != 200) {
            res.error_text = "HTTP " + std::to_string(status);
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            break;
        }

        char buf[8192];
        bool read_ok = true;
        for (;;) {
            if (is_cancelled(cancel_event)) {
                res.cancelled = true;
                res.error_text = "Cancelled";
                read_ok = false;
                break;
            }
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(req, &avail)) {
                res.win32_error = GetLastError();
                res.error_text = "Read failed: " + format_win32_err(res.win32_error);
                read_ok = false;
                break;
            }
            if (avail == 0) break;
            DWORD to_read = avail < sizeof(buf) ? avail : static_cast<DWORD>(sizeof(buf));
            DWORD got = 0;
            if (!WinHttpReadData(req, buf, to_read, &got)) {
                res.win32_error = GetLastError();
                res.error_text = "WinHttpReadData failed: " + format_win32_err(res.win32_error);
                read_ok = false;
                break;
            }
            if (got == 0) break;
            if (res.body.size() + got > max_bytes) {
                res.error_text = "Response exceeds maximum size limit";
                read_ok = false;
                break;
            }
            res.body.append(buf, got);
        }

        WinHttpCloseHandle(req);
        WinHttpCloseHandle(conn);
        res.ok = read_ok;
        break;
    }

    WinHttpCloseHandle(session);
    return res;
}

DownloadFileResult https_download_file(
    const std::string& url,
    const std::wstring& dest_path,
    HANDLE cancel_event,
    const DownloadProgressCb& on_progress) {

    DownloadFileResult res;
    if (!release::is_official_download_url(url)) {
        res.error_text = "Blocked non-official download URL: " + url;
        return res;
    }

    Sha256Hasher hasher;
    if (!hasher.init()) {
        res.error_text = "Failed to initialize Windows CNG SHA-256 provider";
        return res;
    }

    std::wstring part_path = dest_path + L".part";
    HINTERNET session = open_session();
    if (!session) {
        res.win32_error = GetLastError();
        res.error_text = "WinHttpOpen failed: " + format_win32_err(res.win32_error);
        return res;
    }

    std::string cur_url = url;
    bool finished = false;
    for (int redir = 0; redir < 6; ++redir) {
        if (is_cancelled(cancel_event)) {
            res.cancelled = true;
            res.error_text = "Cancelled";
            break;
        }
        auto pu = crack_https_url(cur_url);
        if (!pu.ok) {
            res.error_text = "Invalid HTTPS URL";
            break;
        }
        HINTERNET conn = WinHttpConnect(session, pu.host.c_str(), pu.port, 0);
        if (!conn) {
            res.win32_error = GetLastError();
            res.error_text = "WinHttpConnect failed: " + format_win32_err(res.win32_error);
            break;
        }
        HINTERNET req = WinHttpOpenRequest(conn, L"GET", pu.path_and_query.c_str(),
                                           nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           WINHTTP_FLAG_SECURE);
        if (!req) {
            res.win32_error = GetLastError();
            res.error_text = "WinHttpOpenRequest failed: " + format_win32_err(res.win32_error);
            WinHttpCloseHandle(conn);
            break;
        }
        DWORD redir_policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &redir_policy, sizeof(redir_policy));

        BOOL ok = WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                     WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
               && WinHttpReceiveResponse(req, nullptr);
        if (!ok) {
            res.win32_error = GetLastError();
            res.error_text = "HTTPS download request failed: " + format_win32_err(res.win32_error);
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            break;
        }

        DWORD status = 0, slen = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &slen, WINHTTP_NO_HEADER_INDEX);
        res.status_code = status;

        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            std::string loc = query_header_location(req);
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            if (!is_allowed_host_for_redirect(loc)) {
                res.error_text = "Blocked redirect to untrusted host: " + loc;
                break;
            }
            cur_url = loc;
            continue;
        }

        if (status != 200) {
            res.error_text = "HTTP " + std::to_string(status);
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            break;
        }

        uint64_t content_len = 0;
        wchar_t cl_buf[64] = {};
        DWORD cl_sz = sizeof(cl_buf);
        if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                                cl_buf, &cl_sz, WINHTTP_NO_HEADER_INDEX)) {
            content_len = std::wcstoull(cl_buf, nullptr, 10);
        }

        HANDLE hf = CreateFileW(part_path.c_str(), GENERIC_WRITE, 0, nullptr,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hf == INVALID_HANDLE_VALUE) {
            res.win32_error = GetLastError();
            res.error_text = "Cannot create temporary file: " + format_win32_err(res.win32_error);
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            break;
        }

        std::vector<uint8_t> buf(65536);
        bool stream_ok = true;
        ULONGLONG last_cb_tick = 0;
        for (;;) {
            if (is_cancelled(cancel_event)) {
                res.cancelled = true;
                res.error_text = "Cancelled by user";
                stream_ok = false;
                break;
            }
            DWORD got = 0;
            if (!WinHttpReadData(req, buf.data(), static_cast<DWORD>(buf.size()), &got)) {
                res.win32_error = GetLastError();
                res.error_text = "Download stream error: " + format_win32_err(res.win32_error);
                stream_ok = false;
                break;
            }
            if (got == 0) break;
            DWORD written = 0;
            if (!WriteFile(hf, buf.data(), got, &written, nullptr) || written != got) {
                res.win32_error = GetLastError();
                res.error_text = "Disk write failed: " + format_win32_err(res.win32_error);
                stream_ok = false;
                break;
            }
            hasher.update(buf.data(), got);
            res.bytes_written += got;

            ULONGLONG now = GetTickCount64();
            if (on_progress && (now - last_cb_tick >= 120 || res.bytes_written == content_len)) {
                last_cb_tick = now;
                on_progress(res.bytes_written, content_len);
            }
        }

        CloseHandle(hf);
        WinHttpCloseHandle(req);
        WinHttpCloseHandle(conn);

        if (stream_ok && content_len > 0 && res.bytes_written != content_len) {
            res.error_text = "Truncated download (" + std::to_string(res.bytes_written) +
                             " / " + std::to_string(content_len) + " bytes)";
            stream_ok = false;
        }

        if (stream_ok) {
            if (!hasher.finish(res.sha256_hex)) {
                res.error_text = "Failed to finalize SHA-256 digest";
                DeleteFileW(part_path.c_str());
            } else if (!MoveFileExW(part_path.c_str(), dest_path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                res.win32_error = GetLastError();
                res.error_text = "Failed to finalize file: " + format_win32_err(res.win32_error);
                DeleteFileW(part_path.c_str());
            } else {
                res.ok = true;
                if (on_progress) on_progress(res.bytes_written, content_len ? content_len : res.bytes_written);
            }
        } else {
            DeleteFileW(part_path.c_str());
        }
        finished = true;
        break;
    }

    if (!finished && res.error_text.empty()) {
        res.error_text = "Too many HTTP redirects";
    }
    WinHttpCloseHandle(session);
    return res;
}

bool compute_file_sha256(const std::wstring& file_path, std::string& out_hex, std::string& out_err) {
    HANDLE hf = CreateFileW(file_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hf == INVALID_HANDLE_VALUE) {
        out_err = "Cannot open file for SHA-256: " + format_win32_err(GetLastError());
        return false;
    }
    Sha256Hasher hasher;
    if (!hasher.init()) {
        CloseHandle(hf);
        out_err = "CNG SHA-256 init failed";
        return false;
    }
    std::vector<uint8_t> buf(65536);
    DWORD got = 0;
    while (ReadFile(hf, buf.data(), static_cast<DWORD>(buf.size()), &got, nullptr) && got > 0) {
        if (!hasher.update(buf.data(), got)) {
            CloseHandle(hf);
            out_err = "BCryptHashData failed";
            return false;
        }
    }
    CloseHandle(hf);
    if (!hasher.finish(out_hex)) {
        out_err = "BCryptFinishHash failed";
        return false;
    }
    return true;
}

AuthenticodeResult verify_authenticode_signature(const std::wstring& file_path) {
    AuthenticodeResult out;
    DWORD attrs = file_path.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(file_path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        out.summary = "File missing before Authenticode check";
        return out;
    }

    seh::FaultInfo fi;
    bool ok = seh::run("verify_authenticode_signature", [&]() {
        using WinVerifyTrustFn = LONG(WINAPI*)(HWND, GUID*, LPVOID);
        HMODULE mod = LoadLibraryW(L"wintrust.dll");
        if (!mod) {
            out.summary = "wintrust.dll unavailable";
            return;
        }
        auto fn = reinterpret_cast<WinVerifyTrustFn>(
            reinterpret_cast<void*>(GetProcAddress(mod, "WinVerifyTrust")));
        if (!fn) {
            FreeLibrary(mod);
            out.summary = "WinVerifyTrust entry point missing";
            return;
        }

        WINTRUST_FILE_INFO file_info{};
        file_info.cbStruct = sizeof(file_info);
        file_info.pcwszFilePath = file_path.c_str();

        GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
        WINTRUST_DATA wt{};
        wt.cbStruct = sizeof(wt);
        wt.dwUIChoice = WTD_UI_NONE;
        wt.fdwRevocationChecks = WTD_REVOKE_NONE;
        wt.dwUnionChoice = WTD_CHOICE_FILE;
        wt.dwStateAction = WTD_STATEACTION_VERIFY;
        wt.pFile = &file_info;

        LONG st = fn(nullptr, &action, &wt);
        out.trust_code = st;

        wt.dwStateAction = WTD_STATEACTION_CLOSE;
        fn(nullptr, &action, &wt);
        FreeLibrary(mod);

        char hexbuf[32];
        std::snprintf(hexbuf, sizeof(hexbuf), "0x%08lX", static_cast<unsigned long>(st));

        if (st == ERROR_SUCCESS) {
            out.status = AuthenticodeStatus::ValidTrusted;
            out.summary = "Valid trusted Authenticode signature";
        } else if (st == static_cast<LONG>(TRUST_E_NOSIGNATURE)) {
            out.status = AuthenticodeStatus::Unsigned;
            out.summary = std::string("No Authenticode signature (") + hexbuf + ")";
        } else {
            out.status = AuthenticodeStatus::UntrustedOrInvalid;
            out.summary = std::string("Signature check returned ") + hexbuf;
        }
    }, &fi);
    if (!ok) {
        out.status = AuthenticodeStatus::CheckUnavailable;
        out.summary = "Authenticode check recovered from fault (" +
                      std::string(seh::exception_code_name(fi.code)) + ")";
    }
    return out;
}

} // namespace cpl::win
