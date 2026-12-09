#pragma once

#include "Derivation.h"
#include "FsmDefinition.h"

// NFA → DFA conversion (the subset / "powerset" construction with ε-closure).
//
// A pure, QObject-free transform on the shared fsmdef::FsmDefinition model, in its
// own translation unit so it can be unit-tested directly (mirrors FsmCodecs). The
// view-model's convertToDfa() is a thin forward onto this.
namespace fsmconvert {

// Build an equivalent DFA from `nfa` by subset construction. Each DFA state is a
// set of NFA states, named "{q0, q1}" (sorted) with "∅" for the dead/trap state
// (included with symbol self-loops only when it is reachable). The result is a
// fully-populated definition (states/symbols/transitions/initial/accept plus the
// QML mirrors) with deterministic == true, ready to load back into the form.
//
// When `trace` is non-null it is filled with the derivation (ε-closure of the
// start, then one step per discovered subset showing its per-symbol moves) so the
// UI can narrate the construction and tint the canvas by subset.
fsmdef::FsmDefinition toDfa(const fsmdef::FsmDefinition& nfa,
                            fsmderiv::Derivation* trace = nullptr);

}  // namespace fsmconvert
