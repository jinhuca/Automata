#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmconvert.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmconvert.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <format>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <vector>
#include "FsmDefinition.h"
#include "Derivation.h"
#include "text/FsmText.h"

// NFA -> DFA conversion (the subset / "powerset" construction with ε-closure),
// plus ε-removal and DFA-completion.
//
// A pure, QObject-free transform on the shared fsmdef::FsmDefinition model, in its
// own module so it can be unit-tested directly (mirrors FsmCodecs). The
// view-model's convertToDfa() is a thin forward onto this.
//
// Header-only (every free function is inline) so the generated twin (FsmConvert.h)
// can be #included by several Qt translation units.
namespace fsmconvert {

using StateSet = std::set<std::string>;  // ordered, so the name is canonical

// "{q0|q1}" (sorted members) or "∅" for the empty set. Members are joined with
// '|' rather than ', ' so the subset name carries no comma — it then survives the
// comma-separated form fields when the result is loaded back into the editor.
// U+2205 EMPTY SET spelled as explicit UTF-8 bytes for charset-independent builds.
inline std::string nameOf(const StateSet& s) {
  if (s.empty())
    return "\xE2\x88\x85";
  const std::vector<std::string> parts(s.begin(), s.end());
  return "{" + fsmtext::join(parts, "|") + "}";
}

// The set reachable from `seed` by zero or more ε-moves (includes `seed`).
inline StateSet epsilonClosure(const StateSet& seed,
                               const std::map<std::string, std::set<std::string>>& eps) {
  StateSet closure = seed;
  std::vector<std::string> work(seed.begin(), seed.end());
  while (!work.empty()) {
    const std::string st = work.back();
    work.pop_back();
    const auto it = eps.find(st);
    if (it == eps.end())
      continue;
    for (const std::string& to : it->second)
      if (closure.insert(to).second)
        work.push_back(to);
  }
  return closure;
}

// Members of a subset as a plain, sorted list (the std::set is already ordered).
inline std::vector<std::string> membersOf(const StateSet& s) {
  return std::vector<std::string>(s.begin(), s.end());
}

// Build an equivalent DFA from `nfa` by subset construction. Each DFA state is a
// set of NFA states, named "{q0|q1}" (sorted) with "∅" for the dead/trap state.
// The result is a fully-populated definition (states/symbols/transitions/initial/
// accept) with deterministic == true, ready to load back into the form.
//
// When `trace` is non-null it is filled with the derivation (ε-closure of the
// start, then one step per discovered subset showing its per-symbol moves) so the
// UI can narrate the construction and tint the canvas by subset.
inline fsmdef::FsmDefinition toDfa(const fsmdef::FsmDefinition& nfa,
                                   fsmderiv::Derivation* trace = nullptr) {
  // Index the NFA relation: symbol moves and ε-moves.
  std::map<std::string, std::map<std::string, std::set<std::string>>> delta;  // from -> sym -> {to}
  std::map<std::string, std::set<std::string>> eps;                           // from -> {to}
  for (const fsmdef::Transition& t : nfa.tr) {
    if (t.sym == fsmdef::kEpsilon)
      eps[t.from].insert(t.to);
    else
      delta[t.from][t.sym].insert(t.to);
  }

  const std::vector<std::string>& sigma = nfa.symbols;  // ε is never in Σ
  const std::set<std::string> accepting(nfa.accept.begin(), nfa.accept.end());

  fsmdef::FsmDefinition dfa;
  dfa.symbols = sigma;
  dfa.deterministic = true;

  // Start subset = ε-closure of {s0}.
  StateSet start = epsilonClosure({nfa.initial}, eps);
  dfa.initial = nameOf(start);

  std::map<std::string, StateSet> byName{{nameOf(start), start}};  // discovered subsets
  std::queue<StateSet> work;
  work.push(start);

  auto markState = [&](const StateSet& s) {
    const std::string name = nameOf(s);
    if (!fsmtext::contains(dfa.states, name)) {
      dfa.states.push_back(name);
      // Accepting iff any member is an NFA accepting state.
      for (const std::string& q : s) {
        if (accepting.contains(q)) {
          dfa.accept.push_back(name);
          break;
        }
      }
    }
  };
  markState(start);

  if (trace) {
    fsmderiv::Step st;
    st.title = "Start subset";
    st.detail = std::format(
        "The DFA's start state is the **\xCE\xB5-closure** of the NFA's "
        "initial state \xE2\x80\x94 every state reachable from **{}** on "
        "\xCE\xB5-moves alone: **{}**.",
        nfa.initial, nameOf(start));
    st.classes.push_back(membersOf(start));
    trace->push_back(st);
  }

  while (!work.empty()) {
    const StateSet cur = work.front();
    work.pop();
    const std::string curName = nameOf(cur);
    std::vector<std::vector<std::string>> stepRows;
    for (const std::string& sym : sigma) {
      StateSet moved;
      for (const std::string& q : cur) {
        const auto fi = delta.find(q);
        if (fi == delta.end())
          continue;
        const auto si = fi->second.find(sym);
        if (si == fi->second.end())
          continue;
        for (const std::string& to : si->second)
          moved.insert(to);
      }
      const StateSet target = epsilonClosure(moved, eps);
      const std::string targetName = nameOf(target);
      if (!byName.contains(targetName)) {
        byName.insert({targetName, target});
        markState(target);
        work.push(target);
      }

      dfa.tr.push_back(fsmdef::Transition{curName, sym, targetName});
      if (trace)
        stepRows.push_back({sym, targetName});
    }
    if (trace) {
      fsmderiv::Step st;
      st.title = std::format("Subset {}", curName);
      st.detail = std::format(
          "From subset **{}**, each symbol leads to the \xCE\xB5-closure "
          "of everywhere its members can go. A new subset becomes a "
          "new DFA state.",
          curName);
      st.columns = {"Symbol", "Next subset"};
      st.rows = stepRows;
      st.classes.push_back(membersOf(cur));
      trace->push_back(st);
    }
  }

  return dfa;
}

// Remove ε-moves from `enfa`, producing an equivalent ε-free NFA over the *same*
// states (the standard construction): for each state q, δ'(q,a) is the ε-closure of
// everywhere the ε-closure of q can go on a; q is accepting iff its ε-closure
// contains an original accepting state; the start state is unchanged. The result
// has no ε-transitions. When `trace` is non-null it narrates, per state, its
// ε-closure and the resulting symbol moves.
inline fsmdef::FsmDefinition removeEpsilon(const fsmdef::FsmDefinition& enfa,
                                           fsmderiv::Derivation* trace = nullptr) {
  // Index symbol moves and ε-moves (same split as toDfa).
  std::map<std::string, std::map<std::string, std::set<std::string>>> delta;  // from -> sym -> {to}
  std::map<std::string, std::set<std::string>> eps;                           // from -> {to}
  for (const fsmdef::Transition& t : enfa.tr) {
    if (t.sym == fsmdef::kEpsilon)
      eps[t.from].insert(t.to);
    else
      delta[t.from][t.sym].insert(t.to);
  }

  const std::vector<std::string>& sigma = enfa.symbols;  // ε is never in Σ
  const std::set<std::string> accepting(enfa.accept.begin(), enfa.accept.end());

  fsmdef::FsmDefinition out;
  out.states = enfa.states;   // keep every state (so dropped ε-moves are visible)
  out.symbols = sigma;
  out.initial = enfa.initial;
  out.entry = enfa.entry;     // states map 1:1, so actions carry over
  out.exit = enfa.exit;
  out.deterministic = false;  // generally an NFA; the studio relabels on build

  // ε-closure of each state, computed once.
  std::map<std::string, StateSet> clo;
  for (const std::string& q : enfa.states)
    clo.insert({q, epsilonClosure({q}, eps)});

  // q is accepting iff its ε-closure reaches an original accepting state.
  for (const std::string& q : enfa.states) {
    const StateSet& E = clo.at(q);
    for (const std::string& r : E)
      if (accepting.contains(r)) {
        out.accept.push_back(q);
        break;
      }
  }

  auto addTr = [&](const std::string& from, const std::string& sym, const std::string& to) {
    out.tr.push_back(fsmdef::Transition{from, sym, to});
  };

  for (const std::string& q : enfa.states) {
    const StateSet& E = clo.at(q);
    std::vector<std::vector<std::string>> stepRows;
    for (const std::string& sym : sigma) {
      // moved = everywhere the ε-closure of q can go on `sym`.
      StateSet moved;
      for (const std::string& p : E) {
        const auto fi = delta.find(p);
        if (fi == delta.end())
          continue;
        const auto si = fi->second.find(sym);
        if (si == fi->second.end())
          continue;
        for (const std::string& to : si->second)
          moved.insert(to);
      }
      const StateSet target = epsilonClosure(moved, eps);  // then ε-close again
      for (const std::string& t : target) {
        addTr(q, sym, t);
        if (trace)
          stepRows.push_back({sym, t});
      }
    }
    if (trace) {
      fsmderiv::Step st;
      st.title = std::format("State {}", q);
      st.detail = std::format(
          "\xCE\xB5-closure(**{}**) = **{}**. Each \xCE\xB5-free move takes the "
          "\xCE\xB5-closure of everywhere those states go on a symbol; "
          "**{}** is accepting iff its \xCE\xB5-closure holds an accepting state.",
          q, nameOf(E), q);
      st.columns = {"Symbol", "Target state"};
      st.rows = stepRows;
      st.classes.push_back(membersOf(E));
      trace->push_back(st);
    }
  }

  return out;
}

// Complete a (partial) DFA into a *total* one for the same language: every
// (state, symbol) with no move is routed to a non-accepting dead state "∅" (which
// self-loops on every symbol). The language is unchanged because the trap never
// accepts. A no-op (copy) when the DFA is already total. When `trace` is non-null
// it narrates the missing (state, symbol) pairs sent to the trap.
inline fsmdef::FsmDefinition completeDfa(const fsmdef::FsmDefinition& dfa,
                                         fsmderiv::Derivation* trace = nullptr) {
  const std::string kTrap = "\xE2\x88\x85";

  // Which symbols already have a move out of each state.
  std::map<std::string, std::set<std::string>> have;
  for (const fsmdef::Transition& t : dfa.tr)
    have[t.from].insert(t.sym);

  // Copy all fields (states / tr / accept / initial / actions / deterministic);
  // we only append missing moves below.
  fsmdef::FsmDefinition out = dfa;

  auto addTr = [&](const std::string& from, const std::string& sym, const std::string& to) {
    out.tr.push_back(fsmdef::Transition{from, sym, to});
  };

  // Collect every (state, symbol) with no outgoing move (over the real alphabet).
  std::vector<std::vector<std::string>> missingRows;
  for (const std::string& s : dfa.states) {
    const auto hi = have.find(s);
    for (const std::string& sym : dfa.symbols) {
      if (sym == fsmdef::kEpsilon)
        continue;
      const bool has = hi != have.end() && hi->second.contains(sym);
      if (!has)
        missingRows.push_back({s, sym});
    }
  }

  if (missingRows.empty()) {
    if (trace) {
      fsmderiv::Step st;
      st.title = "Already total";
      st.detail =
          "Every (state, symbol) already has a move \xE2\x80\x94 the DFA is "
          "**total**, so no trap state is needed.";
      trace->push_back(st);
    }
    return out;  // no-op
  }

  // Add the non-accepting dead state and route the missing moves to it; the trap
  // self-loops on every symbol so it is total too.
  if (!fsmtext::contains(out.states, kTrap))
    out.states.push_back(kTrap);
  for (const std::vector<std::string>& row : missingRows)
    addTr(row[0], row[1], kTrap);
  for (const std::string& sym : dfa.symbols)
    if (sym != fsmdef::kEpsilon)
      addTr(kTrap, sym, kTrap);
  // deterministic is unchanged: still ≤1 move per (state, symbol) and no ε-moves.

  if (trace) {
    fsmderiv::Step st;
    st.title = "Add the dead state \xE2\x88\x85";
    st.detail =
        "A **partial** DFA has no move for some (state, symbol) pairs. "
        "Completing it adds a non-accepting **dead state \xE2\x88\x85** and routes "
        "every missing move there (\xE2\x88\x85 self-loops on every symbol), giving "
        "a **total** DFA for the same language.";
    st.columns = {"State", "Missing symbol \xE2\x86\x92 \xE2\x88\x85"};
    st.rows = missingRows;
    trace->push_back(st);
  }
  return out;
}

}  // namespace fsmconvert
