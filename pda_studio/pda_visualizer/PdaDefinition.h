#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

#include <vector>

// Parsed, validated PDA definition produced from the form text. Pure data + a
// static parser; no Qt object, no domain execution (that is PdaMachine's job).
namespace pdadef {

// Acceptance criterion, kept in sync with pda::accept_mode (0/1/2).
enum class AcceptMode { FinalState = 0, EmptyStack = 1, Either = 2 };

// One transition rule: read `input` (empty => epsilon), pop `pop`, go to `to`,
// push `push` (top-first list; empty => pop only).
struct Transition {
  QString from;
  QString input;  // empty string == epsilon
  QString pop;
  QString to;
  QStringList push;  // push.first() ends on top of the stack
};

struct PdaDefinition {
  QStringList states;
  QStringList inputAlphabet;
  QStringList stackAlphabet;
  QStringList accept;
  QString initial;
  QString initialStack;
  AcceptMode acceptMode = AcceptMode::FinalState;
  QList<Transition> transitions;

  // A compact "a , Z -> A Z" style label for a transition (epsilon shown as ε,
  // pop-only shown as ε on the push side).
  static QString label(const Transition& t);

  // As QVariantList of maps { from, input, pop, to, push (string), label } for QML.
  QVariantList transitionsVariant() const;
};

// A located diagnostic: which 0-based line of the transitions field an issue sits
// on, and whether it is blocking (an error, red) or advisory (a warning, amber).
// `line` matches the QTextDocument block number (one block per newline) so the
// Build editor's LineHighlighter can underline the offending line; `message` is
// the same text as the matching `warnings` entry.
struct Diagnostic {
  QString field;  // currently always "transitions"
  int line = -1;  // 0-based line index within the transitions text
  bool error = false;
  QString message;
};

// Outcome of a parse: the (possibly augmented) definition, non-fatal warnings
// (unknown symbols, duplicates, malformed lines, missing accept), a fatal error
// that blocks building the machine (empty when the parse is OK), and per-line
// diagnostics for the transitions field.
struct ParseResult {
  PdaDefinition def;
  QStringList warnings;
  QString error;
  std::vector<Diagnostic> diagnostics;
};

// Parse the six form fields into a ParseResult.
//
//   transitionsText: lines of  "from, input, pop -> to, push" (';' also separates
//     rules on one visual line; diagnostics are reported per newline-indexed line)
//     input  : a single input symbol, or empty / - / e / eps / ε for an epsilon-move
//     pop    : a single stack symbol (required)
//     push   : whitespace-separated stack symbols, top-first; empty / - for pop-only
// strict: when true, every per-line warning is promoted to a blocking error (so an
// undeclared name / malformed or duplicate rule fails the build instead of being
// inferred-and-warned). Permissive (false, the default) keeps the lenient behaviour.
ParseResult parseDefinition(const QString& statesCsv, const QString& inputCsv,
                            const QString& stackCsv, const QString& transitionsText,
                            const QString& initial, const QString& initialStack,
                            const QString& acceptCsv, AcceptMode mode, bool strict = false);

}  // namespace pdadef
