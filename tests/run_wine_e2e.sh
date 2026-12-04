#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="${1:-${ROOT_DIR}/out-mingw}"
ART_DIR="${ROOT_DIR}/test-artifacts"
mkdir -p "${ART_DIR}"

WINE_TMP_PARENT="/tmp/wcpr-wine-$(id -u)"
mkdir -p "${WINE_TMP_PARENT}"
export WINEPREFIX="${WINEPREFIX:-${WINE_TMP_PARENT}/prefix}"
export WINEDEBUG="-all"
export DISPLAY=":99"

WINE_BIN="$(command -v wine64 || command -v /usr/lib/wine/wine64 || command -v wine || true)"
if [[ -z "${WINE_BIN}" ]]; then
    echo "ERROR: wine / "${WINE_BIN}" not found in PATH"
    exit 1
fi
echo "==> Using Wine binary: ${WINE_BIN}"

if [[ ! -f "${BIN_DIR}/WindhawkControlPanelRestorer.exe" || ! -f "${BIN_DIR}/mock-windhawk-cli.exe" ]]; then
    echo "ERROR: Build binaries first with ./build_mingw.sh"
    exit 1
fi

echo "==> 1. Running native Linux unit tests..."
if [[ -x "${BIN_DIR}/tests_unit_linux" ]]; then
    "${BIN_DIR}/tests_unit_linux"
fi

echo "==> 2. Running Windows unit test PE under Wine..."
"${WINE_BIN}" "${BIN_DIR}/tests_unit.exe"

if [[ -f "${BIN_DIR}/tests_seh.exe" ]]; then
    echo "==> 2b. Running Windows frame-based SEH (non-VEH) anti-crash tests under Wine..."
    "${WINE_BIN}" "${BIN_DIR}/tests_seh.exe"
fi

echo "==> 3. Running direct mock-windhawk-cli contract tests under Wine..."
MOCK_DIR="${ART_DIR}/mock-windhawk"
rm -rf "${MOCK_DIR}"
mkdir -p "${MOCK_DIR}"
cp "${BIN_DIR}/mock-windhawk-cli.exe" "${MOCK_DIR}/windhawk-cli.exe"
printf '[Storage]\r\nPortable=1\r\nAppDataPath=Data\r\n' > "${MOCK_DIR}/windhawk.ini"
cat > "${MOCK_DIR}/mock-state.json" <<'EOF'
{
  "mods": [
    {
      "id": "control-panel-revival",
      "version": "1.0",
      "name": "Control Panel Revival",
      "author": "Undisputed",
      "enabled": true,
      "disabled": false,
      "updateAvailable": false
    },
    {
      "id": "win7-please-wait-restorer",
      "version": "1.0",
      "name": "Windows 7/8.1 Please Wait Restorer",
      "author": "Undisputed",
      "enabled": false,
      "disabled": true,
      "updateAvailable": true
    },
    {
      "id": "restore-classic-cpls",
      "version": "1.0",
      "name": "Restore Classic CPLs (external conflict test)",
      "author": "Anixx",
      "enabled": true,
      "disabled": false,
      "updateAvailable": false
    }
  ]
}
EOF

WIN_MOCK_DIR="Z:${MOCK_DIR//\//\\}"
VER_OUT="$("${WINE_BIN}" "${MOCK_DIR}/windhawk-cli.exe" --version | tr -d '\r')"
echo "    mock --version: ${VER_OUT}"
echo "${VER_OUT}" | grep -q "windhawk-cli 2.0.0-beta.1 (mock)"

# Verify destructive gate without --yes returns exit 2
set +e
"${WINE_BIN}" "${MOCK_DIR}/windhawk-cli.exe" --json --app-root "${WIN_MOCK_DIR}" mod remove control-panel-revival >/dev/null
RC_NOYES=$?
set -e
if [[ "${RC_NOYES}" -ne 2 ]]; then
    echo "FAIL: expected exit 2 without --yes, got ${RC_NOYES}"
    exit 1
fi
echo "    destructive remove without --yes -> exit ${RC_NOYES} (OK)"

# Verify install, disable, enable, export, remove cycle
"${WINE_BIN}" "${MOCK_DIR}/windhawk-cli.exe" --json --app-root "${WIN_MOCK_DIR}" mod install language-applet-restorer --disabled | grep -q '"enabled":false'
"${WINE_BIN}" "${MOCK_DIR}/windhawk-cli.exe" --json --app-root "${WIN_MOCK_DIR}" mod enable language-applet-restorer | grep -q '"enabled":true'
"${WINE_BIN}" "${MOCK_DIR}/windhawk-cli.exe" --json --app-root "${WIN_MOCK_DIR}" data export --out "${WIN_MOCK_DIR}\\bk.json" | grep -q '"success":true'
"${WINE_BIN}" "${MOCK_DIR}/windhawk-cli.exe" --json --app-root "${WIN_MOCK_DIR}" --yes mod remove language-applet-restorer | grep -q '"removed":true'
# Verify access denied UAC envelope (exit 12, osError: 5)
set +e
UAC_OUT="$(MOCK_WINDHAWK_ERROR=access_denied "${WINE_BIN}" "${MOCK_DIR}/windhawk-cli.exe" --json --app-root "${WIN_MOCK_DIR}" mod install language-applet-restorer)"
RC_UAC=$?
set -e
if [[ "${RC_UAC}" -ne 12 ]] || ! echo "${UAC_OUT}" | grep -q '"osError":5'; then
    echo "FAIL: expected exit 12 + osError:5, got rc=${RC_UAC} out=${UAC_OUT}"
    exit 1
fi
echo "    mock lifecycle + backup + UAC osError=5 contract checks passed!"

