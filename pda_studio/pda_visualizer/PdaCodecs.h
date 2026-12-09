#pragma once

#include <QString>
#include <QVariantMap>

#include "PdaDefinition.h"

// Text codecs for the PDA definition: C++ (pda::npda, with std::string or generated
// enum-class identity types) and Graphviz DOT.
//
// These are pure string<->model transforms with no dependency on PdaViewModel or
// any QObject, so they live in their own translation unit and can be unit-tested
// directly. The view-model's Q_INVOKABLE methods are thin forwards onto these.
// They operate on the shared pdadef::PdaDefinition model. Mirrors
// fsm_visualizer's fsmcodecs.
namespace pdacodecs {

// Identity typing for the generated C++. pda::npda is generic over copyable,
// totally-ordered State/Input/Stack; this picks which concrete identity types the
// export instantiates it with:
//   String — std::string labels (default; always valid for any label text).
//   Enum   — generated `enum class State / Input / Stack`, each label sanitised to
//            a unique C++ identifier with a name() table preserving the display
//            label. importCpp() reads the String form back (quoted labels).
enum class CppIdentity { String, Enum };

// Serialize the definition to compilable C++ that builds a pda::npda, using the
// requested identity typing.
QString exportCpp(const pdadef::PdaDefinition& def, CppIdentity identity = CppIdentity::String);

// Serialize the definition to a Graphviz DOT digraph (one edge per transition,
// label "input, pop → push"; accepting states doublecircle; initial state marked).
QString exportDot(const pdadef::PdaDefinition& def);

// Parse a pda::npda C++ snippet (the std::string form produced by exportCpp) into
// a form field-map { states, input, stack, transitions, initial, initialStack,
// accept, acceptMode }. Returns an empty map when nothing recognisable is found.
QVariantMap importCpp(const QString& code);

}  // namespace pdacodecs
