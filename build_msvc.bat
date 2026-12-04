@echo off
setlocal enabledelayedexpansion

echo === Windhawk Control Panel Restorer — MSVC Build ===
where cmake >nul 2>nul
if errorlevel 1 (
    echo ERROR: cmake not found in PATH. Open "x64 Native Tools Command Prompt for VS 2022" or install CMake.
    exit /b 1
)

set "BUILD_DIR=%~dp0build-msvc"
cmake -S "%~dp0." -B "%BUILD_DIR%" -A x64
if errorlevel 1 exit /b 1

cmake --build "%BUILD_DIR%" --config Release --parallel
if errorlevel 1 exit /b 1

echo.
echo === Running core unit tests ===
"%BUILD_DIR%\Release\tests_unit.exe"
if errorlevel 1 exit /b 1

echo === Running Windows SEH (non-VEH) anti-crash tests ===
"%BUILD_DIR%\Release\tests_seh.exe"
if errorlevel 1 exit /b 1

echo.
echo === Build succeeded! ===
echo Executable: "%BUILD_DIR%\Release\WindhawkControlPanelRestorer.exe"
echo Mock CLI:   "%BUILD_DIR%\Release\mock-windhawk-cli.exe"
endlocal
