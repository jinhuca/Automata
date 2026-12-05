Backend (Visual Studio 2026):
  Open PushDownAutomaton.sln and build (Debug|x64 or Release|x64), or from a
  developer shell:
    MSBuild PushDownAutomaton.sln /p:Configuration=Debug /p:Platform=x64
  Projects: pda (static lib, C++20 module), demo + console_demo (console apps),
  pda.tests (VS native unit tests).

Header twin:
  src/pda/pda.hpp is GENERATED from src/pda/pda.ixx (the source of truth). After
  editing pda.ixx, regenerate it:
    py -I scripts/gen_pda_hpp.py
  CI / pre-commit check (exit 1 if stale):
    py -I scripts/gen_pda_hpp.py --check

Visualizer (Qt 6.12 + CMake + Ninja), from pda_visualizer/:
    cmake -S . -B build-mingw -G Ninja -DCMAKE_PREFIX_PATH=<Qt>/mingw_64
    cmake --build build-mingw
  Produces appPdaStudio(.exe). The shared UiKit module is pulled in from
  ../../ui_repo via add_subdirectory; override with -DPDA_UI_REPO=<path>.
