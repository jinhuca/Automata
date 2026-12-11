cmake_minimum_required(VERSION 3.21)

project(tm_studio VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 Quick3D Test)

qt_standard_project_setup(REQUIRES 6.5)

# Shared UI module (design tokens + generic controls), consumed from the sibling
# repo Automata/ui_repo. Mirrors fsm_visualizer. Override with -DTM_UI_REPO=<path>.
if (NOT TARGET UiKit)
    set(TM_UI_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../ui_repo"
        CACHE PATH "Path to the shared UiKit UI module")
    add_subdirectory("${TM_UI_REPO}" "${CMAKE_BINARY_DIR}/ui_kit")
endif()

qt_add_executable(appTmStudio
    main.cpp
    TmViewModel.cpp
    TmViewModel.h
    TmDefinition.cpp
    TmDefinition.h
    TmMachine.cpp
    TmMachine.h
    TmCodecs.cpp
    TmCodecs.h
    TmFileStore.cpp
    TmFileStore.h
    LineHighlighter.cpp
    LineHighlighter.h
    WinWindowChrome.cpp
    WinWindowChrome.h
)

# GUI app: link as a Windows GUI subsystem executable so no console window opens.
set_target_properties(appTmStudio PROPERTIES WIN32_EXECUTABLE TRUE)

# Embed the application icon into the Windows executable.
if (WIN32)
    enable_language(RC)
    target_sources(appTmStudio PRIVATE appicon.rc)
endif()

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Auto-generate the qmldir for the qml/ subdirectory (no QTP0004 warning).
qt_policy(SET QTP0004 NEW)

qt_add_qml_module(appTmStudio
    URI TmStudio
    VERSION 1.0
    QML_FILES
        # root
        qml/Main.qml
        qml/Theme.qml
        # windows
        qml/windows/TmStudioWindow.qml
        qml/windows/VisualizerWindow.qml
        qml/windows/KnowledgeWindow.qml
        # panels
        qml/panels/TitleBar.qml
        qml/panels/StylePanel.qml
        qml/panels/LogPanel.qml
        qml/panels/HistoryPanel.qml
        qml/panels/BatchPanel.qml
        qml/panels/ZoomPane.qml
        # controls
        qml/controls/NeonGlow.qml
        # views / graph2d
        qml/views/graph2d/GraphView2D.qml
        qml/views/graph2d/GraphGrid2D.qml
        qml/views/graph2d/GraphEdges2D.qml
        qml/views/graph2d/GraphNodes2D.qml
        qml/views/graph2d/GraphEdgeLabels2D.qml
        qml/views/graph2d/GraphToken2D.qml
        qml/views/graph2d/CanvasPanes.qml
        qml/views/graph2d/Overlay2D.qml
        qml/views/graph2d/TapeView.qml
        # views / graph3d
        qml/views/graph3d/GraphView3D.qml
        qml/views/graph3d/Geometry3D.js
        # js
        qml/js/SvgExport.js
        # knowledge
        qml/knowledge/KnowledgePage.qml
        qml/knowledge/KnowledgeContent.qml
        # dialogs
        qml/dialogs/Dialogs.qml
    RESOURCES
        appicon.png
        icons/designer.svg
        icons/visualizer.svg
        icons/knowledge.svg
)

# Mirror the on-disk qml/ tree into an IDE "Qmls" group.
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/qml" PREFIX "Qmls" FILES
    qml/Main.qml
    qml/Theme.qml
    qml/windows/TmStudioWindow.qml
    qml/windows/VisualizerWindow.qml
    qml/windows/KnowledgeWindow.qml
    qml/panels/TitleBar.qml
    qml/panels/StylePanel.qml
    qml/panels/LogPanel.qml
    qml/panels/HistoryPanel.qml
    qml/panels/BatchPanel.qml
    qml/panels/ZoomPane.qml
    qml/controls/NeonGlow.qml
    qml/views/graph2d/GraphView2D.qml
    qml/views/graph2d/GraphGrid2D.qml
    qml/views/graph2d/GraphEdges2D.qml
    qml/views/graph2d/GraphNodes2D.qml
    qml/views/graph2d/GraphEdgeLabels2D.qml
    qml/views/graph2d/GraphToken2D.qml
    qml/views/graph2d/CanvasPanes.qml
    qml/views/graph2d/Overlay2D.qml
    qml/views/graph2d/TapeView.qml
    qml/views/graph3d/GraphView3D.qml
    qml/views/graph3d/Geometry3D.js
    qml/js/SvgExport.js
    qml/knowledge/KnowledgePage.qml
    qml/knowledge/KnowledgeContent.qml
    qml/dialogs/Dialogs.qml
)

# The TM is simulated directly in TmMachine (no generated engine), so the app needs
# only its own source directory on the include path.
target_include_directories(appTmStudio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(appTmStudio PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Quick3D UiKit UiKitplugin)
if (WIN32)
    target_link_libraries(appTmStudio PRIVATE user32)   # native window styles for Aero Snap (WinWindowChrome)
endif()

# App version = Major.Minor.Patch.Build (matches fsm_studio / graph_algo).
# Major.Minor.Patch is single-sourced from project(... VERSION ...); Build is an
# auto number = the git commit count, zero-padded to 4 digits, (re)computed at
# configure time. Shown after the title as "v<Major.Minor.Patch.Build>".
set(TM_BUILD "0")
find_package(Git QUIET)
if (Git_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE TM_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if (TM_BUILD STREQUAL "")
    set(TM_BUILD "0")
endif()
string(LENGTH "${TM_BUILD}" _pda_build_len)       # zero-pad the build to 4 digits
while (_pda_build_len LESS 4)
    set(TM_BUILD "0${TM_BUILD}")
    string(LENGTH "${TM_BUILD}" _pda_build_len)
endwhile()
target_compile_definitions(appTmStudio PRIVATE APP_VERSION="${PROJECT_VERSION}.${TM_BUILD}")

# ---- Unit tests (QtTest) for the pure parser/validator + codecs ----
# tmdef / tmcodecs are Qt-only (QtCore), so they are tested here rather than in
# the MSVC pda.tests project (which tests the Qt-free pda engine). Run with `ctest`
# from the build dir, or launch the tst_* executables directly.
enable_testing()
qt_add_executable(tst_tmdefinition
    tests/tst_tmdefinition.cpp
    TmDefinition.cpp
    TmDefinition.h
)
target_include_directories(tst_tmdefinition PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_tmdefinition PRIVATE Qt6::Test Qt6::Core)
add_test(NAME tmdefinition COMMAND tst_tmdefinition)

# Codecs tests (C++ / DOT export + importCpp round-trip, incl. the enum-identity
# C++ export). Pure QtCore + tmdef, so they live alongside the parser tests.
qt_add_executable(tst_tmcodecs
    tests/tst_tmcodecs.cpp
    TmCodecs.cpp
    TmCodecs.h
    TmDefinition.cpp
    TmDefinition.h
)
target_include_directories(tst_tmcodecs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_tmcodecs PRIVATE Qt6::Test Qt6::Core)
add_test(NAME tmcodecs COMMAND tst_tmcodecs)

# Machine tests (tape mechanics, halting, seekable transport). Pure QtCore + tmdef.
qt_add_executable(tst_tmmachine
    tests/tst_tmmachine.cpp
    TmMachine.cpp
    TmMachine.h
    TmDefinition.cpp
    TmDefinition.h
)
target_include_directories(tst_tmmachine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_tmmachine PRIVATE Qt6::Test Qt6::Core)
add_test(NAME tmmachine COMMAND tst_tmmachine)
