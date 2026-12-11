#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmnerode.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmnerode.ixx is the source of truth: edit it and re-run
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
#include <unordered_map>
#include <vector>
#include "FsmDefinition.h"
#include "Derivation.h"

// Myhill–Nerode distinguishability (the "table-filling" algorithm) for a DFA, as a
// pure QObject-free transform on the shared fsmdef model (mirrors FsmMinimize /
// FsmConvert, in its own module so it is unit-testable). It marks every pair of
// states that can be told apart by some input, round by round, and the unmarked
// pairs that survive are the equivalence classes — exactly the states DFA
// minimization merges. This is the *why* behind Minimize; it changes no machine.
//
// The input must be deterministic. A partial DFA is completed internally with an
// implicit trap state (missing moves lead there); the trap is kept out of the
// reported classes. Operates on the states as declared (including any unreachable
// ones), matching what is drawn on the canvas.
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmNerode.h) can be #included by several Qt translation units.
namespace fsmnerode {

struct Result {
  bool deterministic = true;  // false => the input wasn't a DFA (no table built)
  int rounds = 0;             // marking rounds beyond the base case
  std::vector<std::vector<std::string>> classes;  // equivalence classes over the declared states
};

// Beyond this many states the pairs table is too big to render usefully, so the
// derivation shows the classes only (the computation itself still runs).
inline constexpr int kTableCap = 12;

// Internal trap-state marker used to complete a partial DFA; kept out of the
// reported classes. U+2205 EMPTY SET spelled as explicit UTF-8 bytes for
// charset-independent builds.
inline const std::string kTrap = "\xE2\x88\x85";

// A complete DFA over an indexed state set: next[i][symIndex] = state index.
struct Dfa {
  std::vector<std::string> states;  // work states (declared, plus the trap if added)
  std::vector<std::string> symbols;
  std::vector<bool> accept;              // per state index
  std::vector<std::vector<int>> next;    // [state][symbol] -> state index
  bool hasTrap = false;                  // the last state is a synthesised trap
};

inline Dfa build(const fsmdef::FsmDefinition& d) {
  Dfa g;
  g.symbols = d.symbols;
  g.states = d.states;

  std::unordered_map<std::string, int> idx;
  for (int i = 0; i < static_cast<int>(g.states.size()); ++i)
    idx.insert({g.states[i], i});

  // Deterministic relation: from -> sym -> to (first wins; the input is a DFA).
  std::unordered_map<std::string, std::unordered_map<std::string, std::string>> delta;
  for (const fsmdef::Transition& t : d.tr) {
    if (!delta[t.from].contains(t.sym))
      delta[t.from][t.sym] = t.to;
  }

  // Look up delta(s, sym) without inserting; "" when the move is absent.
  auto deltaAt = [&](const std::string& s, const std::string& sym) -> std::string {
    const auto it = delta.find(s);
    if (it == delta.end())
      return {};
    const auto jt = it->second.find(sym);
    return jt != it->second.end() ? jt->second : std::string();
  };

  // Does any (state, symbol) move go missing? If so we need a trap to complete δ.
  bool needTrap = false;
  for (const std::string& s : g.states)
    for (const std::string& sym : g.symbols) {
      const std::string to = deltaAt(s, sym);
      if (to.empty() || !idx.contains(to)) {
        needTrap = true;
        break;
      }
    }
  if (needTrap) {
    g.hasTrap = true;
    if (!idx.contains(kTrap)) {
      idx.insert({kTrap, static_cast<int>(g.states.size())});
      g.states.push_back(kTrap);
    }
  }

  const std::set<std::string> acc(d.accept.begin(), d.accept.end());
  g.accept.reserve(g.states.size());
  for (const std::string& s : g.states)
    g.accept.push_back(acc.contains(s));

  g.next.resize(g.states.size());
  for (int i = 0; i < static_cast<int>(g.states.size()); ++i) {
    g.next[i].resize(g.symbols.size());
    for (int a = 0; a < static_cast<int>(g.symbols.size()); ++a) {
      if (g.states[i] == kTrap) {
        g.next[i][a] = i;
        continue;
      }  // trap self-loops
      const std::string to = deltaAt(g.states[i], g.symbols[a]);
      g.next[i][a] = (to.empty() || !idx.contains(to)) ? idx.at(kTrap) : idx.at(to);
    }
  }
  return g;
}

// Group states by the current (un)marked relation: i,j are together when their
// pair is still unmarked. Returns classes over the ORIGINAL states only (the trap
// is dropped), ordered by first appearance.
inline std::vector<std::vector<std::string>> partition(const Dfa& g,
                                                       const std::vector<std::vector<int>>& markRound) {
  const int n = static_cast<int>(g.states.size());
  std::vector<int> root(n);
  for (int i = 0; i < n; ++i) root[i] = i;
  std::function<int(int)> find = [&](int x) {
    while (root[x] != x) {
      root[x] = root[root[x]];
      x = root[x];
    }
    return x;
  };
  for (int i = 0; i < n; ++i)
    for (int j = i + 1; j < n; ++j)
      if (markRound[i][j] < 0)  // still unmarked => equivalent
        root[find(i)] = find(j);

  std::vector<std::vector<std::string>> classes;
  std::unordered_map<int, int> classOfRoot;   // root -> index into `classes`
  const int declared = g.hasTrap ? n - 1 : n;  // exclude the trap (last)
  for (int i = 0; i < declared; ++i) {
    const int r = find(i);
    if (!classOfRoot.contains(r)) {
      classOfRoot.insert({r, static_cast<int>(classes.size())});
      classes.push_back({});
    }
    classes[classOfRoot.at(r)].push_back(g.states[i]);
  }
  return classes;
}

// One table step over the ORIGINAL states: a lower-triangular grid where cell
// (row state, col state) shows "✗" (distinguishable, marked <= upToRound) or "·"
// (still equivalent). The diagonal / upper triangle is blank.
inline fsmderiv::Step tableStep(const Dfa& g, const std::vector<std::vector<int>>& markRound,
                                int upToRound) {
  fsmderiv::Step st;
  const int declared = g.hasTrap ? static_cast<int>(g.states.size()) - 1
                                 : static_cast<int>(g.states.size());

  st.columns.push_back(std::string());    // top-left corner
  for (int c = 0; c < declared - 1; ++c)  // columns = states[0 .. n-2]
    st.columns.push_back(g.states[c]);

  for (int r = 1; r < declared; ++r) {
    std::vector<std::string> row;
    row.push_back(g.states[r]);  // row label
    for (int c = 0; c < declared - 1; ++c) {
      if (c >= r) {
        row.push_back(std::string());
        continue;
      }  // upper triangle: blank
      const int m = markRound[c][r];
      row.push_back((m >= 0 && m <= upToRound) ? "\xE2\x9C\x97" : "\xC2\xB7");
    }
    st.rows.push_back(row);
  }
  return st;
}

// Compute the distinguishability partition of `dfa`. When `trace` is non-null it
// is filled with a step-by-step derivation (base case, one step per marking round,
// and a final classes step) for the Steps panel, tinting the canvas by class.
inline Result distinguish(const fsmdef::FsmDefinition& dfa, fsmderiv::Derivation* trace = nullptr) {
  Result result;
  if (!dfa.deterministic) {
    result.deterministic = false;
    if (trace) {
      fsmderiv::Step st;
      st.title = "Needs a DFA";
      st.detail =
          "The distinguishability table is defined for a **deterministic** machine. "
          "Run **Convert to DFA** first, then try again.";
      trace->push_back(st);
    }
    return result;
  }

  const Dfa g = build(dfa);
  const int n = static_cast<int>(g.states.size());

  // markRound[i][j] (i<j) = the round the pair was marked distinguishable, or -1.
  std::vector<std::vector<int>> markRound(n, std::vector<int>(n, -1));

  // Base case: a pair is distinguishable when exactly one side is accepting.
  for (int i = 0; i < n; ++i)
    for (int j = i + 1; j < n; ++j)
      if (g.accept[i] != g.accept[j])
        markRound[i][j] = 0;

  // Refinement rounds: mark {i,j} when some symbol sends them to an already-marked
  // pair. Remember a witness (symbol + the pair it leads to) for the narration.
  struct Witness {
    int i, j, sym, ti, tj;
  };
  std::vector<Witness> firstWitness;  // one representative newly-marked pair per round
  int round = 0;
  bool changed = true;
  while (changed) {
    changed = false;
    ++round;
    Witness roundWitness{-1, -1, -1, -1, -1};
    for (int i = 0; i < n; ++i) {
      for (int j = i + 1; j < n; ++j) {
        if (markRound[i][j] >= 0)
          continue;
        for (int a = 0; a < static_cast<int>(g.symbols.size()); ++a) {
          int ti = g.next[i][a], tj = g.next[j][a];
          if (ti == tj)
            continue;
          const int x = std::min(ti, tj), y = std::max(ti, tj);
          if (markRound[x][y] >= 0) {
            markRound[i][j] = round;
            changed = true;
            if (roundWitness.i < 0)
              roundWitness = Witness{i, j, a, ti, tj};
            break;
          }
        }
      }
    }
    if (changed)
      firstWitness.push_back(roundWitness);
  }
  result.rounds = static_cast<int>(firstWitness.size());
  result.classes = partition(g, markRound);

  if (!trace)
    return result;

  const bool bigTable = (g.hasTrap ? n - 1 : n) > kTableCap;

  // Step 1 — the base case (accepting vs rejecting), tinted as the first partition.
  {
    fsmderiv::Step st = bigTable ? fsmderiv::Step{} : tableStep(g, markRound, 0);
    st.title = "Base case: accepting vs rejecting";
    st.detail = std::format(
        "Two states can be told apart immediately when one is **accepting** and the other "
        "is not \xE2\x80\x94 the empty word already separates them. Mark every such pair "
        "(**\xE2\x9C\x97**); the rest (**\xC2\xB7**) are *so far* indistinguishable.{}",
        g.hasTrap ? std::string("\n\nThe machine was **partial**, so a trap state "
                                "**\xE2\x88\x85** (non-accepting) completes the missing moves.")
                  : std::string());
    std::vector<std::string> accepting, rejecting;
    const int declared = g.hasTrap ? n - 1 : n;
    for (int i = 0; i < declared; ++i)
      (g.accept[i] ? accepting : rejecting).push_back(g.states[i]);
    if (!accepting.empty()) st.classes.push_back(accepting);
    if (!rejecting.empty()) st.classes.push_back(rejecting);
    trace->push_back(st);
  }

  // One step per refinement round.
  for (int r = 0; r < static_cast<int>(firstWitness.size()); ++r) {
    const int roundNo = r + 1;
    const Witness w = firstWitness[r];
    fsmderiv::Step st = bigTable ? fsmderiv::Step{} : tableStep(g, markRound, roundNo);
    st.title = std::format("Round {}", roundNo);
    st.detail = std::format(
        "Mark any still-open pair that some symbol sends to an **already-marked** pair. "
        "For example, on **{0}** states **{1}** and **{2}** go to **{3}** and **{4}**, which "
        "are distinguishable \xE2\x80\x94 so **{1}** and **{2}** are too.",
        g.symbols[w.sym], g.states[w.i], g.states[w.j], g.states[w.ti], g.states[w.tj]);
    st.classes = partition(g, [&] {
      // Partition using only marks up to this round, so the classes refine
      // visibly step by step.
      std::vector<std::vector<int>> upto(n, std::vector<int>(n, -1));
      for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
          if (markRound[i][j] >= 0 && markRound[i][j] <= roundNo)
            upto[i][j] = markRound[i][j];
      return upto;
    }());
    trace->push_back(st);
  }

  // Final step — the surviving equivalence classes.
  {
    fsmderiv::Step st = bigTable ? fsmderiv::Step{} : tableStep(g, markRound, round);
    st.title = "Equivalence classes";
    st.detail = std::format(
        "No more pairs can be marked. Every **\xC2\xB7** pair is **indistinguishable**: no "
        "input ever tells them apart. Merging each such group gives **{} class{}** "
        "\xE2\x80\x94 exactly the states **Minimize** collapses into one.",
        result.classes.size(), result.classes.size() == 1 ? std::string() : std::string("es"));
    st.classes = result.classes;
    trace->push_back(st);
  }

  return result;
}

}  // namespace fsmnerode
