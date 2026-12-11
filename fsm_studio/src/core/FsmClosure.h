#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmclosure.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmclosure.ixx is the source of truth: edit it and re-run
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
#include "FsmConvert.h"
#include "text/FsmText.h"

// Closure operations on regular languages, as pure std (QObject-free) transforms
// on the shared fsmdef model (mirrors FsmConvert / FsmMinimize, each in its own
// module so it is unit-testable). Every result is a DFA: the inputs are first
// determinised and completed (via the subset construction), then combined by a
// product / flip.
//
//   complement(a)          — L(¬A) = Σ* \ L(A)
//   combine(a, b, Union)        — L(A) ∪ L(B)
//   combine(a, b, Intersection) — L(A) ∩ L(B)
//   combine(a, b, Difference)   — L(A) \ L(B)
//
// The product/flip operations above all yield DFAs. The three regular-operation
// constructions below are the classic ε-NFA builds instead (reverse / star /
// concatenation) — they add ε-moves and stay NFAs, which is both the natural
// construction and the more instructive result; convert or minimize afterwards.
//
//   reverse(a)             — L = { wᴿ : w ∈ L(A) }
//   star(a)                — L = L(A)*
//   concat(a, b)           — L = L(A)·L(B)
//
// Binary operations work over the *union* of the two alphabets, so machines on
// different alphabets combine sensibly.
//
// Header-only (every free function is inline) so the generated twin (FsmClosure.h)
// can be #included by several Qt translation units.
namespace fsmclosure {

enum class BinOp { Union, Intersection, Difference };

// A deterministic, complete DFA indexed for O(1) moves: from -> sym -> to, plus
// its accepting set. Built from a subset-construction result (fsmconvert::toDfa),
// which is always complete over its alphabet (a missing move lands in the "∅"
// trap state, which self-loops).
struct Dfa {
  std::string initial;
  std::map<std::string, std::map<std::string, std::string>> next;  // from -> sym -> to
  std::set<std::string> accept;
  // Target of (from, sym), or "" when the pair has no move (QMap::value default).
  std::string to(const std::string& from, const std::string& sym) const {
    const auto fi = next.find(from);
    if (fi == next.end())
      return {};
    const auto si = fi->second.find(sym);
    if (si == fi->second.end())
      return {};
    return si->second;
  }
};

inline Dfa indexDfa(const fsmdef::FsmDefinition& d) {
  Dfa out;
  out.initial = d.initial;
  for (const std::string& s : d.accept)
    out.accept.insert(s);
  for (const fsmdef::Transition& t : d.tr)
    out.next[t.from][t.sym] = t.to;
  return out;
}

// The union of the two alphabets, a's order first then b's extras.
inline std::vector<std::string> unionAlphabet(const fsmdef::FsmDefinition& a,
                                              const fsmdef::FsmDefinition& b) {
  std::vector<std::string> sigma = a.symbols;
  std::set<std::string> seen(a.symbols.begin(), a.symbols.end());
  for (const std::string& s : b.symbols)
    if (!seen.contains(s)) {
      seen.insert(s);
      sigma.push_back(s);
    }
  return sigma;
}

// Determinise `a` over the *given* alphabet (so symbols it lacks route to the trap
// and the product stays complete over the union). Returns a complete DFA.
inline fsmdef::FsmDefinition determiniseOver(const fsmdef::FsmDefinition& a,
                                             const std::vector<std::string>& sigma) {
  fsmdef::FsmDefinition ext = a;
  ext.symbols = sigma;
  return fsmconvert::toDfa(ext);
}

// Add a transition to the result definition.
inline void addEdge(fsmdef::FsmDefinition& d, const std::string& from, const std::string& sym,
                    const std::string& to) {
  d.tr.push_back({from, sym, to});
}

// A state name built from `base` that is not already in `used` (append 1, 2, …).
inline std::string freshName(const std::set<std::string>& used, const std::string& base) {
  if (!used.contains(base))
    return base;
  for (int i = 1;; ++i) {
    const std::string n = base + std::to_string(i);
    if (!used.contains(n))
      return n;
  }
}

// Complement of `a`: determinise + complete, then swap accepting / non-accepting.
// The result is a complete DFA over a.symbols (it includes the trap state "∅" when
// `a` had missing moves — in the complement that trap is accepting).
inline fsmdef::FsmDefinition complement(const fsmdef::FsmDefinition& a) {
  // Determinise + complete (toDfa adds the "∅" trap when a move is missing), then
  // flip: the complement accepts exactly the words the DFA rejected.
  const fsmdef::FsmDefinition dfa = fsmconvert::toDfa(a);
  const std::set<std::string> wasAccept(dfa.accept.begin(), dfa.accept.end());

  fsmdef::FsmDefinition out;
  out.symbols = dfa.symbols;
  out.states = dfa.states;
  out.initial = dfa.initial;
  out.deterministic = true;
  out.tr = dfa.tr;
  for (const std::string& s : dfa.states)
    if (!wasAccept.contains(s))
      out.accept.push_back(s);
  return out;
}

// Product machine of `a` and `b` for the given binary operation, over the union of
// the two alphabets. Both inputs are determinised + completed first; each product
// state is a pair "sA·sB" of the two subset-DFA states. The result is a DFA.
inline fsmdef::FsmDefinition combine(const fsmdef::FsmDefinition& a, const fsmdef::FsmDefinition& b,
                                     BinOp op, fsmderiv::Derivation* deriv = nullptr) {
  const std::vector<std::string> sigma = unionAlphabet(a, b);
  const Dfa da = indexDfa(determiniseOver(a, sigma));
  const Dfa db = indexDfa(determiniseOver(b, sigma));

  auto accepts = [op](bool inA, bool inB) {
    switch (op) {
      case BinOp::Union:
        return inA || inB;
      case BinOp::Intersection:
        return inA && inB;
      case BinOp::Difference:
        return inA && !inB;
    }
    return false;
  };
  auto name = [](const std::string& sa, const std::string& sb) {
    return sa + "\xC2\xB7" + sb;  // "sA·sB"
  };

  fsmdef::FsmDefinition out;
  out.symbols = sigma;
  out.deterministic = true;

  struct Pair {
    std::string a, b;
  };
  const std::string start = name(da.initial, db.initial);
  out.initial = start;

  std::map<std::string, Pair> byName{{start, Pair{da.initial, db.initial}}};
  std::queue<Pair> work;
  work.push(Pair{da.initial, db.initial});

  auto markState = [&](const std::string& nm, const Pair& p) {
    if (fsmtext::contains(out.states, nm))
      return;
    out.states.push_back(nm);
    if (accepts(da.accept.contains(p.a), db.accept.contains(p.b)))
      out.accept.push_back(nm);
  };
  markState(start, Pair{da.initial, db.initial});

  while (!work.empty()) {
    const Pair cur = work.front();
    work.pop();
    const std::string curName = name(cur.a, cur.b);
    for (const std::string& sym : sigma) {
      const std::string ta = da.to(cur.a, sym);
      const std::string tb = db.to(cur.b, sym);
      const std::string tn = name(ta, tb);
      if (!byName.contains(tn)) {
        byName.insert({tn, Pair{ta, tb}});
        markState(tn, Pair{ta, tb});
        work.push(Pair{ta, tb});
      }
      addEdge(out, curName, sym, tn);
    }
  }

  if (deriv) {
    const std::string dot = "\xC2\xB7";
    auto tick = [](bool v) { return v ? std::string("\xE2\x9C\x93") : std::string("\xC2\xB7"); };
    const std::string opSym = op == BinOp::Union          ? std::string("\xE2\x88\xAA")
                              : op == BinOp::Intersection ? std::string("\xE2\x88\xA9")
                                                          : std::string("\xE2\x88\x96");
    const std::string rule = op == BinOp::Union ? std::string("**either** side accepts")
                             : op == BinOp::Intersection
                                 ? std::string("**both** sides accept")
                                 : std::string("**A accepts and B does not**");

    // Step 1 — the construction rule.
    fsmderiv::Step s1;
    s1.title = std::format("The product automaton  A {} B", opSym);
    s1.detail = std::format(
        "Both inputs are first **determinised and completed** over the shared alphabet, then run "
        "**in lockstep**. A product state `a{}b` means \"A is in `a` and B is in `b`\"; on each "
        "symbol both sides move together, so the product is again a DFA. The start pair is `{}`. "
        "A pair is **accepting** when {} \xE2\x80\x94 giving L(A {} B) = L(A) {} L(B).",
        dot, start, rule, opSym, opSym);
    deriv->push_back(s1);

    // Step 2 — the reachable pairs and which the result accepts.
    fsmderiv::Step s2;
    s2.title = "Reachable pairs";
    s2.columns = {std::format("pair  a{}b", dot), "A accepts", "B accepts", "in result?"};
    const int cap = 60;
    int shown = 0;
    std::vector<std::string> acceptClass;
    for (const std::string& nm : out.states) {
      const Pair p = byName.at(nm);
      const bool wa = da.accept.contains(p.a), wb = db.accept.contains(p.b);
      const bool acc = accepts(wa, wb);
      if (acc)
        acceptClass.push_back(nm);
      if (shown < cap) {
        s2.rows.push_back(
            {nm, tick(wa), tick(wb), acc ? std::string("\xE2\x9C\x93 accept") : std::string()});
        ++shown;
      }
    }
    s2.detail = (static_cast<int>(out.states.size()) > cap)
                    ? std::format("{} reachable pairs (showing the first {}); the **accept** pairs "
                                  "are the product's accepting states.",
                                  out.states.size(), cap)
                    : std::format("{} reachable pairs. The **accept** pairs (highlighted) are "
                                  "exactly the accepting states of the result.",
                                  out.states.size());
    if (!acceptClass.empty())
      s2.classes.push_back(acceptClass);  // tint every accepting pair
    deriv->push_back(s2);

    // Step 3 — summary.
    fsmderiv::Step s3;
    s3.title = "Result";
    s3.detail = acceptClass.empty()
                    ? std::format("No reachable pair is accepting, so L(A {} B) = \xE2\x88\x85 "
                                  "\xE2\x80\x94 the result accepts **nothing**. Run **Minimize** "
                                  "to collapse it to a single dead state.",
                                  opSym)
                    : std::format("The product has **{} states** ({} accepting); it is a DFA for "
                                  "L(A) {} L(B). Run **Minimize** for its canonical form.",
                                  out.states.size(), acceptClass.size(), opSym);
    deriv->push_back(s3);
  }

  return out;
}

// Symmetric-difference product A △ B: the product DFA on pair states "sA·sB" that
// accepts a word iff *exactly one* of A, B accepts it, so L = L(A) △ L(B).
struct ProductWitness {
  fsmdef::FsmDefinition def;             // the A △ B DFA (pair-named states)
  bool equivalent = true;                // no reachable accepting (witness) pair
  std::vector<std::string> word;         // shortest distinguishing word; empty ⇒ equivalent
  std::vector<std::string> pathStates;   // start → … → witness pair-states; empty ⇒ equivalent
  std::string witness;                   // the accepting pair reached ("" ⇒ equivalent)
};

inline ProductWitness symmetricDifference(const fsmdef::FsmDefinition& a,
                                          const fsmdef::FsmDefinition& b,
                                          fsmderiv::Derivation* deriv = nullptr) {
  const std::vector<std::string> sigma = unionAlphabet(a, b);
  const Dfa da = indexDfa(determiniseOver(a, sigma));
  const Dfa db = indexDfa(determiniseOver(b, sigma));

  auto name = [](const std::string& sa, const std::string& sb) {
    return sa + "\xC2\xB7" + sb;  // "sA·sB"
  };

  struct Pair {
    std::string a, b;
  };
  auto differs = [&](const Pair& p) {  // exactly one side accepts ⇒ a witness
    return da.accept.contains(p.a) != db.accept.contains(p.b);
  };

  ProductWitness res;
  fsmdef::FsmDefinition& out = res.def;
  out.symbols = sigma;
  out.deterministic = true;

  const Pair start{da.initial, db.initial};
  const std::string startName = name(start.a, start.b);
  out.initial = startName;

  std::map<std::string, Pair> byName{{startName, start}};
  std::map<std::string, std::string> parentOf;   // child pair-name -> parent pair-name
  std::map<std::string, std::string> parentSym;  // child pair-name -> symbol taken from the parent
  std::string witness;  // first accepting pair discovered (BFS ⇒ shortest word)
  std::queue<Pair> work;

  auto markState = [&](const std::string& nm, const Pair& p) {
    if (fsmtext::contains(out.states, nm))
      return;
    out.states.push_back(nm);
    if (differs(p)) {
      out.accept.push_back(nm);
      if (witness.empty())
        witness = nm;
    }
  };
  markState(startName, start);
  work.push(start);

  while (!work.empty()) {
    const Pair cur = work.front();
    work.pop();
    const std::string curName = name(cur.a, cur.b);
    for (const std::string& sym : sigma) {
      const std::string ta = da.to(cur.a, sym);
      const std::string tb = db.to(cur.b, sym);
      const std::string tn = name(ta, tb);
      if (!byName.contains(tn)) {
        byName.insert({tn, Pair{ta, tb}});
        parentOf.insert({tn, curName});
        parentSym.insert({tn, sym});
        markState(tn, Pair{ta, tb});
        work.push(Pair{ta, tb});
      }
      addEdge(out, curName, sym, tn);
    }
  }

  res.equivalent = witness.empty();
  res.witness = witness;
  if (!witness.empty()) {
    // Walk parent pointers start-ward, then reverse into start→witness order.
    std::string s = witness;
    while (true) {
      res.pathStates.insert(res.pathStates.begin(), s);
      if (!parentOf.contains(s))
        break;  // reached the start pair
      res.word.insert(res.word.begin(), parentSym.at(s));
      s = parentOf.at(s);
    }
  }

  if (deriv) {
    const std::string dot = "\xC2\xB7";
    auto tick = [](bool v) { return v ? std::string("\xE2\x9C\x93") : std::string("\xC2\xB7"); };

    // Step 1 — the construction rule.
    fsmderiv::Step s1;
    s1.title = "The product automaton  A \xE2\x96\xB3 B";
    s1.detail = std::format(
        "Run both machines **in lockstep**. A product state `a{}b` means \"A is in `a` and B "
        "is in `b`\"; on each symbol both sides move. The start pair is `{}`. A pair is "
        "**accepting** when *exactly one* side accepts \xE2\x80\x94 that is the point where the "
        "two machines **disagree**. So L(A \xE2\x96\xB3 B) = L(A) \xE2\x96\xB3 L(B), and the two "
        "machines are **equivalent precisely when no accepting pair is reachable**.",
        dot, startName);
    deriv->push_back(s1);

    // Step 2 — the reachable pairs and where they disagree.
    fsmderiv::Step s2;
    s2.title = "Reachable pairs";
    s2.columns = {std::format("pair  a{}b", dot), "A accepts", "B accepts", "disagree?"};
    const int cap = 60;
    int shown = 0;
    std::vector<std::string> witnessClass;
    for (const std::string& nm : out.states) {
      const Pair p = byName.at(nm);
      const bool wa = da.accept.contains(p.a), wb = db.accept.contains(p.b);
      if (wa != wb)
        witnessClass.push_back(nm);
      if (shown < cap) {
        s2.rows.push_back(
            {nm, tick(wa), tick(wb), (wa != wb) ? std::string("\xE2\x86\x90 witness") : std::string()});
        ++shown;
      }
    }
    s2.detail = (static_cast<int>(out.states.size()) > cap)
                    ? std::format("{} reachable pairs (showing the first {}). The pairs marked "
                                  "**witness** are where the machines disagree.",
                                  out.states.size(), cap)
                    : std::format("{} reachable pairs. Any pair marked **witness** is a word where "
                                  "the machines disagree.",
                                  out.states.size());
    if (!witnessClass.empty())
      s2.classes.push_back(witnessClass);  // tint every disagreeing pair
    deriv->push_back(s2);

    // Step 3 — the verdict.
    fsmderiv::Step s3;
    if (res.equivalent) {
      s3.title = "Verdict \xE2\x80\x94 equivalent";
      s3.detail =
          "**No accepting pair is reachable**, so L(A \xE2\x96\xB3 B) = \xE2\x88\x85: there is no "
          "word one machine accepts and the other rejects. **A and B are equivalent.**";
    } else {
      const std::string w = res.word.empty() ? std::string("\xCE\xB5") : fsmtext::join(res.word, " ");
      s3.title = "Verdict \xE2\x80\x94 not equivalent";
      s3.detail = std::format(
          "An accepting pair **`{}`** is reachable, so the product language is non-empty. "
          "The shortest word reaching it is **`{}`** \xE2\x80\x94 follow the highlighted path from "
          "the start pair. That word is accepted by exactly one of the two machines: it is a "
          "**distinguishing word**, so **A and B are not equivalent.**",
          witness, w);
      // Tint the path (class 0) and the witness pair (class 1); pulse the path edges.
      std::vector<std::string> pathOnly = res.pathStates;
      std::erase(pathOnly, witness);
      if (!pathOnly.empty())
        s3.classes.push_back(pathOnly);
      s3.classes.push_back({witness});
      for (std::size_t i = 1; i < res.pathStates.size(); ++i)
        s3.edges.push_back({res.pathStates[i - 1], res.word[i - 1], res.pathStates[i]});
    }
    deriv->push_back(s3);
  }

  return res;
}

// Language containment A ⊆ B: the product DFA on pair states "sA·sB" that accepts a
// word iff A accepts it *and* B does not — i.e. L = L(A) \ L(B).
struct Containment {
  fsmdef::FsmDefinition def;            // the A \ B product DFA (pair-named states)
  bool contained = true;                // L(A) ⊆ L(B): no reachable accepting (witness) pair
  std::vector<std::string> word;        // shortest counterexample; empty ⇒ contained
  std::vector<std::string> pathStates;  // start → … → witness pair-states; empty ⇒ contained
  std::string witness;                  // the accepting pair reached ("" ⇒ contained)
};

inline Containment containment(const fsmdef::FsmDefinition& a, const fsmdef::FsmDefinition& b,
                               fsmderiv::Derivation* deriv = nullptr) {
  const std::vector<std::string> sigma = unionAlphabet(a, b);
  const Dfa da = indexDfa(determiniseOver(a, sigma));
  const Dfa db = indexDfa(determiniseOver(b, sigma));

  auto name = [](const std::string& sa, const std::string& sb) {
    return sa + "\xC2\xB7" + sb;  // "sA·sB"
  };

  struct Pair {
    std::string a, b;
  };
  auto escapes = [&](const Pair& p) {  // A accepts but B does not ⇒ a counterexample
    return da.accept.contains(p.a) && !db.accept.contains(p.b);
  };

  Containment res;
  fsmdef::FsmDefinition& out = res.def;
  out.symbols = sigma;
  out.deterministic = true;

  const Pair start{da.initial, db.initial};
  const std::string startName = name(start.a, start.b);
  out.initial = startName;

  std::map<std::string, Pair> byName{{startName, start}};
  std::map<std::string, std::string> parentOf;   // child pair-name -> parent pair-name
  std::map<std::string, std::string> parentSym;  // child pair-name -> symbol taken from the parent
  std::string witness;  // first accepting pair discovered (BFS ⇒ shortest word)
  std::queue<Pair> work;

  auto markState = [&](const std::string& nm, const Pair& p) {
    if (fsmtext::contains(out.states, nm))
      return;
    out.states.push_back(nm);
    if (escapes(p)) {
      out.accept.push_back(nm);
      if (witness.empty())
        witness = nm;
    }
  };
  markState(startName, start);
  work.push(start);

  while (!work.empty()) {
    const Pair cur = work.front();
    work.pop();
    const std::string curName = name(cur.a, cur.b);
    for (const std::string& sym : sigma) {
      const std::string ta = da.to(cur.a, sym);
      const std::string tb = db.to(cur.b, sym);
      const std::string tn = name(ta, tb);
      if (!byName.contains(tn)) {
        byName.insert({tn, Pair{ta, tb}});
        parentOf.insert({tn, curName});
        parentSym.insert({tn, sym});
        markState(tn, Pair{ta, tb});
        work.push(Pair{ta, tb});
      }
      addEdge(out, curName, sym, tn);
    }
  }

  res.contained = witness.empty();
  res.witness = witness;
  if (!witness.empty()) {
    // Walk parent pointers start-ward, then reverse into start→witness order.
    std::string s = witness;
    while (true) {
      res.pathStates.insert(res.pathStates.begin(), s);
      if (!parentOf.contains(s))
        break;  // reached the start pair
      res.word.insert(res.word.begin(), parentSym.at(s));
      s = parentOf.at(s);
    }
  }

  if (deriv) {
    const std::string dot = "\xC2\xB7";
    auto tick = [](bool v) { return v ? std::string("\xE2\x9C\x93") : std::string("\xC2\xB7"); };

    // Step 1 — the construction rule.
    fsmderiv::Step s1;
    s1.title = "The product automaton  A \\ B";
    s1.detail = std::format(
        "Run both machines **in lockstep**. A product state `a{}b` means \"A is in `a` and B "
        "is in `b`\"; on each symbol both sides move. The start pair is `{}`. A pair is "
        "**accepting** when **A accepts but B does not** \xE2\x80\x94 a word that A takes but B "
        "refuses. So L(A \\ B) = L(A) \\ L(B), and **A \xE2\x8A\x86 B precisely when no such pair "
        "is reachable**.",
        dot, startName);
    deriv->push_back(s1);

    // Step 2 — the reachable pairs and where A escapes B.
    fsmderiv::Step s2;
    s2.title = "Reachable pairs";
    s2.columns = {std::format("pair  a{}b", dot), "A accepts", "B accepts", "A\xE2\x8A\x84" "B?"};
    const int cap = 60;
    int shown = 0;
    std::vector<std::string> witnessClass;
    for (const std::string& nm : out.states) {
      const Pair p = byName.at(nm);
      const bool wa = da.accept.contains(p.a), wb = db.accept.contains(p.b);
      if (wa && !wb)
        witnessClass.push_back(nm);
      if (shown < cap) {
        s2.rows.push_back({nm, tick(wa), tick(wb),
                           (wa && !wb) ? std::string("\xE2\x86\x90 witness") : std::string()});
        ++shown;
      }
    }
    s2.detail = (static_cast<int>(out.states.size()) > cap)
                    ? std::format("{} reachable pairs (showing the first {}). A pair marked "
                                  "**witness** is a word A accepts but B rejects.",
                                  out.states.size(), cap)
                    : std::format("{} reachable pairs. Any pair marked **witness** is a word A "
                                  "accepts but B rejects.",
                                  out.states.size());
    if (!witnessClass.empty())
      s2.classes.push_back(witnessClass);  // tint every escaping pair
    deriv->push_back(s2);

    // Step 3 — the verdict.
    fsmderiv::Step s3;
    if (res.contained) {
      s3.title = "Verdict \xE2\x80\x94 A \xE2\x8A\x86 B";
      s3.detail =
          "**No accepting pair is reachable**, so L(A \\ B) = \xE2\x88\x85: there is no word A "
          "accepts that B rejects. **Every word of A is also a word of B \xE2\x80\x94 A "
          "\xE2\x8A\x86 B.**";
    } else {
      const std::string w = res.word.empty() ? std::string("\xCE\xB5") : fsmtext::join(res.word, " ");
      s3.title = "Verdict \xE2\x80\x94 A \xE2\x8A\x84 B";
      s3.detail = std::format(
          "An accepting pair **`{}`** is reachable, so the product language is non-empty. "
          "The shortest word reaching it is **`{}`** \xE2\x80\x94 follow the highlighted path from "
          "the start pair. That word is **accepted by A but rejected by B**: it is a "
          "**counterexample**, so **A \xE2\x8A\x84 B.**",
          witness, w);
      // Tint the path (class 0) and the witness pair (class 1); pulse the path edges.
      std::vector<std::string> pathOnly = res.pathStates;
      std::erase(pathOnly, witness);
      if (!pathOnly.empty())
        s3.classes.push_back(pathOnly);
      s3.classes.push_back({witness});
      for (std::size_t i = 1; i < res.pathStates.size(); ++i)
        s3.edges.push_back({res.pathStates[i - 1], res.word[i - 1], res.pathStates[i]});
    }
    deriv->push_back(s3);
  }

  return res;
}

// Reverse of `a`: accepts exactly the reverses of a's words. Every edge is flipped,
// a's old initial state becomes the sole accepting state, and a fresh start state
// gets an ε-move to each of a's old accepting states. An ε-NFA over a.symbols.
inline fsmdef::FsmDefinition reverse(const fsmdef::FsmDefinition& a) {
  fsmdef::FsmDefinition out;
  out.symbols = a.symbols;
  out.deterministic = false;  // the ε-moves + flipped edges make this an NFA
  out.states = a.states;

  const std::set<std::string> used(a.states.begin(), a.states.end());
  const std::string s0 = freshName(used, "\xE2\x86\xA9start");  // "↩start"
  out.states.push_back(s0);
  out.initial = s0;

  // a's old initial becomes the only accepting state.
  if (!a.initial.empty() && fsmtext::contains(a.states, a.initial))
    out.accept.push_back(a.initial);

  // Flip every edge: from —sym→ to  becomes  to —sym→ from (ε flips to ε).
  for (const fsmdef::Transition& t : a.tr)
    addEdge(out, t.to, t.sym, t.from);

  // The new start reaches each old accepting state by ε, so a reversed run can
  // begin at any state that used to accept.
  for (const std::string& f : a.accept)
    addEdge(out, s0, fsmdef::kEpsilon, f);

  return out;
}

// Kleene star of `a`: L(a)*. A fresh accepting start state q* (so ε is accepted)
// with an ε-move to a's initial, and an ε-move from each of a's accepting states
// back to q* so words can repeat. An ε-NFA over a.symbols.
inline fsmdef::FsmDefinition star(const fsmdef::FsmDefinition& a) {
  fsmdef::FsmDefinition out;
  out.symbols = a.symbols;
  out.deterministic = false;
  out.states = a.states;

  const std::set<std::string> used(a.states.begin(), a.states.end());
  const std::string qs = freshName(used, "\xE2\x9C\xB6start");  // "✶start"
  out.states.push_back(qs);
  out.initial = qs;
  out.accept.push_back(qs);  // q* is accepting ⇒ ε ∈ L*

  for (const std::string& f : a.accept)  // keep a's accepting states accepting
    out.accept.push_back(f);

  // Copy a's edges unchanged.
  for (const fsmdef::Transition& t : a.tr)
    addEdge(out, t.from, t.sym, t.to);

  // q* ─ε→ a.initial starts a run; each old accept ─ε→ q* lets the word repeat.
  if (!a.initial.empty() && fsmtext::contains(a.states, a.initial))
    addEdge(out, qs, fsmdef::kEpsilon, a.initial);
  for (const std::string& f : a.accept)
    addEdge(out, f, fsmdef::kEpsilon, qs);

  return out;
}

// Concatenation `a`·`b`: { uv : u ∈ L(A), v ∈ L(B) }. A's and B's states are kept
// disjoint (prefixed "A·" / "B·"); each of A's accepting states gets an ε-move to
// B's initial, and B's accepting states become the result's. An ε-NFA over the
// union of the two alphabets.
inline fsmdef::FsmDefinition concat(const fsmdef::FsmDefinition& a, const fsmdef::FsmDefinition& b) {
  fsmdef::FsmDefinition out;
  out.symbols = unionAlphabet(a, b);
  out.deterministic = false;

  // Keep the two machines' states disjoint by prefixing.
  auto ap = [](const std::string& s) { return std::string("A\xC2\xB7") + s; };
  auto bp = [](const std::string& s) { return std::string("B\xC2\xB7") + s; };

  for (const std::string& s : a.states)
    out.states.push_back(ap(s));
  for (const std::string& s : b.states)
    out.states.push_back(bp(s));

  out.initial = a.initial.empty() ? std::string() : ap(a.initial);

  for (const fsmdef::Transition& t : a.tr)
    addEdge(out, ap(t.from), t.sym, ap(t.to));
  for (const fsmdef::Transition& t : b.tr)
    addEdge(out, bp(t.from), t.sym, bp(t.to));

  // Hand off from A to B: every A-accept ─ε→ B's initial.
  if (!b.initial.empty() && fsmtext::contains(b.states, b.initial))
    for (const std::string& f : a.accept)
      addEdge(out, ap(f), fsmdef::kEpsilon, bp(b.initial));

  // The concatenation accepts exactly when B accepts.
  for (const std::string& f : b.accept)
    out.accept.push_back(bp(f));

  return out;
}

}  // namespace fsmclosure
