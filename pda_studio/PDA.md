# Project Name: Generic Pushdown Automaton (PDA)

## Overview
- Tech Stack: Modern C++ 20 and above
- Implement a nondeterministic pushdown automaton M = (Q, Σ, Γ, δ, q0, Z0, F).
- The pushdown automaton is implemented as generic / templated
  (`pda::npda<State, Input, Stack>`).
- Supports ε-moves, nondeterminism, and acceptance by final state OR empty stack
  (selectable per machine).
- Write comprehensive unit tests.
- Create a demo for this project.
- A Qt 6 / QML `pda_visualizer` renders and animates a defined PDA, including a live
  stack view. It shares the common UI tokens/controls from the sibling `ui_repo`
  (UiKit), like `fsm_studio`'s `fsm_visualizer`.

## Build & Core Commands
- **Development Environment:** Microsoft Visual Studio 2026 (backend), Qt 6.12 /
  CMake + Ninja (visualizer).
- **Backend build:** MSBuild `PushDownAutomaton.sln`.
- **Run Tests:** VS native unit tests (CppUnitTestFramework).
- **Regenerate header twin:** `py -I scripts/gen_pda_hpp.py` (keep `src/pda/pda.hpp`
  in sync with `src/pda/pda.ixx`, the source of truth).

## Coding Standards & Preferences
- **Indentation:** 2-space indentation.
- **Imports:** C++20 modules (`.ixx`); a generated header twin (`pda.hpp`) serves the
  Qt/MinGW consumer that can't rely on modules / `import std`.
- **Architecture:**
  - All API shall be generic / templated.
  - Use Reactive Extensions for C++ (RxCpp) for the transition/move stream.

## Working Style & Engineering Discipline
- **Simplicity:** Deliver the minimum code that safely solves the problem.
- **Verification:** Run the narrowest relevant test suite locally before finalizing.
