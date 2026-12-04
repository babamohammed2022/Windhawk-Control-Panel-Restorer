#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${1:-${ROOT_DIR}/out-mingw}"
mkdir -p "${OUT_DIR}"

CXX="${CXX_MINGW:-x86_64-w64-mingw32-g++}"
WINDRES="${WINDRES_MINGW:-x86_64-w64-mingw32-windres}"

echo "==> Checking MinGW-w64 toolchain..."
command -v "${CXX}" >/dev/null
command -v "${WINDRES}" >/dev/null
"${CXX}" --version | head -n 1

CORE_SRCS=(
    "${ROOT_DIR}/src/core/json_lite.cpp"
    "${ROOT_DIR}/src/core/text_util.cpp"
    "${ROOT_DIR}/src/core/windhawk_ini.cpp"
    "${ROOT_DIR}/src/core/windhawk_cli_model.cpp"
    "${ROOT_DIR}/src/core/release_info.cpp"
    "${ROOT_DIR}/src/core/mod_catalog.cpp"
    "${ROOT_DIR}/src/core/conflict_engine.cpp"
    "${ROOT_DIR}/src/core/planner.cpp"
)

WIN_SRCS=(
    "${ROOT_DIR}/src/win/seh_guard.cpp"
    "${ROOT_DIR}/src/win/os_info.cpp"
    "${ROOT_DIR}/src/win/process_runner.cpp"
    "${ROOT_DIR}/src/win/windhawk_detect.cpp"
    "${ROOT_DIR}/src/win/downloader.cpp"
    "${ROOT_DIR}/src/win/win_icons.cpp"
)

UI_SRCS=(
    "${ROOT_DIR}/src/ui/theme.cpp"
    "${ROOT_DIR}/src/ui/dialogs.cpp"
    "${ROOT_DIR}/src/ui/main_window.cpp"
    "${ROOT_DIR}/src/ui/main.cpp"
)

echo "==> Compiling Win32 resources (app.rc -> app.res)..."
"${WINDRES}" -I "${ROOT_DIR}/res" -O coff -i "${ROOT_DIR}/res/app.rc" -o "${OUT_DIR}/app.res"

COMMON_FLAGS=(
    -std=c++17 -O2 -Wall -Wextra
    -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN
    -D_WIN32_WINNT=0x0603 -DWINVER=0x0603
    -I "${ROOT_DIR}/src" -I "${ROOT_DIR}/res"
)

STATIC_LDFLAGS=(-static -static-libgcc -static-libstdc++)

echo "==> Building WindhawkControlPanelRestorer.exe (x86_64 Windows GUI, static runtime)..."
"${CXX}" "${COMMON_FLAGS[@]}" -municode \
    "${CORE_SRCS[@]}" "${WIN_SRCS[@]}" "${UI_SRCS[@]}" "${OUT_DIR}/app.res" \
    -o "${OUT_DIR}/WindhawkControlPanelRestorer.exe" \
    -municode -mwindows "${STATIC_LDFLAGS[@]}" \
    -lcomctl32 -lcomdlg32 -lshell32 -lole32 -luxtheme -lmsimg32 -lgdiplus \
    -lversion -lwinhttp -lbcrypt -ladvapi32 -luser32 -lgdi32

echo "==> Building mock-windhawk-cli.exe (for isolated E2E tests)..."
"${CXX}" "${COMMON_FLAGS[@]}" \
    "${CORE_SRCS[@]}" "${ROOT_DIR}/tests/mock_windhawk_cli.cpp" \
    -o "${OUT_DIR}/mock-windhawk-cli.exe" \
    "${STATIC_LDFLAGS[@]}"

echo "==> Building tests_unit.exe (Windows unit test binary)..."
"${CXX}" "${COMMON_FLAGS[@]}" \
    "${CORE_SRCS[@]}" "${ROOT_DIR}/tests/test_core.cpp" \
    -o "${OUT_DIR}/tests_unit.exe" \
    "${STATIC_LDFLAGS[@]}"

echo "==> Building tests_seh.exe (Windows frame-based SEH non-VEH test binary)..."
"${CXX}" "${COMMON_FLAGS[@]}" \
    "${ROOT_DIR}/src/win/seh_guard.cpp" "${ROOT_DIR}/tests/test_seh.cpp" \
    -o "${OUT_DIR}/tests_seh.exe" \
    "${STATIC_LDFLAGS[@]}" -luser32

if command -v g++ >/dev/null 2>&1; then
    echo "==> Building native Linux unit test runner (tests_unit_linux)..."
    g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic \
        -I "${ROOT_DIR}/src" \
        "${CORE_SRCS[@]}" "${ROOT_DIR}/tests/test_core.cpp" \
        -o "${OUT_DIR}/tests_unit_linux"
fi

echo "==> Done! Artifacts in ${OUT_DIR}:"
ls -lh "${OUT_DIR}"/*.exe "${OUT_DIR}/tests_unit_linux" 2>/dev/null || ls -lh "${OUT_DIR}"/*.exe
