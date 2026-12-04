// Realistic isolated mock of `windhawk-cli.exe` (contract 2.0.0-beta.1, schemaVersion 1).
// Used solely for E2E UI verification under Wine and on Windows without modifying a real Windhawk install.
//
// Persistent state stored in `<app-root>\mock-state.json` (plus optional `mock-fail.txt` fault injection).
// Clearly identifies itself via `--version` -> `windhawk-cli 2.0.0-beta.1 (mock)` so the GUI marks `[MOCK]`.

#include "../src/core/json_lite.h"
#include "../src/core/mod_catalog.h"
#include "../src/core/text_util.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

struct MockMod {
    std::string id;
    std::string version;
    std::string name;
    std::string author;
    bool enabled = true;
    bool update_available = false;
    std::string nuked_reason;
    bool is_external = false;
};

std::string get_exe_dir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH] = {};
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring s(buf, n);
    size_t pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? "." : cpl::text::wide_to_utf8(s.substr(0, pos));
#else
    return ".";
#endif
}

std::string join_path(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    char sep = '\\';
    if (a.back() == '\\' || a.back() == '/') return a + b;
    return a + sep + b;
}

bool file_exists(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return f.good();
}

std::string read_file_all(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

bool write_file_all(const std::string& p, const std::string& data) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    return f.good();
}

void log_invocation(const std::string& root, int argc, char** argv) {
    std::ofstream f(join_path(root, "mock-invocations.log"), std::ios::app);
    if (!f) return;
    for (int i = 1; i < argc; ++i) {
        if (i > 1) f << ' ';
        f << argv[i];
    }
    f << '\n';
}

std::string j_str(const cpl::json::Value& o, const std::string& k, const std::string& def = "") {
    const auto* v = o.get(k);
    return v ? v->as_string(def) : def;
}

bool j_bool(const cpl::json::Value& o, const std::string& k, bool def = false) {
    const auto* v = o.get(k);
    return v ? v->as_bool(def) : def;
}

std::map<std::string, MockMod> load_state(const std::string& root) {
    std::map<std::string, MockMod> mods;
    std::string raw = read_file_all(join_path(root, "mock-state.json"));
    if (raw.empty()) return mods;
    auto pr = cpl::json::parse(raw);
    if (!pr.ok || !pr.value.is_object()) return mods;
    const auto* arr = pr.value.get("mods");
    if (!arr || !arr->is_array()) return mods;
    for (const auto& item : arr->arr_val) {
        if (!item.is_object()) continue;
        MockMod m;
        m.id = j_str(item, "id");
        if (m.id.empty()) continue;
        m.version = j_str(item, "version", "1.0");
        m.name = j_str(item, "name", m.id);
        m.author = j_str(item, "author", "mock");
        m.enabled = j_bool(item, "enabled", true);
        m.update_available = j_bool(item, "updateAvailable", false);
        m.nuked_reason = j_str(item, "nukedReason");
        m.is_external = j_bool(item, "isExternal", false);
        mods[m.id] = std::move(m);
    }
    return mods;
}

void save_state(const std::string& root, const std::map<std::string, MockMod>& mods) {
    cpl::json::Value arr = cpl::json::Value::make_array();
    for (const auto& [id, m] : mods) {
        cpl::json::Value o = cpl::json::Value::make_object();
        o.set("id", cpl::json::Value::make_string(m.id));
        o.set("version", cpl::json::Value::make_string(m.version));
        o.set("name", cpl::json::Value::make_string(m.name));
        o.set("author", cpl::json::Value::make_string(m.author));
        o.set("enabled", cpl::json::Value::make_bool(m.enabled));
        o.set("disabled", cpl::json::Value::make_bool(!m.enabled));
        o.set("updateAvailable", cpl::json::Value::make_bool(m.update_available));
        if (!m.nuked_reason.empty()) o.set("nukedReason", cpl::json::Value::make_string(m.nuked_reason));
        o.set("isExternal", cpl::json::Value::make_bool(m.is_external));
        arr.arr_val.push_back(std::move(o));
    }
    cpl::json::Value top = cpl::json::Value::make_object();
    top.set("mods", std::move(arr));
    write_file_all(join_path(root, "mock-state.json"), top.dump(true));
}

