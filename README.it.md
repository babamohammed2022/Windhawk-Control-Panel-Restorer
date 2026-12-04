# Windhawk Control Panel Restorer

[English](README.md) | **Italiano**

[![Licenza: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Piattaforma: Windows 10/11 x64](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6.svg)](#requisiti)
[![Linguaggio: C++17 Win32](https://img.shields.io/badge/C%2B%2B17-Native%20Win32%20%2B%20GDI%2B-1E7145.svg)](#compilazione-dai-sorgenti)

Questo repository contiene il codice sorgente, gli script di compilazione e la suite di test di **Windhawk Control Panel Restorer**, un'applicazione nativa Win32 (C++17) per Windows 10 e Windows 11 a 64-bit. L'interfaccia si ispira al classico **Pannello di controllo di Windows 7** e include il supporto completo in italiano e in inglese.

L'applicazione consente di rilevare **Windhawk 2.0**, verificare eventuali conflitti tra mod, salvare copie di sicurezza delle configurazioni e installare o gestire **15 mod per il ripristino delle applet classiche del Pannello di controllo**, insieme a **3 mod opzionali** che ricreano alcuni elementi dell'interfaccia di Windows 7. Tutte le operazioni passano esclusivamente attraverso lo strumento ufficiale da riga di comando **`windhawk-cli.exe`**: il programma non modifica mai direttamente file di sistema o chiavi del registro di Windows.

> **Disclaimer:** Questo repository è un progetto open-source indipendente della community e non è affiliato ufficialmente a **Windhawk** (`ramensoftware`) né a **Microsoft**.
>
> **Avviso pre-release:** Windhawk 2.0 (`2.0.0-beta.1`) è attualmente una versione pre-release necessaria perché introduce `windhawk-cli.exe`. L'ultima versione stabile (`v1.7.3`) non include l'interfaccia da riga di comando. Per questo motivo l'applicazione mostra sempre un avviso esplicito e richiede la conferma dell'utente prima di scaricare o avviare l'installer ufficiale.

---

## Screenshot

Le immagini seguenti mostrano l'interfaccia grafica in italiano e in inglese, il filtro dedicato alle mod opzionali e un'applet ripristinata dal vivo su un sistema Windows reale.

| Interfaccia principale (Italiano — preset selezionato) | Interfaccia principale (Inglese) |
|---|---|
| ![Finestra principale in italiano](docs/screenshots/main-it.png) | ![Finestra principale in inglese](docs/screenshots/main-en.png) |

| Mod opzionali Windows 7 (`Opzionali (3)`) | Applet ripristinata dal vivo su Windows Server 2025 (test v2b) |
|---|---|
| ![Filtro mod opzionali con icone GDI+](docs/screenshots/optional-mods-it.png) | ![Applet Prestazioni e strumenti ripristinata](docs/screenshots/windows-real-applet.png) |

---

## Funzionalità principali

- **Rilevamento in sola lettura di Windhawk 2.0:** L'applicazione individua le installazioni esistenti senza alterare il sistema, controllando `--windhawk-dir`, `WINDHAWK_APP_ROOT`, `WINDHAWK_UI_PATH`, le chiavi di registro `Uninstall\Windhawk`, le cartelle predefinite e la variabile `PATH`. Indica chiaramente se Windhawk 2.0 è pronto (in modalità Portatile o Standard `HKLM`), se è presente una versione precedente 1.x, se l'installazione è incompleta (manca `windhawk.ini` o `windhawk-core.dll`) oppure se non è installato.
- **Installazione guidata di Windhawk 2.0 (Pre-release):**
  - La finestra dedicata mostra un avviso esplicito sulla natura pre-release del software e richiede all'utente di selezionare una casella di conferma prima di avviare qualsiasi download.
  - È possibile scegliere tra l'installer online (`windhawk_setup.exe`, circa 17,8 MB) e l'installer offline (`windhawk_setup_offline.exe`, circa 170,5 MB), avviandolo in modalità interattiva, silenziosa Standard (`/S /STANDARD`) oppure silenziosa Portatile (`/S /PORTABLE /D=<cartella>`).
  - Gli indirizzi di download sono vincolati a una rigida allowlist HTTPS limitata a `github.com/ramensoftware/windhawk/releases`. Ogni file scaricato viene verificato con SHA-256 tramite Windows CNG (`bcrypt.dll`) e controllato nella firma digitale Authenticode tramite `WinVerifyTrust`.
- **Analisi di compatibilità e conflitti in tempo reale:**
  - Il motore rileva i conflitti bloccanti, tra cui l'incompatibilità tra `win7-legacy-applet-restorer` e `restore-classic-cpls`, oltre alle varianti locali `external@<id>`.
  - Segnala le sovrapposizioni funzionali note tra `control-panel-revival`, `settings-to-control-panel`, `win7-display-control-panel-restorer`, `win7-intl-control-panel-restorer`, `language-applet-restorer` e `win11-home-group-restorer`.
  - Su Windows 11 23H2 e versioni successive consiglia di aggiungere `control-panel-revival` con un solo clic quando viene selezionata `win7-default-programs-applet-restorer`.
  - Controlla l'architettura del sistema (`x64` vs. `ARM64`), la build minima di Windows, le limitazioni su Windows Server, i processi `svchost.exe` e il passaggio obbligatorio di inclusione di `consent.exe` per `win7-uac-recreation`.
- **Protezione delle configurazioni esistenti:**
  - Le mod già installate vengono saltate per impostazione predefinita, a meno che l'utente non abiliti esplicitamente la reinstallazione nella finestra di conferma.
  - Prima di installare o rimuovere mod, il programma può esportare automaticamente un backup JSON tramite `windhawk-cli data export`. Durante il ripristino mostra un'anteprima del contenuto con `data inspect` e chiede conferma prima di eseguire `data import --yes`.
  - L'utente può esaminare i comandi `windhawk-cli.exe` esatti prima dell'esecuzione ed esportare l'intero piano come script autonomo **PowerShell (`.ps1`)** o **Batch (`.cmd`)**.
- **Gestione trasparente dell'elevazione UAC:** L'eseguibile si avvia con privilegi standard (`asInvoker`). Quando la modifica di un'installazione Standard richiede i permessi di amministratore (`osError == 5`), il programma propone il riavvio elevato tramite `ShellExecuteExW("runas")`.
- **Rendering GDI+ anti-aliased di icone e interfaccia:** La grafica si appoggia unicamente alla libreria di sistema `gdiplus.dll`, senza dipendenze esterne.
  - Su Windows reale l'applicazione estrae l'icona autentica del Pannello di controllo (`imageres.dll,-27`, oppure `control.exe,0` o `shell32.dll,-22`) alla massima risoluzione disponibile (`256×256`) e la ricampiona in GDI+ con `InterpolationModeHighQualityBicubic` e `WrapModeTileFlipXY`.
  - Le icone delle singole applet, delle tre mod opzionali, gli indicatori di stato, lo scudo UAC, le checkbox, le sfere guida, i pulsanti e i badge arrotondati sono disegnati come grafica vettoriale GDI+ supersamplata 3× e applicati tramite `AlphaBlend` `32bpp PARGB` premoltiplicato.
- **Flusso guidato e accessibilità:**
  - Una barra in tre passaggi accompagna l'utente dall'inizio alla fine: prima si installa Windhawk 2.0, poi si scelgono le funzioni da ripristinare e infine si clicca su Installa.
  - I pulsanti di scelta rapida (`Consigliate (sicure)`, `Tutte le applet` e `Nessuna`) agiscono esclusivamente sulle 15 mod core del Pannello di controllo.
  - Un pannello log richiudibile mostra in tempo reale l'output della CLI, supporta l'annullamento cooperativo (`Ctrl+Break`, con codice di uscita `9`) e permette di copiare o salvare il log su disco.
  - La finestra supporta il ridimensionamento DPI `PerMonitorV2`, si adatta automaticamente alla modalità **Contrasto elevato** di Windows (`SPI_GETHIGHCONTRAST`) ed è interamente utilizzabile da tastiera.

---

## Catalogo mod incluso (15 core + 3 opzionali)

Tutti i metadati delle mod presenti in questo repository sono stati verificati direttamente nei file sorgente ufficiali `.wh.cpp` di [`ramensoftware/windhawk-mods`](https://github.com/ramensoftware/windhawk-mods). Le mod contrassegnate con **MS-DL** scaricano al primo avvio le DLL Microsoft originali da `msdl.microsoft.com`; ogni file viene verificato tramite hash SHA-256 fissi e conservato localmente dalla mod stessa.

### Mod core del Pannello di controllo (15)

Queste 15 mod ripristinano le applet classiche del Pannello di controllo, sbloccano i percorsi di navigazione legacy oppure reindirizzano i collegamenti `ms-settings:` al Pannello di controllo.

| # | ID mod | Descrizione | Architettura | Note |
|---:|---|---|---|---|
| 1 | [`win7-legacy-applet-restorer`](https://windhawk.net/mods/win7-legacy-applet-restorer) | Questa mod ripristina le voci e i collegamenti nascosti del Pannello di controllo di Windows Vista e Windows 7. | x64 / ARM64 | È in conflitto con `restore-classic-cpls`. |
| 2 | [`win7-display-control-panel-restorer`](https://windhawk.net/mods/win7-display-control-panel-restorer) | Questa mod ripristina l'applet classica Schermo, incluse dimensione testo e opzioni ClearType. | Solo x64 | Richiede download MS-DL al primo avvio. |
| 3 | [`performance-info-tools-restorer`](https://windhawk.net/mods/performance-info-tools-restorer) | Questa mod ripristina la pagina classica Prestazioni e strumenti (indice prestazioni di Windows). | x64 / ARM64 | Richiede download MS-DL al primo avvio. |
| 4 | [`windows-update-control-panel-restorer`](https://windhawk.net/mods/windows-update-control-panel-restorer) | Questa mod ripristina la pagina classica di Windows Update nel Pannello di controllo. | Solo x64 | Richiede download MS-DL al primo avvio. |
| 5 | [`win7-intl-control-panel-restorer`](https://windhawk.net/mods/win7-intl-control-panel-restorer) | Questa mod ripristina la finestra classica Paese e lingua di Windows 7 (`intl.cpl`). | Solo x64 | Richiede MS-DL al primo avvio. Non include crash guard e non supporta Windows Server. |
| 6 | [`win7-user-account-page-restorer`](https://windhawk.net/mods/win7-user-account-page-restorer) | Questa mod ripristina la pagina classica Account utente nel Pannello di controllo. | Solo x64 | Richiede download MS-DL al primo avvio. |
| 7 | [`win11-home-group-restorer`](https://windhawk.net/mods/win11-home-group-restorer) | Questa mod ripristina la pagina classica di Gruppo Home nel Pannello di controllo. | Solo x64 | Richiede MS-DL al primo avvio. Ha scopo puramente visivo perché Microsoft ha rimosso i servizi HomeGroup in Windows 10 1803. |
| 8 | [`win8-family-safety-applet-restorer`](https://windhawk.net/mods/win8-family-safety-applet-restorer) | Questa mod ripristina l'applet classica Controllo genitori / Family Safety. | Solo x64 | Richiede MS-DL al primo avvio e si inietta in `svchost.exe`. |
| 9 | [`language-applet-restorer`](https://windhawk.net/mods/language-applet-restorer) | Questa mod ripristina l'applet classica Lingua di Windows 10 1709. | Solo x64 | Richiede download MS-DL al primo avvio. |
| 10 | [`win81-location-settings-restorer`](https://windhawk.net/mods/win81-location-settings-restorer) | Questa mod ripristina l'applet classica Impostazioni posizione. | Solo x64 | Richiede MS-DL al primo avvio. Le preferenze salvate restano attive anche dopo la disattivazione della mod. |
| 11 | [`win7-biometric-devices-restorer`](https://windhawk.net/mods/win7-biometric-devices-restorer) | Questa mod ripristina l'applet classica Dispositivi biometrici. | Solo x64 | Richiede MS-DL al primo avvio e si inietta in `svchost.exe`. |
| 12 | [`win7-default-programs-applet-restorer`](https://windhawk.net/mods/win7-default-programs-applet-restorer) | Questa mod ripristina l'applet classica Programmi predefiniti. | Solo x64 | Richiede MS-DL al primo avvio e aggiorna `HKCU` `UserChoice`. Su Windows 11 23H2+ va abbinata a `control-panel-revival`. |
| 13 | [`control-panel-revival`](https://windhawk.net/mods/control-panel-revival) | Questa mod impedisce a Windows di reindirizzare i collegamenti classici del Pannello di controllo verso l'app Impostazioni. | x64 / ARM64 | È consigliata come mod complementare su Windows 11 23H2 e successivi. |
| 14 | [`win7-please-wait-restorer`](https://windhawk.net/mods/win7-please-wait-restorer) | Questa mod sostituisce l'overlay a schermo intero del cambio tema con il classico riquadro compatto "Attendere...". | x64 / ARM64 | Utilizza i simboli privati di `themeui.dll` e non scarica DLL esterne. |
| 15 | [`settings-to-control-panel`](https://windhawk.net/mods/settings-to-control-panel) | Questa mod intercetta gli URI moderni `ms-settings:` e li reindirizza alle corrispondenti pagine del Pannello di controllo. | x64 / ARM64 | Presenta sovrapposizioni documentate con le mod #2 e #13. |

### Mod opzionali in stile Windows 7 (3)

Le tre mod opzionali elencate di seguito sono escluse dai preset automatici, così che le selezioni rapide restino concentrate sul solo Pannello di controllo. Possono essere visualizzate tramite il filtro laterale **`Opzionali (3)`**, dove ogni riga mostra il badge `Opzionale`. Nessuna di queste tre mod scarica DLL esterne da Microsoft.

| # | ID mod | Versione | Architettura | Processi `@include` | Descrizione e requisiti |
|---:|---|---:|---|---|---|
| 16 | [`win7-network-flyout-recreation`](https://windhawk.net/mods/win7-network-flyout-recreation) | `5.2.0` | x64 / ARM64 | `explorer.exe`, `control.exe`, `RetroBar.exe` | Questa mod ricrea il flyout Rete di Windows 7 nella tray e ripristina la mappa visuale e i link classici in Centro connessioni di rete e condivisione. Su Windows 11 l'intercettazione del flyout richiede una taskbar classica (come StartAllBack, RetroBar o ExplorerPatcher) e l'icona di rete deve rimanere visibile nella tray principale. |
| 17 | [`win7-action-center-recreation`](https://windhawk.net/mods/win7-action-center-recreation) | `2.2.0` | Solo x64 | `explorer.exe`, `control.exe` | Questa mod ricrea l'icona a bandierina e il flyout del Centro operativo di Windows 7/8.1 e ripristina i collegamenti Risoluzione problemi e Ripristino in *Sicurezza e manutenzione*. Su Windows 11 offre la resa migliore con una taskbar stile Windows 10 (ad esempio tramite ExplorerPatcher). |
| 18 | [`win7-uac-recreation`](https://windhawk.net/mods/win7-uac-recreation) | `1.2.0` | Solo x64 | `consent.exe` | Questa mod ricrea cinque stili classici per la finestra UAC mantenendo intatti i controlli di sicurezza di Windows e il desktop sicuro. **Passaggio obbligatorio:** poiché Windhawk esclude `consent.exe` di default, è necessario aggiungere `consent.exe` alla *Process inclusion list* in *Impostazioni → Impostazioni avanzate → Altre impostazioni avanzate*. Premendo **`Ctrl+Shift+F10`** si torna subito al prompt UAC nativo. |

---

## Requisiti

- La gestione automatica delle mod richiede **Windows 10 o Windows 11 a 64-bit**. L'eseguibile precompilato è destinato all'architettura `x64`, è compilato con baseline API di Windows 8.1 (`_WIN32_WINNT=0x0603`), collega staticamente il runtime e utilizza esclusivamente DLL integrate di Windows, inclusa `gdiplus.dll`.
- Per installare e gestire automaticamente le mod è necessario **Windhawk `2.0.0-beta.1` o successivo**. Se non è già presente su Windows 10 o 11, il programma offre una procedura guidata per scaricare e installare la release ufficiale.
- Su **Windows 8.1 a 64-bit** (e Windows Server 2012 R2), l'eseguibile si avvia in sicurezza in **modalità compatibilità (sola consultazione)** senza andare in crash e disattiva l'installer automatico di Windhawk 2.0 (poiché Windhawk 2.0 ha rimosso il supporto a Windows 7/8/8.1). In questa modalità è possibile consultare il catalogo, aprire le applet di sistema esistenti, esportare script per PC Windows 10/11 o aprire le pagine ufficiali delle mod da gestire manualmente con Windhawk `1.7.3`.

---

## Opzioni da riga di comando

All'avvio dell'eseguibile è possibile passare i seguenti parametri opzionali:

```text
WindhawkControlPanelRestorer.exe [--lang it|en] [--windhawk-dir <cartella>] [--no-default-probe] [--log-collapsed | --log-expanded]
```

- `--lang it|en`: forza la lingua italiana o inglese ignorando il rilevamento automatico di Windows.
- `--windhawk-dir <cartella>` (alias `--app-root`): indica manualmente la cartella di installazione di Windhawk, utile per installazioni portatili o test isolati.
- `--no-default-probe`: disattiva la scansione automatica delle cartelle predefinite, del registro e della variabile `PATH`.
- `--log-collapsed` / `--log-expanded`: stabilisce se il pannello log tecnico della CLI parte chiuso (comportamento predefinito) oppure aperto.

---

## Compilazione dai sorgenti

### Compilazione su Windows (Visual Studio 2022 + CMake)

Per compilare nativamente su Windows, avvia `build_msvc.bat` oppure esegui i comandi seguenti da un **x64 Native Tools Command Prompt**:

```bat
cmake -S . -B build-msvc -A x64
cmake --build build-msvc --config Release --parallel
.\build-msvc\Release\tests_unit.exe
```

Al termine della compilazione l'eseguibile si trova in `build-msvc\Release\WindhawkControlPanelRestorer.exe`.

### Cross-compilazione da Linux (MinGW-w64)

Per generare un eseguibile Windows a 64-bit autonomo su Debian o Ubuntu, installa MinGW-w64 e avvia lo script di build:

```bash
sudo apt-get install -y g++-mingw-w64-x86-64 mingw-w64-tools
chmod +x build_mingw.sh
./build_mingw.sh ./out-mingw
```

Lo script genera `out-mingw/WindhawkControlPanelRestorer.exe` linkato staticamente (senza bisogno di DLL `libgcc` o `libstdc++`), insieme a `mock-windhawk-cli.exe`, `tests_unit.exe` e `tests_unit_linux`.

---

## Esecuzione dei test

### Test unitari (Linux e Windows)

La libreria core multipiattaforma include 282 asserzioni di test eseguibili sia su Linux sia su Windows:

```bash
./out-mingw/tests_unit_linux      # Esegue la suite unitaria nativa su Linux
wine64 ./out-mingw/tests_unit.exe # Esegue il binario di test Windows sotto Wine
wine64 ./out-mingw/tests_seh.exe  # Esegue le 55 asserzioni anti-crash SEH (senza VEH)
```

### Suite E2E GUI headless su Linux (Wine + Xvfb)

Il repository include uno script automatico che testa l'interfaccia contro `mock-windhawk-cli.exe` e salva gli screenshot di verifica:

```bash
sudo apt-get install -y wine64 xvfb xdotool scrot fonts-dejavu-core
chmod +x tests/run_wine_e2e.sh
./tests/run_wine_e2e.sh ./out-mingw
```

### Suite E2E isolata su Windows

Su un sistema Windows reale puoi eseguire lo script PowerShell senza alterare alcuna configurazione esistente di Windhawk:

```powershell
.\tests\test_windows_e2e.ps1 -BinDir .\build-msvc\Release

# Aggiungi -ProbeRealWindhawk per eseguire un controllo in sola lettura su un'installazione reale:
.\tests\test_windows_e2e.ps1 -BinDir .\build-msvc\Release -ProbeRealWindhawk
```

---

## Stato della verifica

La tabella seguente distingue ciò che è già stato verificato da ciò che richiede ancora una prova su un sistema Windows reale.

| Area | Stato | Dettagli |
|---|---|---|
| Contratto `windhawk-cli.exe` (`2.0.0-beta.1`) e 18 sorgenti `.wh.cpp` | **Verificato su sorgenti ufficiali** | Le note complete di verifica sono raccolte in [`docs/CLI_VERIFICATION.md`](docs/CLI_VERIFICATION.md). |
| Cross-compilazione MinGW-w64 x64 con runtime statico e `gdiplus.dll` | **Verificato** | La compilazione termina senza alcun warning con GCC 14 (modello thread `win32`). |
| Test unitari core (282 asserzioni) | **Verificato** | Tutte le 282 asserzioni risultano superate su Linux nativo e in Wine 10.0 (`tests_unit.exe`), inclusi i controlli per Windows 8.1/8/7/Server 2012 R2. |
| Test anti-crash SEH basati su frame (55 asserzioni, senza VEH) | **Verificato** | Tutte le 55 asserzioni risultano superate in Wine 10.0 (`tests_seh.exe`) sia in modalità Windows 10 sia Windows 8.1 (`6.3.9600`), con zero import di `AddVectoredExceptionHandler`. |
| Rendering GDI+ delle icone, filtro `Opzionali (3)`, cambio lingua IT/EN, preset, dialoghi e log mock | **Verificato in Wine 10.0 + Xvfb** | Tutti gli screenshot prodotti dalla suite E2E sono stati ispezionati visivamente. |
| Download di Windhawk `2.0.0-beta.1`, verifica SHA-256 e Authenticode, `/S /PORTABLE` e `/S /STANDARD`, ciclo CLI completo | **Verificato su Windows reale** | Questi flussi sono stati provati su Windows Server 2025 (`10.0.26100` x64, Administrator) con la precedente build `v2b`. |
| Installazione dal vivo di `performance-info-tools-restorer` e apertura dell'applet ripristinata | **Verificato su Windows reale** | Windhawk ha scaricato `PerfCenterCPL.dll` e aperto l'applet classica senza riavviare (`docs/screenshots/windows-real-applet.png`). |
| Ricampionamento GDI+ di `imageres.dll,-27` nativo e iniezione live delle restanti 13 mod core e 3 opzionali | **Da verificare su Windows reale** | Questi aspetti vanno controllati su un PC Windows 10 o Windows 11 a 64-bit (per UAC va aggiunta `consent.exe`). |
| Prompt UAC interattivo da account non amministratore (`runas`) | **Da verificare su Windows reale** | La gestione di `osError=5` è stata verificata con `mock-windhawk-cli.exe`, ma non ancora testata interattivamente come utente standard. |
| Compilazione nativa MSVC 2022 (`build_msvc.bat`) | **Da verificare su CI Windows** | Compilazione e test automatici sono già configurati in `.github/workflows/build.yml`. |

---

## Crediti e riferimenti

- **[Windhawk](https://windhawk.net/)** è sviluppato da **[ramensoftware](https://github.com/ramensoftware/windhawk)**, che fornisce la piattaforma di personalizzazione e lo strumento ufficiale `windhawk-cli.exe` 2.0.
- Il repository **[`ramensoftware/windhawk-mods`](https://github.com/ramensoftware/windhawk-mods)** ospita le mod ufficiali gestite da questa applicazione, realizzate da **[babamohammed](https://github.com/babamohammed2022)**.
- Le icone Aero originali di Windows 7 integrate (`src/win/embedded_icons.h`, salvate come PNG RGBA 32-bit codificati in Base64 alle dimensioni canoniche esatte `16`, `24`, `32`, `48` e `64` px) e `res/app.ico` provengono dalle risorse classiche di Windows 7 (`imageres.dll`, `shell32.dll`, `DDORes.dll`, `Display.dll`, `themecpl.dll` e `wuapi.dll` tramite il pacchetto ufficiale Windhawk `resource-redirect-themes` Pane7), oltre allo scudo UAC, alla bandierina del Centro operativo e all'icona Family Safety estratti con il permesso dell'autore dalle mod Windhawk di `babamohammed` (`win7-action-center-recreation` e `win8-family-safety-applet-restorer`). L'estrazione dalle DLL di sistema e i glifi vettoriali GDI+ con supersampling 3× restano attivi come fallback automatici. La grafica originale delle icone di Windows 7 resta di proprietà intellettuale di Microsoft Corporation e non è coperta dalla licenza MIT applicata al codice sorgente del progetto.
- La **[discussione su WinClassic](https://winclassic.net/thread/3817/secure-restoration-control-applets-windows)** costituisce il riferimento della community per il ripristino sicuro delle applet classiche del Pannello di controllo.

## Licenza

Questo progetto è distribuito secondo i termini della [Licenza MIT](LICENSE). Il testo completo è disponibile nel file [`LICENSE`](LICENSE).
