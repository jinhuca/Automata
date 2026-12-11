#include "TmDefinition.h"

#include <QRegularExpression>
#include <QSet>

namespace tmdef {

namespace {

// Split on commas or newlines, trim, drop blanks, de-duplicate (keeping order).
QStringList splitList(const QString& text) {
  QStringList out;
  QSet<QString> seen;
  const QStringList raw = text.split(QRegularExpression(QStringLiteral("[,\\n]")));
  for(const QString& r : raw) {
    const QString s = r.trimmed();
    if(s.isEmpty() || seen.contains(s)) continue;
    seen.insert(s);
    out << s;
  }
  return out;
}

}  // namespace

QString moveToString(Move m) {
  switch(m) {
    case Move::Left: return QStringLiteral("L");
    case Move::Right: return QStringLiteral("R");
    case Move::Stay: return QStringLiteral("S");
  }
  return QStringLiteral("S");
}

bool parseMove(const QString& s, Move* out) {
  const QString t = s.trimmed().toUpper();
  if(t == QStringLiteral("L") || t == QStringLiteral("LEFT") || t == QStringLiteral("<")) {
    *out = Move::Left;
    return true;
  }
  if(t == QStringLiteral("R") || t == QStringLiteral("RIGHT") || t == QStringLiteral(">")) {
    *out = Move::Right;
    return true;
  }
  if(t == QStringLiteral("S") || t == QStringLiteral("STAY") || t == QStringLiteral("-") ||
     t == QStringLiteral("N") || t == QStringLiteral(".")) {
    *out = Move::Stay;
    return true;
  }
  return false;
}

QString TmDefinition::label(const Transition& t) {
  return QStringLiteral("%1 → %2 , %3").arg(t.read, t.write, moveToString(t.move));
}

QVariantList TmDefinition::transitionsVariant() const {
  QVariantList list;
  for(const Transition& t : transitions) {
    QVariantMap m;
    m[QStringLiteral("from")] = t.from;
    m[QStringLiteral("read")] = t.read;
    m[QStringLiteral("to")] = t.to;
    m[QStringLiteral("write")] = t.write;
    m[QStringLiteral("move")] = moveToString(t.move);
    m[QStringLiteral("label")] = label(t);
    list << m;
  }
  return list;
}

ParseResult parseDefinition(const QString& statesCsv, const QString& inputCsv,
                            const QString& tapeCsv, const QString& blank,
                            const QString& transitionsText, const QString& initial,
                            const QString& acceptCsv, const QString& rejectCsv,
                            bool strict) {
  ParseResult r;
  TmDefinition& out = r.def;

  out.states = splitList(statesCsv);
  out.inputAlphabet = splitList(inputCsv);
  out.tapeAlphabet = splitList(tapeCsv);
  out.accept = splitList(acceptCsv);
  out.reject = splitList(rejectCsv);
  out.initial = initial.trimmed();
  out.blank = blank.trimmed().isEmpty() ? QStringLiteral("_") : blank.trimmed();

  // The tape alphabet always contains the blank and every input symbol; augment it
  // (quietly) so the simulator never trips over an undeclared-but-obvious symbol.
  auto ensureTape = [&out](const QString& s) {
    if(!s.isEmpty() && !out.tapeAlphabet.contains(s)) out.tapeAlphabet << s;
  };
  ensureTape(out.blank);
  for(const QString& s : out.inputAlphabet) ensureTape(s);

  const QSet<QString> stateSet(out.states.begin(), out.states.end());
  const QSet<QString> tapeSet(out.tapeAlphabet.begin(), out.tapeAlphabet.end());

  auto diag = [&r](int line, bool error, const QString& msg) {
    r.warnings << msg;
    r.diagnostics.push_back(Diagnostic{QStringLiteral("transitions"), line, error, msg});
  };
  auto note = [&r](const QString& msg) { r.warnings << msg; };

  // Parse transition lines. Iterate by NEWLINE so a diagnostic's `line` matches the
  // editor's block number; a ';' still separates several rules on one visual line.
  const QStringList docLines = transitionsText.split(QLatin1Char('\n'));
  for(int lineIdx = 0; lineIdx < docLines.size(); ++lineIdx) {
    const QStringList rules = docLines[lineIdx].split(QLatin1Char(';'));
    for(const QString& rawRule : rules) {
      const QString line = rawRule.trimmed();
      if(line.isEmpty()) continue;

      const int arrow = line.indexOf(QStringLiteral("->"));
      if(arrow < 0) {
        diag(lineIdx, true, QStringLiteral("line %1: missing '->', skipped: %2")
                                .arg(lineIdx + 1).arg(line));
        continue;
      }
      const QString lhs = line.left(arrow).trimmed();
      const QString rhs = line.mid(arrow + 2).trimmed();

      const QStringList lcols = lhs.split(QLatin1Char(','));
      if(lcols.size() != 2) {
        diag(lineIdx, true,
             QStringLiteral("line %1: left of '->' needs 'from, read', skipped: %2")
                 .arg(lineIdx + 1).arg(line));
        continue;
      }
      const QStringList rcols = rhs.split(QLatin1Char(','));
      if(rcols.size() != 3) {
        diag(lineIdx, true,
             QStringLiteral("line %1: right of '->' needs 'to, write, move', skipped: %2")
                 .arg(lineIdx + 1).arg(line));
        continue;
      }

      Transition t;
      t.from = lcols[0].trimmed();
      t.read = lcols[1].trimmed();
      t.to = rcols[0].trimmed();
      t.write = rcols[1].trimmed();
      const QString moveTok = rcols[2].trimmed();
      if(!parseMove(moveTok, &t.move)) {
        diag(lineIdx, true,
             QStringLiteral("line %1: move must be L/R/S, got '%2', skipped: %3")
                 .arg(lineIdx + 1).arg(moveTok, line));
        continue;
      }
      // '_' is always accepted as the blank; normalise it to the chosen blank symbol.
      if(t.read == QStringLiteral("_")) t.read = out.blank;
      if(t.write == QStringLiteral("_")) t.write = out.blank;

      if(t.from.isEmpty() || t.read.isEmpty() || t.to.isEmpty() || t.write.isEmpty()) {
        diag(lineIdx, true,
             QStringLiteral("line %1: empty from/read/to/write, skipped: %2")
                 .arg(lineIdx + 1).arg(line));
        continue;
      }
      // Infer undeclared names (advisory): mark the line amber.
      if(!stateSet.contains(t.from))
        diag(lineIdx, false, QStringLiteral("state '%1' not declared").arg(t.from));
      if(!stateSet.contains(t.to))
        diag(lineIdx, false, QStringLiteral("state '%1' not declared").arg(t.to));
      if(!tapeSet.contains(t.read))
        diag(lineIdx, false, QStringLiteral("tape symbol '%1' not declared").arg(t.read));
      if(!tapeSet.contains(t.write))
        diag(lineIdx, false, QStringLiteral("tape symbol '%1' not declared").arg(t.write));

      out.transitions << t;
    }
  }

  // Fatal checks.
  if(out.initial.isEmpty()) {
    r.error = QStringLiteral("No initial state set.");
    return r;
  }
  if(out.transitions.isEmpty()) {
    r.error = QStringLiteral("No valid transitions.");
    return r;
  }
  if(out.accept.isEmpty())
    note(QStringLiteral("no accept state given — the machine can never accept"));

  // A state used as both accept and reject is contradictory.
  for(const QString& s : out.accept)
    if(out.reject.contains(s))
      note(QStringLiteral("state '%1' is both accepting and rejecting").arg(s));

  // Determinism: more than one rule for the same (from, read) breaks the DTM
  // contract. The simulator takes the first such rule; warn so the author knows.
  QSet<QString> keys;
  for(const Transition& t : out.transitions) {
    const QString key = t.from + QLatin1Char('\x1f') + t.read;
    if(keys.contains(key))
      note(QStringLiteral("nondeterministic: multiple rules for (%1, reading %2) — "
                          "the first is used").arg(t.from, t.read));
    keys.insert(key);
  }

  // Strict mode: promote per-line warnings to blocking errors.
  if(strict) {
    int promoted = 0;
    for(Diagnostic& d : r.diagnostics)
      if(!d.error) { d.error = true; ++promoted; }
    if(r.error.isEmpty() && promoted > 0)
      r.error = QStringLiteral("Strict mode: %1 issue(s) flagged on the transition lines — "
                               "fix them or switch to Permissive.").arg(promoted);
  }
  return r;
}

}  // namespace tmdef
