#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmtransduce.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmtransduce.ixx is the source of truth: edit it and re-run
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
#include <map>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "FsmDefinition.h"
#include "Derivation.h"
#include "text/FsmText.h"

// Finite-state *transducers* — machines that emit output as they read input —
// layered additively over the shared fsmdef model. The state/transition structure
// is an ordinary fsmdef::FsmDefinition; the OUTPUT is held separately here, so the
// acceptor core (parser, serialization, run engine) is untouched.
//
//   • Moore machine: output is attached to each STATE. Reading a word of length n
//     emits n+1 symbols — the start state's output, then one per state entered.
//   • Mealy machine: output is attached to each TRANSITION. Reading a word of
//     length n emits n symbols — one per step.
//
// Pure std (no Qt, no QObject), unit-testable (mirrors the other fsm* transforms).
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmTransduce.h) can be #included by several Qt translation units.
namespace fsmtransduce {

enum class Kind { Moore, Mealy };

// Output annotations for a machine. `moore` maps state -> output symbol; `mealy`
// maps from-state -> input symbol -> output symbol. An empty output means λ.
struct Outputs {
  std::map<std::string, std::string> moore;
  std::map<std::string, std::map<std::string, std::string>> mealy;
};

// The result of simulating a transducer on an input word.
struct Trace {
  bool ok = false;                     // a deterministic path existed for the whole word
  std::vector<std::string> states;     // states visited, start first (length = steps + 1)
  std::vector<std::string> inputs;     // input symbols consumed
  std::vector<std::string> outputs;    // emitted outputs (Moore: states.size(); Mealy: inputs.size())
  std::string output;                  // outputs joined (λ shown as empty), space-separated
};

// Moore → Mealy returns only the new outputs (states are unchanged).
// Mealy → Moore / minimize / compose return a new machine plus its outputs.
struct MooreResult {
  fsmdef::FsmDefinition def;
  Outputs out;
};

struct MinResult {
  fsmdef::FsmDefinition def;
  Outputs out;
};

struct EquivResult {
  bool known = true;                          // decided within the search cap (always true in practice)
  bool equal = false;                         // same output function (valid only when `known`)
  std::vector<std::string> counterexample;    // shortest input word whose outputs differ (empty = λ)
  std::string outA;                           // the output A emits on the counterexample
  std::string outB;                           // the output B emits on the counterexample
  std::string reason;                         // short human-readable cause of the difference
};

struct ComposeResult {
  fsmdef::FsmDefinition def;   // Mealy machine over `first`'s input alphabet
  Outputs out;                 // its Mealy outputs (emitting `second`'s alphabet)
  bool ok = false;             // both inputs had a valid start state
};

// --- small lookup helpers (QMap::value default-on-miss ⇒ find + end-check) ---

// Moore output of state `s`, or "" when it carries none.
inline std::string mooreOut(const Outputs& o, const std::string& s) {
  const auto it = o.moore.find(s);
  return it == o.moore.end() ? std::string() : it->second;
}

// Mealy output on (state, sym), or "" when undefined.
inline std::string mealyOut(const Outputs& o, const std::string& s, const std::string& sym) {
  const auto it = o.mealy.find(s);
  if (it == o.mealy.end())
    return {};
  const auto jt = it->second.find(sym);
  return jt == it->second.end() ? std::string() : jt->second;
}

using DeltaTable = std::map<std::string, std::map<std::string, std::string>>;

// True iff δ(s, sym) is defined.
inline bool deltaHas(const DeltaTable& d, const std::string& s, const std::string& sym) {
  const auto it = d.find(s);
  return it != d.end() && it->second.contains(sym);
}

// δ(s, sym), or "" when undefined.
inline std::string deltaGet(const DeltaTable& d, const std::string& s, const std::string& sym) {
  const auto it = d.find(s);
  if (it == d.end())
    return {};
  const auto jt = it->second.find(sym);
  return jt == it->second.end() ? std::string() : jt->second;
}

// Class index of `s`, or `dflt` when absent (QHash::value default-on-miss).
inline int clsOf(const std::unordered_map<std::string, int>& m, const std::string& s, int dflt = 0) {
  const auto it = m.find(s);
  return it == m.end() ? dflt : it->second;
}

// Value for key `k`, or "" when absent (QHash::value default-on-miss).
inline std::string mapGet(const std::unordered_map<std::string, std::string>& m,
                          const std::string& k) {
  const auto it = m.find(k);
  return it == m.end() ? std::string() : it->second;
}

// First transition out of `from` on `sym` (transducers are deterministic; if the
// structure happens to list several, the first wins). Returns "" when undefined.
inline std::string moveTo(const fsmdef::FsmDefinition& def, const std::string& from,
                          const std::string& sym) {
  for (const fsmdef::Transition& t : def.tr)
    if (t.from == from && t.sym == sym)
      return t.to;
  return {};
}

// "q/x" — the Moore copy of `state` whose output is `x` (λ shown as "λ").
inline std::string pairName(const std::string& state, const std::string& out) {
  return state + "/" + (out.empty() ? std::string("\xCE\xBB") : out);
}

// Canonical name for a merged class: members sorted, "{a|b}" for several, the bare
// name for one. (Transducer minimization invents no trap, so classes are never
// empty.)
inline std::string classNameOf(const std::vector<std::string>& members) {
  std::vector<std::string> m = members;
  std::sort(m.begin(), m.end());
  if (m.size() == 1)
    return m.front();
  return "{" + fsmtext::join(m, "|") + "}";
}

// The output "signature" a state carries into the initial partition: its Moore
// state-output, or (Mealy) its output on every symbol. States only start together
// when these agree — the transducer analogue of the accepting/non-accepting split.
inline std::string outputSignature(const Outputs& outs, Kind kind, const std::string& s,
                                   const std::vector<std::string>& sigma) {
  if (kind == Kind::Moore)
    return std::string("M\x1f") + mooreOut(outs, s);
  std::vector<std::string> parts;
  for (const std::string& sym : sigma)
    parts.push_back(mealyOut(outs, s, sym));
  return std::string("E\x1f") + fsmtext::join(parts, "\x1f");
}

// Simulate `kind` on `word`, walking deterministically from the initial state
// (the first matching transition is taken). Stops early with ok=false if a move is
// undefined.
inline Trace run(const fsmdef::FsmDefinition& def, const Outputs& out, Kind kind,
                 const std::vector<std::string>& word) {
  Trace tr;
  if (def.initial.empty() || !fsmtext::contains(def.states, def.initial))
    return tr;  // no valid start ⇒ ok stays false

  std::string cur = def.initial;
  tr.states.push_back(cur);
  if (kind == Kind::Moore)
    tr.outputs.push_back(mooreOut(out, cur));

  for (const std::string& sym : word) {
    const std::string to = moveTo(def, cur, sym);
    if (to.empty()) {  // undefined move: stop, report partial path
      tr.output = fsmtext::join(tr.outputs, " ");
      return tr;
    }
    tr.inputs.push_back(sym);
    if (kind == Kind::Mealy)
      tr.outputs.push_back(mealyOut(out, cur, sym));
    cur = to;
    tr.states.push_back(cur);
    if (kind == Kind::Moore)
      tr.outputs.push_back(mooreOut(out, cur));
  }
  tr.ok = true;
  tr.output = fsmtext::join(tr.outputs, " ");
  return tr;
}

// Moore → Mealy (same states): a transition's output becomes the output of the
// state it leads to. The start state's Moore output is dropped (Mealy has no
// pre-input emission). Equivalent for every non-empty input.
inline Outputs mooreToMealy(const fsmdef::FsmDefinition& def, const Outputs& moore) {
  Outputs out;
  // A transition's Mealy output = the Moore output of its destination state.
  for (const fsmdef::Transition& t : def.tr)
    out.mealy[t.from][t.sym] = mooreOut(moore, t.to);
  return out;
}

// Mealy → Moore. States may SPLIT: a state is duplicated once per distinct output
// symbol on edges entering it, and that symbol becomes the copy's Moore output.
// Returns the new machine plus its Moore outputs. The start copy emits λ, so the
// Moore output is λ followed by exactly the Mealy output.
inline MooreResult mealyToMoore(const fsmdef::FsmDefinition& def, const Outputs& mealy) {
  MooreResult res;
  fsmdef::FsmDefinition& m = res.def;
  m.symbols = def.symbols;

  // Distinct incoming output symbols per state (what label a copy must carry).
  std::map<std::string, std::set<std::string>> incoming;
  for (const std::string& s : def.states)
    incoming[s];  // ensure present (a state with no in-edges still needs a copy)
  for (const fsmdef::Transition& t : def.tr)
    incoming[t.to].insert(mealyOut(mealy, t.from, t.sym));

  // The start copy emits λ (no pre-input output); make sure it exists.
  const std::string start = def.initial;
  incoming[start].insert(std::string());  // λ copy for the initial state

  std::set<std::string> accept(def.accept.cbegin(), def.accept.cend());

  auto addCopy = [&](const std::string& state, const std::string& outSym) {
    const std::string name = pairName(state, outSym);
    if (!fsmtext::contains(m.states, name)) {
      m.states.push_back(name);
      res.out.moore[name] = outSym;
      if (accept.contains(state))
        m.accept.push_back(name);
    }
    return name;
  };

  // Create every copy.
  for (auto it = incoming.cbegin(); it != incoming.cend(); ++it)
    for (const std::string& o : it->second)
      addCopy(it->first, o);

  m.initial = pairName(start, std::string());
  m.deterministic = def.deterministic;

  // Wire transitions: from each copy (state, *), on `a`, go to (δ(state,a), out).
  for (const std::string& copy : m.states) {
    const std::size_t slash = copy.rfind('/');
    const std::string state = copy.substr(0, slash);
    for (const std::string& sym : def.symbols) {
      const std::string to = moveTo(def, state, sym);
      if (to.empty())
        continue;
      const std::string outSym = mealyOut(mealy, state, sym);
      const std::string toCopy = pairName(to, outSym);
      m.tr.push_back({copy, sym, toCopy});
    }
  }
  return res;
}

// Minimize a transducer: merge states that compute the same output function from
// here on, giving the smallest machine that maps every input word to the same
// output. Pure partition refinement, the transducer analogue of DFA minimization
// (FsmMinimize) — the difference is the *initial* split, which groups states by
// their OUTPUT rather than by acceptance:
//   • Moore: states with the same state-output start together.
//   • Mealy: states with the same output on every input symbol start together.
// Both then refine by the class each state reaches per symbol until stable.
// Unreachable states are dropped. A move left undefined stays undefined (no trap
// is invented — a partial transducer stays partial), and two states that differ
// in which moves are defined are kept apart. Merged classes are named "{a|b}"
// (sorted, '|'-joined, comma-free so they survive the CSV form fields); a class of
// one keeps its original name. Acceptance (if the structure carries any) is
// preserved per class but never used to distinguish states.
//
// Returns the minimized structure and its outputs (keyed by the new class names).
// When `trace` is non-null it is filled with the derivation (remove-unreachable,
// the initial output-split, one step per refinement round, a final stable round)
// so the Steps panel can narrate it and tint the canvas by class.
inline MinResult minimize(const fsmdef::FsmDefinition& def, const Outputs& outs, Kind kind,
                          fsmderiv::Derivation* trace = nullptr) {
  MinResult res;
  // Degenerate input (no valid start) ⇒ nothing to merge.
  if (def.states.empty() || def.initial.empty() || !fsmtext::contains(def.states, def.initial)) {
    res.def = def;
    res.out = outs;
    res.def.deterministic = true;
    return res;
  }

  const std::vector<std::string>& sigma = def.symbols;
  const std::string kindName = (kind == Kind::Moore) ? "Moore" : "Mealy";

  // δ table (first target wins; transducers are deterministic).
  DeltaTable delta;
  for (const fsmdef::Transition& t : def.tr)
    if (!delta[t.from].contains(t.sym))
      delta[t.from][t.sym] = t.to;

  // --- reachable states (BFS from the initial state), in declared order ---
  std::set<std::string> reachable;
  {
    std::queue<std::string> q;
    q.push(def.initial);
    reachable.insert(def.initial);
    while (!q.empty()) {
      const std::string s = q.front();
      q.pop();
      const auto it = delta.find(s);
      if (it == delta.end())
        continue;
      for (const auto& [sym, to] : it->second)
        if (!reachable.contains(to)) {
          reachable.insert(to);
          q.push(to);
        }
    }
  }
  std::vector<std::string> working;
  for (const std::string& s : def.states)
    if (reachable.contains(s))
      working.push_back(s);

  if (trace) {
    std::vector<std::string> unreachable;
    for (const std::string& s : def.states)
      if (!reachable.contains(s))
        unreachable.push_back(s);
    fsmderiv::Step st;
    st.title = "Remove unreachable states";
    st.detail = unreachable.empty()
        ? std::format("Every state is reachable from **{}** \xE2\x80\x94 nothing to drop.",
                      def.initial)
        : std::format("States unreachable from **{}** can never be visited, so they "
                      "are dropped first: **{}**.",
                      def.initial, fsmtext::join(unreachable, ", "));
    st.columns = {"Reachable state"};
    for (const std::string& s : working)
      st.rows.push_back({s});
    st.classes.push_back(working);
    trace->push_back(st);
  }

  // --- initial partition: group by output (Moore: state output; Mealy: output
  //     on every symbol). This replaces DFA minimization's accepting split. ---
  std::unordered_map<std::string, int> cls;
  std::vector<std::vector<std::string>> classes;
  {
    std::map<std::string, int> sigIdx;
    for (const std::string& s : working) {
      const std::string sig = outputSignature(outs, kind, s, sigma);
      int idx;
      const auto it = sigIdx.find(sig);
      if (it != sigIdx.end()) {
        idx = it->second;
        classes[idx].push_back(s);
      } else {
        idx = static_cast<int>(classes.size());
        sigIdx.insert({sig, idx});
        classes.push_back({s});
      }
      cls[s] = idx;
    }
  }

  if (trace) {
    fsmderiv::Step st;
    st.title = "Initial partition: group by output";
    st.detail =
        (kind == Kind::Moore)
        ? std::string("Two states can only be equivalent if they emit the same output, "
                      "so start by grouping the states by their **Moore output**.")
        : std::string("Two states can only be equivalent if they emit the same output on "
                      "every input, so start by grouping the states by their **Mealy "
                      "output vector** (the output on each symbol).");
    for (const std::string& s : working) {
      std::string o;
      if (kind == Kind::Moore) {
        o = mooreOut(outs, s);
        if (o.empty())
          o = "\xCE\xBB";
      } else {
        std::vector<std::string> parts;
        for (const std::string& sym : sigma) {
          const std::string ov = mealyOut(outs, s, sym);
          parts.push_back(std::format("{}:{}", sym, ov.empty() ? std::string("\xCE\xBB") : ov));
        }
        o = fsmtext::join(parts, "  ");
      }
      st.rows.push_back({s, o, std::to_string(clsOf(cls, s))});
    }
    st.classes = classes;
    trace->push_back(st);
  }

  // --- refine: split any class whose members reach different classes (or differ
  //     in which moves are defined) on some symbol, until stable ---
  int round = 0;
  bool split = true;
  while (split) {
    ++round;
    std::unordered_map<std::string, int> next;
    std::vector<std::vector<std::string>> nextClasses;
    std::map<std::string, int> sigIdx;
    std::vector<std::vector<std::string>> rows;
    for (const std::string& s : working) {
      std::vector<std::string> sigParts{std::to_string(clsOf(cls, s))};
      std::vector<std::string> targetCols;
      for (const std::string& sym : sigma) {
        const bool has = deltaHas(delta, s, sym);
        const int tc = has ? clsOf(cls, deltaGet(delta, s, sym), -1) : -1;
        sigParts.push_back(std::to_string(tc));
        targetCols.push_back(has ? std::to_string(tc) : std::string("\xE2\x80\x94"));
      }
      const std::string sig = fsmtext::join(sigParts, ",");
      int idx;
      const auto it = sigIdx.find(sig);
      if (it != sigIdx.end()) {
        idx = it->second;
        nextClasses[idx].push_back(s);
      } else {
        idx = static_cast<int>(nextClasses.size());
        sigIdx.insert({sig, idx});
        nextClasses.push_back({s});
      }
      next[s] = idx;
      if (trace) {
        std::vector<std::string> row{s, std::to_string(clsOf(cls, s))};
        row.insert(row.end(), targetCols.begin(), targetCols.end());
        row.push_back(std::to_string(idx));
        rows.push_back(row);
      }
    }
    split = nextClasses.size() != classes.size();
    cls = next;
    classes = nextClasses;

    if (trace) {
      fsmderiv::Step st;
      st.title = std::format("Refinement round {}", round);
      st.detail = split
          ? std::string("Split any class whose states reach different classes on some "
                        "symbol: two states stay together only if, for **every** "
                        "symbol, they move into the same class (and both have the move).")
          : std::format("No class splits this round \xE2\x80\x94 the partition is stable, so "
                        "refinement stops. Each class becomes one state of the minimal "
                        "{} transducer.", kindName);
      std::vector<std::string> cols{"State", "Class"};
      for (const std::string& sym : sigma)
        cols.push_back(std::format("\xCE\xB4(\xC2\xB7, {})", sym));
      cols.push_back("New class");
      st.columns = cols;
      st.rows = rows;
      st.classes = classes;
      trace->push_back(st);
    }
  }

  // --- rebuild: one state per class, outputs + transitions from a representative ---
  std::unordered_map<std::string, std::string> nameOf;
  std::vector<std::string> classNames;
  classNames.reserve(classes.size());
  for (const std::vector<std::string>& c : classes) {
    const std::string nm = classNameOf(c);
    classNames.push_back(nm);
    for (const std::string& s : c)
      nameOf.insert({s, nm});
  }

  fsmdef::FsmDefinition& m = res.def;
  m.symbols = def.symbols;
  m.deterministic = true;
  m.initial = mapGet(nameOf, def.initial);

  const std::set<std::string> accept(def.accept.cbegin(), def.accept.cend());
  std::set<std::string> emitted;
  std::set<std::string> acceptedOut;
  for (std::size_t i = 0; i < classes.size(); ++i) {
    const std::string nm = classNames[i];
    const std::string rep = classes[i].front();
    if (!emitted.contains(nm)) {
      m.states.push_back(nm);
      emitted.insert(nm);
      if (kind == Kind::Moore) {
        res.out.moore[nm] = mooreOut(outs, rep);
      } else {
        for (const std::string& sym : sigma)
          if (deltaHas(delta, rep, sym))
            res.out.mealy[nm][sym] = mealyOut(outs, rep, sym);
      }
    }
    for (const std::string& s : classes[i])
      if (accept.contains(s) && !acceptedOut.contains(nm)) {
        m.accept.push_back(nm);
        acceptedOut.insert(nm);
      }
  }

  std::set<std::string> seenEdge;
  for (std::size_t i = 0; i < classes.size(); ++i) {
    const std::string from = classNames[i];
    const std::string rep = classes[i].front();
    for (const std::string& sym : sigma) {
      if (!deltaHas(delta, rep, sym))
        continue;  // partial stays partial
      const std::string target = mapGet(nameOf, deltaGet(delta, rep, sym));
      const std::string key = from + "\x1f" + sym;
      if (seenEdge.contains(key))
        continue;
      seenEdge.insert(key);
      m.tr.push_back(fsmdef::Transition{from, sym, target});
    }
  }

  return res;
}

// Decide whether two transducers compute the *same input→output function*: for
// every input word they emit the same output (and get stuck on the same words).
// A breadth-first walk over the product of the two (deterministic) machines; when
// they differ it yields a SHORTEST input word on which the outputs diverge, with
// the full output each machine emits on that word. Comparison is over the union of
// the two alphabets — a move defined in one machine but not the other is itself a
// divergence. Both machines are read as the same `kind`.
inline EquivResult equivalent(const fsmdef::FsmDefinition& a, const Outputs& oa,
                              const fsmdef::FsmDefinition& b, const Outputs& ob, Kind kind,
                              fsmderiv::Derivation* trace = nullptr) {
  // Deterministic product: at most |A|·|B| state pairs, so this never blows up;
  // the cap is pure defence.
  constexpr int kCap = 200000;
  constexpr int kRowCap = 300;  // keep the narration table readable

  EquivResult r;
  const std::string o0 = "\xCE\xBB";  // shown for an empty output symbol

  // The rows of the "walk the product" table, accumulated as the BFS runs.
  std::vector<std::vector<std::string>> rows;
  auto pairName = [](const std::string& x, const std::string& y) {
    return x + "\xC2\xB7" + y;
  };
  auto addRow = [&](const std::string& from, const std::string& in, const std::string& emitA,
                    const std::string& emitB, const std::string& to, const std::string& agree) {
    if (trace && static_cast<int>(rows.size()) < kRowCap)
      rows.push_back({from, in, emitA, emitB, to, agree});
  };

  // Append the narration (the walk so far + the verdict) just before returning.
  auto pushTrace = [&]() {
    if (!trace)
      return;
    fsmderiv::Step walk;
    walk.title = "Walk the product";
    walk.detail = std::format(
        "Pair the two start states, then from each pair follow **both** machines on the same "
        "input and compare what they emit. A {} difference, or one machine getting stuck where "
        "the other moves on, means they are **not** equivalent \xE2\x80\x94 and the word that reaches it "
        "is a shortest distinguishing input.",
        kind == Kind::Moore ? "state-output" : "transition-output");
    walk.columns = {"From pair", "Input", "A emits", "B emits", "To pair", "Agree?"};
    walk.rows = rows;
    trace->push_back(walk);

    fsmderiv::Step verdict;
    verdict.title = "Verdict";
    if (!r.known) {
      verdict.detail = "The product grew past the search cap, so this is undecided.";
    } else if (r.equal) {
      verdict.detail = "Every reachable pair agreed, so the two transducers "
                       "compute the **same output function** \xE2\x80\x94 they are "
                       "equivalent.";
    } else {
      const std::string w = r.counterexample.empty() ? o0 : fsmtext::join(r.counterexample, " ");
      verdict.detail = std::format("They differ: {}. On the input **{}** one emits "
                                   "`{}` and the other `{}`.",
                                   r.reason, w,
                                   r.outA.empty() ? o0 : r.outA,
                                   r.outB.empty() ? o0 : r.outB);
    }
    trace->push_back(verdict);
  };

  // Fill in the full emitted outputs for a reported counterexample word.
  auto report = [&](const std::vector<std::string>& word, const std::string& reason) {
    r.known = true;
    r.equal = false;
    r.counterexample = word;
    r.reason = reason;
    r.outA = run(a, oa, kind, word).output;
    r.outB = run(b, ob, kind, word).output;
  };

  const bool aOk = !a.initial.empty() && fsmtext::contains(a.states, a.initial);
  const bool bOk = !b.initial.empty() && fsmtext::contains(b.states, b.initial);
  if (!aOk || !bOk) {
    // No valid start on one side ⇒ only equal if neither can run at all.
    r.known = true;
    r.equal = (aOk == bOk);
    if (!r.equal)
      report({}, "one machine has no valid start state");
    pushTrace();
    return r;
  }

  // Union alphabet: a's order first, then b's extras.
  std::vector<std::string> sigma = a.symbols;
  {
    std::set<std::string> seen(a.symbols.cbegin(), a.symbols.cend());
    for (const std::string& s : b.symbols)
      if (!seen.contains(s)) {
        seen.insert(s);
        sigma.push_back(s);
      }
  }

  const std::string start = pairName(a.initial, b.initial);

  // Moore emits the start state's output before any input — λ may already differ.
  if (kind == Kind::Moore) {
    const std::string sa = mooreOut(oa, a.initial);
    const std::string sb = mooreOut(ob, b.initial);
    addRow("\xE2\x80\x94", o0, sa.empty() ? o0 : sa, sb.empty() ? o0 : sb, start,
           sa == sb ? "\xE2\x9C\x93" : "\xE2\x9C\x97");
    if (sa != sb) {
      report({}, "they emit different output before any input");
      pushTrace();
      return r;
    }
  }

  struct Node {
    std::string a;
    std::string b;
    std::vector<std::string> word;
  };
  std::set<std::string> visited{a.initial + "\x1f" + b.initial};
  std::queue<Node> q;
  q.push({a.initial, b.initial, {}});
  while (!q.empty()) {
    if (static_cast<int>(visited.size()) > kCap) {
      r.known = false;  // undecided within the cap (unreachable for finite machines)
      pushTrace();
      return r;
    }
    const Node n = q.front();
    q.pop();
    for (const std::string& sym : sigma) {
      const std::string ta = moveTo(a, n.a, sym);
      const std::string tb = moveTo(b, n.b, sym);
      const bool hasA = !ta.empty();
      const bool hasB = !tb.empty();
      std::vector<std::string> word = n.word;
      word.push_back(sym);

      if (hasA != hasB) {
        addRow(pairName(n.a, n.b), sym, hasA ? "(moves)" : "(stuck)",
               hasB ? "(moves)" : "(stuck)", "\xE2\x80\x94", "\xE2\x9C\x97");
        report(word, "one machine gets stuck on this input while the "
                     "other keeps going");
        pushTrace();
        return r;
      }
      if (!hasA)
        continue;  // both undefined here: this input is out of both domains

      // What each side emits on this step (Mealy: the transition output;
      // Moore: the output of the state it enters).
      const std::string emitA = (kind == Kind::Mealy) ? mealyOut(oa, n.a, sym) : mooreOut(oa, ta);
      const std::string emitB = (kind == Kind::Mealy) ? mealyOut(ob, n.b, sym) : mooreOut(ob, tb);
      const bool agree = emitA == emitB;
      addRow(pairName(n.a, n.b), sym, emitA.empty() ? o0 : emitA,
             emitB.empty() ? o0 : emitB, pairName(ta, tb),
             agree ? "\xE2\x9C\x93" : "\xE2\x9C\x97");
      if (!agree) {
        report(word, "they emit different output on this input");
        pushTrace();
        return r;
      }

      const std::string k = ta + "\x1f" + tb;
      if (!visited.contains(k)) {
        visited.insert(k);
        q.push({ta, tb, word});
      }
    }
  }

  r.known = true;
  r.equal = true;
  pushTrace();
  return r;
}

// Compose two Mealy transducers into their *cascade* T = second ∘ first: read the
// input with `first`, feed each symbol it emits into `second`, and emit what
// `second` produces. The result is a Mealy transducer over `first`'s input
// alphabet whose output is `second`'s output alphabet — so composition turns an
// A→B map and a B→C map into a single A→C map.
//
// Product construction over reachable state pairs (named "f·s"): from (f, s) on
// input a, `first` emits b and moves to f′; `second` then consumes b (emitting c
// and moving to s′) and the composed machine takes (f, s) --a/c--> (f′, s′). A λ
// (empty) output from `first` feeds `second` nothing — `second` stays put and the
// composed step emits λ. If `second` has no move for the symbol `first` hands it,
// that composed move is left undefined (the cascade is stuck there). Inputs are
// read as Mealy (convert a Moore machine first).
inline ComposeResult composeMealy(const fsmdef::FsmDefinition& first, const Outputs& firstOut,
                                  const fsmdef::FsmDefinition& second, const Outputs& secondOut,
                                  fsmderiv::Derivation* trace = nullptr) {
  constexpr int kRowCap = 300;  // keep the narration table readable
  const std::string o0 = "\xCE\xBB";

  ComposeResult res;
  const bool fOk = !first.initial.empty() && fsmtext::contains(first.states, first.initial);
  const bool sOk = !second.initial.empty() && fsmtext::contains(second.states, second.initial);
  if (!fOk || !sOk)
    return res;  // ok stays false

  // Rows of the "build the cascade" table (one per composed transition).
  std::vector<std::vector<std::string>> rows;

  fsmdef::FsmDefinition& m = res.def;
  m.symbols = first.symbols;   // the cascade reads `first`'s input alphabet
  m.deterministic = true;

  // Pair name "f·s" (middle dot, comma-free so it survives the CSV form fields).
  auto pair = [](const std::string& f, const std::string& s) {
    return f + "\xC2\xB7" + s;
  };

  const std::string start = pair(first.initial, second.initial);
  m.initial = start;

  struct Node {
    std::string f;
    std::string s;
  };
  std::set<std::string> seenState{start};
  std::vector<Node> work{{first.initial, second.initial}};
  m.states.push_back(start);

  while (!work.empty()) {
    const Node n = work.back();
    work.pop_back();
    const std::string fromName = pair(n.f, n.s);
    for (const std::string& a : first.symbols) {
      const std::string f2 = moveTo(first, n.f, a);
      if (f2.empty())
        continue;  // `first` is stuck on a ⇒ cascade undefined here
      const std::string emitted = mealyOut(firstOut, n.f, a);

      // `second` consumes what `first` emitted: a λ feeds nothing.
      std::string s2 = n.s;
      std::string out;
      if (!emitted.empty()) {
        s2 = moveTo(second, n.s, emitted);
        if (s2.empty())
          continue;  // `second` can't read `first`'s output ⇒ undefined
        out = mealyOut(secondOut, n.s, emitted);
      }

      const std::string toName = pair(f2, s2);
      if (!seenState.contains(toName)) {
        seenState.insert(toName);
        m.states.push_back(toName);
        work.push_back({f2, s2});
      }
      res.out.mealy[fromName][a] = out;
      m.tr.push_back({fromName, a, toName});

      if (trace && static_cast<int>(rows.size()) < kRowCap)
        rows.push_back({fromName, a, emitted.empty() ? o0 : emitted,
                        out.empty() ? o0 : out, toName});
    }
  }

  if (trace) {
    fsmderiv::Step st;
    st.title = "Build the cascade";
    st.detail =
        "Pair the start states, then from each pair **(f, s)** on input *a*: the first machine "
        "emits *b* and moves to *f\xE2\x80\xB2*, the second reads *b* (emitting *c*, moving to "
        "*s\xE2\x80\xB2*), and the cascade takes **(f, s) \xE2\x80\x94" "a/c\xE2\x86\x92 "
        "(f\xE2\x80\xB2, s\xE2\x80\xB2)**. A \xCE\xBB from the first feeds the second "
        "nothing. Each row below is one transition of the composed Mealy machine.";
    st.columns = {"From (f\xC2\xB7s)", "Input a", "first emits b", "second emits c",
                  "To (f\xE2\x80\xB2\xC2\xB7s\xE2\x80\xB2)"};
    st.rows = rows;
    trace->push_back(st);
  }

  res.ok = true;
  return res;
}

}  // namespace fsmtransduce
