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
    if(m_log)
      m_log(QStringLiteral("%1 : %2").arg(q(r.from), ruleLabel(r)) +
            QStringLiteral(" → ") + q(r.to));
  });
  m_built = true;
  m_npda.reset();
  m_path = QStringList{current()};
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  refresh();
}

void PdaMachine::setInput(const QStringList& word) {
  if(!m_built) return;
  std::vector<std::string> in;
  for(const QString& w : word) in.push_back(s(w));
  m_npda.reset(in);
  m_path = QStringList{current()};
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  refresh();
}

bool PdaMachine::stepIndex(int index) {
  if(!m_built || index < 0 || index >= static_cast<int>(m_lastAvailable.size())) return false;
  const Rule r = m_lastAvailable[static_cast<std::size_t>(index)];
  const QString from = current();
  if(!m_npda.step(r)) return false;
  m_lastFrom = from;
  m_lastInput = r.is_epsilon() ? QString() : q(*r.input);
  m_lastTo = current();
  m_path << m_lastTo;
  refresh();
  return true;
}

void PdaMachine::reset() {
  if(!m_built) return;
  m_npda.reset();
  m_path = QStringList{current()};
  m_lastFrom.clear();
  m_lastInput.clear();
  m_lastTo.clear();
  refresh();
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
