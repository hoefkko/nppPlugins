# Notepad++ plugins: Document Pane, Command Palette and Log Lexer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build the plugins (Visual Studio 2022, x64):
#   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
#   cmake --build build --config Release
#   ctest --test-dir build -C Release --output-on-failure
#
# Other architectures: -A ARM64 or -A Win32. The unit tests (UI-free code)
# also build on non-Windows hosts (the plugin DLLs are skipped there).

cmake_minimum_required(VERSION 3.20)
project(NppPlugins VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NPPPLUGINS_BUILD_TESTS "Build the unit tests" ON)
option(NPPPLUGINS_BUILD_PLUGINS "Build the plugin DLLs (Windows only)" ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8 /Zc:__cplusplus)
    # Static C/C++ runtime, like the official plugin template: no VC++
    # redistributable needed.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    add_compile_options(-Wall -Wextra)
endif()

if(NPPPLUGINS_BUILD_TESTS)
    enable_testing()
endif()

set(NPPPLUGINS_WIN32_PLUGINS OFF)
if(WIN32 AND NPPPLUGINS_BUILD_PLUGINS)
    set(NPPPLUGINS_WIN32_PLUGINS ON)
endif()

add_subdirectory(Shared)
add_subdirectory(DocumentPane)
add_subdirectory(CommandPalette)
add_subdirectory(LogLexer)
