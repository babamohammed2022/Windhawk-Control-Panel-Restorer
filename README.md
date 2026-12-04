# Windhawk Control Panel Restorer

**English** | [Italiano](README.it.md)

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform: Windows 10/11 x64](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6.svg)](#requirements)
[![Language: C++17 Win32](https://img.shields.io/badge/C%2B%2B17-Native%20Win32%20%2B%20GDI%2B-1E7145.svg)](#building-from-source)

This repository contains the source code, build scripts, and test suite for **Windhawk Control Panel Restorer**, a native Win32 (C++17) application for 64-bit Windows 10 and Windows 11. The user interface follows the layout of the classic Windows 7 Control Panel and includes both English and Italian localizations.

The application helps users detect **Windhawk 2.0**, identify mod conflicts, back up existing configurations, and install or manage **15 classic Control Panel restoration mods** along with **3 optional Windows 7 interface recreation mods**. All operations are executed exclusively through the official **`windhawk-cli.exe`** command-line tool; the program never modifies Windows system files or registry keys directly.

> **Disclaimer:** This repository is an independent open-source community project and is not officially affiliated with **Windhawk** (`ramensoftware`) or **Microsoft**.
>
> **Pre-release notice:** Windhawk 2.0 (`2.0.0-beta.1`) is currently a pre-release build that is required because it introduces `windhawk-cli.exe`. The latest stable release (`v1.7.3`) does not include the command-line interface. For this reason, the application always displays an explicit warning and requires user confirmation before downloading or launching the official installer.

---

## Screenshots

The images below illustrate the graphical interface in English and Italian, the optional mods filter, and a restored applet running on a live Windows system.

| Main Interface (English) | Main Interface (Italian — Preset Selected) |
|---|---|
| ![Main window in English](docs/screenshots/main-en.png) | ![Main window in Italian with recommended preset](docs/screenshots/main-it.png) |

| Optional Windows 7 Mods (`Optional (3)`) | Live Restored Applet on Windows Server 2025 (v2b test) |
|---|---|
| ![Optional mods view with GDI+ icons](docs/screenshots/optional-mods-it.png) | ![Restored Performance Information and Tools applet](docs/screenshots/windows-real-applet.png) |

---

## Key Features

- **Read-only Windhawk 2.0 detection:** The application locates existing Windhawk installations without altering the system by inspecting `--windhawk-dir`, `WINDHAWK_APP_ROOT`, `WINDHAWK_UI_PATH`, the `Uninstall\Windhawk` registry keys, default installation folders, and `PATH`. It clearly reports whether Windhawk is ready as version 2.0 (Portable or Standard `HKLM`), running a legacy 1.x version, incomplete (missing `windhawk.ini` or `windhawk-core.dll`), or not installed.
- **Guided installation of Windhawk 2.0 (Pre-release):**
  - The setup dialog displays an explicit pre-release notice and requires the user to tick a confirmation checkbox before downloading anything.
  - Users can choose between the online installer (`windhawk_setup.exe`, approximately 17.8 MB) and the offline installer (`windhawk_setup_offline.exe`, approximately 170.5 MB), and they can launch it interactively, silently in Standard mode (`/S /STANDARD`), or silently in Portable mode (`/S /PORTABLE /D=<folder>`).
  - Download URLs are restricted to a strict HTTPS allowlist pointing to `github.com/ramensoftware/windhawk/releases`. Every downloaded file is verified using SHA-256 via Windows CNG (`bcrypt.dll`) and checked for a valid Authenticode signature via `WinVerifyTrust`.
- **Real-time compatibility and conflict analysis:**
  - The engine detects blocking conflicts, including the incompatibility between `win7-legacy-applet-restorer` and `restore-classic-cpls`, as well as local `external@<id>` mod variants.
  - It warns the user about known functional overlaps among `control-panel-revival`, `settings-to-control-panel`, `win7-display-control-panel-restorer`, `win7-intl-control-panel-restorer`, `language-applet-restorer`, and `win11-home-group-restorer`.
  - On Windows 11 23H2 and newer, it recommends adding `control-panel-revival` with a single click whenever `win7-default-programs-applet-restorer` is selected.
  - It checks host architecture (`x64` vs. `ARM64`), minimum Windows build numbers, Windows Server restrictions, `svchost.exe` target processes, and the mandatory `consent.exe` inclusion step for `win7-uac-recreation`.
- **Protection of existing configurations:**
  - Mods that are already installed are skipped by default unless the user explicitly chooses to reinstall them in the confirmation dialog.
  - Before installing or removing mods, the application can automatically export a JSON backup using `windhawk-cli data export`. When restoring a backup, it previews the snapshot contents with `data inspect` and requires confirmation before running `data import --yes`.
  - Users can review the exact `windhawk-cli.exe` commands before execution and export the planned actions as standalone **PowerShell (`.ps1`)** or **Batch (`.cmd`)** scripts.
- **Transparent UAC elevation:** The executable starts with standard user privileges (`asInvoker`). When modifying a Standard installation requires administrator rights (`osError == 5`), the application offers to relaunch itself with elevation through `ShellExecuteExW("runas")`.
- **Anti-aliased GDI+ icon and interface rendering:** The UI relies solely on the built-in `gdiplus.dll` library, with no external dependencies.
  - On real Windows systems, the application extracts the native Control Panel icon (`imageres.dll,-27`, falling back to `control.exe,0` or `shell32.dll,-22`) at its highest available resolution (`256×256`) and downsamples it with GDI+ `InterpolationModeHighQualityBicubic` and `WrapModeTileFlipXY`.
  - Individual applet icons, optional recreation icons, status indicators, the UAC shield, checkboxes, step circles, buttons, and status pills are drawn as 3× supersampled GDI+ vector graphics and composited via premultiplied `32bpp PARGB` `AlphaBlend`.
- **Guided workflow and accessibility:**
  - A three-step header guides the user through the entire process: first install Windhawk 2.0, then pick the features to restore, and finally click Install.
  - Quick-selection presets (`Recommended (safe)`, `All classic applets`, and `Clear`) apply strictly to the core Control Panel mods.
  - A collapsible command log drawer streams live CLI output, supports cooperative cancellation (`Ctrl+Break`, returning exit code `9`), and allows copying or saving the log to disk.
  - The window supports Per-Monitor V2 DPI scaling, respects Windows High Contrast mode (`SPI_GETHIGHCONTRAST`), and can be navigated entirely with the keyboard.

---

## Included Mod Catalog (15 Core + 3 Optional)

All mod metadata in this repository has been verified directly against the official `.wh.cpp` source files in [`ramensoftware/windhawk-mods`](https://github.com/ramensoftware/windhawk-mods). Mods marked **MS-DL** download original Microsoft DLL files from `msdl.microsoft.com` on first run; each file is verified against pinned SHA-256 hashes and stored locally by the mod itself.

### Core Control Panel Mods (15)

These 15 mods restore classic Control Panel applets, unblock legacy navigation paths, or redirect modern `ms-settings:` links back to the Control Panel.

| # | Mod ID | Description | Architecture | Notes |
|---:|---|---|---|---|
| 1 | [`win7-legacy-applet-restorer`](https://windhawk.net/mods/win7-legacy-applet-restorer) | This mod restores hidden Windows Vista and Windows 7 Control Panel links and legacy pages. | x64 / ARM64 | It conflicts with `restore-classic-cpls`. |
| 2 | [`win7-display-control-panel-restorer`](https://windhawk.net/mods/win7-display-control-panel-restorer) | This mod restores the classic Display applet, including text scaling and ClearType options. | x64 only | It requires a first-run MS-DL download. |
| 3 | [`performance-info-tools-restorer`](https://windhawk.net/mods/performance-info-tools-restorer) | This mod restores the classic Performance Information and Tools page (Windows Experience Index). | x64 / ARM64 | It requires a first-run MS-DL download. |
| 4 | [`windows-update-control-panel-restorer`](https://windhawk.net/mods/windows-update-control-panel-restorer) | This mod restores the classic Windows Update Control Panel page. | x64 only | It requires a first-run MS-DL download. |
| 5 | [`win7-intl-control-panel-restorer`](https://windhawk.net/mods/win7-intl-control-panel-restorer) | This mod restores the classic Windows 7 Region and Language dialog (`intl.cpl`). | x64 only | It requires a first-run MS-DL download, runs without a crash guard, and does not support Windows Server. |
| 6 | [`win7-user-account-page-restorer`](https://windhawk.net/mods/win7-user-account-page-restorer) | This mod restores the classic User Accounts Control Panel page. | x64 only | It requires a first-run MS-DL download. |
| 7 | [`win11-home-group-restorer`](https://windhawk.net/mods/win11-home-group-restorer) | This mod restores the classic HomeGroup page inside the Control Panel. | x64 only | It requires a first-run MS-DL download and is visual only because HomeGroup services were removed in Windows 10 1803. |
| 8 | [`win8-family-safety-applet-restorer`](https://windhawk.net/mods/win8-family-safety-applet-restorer) | This mod restores the classic Parental Controls / Family Safety applet. | x64 only | It requires a first-run MS-DL download and injects into `svchost.exe`. |
| 9 | [`language-applet-restorer`](https://windhawk.net/mods/language-applet-restorer) | This mod restores the classic Windows 10 1709 Language Control Panel applet. | x64 only | It requires a first-run MS-DL download. |
| 10 | [`win81-location-settings-restorer`](https://windhawk.net/mods/win81-location-settings-restorer) | This mod restores the classic Location Settings applet. | x64 only | It requires a first-run MS-DL download. Preferences saved inside the applet remain active after disabling the mod. |
| 11 | [`win7-biometric-devices-restorer`](https://windhawk.net/mods/win7-biometric-devices-restorer) | This mod restores the classic Biometric Devices applet. | x64 only | It requires a first-run MS-DL download and injects into `svchost.exe`. |
| 12 | [`win7-default-programs-applet-restorer`](https://windhawk.net/mods/win7-default-programs-applet-restorer) | This mod restores the classic Default Programs applet. | x64 only | It requires a first-run MS-DL download and updates `HKCU` `UserChoice`. On Windows 11 23H2+, pair it with `control-panel-revival`. |
| 13 | [`control-panel-revival`](https://windhawk.net/mods/control-panel-revival) | This mod prevents Windows from redirecting classic Control Panel links to the Settings app. | x64 / ARM64 | It is recommended as a companion mod on Windows 11 23H2 and newer. |
| 14 | [`win7-please-wait-restorer`](https://windhawk.net/mods/win7-please-wait-restorer) | This mod replaces the full-screen theme-switch overlay with the compact classic "Please wait" box. | x64 / ARM64 | It uses private symbols for `themeui.dll` and downloads no external DLLs. |
| 15 | [`settings-to-control-panel`](https://windhawk.net/mods/settings-to-control-panel) | This mod intercepts modern `ms-settings:` URIs and redirects them to matching Control Panel pages. | x64 / ARM64 | It has documented hook overlaps with mods #2 and #13. |

### Optional Windows 7 UI Recreation Mods (3)

The three optional mods listed below are excluded from automatic presets so that standard selections remain focused on the Control Panel. You can view them using the **`Optional (3)`** sidebar filter, where each row displays an `Optional` badge. None of these three mods download external Microsoft DLLs.

| # | Mod ID | Version | Architecture | Target Processes | Description & Requirements |
|---:|---|---:|---|---|---|
| 16 | [`win7-network-flyout-recreation`](https://windhawk.net/mods/win7-network-flyout-recreation) | `5.2.0` | x64 / ARM64 | `explorer.exe`, `control.exe`, `RetroBar.exe` | This mod recreates the Windows 7 network tray flyout and restores the classic visual map and links in Network and Sharing Center. On Windows 11, tray flyout interception requires a classic taskbar (such as StartAllBack, RetroBar, or ExplorerPatcher), and the network icon must remain visible in the main tray area. |
| 17 | [`win7-action-center-recreation`](https://windhawk.net/mods/win7-action-center-recreation) | `2.2.0` | x64 only | `explorer.exe`, `control.exe` | This mod recreates the Windows 7/8.1 Action Center flag icon and flyout, and it restores the Troubleshooting and Recovery links inside *Security and Maintenance*. On Windows 11, it works best with a Windows 10-style taskbar (for example via ExplorerPatcher). |
| 18 | [`win7-uac-recreation`](https://windhawk.net/mods/win7-uac-recreation) | `1.2.0` | x64 only | `consent.exe` | This mod recreates five classic UAC dialog skins while preserving Windows security checks and the secure desktop. **Required step:** because Windhawk excludes `consent.exe` by default, you must add `consent.exe` to the *Process inclusion list* under *Settings → Advanced settings → More advanced settings*. Pressing **`Ctrl+Shift+F10`** immediately restores the native UAC prompt. |

---

## Requirements

- Full automated mod management requires **Windows 10 or Windows 11 (64-bit)**. The prebuilt executable targets `x64`, compiles against the Windows 8.1 SDK baseline (`_WIN32_WINNT=0x0603`), uses a statically linked runtime, and imports exclusively standard built-in Windows DLLs, including `gdiplus.dll`.
- Automated installation and removal require **Windhawk version `2.0.0-beta.1` or newer**. If it is not already installed on Windows 10 or 11, the application provides a guided dialog to download and install the official release.
- On **Windows 8.1 (64-bit)** (as well as Windows Server 2012 R2), the executable starts safely in **compatibility browsing mode** without crashing and disables the Windhawk 2.0 auto-installer (since Windhawk 2.0 dropped Windows 7/8/8.1 support). From there, users can inspect the catalog, launch existing system applets, export scripts for Windows 10/11 machines, or open official Windhawk mod pages for manual use with Windhawk `1.7.3`.

---

## Command-Line Options

You can pass the following optional switches when launching the executable:

```text
WindhawkControlPanelRestorer.exe [--lang it|en] [--windhawk-dir <folder>] [--no-default-probe] [--log-collapsed | --log-expanded]
```

- `--lang it|en`: This option overrides the automatic Windows UI language detection and forces Italian or English.
- `--windhawk-dir <folder>` (alias `--app-root`): This option specifies a custom Windhawk installation directory, which is useful for portable setups or isolated testing.
- `--no-default-probe`: This option disables automatic scanning of default directories, registry keys, and `PATH`.
- `--log-collapsed` / `--log-expanded`: These options choose whether the technical CLI log drawer starts collapsed (the default) or expanded.

---

## Building from Source

### Building on Windows (Visual Studio 2022 + CMake)

To build natively on Windows, double-click `build_msvc.bat` or run the following commands inside an **x64 Native Tools Command Prompt**:

```bat
cmake -S . -B build-msvc -A x64
cmake --build build-msvc --config Release --parallel
.\build-msvc\Release\tests_unit.exe
```

When the build finishes, the compiled executable is placed at `build-msvc\Release\WindhawkControlPanelRestorer.exe`.

### Cross-Compiling from Linux (MinGW-w64)

To cross-compile a standalone 64-bit Windows executable on Debian or Ubuntu, install MinGW-w64 and run the build script:

```bash
sudo apt-get install -y g++-mingw-w64-x86-64 mingw-w64-tools
chmod +x build_mingw.sh
./build_mingw.sh ./out-mingw
```

This script produces a statically linked `out-mingw/WindhawkControlPanelRestorer.exe` (requiring no `libgcc` or `libstdc++` DLLs), along with `mock-windhawk-cli.exe`, `tests_unit.exe`, and `tests_unit_linux`.

---

## Running Tests

### Core Unit Tests (Linux and Windows)

The platform-independent core library includes 282 unit test assertions that can be executed on both Linux and Windows:

```bash
./out-mingw/tests_unit_linux      # Runs the native Linux unit test suite
wine64 ./out-mingw/tests_unit.exe # Runs the Windows PE unit test binary under Wine
wine64 ./out-mingw/tests_seh.exe  # Runs the 55 frame-based SEH (non-VEH) anti-crash assertions
```

### Headless GUI E2E Suite on Linux (Wine + Xvfb)

The repository includes an automated end-to-end GUI script that exercises the application against `mock-windhawk-cli.exe` and captures screenshots:

```bash
sudo apt-get install -y wine64 xvfb xdotool scrot fonts-dejavu-core
chmod +x tests/run_wine_e2e.sh
./tests/run_wine_e2e.sh ./out-mingw
```

### Isolated E2E Suite on Windows

On a real Windows host, you can run the PowerShell verification script without modifying any existing Windhawk configuration:

```powershell
.\tests\test_windows_e2e.ps1 -BinDir .\build-msvc\Release

# You can also append -ProbeRealWindhawk to perform a read-only check on an existing installation:
.\tests\test_windows_e2e.ps1 -BinDir .\build-msvc\Release -ProbeRealWindhawk
```

---

## Verification Status

The table below distinguishes components that have already been verified from those that still require testing on a live Windows host.

| Area | Status | Details |
|---|---|---|
| `windhawk-cli.exe` (`2.0.0-beta.1`) contract and 18 `.wh.cpp` sources | **Verified against official sources** | Full verification notes are recorded in [`docs/CLI_VERIFICATION.md`](docs/CLI_VERIFICATION.md). |
| MinGW-w64 x64 cross-compilation with static runtime and `gdiplus.dll` | **Verified** | The build completes with zero warnings under GCC 14 (`win32` threading model). |
| Core unit tests (282 assertions) | **Verified** | All 282 assertions pass on native Linux and inside Wine 10.0 (`tests_unit.exe`), including Windows 8.1/8/7/Server 2012 R2 checks. |
| Frame-based SEH anti-crash tests (55 assertions, non-VEH) | **Verified** | All 55 assertions pass inside Wine 10.0 (`tests_seh.exe`) in both Windows 10 and Windows 8.1 (`6.3.9600`) modes, with zero `AddVectoredExceptionHandler` imports. |
| GDI+ icon rendering, `Optional (3)` filter, IT/EN switching, presets, dialogs, and live mock log | **Verified in Wine 10.0 + Xvfb** | All generated screenshots have been visually inspected after running the E2E suite. |
| Windhawk `2.0.0-beta.1` download, SHA-256, Authenticode, `/S /PORTABLE` and `/S /STANDARD`, and full CLI lifecycle | **Verified on real Windows** | These flows were tested on Windows Server 2025 (`10.0.26100` x64, Administrator) using the prior `v2b` build. |
| Live installation of `performance-info-tools-restorer` and opening the restored applet | **Verified on real Windows** | Windhawk downloaded `PerfCenterCPL.dll` and opened the classic applet without restarting (`docs/screenshots/windows-real-applet.png`). |
| Native `imageres.dll,-27` GDI+ downsampling and live injection of the remaining 13 core and 3 optional mods | **Pending real-Windows test** | These items should be verified on a live Windows 10 or Windows 11 64-bit machine (`consent.exe` must be added for the UAC mod). |
| Interactive non-admin UAC `runas` prompt | **Pending real-Windows test** | The `osError=5` handling flow has been verified against `mock-windhawk-cli.exe`, but not yet triggered interactively as a standard user. |
| Native MSVC 2022 compilation (`build_msvc.bat`) | **Pending Windows CI run** | Automated compilation and testing are configured in `.github/workflows/build.yml`. |

---

## Project Structure

The repository is organized into the following directories and top-level files:

```text
windhawk-control-panel-restorer/
├── .github/workflows/
│   ├── build.yml               # Runs Windows MSVC and Linux MinGW builds and tests on CI
│   └── release.yml             # Publishes a GitHub Release with .exe and SHA256SUMS.txt on v* tags
├── docs/
│   ├── CLI_VERIFICATION.md     # Documents the verified Windhawk 2.0 CLI contract and mod metadata
│   └── screenshots/            # Contains curated screenshots displayed in this README
├── res/
│   ├── app.ico                 # Multi-resolution application icon (16/24/32/48 BGRA DIB + 256 PNG)
│   ├── app.manifest            # Enables ComCtl32 v6, asInvoker, PerMonitorV2 DPI, and longPathAware
│   ├── app.rc / resource.h     # Embeds the icon, manifest, and PE version metadata
├── src/
│   ├── core/                   # Holds platform-independent C++17 logic covered by unit tests
│   ├── win/                    # Implements Win32 helpers and the GDI+ icon/vector rendering engine
│   └── ui/                     # Implements the native Win32 Windows 7 Control Panel UI and dialogs
├── tests/                      # Contains unit tests, mock windhawk-cli.exe, and Wine/PowerShell E2E scripts
├── CMakeLists.txt              # Configures CMake builds for MSVC, MinGW, and Linux unit tests
├── build_mingw.sh              # Cross-compiles the Windows binaries from Linux
├── build_msvc.bat              # Builds the Release executable natively with Visual Studio 2022
├── CONTRIBUTING.md             # Lists contribution guidelines and the pull request checklist
├── LICENSE                     # Contains the full text of the MIT License
├── README.md                   # Provides the English repository documentation
└── README.it.md                # Provides the Italian repository documentation
```

---

## Credits & References

- **[Windhawk](https://windhawk.net/)** is developed by **[ramensoftware](https://github.com/ramensoftware/windhawk)**, who provides the customization platform and the official `windhawk-cli.exe` 2.0 command-line tool.
- **[`ramensoftware/windhawk-mods`](https://github.com/ramensoftware/windhawk-mods)** hosts the official mods managed by this application, authored by **[babamohammed](https://github.com/babamohammed2022)**.
- The embedded Windows 7 Aero icons (`src/win/embedded_icons.h`, stored as Base64-encoded 32-bit RGBA PNG frames at exact canonical pixel-hinted sizes `16`, `24`, `32`, `48`, and `64` px) and `res/app.ico` originate from classic Windows 7 system resources (`imageres.dll`, `shell32.dll`, `DDORes.dll`, `Display.dll`, `themecpl.dll`, and `wuapi.dll` via Windhawk's official `resource-redirect-themes` Pane7 archive) as well as the UAC shield, Action Center flag, and Family Safety icons extracted with author permission from `babamohammed`'s Windhawk mods (`win7-action-center-recreation` and `win8-family-safety-applet-restorer`). Runtime system DLL extraction and 3× supersampled GDI+ vector glyphs remain as automatic fallbacks. Original Windows 7 system icon artwork remains the copyright of Microsoft Corporation and is not covered by the MIT License that governs this project's source code.
- The **[WinClassic Control Panel Restoration Thread](https://winclassic.net/thread/3817/secure-restoration-control-applets-windows)** serves as the community reference for safely restoring classic Control Panel applets.

## License

This project is licensed under the [MIT License](LICENSE). You can read the full license terms in the [`LICENSE`](LICENSE) file.
