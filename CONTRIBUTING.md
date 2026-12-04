# Contributing to Windhawk Control Panel Restorer

Thank you for your interest in contributing to this repository. Before opening a pull request, please review the design principles and checklist below.

## Core Design Principles

All contributions should preserve the following project invariants:

1. **Use the official CLI exclusively:** Contributions must never modify Windows system files or Windhawk registry keys directly to install, enable, disable, or remove mods. Every mutation must be performed through `windhawk-cli.exe`.
2. **Require explicit user confirmation:** The application must never download or launch the Windhawk 2.0 pre-release installer, nor install, remove, or overwrite mods, without clear confirmation from the user.
3. **Avoid external runtime dependencies:** The executable must remain a native Win32 C++17 application linked only against standard built-in Windows DLLs, including `gdiplus.dll`. Use Win32 threading primitives (`CreateThread` and `CreateEventW`) instead of `std::thread` so that both MinGW (`win32`) and MSVC builds continue to compile cleanly.
4. **Verify all mod metadata against upstream sources:** When adding or updating an entry in `src/core/mod_catalog.cpp`, verify `@id`, `@version`, `@architecture`, `@include`, conflicts, and caveats directly against the official `.wh.cpp` file in [`ramensoftware/windhawk-mods`](https://github.com/ramensoftware/windhawk-mods).
5. **Maintain bilingual parity:** Keep all user-facing strings, conflict diagnostics, and catalog descriptions accurate and written as clear, complete sentences in both **English** and **Italian**.

## Pull Request Checklist

- [ ] The project compiles cleanly with zero warnings using `./build_mingw.sh` on Linux or `build_msvc.bat` on Windows.
- [ ] All core unit tests pass (`tests_unit` or `tests_unit_linux`).
- [ ] New or updated unit tests have been added to `tests/test_core.cpp` for any catalog, conflict, parser, or planner changes.
- [ ] Visual changes have been verified in Wine (`./tests/run_wine_e2e.sh`) or on a native Windows host at 100% DPI without clipped text or overlapping controls.
- [ ] The documentation (`README.md`, `README.it.md`, and `docs/CLI_VERIFICATION.md`) has been updated where applicable.
