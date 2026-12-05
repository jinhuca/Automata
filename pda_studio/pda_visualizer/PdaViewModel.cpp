#include "PdaViewModel.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>

namespace {

// Quote a symbol for generated C++ (std::string literal).
QString cppStr(const QString& s) { return QStringLiteral("\"%1\"").arg(s); }

QString acceptModeEnum(int m) {
  switch(m) {
    case 1: return QStringLiteral("pda::accept_mode::empty_stack");
    case 2: return QStringLiteral("pda::accept_mode::either");
    default: return QStringLiteral("pda::accept_mode::final_state");
  }
}

}  // namespace

PdaViewModel::PdaViewModel(QObject* parent) : QObject(parent) {
  m_machine.setLogger([this](const QString& line) { appendLog(line); });
  m_timer = new QTimer(this);
  m_timer->setInterval(m_stepInterval);
  connect(m_timer, &QTimer::timeout, this, &PdaViewModel::autoStep);
  restoreSavedDefinition();
}

PdaViewModel::~PdaViewModel() = default;

bool PdaViewModel::running() const { return m_timer && m_timer->isActive(); }

void PdaViewModel::setStepInterval(int ms) {
  ms = qBound(50, ms, 5000);
  if(ms == m_stepInterval) return;
  m_stepInterval = ms;
  if(m_timer) m_timer->setInterval(ms);
  emit stepIntervalChanged();
}

QStringList PdaViewModel::tokenizeWord(const QString& word) const {
  const QString w = word.trimmed();
  if(w.isEmpty()) return {};
  if(w.contains(QRegularExpression(QStringLiteral("\\s"))))
    return w.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
  QStringList out;
  for(const QChar& c : w) out << QString(c);
  return out;
}

void PdaViewModel::build(const QString& statesCsv, const QString& inputCsv,
                         const QString& stackCsv, const QString& transitionsText,
                         const QString& initial, const QString& initialStack,
                         const QString& acceptCsv, int acceptMode) {
  stopRun();
  const auto mode = static_cast<pdadef::AcceptMode>(acceptMode);
  QString error;
  QStringList warnings;
  pdadef::PdaDefinition def;
  const bool ok = pdadef::parse(statesCsv, inputCsv, stackCsv, transitionsText, initial,
                                initialStack, acceptCsv, mode, def, error, warnings);
  m_def = def;
  m_transitions = def.transitionsVariant();
  m_error = error;
  m_warnings = warnings;

  if(ok) {
    m_machine.build(def);
    persistDefinition(statesCsv, inputCsv, stackCsv, transitionsText, initial, initialStack,
                      acceptCsv, acceptMode);
    appendLog(QStringLiteral("Built: %1 states, %2 transitions.")
                  .arg(def.states.size())
                  .arg(def.transitions.size()));
    startTrace();
  } else {
    m_machine.clear();
    m_trace.clear();
    emit traceChanged();
    appendLog(QStringLiteral("Build failed: %1").arg(error));
  }
  for(const QString& w : warnings) appendLog(QStringLiteral("⚠ %1").arg(w));

  emit definitionChanged();
  emit runChanged();
}

void PdaViewModel::loadWord(const QString& word) {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.setInput(tokenizeWord(word));
  startTrace();
  appendLog(QStringLiteral("Loaded input \"%1\".").arg(word));
  emit runChanged();
}

namespace {
QString joinStack(const QStringList& s) { return s.isEmpty() ? QStringLiteral("—") : s.join(QLatin1Char(' ')); }
QString joinInput(const QStringList& s) { return s.isEmpty() ? QStringLiteral("—") : s.join(QString()); }
}  // namespace

// Reset the trace to a single "start" line describing the start configuration.
void PdaViewModel::startTrace() {
  m_trace.clear();
  if(m_machine.built()) {
    m_trace << QStringLiteral("▶ start   (%1)   ⟐ %2   ⊳ %3")
                   .arg(m_machine.current(), joinStack(m_machine.stack()),
                        joinInput(m_machine.remaining()));
  }
  emit traceChanged();
}

// Apply the index-th available move, append a trace line, and emit the run/step
// signals (which drive the canvas animation). Returns false if nothing fired.
bool PdaViewModel::applyMove(int index) {
  if(!m_machine.built()) return false;
  const QVariantList moves = m_machine.availableMoves();
  if(index < 0 || index >= moves.size()) return false;
  const QString label = moves[index].toMap().value(QStringLiteral("label")).toString();
  const QString from = m_machine.current();
  if(!m_machine.stepIndex(index)) return false;

  m_trace << QStringLiteral("%1   %2 → %3   ⟐ %4   ⊳ %5")
                 .arg(label, from, m_machine.current(), joinStack(m_machine.stack()),
                      joinInput(m_machine.remaining()));
  if(m_machine.availableMoves().isEmpty()) {
    m_trace << (m_machine.accepted() ? QStringLiteral("✓ ACCEPTED")
                                     : QStringLiteral("■ halted — no more moves"));
  }
  emit traceChanged();
  emit runChanged();
  emit stepped();
  return true;
}

void PdaViewModel::stepMove(int index) { applyMove(index); }

void PdaViewModel::runWord(const QString& word) {
  if(!m_machine.built()) return;
  m_machine.setInput(tokenizeWord(word));
  startTrace();
  appendLog(QStringLiteral("Run \"%1\".").arg(word));
  emit runChanged();
  if(m_timer) m_timer->start();
  emit runChanged();  // reflect running state
}

