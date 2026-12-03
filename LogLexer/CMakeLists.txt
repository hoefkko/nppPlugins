# Log Lexer plugin for Notepad++
# SPDX-License-Identifier: GPL-3.0-or-later

# Core logic: the level rules and the Scintilla lexer object, no Win32 code,
# unit-tested.
add_library(LogLexerCore STATIC
    src/core/LogLevels.cpp
    src/core/LogLexer.cpp
)
target_include_directories(LogLexerCore PUBLIC src src/core ../Shared/npp)
target_link_libraries(LogLexerCore PUBLIC NppSharedCore)

if(NPPPLUGINS_WIN32_PLUGINS)
    add_library(LogLexer SHARED
        src/plugin/PluginMain.cpp
        src/plugin/LogLexer.def
        src/plugin/LogLexer.rc
    )
    target_include_directories(LogLexer PRIVATE src src/plugin)
    target_link_libraries(LogLexer PRIVATE LogLexerCore user32 shell32)
    set_target_properties(LogLexer PROPERTIES OUTPUT_NAME "LogLexer" PREFIX "")
    if(MSVC)
        target_link_options(LogLexer PRIVATE /MANIFEST:NO)
    else()
        target_link_options(LogLexer PRIVATE -static -static-libgcc -static-libstdc++ -Wl,--enable-stdcall-fixup)
    endif()
    # Notepad++ expects plugins\LogLexer\LogLexer.dll and plugins\Config\LogLexer.xml
    install(TARGETS LogLexer RUNTIME DESTINATION plugins/LogLexer LIBRARY DESTINATION plugins/LogLexer)
    install(FILES config/LogLexer.xml DESTINATION plugins/Config)
endif()

if(NPPPLUGINS_BUILD_TESTS)
    file(GLOB LOGLEXER_TEST_SOURCES CONFIGURE_DEPENDS tests/test_*.cpp)
    add_executable(LogLexerTests ${LOGLEXER_TEST_SOURCES})
    target_link_libraries(LogLexerTests PRIVATE LogLexerCore NppDoctest)
    add_test(NAME LogLexerTests COMMAND LogLexerTests)
endif()
