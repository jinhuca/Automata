#pragma once

#include <QString>
#include <QStringList>

#include "FsmDefinition.h"

// Language equivalence of two machines (DFA or NFA) on the shared fsmdef model.
// Pure, QObject-free, unit-testable (mirrors the other fsm* transforms). Decides
// L(A) = L(B) by a breadth-first search over the product of the two on-the-fly
// subset constructions, which also yields a *shortest distinguishing word* when
// they differ. Comparison is over the union of the two alphabets.
namespace fsmequiv {

struct Result {
    bool known = false;           // decided within the search cap
    bool equal = false;           // L(A) = L(B) (valid only when `known`)
    QStringList counterexample;   // a shortest word in exactly one language (when !equal)
    bool acceptedByA = false;     // of the counterexample: A accepts it (and B rejects)
};

Result equivalent(const fsmdef::FsmDefinition& a, const fsmdef::FsmDefinition& b);

}  // namespace fsmequiv
