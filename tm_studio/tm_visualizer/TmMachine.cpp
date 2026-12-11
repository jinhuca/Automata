#include "TmMachine.h"

#include <QRegularExpression>
#include <QSet>

using tmdef::Move;
using tmdef::Transition;

namespace {
QString key(const QString& state, const QString& read) {
  return state + QLatin1Char('\x1f') + read;
}
}  // namespace

void TmMachine::build(const tmdef::TmDefinition& def) {
  m_def = def;
  m_delta.clear();
  for(const Transition& t : m_def.transitions) m_delta[key(t.from, t.read)].append(t);
  m_built = true;
  setInput(m_input);  // rebuild the start configuration on the current word
}

void TmMachine::clear() {
  m_built = false;
  m_def = tmdef::TmDefinition{};
  m_delta.clear();
  m_input.clear();
  m_recs.clear();
  m_pos = 0;
}

QString TmMachine::cellAt(const Rec& r, long idx) const {
  return r.tape.value(idx, blank());
}

void TmMachine::computeStatus(Rec& r) const {
  if(m_def.accept.contains(r.state)) { r.status = QStringLiteral("accept"); return; }
  if(m_def.reject.contains(r.state)) { r.status = QStringLiteral("reject"); return; }
  const QString read = cellAt(r, r.head);
  if(!m_delta.contains(key(r.state, read))) { r.status = QStringLiteral("stuck"); return; }
  r.status.clear();  // can step
}

void TmMachine::setInput(const QString& word) {
  m_input = word;
  m_recs.clear();
  m_pos = 0;
  if(!m_built) return;

  QStringList tokens;
  const QString trimmed = word.trimmed();
  if(trimmed.contains(QRegularExpression(QStringLiteral("\\s"))))
    tokens = trimmed.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
  else
    for(const QChar c : trimmed) tokens << QString(c);

  Rec start;
  start.start = true;
  start.state = m_def.initial;
  start.head = 0;
  for(int i = 0; i < tokens.size(); ++i)
    if(tokens[i] != blank()) start.tape[i] = tokens[i];
  start.lo = 0;
  start.hi = tokens.isEmpty() ? 0 : tokens.size() - 1;
  computeStatus(start);
  m_recs.push_back(start);
}

bool TmMachine::extend() {
  if(m_recs.isEmpty()) return false;
  const Rec& last = m_recs.back();
  if(!last.status.isEmpty()) return false;  // halted — cannot extend
  if(frontier() >= kStepCap) return false;

  const QString read = cellAt(last, last.head);
  const QList<Transition>& rules = m_delta.value(key(last.state, read));
  if(rules.isEmpty()) return false;  // defensive; status would be "stuck"
  const Transition& t = rules.first();  // DTM: first rule

  Rec next = last;
  next.start = false;
  next.from = last.state;
  next.read = read;
  next.write = t.write;
  next.to = t.to;
  next.move = t.move;

  if(t.write == blank()) next.tape.remove(last.head);
  else next.tape[last.head] = t.write;
  next.head = last.head + (t.move == Move::Left ? -1 : t.move == Move::Right ? 1 : 0);
  next.state = t.to;
  next.lo = qMin(last.lo, next.head);
  next.hi = qMax(last.hi, next.head);

  computeStatus(next);
  if(next.status.isEmpty() && frontier() + 1 >= kStepCap)
    next.status = QStringLiteral("limit");
  m_recs.push_back(next);
  return true;
}

void TmMachine::stepForward() {
  if(!m_built) return;
  if(m_pos + 1 < int(m_recs.size())) { ++m_pos; return; }  // replay
  if(extend()) ++m_pos;                                    // grow the path
}

void TmMachine::stepBack() {
  if(m_pos > 0) --m_pos;
}

void TmMachine::seek(int p) {
  if(!m_built) return;
  if(p < 0) p = 0;
  while(frontier() < p && extend()) { /* grow lazily */ }
  m_pos = qMin(p, frontier());
}

void TmMachine::restart() { m_pos = 0; }

void TmMachine::reset() { setInput(m_input); }

QString TmMachine::current() const {
  return m_recs.isEmpty() ? QString() : cur().state;
}

QString TmMachine::headSymbol() const {
  return m_recs.isEmpty() ? blank() : cellAt(cur(), cur().head);
}

long TmMachine::headPos() const { return m_recs.isEmpty() ? 0 : cur().head; }

