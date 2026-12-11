#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmcodecs.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmcodecs.ixx is the source of truth: edit it and re-run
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
#include <cmath>
#include <format>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "FsmDefinition.h"
#include "text/FsmText.h"

// Text codecs for the FSM definition: C++ (fsm::dfa / fsm::nfa, with std::string
// or generated enum-class identity types) and Graphviz DOT.
//
// These are pure string<->model transforms with no dependency on FsmViewModel
// or any QObject, so they live in their own translation unit and can be
// unit-tested directly. The view-model's Q_INVOKABLE methods are thin forwards
// onto these. They operate on the shared fsmdef::FsmDefinition model.
//
// Pure std (no Qt): strings are std::string (UTF-8), the imported shape is a
// std::map<std::string, std::string> with keys symbols/states/transitions/
// initial/accept. Source emission builds plain std::string (concatenation) or a
// std::ostringstream — there is no QTextStream. Header-only (every free function
// is inline, every constant inline const) so the generated twin (FsmCodecs.h)
// can be #included by several Qt translation units.
namespace fsmcodecs {

// Identity typing for the generated C++. The fsm::dfa/nfa templates are generic
// over any copyable, totally-ordered State/Symbol; this picks which concrete
// identity type the export instantiates them with:
//   String — std::string labels (default; always valid for any label text).
//   Enum   — a generated `enum class State` / `enum class Event`, mirroring the
//            hand-written demos. Each label is sanitised to a unique C++
//            identifier and a name() table preserves the original display label.
// importCpp() reads both forms back (the enum form via its name() tables).
enum class CppIdentity { String, Enum };

// --- small string / escaping helpers ---------------------------------------

// Quote a state/symbol as a C++ string literal (escaping backslash and quote).
inline std::string cppLit(const std::string& s) {
  std::string out = "\"";
  for (char c : s) {
    if (c == '\\' || c == '"')
      out += '\\';
    out += c;
  }
  out += '"';
  return out;
}

// Neutralize "*/" so free-form action text is safe inside a C++ /* ... */ comment.
inline std::string commentSafe(const std::string& s) {
  std::string v;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (i + 1 < s.size() && s[i] == '*' && s[i + 1] == '/') {
      v += "* /";
      ++i;
    } else {
      v += s[i];
    }
  }
  return v;
}

// Escape the LaTeX special characters so an arbitrary state/symbol label is safe
// in TikZ node/edge text. The ten specials get backslash forms; backslash, caret
// and tilde need \textbackslash/\textasciicircum/\textasciitilde (a bare \^ / \~
// would be accents). ε is handled by the caller (rendered as $\varepsilon$).
inline std::string texEsc(const std::string& s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char c : s) {
    switch (c) {
      case '#': case '$': case '%': case '&': case '_': case '{': case '}':
        out += '\\';
        out += c;
        break;
      case '\\': out += "\\textbackslash{}"; break;
      case '^':  out += "\\textasciicircum{}"; break;
      case '~':  out += "\\textasciitilde{}"; break;
      default:   out += c; break;
    }
  }
  return out;
}

// Render one transition symbol for a TikZ edge label: ε as $\varepsilon$, anything
// else LaTeX-escaped.
inline std::string texSym(const std::string& sym) {
  return fsmdef::isEpsilon(sym) ? std::string("$\\varepsilon$") : texEsc(sym);
}

// Quote an identifier/label as a DOT double-quoted string.
inline std::string dotQuote(const std::string& s) {
  std::string v;
  for (char c : s) {
    if (c == '\\')
      v += "\\\\";
    else if (c == '"')
      v += "\\\"";
    else
      v += c;
  }
  return "\"" + v + "\"";
}

// Decode a C++ string-literal body (the chars between the quotes).
inline std::string unescapeCppLit(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (c == '\\' && i + 1 < s.size()) {
      const char n = s[++i];
      switch (n) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        default:  out += n; break;  // covers \" and \\ and anything else
      }
    } else {
      out += c;
    }
  }
  return out;
}

// Strip DOT quotes/escapes from an id or attribute value.
inline std::string dotUnquote(std::string s) {
  s = fsmtext::trim(s);
  if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
    return unescapeCppLit(s.substr(1, s.size() - 2));
  return s;
}

// Escape the XML text/attribute specials for JFLAP output.
inline std::string xmlEscape(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      default:  out += c; break;
    }
  }
  return out;
}

// Decode the handful of XML entities JFLAP may contain.
inline std::string xmlUnescape(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) {
    if (s[i] == '&') {
      if (s.compare(i, 5, "&amp;") == 0)  { out += '&';  i += 5; continue; }
      if (s.compare(i, 4, "&lt;") == 0)   { out += '<';  i += 4; continue; }
      if (s.compare(i, 4, "&gt;") == 0)   { out += '>';  i += 4; continue; }
      if (s.compare(i, 6, "&quot;") == 0) { out += '"';  i += 6; continue; }
      if (s.compare(i, 6, "&apos;") == 0) { out += '\''; i += 6; continue; }
    }
    out += s[i++];
  }
  return out;
}

