#include "PdaDefinition.h"

#include <QRegularExpression>
#include <QSet>

namespace pdadef {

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

bool isEpsilonToken(const QString& s) {
  const QString t = s.trimmed();
  return t.isEmpty() || t == QStringLiteral("-") || t == QStringLiteral("e") ||
         t == QStringLiteral("eps") || t == QStringLiteral("ε") || t == QStringLiteral("epsilon");
}

}  // namespace

QString PdaDefinition::label(const Transition& t) {
  const QString in = t.input.isEmpty() ? QStringLiteral("ε") : t.input;
  const QString push = t.push.isEmpty() ? QStringLiteral("ε") : t.push.join(QString());
  return QStringLiteral("%1 , %2 → %3").arg(in, t.pop, push);
}

QVariantList PdaDefinition::transitionsVariant() const {
  QVariantList list;
  for(const Transition& t : transitions) {
    QVariantMap m;
    m[QStringLiteral("from")] = t.from;
    m[QStringLiteral("input")] = t.input;
    m[QStringLiteral("pop")] = t.pop;
    m[QStringLiteral("to")] = t.to;
    m[QStringLiteral("push")] = t.push.join(QStringLiteral(" "));
    m[QStringLiteral("label")] = label(t);
    list << m;
  }
  return list;
}

ParseResult parseDefinition(const QString& statesCsv, const QString& inputCsv,
                            const QString& stackCsv, const QString& transitionsText,
                            const QString& initial, const QString& initialStack,
                            const QString& acceptCsv, AcceptMode mode, bool strict) {
  ParseResult r;
  PdaDefinition& out = r.def;

  out.states = splitList(statesCsv);
  out.inputAlphabet = splitList(inputCsv);
  out.stackAlphabet = splitList(stackCsv);
  out.accept = splitList(acceptCsv);
  out.initial = initial.trimmed();
  out.initialStack = initialStack.trimmed();
  out.acceptMode = mode;

  const QSet<QString> stateSet(out.states.begin(), out.states.end());
  const QSet<QString> inputSet(out.inputAlphabet.begin(), out.inputAlphabet.end());
  const QSet<QString> stackSet(out.stackAlphabet.begin(), out.stackAlphabet.end());

  // Record a diagnostic on a given 0-based line and mirror its text into warnings.
  auto diag = [&r](int line, bool error, const QString& msg) {
    r.warnings << msg;
    r.diagnostics.push_back(Diagnostic{QStringLiteral("transitions"), line, error, msg});
  };
  // Advisory-only note (no line association).
  auto note = [&r](const QString& msg) { r.warnings << msg; };

  // Parse transition lines. We iterate by NEWLINE so a diagnostic's `line` matches
  // the editor's QTextDocument block number; a ';' still separates several rules on
  // one visual line (they share that line's index).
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
      if(lcols.size() != 3) {
        diag(lineIdx, true,
             QStringLiteral("line %1: left of '->' needs 'from, input, pop', skipped: %2")
                 .arg(lineIdx + 1).arg(line));
        continue;
      }
      Transition t;
      t.from = lcols[0].trimmed();
      t.input = isEpsilonToken(lcols[1]) ? QString() : lcols[1].trimmed();
      t.pop = lcols[2].trimmed();

      // RHS: first comma-separated field is the destination; the rest is the push.
      const int comma = rhs.indexOf(QLatin1Char(','));
      QString toField = comma < 0 ? rhs : rhs.left(comma).trimmed();
      QString pushField = comma < 0 ? QString() : rhs.mid(comma + 1).trimmed();
      t.to = toField;
      if(!isEpsilonToken(pushField))
        t.push = pushField.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);

      if(t.from.isEmpty() || t.pop.isEmpty() || t.to.isEmpty()) {
        diag(lineIdx, true,
             QStringLiteral("line %1: empty from/pop/to, skipped: %2").arg(lineIdx + 1).arg(line));
        continue;
      }
      // Infer undeclared names (advisory): mark the line amber.
      if(!stateSet.contains(t.from))
        diag(lineIdx, false, QStringLiteral("state '%1' not declared").arg(t.from));
      if(!stateSet.contains(t.to))
        diag(lineIdx, false, QStringLiteral("state '%1' not declared").arg(t.to));
      if(!t.input.isEmpty() && !inputSet.contains(t.input))
        diag(lineIdx, false, QStringLiteral("input symbol '%1' not declared").arg(t.input));
      if(!stackSet.contains(t.pop))
        diag(lineIdx, false, QStringLiteral("stack symbol '%1' not declared").arg(t.pop));
      for(const QString& s : t.push)
        if(!stackSet.contains(s))
          diag(lineIdx, false, QStringLiteral("stack symbol '%1' not declared").arg(s));

      out.transitions << t;
    }
  }

  // Fatal checks.
  if(out.initial.isEmpty()) {
    r.error = QStringLiteral("No initial state set.");
    return r;
  }
  if(out.initialStack.isEmpty()) {
    r.error = QStringLiteral("No initial stack symbol (Z₀) set.");
    return r;
  }
  if(out.transitions.isEmpty()) {
    r.error = QStringLiteral("No valid transitions.");
    return r;
  }
  if(out.acceptMode != AcceptMode::EmptyStack && out.accept.isEmpty())
    note(QStringLiteral("final-state acceptance selected but no accept states given"));

  // Count nondeterminism (same from/input/pop with >1 rule) as an informational note.
  QSet<QString> keys;
  for(const Transition& t : out.transitions) {
    const QString key = t.from + QLatin1Char('|') + t.input + QLatin1Char('|') + t.pop;
    if(keys.contains(key))
      note(QStringLiteral("nondeterministic: multiple rules for (%1, %2, %3)")
               .arg(t.from, t.input.isEmpty() ? QStringLiteral("ε") : t.input, t.pop));
    keys.insert(key);
  }

  // Strict mode: promote per-line warnings to blocking errors so inferred/soft
  // issues fail the build instead of being tolerated. Advisory notes without a
  // line (e.g. nondeterminism, which is normal for an NPDA) are left alone.
  if(strict) {
    int promoted = 0;
    for(Diagnostic& d : r.diagnostics) {
      if(!d.error) { d.error = true; ++promoted; }
    }
    if(r.error.isEmpty() && promoted > 0)
      r.error = QStringLiteral("Strict mode: %1 issue(s) flagged on the transition lines — "
                               "fix them or switch to Permissive.").arg(promoted);
  }
  return r;
}

}  // namespace pdadef
