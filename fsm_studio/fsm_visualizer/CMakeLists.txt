cmake_minimum_required(VERSION 3.21)

project(fsm_studio VERSION 1.5.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 Quick3D Widgets)  # Quick3D: Phase 0 3D spike; Widgets: QSplashScreen
find_package(Qt6 REQUIRED COMPONENTS Test)  # QtTest harness for the fsmdef parser/validator tests

qt_standard_project_setup(REQUIRES 6.5)

# Shared UI module (design tokens + generic controls), consumed from the sibling
# repo Automata/ui_repo. Mirrors how graph_algo's studio pulls in UiKit. Override
# the location with -DFSM_UI_REPO=<path> if it lives elsewhere. The guard lets an
# umbrella build that already added UiKit skip the second add_subdirectory.
if (NOT TARGET UiKit)
    set(FSM_UI_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../ui_repo"
        CACHE PATH "Path to the shared UiKit UI module")
    add_subdirectory("${FSM_UI_REPO}" "${CMAKE_BINARY_DIR}/ui_kit")
endif()

qt_add_executable(appFsmStudio
    main.cpp
    FsmHeadless.cpp
    FsmHeadless.h
    FsmViewModel.cpp
    FsmViewModel_transforms.cpp
    FsmViewModel_transduce.cpp
    FsmViewModel_io.cpp
    FsmViewModelInternal.h
    FsmViewModel.h
    CoreBridge.h
    FsmFileStore.cpp
    FsmFileStore.h
    FsmHandoutPdf.cpp
    FsmHandoutPdf.h
    LineHighlighter.cpp
    LineHighlighter.h
    WinWindowChrome.cpp
    WinWindowChrome.h
)

# The FSM domain core now lives as pure-std C++20 modules under ../src/core
# (the single source of truth, built by FiniteStateMachine.sln). The app consumes
# the generated header-only twins (FsmDefinition.h, Derivation.h, FsmAnalyze.h, …)
# via the include path below; CoreBridge.h adapts them to the Qt view-model.

# GUI app: link as a Windows GUI subsystem executable so no console window
# opens alongside it (Qt's entry-point wrapper still calls main()).
set_target_properties(appFsmStudio PROPERTIES WIN32_EXECUTABLE TRUE)

# Embed the application icon into the Windows executable (shown in Explorer,
# the taskbar and Alt-Tab). windres resolves appicon.ico via the target's
# include dirs below.
if (WIN32)
    enable_language(RC)
    target_sources(appFsmStudio PRIVATE appicon.rc)
endif()

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# All module QML lives under qml/; this policy auto-generates the qmldir for
# that subdirectory so the types resolve without a QTP0004 warning.
qt_policy(SET QTP0004 NEW)

qt_add_qml_module(appFsmStudio
    URI FsmStudio
    VERSION 1.0
    QML_FILES
        qml/panels/BuildPanel.qml
        # Module entry + theme singleton (kept at the qml/ root).
        qml/Main.qml
        qml/Theme.qml
        # Top-level windows.
        qml/windows/StudioWindow.qml
        qml/windows/VisualizerWindow.qml
        qml/windows/HelpWindow.qml
        # 2D graph view + its layers/overlay.
        qml/views/graph2d/GraphView2D.qml
        qml/views/graph2d/GraphGrid2D.qml
        qml/views/graph2d/GraphToken2D.qml
        qml/views/graph2d/GraphEdges2D.qml
        qml/views/graph2d/GraphEdgeLabels2D.qml
        qml/views/graph2d/GraphEdgeHandles2D.qml
        qml/views/graph2d/GraphNodes2D.qml
        qml/views/graph2d/Overlay2D.qml
        # 3D graph view + its layers/overlay.
        qml/views/graph3d/GraphView3D.qml
        qml/views/graph3d/GraphEdges3D.qml
        qml/views/graph3d/GraphNodes3D.qml
        qml/views/graph3d/GraphEdgeHandles3D.qml
        qml/views/graph3d/Overlay3D.qml
        # Docked / side panels.
        qml/panels/StylePanel.qml
        qml/panels/LogPanel.qml
        qml/panels/DerivationPanel.qml
        qml/panels/AnalysisPanel.qml
        qml/panels/BatchTestPanel.qml
        qml/panels/ComparePanel.qml
        qml/panels/PracticePanel.qml
        qml/panels/TransducePanel.qml
        qml/panels/ZoomPane.qml
        qml/panels/TitleBar.qml
        # Knowledge (help) pages.
        qml/knowledge/KnowledgePage.qml
        qml/knowledge/KnowledgeContent.qml
        qml/knowledge/topics/intro.js
        qml/knowledge/topics/guide.js
        qml/knowledge/topics/overview.js
        qml/knowledge/topics/machines.js
        qml/knowledge/topics/conversions.js
        qml/knowledge/topics/applications.js
        qml/knowledge/topics/examples.js
        qml/knowledge/topics/architecture.js
        qml/knowledge/topics/appendix.js
        # Dialogs.
        qml/dialogs/Dialogs.qml
        # Small reusable visual atoms.
        qml/controls/ActionGlyph.qml
        qml/controls/ToolDivider.qml
        qml/controls/NeonGlow.qml
        # Shared pure-JS logic.
        qml/js/GraphCommon.js
        qml/js/SvgExport.js
        qml/js/Geometry3D.js
    RESOURCES
        appicon.png
)

