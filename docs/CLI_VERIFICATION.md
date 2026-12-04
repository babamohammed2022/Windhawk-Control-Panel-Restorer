# Verifica del Contratto Ufficiale `windhawk-cli.exe` (Windhawk 2.0)

Documento di verifica tecnica eseguito sui sorgenti ufficiali di **ramensoftware/windhawk** (release **`2.0.0-beta.1`**, pubblicata il `2026-11-28T20:54:11Z`, commit `1b0004cf9099d13b8020672d6130d4809e914a84`; contratto CLI `0.1.0`, `schemaVersion: 1`) e sui sorgenti ufficiali delle 15 mod in **ramensoftware/windhawk-mods** (`main/mods/*.wh.cpp`).

Data verifica: **2026-12-04**.

---

## 1. Stato di rilascio & Installer ufficiale

| Campo | Valore verificato |
|---|---|
| Release Windhawk 2.0 | `2.0.0-beta.1` (**pre-release / beta**, pubblicata `2026-11-28`) |
| Ultima release stabile | `v1.7.3` (**non** include `windhawk-cli.exe`) |
| Requisiti OS | Windows 10 / 11 **64-bit** (`x64` o `ARM64`) |
| Installer online | `windhawk_setup.exe` (`18638520` B, SHA-256 `c1b437e0a4684966aafa19a61f74994d069f72d602df273d7ebf7b6bc0fce4f4`) |
| Installer offline | `windhawk_setup_offline.exe` (`178779488` B, SHA-256 `fd17e069bf60bba069b40b08801f9d1482f3538274d2de5097ee9af73ae03d83`) |
| URL ufficiale | `https://github.com/ramensoftware/windhawk/releases/download/2.0.0-beta.1/<asset>` |
| Switch NSIS silenziosi | `/S /STANDARD` oppure `/S /PORTABLE`, opzionale `/D=<cartella>` (**ultimo argomento, mai tra virgolette**) |
| Cartella predefinita | `C:\Program Files\Windhawk` |
| Strumenti di compilazione | Esclusi di default in 2.0 (~40 MB anziché ~820 MB); le mod ufficiali vengono installate **precompilate** salvo `--no-precompiled` |
| Upgrade da 1.x | Secondo le note ufficiali di rilascio, aggiorna preservando mod e impostazioni esistenti |

---

## 2. Risoluzione App Root, `windhawk.ini` e dipendenze

Fonti: `src/windhawk-core/cli/src/app_root.rs`, `src/windhawk-core/core-host/src/{windhawk_ini.rs,loader.rs}`, `src/windhawk-core/core/src/services/storage.rs`.

1. **Ordine di precedenza app root**:
   1. `--app-root <dir>`
   2. Variabile d'ambiente `WINDHAWK_UI_PATH` (`parent(parent(x))`, poi `x`)
   3. Cartella eseguibile di `windhawk-cli.exe`
2. **File obbligatori nella stessa cartella**:
   - `windhawk.ini` — codificato UTF-16LE con BOM (`FF FE`) oppure UTF-8. Se mancante, la CLI termina con exit code `3` (`APP_ROOT_INVALID`).
   - `windhawk-core.dll` — caricata in-process accanto all'eseguibile.
3. **Modalità portatile vs. standard**:
   - `[Storage]` → `Portable=<int>` (parsato con prefisso numerico iniziale non-zero come in `windhawk_ini.rs`).
   - **Portatile (`Portable != 0`)**: salva in `<appData>\{ModsSource, userprofile.json, settings.ini, engine\settings.ini, Engine\Mods\<id>.ini, Engine\ModsWritable\mod-storage\<id>}`. Non richiede UAC se la cartella è scrivibile dall'utente.
   - **Standard (`Portable == 0`)**: usa `HKLM\SOFTWARE\Windhawk` (`Settings`, `Engine\Settings`, `Engine\Mods\<id>`) e `%ProgramData%\Windhawk`. Le operazioni di scrittura richiedono privilegi di **Amministratore (UAC)**; senza elevazione la CLI restituisce `error.details.osError == 5` (`ERROR_ACCESS_DENIED`).

---

## 3. Sintassi comandi verificata (`args.rs` & `commands/*.rs`)

