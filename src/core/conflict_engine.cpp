#include "conflict_engine.h"
#include "text_util.h"

#include <algorithm>

namespace cpl::conflicts {

namespace {

void push_diag(AnalysisReport& r, Diagnostic d) {
    switch (d.severity) {
        case Severity::Error:   ++r.error_count; break;
        case Severity::Warning: ++r.warning_count; break;
        case Severity::Info:    ++r.info_count; break;
    }
    r.items.push_back(std::move(d));
}

bool has_svchost_excluded(const cli::InstalledModState& st) {
    if (st.include_exclude_custom_only) {
        bool in_custom = false;
        for (const auto& p : st.include_custom) {
            if (text::iequals_ascii(p, "svchost.exe") || p == "*") {
                in_custom = true;
                break;
            }
        }
        if (!in_custom) return true;
    }
    for (const auto& ex : st.exclude_custom) {
        if (text::iequals_ascii(ex, "svchost.exe")) return true;
    }
    return false;
}

} // namespace

std::string HostEnvironment::short_os_label() const {
    if (build == 0) {
        return display_os.empty() ? "Windows" : display_os;
    }
    if (major >= 10) {
        if (is_server) {
            const char* srv = build >= 26100 ? "Win Server 2025"
                            : build >= 20348 ? "Win Server 2022"
                            : build >= 17763 ? "Win Server 2019"
                                             : "Win Server 2016";
            return std::string(srv) + " · " + std::to_string(build);
        }
        return std::string(build >= 22000 ? "Windows 11" : "Windows 10") +
               " · build " + std::to_string(build);
    }
    if (major == 6 && minor == 3) {
        return std::string(is_server ? "Win Server 2012 R2" : "Windows 8.1") +
               (is_server ? " · " : " · build ") + std::to_string(build);
    }
    if (major == 6 && minor == 2) {
        return std::string(is_server ? "Win Server 2012" : "Windows 8") +
               (is_server ? " · " : " · build ") + std::to_string(build);
    }
    if (major == 6 && minor == 1) {
        return std::string(is_server ? "Win Server 2008 R2" : "Windows 7") +
               (is_server ? " · " : " · build ") + std::to_string(build);
    }
    return "Windows " + std::to_string(major) + "." + std::to_string(minor) +
           " · " + std::to_string(build);
}

AnalysisReport analyze_selection(
    const std::set<std::string>& selected_ids,
    const std::map<std::string, cli::InstalledModState>& installed_mods,
    const HostEnvironment& host,
    i18n::Lang lang) {

    AnalysisReport r;
    const bool it = (lang == i18n::Lang::IT);

    // Effective set = mods either selected for action OR already installed & enabled.
    std::set<std::string> effective = selected_ids;
    for (const auto& kv : installed_mods) {
        if (kv.second.enabled) {
            effective.insert(kv.first);
        }
    }
    auto in_effective = [&](const std::string& id) {
        return effective.find(id) != effective.end();
    };
    auto in_selected = [&](const std::string& id) {
        return selected_ids.find(id) != selected_ids.end();
    };

    // 1. Platform-wide Windhawk 2.0 checks
    if (!host.is_win10_or_newer()) {
        std::string msg_it = host.is_win81()
            ? "Windhawk 2.0 (con windhawk-cli.exe) richiede Windows 10 o successivo (64-bit) e non supporta Windows 8.1. L'app resta utilizzabile in modalità compatibilità per consultare il catalogo, aprire le applet di sistema o aprire le pagine delle mod da installare manualmente su Windhawk 1.7.3."
            : "Windhawk 2.0 richiede Windows 10 o successivo (64-bit). Il supporto a Windows 7/8/8.1 è stato rimosso; su questo sistema puoi usare l'app in modalità consultazione e installare eventuali mod compatibili manualmente tramite Windhawk 1.7.3.";
        std::string msg_en = host.is_win81()
            ? "Windhawk 2.0 (including windhawk-cli.exe) requires 64-bit Windows 10 or newer and does not support Windows 8.1. This application stays safe in compatibility browsing mode so you can inspect the catalog, launch existing applets, or open mod pages for manual installation in Windhawk 1.7.3."
            : "Windhawk 2.0 requires 64-bit Windows 10 or newer. Support for Windows 7/8/8.1 was dropped; on this OS you can browse the catalog safely and install any compatible mods manually through Windhawk 1.7.3.";
        push_diag(r, {
            Severity::Error,
            "OS_TOO_OLD",
            {},
            it ? "Sistema operativo non supportato da Windhawk 2.0" : "OS unsupported by Windhawk 2.0",
            it ? msg_it : msg_en,
            ""
        });
    }
    if (!host.is_64bit() && host.arch != HostArch::Unknown) {
        push_diag(r, {
            Severity::Error,
            "ARCH_32BIT",
            {},
            it ? "Sistema a 32-bit non supportato" : "32-bit OS unsupported",
            it ? "Windhawk 2.0 richiede Windows a 64-bit (x64 o ARM64)."
               : "Windhawk 2.0 exclusively supports 64-bit Windows (x64 or ARM64).",
            ""
        });
    }

    // 2. Hard external conflict: restore-classic-cpls (Anixx) vs win7-legacy-applet-restorer
    auto it_anixx = installed_mods.find("restore-classic-cpls");
    if (it_anixx != installed_mods.end() && in_effective("win7-legacy-applet-restorer")) {
        bool anixx_on = it_anixx->second.enabled;
        push_diag(r, {
            anixx_on ? Severity::Error : Severity::Warning,
            "CONFLICT_RESTORE_CLASSIC_CPLS",
            {"win7-legacy-applet-restorer", "restore-classic-cpls"},
            it ? "Conflitto CLSID con restore-classic-cpls (Anixx)" : "CLSID conflict with restore-classic-cpls (Anixx)",
            anixx_on
                ? (it ? "La mod \"restore-classic-cpls\" di Anixx è attualmente ATTIVA. Non va abilitata insieme a \"win7-legacy-applet-restorer\": iniettano gli stessi CLSID nel Pannello di controllo. Disattivala o rimuovila prima."
                      : "\"restore-classic-cpls\" by Anixx is currently ENABLED. Do not run it alongside \"win7-legacy-applet-restorer\": both inject identical CLSIDs into Control Panel. Disable or remove it first.")
                : (it ? "La mod \"restore-classic-cpls\" di Anixx risulta installata (disattivata). Evita di riattivarla insieme a \"win7-legacy-applet-restorer\"."
                      : "\"restore-classic-cpls\" by Anixx is installed (disabled). Avoid enabling it alongside \"win7-legacy-applet-restorer\"."),
            ""
        });
    }

    // 3. External submission family conflicts (external@<id> already installed when <id> selected)
    for (const auto& id : selected_ids) {
        std::string ext_id = "external@" + id;
        if (installed_mods.find(ext_id) != installed_mods.end()) {
            push_diag(r, {
                Severity::Warning,
                "EXTERNAL_FAMILY_INSTALLED",
                {id, ext_id},
                it ? ("Mod esterna già presente: " + ext_id) : ("External submission already installed: " + ext_id),
                it ? ("È installata la versione esterna \"" + ext_id + "\". Windhawk CLI impedisce di affiancarla a \"" + id + "\" senza il flag --replace (che mantiene impostazioni e file).")
                   : ("External submission \"" + ext_id + "\" is installed. Windhawk CLI refuses to install \"" + id + "\" alongside it without --replace (which preserves settings and stored files)."),
                ""
            });
        }
    }

    // 4. Pairwise overlap checks between our 16 catalog mods
    if (in_effective("control-panel-revival") && in_effective("settings-to-control-panel")) {
        push_diag(r, {
            Severity::Warning,
            "OVERLAP_REVIVAL_SETTINGS",
            {"control-panel-revival", "settings-to-control-panel"},
            it ? "Sovrapposizione hook: Control Panel Revival <-> Redirect Settings" : "Hook overlap: Control Panel Revival <-> Redirect Settings",
            it ? "Entrambe le mod agganciano il simbolo privato COpenControlPanel::_MapLegacyName. Control Panel Revival apre in-place (necessario su Win 11 23H2+ per Programmi predefiniti, Risoluzione problemi, Aggiornamenti installati); per le applet coperte da entrambe prevarrà una sola mod."
               : "Both mods hook private symbol COpenControlPanel::_MapLegacyName. Control Panel Revival opens applets in-place (required on Win 11 23H2+ for Default Programs, Troubleshooting, Installed Updates); for shared applets only one mod's behavior will apply.",
            ""
        });
    }

    if (in_effective("win7-display-control-panel-restorer") && in_effective("settings-to-control-panel")) {
        push_diag(r, {
            Severity::Warning,
            "OVERLAP_DISPLAY_SETTINGS",
            {"win7-display-control-panel-restorer", "settings-to-control-panel"},
            it ? "Sovrapposizione pagine Schermo (ms-settings:display)" : "Display redirect overlap (ms-settings:display)",
            it ? "Usando insieme \"win7-display-control-panel-restorer\" e \"settings-to-control-panel\", disattiva l'impostazione \"Redirect Display Pages\" in \"settings-to-control-panel\" per evitare che si contendano la pagina Schermo."
               : "When using \"win7-display-control-panel-restorer\" together with \"settings-to-control-panel\", disable \"Redirect Display Pages\" in \"settings-to-control-panel\" so they don't fight over the same pages.",
            ""
        });
    }

    if (in_effective("win7-intl-control-panel-restorer") && in_effective("language-applet-restorer")) {
        push_diag(r, {
            Severity::Warning,
            "OVERLAP_INTL_LANGUAGE",
            {"win7-intl-control-panel-restorer", "language-applet-restorer"},
            it ? "Possibile sovrapposizione su intl.cpl (Regione/Lingua)" : "Potential intl.cpl overlap (Region / Language)",
            it ? "L'opzione \"redirectIntlCpl\" di \"language-applet-restorer\" (disattiva di default) si sovrappone a \"win7-intl-control-panel-restorer\". Non attivare il redirect intl.cpl in entrambe contemporaneamente."
               : "\"redirectIntlCpl\" in \"language-applet-restorer\" (off by default) overlaps with \"win7-intl-control-panel-restorer\". Do not enable intl.cpl redirection in both mods at the same time.",
            ""
        });
    }

    if (in_effective("win7-intl-control-panel-restorer") && in_effective("settings-to-control-panel")) {
        push_diag(r, {
            Severity::Info,
            "OVERLAP_INTL_SETTINGS",
            {"win7-intl-control-panel-restorer", "settings-to-control-panel"},
            it ? "Nota redirect Regione (ms-settings:region*)" : "Region redirect note (ms-settings:region*)",
            it ? "In \"win7-intl-control-panel-restorer\", lascia \"redirectSettings\" su off (predefinito) se affidi il reindirizzamento URI a \"settings-to-control-panel\"."
               : "In \"win7-intl-control-panel-restorer\", keep \"redirectSettings\" off (default) if you delegate URI redirects to \"settings-to-control-panel\".",
            ""
        });
    }

    if (in_effective("win7-legacy-applet-restorer") && in_effective("win11-home-group-restorer")) {
        push_diag(r, {
            Severity::Info,
            "COEXIST_HOMEGROUP",
            {"win7-legacy-applet-restorer", "win11-home-group-restorer"},
            it ? "Coesistenza Gruppo Home (CLSID condiviso)" : "HomeGroup coexistence (shared CLSID)",
            it ? "Entrambe gestiscono il CLSID di Gruppo Home ({67CA7650-...}). Nelle versioni recenti la duplicazione è evitata automaticamente (e HomeGroup è disattivo di default in Legacy Applet Restorer); in caso di voci doppie aggiorna Legacy Applet Restorer o disattiva la sua opzione HomeGroup."
               : "Both define the HomeGroup CLSID ({67CA7650-...}). Recent versions auto-yield to prevent duplicates (and HomeGroup is disabled by default in Legacy Applet Restorer); if duplicates appear, update it or disable its HomeGroup option.",
            ""
        });
    }

    if (in_effective("classic-taskbar-properties") && in_effective("settings-to-control-panel")) {
        push_diag(r, {
            Severity::Info,
            "OVERLAP_TASKBAR_SETTINGS",
            {"classic-taskbar-properties", "settings-to-control-panel"},
            it ? "Nota redirect Barra delle applicazioni (ms-settings:taskbar)" : "Taskbar redirect note (ms-settings:taskbar)",
            it ? "Entrambe le mod possono intercettare ms-settings:taskbar dentro explorer.exe. Se desideri usare la finestra classica di \"classic-taskbar-properties\", verifica che \"settings-to-control-panel\" non la reindirizzi altrove."
               : "Both mods can intercept ms-settings:taskbar inside explorer.exe. If you want the classic dialog from \"classic-taskbar-properties\", verify that \"settings-to-control-panel\" does not redirect it elsewhere.",
            ""
        });
    }

    // 5. Missing companion on Windows 11 23H2+: win7-default-programs-applet-restorer -> control-panel-revival
    if (host.is_win11_23h2_or_newer() &&
        in_effective("win7-default-programs-applet-restorer") &&
        !in_effective("control-panel-revival")) {
        push_diag(r, {
            Severity::Warning,
            "COMPANION_CONTROL_PANEL_REVIVAL",
            {"win7-default-programs-applet-restorer", "control-panel-revival"},
            it ? "Companion consigliato su Win 11 23H2+: Control Panel Revival" : "Recommended companion on Win 11 23H2+: Control Panel Revival",
            it ? "Su Windows 11 23H2 e successivi l'apertura di Programmi predefiniti può reindirizzare all'app Impostazioni. Installa e attiva anche \"control-panel-revival\" per sbloccare la pagina."
               : "On Windows 11 23H2 and later, opening Default Programs may redirect to Settings. Install and enable \"control-panel-revival\" to unblock the Control Panel page.",
            "control-panel-revival"
        });
    }

    // 6. Per-mod host compatibility & behavioral notices
    for (const auto& mod : catalog::get_catalog()) {
        bool sel = in_selected(mod.id);
        auto it_inst = installed_mods.find(mod.id);
        bool inst = (it_inst != installed_mods.end());
        bool active = sel || (inst && it_inst->second.enabled);

        if (inst && it_inst->second.is_nuked()) {
            push_diag(r, {
                Severity::Error,
                "MOD_NUKED",
                {mod.id},
                it ? ("Mod bloccata dal catalogo: " + mod.id) : ("Mod blocked by catalog: " + mod.id),
                it ? ("Motivo Windhawk: " + it_inst->second.nuked_reason)
                   : ("Windhawk reason: " + it_inst->second.nuked_reason),
                ""
            });
        }

        if (inst && mod.requires_svchost && has_svchost_excluded(it_inst->second)) {
            push_diag(r, {
                Severity::Error,
                "SVCHOST_EXCLUDED",
                {mod.id},
                it ? ("svchost.exe escluso per " + mod.id) : ("svchost.exe excluded for " + mod.id),
                it ? "La configurazione attuale esclude svchost.exe dai processi bersaglio: questa mod richiede svchost.exe per funzionare."
                   : "Current custom target config excludes svchost.exe: this mod requires svchost.exe to start and work.",
                ""
            });
        }

        if (!active) continue;

        if (host.arch == HostArch::ARM64 && mod.arch == catalog::ArchSupport::X64Only) {
            push_diag(r, {
                Severity::Error,
                "UNSUPPORTED_ARM64",
                {mod.id},
                it ? ("Solo x64 (non compatibile con ARM64): " + mod.id) : ("x64-only (incompatible with ARM64): " + mod.id),
                it ? "Questa mod carica binari Microsoft x64 e non funziona su Windows ARM64 (viene saltata o rifiuta il caricamento)."
                   : "This mod loads x64 Microsoft binaries and is not supported on Windows ARM64 (no-op or declined load).",
                ""
            });
        }

        if (host.is_server && mod.server_unsupported) {
            push_diag(r, {
                Severity::Error,
                "UNSUPPORTED_SERVER",
                {mod.id},
                it ? ("Windows Server non supportato: " + mod.id) : ("Windows Server unsupported: " + mod.id),
                it ? "Il README ufficiale di questa mod dichiara esplicitamente che Windows Server non è supportato."
                   : "This mod's official README explicitly states that Windows Server is not supported.",
                ""
            });
        }

        if (host.is_win10_or_newer() && host.build < mod.min_win10_build) {
            if (mod.target_win11_23h2_only) {
                push_diag(r, {
                    Severity::Info,
                    "TARGET_WIN11_23H2",
                    {mod.id},
                    it ? ("Pensata per Windows 11 23H2+: " + mod.id) : ("Intended for Windows 11 23H2+: " + mod.id),
                    it ? ("Build rilevata " + std::to_string(host.build) + " (< 22631). Su Windows 10 o Win 11 21H2/22H2 questa mod normalmente non è necessaria.")
                       : ("Detected build " + std::to_string(host.build) + " (< 22631). On Windows 10 or Win 11 21H2/22H2 this mod is usually unnecessary."),
                    ""
                });
            } else {
                push_diag(r, {
                    Severity::Warning,
                    "BUILD_TOO_OLD",
                    {mod.id},
                    it ? ("Build Windows precedente al minimo: " + mod.id) : ("Windows build below minimum: " + mod.id),
                    it ? ("Build rilevata " + std::to_string(host.build) + ", richiesta almeno build " + std::to_string(mod.min_win10_build) + ".")
                       : ("Detected build " + std::to_string(host.build) + ", minimum documented build is " + std::to_string(mod.min_win10_build) + "."),
                    ""
                });
            }
        }

        if (sel) {
            if (mod.requires_svchost) {
                ++r.svchost_mod_count;
                push_diag(r, {
                    Severity::Warning,
                    "REQUIRES_SVCHOST",
                    {mod.id},
                    it ? ("Iniezione in svchost.exe: " + mod.id) : ("Injects into svchost.exe: " + mod.id),
                    it ? "Questa mod include svchost.exe tra i processi bersaglio (necessario per l'elevazione COM/UAC dell'applet). Non rimuoverlo dalle impostazioni avanzate."
                       : "This mod includes svchost.exe as a target process (required for elevated COM/UAC applet features). Keep it enabled in advanced settings.",
                    ""
                });
            }
            if (mod.requires_consent_inclusion) {
                push_diag(r, {
                    Severity::Warning,
                    "REQUIRES_CONSENT_INCLUSION",
                    {mod.id},
                    it ? "Richiede consent.exe nella lista inclusione Windhawk" : "Requires consent.exe in Windhawk inclusion list",
                    it ? "Windhawk esclude consent.exe di default. Dopo l'installazione apri Windhawk -> Impostazioni -> Avanzate -> Altre impostazioni avanzate e aggiungi \"consent.exe\" alla Process inclusion list. Scorciatoia di emergenza: Ctrl+Shift+F10 per tornare al prompt nativo."
                       : "Windhawk excludes consent.exe by default. After installing, open Windhawk -> Settings -> Advanced settings -> More advanced settings and add \"consent.exe\" to the Process inclusion list. Emergency hotkey: Ctrl+Shift+F10 returns to the native prompt.",
                    ""
                });
            }
            if (host.build >= 22000 &&
                (mod.id == "win7-network-flyout-recreation" || mod.id == "win7-action-center-recreation")) {
                push_diag(r, {
                    Severity::Info,
                    "WIN11_CLASSIC_TASKBAR_NOTE",
                    {mod.id},
                    it ? "Nota taskbar Windows 11 (mod opzionale)" : "Windows 11 taskbar note (optional mod)",
                    mod.id == "win7-network-flyout-recreation"
                        ? (it ? "Su Windows 11 il flyout dalla tray richiede una taskbar classica (StartAllBack, RetroBar o ExplorerPatcher). Le pagine del Centro connessioni di rete nel Pannello di controllo funzionano comunque."
                              : "On Windows 11, tray flyout interception requires a classic taskbar (StartAllBack, RetroBar or ExplorerPatcher). The Network and Sharing Center Control Panel enhancements still apply.")
                        : (it ? "Su Windows 11 il flyout del Centro operativo è pensato per taskbar stile Windows 10 (es. ExplorerPatcher); i link Risoluzione problemi e Ripristino nel Pannello di controllo funzionano comunque."
                              : "On Windows 11, the Action Center tray flyout works best with a Windows 10-style taskbar (e.g. ExplorerPatcher); the Security and Maintenance Control Panel links still apply."),
                    ""
                });
            }
            if (mod.no_crash_guard_legacy_bin) {
                push_diag(r, {
                    Severity::Warning,
                    "NO_CRASH_GUARD",
                    {mod.id},
                    it ? ("Binario Win 7 in-process senza crash guard: " + mod.id) : ("In-process Win 7 binary without crash guard: " + mod.id),
                    it ? "Esegue intl.cpl (NT 6.1, 2010) dentro explorer.exe/control.exe senza gestore SEH: un eventuale fault hardware può riavviare Explorer."
                       : "Runs intl.cpl (NT 6.1, 2010) inside explorer.exe/control.exe without a crash guard: a hardware fault can restart Explorer.",
                    ""
                });
            }
            if (mod.persistent_user_changes) {
                push_diag(r, {
                    Severity::Info,
                    "PERSISTENT_CHANGES",
                    {mod.id},
                    it ? ("Modifiche persistenti al salvataggio: " + mod.id) : ("Persistent changes when saving: " + mod.id),
                    mod.id == "win7-default-programs-applet-restorer"
                        ? (it ? "La registrazione dell'applet è reversibile, ma salvare un'associazione file/URL scrive direttamente la chiave HKCU UserChoice (permane dopo la disattivazione; UCPD può bloccare protocolli protetti)."
                              : "Applet registration is reversible, but saving a file/URL association writes directly to HKCU UserChoice (persists after disable; Windows UCPD may reject protected links).")
                        : (it ? "La registrazione dell'applet è reversibile, ma premere Applica aggiorna intenzionalmente le preferenze Posizione di sistema (permangono dopo la disattivazione)."
                              : "Applet registration is reversible, but clicking Apply intentionally updates system Location preferences (persists after disable)."),
                    ""
                });
            }
            if (mod.cosmetic_only) {
                push_diag(r, {
                    Severity::Info,
                    "COSMETIC_ONLY",
                    {mod.id},
                    it ? ("Solo estetica: " + mod.id) : ("Cosmetic only: " + mod.id),
                    it ? "Ripristina la pagina visiva di Gruppo Home, ma i servizi di rete sottostanti sono stati rimossi da Windows 10 1803+."
                       : "Restores the visual HomeGroup page only; underlying networking services were removed in Windows 10 1803+.",
                    ""
                });
            }
            if (mod.downloads_ms_symbols) {
                ++r.symbol_dl_mod_count;
            }
        }
    }

    if (r.symbol_dl_mod_count > 0) {
        push_diag(r, {
            Severity::Info,
            "FIRST_RUN_SYMBOL_DL",
            {},
            it ? ("Download Microsoft al primo avvio (" + std::to_string(r.symbol_dl_mod_count) + " mod)")
               : ("First-run Microsoft download (" + std::to_string(r.symbol_dl_mod_count) + " mods)"),
            it ? "Le mod contrassegnate scaricano al primo utilizzo le DLL Microsoft originali da msdl.microsoft.com (HTTPS), verificate tramite SHA-256 fisso e salvate nella cache privata della mod (offline in seguito)."
               : "Marked mods download original Microsoft DLLs on first run from msdl.microsoft.com (HTTPS), verified with pinned SHA-256 hashes and cached privately for offline reuse.",
            ""
        });
    }

    return r;
}

std::vector<Diagnostic> diagnostics_for_mod(const AnalysisReport& report, const std::string& mod_id) {
    std::vector<Diagnostic> out;
    for (const auto& d : report.items) {
        if (std::find(d.mod_ids.begin(), d.mod_ids.end(), mod_id) != d.mod_ids.end()) {
            out.push_back(d);
        }
    }
    return out;
}

std::string mod_warning_badge(const catalog::ModEntry& mod,
                              const AnalysisReport& report,
                              const std::map<std::string, cli::InstalledModState>& installed_mods,
                              i18n::Lang lang,
                              Severity& out_max_severity) {
    const bool it = (lang == i18n::Lang::IT);
    out_max_severity = Severity::Info;
    std::vector<std::string> tags;

    auto ds = diagnostics_for_mod(report, mod.id);
    bool has_conflict = false;
    bool has_err = false;
    bool has_companion = false;
    for (const auto& d : ds) {
        if (d.severity == Severity::Error) {
            out_max_severity = Severity::Error;
            has_err = true;
        } else if (d.severity == Severity::Warning && out_max_severity != Severity::Error) {
            out_max_severity = Severity::Warning;
        }
        if (text::starts_with(d.code, "CONFLICT_") || text::starts_with(d.code, "OVERLAP_") || d.code == "EXTERNAL_FAMILY_INSTALLED") {
            has_conflict = true;
        }
        if (d.code == "COMPANION_CONTROL_PANEL_REVIVAL") {
            has_companion = true;
        }
    }
    if (has_err) {
        tags.push_back(it ? "Incomp./Blocco" : "Blocked/Incomp.");
    } else if (has_conflict) {
        tags.push_back(it ? "Sovrapp." : "Overlap");
    }
    if (has_companion) {
        tags.push_back("+Revival");
    }
    if (mod.requires_svchost) {
        tags.push_back("svchost");
        if (out_max_severity == Severity::Info) out_max_severity = Severity::Warning;
    }
    if (mod.requires_consent_inclusion) {
        tags.push_back("consent.exe");
        if (out_max_severity == Severity::Info) out_max_severity = Severity::Warning;
    }
    if (mod.no_crash_guard_legacy_bin) {
        tags.push_back(it ? "no-guard" : "no-guard");
        if (out_max_severity == Severity::Info) out_max_severity = Severity::Warning;
    }
    if (mod.persistent_user_changes) {
        tags.push_back(it ? "Reg. utente" : "User reg.");
    }
    if (mod.cosmetic_only) {
        tags.push_back(it ? "Estetica" : "Cosmetic");
    }
    if (mod.downloads_ms_symbols) {
        tags.push_back("MS-DL");
    }
    auto it_inst = installed_mods.find(mod.id);
    if (it_inst != installed_mods.end() && it_inst->second.is_nuked()) {
        out_max_severity = Severity::Error;
        tags.insert(tags.begin(), "NUKED");
    }
    if (tags.empty()) {
        return it ? "OK" : "OK";
    }
    return text::join(tags, ", ");
}

} // namespace cpl::conflicts
