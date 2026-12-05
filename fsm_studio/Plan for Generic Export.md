# Design note: genericity of the FSM C++ export

Status: **Option A implemented** (enum-identity C++ export with a toggle). This
note records the design decision and the options considered.

## 1. The framing correction (read this first)

An early proposal was "the state type has `id`, `onEntry`, `onExit`, and `On`(event)"
— the **GoF State pattern**, where each state is a behavior-bearing object. The
`fsm` library is built on the **opposite** decision, and the whole export question
hinges on respecting it:

| Concern | State-pattern (rejected) | `fsm::dfa<State,Symbol>` (reality) |
|---|---|---|
| What `State` *is* | an object with methods | a bare **identity key** (copyable, totally-ordered, default-constructible) |
| Where transitions live | `state.on(event)` dispatch | `m.on(from, sym, to)` on the machine |
| Where entry/exit live | `state.onEntry()` virtuals | `m.on_entry(state, fn)` on the machine |
| What "event" is | argument to a method | the **`Symbol` type** itself |

In this library there is no "state type that owns onEntry/onExit/On." That triad is
**spread across the machine's registrations**, and the studio model already mirrors
that split: `FsmDefinition` keeps `entry`/`exit` maps and a `transitions` list
*separately* from the state list.

**Consequence:** the only real axis of "genericity" for the export is the **choice
of identity type for `State` and `Symbol`**. It was frozen to `std::string`; the
idiomatic hand-written form (console_demo) is an `enum class`. Closing that gap is
the feature.

## 2. What already worked vs. what was missing

- Worked: full round-trip string export/import (`exportCpp`/`importCpp`), DOT,
  NFA→DFA, entry/exit as comment stubs.
- Missing: any export instantiation other than `<std::string, std::string>`. The
  library's genericity was real but the studio never surfaced it.

## 3. The options

### Option A — Enum identity types *(chosen)*
Add an export mode that emits, mirroring console_demo:
```cpp
enum class State { CatheterDisconnected, SystemReady, Charging, /*…*/ };
enum class Event { CatheterConnected, Prepare, ChargeComplete, /*…*/ };
inline std::string_view name(State);   // generated label table
inline std::string_view name(Event);
inline fsm::dfa<State,Event> make_machine() {
  fsm::dfa<State,Event> m;
  m.start(State::CatheterDisconnected);
  m.on(State::SystemReady, Event::Prepare, State::Charging);
  // …
}
```
- **Pro:** strongly typed, matches the library's intended use, catches typos at
  compile time, no runtime string compares.
- **Cost:** studio labels are arbitrary strings — `"{q0, q1}"` and `"∅"` come out of
  subset construction, `"ABLATE READY"` has a space. Enum mode needs a **sanitise +
  de-collision pass** (label → valid identifier) plus the `name()` table to preserve
  the display string. This mapping is the bulk of the work.
- **`fsm_state` fit:** `enum class` is copyable, totally-ordered, and
  default-constructible (→ value 0) ✅.
- **Round-trip:** `importCpp`'s regex only matches string-literal `on("…")`, so enum
  export is **one-way** until the importer learns the enum form (v2).

### Option B — Configurable type names (not chosen)
Let the user supply a header + two type names; emit `fsm::dfa<MyState,MyEvent>`.
Maximal flexibility but the studio can't verify the supplied types satisfy the
concepts; failure surfaces only in the user's compiler. Low marginal value over A.

### Option C — Rich state struct (rejected)
Generate `struct State { std::string id; std::function<void()> onEntry, onExit; … }`.
Does **not** map onto `fsm::dfa<State,Symbol>` (a struct with `std::function` members
isn't totally-ordered → can't be a map key without a custom comparator keyed on
`id`, at which point the functions are dead weight). Would require a parallel,
non-generic API — i.e. abandoning the library's design. Only for a different project
(a statechart engine).

## 4. Cross-cutting items (apply to A or B)
- **Guards** (console_demo's `[p=&pacing]{…}`) have **no representation** in
  `FsmDefinition` — out of scope until the studio models them.
- **Entry/exit actions** stay as comment stubs in every option (studio holds
  free-form text, not code).
- **ε-moves** already handled via `on_eps`; unaffected by the identity type.

## 5. Decision & scope
**Option A**, two steps:
1. **v1 (done):** "Identity type" toggle in the C++ export preview
   (`std::string` | `enum class`). Core new logic = the label→identifier sanitiser +
   `name()` table generator. String export stays the default; nothing regresses.
2. **v2 (future):** extend `importCpp` to parse the enum form, closing the loop.

## 6. Implementation record (v1)
- `FsmCodecs.{h,cpp}`: `enum class CppIdentity { String, Enum }`;
  `exportCpp(def, identity = String)`; sanitiser (ASCII-only, leading-digit guard,
  C++-keyword guard, order-preserving `_2`/`_3` de-collision), ordered-union
  collection of states/symbols, enum emission with `inline name()` tables and
  `on_eps` for ε.
- `FsmViewModel.{h,cpp}`: `Q_INVOKABLE QString exportCpp(bool asEnum = false)`.
- `qml/Dialogs.qml`: autoexclusive `std::string | enum class` toggle in the export
  preview (C++ only), regenerating on switch.
- `tests/tst_fsmcodecs.cpp` (+ CMake target `tst_fsmcodecs`): clean identifiers,
  sanitisation, de-collision, keyword guard, NFA/ε, string-mode regression. 8/8 pass.
- Verified: full app builds; a representative generated enum header compiles under
  `g++ -std=c++20` against `fsm.hpp` and runs correctly.
