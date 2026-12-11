#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmregex.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmregex.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <cctype>
#include <cstddef>
#include <format>
#include <set>
#include <string>
#include <vector>
#include "FsmDefinition.h"
#include "Derivation.h"

// Regular expression -> ε-NFA (Thompson's construction) on the shared fsmdef model.
//
// A pure, QObject-free transform in its own module so it can be unit-tested
// directly (mirrors FsmConvert / FsmEquiv). The view-model's regexToNfa() is a
// thin forward onto this.
//
// Syntax (single-character symbols; whitespace is ignored):
//   a            a literal symbol (any char that is not an operator below)
//   RS           concatenation (implicit, by juxtaposition)
//   R|S          union / alternation
//   R*           Kleene star (zero or more)
//   R+           one or more         (sugar for R R*)
//   R?           optional            (sugar for R | ε)
//   (R)          grouping
//   ε or λ       the empty string
// An empty expression (or an empty alternative like `a|`) denotes ε.
//
// Header-only (every free function is inline) so the generated twin
// (FsmRegex.h) can be #included by several Qt translation units.
namespace fsmregex {

// Split a UTF-8 string into code points (each returned as its byte sequence) so
// the lexer can treat a multi-byte symbol (e.g. ε / λ) as one "character", the
// way the Qt original did over QChar. A malformed lead byte is taken as one byte.
inline std::vector<std::string> splitCodePoints(const std::string& s) {
  std::vector<std::string> out;
  std::size_t i = 0;
  while (i < s.size()) {
    const unsigned char b = static_cast<unsigned char>(s[i]);
    std::size_t len = 1;
    if ((b & 0x80) == 0x00)
      len = 1;
    else if ((b & 0xE0) == 0xC0)
      len = 2;
    else if ((b & 0xF0) == 0xE0)
      len = 3;
    else if ((b & 0xF8) == 0xF0)
      len = 4;
    if (i + len > s.size())
      len = 1;  // malformed tail: consume a single byte
    out.push_back(s.substr(i, len));
    i += len;
  }
  return out;
}

// A Thompson fragment: one entry (start) and one exit (accept) state, plus every
// state it contains (so a derivation step can highlight the whole sub-NFA).
struct Frag {
  std::string start;
  std::string accept;
  std::vector<std::string> states;
};

// Recursive-descent parser + Thompson builder in one. It consumes the regex left
// to right, allocating fresh states and transitions into `def` and recording a
// derivation step per primitive. A parse error sets `error` and stops.
struct Builder {
  std::vector<std::string> units;  // src decoded into code points
  int pos = 0;
  int counter = 0;
  std::string error;
  fsmdef::FsmDefinition def;
  std::set<std::string> seenSymbols;  // Σ membership (dedup)
  fsmderiv::Derivation* trace = nullptr;

  // ---- lexing (whitespace is skipped) ----
  std::string peek() {
    while (pos < static_cast<int>(units.size())) {
      const std::string& u = units[pos];
      if (u.size() == 1 && std::isspace(static_cast<unsigned char>(u[0])) != 0)
        ++pos;
      else
        break;
    }
    return pos < static_cast<int>(units.size()) ? units[pos] : std::string();
  }
  std::string get() {
    std::string c = peek();
    if (!c.empty())
      ++pos;
    return c;
  }
  static bool isEpsilonChar(const std::string& c) {
    return c == fsmdef::kEpsilon || c == "\xCE\xBB";  // U+03B5 ε / U+03BB λ
  }
  static bool isOperator(const std::string& c) {
    return c == "|" || c == "*" || c == "+" || c == "?" || c == "(" || c == ")";
  }