QVariantList TmMachine::tapeCells(int pad) const {
  QVariantList out;
  if(m_recs.isEmpty()) return out;
  const Rec& r = cur();
  const long from = qMin(r.lo, r.head) - pad;
  const long to = qMax(r.hi, r.head) + pad;
  for(long i = from; i <= to; ++i) {
    QVariantMap m;
    m[QStringLiteral("sym")] = cellAt(r, i);
    m[QStringLiteral("index")] = double(i);
    m[QStringLiteral("head")] = (i == r.head);
    out << m;
  }
  return out;
}

QString TmMachine::tapeFromHead() const {
  if(m_recs.isEmpty()) return QString();
  const Rec& r = cur();
  QString s;
  for(long i = r.head; i <= r.hi; ++i) s += cellAt(r, i);
  return s;
}

QString TmMachine::tapeOf(const Rec& r) const {
  QString s;
  for(long i = r.lo; i <= r.hi; ++i) s += cellAt(r, i);
  while(!s.isEmpty() && s.startsWith(blank())) s.remove(0, 1);
  while(!s.isEmpty() && s.endsWith(blank())) s.chop(1);
  return s;
}

QString TmMachine::tapeString() const {
  return m_recs.isEmpty() ? QString() : tapeOf(cur());
}

QVariantList TmMachine::availableMoves() const {
  QVariantList out;
  if(m_recs.isEmpty()) return out;
  const Rec& r = cur();
  if(!r.status.isEmpty()) return out;
  const QString read = cellAt(r, r.head);
  for(const Transition& t : m_delta.value(key(r.state, read))) {
    QVariantMap m;
    m[QStringLiteral("read")] = t.read;
    m[QStringLiteral("write")] = t.write;
    m[QStringLiteral("move")] = tmdef::moveToString(t.move);
    m[QStringLiteral("to")] = t.to;
    m[QStringLiteral("label")] = tmdef::TmDefinition::label(t);
    out << m;
  }
  return out;
}

QStringList TmMachine::path() const {
  QStringList p;
  for(int i = 0; i <= m_pos && i < int(m_recs.size()); ++i) p << m_recs[i].state;
  return p;
}

QString TmMachine::lastFrom() const { return m_pos > 0 ? cur().from : QString(); }
QString TmMachine::lastRead() const { return m_pos > 0 ? cur().read : QString(); }
QString TmMachine::lastTo() const { return m_pos > 0 ? cur().to : QString(); }

bool TmMachine::accepts(const QString& word) const {
  return run(word).status == QStringLiteral("accept");
}

TmMachine::Outcome TmMachine::run(const QString& word) const {
  if(!m_built) return {QStringLiteral("stuck"), 0};
  TmMachine sim;
  sim.m_def = m_def;
  sim.m_delta = m_delta;
  sim.m_built = true;
  sim.setInput(word);
  while(sim.extend()) { /* run to halt or the step cap */ }
  return {sim.m_recs.back().status, sim.frontier(), sim.tapeOf(sim.m_recs.back())};
}

QVariantList TmMachine::recordedSteps() const {
  QVariantList out;
  for(int i = 0; i <= m_pos && i < int(m_recs.size()); ++i) {
    const Rec& r = m_recs[i];
    QVariantMap m;
    m[QStringLiteral("index")] = i;
    m[QStringLiteral("state")] = r.state;
    m[QStringLiteral("head")] = double(r.head);
    m[QStringLiteral("status")] = r.status;
    if(r.start) {
      m[QStringLiteral("start")] = true;
    } else {
      m[QStringLiteral("from")] = r.from;
      m[QStringLiteral("read")] = r.read;
      m[QStringLiteral("write")] = r.write;
      m[QStringLiteral("move")] = tmdef::moveToString(r.move);
      m[QStringLiteral("to")] = r.to;
    }
    // A compact tape snapshot (written extent), with the head cell bracketed.
    QString tape;
    for(long j = r.lo; j <= r.hi; ++j) {
      const QString c = cellAt(r, j);
      tape += (j == r.head) ? (QStringLiteral("[") + c + QStringLiteral("]")) : c;
    }
    m[QStringLiteral("tape")] = tape;

    // The two halves of the instantaneous description α q β: `left` is the tape left
    // of the head, `right` is the tape from the head rightwards (its first symbol is
    // the one under the head). Trailing blanks on the right and leading blanks on the
    // left are trimmed cosmetically; the head cell is always kept.
    QString left, right;
    for(long j = r.lo; j < r.head; ++j) left += cellAt(r, j);
    for(long j = r.head; j <= r.hi; ++j) right += cellAt(r, j);
    while(!left.isEmpty() && left.startsWith(blank())) left.remove(0, 1);
    while(right.size() > 1 && right.endsWith(blank())) right.chop(1);
    m[QStringLiteral("left")] = left;
    m[QStringLiteral("right")] = right;
    out << m;
  }
  return out;
}
