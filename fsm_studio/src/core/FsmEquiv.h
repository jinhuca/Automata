#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmequiv.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmequiv.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <map>
#include <queue>
#include <set>
#include <string>
#include <vector>
#include "FsmDefinition.h"
#include "text/FsmText.h"

// Language equivalence of two machines (DFA or NFA) on the shared fsmdef model.
// Pure std (no Qt, no QObject), unit-testable (mirrors the other fsm* transforms).
// Decides L(A) = L(B) by a breadth-first search over the product of the two
// on-the-fly subset constructions, which also yields a *shortest distinguishing
// word* when they differ. Comparison is over the union of the two alphabets.
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmEquiv.h) can be #included by several Qt translation units.
namespace fsmequiv {

struct Result {
  bool known = false;                         // decided within the search cap
  bool equal = false;                         // L(A) = L(B) (valid only when `known`)
  std::vector<std::string> counterexample;    // a shortest word in exactly one language (when !equal)
  bool acceptedByA = false;                    // of the counterexample: A accepts it (and B rejects)
};

// Cap on explored product subsets, so a pair of adversarial NFAs can't blow up.
inline const int kCap = 50000;

// Indexed transition relation: deterministic edges (from -> sym -> {to}) and
// ε-edges (from -> {to}), pulled out of the input-order transition list.
struct Graph {
  std::map<std::string, std::map<std::string, std::set<std::string>>> delta;  // from -> sym -> {to}
  std::map<std::string, std::set<std::string>> eps;                           // from -> {to}
};

inline Graph index(const fsmdef::FsmDefinition& d) {
  Graph g;
  for (const fsmdef::Transition& t : d.tr) {
    if (t.sym == fsmdef::kEpsilon)
      g.eps[t.from].insert(t.to);
    else
      g.delta[t.from][t.sym].insert(t.to);
  }
  return g;
}

inline std::set<std::string> epsClose(std::set<std::string> set,
                                      const std::map<std::string, std::set<std::string>>& eps) {
  std::vector<std::string> work(set.cbegin(), set.cend());
  while (!work.empty()) {
    const std::string s = work.back();
    work.pop_back();
    const auto it = eps.find(s);
    if (it == eps.end())
      continue;
    for (const std::string& t : it->second)
      if (!set.contains(t)) {
        set.insert(t);
        work.push_back(t);
      }
  }
  return set;
}

inline std::set<std::string> step(const std::set<std::string>& set, const std::string& sym,
                                  const Graph& g) {
  std::set<std::string> next;
  for (const std::string& s : set) {
    const auto itFrom = g.delta.find(s);
    if (itFrom == g.delta.end())
      continue;
    const auto itSym = itFrom->second.find(sym);
    if (itSym == itFrom->second.end())
      continue;
    for (const std::string& t : itSym->second)
      next.insert(t);
  }
  return epsClose(next, g.eps);
}

inline std::set<std::string> startSet(const fsmdef::FsmDefinition& d, const Graph& g) {
  if (d.initial.empty() || !fsmtext::contains(d.states, d.initial))
    return {};  // no valid start ⇒ empty language
  return epsClose({d.initial}, g.eps);
}

// Canonical key for a subset: its sorted members joined by '|'. std::set already
// iterates in sorted order, so no extra sort is needed.
inline std::string canon(const std::set<std::string>& s) {
  std::vector<std::string> m(s.cbegin(), s.cend());
  return fsmtext::join(m, "|");
}

inline bool acc(const std::set<std::string>& set, const std::set<std::string>& accept) {
  for (const std::string& s : set)
    if (accept.contains(s))
      return true;
  return false;
}

struct Node {
  std::set<std::string> a;
  std::set<std::string> b;
  std::vector<std::string> word;
};

inline Result equivalent(const fsmdef::FsmDefinition& a, const fsmdef::FsmDefinition& b) {
  Result r;
  const Graph ga = index(a), gb = index(b);
  const std::set<std::string> accA(a.accept.cbegin(), a.accept.cend());
  const std::set<std::string> accB(b.accept.cbegin(), b.accept.cend());

  // Union alphabet, a's order first then b's extras.
  std::vector<std::string> sigma = a.symbols;
  std::set<std::string> seen(a.symbols.cbegin(), a.symbols.cend());
  for (const std::string& s : b.symbols)
    if (!seen.contains(s)) {
      seen.insert(s);
      sigma.push_back(s);
    }

  const std::set<std::string> sa = startSet(a, ga);
  const std::set<std::string> sb = startSet(b, gb);

  auto key = [](const std::set<std::string>& x, const std::set<std::string>& y) {
    return canon(x) + '#' + canon(y);
  };

  // The empty word itself may already distinguish them.
  if (acc(sa, accA) != acc(sb, accB)) {
    r.known = true;
    r.equal = false;
    r.acceptedByA = acc(sa, accA);
    return r;
  }

  std::set<std::string> visited{key(sa, sb)};
  std::queue<Node> q;
  q.push({sa, sb, {}});
  while (!q.empty()) {
    if (static_cast<int>(visited.size()) > kCap)
      return r;  // undecided: known stays false
    const Node n = q.front();
    q.pop();
    for (const std::string& sym : sigma) {
      const std::set<std::string> na = step(n.a, sym, ga);
      const std::set<std::string> nb = step(n.b, sym, gb);
      if (acc(na, accA) != acc(nb, accB)) {
        r.known = true;
        r.equal = false;
        r.counterexample = n.word;
        r.counterexample.push_back(sym);
        r.acceptedByA = acc(na, accA);
        return r;
      }
      const std::string k = key(na, nb);
      if (!visited.contains(k)) {
        visited.insert(k);
        std::vector<std::string> nw = n.word;
        nw.push_back(sym);
        q.push({na, nb, nw});
      }
    }
  }
  r.known = true;
  r.equal = true;
  return r;
}

}  // namespace fsmequiv