  // ---- state / transition factory ----
  std::string fresh() {
    std::string s = std::format("q{}", counter++);
    def.states.push_back(s);
    return s;
  }
  void addEps(const std::string& a, const std::string& b) {
    def.tr.push_back({a, fsmdef::kEpsilon, b});
  }
  void addSym(const std::string& a, const std::string& sym, const std::string& b) {
    def.tr.push_back({a, sym, b});
    if (!seenSymbols.contains(sym)) {
      seenSymbols.insert(sym);
      def.symbols.push_back(sym);
    }
  }
  static fsmdef::Transition edge(const std::string& from, const std::string& sym,
                                 const std::string& to) {
    return {from, sym, to};
  }
  void record(const std::string& title, const std::string& detail, const Frag& f,
              const std::vector<fsmdef::Transition>& edges) {
    if (!trace)
      return;
    fsmderiv::Step st;
    st.title = title;
    st.detail = detail;
    st.classes.push_back(f.states);
    st.edges = edges;
    trace->push_back(st);
  }

  // ---- Thompson primitives ----
  Frag makeLiteral(const std::string& c) {
    const std::string s = fresh(), f = fresh(), sym = c;
    addSym(s, sym, f);
    Frag frag{s, f, {s, f}};
    record(std::format("Literal `{}`", sym),
           std::format("A symbol match: a start state reads **{}** into an accept state.", sym),
           frag, {edge(s, sym, f)});
    return frag;
  }
  Frag makeEps() {
    const std::string s = fresh(), f = fresh();
    addEps(s, f);
    Frag frag{s, f, {s, f}};
    record("Empty string \xCE\xB5",
           "An **\xCE\xB5-move** consumes no input \xE2\x80\x94 it accepts the empty string.",
           frag, {edge(s, fsmdef::kEpsilon, f)});
    return frag;
  }
  Frag makeConcat(const Frag& a, const Frag& b) {
    addEps(a.accept, b.start);
    std::vector<std::string> states = a.states;
    states.insert(states.end(), b.states.begin(), b.states.end());
    Frag frag{a.start, b.accept, states};
    record("Concatenation",
           "Join two pieces in sequence: an **\xCE\xB5-move** links the first's "
           "accept to the second's start.",
           frag, {edge(a.accept, fsmdef::kEpsilon, b.start)});
    return frag;
  }
  Frag makeUnion(const Frag& a, const Frag& b) {
    const std::string s = fresh(), f = fresh();
    addEps(s, a.start);
    addEps(s, b.start);
    addEps(a.accept, f);
    addEps(b.accept, f);
    std::vector<std::string> states{s};
    states.insert(states.end(), a.states.begin(), a.states.end());
    states.insert(states.end(), b.states.begin(), b.states.end());
    states.push_back(f);
    Frag frag{s, f, states};
    record("Union (alternation)",
           "Offer a choice: a new start **\xCE\xB5-branches** into both pieces, and "
           "both pieces **\xCE\xB5-join** at a new accept.",
           frag,
           {edge(s, fsmdef::kEpsilon, a.start), edge(s, fsmdef::kEpsilon, b.start),
            edge(a.accept, fsmdef::kEpsilon, f), edge(b.accept, fsmdef::kEpsilon, f)});
    return frag;
  }
  Frag makeStar(const Frag& a) {
    const std::string s = fresh(), f = fresh();
    addEps(s, a.start);
    addEps(s, f);
    addEps(a.accept, a.start);
    addEps(a.accept, f);
    std::vector<std::string> states{s};
    states.insert(states.end(), a.states.begin(), a.states.end());
    states.push_back(f);
    Frag frag{s, f, states};
    record("Kleene star (zero or more)",
           "Repeat any number of times: \xCE\xB5-moves allow **skipping** the piece "
           "entirely and **looping** back for another match.",
           frag,
           {edge(s, fsmdef::kEpsilon, a.start), edge(s, fsmdef::kEpsilon, f),
            edge(a.accept, fsmdef::kEpsilon, a.start), edge(a.accept, fsmdef::kEpsilon, f)});
    return frag;
  }
  Frag makePlus(const Frag& a) {
    const std::string s = fresh(), f = fresh();
    addEps(s, a.start);
    addEps(a.accept, a.start);
    addEps(a.accept, f);
    std::vector<std::string> states{s};
    states.insert(states.end(), a.states.begin(), a.states.end());
    states.push_back(f);
    Frag frag{s, f, states};
    record("One or more (+)",
           "Match the piece at least once, then **loop** back for more.", frag,
           {edge(s, fsmdef::kEpsilon, a.start), edge(a.accept, fsmdef::kEpsilon, a.start),
            edge(a.accept, fsmdef::kEpsilon, f)});
    return frag;
  }
  Frag makeOpt(const Frag& a) {
    const std::string s = fresh(), f = fresh();
    addEps(s, a.start);
    addEps(s, f);
    addEps(a.accept, f);
    std::vector<std::string> states{s};
    states.insert(states.end(), a.states.begin(), a.states.end());
    states.push_back(f);
    Frag frag{s, f, states};
    record("Optional (?)",
           "Match the piece or **skip** it: an \xCE\xB5-move bypasses it entirely.", frag,
           {edge(s, fsmdef::kEpsilon, a.start), edge(s, fsmdef::kEpsilon, f),
            edge(a.accept, fsmdef::kEpsilon, f)});
    return frag;
  }