# Present the .qml/.js files under a "Qmls" tree in IDEs that honour source_group
# (Qt Creator, Visual Studio), alongside the auto-generated "Header Files" and
# "Source Files" groups. TREE derives each file's group from its path under qml/, so
# the tree mirrors the on-disk subfolders (windows/, views/graph2d/, panels/, …)
# instead of one flat list. IDE-only grouping; nothing moves on disk.
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/qml" PREFIX "Qmls" FILES
    qml/Main.qml
    qml/Theme.qml
    qml/windows/StudioWindow.qml
    qml/windows/VisualizerWindow.qml
    qml/windows/HelpWindow.qml
    qml/views/graph2d/GraphView2D.qml
    qml/views/graph2d/GraphGrid2D.qml
    qml/views/graph2d/GraphToken2D.qml
    qml/views/graph2d/GraphEdges2D.qml
    qml/views/graph2d/GraphEdgeLabels2D.qml
    qml/views/graph2d/GraphEdgeHandles2D.qml
    qml/views/graph2d/GraphNodes2D.qml
    qml/views/graph2d/Overlay2D.qml
    qml/views/graph3d/GraphView3D.qml
    qml/views/graph3d/GraphEdges3D.qml
    qml/views/graph3d/GraphNodes3D.qml
    qml/views/graph3d/GraphEdgeHandles3D.qml
    qml/views/graph3d/Overlay3D.qml
    qml/panels/BuildPanel.qml
    qml/panels/StylePanel.qml
    qml/panels/LogPanel.qml
    qml/panels/DerivationPanel.qml
    qml/panels/AnalysisPanel.qml
    qml/panels/BatchTestPanel.qml
    qml/panels/ComparePanel.qml
    qml/panels/PracticePanel.qml
    qml/panels/TransducePanel.qml
    qml/panels/ZoomPane.qml
    qml/panels/TitleBar.qml
    qml/knowledge/KnowledgePage.qml
    qml/knowledge/KnowledgeContent.qml
    qml/knowledge/topics/intro.js
    qml/knowledge/topics/guide.js
    qml/knowledge/topics/overview.js
    qml/knowledge/topics/machines.js
    qml/knowledge/topics/conversions.js
    qml/knowledge/topics/applications.js
    qml/knowledge/topics/examples.js
    qml/knowledge/topics/architecture.js
    qml/knowledge/topics/appendix.js
    qml/dialogs/Dialogs.qml
    qml/controls/ActionGlyph.qml
    qml/controls/ToolDivider.qml
    qml/controls/NeonGlow.qml
    qml/js/GraphCommon.js
    qml/js/SvgExport.js
    qml/js/Geometry3D.js
)

# Reuse the canonical header-only DFA twin that sits next to the C++20 module.
# fsm.hpp is GENERATED from fsm.ixx (the source of truth) by scripts/gen_fsm_hpp.py.
target_include_directories(appFsmStudio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/fsm
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core/text
)
target_link_libraries(appFsmStudio PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Quick3D Qt6::Widgets UiKit UiKitplugin)
if (WIN32)
    target_link_libraries(appFsmStudio PRIVATE user32)   # native window styles for Aero Snap (WinWindowChrome)
endif()

# App version = Major.Minor.Patch.Build (matches graph_algo). Major.Minor.Patch is
# single-sourced from project(... VERSION ...); Build is an auto number = the git
# commit count, zero-padded to 4 digits, (re)computed at configure time. Shown
# after the title as "v<Major.Minor.Patch.Build>".
set(FSM_BUILD "0")
find_package(Git QUIET)
if (Git_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE FSM_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if (FSM_BUILD STREQUAL "")
    set(FSM_BUILD "0")
endif()
string(LENGTH "${FSM_BUILD}" _fsm_build_len)       # zero-pad the build to 4 digits
while (_fsm_build_len LESS 4)
    set(FSM_BUILD "0${FSM_BUILD}")
    string(LENGTH "${FSM_BUILD}" _fsm_build_len)
endwhile()
target_compile_definitions(appFsmStudio PRIVATE APP_VERSION="${PROJECT_VERSION}.${FSM_BUILD}")

# ---- Core unit tests ----
# The domain core now lives in the pure-std C++20 modules under src/core and is
# unit-tested in the MSVC `tests/fsm.tests` project (CppUnitTest, `import fsm.*`).
# The former QtTest suites (tests/tst_*.cpp) were ported there and retired, so the
# Qt build no longer carries core unit tests.

# Guard against drift: fail the build if fsm.hpp wasn't regenerated after fsm.ixx
# changed. Skipped (with a notice) when no Python interpreter is available.
find_package(Python3 COMPONENTS Interpreter QUIET)
if (Python3_FOUND)
    add_custom_target(fsm_header_sync_check ALL
        COMMAND ${Python3_EXECUTABLE} -I
                ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/gen_fsm_hpp.py --check
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/..
        COMMENT "Checking src/fsm/fsm.hpp is in sync with fsm.ixx"
        VERBATIM)
    add_dependencies(appFsmStudio fsm_header_sync_check)
else()
    message(STATUS "Python3 not found; skipping the fsm.hpp<->fsm.ixx sync check")
endif()