// --- enum-identity export helpers ------------------------------------------

// True for the C++ keywords we must not emit as a bare enumerator.
inline bool isCppKeyword(const std::string& s) {
  static const std::set<std::string> kw = {
      "alignas",      "alignof",      "and",       "and_eq",
      "asm",          "auto",         "bitand",    "bitor",
      "bool",         "break",        "case",      "catch",
      "char",         "char8_t",      "char16_t",  "char32_t",
      "class",        "compl",        "concept",   "const",
      "consteval",    "constexpr",    "constinit", "const_cast",
      "continue",     "co_await",     "co_return", "co_yield",
      "decltype",     "default",      "delete",    "do",
      "double",       "dynamic_cast", "else",      "enum",
      "explicit",     "export",       "extern",    "false",
      "float",        "for",          "friend",    "goto",
      "if",           "inline",       "int",       "long",
      "mutable",      "namespace",    "new",       "noexcept",
      "not",          "not_eq",       "nullptr",   "operator",
      "or",           "or_eq",        "private",   "protected",
      "public",       "register",     "reinterpret_cast", "requires",
      "return",       "short",        "signed",    "sizeof",
      "static",       "static_assert", "static_cast", "struct",
      "switch",       "template",     "this",      "thread_local",
      "throw",        "true",         "try",       "typedef",
      "typeid",       "typename",     "union",     "unsigned",
      "using",        "virtual",      "void",      "volatile",
      "wchar_t",      "while",        "xor",       "xor_eq"};
  return kw.contains(s);
}

// Reduce an arbitrary label to a valid (but not yet unique) C++ identifier:
// keep ASCII [A-Za-z0-9_], map every other character to '_', prefix a leading
// digit / empty result with '_', and dodge keywords with a trailing '_'.
inline std::string toIdent(const std::string& label) {
  std::string id;
  id.reserve(label.size());
  for (char c : label) {
    const unsigned char u = static_cast<unsigned char>(c);
    const bool ascii = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') ||
                       (u >= '0' && u <= '9') || u == '_';
    id += ascii ? c : '_';
  }
  if (id.empty())
    id = "_";
  if (id[0] >= '0' && id[0] <= '9')
    id = "_" + id;
  if (isCppKeyword(id))
    id += "_";
  return id;
}

// An ordered, collision-free label -> C++-identifier mapping. `ordered` keeps the
// input order (so the generated enum reads in model order); `byLabel` is the
// lookup used while emitting the builder.
struct IdentMap {
  std::vector<std::pair<std::string, std::string>> ordered;  // (label, identifier)
  std::unordered_map<std::string, std::string> byLabel;

  std::string id(const std::string& label) const {
    const auto it = byLabel.find(label);
    return it == byLabel.end() ? std::string() : it->second;
  }
};

// Build the mapping for `labels`, de-colliding identifiers that sanitise to the
// same spelling (e.g. "a b" and "a-b" -> a_b, a_b_2) by appending _2, _3, ...
inline IdentMap buildIdentMap(const std::vector<std::string>& labels) {
  IdentMap m;
  std::set<std::string> used;
  for (const std::string& label : labels) {
    if (m.byLabel.contains(label))
      continue;  // duplicate label; one enumerator suffices
    const std::string base = toIdent(label);
    std::string id = base;
    for (int n = 2; used.contains(id); ++n)
      id = base + "_" + std::to_string(n);
    used.insert(id);
    m.ordered.push_back({label, id});
    m.byLabel.insert({label, id});
  }
  return m;
}

// Collect the distinct state labels referenced anywhere in the definition, in a
// stable order (declared states first, then any extra referenced by initial /
// accept / transitions). Guards against a transition/initial/accept that names a
// state missing from def.states.
inline std::vector<std::string> collectStates(const fsmdef::FsmDefinition& def) {
  std::vector<std::string> out = def.states;
  std::set<std::string> seen(out.begin(), out.end());
  auto add = [&](const std::string& s) {
    if (!s.empty() && !seen.contains(s)) {
      seen.insert(s);
      out.push_back(s);
    }
  };
  add(def.initial);
  for (const std::string& a : def.accept)
    add(a);
  for (const fsmdef::Transition& t : def.tr) {
    add(t.from);
    add(t.to);
  }
  return out;
}

// Collect the distinct input symbols (ε excluded — it is not a member of Σ), in a
// stable order (declared symbols first, then any extra referenced by transitions).
inline std::vector<std::string> collectSymbols(const fsmdef::FsmDefinition& def) {
  std::vector<std::string> out = def.symbols;
  std::set<std::string> seen(out.begin(), out.end());
  for (const fsmdef::Transition& t : def.tr) {
    const std::string& s = t.sym;
    if (s.empty() || fsmdef::isEpsilon(s))
      continue;
    if (!seen.contains(s)) {
      seen.insert(s);
      out.push_back(s);
    }
  }
  return out;
}

