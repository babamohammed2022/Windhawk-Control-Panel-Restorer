# Test Report and Verification Evidence

This document records the automated checks, binary verification results, and live Windows tests performed for **Windhawk Control Panel Restorer**.

- **Verification date:** `2026-12-04`
- **Current `main` build:** `WindhawkControlPanelRestorer.exe` (`3,595,986` bytes, SHA-256 `9d5537c64dafddd88787a17fb037905dc0cf3c4da499dee7ebb56619c0098b03`, 16 core + 3 optional mods)
- **Published `v1.0.2` release binary (unchanged):** `3,584,098` bytes, SHA-256 `08e8bf11e6f23670414e4e68cb4bf5694249b30a2ee242a2dda85fa25d934d74` (tag `v1.0.2` points to `8c8a1c4` and was not modified)
- **Live Windows environment:** **Windows Server 2025 (build 26100, x64)** with **Windhawk `2.0.0-beta.1`** (`windhawk_setup_offline.exe`, installed silently with `/S`)
- **Raw text log:** [`docs/test-evidence/verification-log.txt`](test-evidence/verification-log.txt)

---

## 1. Binary and Build Verification

The compiled `WindhawkControlPanelRestorer.exe` (`3,595,986` bytes) compiles with zero warnings under MinGW-w64 (`./build_mingw.sh ./out-mingw`) and matches its generated checksum.

| Check | Result | Reference |
| :--- | :--- | :--- |
| File size (`main` build) | `3,595,986` bytes | `out-mingw/WindhawkControlPanelRestorer.exe` |
| SHA-256 (`main` build) | `9d5537c64dafddd88787a17fb037905dc0cf3c4da499dee7ebb56619c0098b03` | Verified with `sha256sum -c SHA256SUMS.txt` (`OK`) |
| Published `v1.0.2` SHA-256 | `08e8bf11e6f23670414e4e68cb4bf5694249b30a2ee242a2dda85fa25d934d74` | GitHub Release `v1.0.2` (`3,584,098` bytes, unchanged) |
| GDI+ icon rendering | `0` `DrawIconEx` calls remaining in `src/ui/` | All 27 embedded Windows 7 icons use `win::draw_gdip_icon()` |
| PE import table | `14` standard Windows DLLs only (no external runtimes) | `ADVAPI32`, `bcrypt`, `COMCTL32`, `comdlg32`, `GDI32`, `gdiplus`, `KERNEL32`, `MSIMG32`, `msvcrt`, `ole32`, `SHELL32`, `USER32`, `VERSION`, `WINHTTP` |
| Structured Exception Handling (SEH) | `__C_specific_handler` present (`1` match) | Protects applet launch and startup paths (`src/win/seh_guard.*`) |

---

## 2. Automated Test Suites

| Suite | Environment | Result | Notes |
| :--- | :--- | :--- | :--- |
| `tests_unit_linux` | Native Linux x64 (`main` 19-mod build) | **297 passed, 0 failed** | Re-run directly after adding `classic-taskbar-properties` (`verification-log.txt`) |
| `tests_unit.exe` | Wine 10.0 x64 (`50b8060` 18-mod build run) | **282 passed, 0 failed** | Cross-compiled `tests_unit.exe` also rebuilt cleanly with 0 warnings for the 19-mod catalog |
| `tests_seh.exe` | Wine 10.0 x64 (`50b8060` build run) | **55 passed, 0 failed** | Exercises custom `.seh_proc cpl_seh_invoke_raw` recovery paths |
| Windows 8.1 safe-mode startup | Wine 10.0 (`build 9600`, x64) | **PASS** | Starts cleanly in read-only compatibility mode without crashing |

---

## 3. Live Mod Testing on Windows Server 2025 (build 26100)

The table below covers all **19 mods** registered in `src/core/mod_catalog.cpp` (16 core Control Panel mods + 3 optional visual recreations). Live sessions installed each tested mod via `windhawk-cli.exe mod install <mod-id>` on Windows Server 2025 (`build 26100`) with Windhawk `2.0.0-beta.1`.

### Summary

- **10 mods** had their restored classic Control Panel UI visually confirmed (plus **2 user-supplied pages** captured on Windows Server 2025: *Personalization* and *Set Default Programs*).
- **1 helper mod** (`control-panel-revival`) was confirmed active and enabled in-place CLSID page loading.
- **1 mod** (`win7-intl-control-panel-restorer`) intentionally skips Windows Server because its `Environment()` check requires `VER_NT_WORKSTATION`.
- **1 mod** (`win8-family-safety-applet-restorer`) installed and showed its Control Panel icon, yet failed to open on Windows Server 2025.
- **4 mods** installed cleanly (`exit 0`), though their runtime UI was not visually confirmed during the heavily loaded 14-mod session.
- **1 mod** (`classic-taskbar-properties`) was audited against its official `.wh.cpp` source (`3.5.0`) and added after the AppOnFly sessions; live capture on Windows Server 2025 is still pending.
- **1 mod** (`win7-uac-recreation`) was not installed over remote desktop for session safety.

