#include "mod_catalog.h"

namespace cpl::catalog {

const std::vector<ModEntry>& get_catalog() {
    static const std::vector<ModEntry> kMods = {
        {
            "win7-legacy-applet-restorer",
            "Windows Vista/7 Legacy Applet Restorer",
            {"Ripristino applet legacy Vista/7", "Windows Vista/7 Legacy Applet Restorer"},
            "3.2.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-legacy-applet-restorer",
            Category::ClassicApplet,
            ArchSupport::X64AndArm64,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe"},
            false, false, false, false, false,
            true, true, true,
            "control.exe",
            {"Win 10/11 (x64)", "Win 10/11 (x64)"},
            {"Win 10 1809/21H2, Win 11 24H2/25H2", "Win 10 1809/21H2, Win 11 24H2/25H2"},
            {
                "Ripristina Personalizzazione, Icone area notifica, Connessioni di rete, Stampanti e fax, BitLocker, Tablet PC, Sintesi vocale, iSCSI, Controller di gioco, File offline e link della vista Categorie.",
                "Restores Personalization, Notification Area Icons, Network Connections, Printers and Faxes, BitLocker, Tablet PC, Text to Speech, iSCSI, Game Controllers, Offline Files, and Category View task links."
            },
            {
                "Patch reversibili in memoria senza modificare file di sistema. Include opzione per nascondere voci obsolete (Windows To Go, Infrarossi, Cartelle di lavoro, Company Settings Sync), navigazione in-place per Sfondo desktop e Colore finestre, e i 3 link classici sotto Aspetto e personalizzazione (Cambia tema, Cambia sfondo, Modifica risoluzione). L'opzione \"Unhide legacy applets\" (attiva di default) mostra le applet reali nascoste da Windows mantenendo le voci virtuali come fallback.",
                "Reversible in-memory patches without altering system files. Optionally suppresses obsolete entries (Windows To Go, Infrared, Work Folders, Company Settings Sync), keeps Desktop Background and Window Color navigation inside Control Panel, and restores the 3 classic Appearance and Personalization home links. \"Unhide legacy applets\" (on by default) unhides native Windows applets while keeping virtual entries as fallback."
            },
            {
                "Nessun download esterno di DLL Microsoft richiesto.",
                "No external Microsoft DLL download required."
            },
            {
                "Opzioni: Unhide legacy applets, navigazione in-place Personalizzazione, link classici Categorie, soppressione voci obsolete, HomeGroup (disattivo di default).",
                "Settings: Unhide legacy applets, in-place Personalization navigation, classic Category task links, suppress obsolete items, HomeGroup (disabled by default)."
            },
            {
                "NON usare insieme a \"restore-classic-cpls\" (Anixx): iniettano gli stessi CLSID. Su Win 11, per HomeGroup usare \"win11-home-group-restorer\".",
                "DO NOT enable together with \"restore-classic-cpls\" (Anixx): identical CLSID conflict. On Win 11, use \"win11-home-group-restorer\" for HomeGroup."
            }
        },
        {
            "win7-display-control-panel-restorer",
            "Classic Display Control Panel Restorer",
            {"Schermo e Risoluzione schermo classici", "Classic Display Control Panel Restorer"},
            "1.1.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-display-control-panel-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe", "rundll32.exe"},
            false, true, false, false, false,
            true, true, true,
            "shell:::{C555438B-3C23-4769-A71F-B6D3D9B6053A}",
            {"Win 10/11 (solo x64)", "Win 10/11 (x64 only)"},
            {"Win 10 1809/21H2, Win 11 24H2/25H2", "Win 10 1809/21H2, Win 11 24H2/25H2"},
            {
                "Ripristina le pagine classiche Schermo e Risoluzione schermo (layout Win 7 con DPI 100/125/150/200%, orientamento, Rileva/Identifica).",
                "Restores classic Display and Screen Resolution Control Panel pages (Win 7 layout with DPI presets, orientation, Detect/Identify)."
            },
            {
                "Usa il componente originale Display di Windows 10 1511 (10.0.10586.0) isolato nella cartella privata della mod, con breadcrumb completo \"Schermo > Risoluzione schermo\", barra laterale classica, preset DPI funzionanti e rotazione tramite ChangeDisplaySettingsExW/SetDisplayConfig. Supporta 10 lingue incluso l'italiano. Limitazioni note: la combobox interna all'anteprima schermo non funziona; il link Lente di ingrandimento è solo estetico.",
                "Uses Microsoft's Windows 10 1511 Display provider (10.0.10586.0) privately in mod storage, with full breadcrumb \"Display > Screen Resolution\", classic sidebar links, working DPI presets, and display rotation via ChangeDisplaySettingsExW/SetDisplayConfig. Supports 10 languages including Italian and English. Known limits: combobox inside screen preview is non-functional; Magnifier link is decorative."
            },
            {
                "Al primo avvio scarica la DLL Display di Win 10 1511 da server simboli Microsoft, verificata con SHA-256 fisso e FileIdInfo, poi riutilizzata offline.",
                "First run downloads Win 10 1511 Display DLL from Microsoft Symbol Server, verified with pinned SHA-256 and FileIdInfo, then cached offline."
            },
            {
                "10 lingue (auto/IT/EN/...), link sidebar, redirect desk.cpl e ms-settings:display, riga Orientamento opzionale, conservazione cache.",
                "10 languages (auto/EN/IT/...), sidebar task links, desk.cpl and ms-settings:display redirects, optional Orientation row, cache retention."
            },
            {
                "Solo x64 (su ARM64 si disattiva in modo pulito). Se usi anche \"settings-to-control-panel\", disattiva \"Redirect Display Pages\" in quest'ultima.",
                "x64-only (clean no-op on ARM64). If paired with \"settings-to-control-panel\", disable \"Redirect Display Pages\" there."
            }
        },
        {
            "performance-info-tools-restorer",
            "Performance Information and Tools Restorer",
            {"Informazioni e strumenti prestazioni (WEI)", "Performance Information and Tools Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/performance-info-tools-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe"},
            false, true, false, false, false,
            true, true, true,
            "shell:::{78F3955E-3B90-4184-BD14-5397C15F1EFC}",
            {"Win 10/11 (solo x64)", "Win 10/11 (x64 only)"},
            {"Win 10 21H2/22H2, Win 11 24H2/25H2", "Win 10 21H2/22H2, Win 11 24H2/25H2"},
            {
                "Ripristina la pagina Indice prestazioni Windows (CPU, RAM, grafica, disco) con 3 skin selezionabili: Vista, Windows 7 e Windows 8.",
                "Restores the classic Windows Experience Index (WEI) page (CPU, RAM, graphics, disk) with 3 selectable skins: Vista, Windows 7, and Windows 8."
            },
            {
                "Usa PerfCenterCPL.dll di Windows 8 con virtualizzazione del registro completamente in memoria (nessuna chiave scritta su disco). Tutte le 147 stringhe sono incorporate per 10 lingue incluso l'italiano. Nota: la skin Windows 7 è estetica e mantiene la scala punteggi Windows 8 (fino a 9.9). Se appare \"non classificato\", eseguire `winsat formal` come amministratore collegati alla corrente.",
                "Uses Windows 8 PerfCenterCPL.dll with fully in-memory registry virtualization (nothing written to real registry). All 147 page strings are embedded in 10 languages including English and Italian. Note: Windows 7 skin is visual and keeps the Windows 8 score range (up to 9.9). For unrated scores, run `winsat formal` elevated on AC power."
            },
            {
                "Al primo avvio scarica in background PerfCenterCPL.dll da server simboli Microsoft (verificata SHA-256 + FileIdInfo), poi funziona offline.",
                "First run downloads PerfCenterCPL.dll in background from Microsoft Symbol Server (SHA-256 + FileIdInfo verified), then works offline."
            },
            {
                "Skin: win8 (default), win7, vista. 10 lingue incorporate, forceTranslations, keepFilesOnDisable.",
                "Skins: win8 (default), win7, vista. 10 embedded languages, forceTranslations, keepFilesOnDisable."
            },
            {
                "Solo x64 (rifiuta ARM64 all'avvio). Totalmente reversibile; la valutazione non è disponibile a batteria.",
                "x64-only (declines to start on ARM64). Fully reversible; assessment unavailable on battery."
            }
        },
        {
            "windows-update-control-panel-restorer",
            "Windows Update Control Panel Page Restorer",
            {"Windows Update classico (Win 7 / 8.1)", "Windows Update Control Panel Page Restorer"},
            "1.1.0",
            "babamohammed",
            "https://windhawk.net/mods/windows-update-control-panel-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe"},
            false, true, false, false, false,
            true, true, true,
            "control.exe /name Microsoft.WindowsUpdate",
            {"Win 10/11 (solo x64)", "Win 10/11 (x64 only)"},
            {"Win 10 1809/21H2, Win 11 24H2/25H2", "Win 10 1809/21H2, Win 11 24H2/25H2"},
            {
                "Ripristina la pagina classica di Windows Update nel Pannello di controllo con stato reale, ricerca aggiornamenti e skin Win 7 / 8.1.",
                "Restores the classic Control Panel Windows Update page with real-time status, live update search, and Windows 7 / 8.1 skins."
            },
            {
                "Combina l'interfaccia wucltux.dll di Windows 8.1 con il backend Windows Update moderno (chiavi volatili in memoria, nessun file di sistema toccato). Il link \"Controlla aggiornamenti\" esegue una ricerca online reale filtrata in modo conservativo (allineata a Impostazioni). L'installazione effettiva degli aggiornamenti e la modifica delle opzioni restano gestite dall'app Impostazioni moderna.",
                "Combines Windows 8.1 wucltux.dll UI with the modern Windows Update backend (in-memory volatile keys, no system files modified). \"Check for updates\" runs a real conservative online scan matching the Settings app. Actual update installation and changing settings remain delegated to the modern Settings app."
            },
            {
                "Al primo avvio scarica wucltux.dll (Win 8.1) da Microsoft Symbol Server, verificata SHA-256 e tipo PE. La voce appare subito anche offline.",
                "First run downloads wucltux.dll (Win 8.1) from Microsoft Symbol Server, verified by pinned SHA-256 and PE machine type. Entry appears immediately even offline."
            },
            {
                "Skin: windows7 (default) o windows81; 11 lingue incluso italiano; banner aggiornamenti disponibili; FAQ integrate.",
                "Skins: windows7 (default) or windows81; 11 languages including English/Italian; available-updates banner; built-in FAQ."
            },
            {
                "Vista impostazioni in sola lettura; l'installazione degli aggiornamenti apre l'app Impostazioni.",
                "Settings page is read-only; installing updates opens the modern Settings app."
            }
        },
        {
            "win7-intl-control-panel-restorer",
            "Windows 7 Region and Language Restorer",
            {"Paese e lingua classico (intl.cpl Win 7)", "Windows 7 Region and Language Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-intl-control-panel-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "amd64",
            10240, false, true,
            {"explorer.exe", "control.exe", "rundll32.exe"},
            false, true, true, false, false,
            true, false, false,
            "control.exe intl.cpl",
            {"Win 10/11 x64 (no Server)", "Win 10/11 x64 (no Server)"},
            {"Win 10 21H2, Win 11 24H2/25H2", "Win 10 21H2, Win 11 24H2/25H2"},
            {
                "Ripristina il dialogo classico \"Paese e lingua\" di Windows 7 (4 schede: Formati, Località, Tastiere e lingue, Opzioni di amministrazione).",
                "Restores the classic Windows 7 \"Region and Language\" dialog with all 4 tabs: Formats, Location, Keyboards and Languages, and Administrative."
            },
            {
                "Esegue i binari originali Windows 7 (intl.cpl e input.dll, NT 6.1) attraverso un layer di compatibilità in-process, con supporto Per-Monitor DPI e 20 lingue incorporate. Tutte le modifiche applicate usano controlli standard di Windows. L'installazione di nuove lingue di visualizzazione non è disponibile (richiedeva componenti esclusivi di Win 7).",
                "Runs original Windows 7 binaries (intl.cpl and input.dll, NT 6.1) via an in-process compatibility layer with per-monitor DPI awareness and 20 embedded languages. Applied changes use standard Windows APIs. Display-language pack installation is unavailable."
            },
            {
                "Al primo avvio scarica intl.cpl e input.dll (circa 620 KB) da Microsoft Symbol Server, verificati per dimensione e SHA-256.",
                "First run downloads intl.cpl and input.dll (~620 KB) from Microsoft Symbol Server, verified by size and SHA-256."
            },
            {
                "20 lingue (auto/IT/EN/...), redirectSettings (off di default: reindirizza ms-settings:regionlanguage e regionformatting).",
                "20 languages (auto/EN/IT/...), redirectSettings (off by default: redirects ms-settings:regionlanguage and regionformatting)."
            },
            {
                "ATTENZIONE STABILITÀ: esegue intl.cpl NT 6.1 (2010) in-process SENZA crash guard (un fault hardware può riavviare Explorer). NON supporta ARM64 né Windows Server. Non attivare il redirect intl.cpl anche in \"language-applet-restorer\".",
                "STABILITY NOTICE: runs NT 6.1 intl.cpl (2010) in-process WITHOUT a crash guard (a hardware fault may restart Explorer). ARM64 and Windows Server are NOT supported. Do not enable intl.cpl redirect in both this mod and \"language-applet-restorer\"."
            }
        },
        {
            "win7-user-account-page-restorer",
            "Windows 7 User Account Page Restorer",
            {"Account utente classico (usercpl.dll Win 7)", "Windows 7 User Account Page Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-user-account-page-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            14393, false, false,
            {"explorer.exe"},
            false, true, false, false, false,
            true, true, true,
            "control.exe /name Microsoft.UserAccounts",
            {"Win 10 1607+/11 (solo x64)", "Win 10 1607+/11 (x64 only)"},
            {"Win 10 21H2, Win 11 24H2", "Win 10 21H2, Win 11 24H2"},
            {
                "Ripristina la pagina originale Account utente di Windows 7 con cornice immagine in vetro, gestione account e barra attività laterale.",
                "Restores the original Windows 7 User Accounts page with the glass picture frame, account management, and classic left task pane."
            },
            {
                "Usa usercpl.dll 6.1.7600.16385 con motore DirectUI Windows 7 (dui70.dll) e nessuna modifica a System32 o al registro. Traduce le interfacce account verso Windows 10/11. Nota: la rimozione account è disabilitata (apre Impostazioni > Account > Altri utenti); la creazione di un account locale esegue `net.exe user /add` elevato (possibile secondo UAC); l'account Guest non è supportato su Windows moderno.",
                "Uses genuine usercpl.dll 6.1.7600.16385 on Windows 7 DirectUI (dui70.dll) with no System32 or registry modifications. Translates account COM interfaces to Windows 10/11. Note: account deletion redirects to Settings > Accounts > Other users; creating a local account invokes elevated `net.exe user /add`; Guest account is unsupported on modern Windows."
            },
            {
                "Al primo avvio scarica 4 file (~2 MB) da msdl.microsoft.com: usercpl.dll, dui70.dll, shacct.dll (solo bitmap cornice), duser.dll (solo CSS), tutti verificati SHA-256.",
                "First run downloads 4 files (~2 MB) from msdl.microsoft.com: usercpl.dll, dui70.dll, shacct.dll (frame bitmap only), duser.dll (stylesheet only), all SHA-256 pinned."
            },
            {
                "6 lingue (EN, IT, FR, ES, PT, DE), nome utente generico opzionale, link ID online/impronte opzionali, conservazione cache.",
                "6 languages (EN, IT, FR, ES, PT, DE), optional generic username display, optional legacy online ID/fingerprint links, cache retention."
            },
            {
                "Richiede Windows 10 1607+ o Windows 11 x64. Solo x64.",
                "Requires Windows 10 1607+ or Windows 11 x64. x64-only."
            }
        },
        {
            "win11-home-group-restorer",
            "Windows 11 HomeGroup Page Restorer",
            {"Gruppo Home (solo estetico)", "Windows 11 HomeGroup Page Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/win11-home-group-restorer",
            Category::VisualExtra,
            ArchSupport::X64Only,
            "x86-64",
            17134, false, false,
            {"explorer.exe", "control.exe"},
            false, true, false, false, true,
            false, false, true,
            "shell:::{67CA7650-96E6-4FDD-BB43-A8E774F73A57}",
            {"Win 10 1803+/11 (cosmetica)", "Win 10 1803+/11 (cosmetic)"},
            {"Win 11 24H2/25H2", "Win 11 24H2/25H2"},
            {
                "Ripristina la pagina classica Gruppo Home nel Pannello di controllo su Windows 11 / 10 1803+ (ripristino SOLO estetico).",
                "Restores the classic HomeGroup Control Panel page on Windows 11 / 10 1803+ (COSMETIC restoration only)."
            },
            {
                "Compagno di \"Windows Vista/7 Legacy Applet Restorer\" per i sistemi in cui Microsoft ha rimosso la pagina Gruppo Home. Usa hgcpl.dll originale con virtualizzazione del registro volatile e 25 lingue incorporate (249 stringhe). Previene automaticamente voci duplicate cedendo il CLSID {67CA7650-96E6-4FDD-BB43-A8E774F73A57} se già registrato.",
                "Companion to \"Windows Vista/7 Legacy Applet Restorer\" on systems where HomeGroup was stripped. Uses original hgcpl.dll with volatile registry virtualization and 25 embedded languages (249 strings). Automatically yields CLSID {67CA7650-96E6-4FDD-BB43-A8E774F73A57} to avoid duplicates."
            },
            {
                "Al primo avvio scarica hgcpl.dll da Microsoft Symbol Server, verificata con SHA-256 e FileIdInfo.",
                "First run downloads hgcpl.dll from Microsoft Symbol Server, verified via SHA-256 and FileIdInfo."
            },
            {
                "25 lingue (auto/IT/EN/...), keepFilesOnDisable, enableAdvancedWriter (COM writer opzionale).",
                "25 languages (auto/EN/IT/...), keepFilesOnDisable, enableAdvancedWriter (optional COM writer)."
            },
            {
                "SOLO COSMETICA: i servizi di rete HomeGroupListener/HomeGroupProvider sono stati rimossi da Microsoft in Win 10 1803+. La condivisione reale non funziona.",
                "COSMETIC ONLY: HomeGroupListener/HomeGroupProvider networking services were removed in Win 10 1803+. Actual HomeGroup sharing does not work."
            }
        },
        {
            "win8-family-safety-applet-restorer",
            "Windows 7/8/8.1 Parental Controls / Family Safety Applet Restorer",
            {"Controllo genitori / Family Safety", "Parental Controls / Family Safety Restorer"},
            "1.1.0",
            "babamohammed",
            "https://windhawk.net/mods/win8-family-safety-applet-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe", "dllhost.exe", "svchost.exe"},
            true, true, false, false, false,
            false, false, false,
            "control.exe /name Microsoft.ParentalControls",
            {"Win 10/11 x64 (usa svchost)", "Win 10/11 x64 (uses svchost)"},
            {"Win 10/11 x64", "Win 10/11 x64"},
            {
                "Ripristina l'applet Family Safety (Win 8/8.1) con skin opzionale Windows 7 (\"Controllo genitori\" + icona classica).",
                "Restores the legacy Family Safety applet (Win 8/8.1) with an optional Windows 7 skin (\"Parental Controls\" + classic icon)."
            },
            {
                "Appare sotto \"Account utente\" nella vista Categorie. Include 2 skin: Windows 8/8.1 (Family Safety, predefinita) e Windows 7 (rinomina in \"Controllo genitori\" e applica l'icona Win 7 tramite file risorse separato senza alterare i binari Microsoft). Il primo caricamento può richiedere fino a un minuto per scaricare i file.",
                "Appears under \"User Accounts\" in Category view. Includes 2 skins: Windows 8/8.1 (Family Safety, default) and Windows 7 (renames to \"Parental Controls\" and uses the Win 7 icon via a separate resource module). First load may take up to a minute while downloading dependencies."
            },
            {
                "Al primo avvio scarica i binari Microsoft originali da msdl.microsoft.com, verificati SHA-256.",
                "First run downloads original Microsoft binaries from msdl.microsoft.com, verified by pinned SHA-256."
            },
            {
                "Skin: win8 (default) o win7 (Controllo genitori). 6 lingue (EN, IT, FA, ES, FR, PT), forceTranslations, keepFilesOnDisable.",
                "Skins: win8 (default) or win7 (Parental Controls). 6 languages (EN, IT, FA, ES, FR, PT), forceTranslations, keepFilesOnDisable."
            },
            {
                "RICHIEDE svchost.exe: non rimuovere svchost.exe dai processi bersaglio della mod o non funzionerà.",
                "REQUIRES svchost.exe: keep svchost.exe included in the mod's target processes or it will not work."
            }
        },
        {
            "language-applet-restorer",
            "Language Applet Restorer",
            {"Applet Lingua (Windows 8 / 10 1709)", "Language Applet Restorer"},
            "1.0.0",
            "AdmXP8",
            "https://windhawk.net/mods/language-applet-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            16299, false, false,
            {"explorer.exe", "rundll32.exe", "control.exe"},
            false, true, false, false, false,
            true, true, true,
            "control.exe /name Microsoft.Language",
            {"Win 10 1709+/11 (solo x64)", "Win 10 1709+/11 (x64 only)"},
            {"Win 10 1709+, Win 11 x64", "Win 10 1709+, Win 11 x64"},
            {
                "Ripristina l'applet \"Lingua\" di Windows 8 / 10 1709 e, opzionalmente, intl.cpl di Windows 10 1709.",
                "Restores the classic Control Panel \"Language\" applet from Windows 10 1709 (and optionally 1709 Region intl.cpl)."
            },
            {
                "Non scrive nel registro dell'utente: utilizza hook virtuali con un hive privato vuoto (vreg-<pid>.hiv tramite RegLoadAppKeyW, eliminato allo scaricamento) e oscura in memoria una sola stringa nella lista nascosta di shell32.dll. I componenti del 2017 girano dentro explorer.exe (un eventuale crash riavvia Explorer).",
                "Writes nothing to the user registry: serves virtual keys backed by a private empty hive (vreg-<pid>.hiv via RegLoadAppKeyW, removed on unload) and blanks one entry in shell32.dll's in-memory hide list. Note: 2017 components execute inside explorer.exe."
            },
            {
                "Al primo avvio scarica 5 file di Win 10 1709 (~3,7 MB) da msdl.microsoft.com: intl.cpl, UserLanguagesCpl.dll, WinLangdb.dll, Bcp47Langs.dll, dui70.dll (SHA-256 verificati).",
                "First run downloads 5 Win 10 1709 files (~3.7 MB) from msdl.microsoft.com: intl.cpl, UserLanguagesCpl.dll, WinLangdb.dll, Bcp47Langs.dll, dui70.dll (SHA-256 pinned)."
            },
            {
                "6 lingue (EN, IT, FA, ES, FR, PT), forceTranslations, keepFilesOnDisable, redirectIntlCpl (off di default).",
                "6 languages (EN, IT, FA, ES, FR, PT), forceTranslations, keepFilesOnDisable, redirectIntlCpl (off by default)."
            },
            {
                "Solo x64 (no ARM64). Se usi anche \"win7-intl-control-panel-restorer\", lascia DISATTIVO \"redirectIntlCpl\" qui per evitare conflitti su intl.cpl.",
                "x64-only (no ARM64). If paired with \"win7-intl-control-panel-restorer\", leave \"redirectIntlCpl\" OFF to avoid intl.cpl hook conflicts."
            }
        },
        {
            "win81-location-settings-restorer",
            "Windows 7/8.1 Location Settings Applet Restorer",
            {"Impostazioni posizione (Win 7 / 8.1)", "Location Settings Applet Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/win81-location-settings-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe", "rundll32.exe"},
            false, true, false, true, false,
            true, true, true,
            "control.exe /name Microsoft.LocationSettings",
            {"Win 10/11 (solo x64)", "Win 10/11 (x64 only)"},
            {"Win 10/11 x64", "Win 10/11 x64"},
            {
                "Ripristina l'applet classica Impostazioni posizione (Win 8.1) con traduzioni Microsoft autentiche e link laterali stile Win 7 opzionali.",
                "Restores the classic Windows 8.1 Location Settings applet with authentic Microsoft translations and optional Win 7 left-pane links."
            },
            {
                "Appare sotto \"Hardware e suoni\", nella vista Icone e nella ricerca del Pannello di controllo. La registrazione dell'applet è completamente virtuale e reversibile. È supportato l'accesso diretto tramite `control /name Microsoft.LocationSettings` o `shell:::{E9950154-C418-419e-A90A-20C5287AE24B}`.",
                "Appears under \"Hardware and Sound\", Icons view, and Control Panel search. Applet registration is fully virtual and reversible. Direct access via `control /name Microsoft.LocationSettings` or `shell:::{E9950154-C418-419e-A90A-20C5287AE24B}`."
            },
            {
                "Al primo avvio scarica da msdl.microsoft.com: sensorscpl.dll e dui70.dll (Win 8.1 x64) + foglio di stile duser.dll (Win 7 x64), verificati SHA-256.",
                "First run downloads from msdl.microsoft.com: Win 8.1 x64 sensorscpl.dll & dui70.dll + Win 7 x64 duser.dll stylesheet, SHA-256 verified."
            },
            {
                "6 lingue autentiche Win 8.1 (EN, IT, FR, ES, PT, DE), link categoria, link navigazione Win 7 (off di default), keepDownloadedFiles.",
                "6 authentic Win 8.1 languages (EN, IT, FR, ES, PT, DE), category task links, Win 7 nav links (off by default), keepDownloadedFiles."
            },
            {
                "Solo x64. MODIFICA PERSISTENTE SU APPLICA: premere Applica dentro l'applet aggiorna intenzionalmente le preferenze Posizione di Windows (tramite SystemSettingsAdminFlows.exe / ConsentStore); tali scelte restano dopo la disattivazione della mod.",
                "x64-only. PERSISTENT ON APPLY: clicking Apply inside the applet intentionally updates Windows Location privacy settings (via SystemSettingsAdminFlows.exe / ConsentStore); those changes persist after disabling the mod."
            }
        },
        {
            "win7-biometric-devices-restorer",
            "Windows 7 Biometric Devices Applet Restorer",
            {"Dispositivi biometrici (Win 7)", "Biometric Devices Applet Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-biometric-devices-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe", "dllhost.exe", "svchost.exe"},
            true, true, false, false, false,
            false, false, false,
            "control.exe /name Microsoft.BiometricDevices",
            {"Win 10/11 x64 (usa svchost)", "Win 10/11 x64 (uses svchost)"},
            {"Win 11 24H2 (x64)", "Win 11 24H2 (x64)"},
            {
                "Ripristina l'applet classica Dispositivi biometrici di Windows 7 con traduzioni autentiche Win 7 SP1.",
                "Restores the classic Windows 7 Biometric Devices Control Panel applet with authentic Win 7 SP1 translations."
            },
            {
                "Appare sotto \"Hardware e suoni\" e nella ricerca. In `svchost.exe` si attiva ESCLUSIVAMENTE negli host dei servizi RpcSs, DcomLaunch e Appinfo per fornire in memoria le registrazioni COM/UAC necessarie alla pagina elevata \"Modifica impostazioni biometriche\" (nessuna scrittura sul registro reale).",
                "Appears under \"Hardware and Sound\" and search. Inside `svchost.exe` it activates ONLY in hosts running RpcSs, DcomLaunch, and Appinfo to virtually serve COM/UAC elevation registrations for \"Change biometric settings\" (no real registry writes)."
            },
            {
                "Al primo avvio scarica da msdl.microsoft.com: biocpl.dll, dui70.dll e duser.dll (Win 7 x64), verificati per dimensione e SHA-256. Riprova automaticamente se offline.",
                "First run downloads from msdl.microsoft.com: biocpl.dll, dui70.dll, and duser.dll (Win 7 x64), verified by size and SHA-256. Auto-retries if offline."
            },
            {
                "6 lingue autentiche Win 7 SP1 (EN, IT, FR, ES, PT, DE), link attività categoria, keepDownloadedFiles.",
                "6 authentic Win 7 SP1 languages (EN, IT, FR, ES, PT, DE), category task links, keepDownloadedFiles."
            },
            {
                "Solo x64. RICHIEDE svchost.exe nei processi bersaglio per avviarsi correttamente.",
                "x64-only. REQUIRES svchost.exe in the mod's target processes to start and work properly."
            }
        },
        {
            "win7-default-programs-applet-restorer",
            "Windows 7 Default Programs Restorer",
            {"Programmi predefiniti classici (sud.dll)", "Windows 7 Default Programs Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-default-programs-applet-restorer",
            Category::ClassicApplet,
            ArchSupport::X64Only,
            "x86-64",
            14393, false, false,
            {"explorer.exe"},
            false, true, false, true, false,
            true, true, true,
            "control.exe /name Microsoft.DefaultPrograms",
            {"Win 10 1607+/11 (solo x64)", "Win 10 1607+/11 (x64 only)"},
            {"Win 10 1607+ (patch 19041-19045), Win 11 x64", "Win 10 1607+ (19041-19045 patch), Win 11 x64"},
            {
                "Ripristina le pagine classiche di Programmi predefiniti (Imposta programmi predefiniti, Associa tipi di file/protocolli, Accesso ai programmi).",
                "Restores classic Default Programs pages (Set your default programs, Associate file types/protocols, Set program access and computer defaults)."
            },
            {
                "Usa l'originale sud.dll di Windows 10 1607 (KB3216755) con dui70.dll 1703 e ComputerDefaults.exe 1607 in copie private (nessun file di sistema sostituito). Richiede inoltre i simboli Windhawk per le patch di compatibilità. Su Windows 11 23H2+, se l'apertura reindirizza a Impostazioni, installare e attivare \"Control Panel Revival\".",
                "Uses Microsoft's original Windows 10 1607 sud.dll (KB3216755) with 1703 dui70.dll and 1607 ComputerDefaults.exe as private copies (no system files replaced). Also uses Windhawk symbols for compatibility hooks. On Windows 11 23H2+, install and enable \"Control Panel Revival\" to stop redirect to Settings."
            },
            {
                "Al primo avvio scarica da msdl.microsoft.com: sud.dll (10.0.14393.726), dui70.dll (10.0.15063.1155), ComputerDefaults.exe (1607), tutti verificati SHA-256.",
                "First run downloads from msdl.microsoft.com: sud.dll (10.0.14393.726), dui70.dll (10.0.15063.1155), ComputerDefaults.exe (1607), all SHA-256 pinned."
            },
            {
                "7 lingue (EN, IT, DE, ES, FR, PT-BR, RU), opzioni per nascondere app UWP/Store, override icone, keepDownloadedFiles.",
                "7 languages (EN, IT, DE, ES, FR, PT-BR, RU), hide system/Store UWP apps options, icon overrides, keepDownloadedFiles."
            },
            {
                "Win 11 23H2+: richiede \"control-panel-revival\". MODIFICA PERSISTENTE: salvare un'associazione scrive direttamente la chiave HKCU UserChoice (non viene annullata disattivando la mod; il driver UCPD di Windows può bloccare/ripristinare protocolli protetti come http/https).",
                "Win 11 23H2+: companion \"control-panel-revival\" required. PERSISTENT WRITE: saving an association writes directly to HKCU UserChoice (persists after disable; Windows UCPD may reject/reset protected associations like http/https)."
            }
        },
        {
            "classic-taskbar-properties",
            "Classic Taskbar and Start Menu Properties",
            {"Proprietà barra delle applicazioni e menu Start", "Classic Taskbar & Start Menu Properties"},
            "3.5.0",
            "babamohammed",
            "https://windhawk.net/mods/classic-taskbar-properties",
            Category::ClassicApplet,
            ArchSupport::Any64,
            "",
            10240, false, false,
            {"explorer.exe"},
            false, false, false, false, false,
            true, true, true,
            "ms-settings:taskbar",
            {"Win 10 / Win 11 (x64/ARM64)", "Win 10 / Win 11 (x64/ARM64)"},
            {"Win 10 1809/21H2, Win 11 23H2/24H2", "Win 10 1809/21H2, Win 11 23H2/24H2"},
            {
                "Ricrea la classica finestra di dialogo \"Proprietà barra delle applicazioni e menu Start\" di Windows 7 (schede Barra delle applicazioni, Menu Start, Barre degli strumenti).",
                "Recreates the classic Windows 7 \"Taskbar and Start Menu Properties\" dialog (Taskbar, Start Menu, and Toolbars tabs)."
            },
            {
                "Intercetta ms-settings:taskbar in explorer.exe per aprire la finestra classica in stile Windows 7. Permette di bloccare o nascondere automaticamente la barra, usare icone piccole, impostare il raggruppamento dei pulsanti su tutti i monitor (TaskbarGlomLevel e MMTaskbarGlomLevel), configurare Aero Peek, posizionare la barra in alto o in basso, gestire le barre degli strumenti Indirizzo/Collegamenti/Tablet PC e personalizzare opzioni del menu Start dove supportate dal sistema. Ricreazione autonoma best-effort senza sostituzione di file di sistema.",
                "Hooks ms-settings:taskbar inside explorer.exe to display the classic Windows 7 properties dialog. Supports locking and auto-hiding the taskbar, small icons, button combining across all monitors (TaskbarGlomLevel and MMTaskbarGlomLevel), Aero Peek, Top/Bottom taskbar placement, Address/Links/Tablet PC toolbars, and OS-supported Start Menu options. Self-contained best-effort recreation without replacing system files."
            },
            {
                "Nessun download esterno di DLL Microsoft (mod autonoma).",
                "No external Microsoft DLL downloads (self-contained mod)."
            },
            {
                "language (auto, en, it, fr, es, ru, de, pt).",
                "language (auto, en, it, fr, es, ru, de, pt)."
            },
            {
                "Limiti noti: posizioni Sinistra/Destra disabilitate (solo Alto e Basso); barra degli strumenti Desktop non disponibile; Tablet PC parziale; alcune opzioni del menu Start dipendono dalla configurazione (es. Open-Shell, Explorer7, ExplorerPatcher). Se usata con \"settings-to-control-panel\", entrambe possono intercettare ms-settings:taskbar.",
                "Known limitations: Left/Right taskbar positions are disabled (Top/Bottom only); Desktop toolbar is unavailable; Tablet PC input band works partially; some Start Menu options depend on your shell setup (e.g. Open-Shell, Explorer7, ExplorerPatcher). When paired with \"settings-to-control-panel\", both may intercept ms-settings:taskbar."
            }
        },
        {
            "control-panel-revival",
            "Control Panel Revival",
            {"Control Panel Revival (sblocco Win 11 23H2+)", "Control Panel Revival (Win 11 23H2+)"},
            "1.0.0",
            "AdmXP8",
            "https://windhawk.net/mods/control-panel-revival",
            Category::RedirectUnblock,
            ArchSupport::X64AndArm64,
            "x86-64",
            22631, true, false,
            {"explorer.exe", "control.exe"},
            false, false, false, false, false,
            false, true, true,
            "control.exe",
            {"Win 11 23H2+ (64-bit)", "Win 11 23H2+ (64-bit)"},
            {"Windows 11 23H2 / 24H2 / 25H2", "Windows 11 23H2 / 24H2 / 25H2"},
            {
                "Impedisce il reindirizzamento all'app Impostazioni su Windows 11 23H2+ per Sistema, Dispositivi e stampanti, Aggiornamenti installati, Programmi predefiniti, Risoluzione problemi e Caratteri.",
                "Prevents Control Panel applets (System, Devices & Printers, Installed Updates, Default Programs, Troubleshooting, Fonts) from redirecting to Settings on Windows 11 23H2+."
            },
            {
                "Carica le applet in-place dentro la finestra corrente del Pannello di controllo (intercettando COpenControlPanel::_MapLegacyName). Questo permette di aprire anche Risoluzione problemi, Aggiornamenti installati e Programmi predefiniti su 23H2+, che non possono più aprirsi in una nuova finestra. Ogni applet è attivabile singolarmente ed è possibile aggiungere GUID personalizzati. Limitazione nota: i task link della vista Categorie verso applet intercettate al momento non eseguono alcuna azione.",
                "Loads applets in-place inside the existing Control Panel window (hooking COpenControlPanel::_MapLegacyName), covering Troubleshooting, Installed Updates, and Default Programs on 23H2+. Each of the 6 built-in applets can be toggled individually, plus CustomApplets GUIDs. Known limitation: Category view task links pointing to intercepted applets currently perform no action."
            },
            {
                "Nessun download di DLL (usa solo i simboli Windhawk per il simbolo privato COpenControlPanel::_MapLegacyName).",
                "No DLL downloads (uses Windhawk symbols for private symbol COpenControlPanel::_MapLegacyName)."
            },
            {
                "6 interruttori (EnableSystem, EnableDevicesAndPrinters, EnableInstalledUpdates, EnableDefaultPrograms, EnableTroubleshooting, EnableFonts) + CustomApplets.",
                "6 toggles (EnableSystem, EnableDevicesAndPrinters, EnableInstalledUpdates, EnableDefaultPrograms, EnableTroubleshooting, EnableFonts) + CustomApplets."
            },
            {
                "Sovrapposizione con \"settings-to-control-panel\": entrambe agganciano COpenControlPanel::_MapLegacyName. Per le applet coperte da entrambe prevarrà una sola mod.",
                "Overlaps with \"settings-to-control-panel\": both hook COpenControlPanel::_MapLegacyName. For any applet targeted by both, only one mod's outcome applies."
            }
        },
        {
            "win7-please-wait-restorer",
            "Windows 7/8.1 \"Please Wait\" Restorer",
            {"Riquadro \"Attendere\" cambio tema (Win 7/8.1)", "Windows 7/8.1 \"Please Wait\" Restorer"},
            "1.0.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-please-wait-restorer",
            Category::VisualExtra,
            ArchSupport::Any64,
            "(all)",
            10240, false, false,
            {"rundll32.exe", "explorer.exe", "SystemSettings.exe"},
            false, false, false, false, false,
            true, false, true,
            "control.exe desk.cpl,,@Themes",
            {"Win 10/11 (x64/ARM64)", "Win 10/11 (x64/ARM64)"},
            {"Win 10 1809, Win 10 21H2", "Win 10 1809, Win 10 21H2"},
            {
                "Sostituisce l'overlay a schermo intero del cambio tema con il classico riquadro compatto \"Attendere\" di Windows 7/8.1 con desaturazione progressiva.",
                "Replaces the modern full-screen theme-switch overlay with the compact classic Windows 7/8.1 \"Please wait\" box and progressive backdrop desaturation."
            },
            {
                "Si aggancia solo quando `themeui.dll` viene caricata da uno dei processi inclusi; se il simbolo privato non è presente su una build di Windows, resta inattiva senza errori. Testo localizzato automaticamente (es. \"Attendere\" in italiano) o personalizzabile. Su Win 10 1809, dopo un cambio DPI può richiedere il riavvio di explorer.exe.",
                "Only attaches when `themeui.dll` loads in target processes; stays cleanly inactive if the private symbol is absent on a build. Built-in localization (e.g. \"Please wait\" / \"Attendere\") plus custom text. On Win 10 1809, changing DPI may need an Explorer restart."
            },
            {
                "Nessun download di DLL (usa i simboli Windhawk per themeui.dll).",
                "No DLL downloads (uses Windhawk symbols for themeui.dll)."
            },
            {
                "desaturationPercent (65%), desaturationRampMs (500 ms), boxSizePercent (105%), fontSizePercent (115%), customText.",
                "desaturationPercent (65%), desaturationRampMs (500 ms), boxSizePercent (105%), fontSizePercent (115%), customText."
            },
            {
                "Testata ufficialmente su Windows 10 1809 e 21H2; su build più recenti resta inattiva se il simbolo privato cambia.",
                "Officially tested on Windows 10 1809 and 21H2; safely remains inactive if private symbol differs on newer builds."
            }
        },
        {
            "settings-to-control-panel",
            "Redirect Settings to Control Panel",
            {"Reindirizza Impostazioni -> Pannello di controllo", "Redirect Settings to Control Panel"},
            "10.0.36",
            "babamohammed",
            "https://windhawk.net/mods/settings-to-control-panel",
            Category::RedirectUnblock,
            ArchSupport::X64AndArm64,
            "x86-64",
            10240, false, false,
            {"explorer.exe"},
            false, false, false, false, false,
            true, false, true,
            "control.exe",
            {"Win 10 (ampio) / Win 11 (parz.)", "Win 10 (full) / Win 11 (partial)"},
            {"Win 10 1809/21H2, Win 11 23H2/24H2/25H2", "Win 10 1809/21H2, Win 11 23H2/24H2/25H2"},
            {
                "Intercetta i collegamenti moderni `ms-settings:` e li reindirizza alle corrispondenti pagine classiche del Pannello di controllo.",
                "Intercepts modern `ms-settings:` URIs and redirects them back to matching classic Control Panel pages using native components."
            },
            {
                "Include protezione anti-loop (MaxLaunchesPerUri), fallback configurabile (consigliato: passa all'app Impostazioni per pagine non mappate), modalità non invasiva (UIOnlyRedirects) e modalità compatibilità Windows 11 (consigliata su Win 11). Supporto molto completo su Windows 10, parziale su Windows 11. Il redirect dal menu della tray è sperimentale e pensato per la taskbar Win32 di Windows 10.",
                "Includes anti-loop protection (MaxLaunchesPerUri), configurable fallback (recommended: pass through unmapped pages to Settings), non-invasive mode (UIOnlyRedirects), and Windows 11 compatibility mode (recommended on Win 11). Mostly complete on Windows 10, partial on Windows 11. Tray menu redirect is experimental (Win32 Win10 taskbar)."
            },
            {
                "Nessun download esterno di DLL Microsoft richiesto.",
                "No external Microsoft DLL download required."
            },
            {
                "EnableRedirects, UIOnlyRedirects (consigl. Win 11), Win11CompatibilityMode (consigl. Win 11), FallbackMode=2, RedirectSystemTray (sperim.), Redirect Display Pages.",
                "EnableRedirects, UIOnlyRedirects (rec. Win 11), Win11CompatibilityMode (rec. Win 11), FallbackMode=2, RedirectSystemTray (exp.), Redirect Display Pages."
            },
            {
                "Sovrapposizioni note: 1) con \"control-panel-revival\" su COpenControlPanel::_MapLegacyName; 2) con \"win7-display-control-panel-restorer\" su ms-settings:display (disattivare \"Redirect Display Pages\" qui).",
                "Known overlaps: 1) with \"control-panel-revival\" on COpenControlPanel::_MapLegacyName; 2) with \"win7-display-control-panel-restorer\" on ms-settings:display (disable \"Redirect Display Pages\" here)."
            },
            false, false
        },
        // ── Optional Windows 7/8.1/10 companion shell/flyout/UAC recreations (3 verified official mods) ──
        {
            "win7-network-flyout-recreation",
            "Windows 7 Network Flyout Recreation",
            {"Flyout Rete stile Windows 7", "Windows 7 Network Flyout Recreation"},
            "5.2.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-network-flyout-recreation",
            Category::OptionalShell,
            ArchSupport::Any64,
            "",
            10240, false, false,
            {"explorer.exe", "control.exe", "RetroBar.exe"},
            false, false, false, false, false,
            false, false, false,
            "control.exe /name Microsoft.NetworkAndSharingCenter",
            {"Opzionale · Win 10/11", "Optional · Win 10/11"},
            {"Win 10 1809/21H2, Win 11 23H2/24H2/25H2", "Win 10 1809/21H2, Win 11 23H2/24H2/25H2"},
            {
                "Mod opzionale: ricrea il classico menu a comparsa (flyout) Rete di Windows 7 nella tray e ripristina la mappa e i link classici di Centro connessioni di rete e condivisione.",
                "Optional mod: recreates the classic Windows 7 network tray flyout and restores the classic visual map and links in Network and Sharing Center."
            },
            {
                "Ricrea Wi-Fi ed Ethernet con barra segnale live, connessione/disconnessione con password, menu contestuale nativo (Stato / Proprietà), modalità privacy, temi Chiaro (Win 7), Scuro, Classico e Contrasto elevato (4 palette Win 7), traduzione italiana integrata e supporto RetroBar. Ripristina inoltre la mappa visuale classica e i link del Centro connessioni di rete e condivisione nel Pannello di controllo.",
                "Recreates Wi-Fi and Ethernet with live signal strength, password connect/disconnect, native right-click Status/Properties menus, privacy mode, Light (Win 7), Dark, Classic and High Contrast themes (4 Win 7 palettes), built-in Italian UI and RetroBar support. Also restores the classic visual map and links in Control Panel's Network and Sharing Center."
            },
            {
                "Nessun download esterno di DLL Microsoft (mod autonoma).",
                "No external Microsoft DLL downloads (self-contained mod)."
            },
            {
                "language (auto/it/en), interceptNativeFlyout, privacyMode, refreshInterval (3000 ms), enableHotkey (Ctrl+H, off di default), useRoundedCorners, tema Chiaro/Scuro/Sistema/Classico/HC.",
                "language (auto/it/en), interceptNativeFlyout, privacyMode, refreshInterval (3000 ms), enableHotkey (Ctrl+H, off by default), useRoundedCorners, Light/Dark/System/Classic/HC themes."
            },
            {
                "Su Windows 11 il flyout dalla tray richiede una taskbar classica (StartAllBack, RetroBar o ExplorerPatcher). L'icona rete deve trovarsi nella tray principale (non nel menu nascosto/overflow).",
                "On Windows 11, intercepting the tray flyout requires a classic taskbar (StartAllBack, RetroBar or ExplorerPatcher). Keep the network icon visible in the main tray (overflow area not supported)."
            },
            true, false
        },
        {
            "win7-action-center-recreation",
            "Windows 7/8.1 Action Center Recreation",
            {"Centro operativo stile Win 7/8.1", "Windows 7/8.1 Action Center Recreation"},
            "2.2.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-action-center-recreation",
            Category::OptionalShell,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"explorer.exe", "control.exe"},
            false, false, false, false, false,
            false, false, false,
            "control.exe /name Microsoft.ActionCenter",
            {"Opzionale · Win 10/11 x64", "Optional · Win 10/11 x64"},
            {"Win 10 1809/21H2/22H2, Win 11 23H2/24H2/25H2", "Win 10 1809/21H2/22H2, Win 11 23H2/24H2/25H2"},
            {
                "Mod opzionale: ricrea l'icona a bandierina e il flyout del Centro operativo di Windows 7/8.1 e ripristina i link Risoluzione problemi e Ripristino in Sicurezza e manutenzione.",
                "Optional mod: recreates the classic Windows 7/8.1 Action Center flag icon & flyout and restores the Troubleshooting & Recovery links in Security and Maintenance."
            },
            {
                "Monitora in tempo reale Firewall, Antivirus/Defender, SmartScreen, Windows Update, UAC, backup, stato disco (SMART best-effort), batteria, BitLocker e riavvii in sospeso. Supporta temi Windows 7 e Windows 8.1, Chiaro/Scuro automatico, Classico, Contrasto elevato, notifiche a fumetto e lingua italiana. Nel Pannello di controllo ripristina i collegamenti affiancati Risoluzione problemi e Ripristino senza modificare file di sistema.",
                "Monitors Firewall, Antivirus/Defender, SmartScreen, Windows Update, UAC, backup, disk health (best-effort SMART), battery, BitLocker, and pending reboots in real time. Supports Windows 7 and 8.1 themes, auto Light/Dark, Classic, High Contrast, balloon notifications, and Italian UI. Also restores side-by-side Troubleshooting and Recovery links in Control Panel's Security and Maintenance hub without altering system files."
            },
            {
                "Nessun download esterno di DLL Microsoft (mod autonoma).",
                "No external Microsoft DLL downloads (self-contained mod)."
            },
            {
                "useRoundedCorners, refreshInterval (5000 ms), enableHotkey (Ctrl+N / Ctrl+Shift+N), privacyMode, language (auto/it/en), restoreCplHubLinks.",
                "useRoundedCorners, refreshInterval (5000 ms), enableHotkey (Ctrl+N / Ctrl+Shift+N), privacyMode, language (auto/it/en), restoreCplHubLinks."
            },
            {
                "Su Windows 11 la compatibilità migliore del flyout si ottiene con taskbar stile Windows 10 (es. ExplorerPatcher); tenere l'icona visibile nella tray principale.",
                "On Windows 11, best tray flyout placement requires a Windows 10-style taskbar (e.g. ExplorerPatcher); keep the flag icon visible in the main tray."
            },
            true, false
        },
        {
            "win7-uac-recreation",
            "Windows 7/8.1/10 UAC Recreation",
            {"Finestra UAC stile Win 7/8.1/10", "Windows 7/8.1/10 UAC Recreation"},
            "1.2.0",
            "babamohammed",
            "https://windhawk.net/mods/win7-uac-recreation",
            Category::OptionalShell,
            ArchSupport::X64Only,
            "x86-64",
            10240, false, false,
            {"consent.exe"},
            false, false, false, false, false,
            false, false, false,
            "UserAccountControlSettings.exe",
            {"Opzionale · Richiede consent.exe", "Optional · Needs consent.exe"},
            {"Win 10 / Win 11 64-bit", "Win 10 / Win 11 64-bit"},
            {
                "Mod opzionale: ricrea graficamente la finestra UAC di Windows 7, 8.1 o 10 (5 temi) senza alterare la sicurezza né disattivare il desktop sicuro.",
                "Optional mod: recreates the Windows 7, 8.1 or 10 UAC elevation dialog (5 themes) without changing UAC security behavior or disabling the secure desktop."
            },
            {
                "Offre 5 skin: Windows 7 Basic, Windows 7 Aero, Windows 8.1, Windows 10 (1507–1607) e Windows 10 moderno (1709+), più lo sfondo opzionale in stile Windows 7 (schermata oscurata dell'intero desktop invece del solo sfondo). Cambia solo l'aspetto visivo: Windows mantiene il pieno controllo dell'autenticazione e del verdetto sull'autore (banner blu/giallo/rosso). Supporta etichette Sì/No in italiano e torna automaticamente al prompt nativo se non riconosce il dialogo.",
                "Includes 5 skins: Windows 7 Basic, Windows 7 Aero, Windows 8.1, Windows 10 (1507–1607), and modern Windows 10 (1709+), plus optional Windows 7 dimmed full-screen desktop backdrop. Visual-only: Windows keeps full control of consent, authentication, and publisher verdicts (blue/yellow/red banners). Recognizes Italian Yes/No labels and automatically falls back to the native prompt if recognition fails."
            },
            {
                "Nessun download esterno di DLL Microsoft (mod autonoma).",
                "No external Microsoft DLL downloads (self-contained mod)."
            },
            {
                "Dialog skin (5 temi), sfondo oscurato desktop vs wallpaper, extra dim (0–200), colori tema Classico, stile pulsanti, scorciatoia emergenza Ctrl+Shift+F10.",
                "Dialog skin (5 themes), dimmed screenshot vs wallpaper backdrop, extra dim (0–200), Classic theme colors, button style, emergency hotkey Ctrl+Shift+F10."
            },
            {
                "PASSAGGIO OBBLIGATORIO: Windhawk esclude consent.exe di default. Apri Windhawk -> Impostazioni -> Impostazioni avanzate -> Altre impostazioni avanzate e aggiungi \"consent.exe\" alla Process inclusion list, altrimenti la mod non avrà effetto. Scorciatoia di emergenza: Ctrl+Shift+F10 ripristina subito il prompt UAC nativo.",
                "REQUIRED STEP: Windhawk excludes consent.exe by default. Open Windhawk -> Settings -> Advanced settings -> More advanced settings and add \"consent.exe\" to the Process inclusion list, otherwise the mod has no effect. Emergency hotkey: Ctrl+Shift+F10 immediately returns to the native UAC prompt."
            },
            true, true
        }
    };
    return kMods;
}

size_t core_catalog_count() {
    size_t n = 0;
    for (const auto& m : get_catalog()) if (!m.optional_extra) ++n;
    return n;
}

size_t optional_catalog_count() {
    size_t n = 0;
    for (const auto& m : get_catalog()) if (m.optional_extra) ++n;
    return n;
}

const ModEntry* find_mod(const std::string& id) {
    for (const auto& m : get_catalog()) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

const char* category_label(Category cat, i18n::Lang lang) {
    switch (cat) {
        case Category::ClassicApplet:
            return i18n::tr(lang, "Applet classica", "Classic applet");
        case Category::RedirectUnblock:
            return i18n::tr(lang, "Redirect / Sblocco", "Redirect / Unblock");
        case Category::VisualExtra:
            return i18n::tr(lang, "Extra / Estetica", "Extra / Cosmetic");
        case Category::OptionalShell:
            return i18n::tr(lang, "Opzionale (Shell Win 7)", "Optional (Win 7 Shell)");
    }
    return "";
}

const char* arch_label(ArchSupport arch, i18n::Lang lang) {
    switch (arch) {
        case ArchSupport::X64Only:
            return i18n::tr(lang, "Solo x64 (no ARM64)", "x64 only (no ARM64)");
        case ArchSupport::X64AndArm64:
            return i18n::tr(lang, "64-bit (x64 / ARM64)", "64-bit (x64 / ARM64)");
        case ArchSupport::Any64:
            return i18n::tr(lang, "x64 / ARM64", "x64 / ARM64");
    }
    return "";
}

} // namespace cpl::catalog
