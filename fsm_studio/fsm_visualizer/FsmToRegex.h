#pragma once

#include <QString>

#include "Derivation.h"
#include "FsmDefinition.h"

// FSM → regular expression by the **state-elimination** method (GNFA rip-out) on
// the shared fsmdef model.
//
// A pure, QObject-free transform in its own translation unit so it can be
// unit-tested directly (mirrors FsmConvert / FsmMinimize / FsmRegex). The
// view-model's toRegex() is a thin forward onto this. Works on a DFA or an NFA
// (ε-moves included). Over a single-character alphabet the result round-trips
// through fsmregex::toNfa; multi-character symbol names yield an informal (but
// structurally correct) expression.
namespace fsmtoregex {

// An equivalent regular expression for the language of `fsm`, as a readable
// string using `|` (union), `*` (star), concatenation, `ε` (empty string) and
// `∅` (empty language). Returns "∅" when the language is empty and "" when the
// definition has no valid initial state. Records the elimination derivation (one
// step per removed state, then the result) when `trace` is non-null.
QString toRegex(const fsmdef::FsmDefinition& fsm, fsmderiv::Derivation* trace = nullptr);

}  // namespace fsmtoregex