// Emit `enum class <name> { Id0, Id1, ... };` plus an inline name() table mapping
// each enumerator back to its original display label.
inline void writeEnum(std::string& out, const std::string& enumName, const IdentMap& map) {
  out += "enum class " + enumName + " {";
  bool first = true;
  for (const auto& [label, id] : map.ordered) {
    out += first ? " " : ", ";
    out += id;
    first = false;
  }
  out += map.ordered.empty() ? "};\n" : " };\n";
  out += "inline std::string_view name(" + enumName + " v) {\n";
  out += "  switch (v) {\n";
  for (const auto& [label, id] : map.ordered)
    out += "  case " + enumName + "::" + id + ": return " + cppLit(label) + ";\n";
  out += "  }\n  return \"?\";\n}\n\n";
}

// Export using generated enum identity types (see CppIdentity::Enum).
inline std::string exportCppEnum(const fsmdef::FsmDefinition& def) {
  const bool det = def.deterministic;
  const IdentMap states = buildIdentMap(collectStates(def));
  const IdentMap symbols = buildIdentMap(collectSymbols(def));
  const std::string klass = det ? "fsm::dfa<State, Event>" : "fsm::nfa<State, Event>";

  std::string code;
  code += "#include \"fsm.hpp\"\n";
  code += "#include <string_view>\n\n";
  code += "// Generated by FSM Studio.\n";
  code += det ? "// A deterministic machine over strongly-typed enum states and symbols.\n"
              : "// A nondeterministic machine (\xCE\xB5-moves via on_eps) over strongly-typed "
                "enum states and symbols.\n";
  code += "// State/Event labels were sanitised to C++ identifiers; name() recovers the\n";
  code += "// original display label (FSM Studio reads it back on import too).\n\n";
  writeEnum(code, "State", states);
  writeEnum(code, "Event", symbols);

  code += "inline " + klass + " make_machine() {\n";
  code += "  " + klass + " m;\n";
  if (!def.initial.empty())
    code += "  m.start(State::" + states.id(def.initial) + ");\n";
  for (const std::string& a : def.accept)
    code += "  m.accept(State::" + states.id(a) + ");\n";
  if (!def.tr.empty())
    code += "\n";
  for (const fsmdef::Transition& t : def.tr) {
    const std::string& from = t.from;
    const std::string& sym = t.sym;
    const std::string& to = t.to;
    if (!det && fsmdef::isEpsilon(sym))
      code += "  m.on_eps(State::" + states.id(from) + ", State::" + states.id(to) + ");\n";
    else
      code += "  m.on(State::" + states.id(from) + ", Event::" + symbols.id(sym) +
              ", State::" + states.id(to) + ");\n";
  }
  if (!def.entry.empty() || !def.exit.empty())
    code += "\n";
  for (const auto& [state, txt] : def.entry)
    code += "  m.on_entry(State::" + states.id(state) + ", []{ /* " + commentSafe(txt) +
            " */ });\n";
  for (const auto& [state, txt] : def.exit)
    code += "  m.on_exit(State::" + states.id(state) + ", []{ /* " + commentSafe(txt) +
            " */ });\n";
  code += "\n  m.undefined(fsm::on_undefined::ignore);\n";
  code += "  return m;\n";
  code += "}\n";
  return code;
}

// --- public exporters -------------------------------------------------------

// Serialize the definition to compilable C++ that builds an fsm::dfa / fsm::nfa,
// using the requested identity typing for State and Symbol.
inline std::string exportCpp(const fsmdef::FsmDefinition& def,
                             CppIdentity identity = CppIdentity::String) {
  if (identity == CppIdentity::Enum)
    return exportCppEnum(def);

  // A deterministic definition exports as the simpler fsm::dfa; a machine with
  // ε-moves or multiple targets per (from, symbol) exports as fsm::nfa.
  const bool det = def.deterministic;
  const std::string klass =
      det ? "fsm::dfa<std::string, std::string>" : "fsm::nfa<std::string, std::string>";

  std::string code;
  code += "#include \"fsm.hpp\"\n";
  code += "#include <string>\n\n";
  code += "// Generated by FSM Studio.\n";
  code += det ? "// A deterministic machine over std::string states and symbols.\n"
              : "// A nondeterministic machine (\xCE\xB5-moves via on_eps) over std::string "
                "states and symbols.\n";
  code += "inline " + klass + " make_machine() {\n";
  code += "  " + klass + " m;\n";
  if (!def.initial.empty())
    code += "  m.start(" + cppLit(def.initial) + ");\n";
  for (const std::string& a : def.accept)
    code += "  m.accept(" + cppLit(a) + ");\n";
  if (!def.tr.empty())
    code += "\n";
  for (const fsmdef::Transition& t : def.tr) {
    const std::string& from = t.from;
    const std::string& sym = t.sym;
    const std::string& to = t.to;
    if (!det && sym == fsmdef::kEpsilon)
      code += "  m.on_eps(" + cppLit(from) + ", " + cppLit(to) + ");\n";
    else
      code += "  m.on(" + cppLit(from) + ", " + cppLit(sym) + ", " + cppLit(to) + ");\n";
  }
  // Per-state entry/exit actions. The visualizer holds free-form text (not code),
  // so each action body is emitted as a comment stub for you to fill in.
  if (!def.entry.empty() || !def.exit.empty())
    code += "\n";
  for (const auto& [state, txt] : def.entry)
    code += "  m.on_entry(" + cppLit(state) + ", []{ /* " + commentSafe(txt) + " */ });\n";
  for (const auto& [state, txt] : def.exit)
    code += "  m.on_exit(" + cppLit(state) + ", []{ /* " + commentSafe(txt) + " */ });\n";
  // The visualizer runs with ::ignore so stray input is harmless; switch to
  // ::halt for strict DFA / language-recognition semantics.
  code += "\n  m.undefined(fsm::on_undefined::ignore);\n";
  code += "  return m;\n";
  code += "}\n";
  return code;
}

