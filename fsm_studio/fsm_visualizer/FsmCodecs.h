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

// Serialize the definition to a standalone TikZ picture using the tikz `automata`
// library — the de-facto way to typeset automata in LaTeX papers and coursework.
// States are laid out on a circle and placed with absolute coordinates (so the
// diagram is self-contained and reproducible without a layout pass); the initial
// state carries `initial`, accepting states `accepting`. Parallel transitions
// between the same pair of states are merged into one edge with a joined label
// (matching the canvas); self-loops use `loop above`; a reciprocal pair is bent
// apart. An ε-move is rendered as $\varepsilon$. The required \usepackage /
// \usetikzlibrary lines are emitted as leading comments. Output is pure text —
// no \documentclass — so it drops straight into an existing document body.
QString exportTikz(const fsmdef::FsmDefinition& def);

// Serialize the definition to a JFLAP .jff document (<structure><type>fa</type>…).
// States are given integer ids (their index) and a simple circular layout so JFLAP
// shows a sensible diagram; the initial state carries <initial/>, accepting states
// <final/>. An ε-move is written as an empty <read/>. JFLAP is the de-facto academic
// standard, so this lets material move in and out of FSM Studio.
QString exportJflap(const fsmdef::FsmDefinition& def);

// Parse a fsm::dfa / fsm::nfa C++ snippet into {symbols, states, transitions,
// initial, accept}. Accepts either identity form produced by exportCpp: the
// std::string form (quoted labels) and the enum form (State::/Event:: builder
// calls, with the original labels recovered from the generated name() tables).
// Returns an empty map when nothing recognisable is found.
QVariantMap importCpp(const QString& code);

// Parse a Graphviz DOT graph into the same shape. Empty map if nothing matched.
QVariantMap importDot(const QString& code);

// Parse a JFLAP .jff document into the same {symbols, states, transitions, initial,
// accept} shape. States are keyed by their id and emitted under their name (falling
// back to "q<id>" when unnamed); Σ is inferred from the transition reads; an empty
// or absent <read> is an ε-move (stored as kEpsilon, not a member of Σ). Layout
// (x/y) is ignored — FSM Studio lays the graph out itself. Empty map if nothing
// recognisable is found.
QVariantMap importJflap(const QString& xml);

}  // namespace fsmcodecs
