#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of derivation.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. derivation.ixx is the source of truth: edit it and re-run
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

// A *derivation*: the step-by-step trace an algorithm records while it runs, so
// the UI can narrate it and highlight the canvas round by round. It is the shared
// scaffold behind every teaching transform — a pure, QObject-free value type that
// each transform fills via an optional out-param. The view-model turns it into a
// QML model (QVariantList) at the display boundary.
//
// One Step is a titled block of Markdown narration plus two optional visuals: a
// small table (columns + rows) and a set of equivalence-class groups to tint on
// the graph. Content only; no logic.
namespace fsmderiv {

struct Step {
  std::string title;   // short heading, e.g. "Refinement round 2"
  std::string detail;  // Markdown narration (rendered like a Knowledge article)
  std::vector<std::string> columns;  // optional table header; empty => no table
  std::vector<std::vector<std::string>> rows;  // table rows, each aligned to `columns`
  // Equivalence-class groups (lists of ORIGINAL state names) to colour on the
  // canvas for this step; the panel assigns a colour per group index.
  std::vector<std::vector<std::string>> classes;
  // Edges to pulse this step; each is a { from, sym, to } triple (QML reads the
  // `sym` field under the key "symbol").
  std::vector<fsmdef::Transition> edges;
};

using Derivation = std::vector<Step>;

}  // namespace fsmderiv
