# Command Palette plugin for Notepad++
# SPDX-License-Identifier: GPL-3.0-or-later

# Core logic: no Win32 UI code, unit-tested.
add_library(CommandPaletteCore STATIC
    src/core/Matcher.cpp
    src/core/MenuText.cpp
    src/core/PathQuery.cpp
    src/core/Query.cpp
    src/core/TextTransforms.cpp
    src/core/UsageHistory.cpp
)
target_include_directories(CommandPaletteCore PUBLIC src)
target_link_libraries(CommandPaletteCore PUBLIC NppSharedCore)

if(NPPPLUGINS_WIN32_PLUGINS)
    add_library(CommandPalette SHARED
        src/plugin/PluginMain.cpp
        src/plugin/Palette.cpp
        src/plugin/PaletteDlg.cpp
        src/plugin/Providers.cpp
        src/plugin/CommandPalette.rc
    )
    target_include_directories(CommandPalette PRIVATE src src/plugin)
    target_link_libraries(CommandPalette PRIVATE CommandPaletteCore NppSharedWin comdlg32 shlwapi ole32)
    set_target_properties(CommandPalette PROPERTIES OUTPUT_NAME "CommandPalette" PREFIX "")
    if(MSVC)
        target_link_options(CommandPalette PRIVATE /MANIFEST:NO)
    else()
        target_link_options(CommandPalette PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    install(TARGETS CommandPalette RUNTIME DESTINATION plugins/CommandPalette LIBRARY DESTINATION plugins/CommandPalette)
endif()

if(NPPPLUGINS_BUILD_TESTS)
    file(GLOB COMMANDPALETTE_TEST_SOURCES CONFIGURE_DEPENDS tests/test_*.cpp)
    add_executable(CommandPaletteTests ${COMMANDPALETTE_TEST_SOURCES})
    target_link_libraries(CommandPaletteTests PRIVATE CommandPaletteCore NppDoctest)
    add_test(NAME CommandPaletteTests COMMAND CommandPaletteTests)
endif()