// Serialize the definition to a Graphviz DOT digraph.
inline std::string exportDot(const fsmdef::FsmDefinition& def) {
  std::string out;
  out += "digraph fsm {\n";
  out += "  rankdir=LR;\n";
  out += "  node [fontname=\"sans-serif\"];\n";
  out += "  edge [fontname=\"sans-serif\"];\n";
  // Declare every state so isolated ones still appear; accepting = doublecircle.
  for (const std::string& s : def.states)
    out += "  " + dotQuote(s) +
           " [shape=" + (fsmtext::contains(def.accept, s) ? "doublecircle" : "circle") + "];\n";
  // Initial state: an arrow from a hidden point node.
  if (!def.initial.empty()) {
    out += "  __start [shape=point width=0.12];\n";
    out += "  __start -> " + dotQuote(def.initial) + ";\n";
  }
  for (const fsmdef::Transition& t : def.tr)
    out += "  " + dotQuote(t.from) + " -> " + dotQuote(t.to) + " [label=" + dotQuote(t.sym) +
           "];\n";
  out += "}\n";
  return out;
}

// Serialize the definition to a standalone TikZ picture using the tikz `automata`
// library — the de-facto way to typeset automata in LaTeX papers and coursework.
// States are laid out on a circle and placed with absolute coordinates (so the
// diagram is self-contained and reproducible without a layout pass); the initial
// state carries `initial`, accepting states `accepting`. Parallel transitions
// between the same pair of states are merged into one edge with a joined label
// (matching the canvas); self-loops use `loop above`; a reciprocal pair is bent
// apart. An ε-move is rendered as $\varepsilon$. The required \usepackage /
// \usetikzlibrary lines are emitted as leading comments. Output is pure text —
// no \documentclass — so it drops straight into an existing document body.
inline std::string exportTikz(const fsmdef::FsmDefinition& def) {
  constexpr double kPi = 3.14159265358979323846;
  std::string out;

  out += "% FSM Studio \xE2\x80\x94 TikZ/LaTeX export. Add to your document preamble:\n";
  out += "%   \\usepackage{tikz}\n";
  out += "%   \\usetikzlibrary{automata, positioning, arrows.meta}\n";
  out += "\\begin{tikzpicture}[>={Stealth[round]}, shorten >=1pt, auto, thick,\n";
  out += "                    every state/.style={minimum size=0.9cm}]\n";

  // Stable node name per state (s0, s1, …) — the display label stays the real
  // state name, escaped — and a circular layout in absolute TikZ coordinates so
  // the picture is self-contained (no positioning pass needed to compile).
  std::unordered_map<std::string, std::string> node;
  const int n = static_cast<int>(def.states.size());
  const double radius = n > 1 ? std::max(1.8, 0.45 * n) : 0.0;
  for (int i = 0; i < n; ++i) {
    const std::string& s = def.states[i];
    const std::string id = "s" + std::to_string(i);
    node.insert({s, id});
    const double ang = 2.0 * kPi * i / std::max(1, n) - kPi / 2.0;
    const double x = radius * std::cos(ang);
    const double y = -radius * std::sin(ang);  // TikZ y grows upward; flip for a
                                                // clockwise layout matching JFLAP/DOT
    std::vector<std::string> opts{"state"};
    if (s == def.initial)
      opts.push_back("initial");
    if (fsmtext::contains(def.accept, s))
      opts.push_back("accepting");
    out += "  \\node[" + fsmtext::join(opts, ", ") + "] (" + id + ") at (" +
           std::format("{:.2f}", x) + ", " + std::format("{:.2f}", y) + ") {" + texEsc(s) +
           "};\n";
  }

  // Merge parallel transitions by (from, to), preserving first-seen group order
  // and symbol order (de-duplicated), matching the canvas's single joined label.
  std::vector<std::pair<std::string, std::string>> order;      // group keys in first-seen order
  std::unordered_map<std::string, std::vector<std::string>> syms;  // "from\x1fto" -> symbols
  auto gkey = [](const std::string& f, const std::string& t) { return f + '\x1f' + t; };
  std::set<std::string> pairSet;                               // present (from,to) pairs, for bends
  for (const fsmdef::Transition& t : def.tr) {
    const std::string& f = t.from;
    const std::string& to = t.to;
    const std::string k = gkey(f, to);
    if (!syms.contains(k)) {
      order.push_back({f, to});
      pairSet.insert(k);
    }
    const std::string label = texSym(t.sym);
    if (!fsmtext::contains(syms[k], label))
      syms[k].push_back(label);
  }

  // Look up a node name without inserting (QHash::value default-on-miss).
  auto nodeName = [&](const std::string& s) -> std::string {
    const auto it = node.find(s);
    return it == node.end() ? std::string() : it->second;
  };

  if (!order.empty()) {
    out += "  \\path[->]\n";
    for (std::size_t i = 0; i < order.size(); ++i) {
      const std::string& f = order[i].first;
      const std::string& to = order[i].second;
      const std::string label = fsmtext::join(syms.at(gkey(f, to)), ", ");
      std::string edgeOpt;
      if (f == to)
        edgeOpt = " [loop above]";
      else if (pairSet.contains(gkey(to, f)))
        edgeOpt = " [bend left]";  // reciprocal pair → bend apart
      out += "    (" + nodeName(f) + ") edge" + edgeOpt + " node {" + label + "} (" +
             nodeName(to) + ")" + (i + 1 == order.size() ? ";" : "") + "\n";
    }
  }

  out += "\\end{tikzpicture}\n";
  return out;
}

