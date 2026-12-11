cmake_minimum_required(VERSION 3.21)

project(fsm_studio VERSION 1.4.1 LANGUAGES CXX)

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
    FsmDefinition.cpp
    FsmDefinition.h
    FsmMachine.cpp
    FsmMachine.h
    FsmFileStore.cpp
    FsmFileStore.h
    FsmCodecs.cpp
    FsmCodecs.h
    FsmHandout.cpp
    FsmHandout.h
    FsmConvert.cpp
    FsmConvert.h
    FsmMinimize.cpp
    FsmMinimize.h
    FsmRegex.cpp
    FsmRegex.h
    FsmToRegex.cpp
    FsmToRegex.h
    FsmGrammar.cpp
    FsmGrammar.h
    FsmLearn.cpp
    FsmLearn.h
    FsmExercise.cpp
    FsmExercise.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmEquiv.cpp
    FsmEquiv.h
    FsmClosure.cpp
    FsmClosure.h
    FsmNerode.cpp
    FsmNerode.h
    FsmTransduce.cpp
    FsmTransduce.h
    FsmPump.cpp
    FsmPump.h
    Derivation.h
    LineHighlighter.cpp
    LineHighlighter.h
    WinWindowChrome.cpp
    WinWindowChrome.h
)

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

# ---- Unit tests (QtTest) for the pure parser/validator ----
# fsmdef is Qt-only (QtCore), so it is tested here rather than in the MSVC
# fsm.tests project (which tests the Qt-free fsm engine). Run with `ctest` from
# the build dir, or launch the tst_fsmdefinition executable directly.
enable_testing()
qt_add_executable(tst_fsmdefinition
    tests/tst_fsmdefinition.cpp
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmdefinition PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmdefinition PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmdefinition COMMAND tst_fsmdefinition)

# Codecs tests (C++ / DOT export, incl. the enum-identity C++ export). Pure
# QtCore + fsmdef, so they live alongside the parser tests.
qt_add_executable(tst_fsmcodecs
    tests/tst_fsmcodecs.cpp
    FsmCodecs.cpp
    FsmCodecs.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmcodecs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmcodecs PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmcodecs COMMAND tst_fsmcodecs)

# Handout HTML builder (PDF handout of a machine). FsmHandout.cpp also carries the
# QtGui PDF writer, so the test links Qt6::Gui; it only exercises the pure buildHtml.
qt_add_executable(tst_fsmhandout
    tests/tst_fsmhandout.cpp
    FsmHandout.cpp
    FsmHandout.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmhandout PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmhandout PRIVATE Qt6::Test Qt6::Gui)
add_test(NAME fsmhandout COMMAND tst_fsmhandout)

# Minimization tests (Moore partition refinement + the derivation trace). Pure
# QtCore + fsmdef, so they live alongside the parser/codecs tests.
qt_add_executable(tst_fsmminimize
    tests/tst_fsmminimize.cpp
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmminimize PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmminimize PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmminimize COMMAND tst_fsmminimize)

# Regex → NFA tests (Thompson's construction). Pure QtCore + fsmdef.
qt_add_executable(tst_fsmregex
    tests/tst_fsmregex.cpp
    FsmRegex.cpp
    FsmRegex.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmregex PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmregex PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmregex COMMAND tst_fsmregex)

# FSM → regex tests (state elimination), verified by round-trip through fsmregex.
qt_add_executable(tst_fsmtoregex
    tests/tst_fsmtoregex.cpp
    FsmToRegex.cpp
    FsmToRegex.h
    FsmRegex.cpp
    FsmRegex.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmtoregex PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmtoregex PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmtoregex COMMAND tst_fsmtoregex)

# Right-linear grammar ⇄ NFA tests (round-trip through fsmregex / fsmequiv). Pure
# QtCore + fsmdef.
qt_add_executable(tst_fsmgrammar
    tests/tst_fsmgrammar.cpp
    FsmGrammar.cpp
    FsmGrammar.h
    FsmRegex.cpp
    FsmRegex.h
    FsmEquiv.cpp
    FsmEquiv.h
    FsmConvert.cpp
    FsmConvert.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmgrammar PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmgrammar PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmgrammar COMMAND tst_fsmgrammar)

