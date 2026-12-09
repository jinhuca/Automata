#include "PdaMachine.h"

namespace {

std::string s(const QString& q) { return q.toStdString(); }
QString q(const std::string& s) { return QString::fromStdString(s); }

// Human-readable label matching PdaDefinition::label for a live rule.
QString ruleLabel(const PdaMachine::Rule& r) {
  const QString in = r.is_epsilon() ? QStringLiteral("ε") : q(*r.input);
  QString push;
  for(const auto& c : r.push) push += q(c);
  if(push.isEmpty()) push = QStringLiteral("ε");
  return QStringLiteral("%1 , %2 → %3").arg(in, q(r.top), push);
}

}  // namespace

void PdaMachine::build(const pdadef::PdaDefinition& def) {
  m_npda = Npda{};
  m_npda.start(s(def.initial)).startStack(s(def.initialStack));
  m_npda.acceptingBy(static_cast<pda::accept_mode>(static_cast<int>(def.acceptMode)));
  for(const QString& a : def.accept) m_npda.accept(s(a));
  for(const pdadef::Transition& t : def.transitions) {
    std::vector<std::string> push;
    for(const QString& p : t.push) push.push_back(s(p));
    if(t.input.isEmpty())
      m_npda.onEps(s(t.from), s(t.pop), s(t.to), push);
    else
      m_npda.on(s(t.from), s(t.input), s(t.pop), s(t.to), push);
  }
  m_npda.subscribe([this](const Rule& r) {
    if(m_log && !m_replaying)
      m_log(QStringLiteral("%1 : %2").arg(q(r.from), ruleLabel(r)) +
            QStringLiteral(" → ") + q(r.to));
  });
  m_built = true;
  m_input.clear();
  m_moveLog.clear();
  m_pos = 0;
  m_npda.reset();
  m_path = QStringList{current()};
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  refresh();
}

void PdaMachine::setInput(const QStringList& word) {
  if(!m_built) return;
  m_input.clear();
  for(const QString& w : word) m_input.push_back(s(w));
  m_moveLog.clear();
  m_pos = 0;
  m_npda.reset(m_input);
  m_path = QStringList{current()};
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  refresh();
}

bool PdaMachine::applyRule(const Rule& r) {
  const QString from = current();
  if(!m_npda.step(r)) return false;
  m_lastFrom = from;
  m_lastInput = r.is_epsilon() ? QString() : q(*r.input);
  m_lastTo = current();
  m_path << m_lastTo;
  ++m_pos;
  refresh();
  return true;
}

bool PdaMachine::stepIndex(int index) {
  if(!m_built || index < 0 || index >= static_cast<int>(m_lastAvailable.size())) return false;
  const Rule r = m_lastAvailable[static_cast<std::size_t>(index)];
  // Branching: a new move chosen while behind the recorded frontier discards the
  // old future.
  if(m_pos < static_cast<int>(m_moveLog.size()))
    m_moveLog.resize(static_cast<std::size_t>(m_pos));
  if(!applyRule(r)) return false;
  m_moveLog.push_back(r);
  return true;
}

bool PdaMachine::seek(int target) {
  if(!m_built) return false;
  target = qBound(0, target, static_cast<int>(m_moveLog.size()));
  m_replaying = true;
  m_npda.reset(m_input);
  m_pos = 0;
  m_path = QStringList{current()};
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  for(int i = 0; i < target; ++i) applyRule(m_moveLog[static_cast<std::size_t>(i)]);
  m_replaying = false;
  refresh();
  return true;
}

void PdaMachine::reset() {
  if(!m_built) return;
  m_moveLog.clear();
  m_pos = 0;
  m_npda.reset(m_input);
  m_path = QStringList{current()};
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  refresh();
}

QVariantList PdaMachine::recordedSteps() {
  QVariantList out;
  if(!m_built) return out;
  const int saved = m_pos;
  const int total = static_cast<int>(m_moveLog.size());

  seek(0);
  QVariantMap start;
  start[QStringLiteral("kind")] = QStringLiteral("start");
  start[QStringLiteral("state")] = current();
  start[QStringLiteral("stack")] = m_stack.join(QLatin1Char(' '));
  start[QStringLiteral("remaining")] = m_remaining.join(QString());
  out << start;

  for(int i = 0; i < total; ++i) {
    const Rule r = m_moveLog[static_cast<std::size_t>(i)];
    QVariantMap m;
    m[QStringLiteral("kind")] = QStringLiteral("step");
    m[QStringLiteral("from")] = current();
    m[QStringLiteral("input")] = r.is_epsilon() ? QString() : q(*r.input);
    m[QStringLiteral("pop")] = q(r.top);
    QStringList push;
    for(const auto& c : r.push) push << q(c);
    m[QStringLiteral("push")] = push.join(QStringLiteral(" "));
    m[QStringLiteral("label")] = ruleLabel(r);
    seek(i + 1);
    m[QStringLiteral("to")] = current();
    m[QStringLiteral("stack")] = m_stack.join(QLatin1Char(' '));
    m[QStringLiteral("remaining")] = m_remaining.join(QString());
    out << m;
  }

  seek(saved);
  return out;
}

void PdaMachine::clear() {
  m_npda = Npda{};
  m_lastAvailable.clear();
  m_built = false;
  m_current.clear();
  m_stack.clear();
  m_remaining.clear();
  m_accepted = false;
  m_available.clear();
  m_path.clear();
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  m_input.clear();
  m_moveLog.clear();
  m_pos = 0;
}

bool PdaMachine::accepts(const QStringList& word) const {
  if(!m_built) return false;
  std::vector<std::string> in;
  for(const QString& w : word) in.push_back(s(w));
  return m_npda.accepts(in);
}

void PdaMachine::refresh() {
  m_current = q(m_npda.current());

  m_stack.clear();
  for(const auto& c : m_npda.stack()) m_stack << q(c);  // already top-first

  m_remaining.clear();
  for(const auto& c : m_npda.remaining()) m_remaining << q(c);

  m_accepted = m_npda.accepted();

  m_lastAvailable = m_npda.available();
  m_available.clear();
  for(const Rule& r : m_lastAvailable) {
    QVariantMap m;
    m[QStringLiteral("input")] = r.is_epsilon() ? QString() : q(*r.input);
    m[QStringLiteral("pop")] = q(r.top);
    m[QStringLiteral("to")] = q(r.to);
    QStringList push;
    for(const auto& c : r.push) push << q(c);
    m[QStringLiteral("push")] = push.join(QStringLiteral(" "));
    m[QStringLiteral("label")] = ruleLabel(r);
    m_available << m;
  }
}