  // ---- grammar ----
  //   expr   := concat ('|' concat)*
  //   concat := repeat*            (empty => ε)
  //   repeat := atom ('*'|'+'|'?')*
  //   atom   := '(' expr ')' | ε | literal
  bool atConcatEnd() {
    const std::string c = peek();
    return c.empty() || c == "|" || c == ")";
  }

  Frag parseExpr() {
    Frag left = parseConcat();
    while (!error.empty() ? false : peek() == "|") {
      get();  // consume '|'
      Frag right = parseConcat();
      left = makeUnion(left, right);
    }
    return left;
  }
  Frag parseConcat() {
    if (atConcatEnd())
      return makeEps();  // empty concatenation = the empty string
    Frag f = parseRepeat();
    while (!error.empty() ? false : !atConcatEnd())
      f = makeConcat(f, parseRepeat());
    return f;
  }
  Frag parseRepeat() {
    Frag f = parseAtom();
    while (error.empty()) {
      const std::string c = peek();
      if (c == "*") {
        get();
        f = makeStar(f);
      } else if (c == "+") {
        get();
        f = makePlus(f);
      } else if (c == "?") {
        get();
        f = makeOpt(f);
      } else {
        break;
      }
    }
    return f;
  }
  Frag parseAtom() {
    const std::string c = peek();
    if (c == "(") {
      get();
      Frag f = parseExpr();
      if (peek() != ")") {
        if (error.empty())
          error = "expected ')'";
        return f;
      }
      get();  // consume ')'
      return f;
    }
    if (c.empty() || isOperator(c)) {
      if (error.empty())
        error = c.empty() ? std::string("unexpected end of expression")
                          : std::format("unexpected '{}'", c);
      return makeEps();  // recover with a harmless fragment
    }
    get();
    return isEpsilonChar(c) ? makeEps() : makeLiteral(c);
  }
};

// Build an ε-NFA accepting the language of `regex` by Thompson's construction.
// States are named q0, q1, … in construction order; the result has a single
// initial and a single accepting state. On a parse error, returns an empty
// definition and sets *error (when non-null) to a human-readable message.
// Records the construction derivation (one step per sub-expression) when `trace`
// is non-null, so the Steps panel can narrate it.
inline fsmdef::FsmDefinition toNfa(const std::string& regex, std::string* error = nullptr,
                                   fsmderiv::Derivation* trace = nullptr) {
  Builder b;
  b.units = splitCodePoints(regex);
  b.trace = trace;

  const Frag whole = b.parseExpr();
  if (b.error.empty() && !b.peek().empty())
    b.error = std::format("unexpected '{}'", b.peek());

  if (!b.error.empty()) {
    if (error)
      *error = b.error;
    return {};
  }

  b.def.initial = whole.start;
  b.def.accept = std::vector<std::string>{whole.accept};
  b.def.deterministic = false;  // recomputed from the transitions on rebuild anyway
  if (error)
    error->clear();
  return b.def;
}

}  // namespace fsmregex