# Angluin L✶ learning tests: the learned DFA is equivalent to the target and minimal
# (state count matches fsmminimize). Pure QtCore + fsmdef.
qt_add_executable(tst_fsmlearn
    tests/tst_fsmlearn.cpp
    FsmLearn.cpp
    FsmLearn.h
    FsmRegex.cpp
    FsmRegex.h
    FsmEquiv.cpp
    FsmEquiv.h
    FsmConvert.cpp
    FsmConvert.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmlearn PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmlearn PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmlearn COMMAND tst_fsmlearn)

# Random exercise-generator tests: every generated reference regex's language is
# verified against an independent predicate (reusing fsmregex to compile it). Pure
# QtCore + fsmdef.
qt_add_executable(tst_fsmexercise
    tests/tst_fsmexercise.cpp
    FsmExercise.cpp
    FsmExercise.h
    FsmRegex.cpp
    FsmRegex.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmexercise PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmexercise PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmexercise COMMAND tst_fsmexercise)

# Language-analysis tests (empty / finite / universal / shortest words).
qt_add_executable(tst_fsmanalyze
    tests/tst_fsmanalyze.cpp
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmanalyze PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmanalyze PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmanalyze COMMAND tst_fsmanalyze)

# Language-equivalence tests (product subset-construction BFS + counterexample),
# linking fsmanalyze to confirm each counterexample is genuinely distinguishing.
qt_add_executable(tst_fsmequiv
    tests/tst_fsmequiv.cpp
    FsmEquiv.cpp
    FsmEquiv.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    FsmRegex.cpp
    FsmRegex.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmequiv PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmequiv PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmequiv COMMAND tst_fsmequiv)

# Closure-operation tests (complement / union / intersection / difference),
# checked pointwise against the defining boolean identity + fsmequiv/fsmanalyze
# invariants. Pure QtCore + fsmdef.
qt_add_executable(tst_fsmclosure
    tests/tst_fsmclosure.cpp
    FsmClosure.cpp
    FsmClosure.h
    FsmConvert.cpp
    FsmConvert.h
    FsmEquiv.cpp
    FsmEquiv.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmclosure PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmclosure PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmclosure COMMAND tst_fsmclosure)

# NFA → DFA conversion + ε-removal tests (fsmconvert). Pure QtCore + fsmdef;
# correctness checked via language equivalence (fsmequiv).
qt_add_executable(tst_fsmconvert
    tests/tst_fsmconvert.cpp
    FsmConvert.cpp
    FsmConvert.h
    FsmEquiv.cpp
    FsmEquiv.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmconvert PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmconvert PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmconvert COMMAND tst_fsmconvert)

# Myhill–Nerode distinguishability tests (table-filling partition). Pure QtCore +
# fsmdef.
qt_add_executable(tst_fsmnerode
    tests/tst_fsmnerode.cpp
    FsmNerode.cpp
    FsmNerode.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmnerode PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmnerode PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmnerode COMMAND tst_fsmnerode)

# Transducer tests (Moore / Mealy simulation + Mealy↔Moore conversion). Pure
# QtCore + fsmdef.
qt_add_executable(tst_fsmtransduce
    tests/tst_fsmtransduce.cpp
    FsmTransduce.cpp
    FsmTransduce.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmtransduce PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmtransduce PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmtransduce COMMAND tst_fsmtransduce)

# Pumping-lemma tool: determinise, find a pumpable word ≥ p, decompose x y z and
# pump. Pure QtCore + fsmdef (+ fsmconvert / fsmanalyze / fsmminimize).
qt_add_executable(tst_fsmpump
    tests/tst_fsmpump.cpp
    FsmPump.cpp
    FsmPump.h
    FsmConvert.cpp
    FsmConvert.h
    FsmAnalyze.cpp
    FsmAnalyze.h
    FsmMinimize.cpp
    FsmMinimize.h
    Derivation.h
    FsmDefinition.cpp
    FsmDefinition.h
)
target_include_directories(tst_fsmpump PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_fsmpump PRIVATE Qt6::Test Qt6::Core)
add_test(NAME fsmpump COMMAND tst_fsmpump)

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
