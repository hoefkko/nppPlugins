# Code shared by the plugins in this repository.
# SPDX-License-Identifier: GPL-3.0-or-later

# Portable helpers (also used by the unit tests on any OS).
add_library(NppSharedCore STATIC
    common/Color.cpp
    common/IniFile.cpp
    common/StringUtil.cpp
)
target_include_directories(NppSharedCore PUBLIC common)
if(WIN32)
    target_compile_definitions(NppSharedCore PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# doctest (header only)
add_library(NppDoctest INTERFACE)
target_include_directories(NppDoctest INTERFACE third_party)

# Win32 helpers: the Notepad++ API wrapper, theme colours, icons, the plugin
# template's dialog classes.
if(NPPPLUGINS_WIN32_PLUGINS)
    add_library(NppSharedWin STATIC
        common/NppApi.cpp
        common/Theme.cpp
        common/IconCache.cpp
        npp/StaticDialog.cpp
    )
    target_include_directories(NppSharedWin PUBLIC common npp)
    target_link_libraries(NppSharedWin PUBLIC NppSharedCore comctl32 shell32 uxtheme gdi32 user32)
endif()
