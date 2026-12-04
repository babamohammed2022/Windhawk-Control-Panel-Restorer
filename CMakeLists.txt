cmake_minimum_required(VERSION 3.20)
project(WindhawkControlPanelRestorer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link the MSVC runtime statically so release executables run standalone on
# Windows 8.1/10/11 without requiring a separate VC++ Redistributable install.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Platform-independent core library (builds on Windows AND Linux for unit tests)
add_library(cpl_core STATIC
    src/core/json_lite.cpp
    src/core/text_util.cpp
    src/core/windhawk_ini.cpp
    src/core/windhawk_cli_model.cpp
    src/core/release_info.cpp
    src/core/mod_catalog.cpp
    src/core/conflict_engine.cpp
    src/core/planner.cpp
)
target_include_directories(cpl_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(MSVC)
    target_compile_options(cpl_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(cpl_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Unit test runner (cross-platform: runs natively on Linux or Windows/Wine)
add_executable(tests_unit tests/test_core.cpp)
target_link_libraries(tests_unit PRIVATE cpl_core)
if(MINGW)
    target_link_options(tests_unit PRIVATE -static -static-libgcc -static-libstdc++)
endif()

enable_testing()
add_test(NAME core_unit_tests COMMAND tests_unit)

# Windows-only native Win32 GUI application + mock CLI for E2E testing
if(WIN32)
    add_executable(WindhawkControlPanelRestorer WIN32
        src/win/seh_guard.cpp
        src/win/os_info.cpp
        src/win/process_runner.cpp
        src/win/windhawk_detect.cpp
        src/win/downloader.cpp
        src/win/win_icons.cpp
        src/ui/theme.cpp
        src/ui/dialogs.cpp
        src/ui/main_window.cpp
        src/ui/main.cpp
        res/app.rc
    )
    target_link_libraries(WindhawkControlPanelRestorer PRIVATE
        cpl_core
        comctl32
        comdlg32
        shell32
        ole32
        uxtheme
        msimg32
        gdiplus
        version
        winhttp
        bcrypt
        advapi32
        user32
        gdi32
    )
    target_compile_definitions(WindhawkControlPanelRestorer PRIVATE
        UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
        _WIN32_WINNT=0x0603 WINVER=0x0603
    )

    if(MSVC)
        target_compile_options(WindhawkControlPanelRestorer PRIVATE /W4 /utf-8)
        set_target_properties(WindhawkControlPanelRestorer PROPERTIES
            LINK_FLAGS "/MANIFEST:NO" # Manifest already embedded via res/app.rc
        )
    elseif(MINGW)
        target_compile_options(WindhawkControlPanelRestorer PRIVATE -Wall -Wextra -municode)
        target_link_options(WindhawkControlPanelRestorer PRIVATE -municode -mwindows -static -static-libgcc -static-libstdc++)
    endif()

    # Realistic mock of windhawk-cli.exe 2.0.0-beta.1 for isolated E2E testing
    add_executable(mock-windhawk-cli tests/mock_windhawk_cli.cpp)
    target_link_libraries(mock-windhawk-cli PRIVATE cpl_core)
    target_compile_definitions(mock-windhawk-cli PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0603 WINVER=0x0603)
    if(MSVC)
        target_compile_options(mock-windhawk-cli PRIVATE /W4 /utf-8)
    elseif(MINGW)
        target_compile_options(mock-windhawk-cli PRIVATE -Wall -Wextra)
        target_link_options(mock-windhawk-cli PRIVATE -static -static-libgcc -static-libstdc++)
    endif()

    # Windows frame-based SEH (non-VEH) anti-crash test runner
    add_executable(tests_seh src/win/seh_guard.cpp tests/test_seh.cpp)
    target_link_libraries(tests_seh PRIVATE user32)
    target_compile_definitions(tests_seh PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0603 WINVER=0x0603)
    if(MSVC)
        target_compile_options(tests_seh PRIVATE /W4 /utf-8)
    elseif(MINGW)
        target_compile_options(tests_seh PRIVATE -Wall -Wextra)
        target_link_options(tests_seh PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    add_test(NAME win_seh_tests COMMAND tests_seh)
endif()
