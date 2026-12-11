#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmtoregex.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmtoregex.ixx is the source of truth: edit it and re-run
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
#include <set>
#include <string>
#include <vector>
#include "FsmDefinition.h"
#include "Derivation.h"
#include "text/FsmText.h"

// FSM \xE2\x86\x92 regular expression by the **state-elimination** method (GNFA rip-out) on
// the shared fsmdef model.
//
// A pure, QObject-free transform so it can be unit-tested directly (mirrors
// FsmConvert / FsmMinimize / FsmRegex). The view-model's toRegex() is a thin
// forward onto this. Works on a DFA or an NFA (ε-moves included). Over a
// single-character alphabet the result round-trips through fsmregex::toNfa;
// multi-character symbol names yield an informal (but structurally correct)
// expression.
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmToRegex.h) can be #included by several Qt translation units.
namespace fsmtoregex {

// U+2205 EMPTY SET and U+03B5 GREEK SMALL LETTER EPSILON, spelled with explicit
// UTF-8 bytes so the literals are identical under MSVC and MinGW regardless of
// the compiler's execution charset.
inline const std::string kEmpty = "\xE2\x88\x85";  // empty language
inline const std::string kEps = "\xCE\xB5";        // empty string

// A regular expression as a rendered string plus the precedence of its top-level
// operator (1 = union, 2 = concatenation, 3 = atom / star), so the smart
// constructors can parenthesize only where needed.
struct Rx {
  std::string s;
  int prec = 3;
};

inline Rx rxEmpty() { return {kEmpty, 3}; }
inline Rx rxEps() { return {kEps, 3}; }
inline Rx rxLit(const std::string& sym) { return {sym, 3}; }

inline bool isEmpty(const Rx& r) { return r.s == kEmpty; }
inline bool isEps(const Rx& r) { return r.s == kEps; }

// Parenthesize `r` iff its operator binds looser than `minPrec` requires.
inline std::string wrap(const Rx& r, int minPrec) {
  return r.prec < minPrec ? std::format("({})", r.s) : r.s;
}

inline Rx rxUnion(const Rx& a, const Rx& b) {
  if (isEmpty(a)) return b;  // ∅ | R = R
  if (isEmpty(b)) return a;
  if (a.s == b.s) return a;  // R | R = R
  return {wrap(a, 1) + "|" + wrap(b, 1), 1};
}
inline Rx rxConcat(const Rx& a, const Rx& b) {
  if (isEmpty(a) || isEmpty(b)) return rxEmpty();  // ∅ R = R ∅ = ∅
  if (isEps(a)) return b;                          // ε R = R
  if (isEps(b)) return a;                          // R ε = R
  return {wrap(a, 2) + wrap(b, 2), 2};
}
inline Rx rxStar(const Rx& a) {
  if (isEmpty(a) || isEps(a)) return rxEps();                    // ∅* = ε* = ε
  if (a.prec == 3 && fsmtext::endsWith(a.s, "*")) return a;      // (R*)* = R*
  return {wrap(a, 3) + "*", 3};
}

// A name not already in `taken` (for the synthetic GNFA start / accept states).
inline std::string uniqueName(std::string base, const std::set<std::string>& taken) {
  while (taken.contains(base))
    base += '\'';
  return base;
}

// An equivalent regular expression for the language of `fsm`, as a readable
// string using `|` (union), `*` (star), concatenation, `ε` (empty string) and
// `∅` (empty language). Returns "∅" when the language is empty and "" when the
// definition has no valid initial state. Records the elimination derivation (one
// step per removed state, then the result) when `trace` is non-null.
inline std::string toRegex(const fsmdef::FsmDefinition& fsm,
                           fsmderiv::Derivation* trace = nullptr) {
  if (fsm.states.empty() || fsm.initial.empty() ||
      !fsmtext::contains(fsm.states, fsm.initial))
    return std::string();

  // Synthetic single start / single accept (GNFA normal form). «start» / «accept»
  // spelled with explicit UTF-8 bytes (U+00AB / U+00BB angle quotes).
  std::set<std::string> taken(fsm.states.cbegin(), fsm.states.cend());
  const std::string S = uniqueName("\xC2\xAB" "start" "\xC2\xBB", taken);
  taken.insert(S);
  const std::string A = uniqueName("\xC2\xAB" "accept" "\xC2\xBB", taken);

  // label[i][j] = Rx on edge i→j (absent ⇒ ∅).
  std::map<std::string, std::map<std::string, Rx>> label;
  auto get = [&](const std::string& i, const std::string& j) -> Rx {
    const auto ri = label.find(i);
    if (ri == label.end()) return rxEmpty();
    const auto rj = ri->second.find(j);
    return rj == ri->second.end() ? rxEmpty() : rj->second;
  };
  auto addEdge = [&](const std::string& i, const std::string& j, const Rx& r) {
    // Evaluate the merge BEFORE indexing label[i][j]: map::operator[] inserts a
    // default Rx{"",3} for a missing key, and if that insertion were sequenced
    // ahead of get(i,j) on the right, get() would read back that empty default
    // instead of rxEmpty() ("∅") — leaking a bogus empty-string union operand
    // (and thus a spurious ε) into the result.
    const Rx merged = rxUnion(get(i, j), r);
    label[i][j] = merged;
  };

  for (const fsmdef::Transition& t : fsm.tr)
    addEdge(t.from, t.to, t.sym == fsmdef::kEpsilon ? rxEps() : rxLit(t.sym));
  addEdge(S, fsm.initial, rxEps());
  for (const std::string& acc : fsm.accept)
    addEdge(acc, A, rxEps());

  // Rip out each original state; S and A remain.
  std::vector<std::string> current;
  current.push_back(S);
  for (const std::string& s : fsm.states)
    current.push_back(s);
  current.push_back(A);
  for (const std::string& q : fsm.states) {
    const Rx loop = rxStar(get(q, q));
    std::vector<std::string> others;
    for (const std::string& x : current)
      if (x != q)
        others.push_back(x);
    // Reroute every i→q→j path through the self-loop, folding into i→j.
    for (const std::string& i : others) {
      const Rx iq = get(i, q);
      if (isEmpty(iq))
        continue;
      for (const std::string& j : others) {
        const Rx qj = get(q, j);
        if (isEmpty(qj))
          continue;
        addEdge(i, j, rxConcat(rxConcat(iq, loop), qj));
      }
    }
    std::erase(current, q);

    if (trace) {
      fsmderiv::Step st;
      st.title = std::format("Eliminate state {}", q);
      st.detail = std::format(
          "Remove **{0}** and preserve every path through it: each route "
          "*i \xE2\x86\x92 {0} \xE2\x86\x92 j* becomes `R(i,{0}) \xC2\xB7 R({0},{0})\\* \xC2\xB7 R({0},j)`, merged "
          "(with `|`) into the direct *i \xE2\x86\x92 j* label.", q);
      if (!isEmpty(get(q, q)))
        st.detail += std::format("\n\nThe self-loop on **{}** contributes `{}`.", q, loop.s);
      st.classes.push_back({q});
      trace->push_back(st);
    }
  }

  const std::string result = get(S, A).s;

  if (trace) {
    fsmderiv::Step st;
    st.title = "Resulting regular expression";
    st.detail = std::format(
        "With every intermediate state gone, the single remaining "
        "edge is the answer:\n\n`{}`", result);
    trace->push_back(st);
  }
  return result;
}

}  // namespace fsmtoregex
