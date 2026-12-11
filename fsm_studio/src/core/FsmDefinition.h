#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmdefinition.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmdefinition.ixx is the source of truth: edit it and re-run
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
#include <unordered_map>
#include <vector>
#include "text/FsmText.h"

// The canonical FSM definition model plus the text parser/validator that
// produces it. Pure std (no Qt, no QObject, no fsm::dfa), so it is unit-testable
// in isolation and builds in the C++20-module solution. FsmViewModel orchestrates
// it and builds the QML-facing mirrors (QVariantList/QVariantMap) from this
// model; FsmMachine and FsmCodecs consume it.
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmDefinition.h) can be #included by several Qt translation units.
namespace fsmdef {

// One transition as plain data (shared by the machine and the codecs).
struct Transition {
  std::string from, sym, to;
};

// A parsed, validated definition: symbols Σ, states S, transitions δ, initial
// state s₀, accepting states F. Supports nondeterminism (several transitions may
// share a (from, symbol)) and ε-moves (a transition whose symbol is kEpsilon,
// which is never a member of Σ).
struct FsmDefinition {
  std::vector<std::string> states, symbols, accept;
  std::string initial;
  std::vector<Transition> tr;  // typed transitions, in input order
  // Per-state entry/exit action text (UML-style). Only states with a non-empty
  // action appear.
  std::map<std::string, std::string> entry, exit;
  // True when the definition is in fact deterministic: no ε-moves and no
  // (from, symbol) with more than one target. Drives the DFA/NFA badge and lets
  // the codecs emit the simpler fsm::dfa form.
  bool deterministic = true;
};

// Canonical stored/display form of the empty-string (ε) symbol. A transition
// with this symbol is an ε-move; it is never added to Σ. Spelled with explicit
// UTF-8 bytes so the literal is identical under MSVC and MinGW regardless of the
// compiler's execution charset. U+03B5 GREEK SMALL LETTER EPSILON.
inline const std::string kEpsilon = "\xCE\xB5";

// True if `sym` is any accepted spelling of ε (ε, λ, "eps", "epsilon", "lambda";
// case-insensitive). Used to normalise a transition's symbol to kEpsilon.
inline bool isEpsilon(const std::string& sym) {
  const std::string t = fsmtext::trim(sym);
  if (t == kEpsilon || t == "\xCE\xBB")  // U+03BB GREEK SMALL LETTER LAMBDA
    return true;
  const std::string low = fsmtext::toLower(t);
  return low == "eps" || low == "epsilon" || low == "lambda";
}

// A located diagnostic: which line of which form field an issue sits on, and
// whether it is blocking (an error) or advisory (a warning). field is
// "transitions" or "actions" and line is the 0-based line index within that
// field's text, so the editor can underline the offending line.
struct Diagnostic {
  std::string field;
  int line = -1;
  bool error = false;
  std::string message;  // same human-readable text as the matching warnings entry
};

// Outcome of a parse: the (possibly augmented) definition, non-fatal warnings
// (duplicates, inferred/undeclared names, malformed lines, nondeterminism), a
// fatal error that blocks building the machine (empty when the parse is OK), and
// per-line diagnostics for the line-oriented fields (transitions/actions).
struct ParseResult {
  FsmDefinition def;
  std::vector<std::string> warnings;
  std::string error;
  std::vector<Diagnostic> diagnostics;
};

// Split a comma/newline-separated list into trimmed, non-empty tokens.
inline std::vector<std::string> splitCsv(const std::string& s) {
  return fsmtext::split(s, ",\n", /*trimParts=*/true, /*skipEmpty=*/true);
}

// Parse the five form fields. transitionsText is a list of "from, symbol, to"
// triples separated by ';' or newlines. Undeclared states/symbols are inferred
// (with a warning); a redefined (from, symbol) keeps the last target (with a
// warning); malformed/empty lines are skipped (with a warning). actionsText is a
// list of "state : entry : exit" lines (either action may be blank); an action
// naming an unknown state is dropped with a warning.
//
// When `strict` is true, the forgiving repairs above become fatal instead: an
// undeclared state/symbol, a malformed/empty/duplicate line, a duplicate name, a
// redefined action, and an accept/action naming an unknown state each count as a
// validation error that blocks the build (r.error is a summary; every offending
// item is still listed individually in r.warnings). Legitimate NFA constructs —
// nondeterminism and ε-moves — stay informational warnings in both modes, so a
// valid NFA always builds. The (possibly augmented) definition is NOT mutated for
// rejected items in strict mode, so a blocked build leaves no phantom
// states/symbols/transitions behind.
inline ParseResult parseDefinition(const std::string& symbolsCsv,
                                   const std::string& statesCsv,
                                   const std::string& transitionsText,
                                   const std::string& initial,
                                   const std::string& acceptCsv,
                                   const std::string& actionsText, bool strict = false) {
  ParseResult r;
  FsmDefinition& def = r.def;
  std::vector<std::string>& warnings = r.warnings;

  // In strict mode the forgiving repairs below are rejected instead of applied:
  // reject() records the issue AND counts it so the build is blocked; note()
  // only records it. Both always append to `warnings` so the detail list shows
  // every item. nondeterminism/ε-moves never call reject() (a valid NFA builds
  // in either mode). The optional (field, line) locator attaches a per-line
  // diagnostic for the line-oriented fields so the editor can underline the line
  // (reject → error, note → warning).
  int strictErrors = 0;
  auto reject = [&](const std::string& msg, const std::string& field = {}, int line = -1) {
    warnings.push_back(msg);
    ++strictErrors;
    if (!field.empty() && line >= 0)
      r.diagnostics.push_back({field, line, /*error=*/true, msg});
  };
  auto note = [&](const std::string& msg, const std::string& field = {}, int line = -1) {
    warnings.push_back(msg);
    if (!field.empty() && line >= 0)
      r.diagnostics.push_back({field, line, /*error=*/false, msg});
  };
  const std::string kTransitions = "transitions";
  const std::string kActions = "actions";

  def.initial = fsmtext::trim(initial);

  // Declared states / symbols, de-duplicated (duplicates: strict error, else a
  // non-fatal warning). The duplicate is dropped from the set in both modes so
  // the definition stays clean.
  auto dedup = [&](const std::vector<std::string>& in, const std::string& kind) {
    std::vector<std::string> out;
    for (const std::string& v : in) {
      if (fsmtext::contains(out, v)) {
        const std::string msg = std::format("duplicate {} \"{}\" ignored", kind, v);
        if (strict)
          reject(msg);
        else
          note(msg);
      } else {
        out.push_back(v);
      }
    }
    return out;
  };
  def.states = dedup(splitCsv(statesCsv), "state");
  def.symbols = dedup(splitCsv(symbolsCsv), "symbol");
  def.accept = dedup(splitCsv(acceptCsv), "accept state");

  // Parse transition triples: "from, sym, to" separated by ';' or newlines.
  // Malformed lines are skipped with a warning; undeclared states/symbols are
  // inferred (with a warning). A symbol spelled ε/eps/λ/... is an ε-move: it is
  // normalised to kEpsilon and kept out of Σ. All distinct (from, symbol, to)
  // triples are kept — several targets for one (from, symbol) is the NFA's
  // nondeterminism, reported as an informational note rather than collapsed.
  std::set<std::string> seenTriple;                 // "from\x1Fsym\x1Fto" triples, for dedup
  std::unordered_map<std::string, int> targetCount;  // "from\x1Fsym" -> number of targets
  // Iterate line-by-line (keeping empty lines) so each issue retains its 0-based
  // line number for the editor underline; a line may still hold several
  // ';'-separated triples, all attributed to that line.
  const std::vector<std::string> txLines = fsmtext::split(transitionsText, "\n");
  for (int lineNo = 0; lineNo < static_cast<int>(txLines.size()); ++lineNo) {
    for (const std::string& rawTriple : fsmtext::split(txLines[lineNo], ";")) {
      if (fsmtext::trim(rawTriple).empty())
        continue;
      const std::vector<std::string> p = fsmtext::split(rawTriple, ",");
      if (p.size() != 3) {
        const std::string msg = std::format(
            "malformed transition \"{}\" (need: from, symbol, to) — skipped",
            fsmtext::trim(rawTriple));
        if (strict)
          reject(msg, kTransitions, lineNo);
        else
          note(msg, kTransitions, lineNo);
        continue;
      }
      const std::string from = fsmtext::trim(p[0]), to = fsmtext::trim(p[2]);
      std::string sym = fsmtext::trim(p[1]);
      if (from.empty() || sym.empty() || to.empty()) {
        const std::string msg = std::format(
            "transition \"{}\" has an empty field — skipped", fsmtext::trim(rawTriple));
        if (strict)
          reject(msg, kTransitions, lineNo);
        else
          note(msg, kTransitions, lineNo);
        continue;
      }
      const bool eps = isEpsilon(sym);
      if (eps)
        sym = kEpsilon;
      // Undeclared names: strict rejects the whole transition (and adds
      // nothing), permissive infers the missing state/symbol. `undeclared`
      // accumulates so a single bad line reports every missing name before it is
      // dropped.
      bool undeclared = false;
      if (!fsmtext::contains(def.states, from)) {
        if (strict) {
          reject(std::format("state \"{}\" (from a transition) is not declared", from),
                 kTransitions, lineNo);
          undeclared = true;
        } else {
          note(std::format("state \"{}\" (from a transition) was not declared — added", from),
               kTransitions, lineNo);
          def.states.push_back(from);
        }
      }
      if (!fsmtext::contains(def.states, to)) {
        if (strict) {
          reject(std::format("state \"{}\" (from a transition) is not declared", to),
                 kTransitions, lineNo);
          undeclared = true;
        } else {
          note(std::format("state \"{}\" (from a transition) was not declared — added", to),
               kTransitions, lineNo);
          def.states.push_back(to);
        }
      }
      // ε is not an input symbol, so it never joins Σ.
      if (!eps && !fsmtext::contains(def.symbols, sym)) {
        if (strict) {
          reject(std::format("symbol \"{}\" (from a transition) is not declared", sym),
                 kTransitions, lineNo);
          undeclared = true;
        } else {
          note(std::format("symbol \"{}\" (from a transition) was not declared — added", sym),
               kTransitions, lineNo);
          def.symbols.push_back(sym);
        }
      }
      if (undeclared)
        continue;  // strict: reject this transition; record nothing for it

      const std::string triple = from + "\x1f" + sym + "\x1f" + to;
      if (seenTriple.contains(triple)) {
        const std::string msg =
            std::format("duplicate transition ({}, {}, {}) ignored", from, sym, to);
        if (strict)
          reject(msg, kTransitions, lineNo);
        else
          note(msg, kTransitions, lineNo);
        continue;
      }
      seenTriple.insert(triple);

      const std::string key = from + "\x1f" + sym;
      const int n = ++targetCount[key];
      if (eps || n > 1)
        def.deterministic = false;
      if (n == 2)
        note(std::format("nondeterministic: ({}, {}) has multiple targets", from, sym),
             kTransitions, lineNo);

      def.tr.push_back({from, sym, to});
    }
  }

  // Accept states must be known; drop unknown ones (strict error, else warning).
  {
    std::vector<std::string> kept;
    for (const std::string& a : def.accept) {
      if (fsmtext::contains(def.states, a)) {
        kept.push_back(a);
      } else {
        const std::string msg = std::format("accept state \"{}\" is not a state — ignored", a);
        if (strict)
          reject(msg);
        else
          note(msg);
      }
    }
    def.accept = kept;
  }

  // Per-state entry/exit actions: one "state : entry : exit" line each (split on
  // the first two colons; either action may be blank). Parsed after the state
  // set is final so unknown-state actions can be rejected.
  const std::vector<std::string> actLines = fsmtext::split(actionsText, "\n");
  for (int lineNo = 0; lineNo < static_cast<int>(actLines.size()); ++lineNo) {
    const std::string& rawLine = actLines[lineNo];
    if (fsmtext::trim(rawLine).empty())
      continue;
    const std::size_t c1 = rawLine.find(':');
    if (c1 == std::string::npos) {
      const std::string msg = std::format(
          "malformed action \"{}\" (need: state : entry : exit) — skipped",
          fsmtext::trim(rawLine));
      if (strict)
        reject(msg, kActions, lineNo);
      else
        note(msg, kActions, lineNo);
      continue;
    }
    const std::string state = fsmtext::trim(rawLine.substr(0, c1));
    const std::string rest = rawLine.substr(c1 + 1);
    const std::size_t c2 = rest.find(':');
    const std::string entryTxt =
        fsmtext::trim(c2 == std::string::npos ? rest : rest.substr(0, c2));
    const std::string exitTxt =
        fsmtext::trim(c2 == std::string::npos ? std::string() : rest.substr(c2 + 1));
    if (state.empty())
      continue;
    if (!fsmtext::contains(def.states, state)) {
      const std::string msg =
          std::format("action for state \"{}\" which is not a state — ignored", state);
      if (strict)
        reject(msg, kActions, lineNo);
      else
        note(msg, kActions, lineNo);
      continue;
    }
    if (!entryTxt.empty()) {
      if (def.entry.contains(state)) {
        const std::string msg =
            std::format("entry action for state \"{}\" redefined — last action wins", state);
        if (strict)
          reject(msg, kActions, lineNo);
        else
          note(msg, kActions, lineNo);
      }
      def.entry[state] = entryTxt;
    }
    if (!exitTxt.empty()) {
      if (def.exit.contains(state)) {
        const std::string msg =
            std::format("exit action for state \"{}\" redefined — last action wins", state);
        if (strict)
          reject(msg, kActions, lineNo);
        else
          note(msg, kActions, lineNo);
      }
      def.exit[state] = exitTxt;
    }
  }

  // Fatal errors (these block the build). A genuine structural problem (no
  // states / no or bad initial) takes precedence over the strict summary; both
  // block the build, and the strict items are all listed in `warnings` anyway.
  if (def.states.empty())
    r.error = "No states defined.";
  else if (def.initial.empty())
    r.error = "No initial state.";
  else if (!fsmtext::contains(def.states, def.initial))
    r.error = std::format("Initial state \"{}\" is not a state.", def.initial);
  else if (strict && strictErrors > 0)
    r.error = std::format(
        "Strict validation: {} issue(s) must be fixed before building (see warnings).",
        strictErrors);

  return r;
}

}  // namespace fsmdef
