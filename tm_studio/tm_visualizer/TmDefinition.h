#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

#include <vector>

// Parsed, validated Turing-machine definition produced from the form text. Pure
// data + a static parser; no Qt object, no domain execution (that is TmMachine's
// job). This studio models a DETERMINISTIC single-tape TM: one move per
// (state, read symbol), one two-way infinite tape, one blank symbol, and explicit
// accepting / rejecting halting states.
namespace tmdef {

// Head motion for a transition: Left, Right or Stay (no move).
enum class Move { Left, Right, Stay };

QString moveToString(Move m);          // "L" / "R" / "S"
bool parseMove(const QString& s, Move* out);  // accepts l/r/s, left/right/stay, <,>,-

// One transition rule: in state `from` reading `read`, write `write`, move the
// head `move` and enter state `to`.
struct Transition {
  QString from;
  QString read;
  QString to;
  QString write;
  Move move = Move::Stay;
};

struct TmDefinition {
  QStringList states;
  QStringList inputAlphabet;  // Σ — symbols allowed in the initial input word
  QStringList tapeAlphabet;   // Γ — all symbols that may appear on the tape (⊇ Σ ∪ {blank})
  QString blank = QStringLiteral("_");  // the single blank symbol
  QStringList accept;         // accepting halt states
  QStringList reject;         // rejecting halt states
  QString initial;
  QList<Transition> transitions;

  // A compact "r → w , M" style label for a transition (shows the move letter).
  static QString label(const Transition& t);

  // As QVariantList of maps { from, read, to, write, move, label } for QML
  // (the 2D/3D graph binds from/to/label; the others drive tooltips / export).
  QVariantList transitionsVariant() const;
};

// A located diagnostic on a 0-based line of the transitions field. `line` matches
// the QTextDocument block number so the Build editor's LineHighlighter can
// underline the offending line (error = red, warning = amber).
struct Diagnostic {
  QString field;  // currently always "transitions"
  int line = -1;  // 0-based line index within the transitions text
  bool error = false;
  QString message;
};

// Outcome of a parse: the (possibly augmented) definition, non-fatal warnings,
// a fatal error that blocks building (empty when OK), and per-line diagnostics.
struct ParseResult {
  TmDefinition def;
  QStringList warnings;
  QString error;
  std::vector<Diagnostic> diagnostics;
};

// Parse the form fields into a ParseResult.
//
//   transitionsText: lines of  "from, read -> to, write, move"  (';' also
//     separates rules on one visual line; diagnostics are reported per
//     newline-indexed line)
//     read / write : a single tape symbol (the blank symbol, or '_', denotes blank)
//     move         : L / R / S  (also left/right/stay, <, >, -)
// strict: when true, every per-line warning is promoted to a blocking error.
ParseResult parseDefinition(const QString& statesCsv, const QString& inputCsv,
                            const QString& tapeCsv, const QString& blank,
                            const QString& transitionsText, const QString& initial,
                            const QString& acceptCsv, const QString& rejectCsv,
                            bool strict = false);

}  // namespace tmdef
