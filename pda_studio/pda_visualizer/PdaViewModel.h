#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include "PdaDefinition.h"
#include "PdaMachine.h"

class QTimer;

// QML-facing view-model (MVVM): exposes the PDA definition, live run state and
// commands that QML data-binds to. It owns no domain logic itself — it
// orchestrates PdaDefinition (parse/validate) and PdaMachine (build + run the
// pda::npda) and adds the UI-level concerns: run animation pacing (QTimer), the
// activity log, JSON document I/O, C++ export and QSettings persistence.
class PdaViewModel : public QObject {
  Q_OBJECT
  QML_ELEMENT

  // --- definition (parsed from the form) ---
  Q_PROPERTY(QStringList states READ states NOTIFY definitionChanged)
  Q_PROPERTY(QStringList inputAlphabet READ inputAlphabet NOTIFY definitionChanged)
  Q_PROPERTY(QStringList stackAlphabet READ stackAlphabet NOTIFY definitionChanged)
  Q_PROPERTY(QStringList acceptStates READ acceptStates NOTIFY definitionChanged)
  Q_PROPERTY(QString initialState READ initialState NOTIFY definitionChanged)
  Q_PROPERTY(QString initialStack READ initialStack NOTIFY definitionChanged)
  Q_PROPERTY(int acceptMode READ acceptMode NOTIFY definitionChanged)
  // Each entry: { from, input, pop, to, push, label }.
  Q_PROPERTY(QVariantList transitions READ transitions NOTIFY definitionChanged)
  Q_PROPERTY(QString error READ error NOTIFY definitionChanged)
  Q_PROPERTY(QStringList warnings READ warnings NOTIFY definitionChanged)

  // --- live run state ---
  Q_PROPERTY(bool built READ built NOTIFY runChanged)
  Q_PROPERTY(QString current READ current NOTIFY runChanged)
  Q_PROPERTY(QStringList stack READ stack NOTIFY runChanged)
  Q_PROPERTY(QString remainingInput READ remainingInput NOTIFY runChanged)
  Q_PROPERTY(bool accepted READ accepted NOTIFY runChanged)
  Q_PROPERTY(bool stuck READ stuck NOTIFY runChanged)
  // Each entry: { input, pop, to, push, label }.
  Q_PROPERTY(QVariantList availableMoves READ availableMoves NOTIFY runChanged)
  Q_PROPERTY(bool running READ running NOTIFY runChanged)
  Q_PROPERTY(int stepInterval READ stepInterval WRITE setStepInterval NOTIFY stepIntervalChanged)
  Q_PROPERTY(QStringList path READ path NOTIFY runChanged)
  Q_PROPERTY(QString lastFrom READ lastFrom NOTIFY runChanged)
  Q_PROPERTY(QString lastInput READ lastInput NOTIFY runChanged)
  Q_PROPERTY(QString lastTo READ lastTo NOTIFY runChanged)
  Q_PROPERTY(QString log READ log NOTIFY logChanged)
  // Human-readable trace of the run so far: a start line, one line per applied
  // move (move label, from→to, resulting stack + remaining input), and a terminal
  // accepted/halted line.
  Q_PROPERTY(QStringList trace READ trace NOTIFY traceChanged)

  // Last-built definition, restored from QSettings so the form reloads on launch.
  Q_PROPERTY(QString savedStates READ savedStates CONSTANT)
  Q_PROPERTY(QString savedInput READ savedInput CONSTANT)
  Q_PROPERTY(QString savedStack READ savedStack CONSTANT)
  Q_PROPERTY(QString savedTransitions READ savedTransitions CONSTANT)
  Q_PROPERTY(QString savedInitial READ savedInitial CONSTANT)
  Q_PROPERTY(QString savedInitialStack READ savedInitialStack CONSTANT)
  Q_PROPERTY(QString savedAccept READ savedAccept CONSTANT)
  Q_PROPERTY(int savedAcceptMode READ savedAcceptMode CONSTANT)

 public:
  explicit PdaViewModel(QObject* parent = nullptr);
  ~PdaViewModel();

