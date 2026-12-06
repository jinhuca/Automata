cmake_minimum_required(VERSION 3.21)

project(pda_studio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2)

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
        qml/Main.qml
        qml/PdaStudioWindow.qml
        qml/HomePage.qml
        qml/DesignerPage.qml
        qml/KnowledgePage.qml
        qml/VisualizerWindow.qml
        qml/DesignerWindow.qml
        qml/KnowledgeWindow.qml
        qml/Theme.qml
        qml/TitleBar.qml
        qml/GraphView.qml
        qml/StackView.qml
        qml/HelpPage.qml
        qml/Controls2D.qml
        qml/Dialogs.qml
        qml/CanvasPanes.qml
    RESOURCES
        appicon.png
        icons/designer.svg
        icons/visualizer.svg
        icons/knowledge.svg
)

source_group("Qmls" FILES
    qml/Main.qml
    qml/PdaStudioWindow.qml
    qml/HomePage.qml
    qml/DesignerPage.qml
    qml/KnowledgePage.qml
    qml/VisualizerWindow.qml
    qml/DesignerWindow.qml
    qml/KnowledgeWindow.qml
    qml/Theme.qml
    qml/TitleBar.qml
    qml/GraphView.qml
    qml/StackView.qml
    qml/Controls2D.qml
    qml/Dialogs.qml
    qml/CanvasPanes.qml
)

# The generic NPDA header-only twin (generated from pda.ixx) lives next to the module.
target_include_directories(appPdaStudio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/pda
)
target_link_libraries(appPdaStudio PRIVATE Qt6::Quick Qt6::QuickControls2 UiKit UiKitplugin)
if (WIN32)
    target_link_libraries(appPdaStudio PRIVATE user32)   # native window styles for Aero Snap (WinWindowChrome)
endif()

target_compile_definitions(appPdaStudio PRIVATE APP_VERSION="${PROJECT_VERSION}")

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
