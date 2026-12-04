# Windhawk Control Panel Restorer

*Leggi questa pagina in [English](README.md).*

[![Licenza: MIT](https://img.shields.io/badge/Licenza-MIT-blue.svg)](LICENSE)
[![Piattaforma: Windows x64](https://img.shields.io/badge/Piattaforma-Windows%2010%2F11%20x64-0078D6.svg)](#requisiti)
[![Linguaggio: C++17](https://img.shields.io/badge/Linguaggio-C%2B%2B17-00599C.svg)](#compilazione-dai-sorgenti)

Questo repository contiene **Windhawk Control Panel Restorer**, un'applicazione leggera per Windows 10 e Windows 11 che permette di ripristinare facilmente le classiche pagine del Pannello di controllo di Windows 7 e Windows 8 tramite [Windhawk 2.0](https://windhawk.net/). Il programma offre un'interfaccia nativa bilingue (italiano e inglese) ispirata allo stile del Pannello di controllo di Windows 7 e disegna tutte le icone integrate tramite GDI+ per mantenere una resa sempre nitida. Ogni operazione di installazione, aggiornamento, backup o rimozione passa esclusivamente da `windhawk-cli.exe`, senza modificare i file di sistema di Windows.

---

## Funzionalità principali

- **Tutte le applet in un unico posto:** Il catalogo raccoglie 15 mod per il ripristino del Pannello di controllo e 3 mod opzionali in stile Windows 7, escluse automaticamente dai preset rapidi.
- **Interfaccia nativa in stile Windows 7:** Il software è scritto in C++17 Win32 puro senza dipendenze esterne e renderizza tutte le icone Aero di Windows 7 tramite GDI+.
- **Backup automatico e modifiche reversibili:** Il programma salva un backup della configurazione di Windhawk prima di applicare le modifiche, mostra in anteprima i comandi esatti di `windhawk-cli.exe` e consente di esportare script `.ps1` o `.cmd`.
- **Controlli di compatibilità integrati:** L'interfaccia segnala eventuali conflitti noti (come mod sovrapposte o limiti su Windows Server) e mostra avvisi chiari quando una mod richiede accorgimenti particolari.
- **Avvio sicuro anche su Windows 8.1:** L'eseguibile usa caricamento dinamico del DPI e gestione strutturata delle eccezioni (SEH), così si avvia senza crash anche su Windows 8.1 a 64 bit.
- **Interfaccia bilingue:** Puoi passare da italiano (`IT`) a inglese (`EN`) in qualsiasi momento dalla barra superiore.

---

## Screenshot

### 1. Interfaccia principale

La finestra principale rileva automaticamente Windhawk 2.0, mostra stato e descrizione di ogni funzione e disegna tutte le icone in GDI+ su Windows reale.

![Interfaccia principale in italiano](docs/screenshots/main-it.png)

### 2. Prestazioni e strumenti (`Performance Information and Tools`)

La classica pagina Prestazioni e strumenti si apre nel Pannello di controllo sui sistemi Windows moderni dopo aver attivato `performance-info-tools-restorer`.

![Applet Prestazioni e strumenti ripristinata](docs/screenshots/windows-real-applet.png)

### 3. Paese e lingua (`intl.cpl`)

La mod `win7-intl-control-panel-restorer` ripristina la finestra classica di Windows 7 con le quattro schede (`Formati`, `Posizione`, `Tastiere e lingue` e `Amministrazione`). L'immagine proviene dalla pagina ufficiale della mod su Windows 10/11, poiché su Windows Server la mod si disattiva per scelta progettuale.

![Finestra Paese e lingua di Windows 7 ripristinata](docs/screenshots/win7-intl-cpl.png)

### 4. Account utente (`usercpl`)

La mod `win7-user-account-page-restorer` riporta la pagina classica Account utente (`Change your password`, `Remove your password`, `Change your picture` e la cornice Aero dell'avatar) direttamente nel Pannello di controllo.

![Pagina Account utente di Windows 7 ripristinata](docs/screenshots/win7-usercpl.png)

---

## Download e avvio rapido

1. Scarica l'ultima versione di `WindhawkControlPanelRestorer.exe` (e il relativo file `SHA256SUMS.txt`) dalla pagina [Releases](https://github.com/babamohammed2022/Windhawk-Control-Panel-Restorer/releases/latest).
2. Avvia `WindhawkControlPanelRestorer.exe` su Windows a 64 bit (non richiede installazione).
3. Se Windhawk 2.0 non è ancora presente, clicca su **Installa Windhawk 2.0...** nella barra laterale e attendi il completamento.
4. Scegli le applet desiderate — oppure usa il preset **Consigliate (sicure)** — controlla la finestra di conferma e premi **Conferma ed esegui**.
5. Clicca su **Apri Pannello di controllo** per provare le pagine ripristinate.

---

## Mod incluse

### Applet del Pannello di controllo (15)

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

- **Supporto delle mod:** Le mod Windhawk sono pensate per Windows 10 e Windows 11 a 64 bit (`x86_64`). Alcune non si attivano su Windows Server (ad esempio `win7-intl-control-panel-restorer`), e l'app mostra un avviso quando una mod richiede note o download aggiuntivi.
- **Avvio del programma:** L'eseguibile si avvia in sicurezza anche su Windows 8.1 x64 per consultare il catalogo, gestire backup o esportare script.
- **Versione di Windhawk:** Le installazioni e i backup richiedono **Windhawk 2.0** (`2.0.0-beta.1` o superiore) con `windhawk-cli.exe`.
- **Permessi:** Le installazioni standard di Windhawk richiedono i privilegi di amministratore per aggiungere o rimuovere mod, mentre le installazioni portatili lavorano nella propria cartella.

---

## Informazioni utili

- Il programma affida tutte le operazioni a `windhawk-cli.exe` e non modifica mai i file di sistema su disco.
- Alcune mod scaricano al primo avvio i componenti originali dal server simboli pubblico di Microsoft salvandoli nella propria cache locale di Windhawk; conviene leggere la descrizione di ogni mod nell'app prima di attivarla.
- Puoi mettere in pausa o disinstallare ogni mod dal pannello laterale destro, oppure ripristinare una configurazione precedente da **Ripristina backup...**.
- I dettagli tecnici sul protocollo CLI si trovano in [docs/CLI_VERIFICATION.md](docs/CLI_VERIFICATION.md), mentre le indicazioni per contribuire sono in [CONTRIBUTING.md](CONTRIBUTING.md).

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