  QStringList states() const { return m_def.states; }
  QStringList inputAlphabet() const { return m_def.inputAlphabet; }
  QStringList stackAlphabet() const { return m_def.stackAlphabet; }
  QStringList acceptStates() const { return m_def.accept; }
  QString initialState() const { return m_def.initial; }
  QString initialStack() const { return m_def.initialStack; }
  int acceptMode() const { return static_cast<int>(m_def.acceptMode); }
  QVariantList transitions() const { return m_transitions; }
  Q_INVOKABLE QVariantList transitionList() const { return m_transitions; }
  QString error() const { return m_error; }
  QStringList warnings() const { return m_warnings; }

  bool built() const { return m_machine.built(); }
  QString current() const { return m_machine.current(); }
  QStringList stack() const { return m_machine.stack(); }
  QString remainingInput() const { return m_machine.remaining().join(QString()); }
  bool accepted() const { return m_machine.accepted(); }
  bool stuck() const { return m_machine.stuck(); }
  QVariantList availableMoves() const { return m_machine.availableMoves(); }
  bool running() const;
  int stepInterval() const { return m_stepInterval; }
  void setStepInterval(int ms);
  QStringList path() const { return m_machine.path(); }
  QString lastFrom() const { return m_machine.lastFrom(); }
  QString lastInput() const { return m_machine.lastInput(); }
  QString lastTo() const { return m_machine.lastTo(); }
  QString log() const { return m_log; }
  QStringList trace() const { return m_trace; }

  QString savedStates() const { return m_savedStates; }
  QString savedInput() const { return m_savedInput; }
  QString savedStack() const { return m_savedStack; }
  QString savedTransitions() const { return m_savedTransitions; }
  QString savedInitial() const { return m_savedInitial; }
  QString savedInitialStack() const { return m_savedInitialStack; }
  QString savedAccept() const { return m_savedAccept; }
  int savedAcceptMode() const { return m_savedAcceptMode; }

  // Parse the form fields and (re)build the machine.
  Q_INVOKABLE void build(const QString& statesCsv, const QString& inputCsv,
                         const QString& stackCsv, const QString& transitionsText,
                         const QString& initial, const QString& initialStack,
                         const QString& acceptCsv, int acceptMode);
  // Load an input word onto the tape (split on whitespace, else per character) and
  // reset to the start configuration.
  Q_INVOKABLE void loadWord(const QString& word);
  Q_INVOKABLE void stepMove(int index);   // apply one available move immediately
  Q_INVOKABLE void runWord(const QString& word);  // reset, then greedily animate
  Q_INVOKABLE void reset();                // back to the start ID (keep the word)
  Q_INVOKABLE void stopRun();              // halt an animation
  Q_INVOKABLE void clearAll();
  // True if some computation accepts the word (pure query over the built machine).
  Q_INVOKABLE bool queryAccepts(const QString& word) const;

  // Save/load the whole document (definition + run config) as JSON.
  Q_INVOKABLE bool saveToFile(const QUrl& fileUrl, const QVariantMap& data);
  Q_INVOKABLE QVariantMap loadFromFile(const QUrl& fileUrl);

  // Emit the built machine as pda::npda<…> builder code.
  Q_INVOKABLE QString exportCpp() const;
  Q_INVOKABLE bool saveTextToFile(const QUrl& fileUrl, const QString& text);
  Q_INVOKABLE void logMessage(const QString& line) { appendLog(line); }

 signals:
  void definitionChanged();
  void runChanged();
  void logChanged();
  void traceChanged();
  void stepIntervalChanged();
  void stepped();

 private:
  void appendLog(const QString& line);
  void startTrace();       // reset the trace to the start-configuration line
  bool applyMove(int index);  // step + record a trace line + emit signals
  void autoStep();  // one tick of an animated run
  QStringList tokenizeWord(const QString& word) const;
  void persistDefinition(const QString& statesCsv, const QString& inputCsv,
                         const QString& stackCsv, const QString& transitionsText,
                         const QString& initial, const QString& initialStack,
                         const QString& acceptCsv, int acceptMode);
  void restoreSavedDefinition();

  pdadef::PdaDefinition m_def;
  QVariantList m_transitions;  // snapshot of m_def.transitionsVariant()
  QString m_error;
  QStringList m_warnings;

  PdaMachine m_machine;

  QString m_savedStates, m_savedInput, m_savedStack, m_savedTransitions, m_savedInitial,
      m_savedInitialStack, m_savedAccept;
  int m_savedAcceptMode = 0;

  QTimer* m_timer = nullptr;
  int m_stepInterval = 700;
  QString m_log;
  QStringList m_trace;
};
