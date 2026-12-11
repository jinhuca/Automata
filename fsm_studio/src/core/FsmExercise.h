#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmexercise.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmexercise.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <cstdint>
#include <format>
#include <random>
#include <string>
#include <vector>
#include "text/FsmText.h"

// Random practice-exercise generator on the shared regex grammar.
//
// A pure value producer (no QObject / QSettings / Qt) so it is unit-testable:
// each template builds a *reference regular expression* (the same syntax the
// Regex field / fsmregex use) plus a prose prompt, and the grader
// (FsmViewModel::gradeAgainstRegex) checks the learner's machine against that
// reference by language equivalence — so the generator needs only to emit a
// correct reference + a matching description. Everything is derived
// deterministically from a seed, which makes the output reproducible and
// testable.
//
// The QML-facing structured-parameter map (QVariantMap params) the Qt version
// also populated is NOT part of this core value: the view-model rebuilds it from
// the exposed fields when it needs the QML mirror. Keeping the core pure-std
// makes it buildable in the C++20-module solution and independently testable.
//
// Header-only (every free function is inline) so the generated twin
// (FsmExercise.h) can be #included by several Qt translation units.
namespace fsmexercise {

struct Exercise {
  std::string level;      // "easy" | "medium" | "hard"
  std::string kind;       // template id (e.g. "contains", "length_mod")
  std::string title;      // short label
  std::string prompt;     // Markdown task description
  std::string reference;  // regex — the grader's source of truth
  std::string symbols;    // alphabet as the Build form wants it, e.g. "a, b"
  std::vector<std::string> hints;  // 1–2 hints, revealed on demand
};

// ---- regex builders over an alphabet given as single-char tokens ----

// Σ as a regex atom: "a" for a singleton, "(a|b)" otherwise.
inline std::string sig(const std::vector<std::string>& S) {
  return S.size() == 1 ? S.front() : std::format("({})", fsmtext::join(S, "|"));
}

// A unit concatenated k times ("" when k == 0, i.e. ε).
inline std::string repeat(const std::string& unit, int k) {
  std::string out;
  for (int i = 0; i < k; ++i)
    out += unit;
  return out;
}

inline std::string sigStar(const std::vector<std::string>& S) { return sig(S) + "*"; }
inline std::string sigPow(const std::vector<std::string>& S, int k) { return repeat(sig(S), k); }

// Σ as a prose set: "{a, b}".
inline std::string sigSet(const std::vector<std::string>& S) {
  return std::format("{{{}}}", fsmtext::join(S, ", "));
}

inline std::string ordinal(int n) {
  switch (n) {
    case 1: return "1st";
    case 2: return "2nd";
    case 3: return "3rd";
    default: return std::format("{}th", n);
  }
}

// Generate one exercise at `level` ("easy"/"medium"/"hard"; anything else = any
// tier) deterministically from `seed`. The returned reference is always a valid
// regex whose language is exactly the described one.
inline Exercise generate(const std::string& level, std::uint32_t seed) {
  std::mt19937 rng(seed);
  auto pick = [&](int n) { return n <= 0 ? 0 : int(rng() % std::uint32_t(n)); };
  auto between = [&](int lo, int hi) { return lo + pick(hi - lo + 1); };

  const std::vector<std::string> easy = {"starts_with", "ends_with", "contains"};
  const std::vector<std::string> medium = {"length_mod", "nth_from_end", "count_mod2"};
  const std::vector<std::string> hard = {"length_at_least", "length_at_most", "count_mod3"};

  std::string lvl = level;
  std::vector<std::string> pool;
  if (level == "easy")
    pool = easy;
  else if (level == "medium")
    pool = medium;
  else if (level == "hard")
    pool = hard;
  else {
    pool = easy;
    pool.insert(pool.end(), medium.begin(), medium.end());
    pool.insert(pool.end(), hard.begin(), hard.end());
  }
  const std::string kind = pool.at(pick(static_cast<int>(pool.size())));
  if (lvl != "easy" && lvl != "medium" && lvl != "hard")
    lvl = fsmtext::contains(easy, kind)
              ? "easy"
              : (fsmtext::contains(medium, kind) ? "medium" : "hard");

  // Alphabet: {a,b} or {0,1} for the word/length templates (count templates stay {a,b}).
  const std::vector<std::string> ab = {"a", "b"};
  const std::vector<std::string> bits = {"0", "1"};
  std::vector<std::string> S = pick(2) ? ab : bits;

  Exercise e;
  e.kind = kind;
  e.level = lvl;

  auto randWord = [&](int len) {
    std::string w;
    for (int i = 0; i < len; ++i)
      w += S.at(pick(static_cast<int>(S.size())));
    return w;
  };

  if (kind == "starts_with") {
    const std::string w = randWord(between(1, 3));
    e.title = std::format("Starts with {}", w);
    e.prompt = std::format("Accept every word over {} that **begins with** `{}`.", sigSet(S), w);
    e.reference = w + sigStar(S);
    e.hints = {std::format("Match `{}` first, then anything may follow.", w),
               "One wrong opening symbol sends you to a dead trap you never leave."};
  } else if (kind == "ends_with") {
    const std::string w = randWord(between(1, 3));
    e.title = std::format("Ends with {}", w);
    e.prompt = std::format("Accept every word over {} that **ends with** `{}`.", sigSet(S), w);
    e.reference = sigStar(S) + w;
    e.hints = {std::format("Track how much of the suffix `{}` you have just seen.", w),
               std::format("Only the last {} symbol(s) matter.", w.size())};
  } else if (kind == "contains") {
    const std::string w = randWord(between(2, 3));
    e.title = std::format("Contains {}", w);
    e.prompt = std::format(
        "Accept every word over {} that **contains** `{}` as a substring (anywhere).", sigSet(S),
        w);
    e.reference = sigStar(S) + w + sigStar(S);
    e.hints = {std::format("Once you have seen `{}`, accept forever.", w),
               std::format("Remember how much of `{}` has matched so far; a mismatch may still "
                           "keep part of it.",
                           w)};
  } else if (kind == "length_mod") {
    const int m = between(2, 4);
    const int r = pick(m);
    e.title = r == 0 ? std::format("Length multiple of {}", m)
                     : std::format("Length ≡ {} (mod {})", r, m);
    e.prompt = r == 0
                   ? std::format("Accept every word over {} whose **length is a multiple of {}** "
                                 "(0, {}, {}, …).",
                                 sigSet(S), m, m, 2 * m)
                   : std::format("Accept every word over {} whose **length leaves remainder {} "
                                 "when divided by {}** (length ≡ {} mod {}).",
                                 sigSet(S), r, m, r, m);
    e.reference = std::format("({})*{}", sigPow(S, m), sigPow(S, r));
    e.hints = {std::format("Only the length matters — count it modulo {}.", m),
               std::format("{} states in a cycle; every symbol advances one step.", m)};
  } else if (kind == "nth_from_end") {
    const int k = between(1, 3);
    const std::string x = S.at(pick(static_cast<int>(S.size())));
    e.title = std::format("{} symbol from the end is {}", ordinal(k), x);
    e.prompt = std::format("Accept every word over {} whose **{} symbol from the end** is `{}` (so "
                           "the word has length ≥ {}).",
                           sigSet(S), ordinal(k), x, k);
    e.reference = sigStar(S) + x + sigPow(S, k - 1);
    e.hints = {std::format("An NFA can guess when the `{}` is {}-from-last; a DFA must remember "
                           "the last {} symbols.",
                           x, k, k),
               "Try the small NFA, then **Convert to DFA** to watch it grow."};
  } else if (kind == "length_at_least") {
    const int n = between(2, 4);
    e.title = std::format("Length at least {}", n);
    e.prompt = std::format("Accept every word over {} of **length at least {}**.", sigSet(S), n);
    e.reference = sigPow(S, n) + sigStar(S);
    e.hints = {std::format("Count the first {} symbols, then accept anything more.", n),
               std::format("{} states in a chain, then a self-looping accept state.", n + 1)};
  } else if (kind == "length_at_most") {
    const int n = between(2, 4);
    e.title = std::format("Length at most {}", n);
    e.prompt = std::format(
        "Accept every word over {} of **length at most {}** (the empty word counts).", sigSet(S),
        n);
    e.reference = repeat(sig(S) + "?", n);
    e.hints = {std::format("After {} symbols you must stop — the {} symbol has nowhere to go.", n,
                           ordinal(n + 1)),
               std::format("A chain of {} accepting states; any further symbol falls into a dead "
                           "trap.",
                           n + 1)};
  } else {  // count_mod2 / count_mod3
    S = ab;  // keep count prompts over {a,b}
    const int m = (kind == "count_mod3") ? 3 : 2;
    const std::string x = pick(2) ? "a" : "b";
    const std::string other = (x == "a") ? "b" : "a";
    const int r = pick(m);
    const std::string rStar = other + "*";          // (Σ∖{x})*
    const std::string block = repeat(x + rStar, m);  // x b* x b* ...
    const std::string prefix = repeat(x + rStar, r);
    e.reference = rStar + prefix + std::format("({})*", block);
    if (r == 0) {
      e.title = std::format("Number of {} a multiple of {}", x, m);
      e.prompt = std::format("Accept every word over {} whose **number of `{}`s is a multiple of "
                             "{}** (0 counts). The `{}`s don't matter.",
                             sigSet(S), x, m, other);
    } else {
      e.title = std::format("Number of {} ≡ {} (mod {})", x, r, m);
      e.prompt = std::format("Accept every word over {} whose **number of `{}`s leaves remainder "
                             "{} when divided by {}**. The `{}`s don't matter.",
                             sigSet(S), x, r, m, other);
    }
    e.hints = {std::format("Count `{}`s modulo {}; a `{}` never changes the state.", x, m, other),
               std::format("{} states in a cycle on `{}` (each `{}` self-loops).", m, x, other)};
  }

  e.symbols = fsmtext::join(S, ", ");
  return e;
}

}  // namespace fsmexercise
