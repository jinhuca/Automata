# FSM Studio

A finite-state-machine toolkit: a toolkit-free **C++20-module core** (DFA/NFA
engine plus the full domain layer — parsing, simulation, NFA→DFA, minimization,
regex↔FSM, closure, grammars, analysis) and a **Qt 6 / QML visualizer**
(`fsm_studio`) that teaches and explores finite automata interactively.

FSM Studio is the flagship of the **Automata** monorepo; its sibling projects
(`pda_studio`, `tm_studio`) follow the same architecture and share one UI module,
`ui_repo` (**UiKit**). See [Sibling projects](#sibling-projects).

## Architecture

All automata logic lives in **C++20 modules** written in pure `std` (no Qt) —
the *single source of truth*. Because Qt's MinGW compiler can't consume C++20
modules yet, each module is mirrored by a **header-only twin** generated
mechanically from it, so nothing is written twice: edit the `.ixx`, regenerate,
and both the MSVC and Qt builds see the same code.

```text
SINGLE SOURCE OF TRUTH           C++20 modules (.ixx, pure std)
    src/fsm/fsm.ixx              generic fsm::dfa / fsm::nfa engine
    src/core/*.ixx              domain: analyze, regex, minimize,
                                convert, equiv, grammar, closure, …
           |
           |   scripts/gen_fsm_hpp.py   (.ixx  ->  header twin)
           v
HEADER TWINS                     fsm.hpp, FsmAnalyze.h, FsmRegex.h, …
       /                   \
 import|                     |#include
       v                     v
MSVC  (modules)             Qt 6 / MinGW  (no module support)
FiniteStateMachine.sln      fsm_visualizer  ->  appFsmStudio
fsm.lib + demo +            QML UI + Qt view-models;
fsm.tests (import fsm.*)    std <-> Qt converted at CoreBridge.h
```

- **MSVC** compiles the modules directly: `fsm_studio/FiniteStateMachine.sln`
  builds every `.ixx` into `fsm.lib`, and the demos and the `fsm.tests` unit
  tests `import fsm.*`. This is where the core is compiled *as modules* and tested.
- **Qt / QML** (`fsm_visualizer`, the `appFsmStudio` executable) `#include`s the
  generated twins. The QML view-models stay Qt-typed and convert to/from the
  pure-`std` core at a single seam, `CoreBridge.h` (`QString`↔`std::string`,
  QVariant mirrors for QML). Qt-only pieces (PDF export, file I/O) stay Qt-side.

The same “Architecture” and “Building & syncing” notes are available in-app under
the Knowledge window’s *Under the hood* category. API details:
[`fsm_studio/docs/FSM_API.md`](fsm_studio/docs/FSM_API.md).

## Building & syncing

One rule: **edit the `.ixx`, never the generated twin.**

### MSVC — the module core (library + tests)

Open `fsm_studio/FiniteStateMachine.sln` in Visual Studio 2022/2026 (toolset
v145, `/std:c++23` with C++20 modules), or from an *x64 Native Tools* prompt:

```bat
msbuild FiniteStateMachine.sln /t:Build /p:Configuration=Debug /p:Platform=x64
```

This produces `fsm.lib` and builds `demo`, `console_demo` and the `fsm.tests`
unit tests (CppUnitTest — run via the Test Explorer or `vstest.console`).

### Qt — the GUI

Configure `fsm_studio/fsm_visualizer` with CMake against Qt 6.12.x (reference
kit: `C:/Qt/6.12.0/mingw_64`). It pulls in the shared **UiKit** (`ui_repo`)
automatically and `#include`s the twins. The build runs the sync check below as
a step, so a stale twin fails the Qt build too.

### Syncing the header twins

After editing any `.ixx`, regenerate its twin so the Qt side matches:

```bash
cd fsm_studio
py -I scripts/gen_fsm_hpp.py            # rewrite all twins from the .ixx sources
py -I scripts/gen_fsm_hpp.py --check    # verify in sync (non-zero exit if drifted)
```

`--check` is the drift guard (CMake runs it on every GUI build). When you add a
`std` facility or a sibling `import` to an `.ixx`, add the matching `#include` to
that module's entry in `gen_fsm_hpp.py`. Non-ASCII symbols (ε, ∅, …) are written
as explicit UTF-8 byte escapes (e.g. `"\xCE\xB5"` = ε) so the sources compile
identically under MSVC and MinGW regardless of the host code page.

## Dependencies

A fresh checkout does **not** include `vcpkg_installed/` (git-ignored), so the
first build restores dependencies via vcpkg.

### Required

| Dependency | Needed by | Notes |
| ---------- | --------- | ----- |
| **Visual Studio 2022/2026 (MSVC, toolset v145)** | `FiniteStateMachine.sln` — core library, demos, tests | C++23 (`/std:c++23`) with C++20 modules (`.ixx`). Tests use the built-in CppUnitTest framework. |
| **Qt 6.12.x** (min 6.5) | the visualizer (CMake) | Installed separately — **not** managed by vcpkg. Reference build used `C:/Qt/6.12.0/mingw_64`. `fsm_studio` uses `Quick`, `QuickControls2`, `Quick3D`, and pulls in `ui_repo` via `add_subdirectory`. |
| **vcpkg** | restoring `rxcpp` | Manifest mode via `vcpkg.json` (baseline pinned). Provides **rxcpp**, used by the `demo` / `console_demo` apps. |

### Optional

| Dependency | Needed by | Notes |
| ---------- | --------- | ----- |
| **Python 3** | `scripts/gen_fsm_hpp.py` code generation | Regenerates each `*.hpp` twin from its `.ixx` module and checks the twins are in sync. CMake locates it via `find_package(Python3 ... QUIET)`. |
| **Inno Setup** | `fsm_visualizer/packaging/` | Only to produce the Windows installer (`package.ps1` + `installer.iss`). |

> The core library (`fsm_studio/src/fsm`) is itself self-contained (standard C++
> only). The external dependencies come from the demos (**rxcpp**) and the GUI
> (**Qt 6** + the shared **UiKit**).

### Restoring dependencies

In manifest mode, building with the vcpkg toolchain restores `vcpkg_installed/`
automatically. To restore explicitly:

```bash
cd fsm_studio
vcpkg install            # reads vcpkg.json, populates vcpkg_installed/
```

See each project's `build_readme.txt` for build/packaging/versioning notes.

## Sibling projects

Same module-core + twin + Qt/QML architecture as FSM Studio; all three
visualizers share **UiKit**.

| Subproject | Description |
| ---------- | ----------- |
| [`pda_studio`](pda_studio/) | Pushdown-automaton (NPDA) library, demos, tests, and a Qt/QML `pda_studio` GUI. |
| [`tm_studio`](tm_studio/) | Deterministic single-tape Turing-machine library and a Qt/QML `tm_studio` GUI. |
| [`ui_repo`](ui_repo/) | **UiKit** — shared Qt 6 / QML design system (tokens + generic controls), consumed by every visualizer via `add_subdirectory`. |

## Cleaning build output

Scripts to remove all build output across the monorepo live in
[`scripts/`](scripts/) — see [scripts/README.md](scripts/README.md). They also
remove the Visual Studio `.vs/` databases and each visualizer's `build-*` Qt
kits; a directory locked by an open IDE is reported so you can close it and
re-run.

```bash
# Git Bash
./scripts/clean-builds.sh --dry-run     # preview
./scripts/clean-builds.sh               # delete build output
./scripts/clean-builds.sh --deep        # also remove vcpkg_installed/
```

```bat
:: CMD / PowerShell / double-click
scripts\clean-builds.cmd --dry-run
scripts\clean-builds.cmd
scripts\clean-builds.cmd --deep
```

By default `vcpkg_installed/` is left in place; `--deep` removes it too.
