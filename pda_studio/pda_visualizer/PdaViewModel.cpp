#include "PdaViewModel.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>

#include "PdaCodecs.h"
#include "PdaFileStore.h"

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
                         const QString& acceptCsv, int acceptMode, bool strict) {
  stopRun();
  const auto mode = static_cast<pdadef::AcceptMode>(acceptMode);
  pdadef::ParseResult r = pdadef::parseDefinition(statesCsv, inputCsv, stackCsv, transitionsText,
                                                  initial, initialStack, acceptCsv, mode, strict);
  const pdadef::PdaDefinition& def = r.def;
  const QString& error = r.error;
  const QStringList& warnings = r.warnings;
  const bool ok = error.isEmpty();
  m_def = def;
  m_transitions = def.transitionsVariant();
  m_error = error;
  m_warnings = warnings;

  // Split the per-line diagnostics into error/warning line lists + a message map
  // (for the LineHighlighter and the editor hover tooltip).
  m_txErrorLines.clear();
  m_txWarningLines.clear();
  m_txMessages.clear();
  for(const pdadef::Diagnostic& d : r.diagnostics) {
    if(d.line < 0) continue;
    if(d.error) m_txErrorLines << d.line;
    else m_txWarningLines << d.line;
    m_txMessages[d.line] << d.message;
  }

  if(ok) {
    m_machine.build(def);
    persistDefinition(statesCsv, inputCsv, stackCsv, transitionsText, initial, initialStack,
                      acceptCsv, acceptMode, strict);
    appendLog(QStringLiteral("Built: %1 states, %2 transitions.")
                  .arg(def.states.size())
                  .arg(def.transitions.size()));
    refreshTrace();
  } else {
    m_machine.clear();
    m_trace.clear();
    m_runTrace.clear();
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
  refreshTrace();
  appendLog(QStringLiteral("Loaded input \"%1\".").arg(word));
  emit runChanged();
}

namespace {
// Empty stack/input placeholder for the trace display.
QString dash(const QString& s) { return s.isEmpty() ? QStringLiteral("—") : s; }
}  // namespace

// Rebuild the human-readable text trace (m_trace) and the structured per-step
// trace (m_runTrace) from the machine's recorded move path, up to the current
// cursor. Called whenever the run position or the recorded path changes.
void PdaViewModel::refreshTrace() {
  m_trace.clear();
  m_runTrace.clear();
  if(!m_machine.built()) {
    emit traceChanged();
    return;
  }
  const QVariantList steps = m_machine.recordedSteps();
  if(steps.isEmpty()) {
    emit traceChanged();
    return;
  }
  const int pos = m_machine.pos();
  const QVariantMap start = steps.first().toMap();
  m_trace << QStringLiteral("▶ start   (%1)   ⟐ %2   ⊳ %3")
                 .arg(start.value(QStringLiteral("state")).toString(),
                      dash(start.value(QStringLiteral("stack")).toString()),
                      dash(start.value(QStringLiteral("remaining")).toString()));
  for(int i = 1; i <= pos && i < steps.size(); ++i) {
    const QVariantMap m = steps[i].toMap();
    m_trace << QStringLiteral("%1   %2 → %3   ⟐ %4   ⊳ %5")
                   .arg(m.value(QStringLiteral("label")).toString(),
                        m.value(QStringLiteral("from")).toString(),
                        m.value(QStringLiteral("to")).toString(),
                        dash(m.value(QStringLiteral("stack")).toString()),
                        dash(m.value(QStringLiteral("remaining")).toString()));
    m_runTrace << m;
  }
  // Terminal line only when we're at the frontier with nowhere left to go.
  if(pos == m_machine.frontier() && m_machine.availableMoves().isEmpty())
    m_trace << (m_machine.accepted() ? QStringLiteral("✓ ACCEPTED")
                                     : QStringLiteral("■ halted — no more moves"));
  emit traceChanged();
}

// Apply the index-th available move, refresh the trace, and emit the run/step
// signals (which drive the canvas animation). Returns false if nothing fired.
bool PdaViewModel::applyMove(int index) {
  if(!m_machine.built()) return false;
  if(!m_machine.stepIndex(index)) return false;
  refreshTrace();
  emit runChanged();
  emit stepped();
  return true;
}

void PdaViewModel::stepMove(int index) {
  stopRun();
  applyMove(index);
}

void PdaViewModel::seek(int pos) {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.seek(pos);
  refreshTrace();
  emit runChanged();
}

void PdaViewModel::stepForward() {
  if(!m_machine.built()) return;
  stopRun();
  if(m_machine.pos() < m_machine.frontier()) {
    m_machine.seek(m_machine.pos() + 1);
    refreshTrace();
    emit runChanged();
    emit stepped();
  } else {
    applyMove(0);  // at the frontier: greedily extend with the first available move
  }
}

void PdaViewModel::stepBack() {
  if(!m_machine.built() || m_machine.pos() == 0) return;
  stopRun();
  m_machine.seek(m_machine.pos() - 1);
  refreshTrace();
  emit runChanged();
  emit stepped();
}

void PdaViewModel::restart() {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.seek(0);
  refreshTrace();
  appendLog(QStringLiteral("Restart."));
  emit runChanged();
}

void PdaViewModel::play() {
  if(!m_machine.built()) return;
  if(m_timer) m_timer->start();
  emit runChanged();
}

void PdaViewModel::pause() { stopRun(); }

void PdaViewModel::runWord(const QString& word) {
  if(!m_machine.built()) return;
  m_machine.setInput(tokenizeWord(word));
  refreshTrace();
  appendLog(QStringLiteral("Run \"%1\".").arg(word));
  emit runChanged();
  if(m_timer) m_timer->start();
  emit runChanged();  // reflect running state
}

void PdaViewModel::autoStep() {
  // One tick of an animated run. If the cursor is behind the recorded frontier
  // (e.g. the user stepped back then pressed play), replay the next recorded move;
  // otherwise greedily extend the path with the first applicable move. Stop at the
  // frontier when nothing more can fire.
  if(!m_machine.built()) {
    stopRun();
    emit runChanged();
    return;
  }
  if(m_machine.pos() < m_machine.frontier()) {
    m_machine.seek(m_machine.pos() + 1);
    refreshTrace();
    emit runChanged();
    emit stepped();
    return;
  }
  if(m_machine.availableMoves().isEmpty()) {
    stopRun();
    emit runChanged();
    return;
  }
  applyMove(0);
  if(m_machine.pos() >= m_machine.frontier() && m_machine.availableMoves().isEmpty()) {
    stopRun();
    emit runChanged();
  }
}

void PdaViewModel::reset() {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.reset();
  refreshTrace();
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
  m_txErrorLines.clear();
  m_txWarningLines.clear();
  m_txMessages.clear();
  m_trace.clear();
  m_runTrace.clear();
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

QString PdaViewModel::transitionMessageAt(int line) const {
  return m_txMessages.value(line).join(QLatin1Char('\n'));
}

QString PdaViewModel::exportCpp(bool asEnum) const {
  return pdacodecs::exportCpp(
      m_def, asEnum ? pdacodecs::CppIdentity::Enum : pdacodecs::CppIdentity::String);
}

QString PdaViewModel::exportDot() const {
  if(m_def.transitions.isEmpty()) return QString();
  return pdacodecs::exportDot(m_def);
}

QVariantMap PdaViewModel::importCpp(const QString& code) const { return pdacodecs::importCpp(code); }

bool PdaViewModel::saveToFile(const QUrl& fileUrl, const QVariantMap& data) {
  if(!pdastore::saveJson(fileUrl, data)) {
    appendLog(QStringLiteral("Save failed: %1").arg(pdastore::localPath(fileUrl)));
    return false;
  }
  appendLog(QStringLiteral("Saved %1.").arg(fileUrl.fileName()));
  return true;
}

QVariantMap PdaViewModel::loadFromFile(const QUrl& fileUrl) {
  QString error;
  const QVariantMap map = pdastore::loadJson(fileUrl, &error);
  if(!error.isEmpty()) {
    appendLog(QStringLiteral("Load failed: %1").arg(error));
    return {};
  }
  appendLog(QStringLiteral("Loaded %1.").arg(fileUrl.fileName()));
  return map;
}

bool PdaViewModel::saveTextToFile(const QUrl& fileUrl, const QString& text) {
  return pdastore::saveText(fileUrl, text);
}

QString PdaViewModel::readTextFromFile(const QUrl& fileUrl) {
  bool ok = false;
  const QString text = pdastore::loadText(fileUrl, &ok);
  if(!ok) appendLog(QStringLiteral("Read failed: %1").arg(pdastore::localPath(fileUrl)));
  return text;
}

void PdaViewModel::copyToClipboard(const QString& text) const {
  if(QClipboard* cb = QGuiApplication::clipboard()) cb->setText(text);
}

void PdaViewModel::persistDefinition(const QString& statesCsv, const QString& inputCsv,
                                     const QString& stackCsv, const QString& transitionsText,
                                     const QString& initial, const QString& initialStack,
                                     const QString& acceptCsv, int acceptMode, bool strict) {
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
  s.setValue(QStringLiteral("strict"), strict);
  s.endGroup();

  m_savedStates = statesCsv;
  m_savedInput = inputCsv;
  m_savedStack = stackCsv;
  m_savedTransitions = transitionsText;
  m_savedInitial = initial;
  m_savedInitialStack = initialStack;
  m_savedAccept = acceptCsv;
  m_savedAcceptMode = acceptMode;
  m_savedStrict = strict;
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
  m_savedStrict = s.value(QStringLiteral("strict"), false).toBool();
  s.endGroup();
}
