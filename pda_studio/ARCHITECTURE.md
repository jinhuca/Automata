# PDA Architecture

A generic, header-light nondeterministic pushdown automaton delivered as a C++20
module, with an RxCpp-based reactive move stream, a console demo, a unit-test
suite, and a Qt/QML visualizer.

## Formal model → code

The machine implements the 7-tuple `M = (Q, Σ, Γ, δ, q0, Z0, F)`:

| Formal | Meaning                        | In `npda<State, Input, Stack>`                         |
|--------|--------------------------------|--------------------------------------------------------|
| `Q`    | set of states                  | values of type `State`                                 |
| `Σ`    | input alphabet                 | values of type `Input`                                 |
| `Γ`    | stack alphabet                 | values of type `Stack`                                 |
| `δ`    | transition relation            | `delta_` : `map<State, vector<rule>>` (nondeterministic)|
| `q0`   | start state                    | `start_` (set via `start()`)                           |
| `Z0`   | initial stack symbol           | `z0_` (set via `startStack()`)                         |
| `F`    | accepting states               | `accepting_` (set via `accept()`)                      |

A `rule` is `{ from, input?, top, to, push[] }`: read `input` (or ε when it is
`nullopt`), pop `top`, move to `to`, and push `push` (left-to-right, so `push.front()`
ends on top). `accept_mode` selects acceptance by `final_state`, `empty_stack`, or
`either`.

## Execution

- **Live (step-by-choice):** `reset(word)` loads the input tape; `available()` returns
  the rules applicable to the current ID (stack-top match, plus ε- or next-input
  match); the caller picks one and `step()` applies it, firing the RxCpp observer.
  This animates a single computation path cleanly in the visualizer.
- **Pure query:** `accepts(word)` runs a bounded breadth-first search over
  instantaneous descriptions `(state, stack, input-position)` to decide whether some
  nondeterministic computation accepts, honouring the configured `accept_mode`.

## Components

```
pda_studio/
  src/pda/pda.ixx        C++20 module 'pda' (source of truth)
  src/pda/pda.hpp        generated header twin (scripts/gen_pda_hpp.py) for Qt/MinGW
  src/demo               RxCpp reactive demo (a^n b^n)
  src/console_demo       step-by-step ID trace (balanced parentheses)
  tests/pda.tests        CppUnitTest suite
  pda_visualizer         Qt 6 / QML app (2D graph + live stack), consumes ../ui_repo
```

The visualizer reuses the generic `npda` through `pda.hpp` (no modules), mirroring
`fsm_studio`'s split between the module backend and the header-only Qt consumer.
