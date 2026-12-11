#include "TmViewModel.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QSettings>
#include <QTimer>

#include "TmCodecs.h"
#include "TmFileStore.h"

TmViewModel::TmViewModel(QObject* parent) : QObject(parent) {
  m_timer = new QTimer(this);
  m_timer->setInterval(m_stepInterval);
  connect(m_timer, &QTimer::timeout, this, &TmViewModel::autoStep);
  restoreSavedDefinition();
}

TmViewModel::~TmViewModel() = default;

bool TmViewModel::running() const { return m_timer && m_timer->isActive(); }

void TmViewModel::setStepInterval(int ms) {
  ms = qBound(50, ms, 5000);
  if(ms == m_stepInterval) return;
  m_stepInterval = ms;
  if(m_timer) m_timer->setInterval(ms);
  emit stepIntervalChanged();
}

void TmViewModel::build(const QString& statesCsv, const QString& inputCsv,
                        const QString& tapeCsv, const QString& blank,
                        const QString& transitionsText, const QString& initial,
                        const QString& acceptCsv, const QString& rejectCsv, bool strict) {
  stopRun();
  tmdef::ParseResult r = tmdef::parseDefinition(statesCsv, inputCsv, tapeCsv, blank,
                                                transitionsText, initial, acceptCsv,
                                                rejectCsv, strict);
  const tmdef::TmDefinition& def = r.def;
  const bool ok = r.error.isEmpty();
  m_def = def;
  m_transitions = def.transitionsVariant();
  m_error = r.error;
  m_warnings = r.warnings;

  // Split the per-line diagnostics into error/warning line lists + a message map
  // (for the LineHighlighter and the editor hover tooltip).
  m_txErrorLines.clear();
  m_txWarningLines.clear();
  m_txMessages.clear();
  for(const tmdef::Diagnostic& d : r.diagnostics) {
    if(d.line < 0) continue;
    if(d.error) m_txErrorLines << d.line;
    else m_txWarningLines << d.line;
    m_txMessages[d.line] << d.message;
  }

  if(ok) {
    m_machine.build(def);
    persistDefinition(statesCsv, inputCsv, tapeCsv, blank, transitionsText, initial,
                      acceptCsv, rejectCsv, strict);
    appendLog(QStringLiteral("Built: %1 states, %2 transitions.")
                  .arg(def.states.size())
                  .arg(def.transitions.size()));
    refreshTrace();
  } else {
    m_machine.clear();
    m_trace.clear();
    m_runTrace.clear();
    emit traceChanged();
    appendLog(QStringLiteral("Build failed: %1").arg(r.error));
  }
  for(const QString& w : m_warnings) appendLog(QStringLiteral("⚠ %1").arg(w));

  emit definitionChanged();
  emit runChanged();
}

void TmViewModel::loadWord(const QString& word) {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.setInput(word);
  refreshTrace();
  appendLog(QStringLiteral("Loaded input \"%1\".").arg(word));
  emit runChanged();
}

// Rebuild the human-readable text trace (m_trace) and the structured per-step
// trace (m_runTrace) from the machine's recorded path, up to the cursor.
void TmViewModel::refreshTrace() {
  m_trace.clear();
  m_runTrace.clear();
  m_history.clear();
  if(!m_machine.built()) {
    emit traceChanged();
    return;
  }
  const QVariantList steps = m_machine.recordedSteps();
  m_history = steps;  // full ID sequence incl. the start config (for the History panel)
  if(steps.isEmpty()) {
    emit traceChanged();
    return;
  }
  const QVariantMap start = steps.first().toMap();
  m_trace << QStringLiteral("▶ start   (%1)   %2")
                 .arg(start.value(QStringLiteral("state")).toString(),
                      start.value(QStringLiteral("tape")).toString());
  for(int i = 1; i < steps.size(); ++i) {
    const QVariantMap m = steps[i].toMap();
    const QString label = QStringLiteral("%1 → %2 , %3")
                              .arg(m.value(QStringLiteral("read")).toString(),
                                   m.value(QStringLiteral("write")).toString(),
                                   m.value(QStringLiteral("move")).toString());
    m_trace << QStringLiteral("%1   %2 → %3   %4")
                   .arg(label,
                        m.value(QStringLiteral("from")).toString(),
                        m.value(QStringLiteral("to")).toString(),
                        m.value(QStringLiteral("tape")).toString());
    QVariantMap rt = m;
    rt[QStringLiteral("label")] = label;
    m_runTrace << rt;
  }
  // Terminal line once the cursor sits on a halting configuration.
  if(m_machine.accepted()) m_trace << QStringLiteral("✓ ACCEPTED");
  else if(m_machine.rejected()) m_trace << QStringLiteral("✗ REJECTED");
  else if(m_machine.stuck()) m_trace << QStringLiteral("■ halted — no rule for (state, symbol)");
  emit traceChanged();
}