### Complete 19-Mod Matrix

| # | Windhawk Mod ID | Version Tested | CLI Install | Server Guard in Source | Live UI Result on Server 2025 | Launch Method That Worked | Screenshot / Evidence |
| :-: | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| 1 | `win7-legacy-applet-restorer` | `3.2.0` | `exit 0` | None | **PASS** — restored classic links and icons in *All Control Panel Items* and *Personalization* | `shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0` | [`win7-control-panel-items.png`](screenshots/win7-control-panel-items.png), [`win7-personalization.png`](screenshots/win7-personalization.png) |
| 2 | `win7-display-control-panel-restorer` | `1.1.0` | `exit 0` | None | **PASS** — classic DPI scaling (`100%`–`200%`) and ClearType links rendered | `shell:::{C555438B-3C23-4769-A71F-B6D3D9B6053A}` | [`win7-display.png`](screenshots/win7-display.png) |
| 3 | `performance-info-tools-restorer` | Latest (`main`) | `exit 0` | None | **PASS** — classic *Performance Information and Tools* page rendered | `shell:::{78F3955E-3B90-4184-BD14-5397C15F1EFC}` | [`windows-real-applet.png`](screenshots/windows-real-applet.png) |
| 4 | `windows-update-control-panel-restorer` | `1.1.0` | `exit 0` | None | **PASS via CLSID** — `control.exe /name Microsoft.WindowsUpdate` redirects to modern Settings | `shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{36EEF7DB-88AD-4E81-AD49-0E313F0C35F8}` | [`win7-windows-update.png`](screenshots/win7-windows-update.png) |
| 5 | `win7-intl-control-panel-restorer` | `1.0.0` | Skipped on Server | `VER_NT_WORKSTATION` required | **Skipped by design** on Windows Server; flagged inside the app UI | Desktop Windows 10/11 only (`control.exe intl.cpl`) | Documented in source audit |
| 6 | `win7-user-account-page-restorer` | Latest (`main`) | `exit 0` | None | **PASS** — classic `usercpl` layout with Aero user tile frame rendered | `control.exe /name Microsoft.UserAccounts` | [`win7-usercpl.png`](screenshots/win7-usercpl.png) |
| 7 | `win11-home-group-restorer` | `1.0.0` | `exit 0` | None | **PASS** — page opened via CLSID; grid showed a black square icon placeholder (intentionally omitted from README showcase) | `shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{67CA7650-96E6-4FDD-BB43-A8E774F73A57}` | [`apponfly_live_verified_8.png`](test-evidence/apponfly_live_verified_8.png) |
| 8 | `win8-family-safety-applet-restorer` | `1.1.0` | `exit 0` | None | **FAIL to open on Server 2025** — icon appears in Control Panel, but fails via CLSID, `control.exe /name Microsoft.ParentalControls`, single click, and double click (while clicking *Offline Files* immediately opened) | None worked on Server 2025 | Verified across live RDP sessions |
| 9 | `language-applet-restorer` | `1.0.0` | `exit 0` | None | **PASS via CLSID** — `control.exe /name Microsoft.Language` redirects to modern Settings | `shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{BF782CC9-5A52-4A17-806C-2A894FFEEAC5}` | [`win7-language.png`](screenshots/win7-language.png) |
| 10 | `win81-location-settings-restorer` | `1.0.0` | `exit 0` | None | **PASS via CLSID** — classic *Change location settings* page rendered | `shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{E9950154-C418-419E-A90A-20C5287AE24B}` | [`win7-location.png`](screenshots/win7-location.png) |
| 11 | `win7-biometric-devices-restorer` | `1.0.0` | `exit 0` | None | **PASS via CLSID** — classic *Use biometric devices with Windows* page rendered | `shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{0142E4D0-FB7A-11DC-BA4A-000FFE7AB428}` | [`win7-biometric.png`](screenshots/win7-biometric.png) |
| 12 | `win7-default-programs-applet-restorer` | `1.0.0` | `exit 0` | None | **PASS via CLSID** — `control.exe /name Microsoft.DefaultPrograms` opens nothing; both main page and *Set Default Programs* subpage verified | `shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{17CD9488-1228-4B2F-88CE-4298E93E0966}` | [`win7-default-programs.png`](screenshots/win7-default-programs.png), [`win7-set-default-programs.png`](screenshots/win7-set-default-programs.png) |
| 13 | `classic-taskbar-properties` | `3.5.0` (source audit) | Pending live run | None | **Source audited, live test pending** — added as the 16th core Control Panel mod; hooks `ms-settings:taskbar` in `explorer.exe` (`ShellExecuteW` / `ShellExecuteExW`) | `explorer.exe ms-settings:taskbar` | Official `.wh.cpp` audited (`2026-12-04`) |
| 14 | `control-panel-revival` | `1.0.0` | `exit 0` | None | **Active helper** — enables in-place CLSID loading inside Control Panel (does not block `control.exe /name` redirects) | Companion hook in `explorer.exe` | Verified via pages #4, #7, #9–#12 |
| 15 | `win7-please-wait-restorer` | Latest (`main`) | `exit 0` | — | **Installed (`exit 0`), UI unconfirmed** — theme-switch wait overlay not captured over RDP | Hooks `themeui.dll` | CLI install verified |
| 16 | `settings-to-control-panel` | Latest (`main`) | `exit 0` | None | **Installed (`exit 0`), UI unconfirmed** — blank/slow loading observed when 14 `explorer.exe` mods ran together | Hooks `ms-settings:` redirects | CLI install verified |
| 17 | `win7-network-flyout-recreation` | Latest (`main`) | `exit 0` | — | **Installed (`exit 0`), UI unconfirmed** — optional visual recreation; tray flyout unverified under 14-mod load | Tray icon / `Ctrl+H` | CLI install verified |
| 18 | `win7-action-center-recreation` | Latest (`main`) | `exit 0` | — | **Installed (`exit 0`), UI unconfirmed** — optional visual recreation; tray overflow stayed unopened | Tray flag icon | CLI install verified |
| 19 | `win7-uac-recreation` | — | Not installed | — | **Skipped intentionally** — avoids modifying secure-desktop elevation UI on a headless RDP trial | Optional visual recreation | — |

