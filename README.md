# Automata

Monorepo for automata / state-machine projects. Each `*_cpp` project pairs a
generic C++20-module backend (the single source of truth, with a generated
header-only twin for the Qt/MinGW GUI) with a Qt 6 / QML visualizer; the
visualizers share one UI module, `ui_repo` (**UiKit**).

| Subproject | Description |
| ---------- | ----------- |
| [`fsm_studio`](fsm_studio/) | Finite-state-machine (DFA) library, demos, tests, and a Qt/QML `fsm_studio` GUI (see [panel zoom](fsm_studio/Zoom.md)). |
| [`pda_studio`](pda_studio/) | Pushdown-automaton (NPDA) library, demos, tests, and a Qt/QML `pda_studio` GUI. |
| [`ui_repo`](ui_repo/) | **UiKit** — shared Qt 6 / QML design system (tokens + generic controls) consumed by both visualizers via `add_subdirectory`. |

## Getting the code

```bash
git clone <url> Automata
```

## Building / dependencies

The `*_cpp` projects are **not self-contained** — they depend on external
tooling and libraries that are not vendored in the repo. A fresh checkout does
**not** include `vcpkg_installed/` (it is git-ignored), so the first build must
restore dependencies via vcpkg.

### Required

| Dependency | Needed by | Notes |
| ---------- | --------- | ----- |
| **Visual Studio 2022/2026 (MSVC, toolset v145)** | `fsm_studio/FiniteStateMachine.sln` and `pda_studio/PushDownAutomaton.sln` — core libraries, demos, tests | C++23 (`/std:c++23`) with C++20 modules (`.ixx`). Tests use the built-in CppUnitTest framework. |
| **Qt 6.12.x** (min 6.5) | the visualizers (CMake) | Installed separately — **not** managed by vcpkg. Reference build used `C:/Qt/6.12.0/mingw_64`. `fsm_studio` uses `Quick`, `QuickControls2`, `Quick3D`; `pda_studio` uses `Quick`, `QuickControls2`. Both pull in `ui_repo` automatically via `add_subdirectory`. |
| **vcpkg** | restoring `rxcpp` | Manifest mode via each project's `vcpkg.json` (baseline pinned). Provides **rxcpp**, used by the `demo` / `console_demo` apps. |

### Optional

| Dependency | Needed by | Notes |
| ---------- | --------- | ----- |
| **Python 3** | `scripts/gen_fsm_hpp.py`, `scripts/gen_pda_hpp.py` code generation | Regenerates each project's `*.hpp` header twin from its `.ixx` module. CMake locates Python via `find_package(Python3 ... QUIET)` and checks the twin is in sync. |
| **Inno Setup** | `fsm_visualizer/packaging/`, `pda_visualizer/packaging/` | Only to produce the Windows installers (`package.ps1` + `installer.iss`). |

> Each core library (`fsm_studio/src/fsm`, `pda_studio/src/pda`) is itself
> self-contained (standard C++ only). The external dependencies come from the
> demos (**rxcpp**) and the GUIs (**Qt 6** + the shared **UiKit**).

### Restoring dependencies

In manifest mode, building a project with the vcpkg toolchain restores its
`vcpkg_installed/` automatically. To restore explicitly:

```bash
cd fsm_studio    # or: cd pda_studio
vcpkg install            # reads vcpkg.json, populates vcpkg_installed/
```

See each project's `build_readme.txt` for build/packaging/versioning notes.

## Cleaning build output

Scripts to remove all build output across the monorepo (every project) live in
[`scripts/`](scripts/) — see [scripts/README.md](scripts/README.md). They also
remove the Visual Studio `.vs/` databases and each visualizer's `build-*` Qt
kits; a directory that's locked by an open IDE is reported so you can close it
and re-run.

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

By default `vcpkg_installed/` is left in place (removing it means re-running the
vcpkg restore); `--deep` removes it too.
