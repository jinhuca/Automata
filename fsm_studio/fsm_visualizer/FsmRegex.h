#pragma once

#include "Derivation.h"
#include "FsmDefinition.h"

// Regular expression → ε-NFA (Thompson's construction) on the shared fsmdef model.
//
// A pure, QObject-free transform in its own translation unit so it can be
// unit-tested directly (mirrors FsmConvert / FsmMinimize). The view-model's
// regexToNfa() is a thin forward onto this.
//
// Syntax (single-character symbols; whitespace is ignored):
//   a            a literal symbol (any char that is not an operator below)
//   RS           concatenation (implicit, by juxtaposition)
//   R|S          union / alternation
//   R*           Kleene star (zero or more)
//   R+           one or more         (sugar for R R*)
//   R?           optional            (sugar for R | ε)
//   (R)          grouping
//   ε or λ       the empty string
// An empty expression (or an empty alternative like `a|`) denotes ε.
namespace fsmregex {

// Build an ε-NFA accepting the language of `regex` by Thompson's construction.
// States are named q0, q1, … in construction order; the result has a single
// initial and a single accepting state. On a parse error, returns an empty
// definition and sets *error (when non-null) to a human-readable message.
// Records the construction derivation (one step per sub-expression) when `trace`
// is non-null, so the Steps panel can narrate it.
fsmdef::FsmDefinition toNfa(const QString& regex, QString* error = nullptr,
                            fsmderiv::Derivation* trace = nullptr);

}  // namespace fsmregex