---

## 4. Known Launch Behavior Found During Testing

During live testing on Windows Server 2025 (`build 26100`), calling `control.exe /name <CanonicalName>` failed to reach three restored classic pages directly even when `control-panel-revival` was active:

| Mod ID | Current Command in `src/core/mod_catalog.cpp` | Observed Behavior on Server 2025 | Working Shell URI Workaround |
| :--- | :--- | :--- | :--- |
| `windows-update-control-panel-restorer` | `control.exe /name Microsoft.WindowsUpdate` (line 135) | Redirects to modern Windows Settings | `explorer.exe shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{36EEF7DB-88AD-4E81-AD49-0E313F0C35F8}` |
| `language-applet-restorer` | `control.exe /name Microsoft.Language` (line 325) | Redirects to modern Windows Settings | `explorer.exe shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{BF782CC9-5A52-4A17-806C-2A894FFEEAC5}` |
| `win7-default-programs-applet-restorer` | `control.exe /name Microsoft.DefaultPrograms` (line 439) | Exits without opening a window | `explorer.exe shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}\0\::{17CD9488-1228-4B2F-88CE-4298E93E0966}` |

Loading 14 simultaneous `explorer.exe`-hooked mods on a lightweight VM also noticeably delayed Control Panel rendering (up to ~10–15 seconds per window open). When running only the targeted 8-mod set during the full-resolution screenshot pass, every page rendered cleanly.

---

## 5. Additional Visual Evidence

In addition to the full-resolution, window-cropped screenshots published in [`docs/screenshots/`](screenshots/) (including the current `v1.0.2` GDI+ English and Italian main windows), the [`docs/test-evidence/`](test-evidence/) folder stores three supplementary proof captures:

1. **`apponfly_live_verified_8.png`** — 4×2 contact sheet (`1970×658`) from AppOnFly live session #2 on Windows Server 2025 (`build 26100`), including the *HomeGroup* verification tile that is intentionally excluded from the README showcase.
2. **`win_server_2025_cli_apply_proof.png`** — Live GUI execution log on Windows Server 2025 (`build 26100`) showing `windhawk-cli.exe --json mod install win7-legacy-applet-restorer -> OK (exit 0)` and `mod list -> OK (1 mod)` (*captured on an earlier 15-mod pre-`v1.0.2` build before the GDI+ icon refresh*).
3. **`wine_win81_compat_proof.png`** — Read-only compatibility mode running on Windows 8.1 x64 (`build 9600`, Wine 10.0) without crashing (*captured during the `v1.0.0` compatibility verification pass*).

![AppOnFly live session #2 contact sheet (8 pages)](test-evidence/apponfly_live_verified_8.png)

![Live Windhawk CLI install log on Windows Server 2025 (early 15-mod build)](test-evidence/win_server_2025_cli_apply_proof.png)

![Windows 8.1 compatibility mode under Wine 10.0 (v1.0.0 compatibility pass)](test-evidence/wine_win81_compat_proof.png)
