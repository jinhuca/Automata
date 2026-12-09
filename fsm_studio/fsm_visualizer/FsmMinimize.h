#pragma once

#include "Derivation.h"
#include "FsmDefinition.h"

// DFA minimization (Moore partition refinement) on the shared fsmdef model.
//
// A pure, QObject-free transform in its own translation unit so it can be
// unit-tested directly (mirrors FsmConvert). The view-model's minimize() is a
// thin forward onto this. It records a step-by-step fsmderiv::Derivation (when a
// trace pointer is given) so the UI can narrate the refinement and recolour the
// canvas by equivalence class.
namespace fsmminimize {

// Build the unique minimal DFA accepting the same language as `dfa`: drop
// unreachable states, then merge states that cannot be distinguished by any
// input. Merged states are named "{a|b}" (sorted, '|'-joined so the name carries
// no comma and survives the CSV form fields); a state that stays on its own keeps
// its original name. The result is deterministic, with the QML `transitions`
// mirror populated, ready to load back into the form.
//
// A partial DFA stays partial — a dead/trap state added internally to complete
// the machine is removed again (with its incoming edges), so minimizing e.g. the
// keypad-lock example does not sprout a trap state. Input is assumed
// deterministic (the caller gates Minimize on the DFA badge); ε-moves and extra
// targets per (from, symbol) are ignored.
//
// When `trace` is non-null it is filled with the derivation: remove-unreachable,
// the initial accepting/non-accepting split, one step per refinement round, and a
// final stable round.
fsmdef::FsmDefinition minimize(const fsmdef::FsmDefinition &dfa,
                               fsmderiv::Derivation *trace = nullptr);

// True when `dfa` is already minimal: no unreachable states and no two states are
// equivalent. Renaming-insensitive. (Computed by comparing the minimized state
// count to the input's.)
bool isMinimal(const fsmdef::FsmDefinition &dfa);

}  // namespace fsmminimize
