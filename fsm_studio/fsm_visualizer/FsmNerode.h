#pragma once

#include <QList>
#include <QStringList>

#include "Derivation.h"
#include "FsmDefinition.h"

// Myhill–Nerode distinguishability (the "table-filling" algorithm) for a DFA, as a
// pure QObject-free transform on the shared fsmdef model (mirrors FsmMinimize /
// FsmConvert, in its own TU so it is unit-testable). It marks every pair of states
// that can be told apart by some input, round by round, and the unmarked pairs
// that survive are the equivalence classes — exactly the states DFA minimization
// merges. This is the *why* behind Minimize; it changes no machine.
//
// The input must be deterministic. A partial DFA is completed internally with an
// implicit trap state (missing moves lead there); the trap is kept out of the
// reported classes. Operates on the states as declared (including any unreachable
// ones), matching what is drawn on the canvas.
namespace fsmnerode {

struct Result {
    bool deterministic = true;        // false ⇒ the input wasn't a DFA (no table built)
    int rounds = 0;                   // marking rounds beyond the base case
    QList<QStringList> classes;       // equivalence classes over the declared states
};

// Compute the distinguishability partition of `dfa`. When `trace` is non-null it is
// filled with a step-by-step derivation (base case, one step per marking round, and
// a final classes step) for the Steps panel, tinting the canvas by class.
Result distinguish(const fsmdef::FsmDefinition& dfa, fsmderiv::Derivation* trace = nullptr);

}  // namespace fsmnerode
