# Windhawk Control Panel Restorer

*Leggi questa pagina in [English](README.md).*

[![Licenza: MIT](https://img.shields.io/badge/Licenza-MIT-blue.svg)](LICENSE)
[![Piattaforma: Windows x64](https://img.shields.io/badge/Piattaforma-Windows%2010%2F11%20x64-0078D6.svg)](#requisiti)
[![Testato su: Windows Server 2025](https://img.shields.io/badge/Testato%20su-Windows%20Server%202025-2ea44f.svg)](#screenshot)
[![Linguaggio: C++17](https://img.shields.io/badge/Linguaggio-C%2B%2B17-00599C.svg)](#compilazione-dai-sorgenti)

Questo repository contiene **Windhawk Control Panel Restorer**, un'applicazione leggera per Windows 10 e Windows 11 che permette di ripristinare facilmente le classiche pagine del Pannello di controllo di Windows 7 e Windows 8 tramite [Windhawk 2.0](https://windhawk.net/). Il programma offre un'interfaccia nativa bilingue (italiano e inglese) ispirata allo stile del Pannello di controllo di Windows 7 e disegna tutte le icone integrate tramite GDI+ per mantenere una resa sempre nitida. Ogni operazione di installazione, aggiornamento, backup o rimozione passa esclusivamente da `windhawk-cli.exe`, senza modificare i file di sistema di Windows.

---

## Funzionalità principali

- **Tutte le applet in un unico posto:** Il catalogo raccoglie 16 mod per il ripristino del Pannello di controllo e 3 mod opzionali in stile Windows 7, escluse automaticamente dai preset rapidi.
- **Interfaccia nativa in stile Windows 7:** Il software è scritto in C++17 Win32 puro senza dipendenze esterne e renderizza tutte le icone Aero di Windows 7 tramite GDI+.
- **Backup automatico e modifiche reversibili:** Il programma salva un backup della configurazione di Windhawk prima di applicare le modifiche, mostra in anteprima i comandi esatti di `windhawk-cli.exe` e consente di esportare script `.ps1` o `.cmd`.
- **Controlli di compatibilità integrati:** L'interfaccia segnala eventuali conflitti noti (come mod sovrapposte o limiti su Windows Server) e mostra avvisi chiari quando una mod richiede accorgimenti particolari.
- **Avvio sicuro anche su Windows 8.1:** L'eseguibile usa caricamento dinamico del DPI e gestione strutturata delle eccezioni (SEH), così si avvia senza crash anche su Windows 8.1 a 64 bit.
- **Interfaccia bilingue:** Puoi passare da italiano (`IT`) a inglese (`EN`) in qualsiasi momento dalla barra superiore.

---

## Screenshot

Tutti gli screenshot seguenti sono stati acquisiti durante test dal vivo su **Windows Server 2025 (build 26100)** con Windhawk `2.0.0-beta.1`. Clicca su qualsiasi immagine per aprirla a piena risoluzione.

### Interfaccia principale

La finestra principale rileva automaticamente Windhawk 2.0, mostra stato e descrizione di ogni funzione e disegna in GDI+ tutte le icone Aero di Windows 7 integrate.

![Interfaccia principale in italiano](docs/screenshots/main-it.png)

### Pagine del Pannello di controllo ripristinate

| **Tutti gli elementi del Pannello di controllo** (`win7-legacy-applet-restorer`) | **Personalizzazione** (`win7-legacy-applet-restorer`) |
| :---: | :---: |
| ![Tutti gli elementi del Pannello di controllo](docs/screenshots/win7-control-panel-items.png) | ![Pagina Personalizzazione classica](docs/screenshots/win7-personalization.png) |

| **Schermo** (`win7-display-control-panel-restorer`) | **Prestazioni e strumenti** (`performance-info-tools-restorer`) |
| :---: | :---: |
| ![Pagina Schermo classica](docs/screenshots/win7-display.png) | ![Applet Prestazioni e strumenti ripristinata](docs/screenshots/windows-real-applet.png) |

| **Windows Update** (`windows-update-control-panel-restorer`) | **Account utente (`usercpl`)** (`win7-user-account-page-restorer`) |
| :---: | :---: |
| ![Pagina Windows Update classica](docs/screenshots/win7-windows-update.png) | ![Pagina Account utente di Windows 7 ripristinata](docs/screenshots/win7-usercpl.png) |

| **Programmi predefiniti** (`win7-default-programs-applet-restorer`) | **Imposta programmi predefiniti** (`win7-default-programs-applet-restorer`) |
| :---: | :---: |
| ![Pagina Programmi predefiniti classica](docs/screenshots/win7-default-programs.png) | ![Pagina Imposta programmi predefiniti classica](docs/screenshots/win7-set-default-programs.png) |

| **Lingua** (`language-applet-restorer`) | **Impostazioni posizione** (`win81-location-settings-restorer`) |
| :---: | :---: |
| ![Pagina Lingua classica](docs/screenshots/win7-language.png) | ![Pagina Impostazioni posizione classica](docs/screenshots/win7-location.png) |

**Dispositivi biometrici** (`win7-biometric-devices-restorer`):

![Pagina Dispositivi biometrici classica](docs/screenshots/win7-biometric.png)

---

## Download e avvio rapido

1. Scarica l'ultima versione di `WindhawkControlPanelRestorer.exe` (e il relativo file `SHA256SUMS.txt`) dalla pagina [Releases](https://github.com/babamohammed2022/Windhawk-Control-Panel-Restorer/releases/latest).
2. Avvia `WindhawkControlPanelRestorer.exe` su Windows a 64 bit (non richiede installazione).
3. Se Windhawk 2.0 non è ancora presente, clicca su **Installa Windhawk 2.0...** nella barra laterale e attendi il completamento.
4. Scegli le applet desiderate — oppure usa il preset **Consigliate (sicure)** — controlla la finestra di conferma e premi **Conferma ed esegui**.
5. Clicca su **Apri Pannello di controllo** per provare le pagine ripristinate.

---

## Mod incluse

### Applet del Pannello di controllo (16)

| Funzione | ID mod Windhawk | Descrizione |
| :--- | :--- | :--- |
| Applet classiche di Vista e Windows 7 | `win7-legacy-applet-restorer` | Mostra di nuovo in memoria i collegamenti e le voci classiche nascoste. |
| Schermo classico | `win7-display-control-panel-restorer` | Ripristina ridimensionamento testo, ClearType e personalizzazione schermo. |
| Prestazioni e strumenti | `performance-info-tools-restorer` | Riporta la classica pagina dell'Indice prestazioni e gli strumenti di sistema. |
| Windows Update classico | `windows-update-control-panel-restorer` | Ripristina la pagina classica degli aggiornamenti in stile Windows 8.1. |
| Paese e lingua (Windows 7) | `win7-intl-control-panel-restorer` | Ripristina la finestra `intl.cpl` a 4 schede su Windows 10 e 11 desktop. |
| Account utente | `win7-user-account-page-restorer` | Ripristina la pagina classica `usercpl` per gestire gli account. |
| Gruppo Home classico | `win11-home-group-restorer` | Riporta la classica interfaccia Gruppo Home. |
| Protezione famiglia | `win8-family-safety-applet-restorer` | Ripristina l'applet Protezione famiglia di Windows 8. |
| Lingua classica | `language-applet-restorer` | Ripristina la pagina classica delle lingue nel Pannello di controllo. |
| Impostazioni posizione | `win81-location-settings-restorer` | Ripristina l'applet classica per le impostazioni di posizione. |
| Dispositivi biometrici | `win7-biometric-devices-restorer` | Ripristina la pagina classica dei dispositivi biometrici. |
| Programmi predefiniti | `win7-default-programs-applet-restorer` | Ripristina la finestra classica per app predefinite e associazioni file. |
| Proprietà barra delle applicazioni e menu Start | `classic-taskbar-properties` | Ricrea la classica finestra di Windows 7 con le schede Barra delle applicazioni, Menu Start e Barre degli strumenti. |
| Sblocca pagine Pannello di controllo | `control-panel-revival` | Impedisce il reindirizzamento dei link classici verso le Impostazioni moderne. |
| Schermata "Attendere" classica | `win7-please-wait-restorer` | Ripristina la schermata di attesa classica al cambio tema o colore. |
| Reindirizza Impostazioni al Pannello di controllo | `settings-to-control-panel` | Reindirizza le pagine supportate delle Impostazioni moderne verso il Pannello di controllo classico. |

### Mod opzionali di ricreazione (3)

Queste mod opzionali non vengono mai incluse nei preset automatici e possono essere scelte singolarmente dall'utente.

| Funzione | ID mod Windhawk | Descrizione |
| :--- | :--- | :--- |
| Flyout di rete (stile Win 7) | `win7-network-flyout-recreation` | Ricrea il flyout di rete classico nella barra delle applicazioni e la mappa di rete. |
| Centro operativo (stile Win 7/8.1) | `win7-action-center-recreation` | Ricrea la bandierina del Centro operativo, il flyout e i link di ripristino. |
| Finestra UAC (stile Win 7/8.1/10) | `win7-uac-recreation` | Ricrea la classica finestra di conferma Controllo dell'account utente. |

---

## Requisiti

- **Ambiente testato:** L'applicazione e le pagine del Pannello di controllo mostrate sopra sono state testate dal vivo su **Windows Server 2025 (build 26100)** con Windhawk `2.0.0-beta.1`. Su Windows Server 2025, `win7-intl-control-panel-restorer` non si attiva perché richiede un'edizione desktop workstation, e `win8-family-safety-applet-restorer` non si apre anche se mostra la propria icona.
- **Supporto delle mod:** Le mod Windhawk sono pensate per Windows 10 e Windows 11 a 64 bit (`x86_64`). Alcune non si attivano su Windows Server (ad esempio `win7-intl-control-panel-restorer`), e l'app mostra un avviso quando una mod richiede note o download aggiuntivi.
- **Avvio del programma:** L'eseguibile si avvia in sicurezza anche su Windows 8.1 x64 per consultare il catalogo, gestire backup o esportare script.
- **Versione di Windhawk:** Le installazioni e i backup richiedono **Windhawk 2.0** (`2.0.0-beta.1` o superiore) con `windhawk-cli.exe`.
- **Permessi:** Le installazioni standard di Windhawk richiedono i privilegi di amministratore per aggiungere o rimuovere mod, mentre le installazioni portatili lavorano nella propria cartella.

---

## Informazioni utili

- Il programma affida tutte le operazioni a `windhawk-cli.exe` e non modifica mai i file di sistema su disco.
- Alcune mod scaricano al primo avvio i componenti originali dal server simboli pubblico di Microsoft salvandoli nella propria cache locale di Windhawk; conviene leggere la descrizione di ogni mod nell'app prima di attivarla.
- Puoi mettere in pausa o disinstallare ogni mod dal pannello laterale destro, oppure ripristinare una configurazione precedente da **Ripristina backup...**.
- I dettagli tecnici sul protocollo CLI si trovano in [docs/CLI_VERIFICATION.md](docs/CLI_VERIFICATION.md), il report completo dei test con le relative prove è archiviato in [docs/TEST_REPORT.md](docs/TEST_REPORT.md), mentre le indicazioni per contribuire sono in [CONTRIBUTING.md](CONTRIBUTING.md).

---

## Compilazione dai sorgenti

Puoi compilare l'eseguibile autonomo direttamente su Windows oppure tramite cross-compilazione da Linux.

### Windows (MSVC + CMake)

```bat
build_msvc.bat
```

### Linux (cross-compilazione MinGW-w64)

```bash
./build_mingw.sh ./out-mingw
```

Lo script genera `WindhawkControlPanelRestorer.exe` insieme agli eseguibili di test nella cartella `out-mingw/`. Puoi eseguire i test unitari nativi Linux con `./out-mingw/tests_unit_linux`, oppure avviare l'intera suite Windows sotto Wine con `./tests/run_wine_e2e.sh ./out-mingw`.

---

## Licenza e crediti

Il codice sorgente di questo progetto è distribuito sotto [licenza MIT](LICENSE). Il software è un progetto indipendente della community che si appoggia a [Windhawk](https://windhawk.net/) e al relativo repository ufficiale di mod. I crediti dettagliati e le note di copyright relativi alle icone originali di Windows 7 integrate sono riportati direttamente in [`src/win/embedded_icons.h`](src/win/embedded_icons.h).
