#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmhandout.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmhandout.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <string>
#include <vector>
#include "FsmDefinition.h"
#include "FsmAnalyze.h"
#include "text/FsmText.h"

// Assemble a printable "handout" of a machine — the formal definition (and, on
// request, its language properties) laid out as HTML. For classroom/coursework
// handouts (Phase 3 of the workbench roadmap).
//
// Pure std (QString/QTextStream → std::string, the fsmdef model, fsmanalyze), so
// the HTML assembly is unit-testable in isolation. The Qt-only PDF renderer
// (writePdf(), which pulled in QPdfWriter/QImage/QTextDocument) has no std
// equivalent and is intentionally not part of this module; the view-model keeps
// the QtGui rendering step beside its own Qt code and feeds it this HTML.
//
// Header-only (every free function is inline) so the generated twin
// (FsmHandout.h) can be #included by several Qt translation units.
namespace fsmhandout {

// Minimal HTML-entity escape for state/symbol labels placed in the tables.
// Byte-wise over UTF-8 is safe: the escaped characters are ASCII and UTF-8
// continuation/lead bytes are all >= 0x80, so multibyte labels pass through.
inline std::string esc(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (const char c : s) {
    if (c == '&')
      out += "&amp;";
    else if (c == '<')
      out += "&lt;";
    else if (c == '>')
      out += "&gt;";
    else
      out += c;
  }
  return out;
}

inline std::string joinEsc(const std::vector<std::string>& xs) {
  std::vector<std::string> e;
  e.reserve(xs.size());
  for (const std::string& x : xs)
    e.push_back(esc(x));
  return fsmtext::join(e, ", ");
}

inline std::string wordHtml(const std::vector<std::string>& w) {  // ε (empty list) or space-joined symbols
  return w.empty() ? std::string("&epsilon;") : esc(fsmtext::join(w, " "));
}

// Assemble the handout body as HTML: an <h1> title, a placeholder <img> that a
// renderer fills with the diagram, the definition (Σ, states, initial, accepting,
// and a transition table), and — when includeAnalysis is true — a language-property
// summary (type, emptiness, finiteness, minimality, shortest witnesses). Pure.
inline std::string buildHtml(const fsmdef::FsmDefinition& def, const std::string& title,
                             bool includeAnalysis) {
  std::string html;

  html += "<html><body>";
  html += "<h1>";
  html += esc(title.empty() ? std::string("Finite automaton") : title);
  html += "</h1>";

  // The diagram: the renderer binds this resource url to the (scaled) PNG. Left as
  // a plain <img> so the pure HTML stays image-agnostic.
  html += "<p><img src=\"fsm:diagram\"></p>";

  html += "<h2>Definition</h2>";
  html += "<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" width=\"100%\">";
  html += "<tr><td width=\"28%\"><b>Type</b></td><td>";
  html += (def.deterministic ? "DFA (deterministic)" : "NFA (nondeterministic)");
  html += "</td></tr>";
  html += "<tr><td><b>Alphabet &Sigma;</b></td><td>{ " + joinEsc(def.symbols) + " }</td></tr>";
  html += "<tr><td><b>States</b></td><td>{ " + joinEsc(def.states) + " }</td></tr>";
  html += "<tr><td><b>Initial state</b></td><td>" + esc(def.initial) + "</td></tr>";
  html += "<tr><td><b>Accepting states</b></td><td>{ " + joinEsc(def.accept) + " }</td></tr>";
  html += "</table>";

  html += "<h3>Transitions &delta;</h3>";
  html += "<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" width=\"100%\">";
  html +=
      "<tr><th align=\"left\" width=\"34%\">From</th><th align=\"left\" width=\"32%\">On</th>"
      "<th align=\"left\">To</th></tr>";
  for (const fsmdef::Transition& t : def.tr) {
    const std::string& sym = t.sym;
    html += "<tr><td>" + esc(t.from) + "</td><td>";
    html += (fsmdef::isEpsilon(sym) ? std::string("&epsilon;") : esc(sym));
    html += "</td><td>" + esc(t.to) + "</td></tr>";
  }
  if (def.tr.empty())
    html += "<tr><td colspan=\"3\"><i>no transitions</i></td></tr>";
  html += "</table>";

  if (includeAnalysis) {
    const fsmanalyze::Analysis a = fsmanalyze::analyze(def);
    html += "<h2>Language properties</h2>";
    html += "<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" width=\"100%\">";
    html += "<tr><td width=\"28%\"><b>Empty</b></td><td>";
    html += (a.empty ? "yes" : "no");
    html += "</td></tr>";
    html += "<tr><td><b>Size</b></td><td>";
    html += (a.empty ? "&mdash;" : (a.finite ? "finite" : "infinite"));
    html += "</td></tr>";
    html += "<tr><td><b>Accepts everything (&Sigma;*)</b></td><td>";
    html += (a.universalKnown ? (a.universal ? "yes" : "no") : "unknown (too large)");
    html += "</td></tr>";
    if (a.deterministic) {
      html += "<tr><td><b>Total (complete)</b></td><td>";
      html += (a.total ? "yes" : "no");
      html += "</td></tr>";
      html += "<tr><td><b>Minimal</b></td><td>";
      html += (a.minimal ? "yes" : "no");
      html += "</td></tr>";
    }
    html += "<tr><td><b>Shortest accepted</b></td><td>";
    html += (a.hasShortestAccepted ? wordHtml(a.shortestAccepted) : std::string("&mdash;"));
    html += "</td></tr>";
    html += "<tr><td><b>Shortest rejected</b></td><td>";
    html += (a.hasShortestRejected ? wordHtml(a.shortestRejected) : std::string("&mdash;"));
    html += "</td></tr>";
    html += "</table>";
  }

  html += "</body></html>";
  return html;
}

}  // namespace fsmhandout
