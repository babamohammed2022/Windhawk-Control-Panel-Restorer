#include "windhawk_cli_model.h"

namespace cpl::cli {

namespace {

std::vector<std::string> read_str_array(const json::Value* v) {
    std::vector<std::string> out;
    if (!v || !v->is_array()) return out;
    for (const auto& item : v->arr_val) {
        if (item.is_string()) out.push_back(item.str_val);
    }
    return out;
}

} // namespace

EnvelopeResult parse_cli_envelope(const std::string& stdout_utf8) {
    EnvelopeResult res;
    auto pr = json::parse_envelope_stdout(stdout_utf8);
    if (!pr.ok || !pr.value.is_object()) {
        res.parse_error = pr.error.empty() ? "stdout is not a JSON object" : pr.error;
        return res;
    }
    const auto* sv = pr.value.get("schemaVersion");
    const auto* ok = pr.value.get("success");
    if (!sv || !sv->is_number() || !ok || !ok->is_bool()) {
        res.parse_error = "Missing required schemaVersion/success fields in windhawk-cli envelope";
        return res;
    }
    res.parsed = true;
    res.schema_version = static_cast<int>(sv->as_int(0));
    res.success = ok->as_bool(false);
    if (res.success) {
        if (const auto* d = pr.value.get("data")) {
            res.data = *d;
        }
    } else {
        if (const auto* e = pr.value.get("error"); e && e->is_object()) {
            res.error.code = e->get("code") ? e->get("code")->as_string() : "";
            res.error.message = e->get("message") ? e->get("message")->as_string() : "";
            if (const auto* det = e->get("details"); det && det->is_object()) {
                if (const auto* ose = det->get("osError"); ose && ose->is_number()) {
                    res.error.has_os_error = true;
                    res.error.os_error = static_cast<uint32_t>(ose->as_int(0));
                }
                if (const auto* t = det->get("target"); t && t->is_string()) {
                    res.error.compile_target = t->str_val;
                }
                if (const auto* ec = det->get("exitCode"); ec && ec->is_number()) {
                    res.error.compile_exit_code = static_cast<int>(ec->as_int(0));
                }
                if (const auto* so = det->get("stdout"); so && so->is_string()) {
                    res.error.compile_stdout = so->str_val;
                }
                if (const auto* se = det->get("stderr"); se && se->is_string()) {
                    res.error.compile_stderr = se->str_val;
                }
            }
        }
    }
    return res;
}

bool parse_mod_list_data(const json::Value& data, std::map<std::string, InstalledModState>& out_mods) {
    out_mods.clear();
    const auto* arr = data.get("mods");
    if (!arr || !arr->is_array()) return false;
    for (const auto& row : arr->arr_val) {
        if (!row.is_object()) continue;
        InstalledModState st;
        st.id = row.get("id") ? row.get("id")->as_string() : "";
        if (st.id.empty()) continue;
        st.version = row.get("version") ? row.get("version")->as_string() : "";
        st.name = row.get("name") ? row.get("name")->as_string() : "";
        st.author = row.get("author") ? row.get("author")->as_string() : "";
        st.enabled = row.get("enabled") ? row.get("enabled")->as_bool(false) : false;
        st.update_available = row.get("updateAvailable") ? row.get("updateAvailable")->as_bool(false) : false;
        st.is_external = text::starts_with(st.id, "external@");
        st.is_local = text::starts_with(st.id, "local@");
        if (const auto* cfg = row.get("config"); cfg && cfg->is_object()) {
            st.disabled_flag = cfg->get("disabled") ? cfg->get("disabled")->as_bool(false) : false;
            st.nuked_reason = cfg->get("nuked") ? cfg->get("nuked")->as_string() : "";
            if (st.version.empty() && cfg->get("version")) {
                st.version = cfg->get("version")->as_string();
            }
            st.include_list = read_str_array(cfg->get("include"));
            st.include_custom = read_str_array(cfg->get("includeCustom"));
            st.exclude_custom = read_str_array(cfg->get("excludeCustom"));
            st.include_exclude_custom_only = cfg->get("includeExcludeCustomOnly")
                ? cfg->get("includeExcludeCustomOnly")->as_bool(false)
                : false;
        }
        out_mods[st.id] = std::move(st);
    }
    return true;
}

bool parse_repo_list_data(const json::Value& data, std::map<std::string, RepoModSummary>& out_repo) {
    out_repo.clear();
    const auto* arr = data.get("mods");
    if (!arr || !arr->is_array()) return false;
    for (const auto& row : arr->arr_val) {
        if (!row.is_object()) continue;
        RepoModSummary s;
        s.id = row.get("id") ? row.get("id")->as_string() : "";
        if (s.id.empty()) continue;
        if (const auto* meta = row.get("metadata"); meta && meta->is_object()) {
            s.version = meta->get("version") ? meta->get("version")->as_string() : "";
            s.name = meta->get("name") ? meta->get("name")->as_string() : "";
            s.author = meta->get("author") ? meta->get("author")->as_string() : "";
            s.description = meta->get("description") ? meta->get("description")->as_string() : "";
        }
        s.installed = (row.get("installed") != nullptr && !row.get("installed")->is_null());
        out_repo[s.id] = std::move(s);
    }
    return true;
}

ArchiveManifestSummary parse_data_inspect_data(const json::Value& data) {
    ArchiveManifestSummary m;
    const json::Value* root = data.get("manifest");
    if (!root || !root->is_object()) root = &data;
    if (!root->is_object()) return m;

    if (const auto* v = root->get("formatVersion")) m.format_version = static_cast<int>(v->as_int(0));
    if (const auto* c = root->get("createdAt")) m.created_at = c->as_string();
    if (const auto* a = root->get("hasAppSettings")) m.has_app_settings = a->as_bool(false);
    else if (const auto* as = root->get("appSettings")) m.has_app_settings = !as->is_null();

    if (const auto* mods = root->get("mods"); mods && mods->is_array()) {
        m.valid = true;
        for (const auto& item : mods->arr_val) {
            if (item.is_object()) {
                std::string id = item.get("modId") ? item.get("modId")->as_string()
                               : (item.get("id") ? item.get("id")->as_string() : "");
                if (!id.empty()) m.mod_ids.push_back(id);
            } else if (item.is_string()) {
                m.mod_ids.push_back(item.str_val);
            }
        }
    }
    return m;
}

std::string explain_exit_code(int exit_code, const CliErrorInfo* err, i18n::Lang lang) {
    bool it = (lang == i18n::Lang::IT);
    if (err && err->needs_elevation()) {
        return it
            ? "Accesso negato (OS error 5): l'installazione standard di Windhawk scrive in Program Files / HKLM. Avvia come amministratore (UAC)."
            : "Access denied (OS error 5): a standard Windhawk install writes under Program Files / HKLM. Run as administrator (UAC).";
    }
    switch (exit_code) {
        case 0:  return it ? "Completato con successo." : "Completed successfully.";
        case 1:  return it ? "Errore generico della CLI o del bridge core (exit 1)." : "Generic CLI or core transport error (exit 1).";
        case 2:  return it ? "Errore di sintassi/argomenti CLI o conferma --yes mancante (exit 2)." : "CLI usage error or missing --yes confirmation (exit 2).";
        case 3:  return it ? "Ambiente non valido: windhawk.ini mancante o strumenti di sviluppo assenti per la compilazione locale (exit 3)." : "Invalid environment: missing windhawk.ini or missing dev tools for local compilation (exit 3).";
        case 4:  return it ? "Mod non installata localmente (exit 4)." : "Mod is not installed locally (exit 4).";
        case 5:  return it ? "Mod o versione non trovata nel catalogo Windhawk (exit 5)." : "Mod or version not found in the Windhawk repository (exit 5).";
        case 6:  return it ? "Catalogo online irraggiungibile: verifica la connessione Internet / proxy (exit 6)." : "Repository unreachable: check Internet connection or proxy (exit 6).";
        case 7:  return it ? "Compilazione locale della mod fallita (exit 7). Controlla i dettagli del compilatore nel log." : "Local mod compilation failed (exit 7). Check compiler diagnostics in the log.";
        case 8:  return it ? "La modifica richiede il riavvio di Windhawk (--confirm-app-restart non confermato, exit 8)." : "Change requires restarting Windhawk (--confirm-app-restart not confirmed, exit 8).";
        case 9:  return it ? "Operazione annullata dall'utente (exit 9)." : "Operation cancelled by user (exit 9).";
        case 10: return it ? "Un altro aggiornamento o installazione Windhawk è già in corso; riprova tra poco (exit 10)." : "Another Windhawk update/install is already in progress; retry shortly (exit 10).";
        case 11: return it ? "Errore di lettura/scrittura su file system (exit 11)." : "Filesystem I/O error (exit 11).";
        case 12: return it ? "Errore di accesso al registro di configurazione Windhawk (exit 12)." : "Windhawk registry storage error (exit 12).";
        case 13: return it ? "Richiesta rifiutata dal core di Windhawk (exit 13)." : "Request rejected by Windhawk core (exit 13).";
        case 14: return it ? "Errore interno di Windhawk core (exit 14)." : "Internal Windhawk core error (exit 14).";
        case 15: return it ? "Acquisizione hotkey non disponibile (exit 15)." : "Hotkey capture unavailable (exit 15).";
        case 16: return it ? "Mod bloccata/ritirata dal catalogo ufficiale Windhawk (nuked, exit 16)." : "Mod withdrawn/blocked by the official Windhawk catalog (nuked, exit 16).";
        case 17: return it ? "Verifica SHA-256 della mod esterna fallita (exit 17)." : "External mod source SHA-256 hash mismatch (exit 17).";
        default:
            return (it ? "Errore inatteso (codice uscita " : "Unexpected error (exit code ") + std::to_string(exit_code) + ").";
    }
}

namespace {
std::vector<std::string> base_args(const std::string& cli_path, const std::string& app_root, bool json_mode) {
    std::vector<std::string> a;
    a.push_back(cli_path);
    if (!app_root.empty()) {
        a.push_back("--app-root");
        a.push_back(app_root);
    }
    if (json_mode) {
        a.push_back("--json");
    }
    return a;
}
} // namespace

std::vector<std::string> build_args_version(const std::string& cli_path) {
    return {cli_path, "--version"};
}

std::vector<std::string> build_args_mod_list(const std::string& cli_path, const std::string& app_root) {
    auto a = base_args(cli_path, app_root, true);
    a.push_back("mod");
    a.push_back("list");
    return a;
}

std::vector<std::string> build_args_mod_install(const std::string& cli_path, const std::string& app_root,
                                                const std::string& mod_id, bool disabled,
                                                bool no_precompiled, bool replace_family) {
    auto a = base_args(cli_path, app_root, true);
    a.push_back("mod");
    a.push_back("install");
    if (disabled) a.push_back("--disabled");
    if (no_precompiled) a.push_back("--no-precompiled");
    if (replace_family) a.push_back("--replace");
    a.push_back(mod_id);
    return a;
}

std::vector<std::string> build_args_mod_update(const std::string& cli_path, const std::string& app_root,
                                               const std::string& mod_id, bool disabled,
                                               bool no_precompiled) {
    auto a = base_args(cli_path, app_root, true);
    a.push_back("mod");
    a.push_back("update");
    if (disabled) a.push_back("--disabled");
    if (no_precompiled) a.push_back("--no-precompiled");
    a.push_back(mod_id);
    return a;
}

std::vector<std::string> build_args_mod_enable(const std::string& cli_path, const std::string& app_root,
                                               const std::string& mod_id) {
    auto a = base_args(cli_path, app_root, true);
    a.push_back("mod");
    a.push_back("enable");
    a.push_back(mod_id);
    return a;
}

std::vector<std::string> build_args_mod_disable(const std::string& cli_path, const std::string& app_root,
                                                const std::string& mod_id) {
    auto a = base_args(cli_path, app_root, true);
    a.push_back("mod");
    a.push_back("disable");
    a.push_back(mod_id);
    return a;
}

std::vector<std::string> build_args_mod_remove(const std::string& cli_path, const std::string& app_root,
                                               const std::string& mod_id, bool confirmed_yes) {
    auto a = base_args(cli_path, app_root, true);
    if (confirmed_yes) a.push_back("--yes");
    a.push_back("mod");
    a.push_back("remove");
    a.push_back(mod_id);
    return a;
}

std::vector<std::string> build_args_repo_list(const std::string& cli_path, const std::string& app_root,
                                              bool with_installed) {
    auto a = base_args(cli_path, app_root, true);
    a.push_back("repo");
    a.push_back("list");
    a.push_back("--no-external");
    if (with_installed) a.push_back("--with-installed");
    return a;
}

std::vector<std::string> build_args_data_export(const std::string& cli_path, const std::string& app_root,
                                                const std::string& out_path, bool force_overwrite) {
    auto a = base_args(cli_path, app_root, true);
    a.push_back("data");
    a.push_back("export");
    a.push_back("--out");
    a.push_back(out_path);
    if (force_overwrite) a.push_back("--force");
    return a;
}

std::vector<std::string> build_args_data_inspect(const std::string& cli_path, const std::string& archive_path) {
    return {cli_path, "--json", "data", "inspect", archive_path};
}

std::vector<std::string> build_args_data_import(const std::string& cli_path, const std::string& app_root,
                                                const std::string& archive_path, bool overwrite_conflicts,
                                                bool confirm_restart, bool confirmed_yes) {
    auto a = base_args(cli_path, app_root, true);
    if (confirmed_yes) a.push_back("--yes");
    a.push_back("data");
    a.push_back("import");
    a.push_back("--on-conflict");
    a.push_back(overwrite_conflicts ? "overwrite" : "skip");
    if (confirm_restart) a.push_back("--confirm-app-restart");
    a.push_back(archive_path);
    return a;
}

} // namespace cpl::cli