echo "==> 4. Starting Xvfb headless display (1280x820x24) for GUI screenshots & interaction..."
Xvfb "${DISPLAY}" -screen 0 1280x820x24 -nolisten tcp >/dev/null 2>&1 &
XVFB_PID=$!
cleanup() {
    kill "${APP_PID:-}" 2>/dev/null || true
    kill "${XVFB_PID:-}" 2>/dev/null || true
    wineserver -k 2>/dev/null || true
}
trap cleanup EXIT
sleep 2

capture_window() {
    local outfile="$1"
    sleep 1
    scrot -o "${outfile}"
    echo "    saved screenshot: ${outfile}"
}

# Scenario A: Italian UI with Mock Windhawk 2.0 (shows detected banner, installed/disabled/update/conflict badges)
"${WINE_BIN}" "${BIN_DIR}/WindhawkControlPanelRestorer.exe" --lang it --windhawk-dir "${WIN_MOCK_DIR}" >/dev/null 2>&1 &
APP_PID=$!
sleep 4
capture_window "${ART_DIR}/01_main_it_mock.png"

# Find main window geometry via xdotool to drive real clicks
WID="$(xdotool search --onlyvisible --name "Windhawk Control Panel Restorer" | head -n 1 || true)"
if [[ -n "${WID}" ]]; then
    eval "$(xdotool getwindowgeometry --shell "${WID}")"
    # Click "Consigliate (sicure)" quick-pick pill right above the list (dead center x=400, y=198)
    xdotool mousemove --window "${WID}" 400 198 click 1
    sleep 1
    capture_window "${ART_DIR}/02_preset_selected_it.png"

    # Switch language to EN by clicking EN pill button at top-right (width - 170, y=34)
    EN_X=$((WIDTH - 170))
    xdotool mousemove --window "${WID}" "${EN_X}" 34 click 1
    sleep 1
    capture_window "${ART_DIR}/03_main_en_switched.png"

    # Open Apply confirmation & CLI command preview dialog (big blue button bottom right above collapsed log)
    APPLY_X=$((WIDTH - 120))
    APPLY_Y=$((HEIGHT - 86))
    echo "    main window ${WIDTH}x${HEIGHT} -> clicking Install at (${APPLY_X}, ${APPLY_Y})"
    xdotool mousemove --window "${WID}" "${APPLY_X}" "${APPLY_Y}" click 1
    sleep 1.2
    capture_window "${ART_DIR}/04_apply_confirm_dialog.png"

    # Since our safe preset automatically avoided restore-classic-cpls conflict, "Confirm & run" is immediately enabled!
    # Click "Confirm & run" directly via absolute screen coordinates (680x515 centered in 1280x820 -> x=780, y=645)
    xdotool mousemove 780 645 click 1
    sleep 0.5
    xdotool key Return
    sleep 4.5
    # Dismiss completion summary MessageBox with Enter
    xdotool key Return
    sleep 2.0
    capture_window "${ART_DIR}/04b_after_apply_live_log.png"

    # Open Install Windhawk 2.0 (Pre-release) dialog from streamlined sidebar ("Install Windhawk 2.0...", x=95, y=322)
    xdotool mousemove --window "${WID}" 95 322 click 1
    sleep 1.2
    capture_window "${ART_DIR}/05_install_prerelease_dialog.png"
    xdotool key Escape
    sleep 0.5
fi
kill "${APP_PID}" 2>/dev/null || true
wait "${APP_PID}" 2>/dev/null || true
unset APP_PID

# Scenario A2: Fresh full-height Italian view to inspect the 3 optional mods & lower GDI+ icons
"${WINE_BIN}" "${BIN_DIR}/WindhawkControlPanelRestorer.exe" --lang it --windhawk-dir "${WIN_MOCK_DIR}" >/dev/null 2>&1 &
APP_PID=$!
sleep 3.5
WID2="$(xdotool search --onlyvisible --name "Windhawk Control Panel Restorer" | head -n 1 || true)"
if [[ -n "${WID2}" ]]; then
    # Click "Opzionali (3)" sidebar filter (x=95, y=263)
    xdotool mousemove --window "${WID2}" 95 263 click 1
    sleep 0.8
    # Click 3rd optional row (win7-uac-recreation) text area (x=410, y=342) to display consent.exe warning
    xdotool mousemove --window "${WID2}" 410 342 click 1
    sleep 0.8
    capture_window "${ART_DIR}/07_optional_mods_it.png"

    # Click "Tutte (19)" (x=95, y=147) and jump to bottom (End) to show lower core + optional GDI+ icons
    xdotool mousemove --window "${WID2}" 95 147 click 1
    sleep 0.5
    xdotool mousemove --window "${WID2}" 410 310 click 1
    xdotool key End
    sleep 0.7
    capture_window "${ART_DIR}/08_lower_icons_it.png"
fi
kill "${APP_PID}" 2>/dev/null || true
wait "${APP_PID}" 2>/dev/null || true
unset APP_PID

# Scenario B: Italian UI with NO Windhawk detected (--no-default-probe)
"${WINE_BIN}" "${BIN_DIR}/WindhawkControlPanelRestorer.exe" --lang it --no-default-probe >/dev/null 2>&1 &
APP_PID=$!
sleep 3.5
capture_window "${ART_DIR}/06_missing_windhawk_it.png"
kill "${APP_PID}" 2>/dev/null || true
wait "${APP_PID}" 2>/dev/null || true
unset APP_PID

echo "==> Mock CLI invocations logged during GUI session:"
cat "${MOCK_DIR}/mock-invocations.log" || true
echo "==> Wine E2E suite completed successfully!"
