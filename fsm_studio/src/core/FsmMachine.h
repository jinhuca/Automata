#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmmachine.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmmachine.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <algorithm>
#include <format>
#include <functional>
#include <set>
#include <string>
#include <vector>
#include "fsm.hpp"
#include "FsmDefinition.h"

// Wraps a generic fsm::nfa<std::string,std::string> and the live run state it
// produces (the active set of states, acceptance, available symbols, the visited
// active-set trace and the edges that fired most recently). Active-set (subset)
// simulation: a DFA is just the special case where the active set never exceeds
// one state. Plain std C++ — no QObject and no timer; run *pacing* (the animation)
// is a UI concern that lives in FsmViewModel. A log sink callback routes the NFA's
// transition trace and "ignored" notices back to the view-model's activity log.
//
// Header-only (member definitions are inline) so the generated twin can be
// #included by several Qt translation units.
class FsmMachine {
 public:
  using Logger = std::function<void(const std::string&)>;
  void setLogger(Logger sink) { m_log = std::move(sink); }

  // (Re)assemble the machine from a parsed definition and reset to s₀'s ε-closure.
  void build(const fsmdef::FsmDefinition& def);
  // Apply one symbol; returns true iff at least one edge fired.
  bool step(const std::string& symbol);
  // Return to the start active set (no-op when not built).
  void reset();
  // Forget the machine and all run state (built() becomes false).
  void clear();

  // Pure query: does some computation accept `word`? (Does not touch live state.)
  bool accepts(const std::vector<std::string>& word) const;

  bool built() const { return m_built; }
  // The active set of states, sorted. Empty when the machine is stuck/dead.
  std::vector<std::string> activeStates() const { return m_active; }
  bool live() const { return m_live; }
  bool accepted() const { return m_accepted; }
  bool deterministic() const { return m_deterministic; }
  std::vector<std::string> available() const { return m_available; }
  // The active set after each consumed symbol since the last reset, element 0
  // being the start set. Lets the transport replay/scrub by cursor.
  std::vector<std::vector<std::string>> pathSets() const { return m_pathSets; }
  // Edges that fired on the most recent step: each a { from, sym, to } triple.
  std::vector<fsmdef::Transition> firedEdges() const { return m_firedEdges; }

 private:
  // Pull active/live/accepted/available out of the NFA into the cached fields.
  void refresh();

  fsm::nfa<std::string, std::string> m_nfa;
  bool m_built = false;
  bool m_deterministic = true;
  std::vector<std::string> m_active;
  bool m_live = false;
  bool m_accepted = false;
  std::vector<std::string> m_available;
  std::vector<std::vector<std::string>> m_pathSets;  // active set after each symbol
  std::vector<fsmdef::Transition> m_firedEdges;      // edges fired on the most recent step
  Logger m_log;
};

namespace {
// The active set as a sorted list, for stable display and highlighting.
inline std::vector<std::string> toSortedList(const std::set<std::string>& states) {
  std::vector<std::string> out(states.begin(), states.end());
  std::ranges::sort(out);
  return out;
}

// "{q0, q1}" (or "∅") — a human-readable label for an active set / log line.
// U+2205 EMPTY SET spelled as explicit UTF-8 bytes for charset-independent builds.
inline std::string setLabel(const std::vector<std::string>& states) {
  if (states.empty())
    return "\xE2\x88\x85";
  std::string joined;
  for (std::size_t i = 0; i < states.size(); ++i) {
    if (i) joined += ", ";
    joined += states[i];
  }
  return "{" + joined + "}";
}
}  // anonymous namespace

inline void FsmMachine::build(const fsmdef::FsmDefinition& def) {
  m_nfa = fsm::nfa<std::string, std::string>{};
  m_nfa.start(def.initial);
  for (const std::string& a : def.accept)
    m_nfa.accept(a);
  for (const fsmdef::Transition& t : def.tr) {
    if (t.sym == fsmdef::kEpsilon)
      m_nfa.on_eps(t.from, t.to);
    else
      m_nfa.on(t.from, t.sym, t.to);
  }
  m_deterministic = def.deterministic;

  // Surface the per-state entry/exit actions: fire the library's on_entry/on_exit
  // hooks (fired as states join/leave the active set) and route the action text
  // into the activity log.
  for (const auto& [state, txt] : def.entry) {
    m_nfa.on_entry(state, [this, state, txt] {
      if (m_log)
        m_log(std::format("    \xC2\xBB entry({}): {}", state, txt));
    });
  }
  for (const auto& [state, txt] : def.exit) {
    m_nfa.on_exit(state, [this, state, txt] {
      if (m_log)
        m_log(std::format("    \xC2\xBB exit({}): {}", state, txt));
    });
  }

  // GUI semantics: a symbol no active state can take is ignored (the active set
  // stays put and keeps running) rather than emptying the set, so stepping stray
  // symbols is harmless.
  m_nfa.undefined(fsm::on_undefined::ignore);
  m_nfa.subscribe([this](const fsm::transition<std::string, std::string>& t) {
    m_firedEdges.push_back({t.from, t.symbol, t.to});
    if (m_log)
      m_log(std::format("    {} --{}--> {}", t.from, t.symbol, t.to));
  });
  m_nfa.reset();
  m_built = true;
  m_firedEdges.clear();
  refresh();
  m_pathSets = {m_active};
}

inline bool FsmMachine::step(const std::string& symbol) {
  if (!m_built)
    return false;
  m_firedEdges.clear();
  const std::vector<std::string> from = m_active;
  const bool fired = m_nfa.step(symbol);
  refresh();
  if (fired) {
    m_pathSets.push_back(m_active);  // extend the active-set trace
  } else if (m_log) {
    m_log(std::format("    [ignored] {} has no transition from {}", symbol,
                      setLabel(from)));
  }
  return fired;
}

inline void FsmMachine::reset() {
  if (m_built) {
    m_firedEdges.clear();
    m_nfa.reset();
    refresh();
    m_pathSets = {m_active};
    if (m_log)
      m_log(std::format("[reset] -> {}", setLabel(m_active)));
  } else {
    refresh();
  }
}

inline void FsmMachine::clear() {
  m_built = false;
  m_deterministic = true;
  m_active.clear();
  m_live = false;
  m_accepted = false;
  m_available.clear();
  m_pathSets.clear();
  m_firedEdges.clear();
}

inline bool FsmMachine::accepts(const std::vector<std::string>& word) const {
  return m_nfa.accepts(word);
}

inline void FsmMachine::refresh() {
  if (m_built) {
    m_active = toSortedList(m_nfa.current());
    m_live = m_nfa.live();
    m_accepted = m_nfa.accepted();
    m_available.clear();
    for (const std::string& s : m_nfa.available())
      m_available.push_back(s);
  } else {
    m_active.clear();
    m_live = false;
    m_accepted = false;
    m_available.clear();
  }
}
