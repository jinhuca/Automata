#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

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

// Parse the six form fields into a definition. Non-fatal issues (unknown symbols,
// duplicates, malformed lines, missing initial/accept) are appended to `warnings`;
// a fatal problem that prevents building returns false with `error` set.
//
//   transitionsText: lines of  "from, input, pop -> to, push"
//     input  : a single input symbol, or empty / - / e / eps / ε for an epsilon-move
//     pop    : a single stack symbol (required)
//     push   : whitespace-separated stack symbols, top-first; empty / - for pop-only
bool parse(const QString& statesCsv, const QString& inputCsv, const QString& stackCsv,
           const QString& transitionsText, const QString& initial, const QString& initialStack,
           const QString& acceptCsv, AcceptMode mode, PdaDefinition& out, QString& error,
           QStringList& warnings);

}  // namespace pdadef
