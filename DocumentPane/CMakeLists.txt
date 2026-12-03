# Document Pane plugin for Notepad++
# SPDX-License-Identifier: GPL-3.0-or-later

# Core logic: no Win32 UI code, unit-tested.
add_library(DocumentPaneCore STATIC
    src/core/Collator.cpp
    src/core/DocumentFilter.cpp
    src/core/DocumentList.cpp
    src/core/DocumentModel.cpp
    src/core/DocumentSorter.cpp
    src/core/NameDisambiguator.cpp
    src/core/Settings.cpp
    src/core/ShadingHistory.cpp
)
target_include_directories(DocumentPaneCore PUBLIC src src/core)
target_link_libraries(DocumentPaneCore PUBLIC NppSharedCore)

if(NPPPLUGINS_WIN32_PLUGINS)
    add_library(DocumentPane SHARED
        src/plugin/PluginMain.cpp
        src/plugin/Controller.cpp
        src/plugin/DocumentPaneDlg.cpp
        src/plugin/SettingsDlg.cpp
        src/plugin/CloseUntitledDlg.cpp
        src/plugin/AboutDlg.cpp
        src/plugin/ShellUtil.cpp
        src/plugin/DragDrop.cpp
        src/plugin/DocumentPane.rc
    )
    target_include_directories(DocumentPane PRIVATE src src/plugin)
    target_link_libraries(DocumentPane PRIVATE DocumentPaneCore NppSharedWin
        shlwapi ole32 oleaut32 comdlg32 uuid msimg32)
    set_target_properties(DocumentPane PROPERTIES OUTPUT_NAME "DocumentPane" PREFIX "")
    if(MSVC)
        target_link_options(DocumentPane PRIVATE /MANIFEST:NO)
    else()
        target_link_options(DocumentPane PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    # Notepad++ expects plugins\DocumentPane\DocumentPane.dll
    install(TARGETS DocumentPane RUNTIME DESTINATION plugins/DocumentPane LIBRARY DESTINATION plugins/DocumentPane)
endif()

if(NPPPLUGINS_BUILD_TESTS)
    file(GLOB DOCUMENTPANE_TEST_SOURCES CONFIGURE_DEPENDS tests/test_*.cpp)
    add_executable(DocumentPaneTests ${DOCUMENTPANE_TEST_SOURCES})
    target_include_directories(DocumentPaneTests PRIVATE tests)
    target_link_libraries(DocumentPaneTests PRIVATE DocumentPaneCore NppDoctest)
    add_test(NAME DocumentPaneTests COMMAND DocumentPaneTests)
endif()