void PdaViewModel::autoStep() {
  // Greedy animation: take the first applicable move. (Nondeterminism is resolved
  // by choice in manual stepping; the animation just demonstrates one path.)
  if(!m_machine.built() || m_machine.availableMoves().isEmpty()) {
    stopRun();
    emit runChanged();
    return;
  }
  applyMove(0);
  if(m_machine.availableMoves().isEmpty()) {
    stopRun();
    emit runChanged();
  }
}

void PdaViewModel::reset() {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.reset();
  startTrace();
  appendLog(QStringLiteral("Reset."));
  emit runChanged();
}

void PdaViewModel::stopRun() {
  if(m_timer && m_timer->isActive()) {
    m_timer->stop();
    emit runChanged();
  }
}

void PdaViewModel::clearAll() {
  stopRun();
  m_machine.clear();
  m_def = pdadef::PdaDefinition{};
  m_transitions.clear();
  m_error.clear();
  m_warnings.clear();
  m_trace.clear();
  emit traceChanged();
  emit definitionChanged();
  emit runChanged();
}

bool PdaViewModel::queryAccepts(const QString& word) const {
  if(!m_machine.built()) return false;
  return m_machine.accepts(tokenizeWord(word));
}

void PdaViewModel::appendLog(const QString& line) {
  if(!m_log.isEmpty()) m_log += QLatin1Char('\n');
  m_log += line;
  emit logChanged();
}

QString PdaViewModel::exportCpp() const {
  if(!m_def.transitions.isEmpty()) {
    QString out;
    out += QStringLiteral("pda::npda<std::string, std::string, std::string> m;\n");
    out += QStringLiteral("m.start(%1).startStack(%2).acceptingBy(%3);\n")
               .arg(cppStr(m_def.initial), cppStr(m_def.initialStack),
                    acceptModeEnum(static_cast<int>(m_def.acceptMode)));
    for(const QString& a : m_def.accept)
      out += QStringLiteral("m.accept(%1);\n").arg(cppStr(a));
    for(const pdadef::Transition& t : m_def.transitions) {
      QStringList push;
      for(const QString& p : t.push) push << cppStr(p);
      const QString pushList = QStringLiteral("{%1}").arg(push.join(QStringLiteral(", ")));
      if(t.input.isEmpty())
        out += QStringLiteral("m.onEps(%1, %2, %3, %4);\n")
                   .arg(cppStr(t.from), cppStr(t.pop), cppStr(t.to), pushList);
      else
        out += QStringLiteral("m.on(%1, %2, %3, %4, %5);\n")
                   .arg(cppStr(t.from), cppStr(t.input), cppStr(t.pop), cppStr(t.to), pushList);
    }
    return out;
  }
  return QString();
}

bool PdaViewModel::saveToFile(const QUrl& fileUrl, const QVariantMap& data) {
  QFile f(fileUrl.toLocalFile());
  if(!f.open(QIODevice::WriteOnly)) return false;
  const QJsonDocument doc(QJsonObject::fromVariantMap(data));
  f.write(doc.toJson(QJsonDocument::Indented));
  appendLog(QStringLiteral("Saved %1.").arg(fileUrl.fileName()));
  return true;
}

QVariantMap PdaViewModel::loadFromFile(const QUrl& fileUrl) {
  QFile f(fileUrl.toLocalFile());
  if(!f.open(QIODevice::ReadOnly)) return {};
  const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
  appendLog(QStringLiteral("Loaded %1.").arg(fileUrl.fileName()));
  return doc.object().toVariantMap();
}

bool PdaViewModel::saveTextToFile(const QUrl& fileUrl, const QString& text) {
  QFile f(fileUrl.toLocalFile());
  if(!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
  f.write(text.toUtf8());
  return true;
}

void PdaViewModel::persistDefinition(const QString& statesCsv, const QString& inputCsv,
                                     const QString& stackCsv, const QString& transitionsText,
                                     const QString& initial, const QString& initialStack,
                                     const QString& acceptCsv, int acceptMode) {
  QSettings s;
  s.beginGroup(QStringLiteral("definition"));
  s.setValue(QStringLiteral("states"), statesCsv);
  s.setValue(QStringLiteral("input"), inputCsv);
  s.setValue(QStringLiteral("stack"), stackCsv);
  s.setValue(QStringLiteral("transitions"), transitionsText);
  s.setValue(QStringLiteral("initial"), initial);
  s.setValue(QStringLiteral("initialStack"), initialStack);
  s.setValue(QStringLiteral("accept"), acceptCsv);
  s.setValue(QStringLiteral("acceptMode"), acceptMode);
  s.endGroup();

  m_savedStates = statesCsv;
  m_savedInput = inputCsv;
  m_savedStack = stackCsv;
  m_savedTransitions = transitionsText;
  m_savedInitial = initial;
  m_savedInitialStack = initialStack;
  m_savedAccept = acceptCsv;
  m_savedAcceptMode = acceptMode;
}

void PdaViewModel::restoreSavedDefinition() {
  QSettings s;
  s.beginGroup(QStringLiteral("definition"));
  m_savedStates = s.value(QStringLiteral("states")).toString();
  m_savedInput = s.value(QStringLiteral("input")).toString();
  m_savedStack = s.value(QStringLiteral("stack")).toString();
  m_savedTransitions = s.value(QStringLiteral("transitions")).toString();
  m_savedInitial = s.value(QStringLiteral("initial")).toString();
  m_savedInitialStack = s.value(QStringLiteral("initialStack")).toString();
  m_savedAccept = s.value(QStringLiteral("accept")).toString();
  m_savedAcceptMode = s.value(QStringLiteral("acceptMode"), 0).toInt();
  s.endGroup();
}