void TmViewModel::stepMove(int /*index*/) {
  stopRun();
  stepForward();
}

void TmViewModel::seek(int pos) {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.seek(pos);
  refreshTrace();
  emit runChanged();
}

void TmViewModel::stepForward() {
  if(!m_machine.built()) return;
  stopRun();
  const int before = m_machine.pos();
  m_machine.stepForward();
  if(m_machine.pos() != before) {
    refreshTrace();
    emit runChanged();
    emit stepped();
  }
}

void TmViewModel::stepBack() {
  if(!m_machine.built() || m_machine.pos() == 0) return;
  stopRun();
  m_machine.stepBack();
  refreshTrace();
  emit runChanged();
  emit stepped();
}

void TmViewModel::restart() {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.restart();
  refreshTrace();
  appendLog(QStringLiteral("Restart."));
  emit runChanged();
}

void TmViewModel::play() {
  if(!m_machine.built()) return;
  if(m_timer) m_timer->start();
  emit runChanged();
}

void TmViewModel::pause() { stopRun(); }

void TmViewModel::runWord(const QString& word) {
  if(!m_machine.built()) return;
  m_machine.setInput(word);
  refreshTrace();
  appendLog(QStringLiteral("Run \"%1\".").arg(word));
  if(m_timer) m_timer->start();
  emit runChanged();
}

void TmViewModel::autoStep() {
  // One tick of an animated run: advance one configuration. Stop once the machine
  // halts (accept / reject / stuck / step cap) at the frontier.
  if(!m_machine.built()) {
    stopRun();
    emit runChanged();
    return;
  }
  const int before = m_machine.pos();
  m_machine.stepForward();
  if(m_machine.pos() == before) {  // couldn't advance — halted
    stopRun();
    emit runChanged();
    return;
  }
  refreshTrace();
  emit runChanged();
  emit stepped();
  if(m_machine.pos() >= m_machine.frontier() && m_machine.halted()) {
    stopRun();
    emit runChanged();
  }
}

void TmViewModel::reset() {
  if(!m_machine.built()) return;
  stopRun();
  m_machine.reset();
  refreshTrace();
  appendLog(QStringLiteral("Reset."));
  emit runChanged();
}

void TmViewModel::stopRun() {
  if(m_timer && m_timer->isActive()) {
    m_timer->stop();
    emit runChanged();
  }
}

void TmViewModel::clearAll() {
  stopRun();
  m_machine.clear();
  m_def = tmdef::TmDefinition{};
  m_transitions.clear();
  m_error.clear();
  m_warnings.clear();
  m_txErrorLines.clear();
  m_txWarningLines.clear();
  m_txMessages.clear();
  m_trace.clear();
  m_runTrace.clear();
  m_history.clear();
  emit traceChanged();
  emit definitionChanged();
  emit runChanged();
}

bool TmViewModel::queryAccepts(const QString& word) const {
  if(!m_machine.built()) return false;
  return m_machine.accepts(word);
}

QVariantMap TmViewModel::classify(const QString& word) const {
  QVariantMap m;
  m[QStringLiteral("word")] = word;
  if(!m_machine.built()) {
    m[QStringLiteral("status")] = QStringLiteral("stuck");
    m[QStringLiteral("steps")] = 0;
    m[QStringLiteral("verdict")] = QStringLiteral("reject");
    return m;
  }
  const TmMachine::Outcome o = m_machine.run(word);
  m[QStringLiteral("status")] = o.status;
  m[QStringLiteral("steps")] = o.steps;
  m[QStringLiteral("output")] = o.output;
  m[QStringLiteral("verdict")] = (o.status == QStringLiteral("accept"))   ? QStringLiteral("accept")
                               : (o.status == QStringLiteral("limit"))    ? QStringLiteral("loop")
                               : QStringLiteral("reject");  // reject | stuck → rejected
  return m;
}