| Operazione | Invocazione esatta | Note / Gate sicurezza |
|---|---|---|
| Versione CLI | `windhawk-cli.exe --version` | Stampa `windhawk-cli 2.0.0-beta.1` (exit `0`) |
| Elenco mod installate | `windhawk-cli.exe --json --app-root <dir> mod list` | Esegue `sync_profile: true` (scrive solo se il profilo è cambiato) |
| Installazione mod | `windhawk-cli.exe --json --app-root <dir> mod install <id> [--disabled] [--no-precompiled] [--replace]` | Su reinstallazione preserva lo stato `disabled` ed esegue merge delle impostazioni (`install/migrate.rs`) |
| Aggiornamento mod | `windhawk-cli.exe --json --app-root <dir> mod update <id> [--disabled] [--no-precompiled]` | Aggiorna una mod già installata |
| Abilitazione | `windhawk-cli.exe --json --app-root <dir> mod enable <id>` | — |
| Disabilitazione | `windhawk-cli.exe --json --app-root <dir> mod disable <id>` | Non elimina configurazione né sorgenti |
| Rimozione | `windhawk-cli.exe --json --yes --app-root <dir> mod remove <id>` | **Distruttivo**: richiede esplicitamente `--yes` |
| Esportazione backup | `windhawk-cli.exe --json --app-root <dir> data export --out <file.zip> [--force]` | Crea archivio ZIP ufficiale |
| Ispezione backup | `windhawk-cli.exe --json data inspect <file.zip>` | Sola lettura |
| Importazione backup | `windhawk-cli.exe --json --yes --app-root <dir> data import <file.zip> [--on-conflict overwrite\|skip] [--confirm-restart]` | **Distruttivo**: richiede esplicitamente `--yes` |
| Catalogo remoto | `windhawk-cli.exe --json --app-root <dir> repo list [--installed]` | Sincronizza catalogo nel profilo |