// Serialize the definition to a JFLAP .jff document (<structure><type>fa</type>…).
// States are given integer ids (their index) and a simple circular layout so JFLAP
// shows a sensible diagram; the initial state carries <initial/>, accepting states
// <final/>. An ε-move is written as an empty <read/>. JFLAP is the de-facto academic
// standard, so this lets material move in and out of FSM Studio.
inline std::string exportJflap(const fsmdef::FsmDefinition& def) {
  constexpr double kPi = 3.14159265358979323846;
  std::ostringstream out;
  out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  out << "<structure>\n";
  out << "  <type>fa</type>\n";
  out << "  <automaton>\n";

  // State id = index in def.states; a simple circular layout so JFLAP shows a
  // sensible diagram (FSM Studio does its own layout on import).
  std::unordered_map<std::string, int> id;
  const int n = static_cast<int>(def.states.size());
  const double cx = 300.0, cy = 300.0, radius = n > 1 ? 200.0 : 0.0;
  for (int i = 0; i < n; ++i) {
    const std::string& s = def.states[i];
    id.insert({s, i});
    const double ang = 2.0 * kPi * i / std::max(1, n) - kPi / 2.0;
    out << "    <state id=\"" << i << "\" name=\"" << xmlEscape(s) << "\">\n";
    out << "      <x>" << std::format("{:.1f}", cx + radius * std::cos(ang)) << "</x>\n";
    out << "      <y>" << std::format("{:.1f}", cy + radius * std::sin(ang)) << "</y>\n";
    if (s == def.initial)
      out << "      <initial/>\n";
    if (fsmtext::contains(def.accept, s))
      out << "      <final/>\n";
    out << "    </state>\n";
  }

  // Resolve a state label to its id without inserting (QHash::value default 0).
  auto idOf = [&](const std::string& s) {
    const auto it = id.find(s);
    return it == id.end() ? 0 : it->second;
  };
  for (const fsmdef::Transition& t : def.tr) {
    out << "    <transition>\n";
    out << "      <from>" << idOf(t.from) << "</from>\n";
    out << "      <to>" << idOf(t.to) << "</to>\n";
    // JFLAP writes an ε-move (λ) as an empty <read/>.
    if (fsmdef::isEpsilon(t.sym))
      out << "      <read/>\n";
    else
      out << "      <read>" << xmlEscape(t.sym) << "</read>\n";
    out << "    </transition>\n";
  }

  out << "  </automaton>\n";
  out << "</structure>\n";
  return out.str();
}

// --- importers --------------------------------------------------------------

