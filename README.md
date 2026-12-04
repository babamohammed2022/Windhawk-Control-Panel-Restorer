# Windhawk Control Panel Restorer

*Read this page in [Italiano](README.it.md).*

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform: Windows x64](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6.svg)](#requirements)
[![Tested on: Windows Server 2025](https://img.shields.io/badge/Tested%20on-Windows%20Server%202025-2ea44f.svg)](#screenshots)
[![Language: C++17](https://img.shields.io/badge/Language-C%2B%2B17-00599C.svg)](#building-from-source)

This repository contains **Windhawk Control Panel Restorer**, a lightweight desktop tool for Windows 10 and Windows 11 that helps you restore classic Windows 7 and Windows 8 Control Panel pages through [Windhawk 2.0](https://windhawk.net/). The application provides a native bilingual interface (English and Italian) styled after the classic Windows 7 Control Panel, and it renders all embedded icons with GDI+ for crisp scaling. Every installation, update, backup, and removal runs through the official `windhawk-cli.exe` tool without modifying Windows system files.

---

## Key Features

- **Classic applets in one place:** The catalog includes 16 Control Panel restoration mods alongside 3 optional Windows 7 visual recreation mods that stay excluded from automatic presets.
- **Native Windows 7-style interface:** The application is written in native Win32 C++17 with no external runtime dependencies, and it draws all embedded Windows 7 Aero icons using GDI+.
- **Automatic backups and reversible changes:** The tool exports a Windhawk configuration backup before applying changes, shows the exact `windhawk-cli.exe` commands in advance, and lets you export `.ps1` or `.cmd` scripts.
- **Built-in compatibility checks:** The interface flags known conflicts (such as overlapping mods or Windows Server limitations), notes mods that require extra system components, and keeps your existing setup easy to inspect.
- **Broad startup safety:** The executable targets 64-bit Windows with dynamic DPI loading and a structured exception handler (SEH), so it launches cleanly on Windows 8.1 x64 as well without crashing.
- **Bilingual experience:** You can switch between English (`EN`) and Italian (`IT`) at any time from the top bar.

---

## Screenshots

All screenshots below were captured during live testing on **Windows Server 2025 (build 26100)** with Windhawk `2.0.0-beta.1`. Click any image to view it at full resolution.

### Main Application Interface

The main window detects an active Windhawk 2.0 installation, displays status badges and descriptions for each feature, and renders all embedded Windows 7 Aero icons with GDI+.

![Main application interface in English](docs/screenshots/main-en.png)

### Restored Control Panel Pages

| **All Control Panel Items** (`win7-legacy-applet-restorer`) | **Personalization** (`win7-legacy-applet-restorer`) |
| :---: | :---: |
| ![All Control Panel Items](docs/screenshots/win7-control-panel-items.png) | ![Classic Personalization page](docs/screenshots/win7-personalization.png) |

| **Display** (`win7-display-control-panel-restorer`) | **Performance Information and Tools** (`performance-info-tools-restorer`) |
| :---: | :---: |
| ![Classic Display page](docs/screenshots/win7-display.png) | ![Restored Performance Information and Tools applet](docs/screenshots/windows-real-applet.png) |

| **Windows Update** (`windows-update-control-panel-restorer`) | **User Accounts (`usercpl`)** (`win7-user-account-page-restorer`) |
| :---: | :---: |
| ![Classic Windows Update page](docs/screenshots/win7-windows-update.png) | ![Restored Windows 7 User Accounts page](docs/screenshots/win7-usercpl.png) |

| **Default Programs** (`win7-default-programs-applet-restorer`) | **Set Default Programs** (`win7-default-programs-applet-restorer`) |
| :---: | :---: |
| ![Classic Default Programs page](docs/screenshots/win7-default-programs.png) | ![Classic Set Default Programs page](docs/screenshots/win7-set-default-programs.png) |

| **Language** (`language-applet-restorer`) | **Location Settings** (`win81-location-settings-restorer`) |
| :---: | :---: |
| ![Classic Language page](docs/screenshots/win7-language.png) | ![Classic Location Settings page](docs/screenshots/win7-location.png) |

**Biometric Devices** (`win7-biometric-devices-restorer`):

![Classic Biometric Devices page](docs/screenshots/win7-biometric.png)

---

## Download and Quick Start

1. Download the latest `WindhawkControlPanelRestorer.exe` (and optional `SHA256SUMS.txt`) from the [Releases](https://github.com/babamohammed2022/Windhawk-Control-Panel-Restorer/releases/latest) page.
2. Run `WindhawkControlPanelRestorer.exe` on a 64-bit Windows system (no installer is required).
3. If Windhawk 2.0 is not installed yet, click **Install Windhawk 2.0...** in the left sidebar and wait for the setup to finish.
4. Select the applets you want—or pick the **Recommended (safe)** preset—and review the confirmation dialog before clicking **Confirm & run**.
5. Click **Open Control Panel** to try the restored pages.

---

## Included Mods

### Control Panel Applets (16)

| Feature | Windhawk Mod ID | Description |
| :--- | :--- | :--- |
| Classic Vista & Windows 7 Applets | `win7-legacy-applet-restorer` | Restores hidden Control Panel links and legacy pages in memory. |
| Classic Display Settings | `win7-display-control-panel-restorer` | Restores classic text scaling, ClearType, and display customization links. |
| Performance Information & Tools | `performance-info-tools-restorer` | Brings back the classic Windows Experience Index and tools page. |
| Classic Windows Update | `windows-update-control-panel-restorer` | Restores the classic Windows 8.1-style Windows Update page. |
| Region and Language (Win 7) | `win7-intl-control-panel-restorer` | Restores the four-tab Windows 7 `intl.cpl` dialog on desktop Windows 10/11. |
| User Accounts | `win7-user-account-page-restorer` | Restores the classic `usercpl` account management page. |
| Classic HomeGroup | `win11-home-group-restorer` | Brings back the classic HomeGroup page layout. |
| Family Safety | `win8-family-safety-applet-restorer` | Restores the Windows 8 Family Safety applet. |
| Classic Language Settings | `language-applet-restorer` | Restores the classic Language Control Panel page. |
| Location Settings | `win81-location-settings-restorer` | Restores the classic Location Settings applet. |
| Biometric Devices | `win7-biometric-devices-restorer` | Restores the classic Biometric Devices applet. |
| Default Programs | `win7-default-programs-applet-restorer` | Restores the classic Default Programs and file association window. |
| Classic Taskbar & Start Menu Properties | `classic-taskbar-properties` | Recreates the classic Windows 7 Taskbar, Start Menu, and Toolbars properties dialog. |
| Unblock Control Panel Pages | `control-panel-revival` | Prevents Windows from redirecting classic Control Panel links to modern Settings. |
| Classic "Please Wait" Screen | `win7-please-wait-restorer` | Restores the classic wait overlay when switching themes or colors. |
| Redirect Settings to Control Panel | `settings-to-control-panel` | Redirects supported modern Settings pages back to their classic Control Panel equivalents. |

### Optional Visual Recreations (3)

These optional mods are never selected by automatic presets, so you can enable them individually whenever you want.

| Feature | Windhawk Mod ID | Description |
| :--- | :--- | :--- |
| Network Flyout (Win 7 style) | `win7-network-flyout-recreation` | Recreates the classic Windows 7 network tray flyout and Network Center map. |
| Action Center (Win 7/8.1 style) | `win7-action-center-recreation` | Recreates the classic Action Center flag, flyout, and recovery links. |
| UAC Prompt (Win 7/8.1/10 style) | `win7-uac-recreation` | Recreates the classic User Account Control elevation dialog. |

---

## Requirements

- **Tested environment:** The application and the restored Control Panel pages shown above were live-tested on **Windows Server 2025 (build 26100)** with Windhawk `2.0.0-beta.1`. On Windows Server 2025, `win7-intl-control-panel-restorer` skips execution because it requires a desktop workstation edition, and `win8-family-safety-applet-restorer` does not open even though its icon appears.
- **Mod support:** The Windhawk mods target 64-bit Windows 10 and Windows 11 (`x86_64`). Some mods do not run on Windows Server (for example, `win7-intl-control-panel-restorer`), and a few display a notice inside the app when extra setup or symbol downloads are involved.
- **Application startup:** The executable starts safely on Windows 8.1 x64 as well for browsing, backup inspection, and script export.
- **Windhawk version:** Live installs and backups require **Windhawk 2.0** (`2.0.0-beta.1` or newer) with `windhawk-cli.exe`.
- **Permissions:** Standard Windhawk installations require administrator privileges when modifying mods, while portable installations work inside their own folder.

---

## Good to Know

- The application delegates all mod actions to `windhawk-cli.exe` and never patches Windows files on disk.
- Some third-party mods fetch original Microsoft binaries from Microsoft's public symbol server on first use and keep them in their own private Windhawk cache; read each mod's description inside the app before enabling it.
- You can pause or uninstall any mod directly from the right-hand detail panel, or restore an earlier backup from **Restore backup...** in the sidebar.
- Additional CLI protocol notes are available in [docs/CLI_VERIFICATION.md](docs/CLI_VERIFICATION.md), full test results and evidence are archived in [docs/TEST_REPORT.md](docs/TEST_REPORT.md), and contribution guidelines are listed in [CONTRIBUTING.md](CONTRIBUTING.md).

---

## Building from Source

You can build the standalone executable either natively on Windows or by cross-compiling from Linux.

### Windows (MSVC + CMake)

```bat
build_msvc.bat
```

### Linux (MinGW-w64 cross-compilation)

```bash
./build_mingw.sh ./out-mingw
```

The script produces `WindhawkControlPanelRestorer.exe` together with unit and SEH test binaries inside `out-mingw/`. You can run the native Linux unit tests directly with `./out-mingw/tests_unit_linux`, or run the full automated Windows suite under Wine with `./tests/run_wine_e2e.sh ./out-mingw`.

---

## License and Credits

This project's source code is released under the [MIT License](LICENSE). This tool is an independent community project that connects to [Windhawk](https://windhawk.net/) and the official Windhawk mod repository. Detailed source and copyright credits for the embedded Windows 7 icons are documented directly in [`src/win/embedded_icons.h`](src/win/embedded_icons.h).