void emit_ok(bool json_mode, const cpl::json::Value& data, const std::string& plain) {
    if (json_mode) {
        cpl::json::Value env = cpl::json::Value::make_object();
        env.set("schemaVersion", cpl::json::Value::make_int(1));
        env.set("success", cpl::json::Value::make_bool(true));
        env.set("data", data);
        std::cout << env.dump(false) << "\n";
    } else if (!plain.empty()) {
        std::cout << plain << "\n";
    }
}

void emit_err(bool json_mode, const std::string& code, const std::string& message,
              int os_error = 0, const std::string& compile_stderr = "") {
    if (json_mode) {
        cpl::json::Value err = cpl::json::Value::make_object();
        err.set("code", cpl::json::Value::make_string(code));
        err.set("message", cpl::json::Value::make_string(message));
        if (os_error != 0 || !compile_stderr.empty()) {
            cpl::json::Value det = cpl::json::Value::make_object();
            if (os_error != 0) det.set("osError", cpl::json::Value::make_int(os_error));
            if (!compile_stderr.empty()) {
                det.set("target", cpl::json::Value::make_string("x86_64"));
                det.set("exitCode", cpl::json::Value::make_int(1));
                det.set("stderr", cpl::json::Value::make_string(compile_stderr));
            }
            err.set("details", std::move(det));
        }
        cpl::json::Value env = cpl::json::Value::make_object();
        env.set("schemaVersion", cpl::json::Value::make_int(1));
        env.set("success", cpl::json::Value::make_bool(false));
        env.set("error", std::move(err));
        std::cout << env.dump(false) << "\n";
    } else {
        std::cerr << "Error [" << code << "]: " << message << "\n";
    }
}

} // namespace

