#pragma once

#include <QString>
#include <QVariantMap>

#include "FsmDefinition.h"

// Text codecs for the FSM definition: C++ (fsm::dfa / fsm::nfa, with std::string
// or generated enum-class identity types) and Graphviz DOT.
//
// These are pure string<->model transforms with no dependency on FsmViewModel
// or any QObject, so they live in their own translation unit and can be
// unit-tested directly. The view-model's Q_INVOKABLE methods are thin forwards
// onto these. They operate on the shared fsmdef::FsmDefinition model.
namespace fsmcodecs {

// Identity typing for the generated C++. The fsm::dfa/nfa templates are generic
// over any copyable, totally-ordered State/Symbol; this picks which concrete
// identity type the export instantiates them with:
//   String — std::string labels (default; always valid for any label text).
//   Enum   — a generated `enum class State` / `enum class Event`, mirroring the
//            hand-written demos. Each label is sanitised to a unique C++
//            identifier and a name() table preserves the original display label.
// importCpp() reads both forms back (the enum form via its name() tables).
enum class CppIdentity { String, Enum };

// Serialize the definition to compilable C++ that builds an fsm::dfa / fsm::nfa,
// using the requested identity typing for State and Symbol.
QString exportCpp(const fsmdef::FsmDefinition& def, CppIdentity identity = CppIdentity::String);

// Serialize the definition to a Graphviz DOT digraph.
QString exportDot(const fsmdef::FsmDefinition& def);

// Parse a fsm::dfa / fsm::nfa C++ snippet into {symbols, states, transitions,
// initial, accept}. Accepts either identity form produced by exportCpp: the
// std::string form (quoted labels) and the enum form (State::/Event:: builder
// calls, with the original labels recovered from the generated name() tables).
// Returns an empty map when nothing recognisable is found.
QVariantMap importCpp(const QString& code);

// Parse a Graphviz DOT graph into the same shape. Empty map if nothing matched.
QVariantMap importDot(const QString& code);

}  // namespace fsmcodecs