### Formato `--json` (`output.rs`)
- **`stdout`**: singolo envelope JSON `{ "schemaVersion": 1, "success": true, "data": { ... } }` oppure `{ "schemaVersion": 1, "success": false, "error": { "code": "...", "message": "...", "details": { "osError": 5, ... } } }`.
- **`stderr`**: log testuale di avanzamento e warning (letto in streaming line-by-line dall'app).

### Codici di uscita verificati (`error.rs`, `0–17`)

| Codice | Nome | Significato |
|---:|---|---|
| `0` | `Success` | Completato correttamente |
| `1` | `Generic` | Errore generico |
| `2` | `Usage` | Argomenti non validi o `--yes` mancante su comando distruttivo |
| `3` | `EnvInvalid` | `windhawk.ini` mancante / `APP_ROOT_INVALID` / `DEV_TOOLS_MISSING` |
| `4` | `ModNotInstalled` | La mod non è installata |
| `5` | `ModNotInRepo` | ID mod non trovato nel repository ufficiale |
| `6` | `RepoUnreachable` | Repository remoto irraggiungibile |
| `7` | `CompileFailed` | Compilazione locale fallita (`details.stderr` contiene l'errore clang) |
| `8` | `RestartRequired` | Completato, richiesto riavvio servizio/sistema |
| `9` | `Cancelled` | Operazione annullata dall'utente (`Ctrl+Break`) |
| `10` | `UpdateInProgress` | Altro aggiornamento Windhawk già in corso |
| `11` | `IoFailed` | Errore I/O (`details.osError == 5` → richiede UAC) |
| `12` | `RegistryFailed` | Errore registro (`details.osError == 5` → richiede UAC) |
| `13` | `InvalidRequest` | Richiesta non valida (es. conflitto `external@` senza `--replace`) |
| `14` | `Internal` | Errore interno `windhawk-core.dll` |
| `15` | `HotkeyCaptureUnavailable` | Cattura hotkey non disponibile |
| `16` | `ModNuked` | Mod bloccata da Windhawk per crash ripetuti |
| `17` | `SourceHashMismatch` | Hash sorgente non corrispondente |

---

## 4. Verifica delle 15 mod (`windhawk-mods/main/mods/*.wh.cpp`)

Le 15 mod sono state verificate direttamente nei file `.wh.cpp` ufficiali. Differenze e vincoli chiave rilevati:

- **`language-applet-restorer`**: ripristina l'applet **Windows 10 1709 (build 16299)** (non Windows 8 come indicato sommariamente in alcuni post community).
- **Conflitto critico (`Error`)**: `win7-legacy-applet-restorer` è incompatibile con la mod esterna `restore-classic-cpls` (Anixx); inoltre qualsiasi variante locale `external@<id>` richiede `--replace`.
- **Sovrapposizioni (`Warning`)**:
  - `control-panel-revival` ↔ `settings-to-control-panel` (`_MapLegacyName`)
  - `win7-display-control-panel-restorer` ↔ `settings-to-control-panel` (`ms-settings:display`)
  - `win7-intl-control-panel-restorer` ↔ `language-applet-restorer` (`redirectIntlCpl`) e `settings-to-control-panel` (`redirectSettings`)
  - `win7-legacy-applet-restorer` ↔ `win11-home-group-restorer` (cessione automatica CLSID)
- **Mod compagna consigliata**: su Windows 11 23H2+ (`build >= 22631`), `win7-default-programs-applet-restorer` consiglia `control-panel-revival`.
- **`svchost.exe` richiesto**: `win8-family-safety-applet-restorer` e `win7-biometric-devices-restorer` iniettano anche in `svchost.exe` (non deve essere escluso in Windhawk).
- **Server / Crash guard**: `win7-intl-control-panel-restorer` non supporta Windows Server e non dispone di crash guard sui binari legacy.
- **Scritture persistenti utente**: `win81-location-settings-restorer` e `win7-default-programs-applet-restorer` (`HKCU` `UserChoice` / UCPD) persistono le preferenze salvate dall'utente nel Pannello di controllo.
- **Puramente cosmetica**: `win11-home-group-restorer` (HomeGroup rimosso da Windows 10 1803).
- **Download binari Microsoft**: 11 mod core su 15 scaricano al primo avvio DLL originali Microsoft da `msdl.microsoft.com` verificate tramite SHA-256 dalla mod stessa (le 4 core senza download DLL sono `win7-legacy-applet-restorer`, `control-panel-revival`, `win7-please-wait-restorer` e `settings-to-control-panel`).

### 4.1 Mod opzionali verificate (`ramensoftware/windhawk-mods`, 2026-12-04)

Nessuna delle 3 mod opzionali scarica DLL da `msdl.microsoft.com` (tutte di `babamohammed`, escluse dai preset automatici):

- **`win7-network-flyout-recreation`** (`v5.2.0`, `@include explorer.exe, control.exe, RetroBar.exe`, nessuna restrizione `@architecture`): ricrea il flyout Rete di Windows 7 e ripristina mappa/link in *Centro connessioni di rete e condivisione*. Su Windows 11 il flyout dalla tray richiede una taskbar classica (StartAllBack, RetroBar o ExplorerPatcher) e l'icona fuori dall'area nascosta.
- **`win7-action-center-recreation`** (`v2.2.0`, `@include explorer.exe, control.exe`, `@architecture x86-64`): ricrea icona a bandierina e flyout Centro operativo Win 7/8.1 e ripristina i link *Risoluzione problemi* e *Ripristino* in `control.exe /name Microsoft.ActionCenter`. Su Windows 11 resa ottimale con taskbar stile Windows 10 (es. ExplorerPatcher).
- **`win7-uac-recreation`** (`v1.2.0`, `@include consent.exe`, `@architecture x86-64`): ricrea 5 skin per la finestra UAC mantenendo il desktop sicuro intatto. **Requisito obbligatorio**: Windhawk esclude `consent.exe` di default — va aggiunto manualmente in *Settings → Advanced settings → More advanced settings → Process inclusion list*. Scorciatoia di emergenza: `Ctrl+Shift+F10`.

---

## 5. Riferimenti

- Windhawk repository & releases: `https://github.com/ramensoftware/windhawk/releases/tag/2.0.0-beta.1`
- Windhawk mods repository: `https://github.com/ramensoftware/windhawk-mods`
- WinClassic discussion: `https://winclassic.net/thread/3817/secure-restoration-control-applets-windows`
- Linux agent testbench reference: `https://github.com/babamohammed2022/windhawk-agent-testbench`