int main(int argc, char** argv) {
    bool json_mode = false;
    bool yes_flag = false;
    std::string app_root;
    std::vector<std::string> pos;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--version" || a == "-V") {
            std::cout << "windhawk-cli 2.0.0-beta.1 (mock)\n";
            return 0;
        }
        if (a == "--json") { json_mode = true; continue; }
        if (a == "--yes" || a == "-y") { yes_flag = true; continue; }
        if (a == "--app-root" && i + 1 < argc) { app_root = argv[++i]; continue; }
        if (cpl::text::starts_with(a, "--app-root=")) { app_root = a.substr(11); continue; }
        if (a == "--quiet" || a == "-q") continue;
        pos.push_back(a);
    }

    if (app_root.empty()) app_root = get_exe_dir();
    log_invocation(app_root, argc, argv);

    // Enforce real windhawk-cli rule: windhawk.ini must exist in app_root (exit 3)
    if (!file_exists(join_path(app_root, "windhawk.ini"))) {
        emit_err(json_mode, "APP_ROOT_INVALID", "windhawk.ini not found in " + app_root);
        return 3;
    }

    // Optional fault injection via env var MOCK_WINDHAWK_ERROR=access_denied|compile_fail|restart
    const char* sim_err = std::getenv("MOCK_WINDHAWK_ERROR");
    std::string fault = sim_err ? sim_err : "";

    if (pos.size() >= 2 && pos[0] == "mod" && pos[1] == "list") {
        auto mods = load_state(app_root);
        cpl::json::Value arr = cpl::json::Value::make_array();
        for (const auto& [id, m] : mods) {
            cpl::json::Value o = cpl::json::Value::make_object();
            o.set("id", cpl::json::Value::make_string(m.id));
            o.set("version", cpl::json::Value::make_string(m.version));
            o.set("name", cpl::json::Value::make_string(m.name));
            o.set("author", cpl::json::Value::make_string(m.author));
            o.set("enabled", cpl::json::Value::make_bool(m.enabled));
            o.set("updateAvailable", cpl::json::Value::make_bool(m.update_available));
            cpl::json::Value cfg = cpl::json::Value::make_object();
            cfg.set("version", cpl::json::Value::make_string(m.version));
            cfg.set("disabled", cpl::json::Value::make_bool(!m.enabled));
            if (!m.nuked_reason.empty()) cfg.set("nuked", cpl::json::Value::make_string(m.nuked_reason));
            o.set("config", std::move(cfg));
            arr.arr_val.push_back(std::move(o));
        }
        cpl::json::Value data = cpl::json::Value::make_object();
        data.set("mods", std::move(arr));
        emit_ok(json_mode, data, "Listed " + std::to_string(mods.size()) + " mods");
        return 0;
    }

    if (pos.size() >= 3 && pos[0] == "mod" && (pos[1] == "install" || pos[1] == "update")) {
        std::string id;
        bool disabled = false, no_precomp = false, replace = false;
        for (size_t i = 2; i < pos.size(); ++i) {
            if (pos[i] == "--disabled") disabled = true;
            else if (pos[i] == "--no-precompiled") no_precomp = true;
            else if (pos[i] == "--replace") replace = true;
            else if (!cpl::text::starts_with(pos[i], "--")) id = pos[i];
        }
        if (fault == "access_denied") {
            emit_err(json_mode, "REGISTRY_FAILED", "Access is denied opening HKLM\\SOFTWARE\\Windhawk", 5);
            return 12;
        }
        if (fault == "compile_fail" || (no_precomp && id == "win7-please-wait-restorer")) {
            emit_err(json_mode, "COMPILE_FAILED", "Simulated compilation error for " + id, 0,
                     "mock-clang++: error: simulated diagnostic");
            return 7;
        }
        const auto* cat_entry = cpl::catalog::find_mod(id);
        if (!cat_entry && !cpl::text::is_valid_mod_id(id)) {
            emit_err(json_mode, "MOD_NOT_IN_REPO", "Mod not found: " + id);
            return 5;
        }
        std::cerr << "Fetching " << id << " metadata...\n";
        std::cerr << (no_precomp ? "Compiling locally for x86_64...\n" : "Downloading precompiled x86_64 binary...\n");
        std::cerr.flush();

        auto mods = load_state(app_root);
        // Simulate external@ replacement check
        std::string ext_key = "external@" + id;
        if (mods.count(ext_key)) {
            if (!replace) {
                emit_err(json_mode, "INVALID_REQUEST", "External mod conflict: " + ext_key + " (pass --replace)");
                return 13;
            }
            mods.erase(ext_key);
        }

        MockMod m;
        auto prev = mods.find(id);
        m.id = id;
        m.version = cat_entry ? cat_entry->catalog_version : "1.0.0";
        m.name = cat_entry ? cat_entry->display_name : id;
        m.author = cat_entry ? cat_entry->author : "unknown";
        // Match real installMod behavior: preserve previous disabled state on update/reinstall unless fresh install
        m.enabled = (prev != mods.end()) ? prev->second.enabled : !disabled;
        m.update_available = false;
        mods[id] = m;
        save_state(app_root, mods);

        cpl::json::Value data = cpl::json::Value::make_object();
        data.set("id", cpl::json::Value::make_string(id));
        data.set("version", cpl::json::Value::make_string(m.version));
        data.set("enabled", cpl::json::Value::make_bool(m.enabled));
        emit_ok(json_mode, data, "Installed " + id + " " + m.version);
        return (fault == "restart") ? 8 : 0;
    }

    if (pos.size() >= 3 && pos[0] == "mod" && (pos[1] == "enable" || pos[1] == "disable")) {
        std::string id = pos[2];
        if (fault == "access_denied") {
            emit_err(json_mode, "REGISTRY_FAILED", "Access is denied", 5);
            return 12;
        }
        auto mods = load_state(app_root);
        auto it = mods.find(id);
        if (it == mods.end()) {
            emit_err(json_mode, "MOD_NOT_INSTALLED", "Mod not installed: " + id);
            return 4;
        }
        it->second.enabled = (pos[1] == "enable");
        save_state(app_root, mods);
        cpl::json::Value data = cpl::json::Value::make_object();
        data.set("id", cpl::json::Value::make_string(id));
        data.set("enabled", cpl::json::Value::make_bool(it->second.enabled));
        emit_ok(json_mode, data, id + (it->second.enabled ? " enabled" : " disabled"));
        return 0;
    }

    if (pos.size() >= 3 && pos[0] == "mod" && pos[1] == "remove") {
        if (!yes_flag) {
            emit_err(json_mode, "USAGE", "Refusing destructive mod remove without --yes");
            return 2;
        }
        std::string id = pos[2];
        auto mods = load_state(app_root);
        if (!mods.erase(id)) {
            emit_err(json_mode, "MOD_NOT_INSTALLED", "Mod not installed: " + id);
            return 4;
        }
        save_state(app_root, mods);
        cpl::json::Value data = cpl::json::Value::make_object();
        data.set("id", cpl::json::Value::make_string(id));
        data.set("removed", cpl::json::Value::make_bool(true));
        emit_ok(json_mode, data, "Removed " + id);
        return 0;
    }

    if (pos.size() >= 2 && pos[0] == "data" && pos[1] == "export") {
        std::string out_path;
        for (size_t i = 2; i < pos.size(); ++i) {
            if ((pos[i] == "--out" || pos[i] == "-o") && i + 1 < pos.size()) out_path = pos[++i];
            else if (cpl::text::starts_with(pos[i], "--out=")) out_path = pos[i].substr(6);
        }
        if (out_path.empty()) {
            emit_err(json_mode, "USAGE", "Missing --out path");
            return 2;
        }
        auto raw_state = read_file_all(join_path(app_root, "mock-state.json"));
        if (raw_state.empty()) raw_state = "{\"mods\":[]}";
        if (!write_file_all(out_path, raw_state)) {
            emit_err(json_mode, "IO_FAILED", "Cannot write backup file: " + out_path);
            return 11;
        }
        std::cerr << "Exported backup snapshot to " << out_path << "\n";
        cpl::json::Value data = cpl::json::Value::make_object();
        data.set("path", cpl::json::Value::make_string(out_path));
        emit_ok(json_mode, data, "Exported " + out_path);
        return 0;
    }

    if (pos.size() >= 3 && pos[0] == "data" && pos[1] == "inspect") {
        std::string raw = read_file_all(pos[2]);
        auto pr = cpl::json::parse(raw);
        cpl::json::Value ids = cpl::json::Value::make_array();
        if (pr.ok && pr.value.is_object()) {
            if (const auto* arr = pr.value.get("mods"); arr && arr->is_array()) {
                for (const auto& item : arr->arr_val) {
                    ids.arr_val.push_back(cpl::json::Value::make_string(j_str(item, "id")));
                }
            }
        }
        cpl::json::Value data = cpl::json::Value::make_object();
        data.set("formatVersion", cpl::json::Value::make_int(1));
        data.set("createdAt", cpl::json::Value::make_string("2026-12-04T12:00:00Z"));
        data.set("hasAppSettings", cpl::json::Value::make_bool(true));
        data.set("mods", std::move(ids));
        emit_ok(json_mode, data, "Inspected");
        return 0;
    }

    if (pos.size() >= 3 && pos[0] == "data" && pos[1] == "import") {
        if (!yes_flag) {
            emit_err(json_mode, "USAGE", "Refusing destructive data import without --yes");
            return 2;
        }
        std::string raw = read_file_all(pos[2]);
        if (raw.empty()) {
            emit_err(json_mode, "IO_FAILED", "Archive unreadable: " + pos[2]);
            return 11;
        }
        write_file_all(join_path(app_root, "mock-state.json"), raw);
        cpl::json::Value data = cpl::json::Value::make_object();
        data.set("imported", cpl::json::Value::make_bool(true));
        emit_ok(json_mode, data, "Imported");
        return 0;
    }

    if (pos.size() >= 4 && pos[0] == "mod" && pos[1] == "config" && pos[2] == "get") {
        auto mods = load_state(app_root);
        auto it = mods.find(pos[3]);
        if (it == mods.end()) {
            emit_err(json_mode, "MOD_NOT_INSTALLED", "Not installed");
            return 4;
        }
        std::cout << it->second.version << "\n";
        return 0;
    }

    emit_err(json_mode, "USAGE", "Unrecognized mock command");
    return 2;
}
