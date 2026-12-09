cmake_minimum_required(VERSION 3.21)

project(pda_studio VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 Quick3D Test)

qt_standard_project_setup(REQUIRES 6.5)

# Shared UI module (design tokens + generic controls), consumed from the sibling
# repo Automata/ui_repo. Mirrors fsm_visualizer. Override with -DPDA_UI_REPO=<path>.
if (NOT TARGET UiKit)
    set(PDA_UI_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../ui_repo"
        CACHE PATH "Path to the shared UiKit UI module")
    add_subdirectory("${PDA_UI_REPO}" "${CMAKE_BINARY_DIR}/ui_kit")
endif()

qt_add_executable(appPdaStudio
    main.cpp
    PdaViewModel.cpp
    PdaViewModel.h
    PdaDefinition.cpp
    PdaDefinition.h
    PdaMachine.cpp
    PdaMachine.h
    PdaCodecs.cpp
    PdaCodecs.h
    PdaFileStore.cpp
    PdaFileStore.h
    LineHighlighter.cpp
    LineHighlighter.h
    WinWindowChrome.cpp
    WinWindowChrome.h
)

# GUI app: link as a Windows GUI subsystem executable so no console window opens.
set_target_properties(appPdaStudio PROPERTIES WIN32_EXECUTABLE TRUE)

# Embed the application icon into the Windows executable.
if (WIN32)
    enable_language(RC)
    target_sources(appPdaStudio PRIVATE appicon.rc)
endif()

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Auto-generate the qmldir for the qml/ subdirectory (no QTP0004 warning).
qt_policy(SET QTP0004 NEW)

qt_add_qml_module(appPdaStudio
    URI PdaStudio
    VERSION 1.0
    QML_FILES
        # root
        qml/Main.qml
        qml/Theme.qml
        # windows
        qml/windows/PdaStudioWindow.qml
        qml/windows/VisualizerWindow.qml
        qml/windows/KnowledgeWindow.qml
        # panels
        qml/panels/TitleBar.qml
        qml/panels/StylePanel.qml
        qml/panels/LogPanel.qml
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
        qml/views/graph2d/StackView.qml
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
    qml/windows/PdaStudioWindow.qml
    qml/windows/VisualizerWindow.qml
    qml/windows/KnowledgeWindow.qml
    qml/panels/TitleBar.qml
    qml/panels/StylePanel.qml
    qml/panels/LogPanel.qml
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
    qml/views/graph2d/StackView.qml
    qml/views/graph3d/GraphView3D.qml
    qml/views/graph3d/Geometry3D.js
    qml/js/SvgExport.js
    qml/knowledge/KnowledgePage.qml
    qml/knowledge/KnowledgeContent.qml
    qml/dialogs/Dialogs.qml
)

# The generic NPDA header-only twin (generated from pda.ixx) lives next to the module.
target_include_directories(appPdaStudio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/pda
)
target_link_libraries(appPdaStudio PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Quick3D UiKit UiKitplugin)
if (WIN32)
    target_link_libraries(appPdaStudio PRIVATE user32)   # native window styles for Aero Snap (WinWindowChrome)
endif()

# App version = Major.Minor.Patch.Build (matches fsm_studio / graph_algo).
# Major.Minor.Patch is single-sourced from project(... VERSION ...); Build is an
# auto number = the git commit count, zero-padded to 4 digits, (re)computed at
# configure time. Shown after the title as "v<Major.Minor.Patch.Build>".
set(PDA_BUILD "0")
find_package(Git QUIET)
if (Git_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE PDA_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if (PDA_BUILD STREQUAL "")
    set(PDA_BUILD "0")
endif()
string(LENGTH "${PDA_BUILD}" _pda_build_len)       # zero-pad the build to 4 digits
while (_pda_build_len LESS 4)
    set(PDA_BUILD "0${PDA_BUILD}")
    string(LENGTH "${PDA_BUILD}" _pda_build_len)
endwhile()
target_compile_definitions(appPdaStudio PRIVATE APP_VERSION="${PROJECT_VERSION}.${PDA_BUILD}")

# ---- Unit tests (QtTest) for the pure parser/validator + codecs ----
# pdadef / pdacodecs are Qt-only (QtCore), so they are tested here rather than in
# the MSVC pda.tests project (which tests the Qt-free pda engine). Run with `ctest`
# from the build dir, or launch the tst_* executables directly.
enable_testing()
qt_add_executable(tst_pdadefinition
    tests/tst_pdadefinition.cpp
    PdaDefinition.cpp
    PdaDefinition.h
)
target_include_directories(tst_pdadefinition PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_pdadefinition PRIVATE Qt6::Test Qt6::Core)
add_test(NAME pdadefinition COMMAND tst_pdadefinition)

# Codecs tests (C++ / DOT export + importCpp round-trip, incl. the enum-identity
# C++ export). Pure QtCore + pdadef, so they live alongside the parser tests.
qt_add_executable(tst_pdacodecs
    tests/tst_pdacodecs.cpp
    PdaCodecs.cpp
    PdaCodecs.h
    PdaDefinition.cpp
    PdaDefinition.h
)
target_include_directories(tst_pdacodecs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_pdacodecs PRIVATE Qt6::Test Qt6::Core)
add_test(NAME pdacodecs COMMAND tst_pdacodecs)

# Machine tests (live run state + seekable transport). Wrap the generated pda.hpp
# engine, so this target also needs the src/pda include path.
qt_add_executable(tst_pdamachine
    tests/tst_pdamachine.cpp
    PdaMachine.cpp
    PdaMachine.h
    PdaDefinition.cpp
    PdaDefinition.h
)
target_include_directories(tst_pdamachine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/pda
)
target_link_libraries(tst_pdamachine PRIVATE Qt6::Test Qt6::Core)
add_test(NAME pdamachine COMMAND tst_pdamachine)

# Guard against drift: fail the build if pda.hpp wasn't regenerated after pda.ixx
# changed. Skipped (with a notice) when no Python interpreter is available.
find_package(Python3 COMPONENTS Interpreter QUIET)
if (Python3_FOUND)
    add_custom_target(pda_header_sync_check ALL
        COMMAND ${Python3_EXECUTABLE} -I
                ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/gen_pda_hpp.py --check
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/..
        COMMENT "Checking src/pda/pda.hpp is in sync with pda.ixx"
        VERBATIM)
    add_dependencies(appPdaStudio pda_header_sync_check)
else()
    message(STATUS "Python3 not found; skipping the pda.hpp<->pda.ixx sync check")
endif()
