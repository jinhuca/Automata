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

// Remove ε-moves from `enfa`, producing an equivalent ε-free NFA over the *same*
// states (the standard construction): for each state q, δ'(q,a) is the ε-closure of
// everywhere the ε-closure of q can go on a; q is accepting iff its ε-closure
// contains an original accepting state; the start state is unchanged. The result
// has no ε-transitions (states left unreachable by it are kept, so the step is
// visible). When `trace` is non-null it narrates, per state, its ε-closure and the
// resulting symbol moves. A no-op (copy) when `enfa` already has no ε-moves.
fsmdef::FsmDefinition removeEpsilon(const fsmdef::FsmDefinition& enfa,
                                    fsmderiv::Derivation* trace = nullptr);

// Complete a (partial) DFA into a *total* one for the same language: every
// (state, symbol) with no move is routed to a non-accepting dead state "∅" (which
// self-loops on every symbol). The language is unchanged because the trap never
// accepts. A no-op (copy) when the DFA is already total. Intended for a DFA; on an
// NFA it still adds the missing-move trap but determinism is unaffected. When
// `trace` is non-null it narrates the missing (state, symbol) pairs sent to the trap.
fsmdef::FsmDefinition completeDfa(const fsmdef::FsmDefinition& dfa,
                                  fsmderiv::Derivation* trace = nullptr);

}  // namespace fsmconvert