// Parse the std::string export form: on("from","sym","to") / on_eps / start /
// accept with string-literal arguments. Empty map if nothing recognisable.
inline std::map<std::string, std::string> importCppString(const std::string& code) {
  auto addUnique = [](std::vector<std::string>& list, const std::string& v) {
    if (!v.empty() && !fsmtext::contains(list, v))
      list.push_back(v);
  };
  std::vector<std::string> states, symbols, accept, trLines;
  std::string initial;

  // on("from", "symbol", "to")  — any receiver/variable, flexible whitespace.
  static const std::regex onRe(
      R"RX(\.\s*on\s*\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\))RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), onRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string f = unescapeCppLit(m[1].str());
    std::string s = unescapeCppLit(m[2].str());
    const std::string t = unescapeCppLit(m[3].str());
    addUnique(states, f);
    addUnique(states, t);
    if (fsmdef::isEpsilon(s))
      s = fsmdef::kEpsilon;  // ε is not an input symbol
    else
      addUnique(symbols, s);
    trLines.push_back(f + ", " + s + ", " + t);
  }
  // on_eps("from", "to")  — an ε-move (reads no input).
  static const std::regex epsRe(
      R"RX(\.\s*on_eps\s*\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\))RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), epsRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string f = unescapeCppLit(m[1].str());
    const std::string t = unescapeCppLit(m[2].str());
    addUnique(states, f);
    addUnique(states, t);
    trLines.push_back(f + ", " + fsmdef::kEpsilon + ", " + t);
  }
  // start("state")
  static const std::regex startRe(R"RX(\.\s*start\s*\(\s*"((?:[^"\\]|\\.)*)"\s*\))RX");
  std::smatch sm;
  if (std::regex_search(code, sm, startRe)) {
    initial = unescapeCppLit(sm[1].str());
    addUnique(states, initial);
  }
  // accept("state")
  static const std::regex accRe(R"RX(\.\s*accept\s*\(\s*"((?:[^"\\]|\\.)*)"\s*\))RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), accRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::string a = unescapeCppLit((*it)[1].str());
    addUnique(accept, a);
    addUnique(states, a);
  }

  std::map<std::string, std::string> out;
  if (trLines.empty() && initial.empty() && accept.empty())
    return out;  // nothing recognisable
  out["symbols"] = fsmtext::join(symbols, ", ");
  out["states"] = fsmtext::join(states, ", ");
  out["transitions"] = fsmtext::join(trLines, "\n");
  out["initial"] = initial;
  out["accept"] = fsmtext::join(accept, ", ");
  return out;
}

// Parse the enum-identity export form: start(State::X) / accept(State::X) /
// on(State::A, Event::b, State::C) / on_eps(State::A, State::C), recovering the
// original display labels from the generated name() tables (falling back to the
// enumerator identifier when a label is absent, e.g. a hand-written file). The
// `enum class State/Event { ... }` declarations seed the full alphabets so
// isolated states and unused symbols survive the round-trip. Empty map if
// nothing recognisable.
inline std::map<std::string, std::string> importCppEnum(const std::string& code) {
  auto addUnique = [](std::vector<std::string>& list, const std::string& v) {
    if (!v.empty() && !fsmtext::contains(list, v))
      list.push_back(v);
  };

  // name() tables:  case State::Ident: return "label";  (and Event::).
  std::unordered_map<std::string, std::string> stateLabel, eventLabel;
  static const std::regex nameRe(
      R"RX(case\s+(State|Event)\s*::\s*(\w+)\s*:\s*return\s+"((?:[^"\\]|\\.)*)")RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), nameRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string ident = m[2].str();
    const std::string label = unescapeCppLit(m[3].str());
    (m[1].str() == "State" ? stateLabel : eventLabel)[ident] = label;
  }
  const auto sLabel = [&](const std::string& id) {
    const auto it = stateLabel.find(id);
    return it == stateLabel.end() ? id : it->second;
  };
  const auto eLabel = [&](const std::string& id) {
    const auto it = eventLabel.find(id);
    return it == eventLabel.end() ? id : it->second;
  };

  std::vector<std::string> states, symbols, accept, trLines;
  std::string initial;

  // enum class State/Event { A, B, ... };  — seed the full alphabets in order.
  static const std::regex enumRe(R"RX(enum\s+class\s+(State|Event)\s*\{([^}]*)\})RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), enumRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const bool isState = m[1].str() == "State";
    for (const std::string& raw : fsmtext::split(m[2].str(), ",", /*trimParts=*/true,
                                                 /*skipEmpty=*/true)) {
      const std::string id = raw;
      if (id.empty())
        continue;
      if (isState)
        addUnique(states, sLabel(id));
      else
        addUnique(symbols, eLabel(id));
    }
  }

  // on(State::A, Event::b, State::C)
  static const std::regex onRe(
      R"RX(\.\s*on\s*\(\s*State::(\w+)\s*,\s*Event::(\w+)\s*,\s*State::(\w+)\s*\))RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), onRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string f = sLabel(m[1].str()), s = eLabel(m[2].str()), t = sLabel(m[3].str());
    addUnique(states, f);
    addUnique(states, t);
    addUnique(symbols, s);
    trLines.push_back(f + ", " + s + ", " + t);
  }
  // on_eps(State::A, State::C)  — an ε-move (reads no input).
  static const std::regex epsRe(
      R"RX(\.\s*on_eps\s*\(\s*State::(\w+)\s*,\s*State::(\w+)\s*\))RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), epsRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string f = sLabel(m[1].str()), t = sLabel(m[2].str());
    addUnique(states, f);
    addUnique(states, t);
    trLines.push_back(f + ", " + fsmdef::kEpsilon + ", " + t);
  }
  // start(State::X)
  static const std::regex startRe(R"RX(\.\s*start\s*\(\s*State::(\w+)\s*\))RX");
  std::smatch sm;
  if (std::regex_search(code, sm, startRe)) {
    initial = sLabel(sm[1].str());
    addUnique(states, initial);
  }
  // accept(State::X)
  static const std::regex accRe(R"RX(\.\s*accept\s*\(\s*State::(\w+)\s*\))RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), accRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::string a = sLabel((*it)[1].str());
    addUnique(accept, a);
    addUnique(states, a);
  }

  std::map<std::string, std::string> out;
  if (trLines.empty() && initial.empty() && accept.empty() && states.empty())
    return out;  // nothing recognisable
  out["symbols"] = fsmtext::join(symbols, ", ");
  out["states"] = fsmtext::join(states, ", ");
  out["transitions"] = fsmtext::join(trLines, "\n");
  out["initial"] = initial;
  out["accept"] = fsmtext::join(accept, ", ");
  return out;
}

// Parse a fsm::dfa / fsm::nfa C++ snippet into {symbols, states, transitions,
// initial, accept}. Accepts either identity form produced by exportCpp: the
// std::string form (quoted labels) and the enum form (State::/Event:: builder
// calls, with the original labels recovered from the generated name() tables).
// Returns an empty map when nothing recognisable is found.
inline std::map<std::string, std::string> importCpp(const std::string& code) {
  // The two export forms are disjoint (string literals vs. State::/Event::
  // enumerators), so try the std::string form first and fall back to the enum
  // form only when it matched nothing.
  const std::map<std::string, std::string> asString = importCppString(code);
  if (!asString.empty())
    return asString;
  return importCppEnum(code);
}

// Parse a Graphviz DOT graph into the same shape. Empty map if nothing matched.
inline std::map<std::string, std::string> importDot(const std::string& code) {
  auto addUnique = [](std::vector<std::string>& list, const std::string& v) {
    if (!v.empty() && !fsmtext::contains(list, v))
      list.push_back(v);
  };
  std::vector<std::string> states, symbols, accept, trLines, startMarkers;
  std::string initial;

  // Node statement: ID [attrs]  (also matches an edge target that carries attrs,
  // which is harmless — those have a label, not a shape).
  static const std::regex nodeRe(
      R"RX(("(?:[^"\\]|\\.)*"|[A-Za-z_][A-Za-z0-9_]*)\s*\[([^\]]*)\])RX");
  static const std::regex dcRe(R"(shape\s*=\s*doublecircle)");
  static const std::regex ptRe(R"(shape\s*=\s*(?:point|none))");
  // Pass 1: node shapes + declared states (in file order), minus start markers.
  for (auto it = std::sregex_iterator(code.begin(), code.end(), nodeRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string id = dotUnquote(m[1].str());
    const std::string attrs = m[2].str();
    if (std::regex_search(attrs, ptRe)) {
      addUnique(startMarkers, id);
      continue;
    }
    if (std::regex_search(attrs, dcRe))
      addUnique(accept, id);
    addUnique(states, id);
  }
  // Pass 2: edges. ID -> ID [attrs]?
  static const std::regex edgeRe(
      R"RX(("(?:[^"\\]|\\.)*"|[A-Za-z_][A-Za-z0-9_]*)\s*->\s*("(?:[^"\\]|\\.)*"|[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[([^\]]*)\])?)RX");
  static const std::regex labelRe(R"RX(label\s*=\s*("(?:[^"\\]|\\.)*"|[^,\]\s]+))RX");
  for (auto it = std::sregex_iterator(code.begin(), code.end(), edgeRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string from = dotUnquote(m[1].str()), to = dotUnquote(m[2].str());
    if (fsmtext::contains(startMarkers, from)) {  // marker -> initial state
      if (initial.empty())
        initial = to;
      addUnique(states, to);
      continue;
    }
    addUnique(states, from);
    addUnique(states, to);
    const std::string attrs = m[3].str();
    std::smatch lm;
    if (std::regex_search(attrs, lm, labelRe)) {
      std::string label = dotUnquote(lm[1].str());
      if (!label.empty()) {
        if (fsmdef::isEpsilon(label))
          label = fsmdef::kEpsilon;  // ε is not an input symbol
        else
          addUnique(symbols, label);
        trLines.push_back(from + ", " + label + ", " + to);
      }
    }
  }

  std::map<std::string, std::string> out;
  if (trLines.empty() && initial.empty() && accept.empty() && states.empty())
    return out;
  out["symbols"] = fsmtext::join(symbols, ", ");
  out["states"] = fsmtext::join(states, ", ");
  out["transitions"] = fsmtext::join(trLines, "\n");
  out["initial"] = initial;
  out["accept"] = fsmtext::join(accept, ", ");
  return out;
}

// Parse a JFLAP .jff document into the same {symbols, states, transitions, initial,
// accept} shape. States are keyed by their id and emitted under their name (falling
// back to "q<id>" when unnamed); Σ is inferred from the transition reads; an empty
// or absent <read> is an ε-move (stored as kEpsilon, not a member of Σ). Layout
// (x/y) is ignored — FSM Studio lays the graph out itself. Empty map if nothing
// recognisable is found.
inline std::map<std::string, std::string> importJflap(const std::string& xml) {
  auto addUnique = [](std::vector<std::string>& list, const std::string& v) {
    if (!v.empty() && !fsmtext::contains(list, v))
      list.push_back(v);
  };

  // State records keyed by id, in document order; plus raw transitions as id
  // triples resolved to names after every state is known (a transition may refer
  // to a state declared later in the file).
  struct St {
    std::string name;
    bool initial = false;
    bool accept = false;
  };
  std::unordered_map<std::string, St> byId;
  std::vector<std::string> idOrder;
  struct Tr {
    std::string from, to, read;
  };
  std::vector<Tr> rawTr;

  // <state id="..." name="..."> ... </state>, scanning the body for <initial/> /
  // <final/> and an optional <name> element (some JFLAP files use it instead of
  // the attribute).
  static const std::regex stateRe(R"RX(<state\b([^>]*)>([\s\S]*?)</state>)RX");
  static const std::regex idAttrRe(R"RX(\bid\s*=\s*"([^"]*)")RX");
  static const std::regex nameAttrRe(R"RX(\bname\s*=\s*"([^"]*)")RX");
  static const std::regex initRe(R"RX(<initial\b)RX");
  static const std::regex finalRe(R"RX(<final\b)RX");
  static const std::regex nameElemRe(R"RX(<name\b[^>]*>([\s\S]*?)</name>)RX");
  for (auto it = std::sregex_iterator(xml.begin(), xml.end(), stateRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::smatch& m = *it;
    const std::string attrs = m[1].str();
    const std::string body = m[2].str();
    std::smatch am;
    std::string sid;
    if (std::regex_search(attrs, am, idAttrRe))
      sid = am[1].str();
    St st;
    std::smatch nm;
    if (std::regex_search(attrs, nm, nameAttrRe))
      st.name = xmlUnescape(nm[1].str());
    if (std::regex_search(body, initRe))
      st.initial = true;
    if (std::regex_search(body, finalRe))
      st.accept = true;
    if (st.name.empty()) {
      std::smatch ne;
      if (std::regex_search(body, ne, nameElemRe))
        st.name = xmlUnescape(fsmtext::trim(ne[1].str()));
    }
    if (sid.empty())
      continue;
    if (st.name.empty())
      st.name = "q" + sid;
    if (!byId.contains(sid))
      idOrder.push_back(sid);
    byId[sid] = st;
  }

  // <transition> ... <from>/<to>/<read> ... </transition>
  static const std::regex transRe(R"RX(<transition\b[^>]*>([\s\S]*?)</transition>)RX");
  static const std::regex fromRe(R"RX(<from\b[^>]*>([\s\S]*?)</from>)RX");
  static const std::regex toRe(R"RX(<to\b[^>]*>([\s\S]*?)</to>)RX");
  static const std::regex readRe(R"RX(<read\b[^>]*>([\s\S]*?)</read>)RX");
  for (auto it = std::sregex_iterator(xml.begin(), xml.end(), transRe), end = std::sregex_iterator();
       it != end; ++it) {
    const std::string body = (*it)[1].str();
    Tr t;
    std::smatch fm, tm, rm;
    if (std::regex_search(body, fm, fromRe))
      t.from = fsmtext::trim(fm[1].str());
    if (std::regex_search(body, tm, toRe))
      t.to = fsmtext::trim(tm[1].str());
    if (std::regex_search(body, rm, readRe))
      t.read = xmlUnescape(fsmtext::trim(rm[1].str()));  // empty => ε
    rawTr.push_back(t);
  }

  std::vector<std::string> states, symbols, accept, trLines;
  std::string initial;
  for (const std::string& sid : idOrder) {
    const St& st = byId.at(sid);
    addUnique(states, st.name);
    if (st.initial && initial.empty())
      initial = st.name;
    if (st.accept)
      addUnique(accept, st.name);
  }
  for (const Tr& t : rawTr) {
    if (!byId.contains(t.from) || !byId.contains(t.to))
      continue;
    const std::string from = byId.at(t.from).name, to = byId.at(t.to).name;
    std::string label = t.read;
    if (label.empty())
      label = fsmdef::kEpsilon;  // empty / absent read is an ε-move
    else
      addUnique(symbols, label);
    trLines.push_back(from + ", " + label + ", " + to);
  }

  std::map<std::string, std::string> out;
  if (trLines.empty() && initial.empty() && accept.empty() && states.empty())
    return out;
  out["symbols"] = fsmtext::join(symbols, ", ");
  out["states"] = fsmtext::join(states, ", ");
  out["transitions"] = fsmtext::join(trLines, "\n");
  out["initial"] = initial;
  out["accept"] = fsmtext::join(accept, ", ");
  return out;
}

}  // namespace fsmcodecs
