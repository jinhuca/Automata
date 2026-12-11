#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmminimize.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmminimize.ixx is the source of truth: edit it and re-run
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
#include <cstddef>
#include <format>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "Derivation.h"
#include "FsmDefinition.h"
#include "text/FsmText.h"

// DFA minimization (Moore partition refinement) on the shared fsmdef model.
//
// A pure, QObject-free transform in its own translation unit so it can be
// unit-tested directly (mirrors FsmConvert). The view-model's minimize() is a
// thin forward onto this. It records a step-by-step fsmderiv::Derivation (when a
// trace pointer is given) so the UI can narrate the refinement and recolour the
// canvas by equivalence class.
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmMinimize.h) can be #included by several Qt translation units.
namespace fsmminimize {

// Build the unique minimal DFA accepting the same language as `dfa`: drop
// unreachable states, then merge states that cannot be distinguished by any
// input. Merged states are named "{a|b}" (sorted, '|'-joined so the name carries
// no comma and survives the CSV form fields); a state that stays on its own keeps
// its original name. The result is deterministic, ready to load back into the
// form.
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

// ---------------------------------------------------------------------------
// Implementation (folded in from the .cpp; every free function/constant inline).
// ---------------------------------------------------------------------------

// Internal name of the dead/trap class used to complete a partial DFA. Chosen to
// match FsmConvert's empty-set marker; it never reaches Σ or the output states.
// U+2205 EMPTY SET spelled as explicit UTF-8 bytes for charset-independent builds.
inline const std::string kTrap = "\xE2\x88\x85";

// std::unordered_map::value(key, def) replacement: lookup with a default on miss.
inline int clsValue(const std::unordered_map<std::string, int> &m, const std::string &k,
                    int def = 0) {
  const auto it = m.find(k);
  return it != m.end() ? it->second : def;
}

// std::unordered_map lookup with an empty-string default on miss.
inline std::string mapValue(const std::unordered_map<std::string, std::string> &m,
                            const std::string &k) {
  const auto it = m.find(k);
  return it != m.end() ? it->second : std::string();
}

// Nested QMap value() replacement: delta[from][sym] with empty-string defaults.
inline std::string deltaAt(const std::map<std::string, std::map<std::string, std::string>> &delta,
                           const std::string &from, const std::string &sym) {
  const auto it = delta.find(from);
  if (it == delta.end())
    return {};
  const auto jt = it->second.find(sym);
  return jt != it->second.end() ? jt->second : std::string();
}

// Deterministic transition table: from -> sym -> to (single target). A redefined
// (from, sym) keeps the last target; ε-moves are ignored. The caller restricts
// Minimize to DFAs, so this is lossless in practice.
inline std::map<std::string, std::map<std::string, std::string>> indexDelta(
    const fsmdef::FsmDefinition &d) {
  std::map<std::string, std::map<std::string, std::string>> delta;
  for (const fsmdef::Transition &t : d.tr) {
    if (t.sym == fsmdef::kEpsilon)
      continue;  // not a DFA move
    delta[t.from][t.sym] = t.to;
  }
  return delta;
}

// Canonical name for a class: its members minus the internal trap, sorted. A
// single member keeps its own name; several become "{a|b}". A class that is only
// the trap returns the trap marker itself (so it can be found and dropped).
inline std::string classNameOf(const std::vector<std::string> &members) {
  std::vector<std::string> m;
  for (const std::string &s : members)
    if (s != kTrap)
      m.push_back(s);
  if (m.empty())
    return kTrap;
  std::sort(m.begin(), m.end());
  if (m.size() == 1)
    return m.front();
  return std::format("{{{}}}", fsmtext::join(m, "|"));
}

// The working partition plus the completed transition table it was built over.
struct Partition {
  std::vector<std::string> working;                              // reachable states (+ trap if added)
  std::vector<std::vector<std::string>> classes;                 // final classes, members in working order
  std::map<std::string, std::map<std::string, std::string>> delta;  // completed (total) δ over `working`
  std::set<std::string> accepting;                               // accepting states within `working`
  bool addedTrap = false;
};

// Remove unreachable states, complete the DFA (adding a trap when partial), then
// refine {accepting, non-accepting} until stable. Records the derivation when
// `trace` is non-null.
inline Partition computePartition(const fsmdef::FsmDefinition &d, fsmderiv::Derivation *trace) {
  Partition P;
  const std::vector<std::string> &sigma = d.symbols;
  const std::map<std::string, std::map<std::string, std::string>> delta = indexDelta(d);

  // --- reachable states (BFS from the initial state), kept in declared order ---
  std::set<std::string> reachable;
  {
    std::queue<std::string> q;
    q.push(d.initial);
    reachable.insert(d.initial);
    while (!q.empty()) {
      const std::string s = q.front();
      q.pop();
      const auto it = delta.find(s);
      if (it == delta.end())
        continue;
      for (const auto &[sym, to] : it->second)
        if (!reachable.contains(to)) {
          reachable.insert(to);
          q.push(to);
        }
    }
  }
  std::vector<std::string> reachableList;
  for (const std::string &s : d.states)
    if (reachable.contains(s))
      reachableList.push_back(s);

  if (trace) {
    std::vector<std::string> unreachable;
    for (const std::string &s : d.states)
      if (!reachable.contains(s))
        unreachable.push_back(s);
    fsmderiv::Step st;
    st.title = "Remove unreachable states";
    st.detail = unreachable.empty()
                    ? std::format("Every state is reachable from the initial state **{}** "
                                  "\xE2\x80\x94 nothing to drop.",
                                  d.initial)
                    : std::format("States not reachable from the initial state **{}** cannot "
                                  "affect the language, so they are dropped first: **{}**.",
                                  d.initial, fsmtext::join(unreachable, ", "));
    st.columns = std::vector<std::string>{"Reachable state"};
    for (const std::string &s : reachableList)
      st.rows.push_back(std::vector<std::string>{s});
    st.classes.push_back(reachableList);
    trace->push_back(st);
  }

  // --- complete to a total DFA; add a trap only where a move is missing ---
  std::map<std::string, std::map<std::string, std::string>> cdelta;
  bool addedTrap = false;
  for (const std::string &s : reachableList) {
    const auto dit = delta.find(s);
    for (const std::string &sym : sigma) {
      const std::string *target = nullptr;
      if (dit != delta.end()) {
        const auto rit = dit->second.find(sym);
        if (rit != dit->second.end())
          target = &rit->second;
      }
      if (target) {
        cdelta[s][sym] = *target;
      } else {
        cdelta[s][sym] = kTrap;
        addedTrap = true;
      }
    }
  }
  std::vector<std::string> working = reachableList;
  if (addedTrap) {
    working.push_back(kTrap);
    for (const std::string &sym : sigma)
      cdelta[kTrap][sym] = kTrap;
  }
  P.working = working;
  P.delta = cdelta;
  P.addedTrap = addedTrap;

  std::set<std::string> accWorking;
  {
    const std::set<std::string> acc(d.accept.cbegin(), d.accept.cend());
    for (const std::string &s : working)
      if (acc.contains(s))
        accWorking.insert(s);
  }
  P.accepting = accWorking;

  // --- initial partition: non-accepting (class 0) then accepting ---
  std::unordered_map<std::string, int> cls;
  std::vector<std::vector<std::string>> classes;
  {
    std::vector<std::string> nons, accs;
    for (const std::string &s : working)
      (accWorking.contains(s) ? accs : nons).push_back(s);
    if (!nons.empty()) {
      for (const std::string &s : nons)
        cls[s] = static_cast<int>(classes.size());
      classes.push_back(nons);
    }
    if (!accs.empty()) {
      for (const std::string &s : accs)
        cls[s] = static_cast<int>(classes.size());
      classes.push_back(accs);
    }
  }

  if (trace) {
    fsmderiv::Step st;
    st.title = "Initial partition: accepting vs non-accepting";
    st.detail =
        "Two states can only be equivalent if they agree on "
        "acceptance, so start by splitting the states into the "
        "**accepting** set F and the rest.";
    if (addedTrap)
      st.detail +=
          "\n\nThe DFA is partial, so a dead **\xE2\x88\x85** trap state "
          "is added to make every move defined; it is removed "
          "again at the end.";
    st.columns = std::vector<std::string>{"State", "Class"};
    for (const std::string &s : working)
      st.rows.push_back(std::vector<std::string>{s, std::to_string(clsValue(cls, s))});
    st.classes = classes;
    trace->push_back(st);
  }

  // --- refinement: split any class whose members disagree on the class they
  //     reach on some symbol, until the partition is stable ---
  int round = 0;
  bool splitThisRound = true;
  while (splitThisRound) {
    ++round;
    std::unordered_map<std::string, int> next;
    std::vector<std::vector<std::string>> nextClasses;
    std::map<std::string, int> sigToClass;  // signature -> index in nextClasses
    std::vector<std::vector<std::string>> rows;
    for (const std::string &s : working) {
      std::vector<std::string> sigParts{std::to_string(clsValue(cls, s))};
      std::vector<std::string> targetCols;
      for (const std::string &sym : sigma) {
        const int tc = clsValue(cls, deltaAt(cdelta, s, sym), -1);
        sigParts.push_back(std::to_string(tc));
        targetCols.push_back(std::to_string(tc));
      }
      const std::string sig = fsmtext::join(sigParts, ",");
      int idx;
      const auto sit = sigToClass.find(sig);
      if (sit != sigToClass.end()) {
        idx = sit->second;
        nextClasses[idx].push_back(s);
      } else {
        idx = static_cast<int>(nextClasses.size());
        sigToClass.emplace(sig, idx);
        nextClasses.push_back(std::vector<std::string>{s});
      }
      next[s] = idx;
      if (trace) {
        std::vector<std::string> row{s, std::to_string(clsValue(cls, s))};
        row.insert(row.end(), targetCols.begin(), targetCols.end());
        row.push_back(std::to_string(idx));
        rows.push_back(row);
      }
    }
    splitThisRound = nextClasses.size() != classes.size();
    cls = next;
    classes = nextClasses;

    if (trace) {
      fsmderiv::Step st;
      st.title = std::format("Refinement round {}", round);
      st.detail = splitThisRound
                      ? "Split any class whose states disagree on the class they "
                        "reach on some symbol: two states stay together only if, "
                        "for **every** symbol, they move into the same class."
                      : "No class splits this round \xE2\x80\x94 the partition is stable, so "
                        "refinement stops. Each class is now one state of the "
                        "minimal DFA.";
      std::vector<std::string> cols{"State", "Class"};
      for (const std::string &sym : sigma)
        cols.push_back(std::format("\xCE\xB4(\xC2\xB7, {})", sym));
      cols.push_back("New class");
      st.columns = cols;
      st.rows = rows;
      st.classes = classes;
      trace->push_back(st);
    }
  }

  P.classes = classes;
  return P;
}

inline fsmdef::FsmDefinition minimize(const fsmdef::FsmDefinition &dfa,
                                      fsmderiv::Derivation *trace) {
  // Nothing to minimize without a valid initial state.
  if (dfa.states.empty() || dfa.initial.empty() ||
      !fsmtext::contains(dfa.states, dfa.initial)) {
    fsmdef::FsmDefinition out = dfa;
    out.deterministic = true;
    return out;
  }

  const Partition P = computePartition(dfa, trace);

  // Name each class and map every original state to its class name.
  std::unordered_map<std::string, std::string> nameOfState;
  std::vector<std::string> classNames;
  classNames.reserve(P.classes.size());
  for (const std::vector<std::string> &c : P.classes) {
    const std::string nm = classNameOf(c);
    classNames.push_back(nm);
    for (const std::string &s : c)
      nameOfState[s] = nm;
  }

  fsmdef::FsmDefinition out;
  out.symbols = dfa.symbols;
  out.deterministic = true;
  out.initial = mapValue(nameOfState, dfa.initial);

  // Emit one state per class, skipping the pure-trap class (restores a partial
  // input's shape). The initial state's class is never the pure trap (its name
  // carries the real member), so the initial state always survives.
  std::set<std::string> emitted;
  std::set<std::string> acceptedOut;
  for (std::size_t i = 0; i < P.classes.size(); ++i) {
    const std::string nm = classNames.at(i);
    if (nm == kTrap)
      continue;
    if (!emitted.contains(nm)) {
      out.states.push_back(nm);
      emitted.insert(nm);
    }
    bool isAcc = false;
    for (const std::string &s : P.classes.at(i))
      if (P.accepting.contains(s)) {
        isAcc = true;
        break;
      }
    if (isAcc && !acceptedOut.contains(nm)) {
      out.accept.push_back(nm);
      acceptedOut.insert(nm);
    }
  }

  // One transition per (class, symbol); any class member is a valid
  // representative (all members agree on target classes). Edges into the pure
  // trap are dropped so a partial input stays partial.
  std::set<std::string> seenEdge;
  for (std::size_t i = 0; i < P.classes.size(); ++i) {
    const std::string from = classNames.at(i);
    if (from == kTrap)
      continue;
    const std::string rep = P.classes.at(i).front();
    for (const std::string &sym : dfa.symbols) {
      const std::string target = mapValue(nameOfState, deltaAt(P.delta, rep, sym));
      if (target == kTrap)
        continue;
      const std::string key = from + "\x1f" + sym;
      if (seenEdge.contains(key))
        continue;  // defensive: one edge per (class, symbol)
      seenEdge.insert(key);
      out.tr.push_back(fsmdef::Transition{from, sym, target});
    }
  }

  return out;
}

inline bool isMinimal(const fsmdef::FsmDefinition &dfa) {
  if (dfa.states.empty())
    return true;
  // Minimal iff minimization neither drops (unreachable) nor merges any state.
  return minimize(dfa).states.size() == dfa.states.size();
}

}  // namespace fsmminimize
