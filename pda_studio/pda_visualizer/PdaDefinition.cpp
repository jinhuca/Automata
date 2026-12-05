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

bool parse(const QString& statesCsv, const QString& inputCsv, const QString& stackCsv,
           const QString& transitionsText, const QString& initial, const QString& initialStack,
           const QString& acceptCsv, AcceptMode mode, PdaDefinition& out, QString& error,
           QStringList& warnings) {
  out = PdaDefinition{};
  error.clear();
  warnings.clear();

  out.states = splitList(statesCsv);
  out.inputAlphabet = splitList(inputCsv);
  out.stackAlphabet = splitList(stackCsv);
  out.accept = splitList(acceptCsv);
  out.initial = initial.trimmed();
  out.initialStack = initialStack.trimmed();
  out.acceptMode = mode;

  const QSet<QString> stateSet(out.states.begin(), out.states.end());
  const QSet<QString> inputSet(out.inputAlphabet.begin(), out.inputAlphabet.end());
  QSet<QString> stackSet(out.stackAlphabet.begin(), out.stackAlphabet.end());

  // Parse transition lines.
  const QStringList lines = transitionsText.split(QRegularExpression(QStringLiteral("[;\\n]")));
  int lineNo = 0;
  for(const QString& rawLine : lines) {
    ++lineNo;
    const QString line = rawLine.trimmed();
    if(line.isEmpty()) continue;

    const int arrow = line.indexOf(QStringLiteral("->"));
    if(arrow < 0) {
      warnings << QStringLiteral("line %1: missing '->', skipped: %2").arg(lineNo).arg(line);
      continue;
    }
    const QString lhs = line.left(arrow).trimmed();
    const QString rhs = line.mid(arrow + 2).trimmed();

    const QStringList lcols = lhs.split(QLatin1Char(','));
    if(lcols.size() != 3) {
      warnings << QStringLiteral("line %1: left of '->' needs 'from, input, pop', skipped: %2")
                      .arg(lineNo).arg(line);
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
      warnings << QStringLiteral("line %1: empty from/pop/to, skipped: %2").arg(lineNo).arg(line);
      continue;
    }
    // Infer undeclared names into the respective sets (with a warning).
    if(!stateSet.contains(t.from)) warnings << QStringLiteral("state '%1' not declared").arg(t.from);
    if(!stateSet.contains(t.to)) warnings << QStringLiteral("state '%1' not declared").arg(t.to);
    if(!t.input.isEmpty() && !inputSet.contains(t.input))
      warnings << QStringLiteral("input symbol '%1' not declared").arg(t.input);
    if(!stackSet.contains(t.pop))
      warnings << QStringLiteral("stack symbol '%1' not declared").arg(t.pop);
    for(const QString& s : t.push)
      if(!stackSet.contains(s)) warnings << QStringLiteral("stack symbol '%1' not declared").arg(s);

    out.transitions << t;
  }

  // Fatal checks.
  if(out.initial.isEmpty()) {
    error = QStringLiteral("No initial state set.");
    return false;
  }
  if(out.initialStack.isEmpty()) {
    error = QStringLiteral("No initial stack symbol (Z₀) set.");
    return false;
  }
  if(out.transitions.isEmpty()) {
    error = QStringLiteral("No valid transitions.");
    return false;
  }
  if(out.acceptMode != AcceptMode::EmptyStack && out.accept.isEmpty())
    warnings << QStringLiteral("final-state acceptance selected but no accept states given");

  // Count nondeterminism (same from/input/pop with >1 rule) as an informational note.
  QSet<QString> keys;
  for(const Transition& t : out.transitions) {
    const QString key = t.from + QLatin1Char('|') + t.input + QLatin1Char('|') + t.pop;
    if(keys.contains(key))
      warnings << QStringLiteral("nondeterministic: multiple rules for (%1, %2, %3)")
                      .arg(t.from, t.input.isEmpty() ? QStringLiteral("ε") : t.input, t.pop);
    keys.insert(key);
  }
  return true;
}

}  // namespace pdadef
