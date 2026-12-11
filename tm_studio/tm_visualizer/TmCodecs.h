#pragma once

#include <QString>
#include <QVariantMap>

#include "TmDefinition.h"

// Text codecs for the TM definition: C++ (a plain transition-rule table) and
// Graphviz DOT.
//
// These are pure string<->model transforms with no dependency on TmViewModel or
// any QObject, so they live in their own translation unit and can be unit-tested
// directly. The view-model's Q_INVOKABLE methods are thin forwards onto these.
// Mirrors fsm_visualizer's fsmcodecs.
namespace tmcodecs {

// Serialize the definition to compilable C++: a `TmRule` table plus a metadata
// comment header (states / alphabets / blank / initial / accept / reject) that
// importCpp() reads back. With withEnum = true an `enum class State` documenting
// the states is prepended (the rule table still uses string literals, so the
// round-trip is unaffected).
QString exportCpp(const tmdef::TmDefinition& def, bool withEnum = false);

// Serialize the definition to a Graphviz DOT digraph: one edge per transition,
// label "read → write, move"; accepting states doublecircle, rejecting states
// filled, the initial state marked by an incoming arrow.
QString exportDot(const tmdef::TmDefinition& def);

// Parse a C++ snippet produced by exportCpp into a form field-map { states, input,
// tape, blank, transitions, initial, accept, reject }. Returns an empty map when
// nothing recognisable is found.
QVariantMap importCpp(const QString& code);

}  // namespace tmcodecs