void TmViewModel::appendLog(const QString& line) {
  if(!m_log.isEmpty()) m_log += QLatin1Char('\n');
  m_log += line;
  emit logChanged();
}

QString TmViewModel::transitionMessageAt(int line) const {
  return m_txMessages.value(line).join(QLatin1Char('\n'));
}

QString TmViewModel::exportCpp(bool asEnum) const { return tmcodecs::exportCpp(m_def, asEnum); }

QString TmViewModel::exportDot() const {
  if(m_def.transitions.isEmpty()) return QString();
  return tmcodecs::exportDot(m_def);
}

QVariantMap TmViewModel::importCpp(const QString& code) const { return tmcodecs::importCpp(code); }

bool TmViewModel::saveToFile(const QUrl& fileUrl, const QVariantMap& data) {
  if(!tmstore::saveJson(fileUrl, data)) {
    appendLog(QStringLiteral("Save failed: %1").arg(tmstore::localPath(fileUrl)));
    return false;
  }
  appendLog(QStringLiteral("Saved %1.").arg(fileUrl.fileName()));
  return true;
}

QVariantMap TmViewModel::loadFromFile(const QUrl& fileUrl) {
  QString error;
  const QVariantMap map = tmstore::loadJson(fileUrl, &error);
  if(!error.isEmpty()) {
    appendLog(QStringLiteral("Load failed: %1").arg(error));
    return {};
  }
  appendLog(QStringLiteral("Loaded %1.").arg(fileUrl.fileName()));
  return map;
}

bool TmViewModel::saveTextToFile(const QUrl& fileUrl, const QString& text) {
  return tmstore::saveText(fileUrl, text);
}

QString TmViewModel::readTextFromFile(const QUrl& fileUrl) {
  bool ok = false;
  const QString text = tmstore::loadText(fileUrl, &ok);
  if(!ok) appendLog(QStringLiteral("Read failed: %1").arg(tmstore::localPath(fileUrl)));
  return text;
}

void TmViewModel::copyToClipboard(const QString& text) const {
  if(QClipboard* cb = QGuiApplication::clipboard()) cb->setText(text);
}

void TmViewModel::persistDefinition(const QString& statesCsv, const QString& inputCsv,
                                    const QString& tapeCsv, const QString& blank,
                                    const QString& transitionsText, const QString& initial,
                                    const QString& acceptCsv, const QString& rejectCsv,
                                    bool strict) {
  QSettings s;
  s.beginGroup(QStringLiteral("definition"));
  s.setValue(QStringLiteral("states"), statesCsv);
  s.setValue(QStringLiteral("input"), inputCsv);
  s.setValue(QStringLiteral("tape"), tapeCsv);
  s.setValue(QStringLiteral("blank"), blank);
  s.setValue(QStringLiteral("transitions"), transitionsText);
  s.setValue(QStringLiteral("initial"), initial);
  s.setValue(QStringLiteral("accept"), acceptCsv);
  s.setValue(QStringLiteral("reject"), rejectCsv);
  s.setValue(QStringLiteral("strict"), strict);
  s.endGroup();

  m_savedStates = statesCsv;
  m_savedInput = inputCsv;
  m_savedTape = tapeCsv;
  m_savedBlank = blank;
  m_savedTransitions = transitionsText;
  m_savedInitial = initial;
  m_savedAccept = acceptCsv;
  m_savedReject = rejectCsv;
  m_savedStrict = strict;
}

void TmViewModel::restoreSavedDefinition() {
  QSettings s;
  s.beginGroup(QStringLiteral("definition"));
  m_savedStates = s.value(QStringLiteral("states")).toString();
  m_savedInput = s.value(QStringLiteral("input")).toString();
  m_savedTape = s.value(QStringLiteral("tape")).toString();
  m_savedBlank = s.value(QStringLiteral("blank")).toString();
  m_savedTransitions = s.value(QStringLiteral("transitions")).toString();
  m_savedInitial = s.value(QStringLiteral("initial")).toString();
  m_savedAccept = s.value(QStringLiteral("accept")).toString();
  m_savedReject = s.value(QStringLiteral("reject")).toString();
  m_savedStrict = s.value(QStringLiteral("strict"), false).toBool();
  s.endGroup();
}
