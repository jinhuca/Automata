#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include "TmDefinition.h"
#include "TmMachine.h"

class QTimer;

// QML-facing view-model (MVVM): exposes the TM definition, live run state and the
// commands QML data-binds to. It owns no domain logic itself — it orchestrates
// TmDefinition (parse/validate) and TmMachine (build + simulate the tape) and adds
// the UI concerns: run animation pacing (QTimer), the activity log, JSON document
// I/O, C++/DOT export and QSettings persistence.
class TmViewModel : public QObject {
  Q_OBJECT
  QML_ELEMENT

  // --- definition (parsed from the form) ---
  Q_PROPERTY(QStringList states READ states NOTIFY definitionChanged)
  Q_PROPERTY(QStringList inputAlphabet READ inputAlphabet NOTIFY definitionChanged)
  Q_PROPERTY(QStringList tapeAlphabet READ tapeAlphabet NOTIFY definitionChanged)
  Q_PROPERTY(QString blank READ blank NOTIFY definitionChanged)
  Q_PROPERTY(QStringList acceptStates READ acceptStates NOTIFY definitionChanged)
  Q_PROPERTY(QStringList rejectStates READ rejectStates NOTIFY definitionChanged)
  Q_PROPERTY(QString initialState READ initialState NOTIFY definitionChanged)
  // Each entry: { from, read, to, write, move, label }.
  Q_PROPERTY(QVariantList transitions READ transitions NOTIFY definitionChanged)
  Q_PROPERTY(QString error READ error NOTIFY definitionChanged)
  Q_PROPERTY(QStringList warnings READ warnings NOTIFY definitionChanged)
  Q_PROPERTY(QVariantList transitionErrorLines READ transitionErrorLines NOTIFY definitionChanged)
  Q_PROPERTY(QVariantList transitionWarningLines READ transitionWarningLines NOTIFY definitionChanged)

  // --- live run state ---
  Q_PROPERTY(bool built READ built NOTIFY runChanged)
  Q_PROPERTY(QString current READ current NOTIFY runChanged)
  // Tape cells around the head for display: each { sym, index, head }.
  Q_PROPERTY(QVariantList tape READ tape NOTIFY runChanged)
  Q_PROPERTY(QString headSymbol READ headSymbol NOTIFY runChanged)
  Q_PROPERTY(int headPos READ headPos NOTIFY runChanged)
  // The tape from the head rightwards (used by the overlay's input strip).
  Q_PROPERTY(QString remainingInput READ remainingInput NOTIFY runChanged)
  // The whole tape at the cursor (blanks trimmed) — the transducer output so far.
  Q_PROPERTY(QString outputString READ outputString NOTIFY runChanged)
  Q_PROPERTY(bool accepted READ accepted NOTIFY runChanged)
  Q_PROPERTY(bool rejected READ rejected NOTIFY runChanged)
  Q_PROPERTY(bool stuck READ stuck NOTIFY runChanged)
  Q_PROPERTY(bool halted READ halted NOTIFY runChanged)
  Q_PROPERTY(QVariantList availableMoves READ availableMoves NOTIFY runChanged)
  Q_PROPERTY(bool running READ running NOTIFY runChanged)
  Q_PROPERTY(int stepInterval READ stepInterval WRITE setStepInterval NOTIFY stepIntervalChanged)
  Q_PROPERTY(int runCursor READ runCursor NOTIFY runChanged)
  Q_PROPERTY(int runLen READ runLen NOTIFY runChanged)
  Q_PROPERTY(QStringList path READ path NOTIFY runChanged)
  Q_PROPERTY(QString lastFrom READ lastFrom NOTIFY runChanged)
  Q_PROPERTY(QString lastRead READ lastRead NOTIFY runChanged)
  Q_PROPERTY(QString lastTo READ lastTo NOTIFY runChanged)
  Q_PROPERTY(QString log READ log NOTIFY logChanged)
  Q_PROPERTY(QStringList trace READ trace NOTIFY traceChanged)
  // Structured per-step trace up to the cursor (one map per applied move, from the
  // first move onward — excludes the start configuration).
  Q_PROPERTY(QVariantList runTrace READ runTrace NOTIFY traceChanged)
  // Full computation history up to the cursor, INCLUDING the start configuration —
  // each { index, state, head, left, right, tape, status, from/read/write/move/to }.
  // Drives the instantaneous-description (ID) History panel.
  Q_PROPERTY(QVariantList history READ history NOTIFY traceChanged)

  // Last-built definition, restored from QSettings so the form reloads on launch.
  Q_PROPERTY(QString savedStates READ savedStates CONSTANT)
  Q_PROPERTY(QString savedInput READ savedInput CONSTANT)
  Q_PROPERTY(QString savedTape READ savedTape CONSTANT)
  Q_PROPERTY(QString savedBlank READ savedBlank CONSTANT)
  Q_PROPERTY(QString savedTransitions READ savedTransitions CONSTANT)
  Q_PROPERTY(QString savedInitial READ savedInitial CONSTANT)
  Q_PROPERTY(QString savedAccept READ savedAccept CONSTANT)
  Q_PROPERTY(QString savedReject READ savedReject CONSTANT)
  Q_PROPERTY(bool savedStrict READ savedStrict CONSTANT)

 public:
  explicit TmViewModel(QObject* parent = nullptr);
  ~TmViewModel();

  QStringList states() const { return m_def.states; }
  QStringList inputAlphabet() const { return m_def.inputAlphabet; }
  QStringList tapeAlphabet() const { return m_def.tapeAlphabet; }
  QString blank() const { return m_def.blank; }
  QStringList acceptStates() const { return m_def.accept; }
  QStringList rejectStates() const { return m_def.reject; }
  QString initialState() const { return m_def.initial; }
  QVariantList transitions() const { return m_transitions; }
  Q_INVOKABLE QVariantList transitionList() const { return m_transitions; }
  QString error() const { return m_error; }
  QStringList warnings() const { return m_warnings; }
  QVariantList transitionErrorLines() const { return m_txErrorLines; }
  QVariantList transitionWarningLines() const { return m_txWarningLines; }
  Q_INVOKABLE QString transitionMessageAt(int line) const;

  bool built() const { return m_machine.built(); }
  QString current() const { return m_machine.current(); }
  QVariantList tape() const { return m_machine.tapeCells(); }
  QString headSymbol() const { return m_machine.headSymbol(); }
  int headPos() const { return int(m_machine.headPos()); }
  QString remainingInput() const { return m_machine.tapeFromHead(); }
  QString outputString() const { return m_machine.tapeString(); }
  bool accepted() const { return m_machine.accepted(); }
  bool rejected() const { return m_machine.rejected(); }
  bool stuck() const { return m_machine.stuck(); }
  bool halted() const { return m_machine.halted(); }
  QVariantList availableMoves() const { return m_machine.availableMoves(); }
  bool running() const;
  int stepInterval() const { return m_stepInterval; }
  void setStepInterval(int ms);
  int runCursor() const { return m_machine.pos(); }
  int runLen() const { return m_machine.frontier(); }
  QVariantList runTrace() const { return m_runTrace; }
  QVariantList history() const { return m_history; }
  QStringList path() const { return m_machine.path(); }
  QString lastFrom() const { return m_machine.lastFrom(); }
  QString lastRead() const { return m_machine.lastRead(); }
  QString lastTo() const { return m_machine.lastTo(); }
  QString log() const { return m_log; }
  QStringList trace() const { return m_trace; }

  QString savedStates() const { return m_savedStates; }
  QString savedInput() const { return m_savedInput; }
  QString savedTape() const { return m_savedTape; }
  QString savedBlank() const { return m_savedBlank; }
  QString savedTransitions() const { return m_savedTransitions; }
  QString savedInitial() const { return m_savedInitial; }
  QString savedAccept() const { return m_savedAccept; }
  QString savedReject() const { return m_savedReject; }
  bool savedStrict() const { return m_savedStrict; }

  // Parse the form fields and (re)build the machine. strict promotes per-line
  // warnings to blocking errors (permissive by default).
  Q_INVOKABLE void build(const QString& statesCsv, const QString& inputCsv,
                         const QString& tapeCsv, const QString& blank,
                         const QString& transitionsText, const QString& initial,
                         const QString& acceptCsv, const QString& rejectCsv,
                         bool strict = false);
  Q_INVOKABLE void loadWord(const QString& word);  // load input onto the tape, reset
  Q_INVOKABLE void stepMove(int index);            // advance one step (DTM: index ignored)
  Q_INVOKABLE void runWord(const QString& word);   // reset, then animate
  Q_INVOKABLE void reset();                         // back to the start config (keep word)
  Q_INVOKABLE void stopRun();                       // halt an animation
  Q_INVOKABLE void clearAll();

  // --- transport over the recorded configuration path ---
  Q_INVOKABLE void seek(int pos);
  Q_INVOKABLE void stepForward();
  Q_INVOKABLE void stepBack();
  Q_INVOKABLE void restart();
  Q_INVOKABLE void play();
  Q_INVOKABLE void pause();
  Q_INVOKABLE bool queryAccepts(const QString& word) const;
  // Classify a word by running it to a halt (or the step cap): returns
  // { word, status, steps, verdict } where verdict is "accept" | "reject" | "loop"
  // ("loop" = hit the step cap, so halting is undetermined). Drives the Batch tab.
  Q_INVOKABLE QVariantMap classify(const QString& word) const;

  // Save/load the whole document (definition + run config) as JSON.
  Q_INVOKABLE bool saveToFile(const QUrl& fileUrl, const QVariantMap& data);
  Q_INVOKABLE QVariantMap loadFromFile(const QUrl& fileUrl);

  Q_INVOKABLE QString exportCpp(bool asEnum = false) const;
  Q_INVOKABLE QString exportDot() const;
  Q_INVOKABLE bool saveTextToFile(const QUrl& fileUrl, const QString& text);
  Q_INVOKABLE QString readTextFromFile(const QUrl& fileUrl);
  Q_INVOKABLE QVariantMap importCpp(const QString& code) const;
  Q_INVOKABLE void copyToClipboard(const QString& text) const;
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
  void refreshTrace();
  void autoStep();
  void persistDefinition(const QString& statesCsv, const QString& inputCsv,
                         const QString& tapeCsv, const QString& blank,
                         const QString& transitionsText, const QString& initial,
                         const QString& acceptCsv, const QString& rejectCsv, bool strict);
  void restoreSavedDefinition();

  tmdef::TmDefinition m_def;
  QVariantList m_transitions;
  QString m_error;
  QStringList m_warnings;
  QVariantList m_txErrorLines, m_txWarningLines;
  QHash<int, QStringList> m_txMessages;

  TmMachine m_machine;

  QString m_savedStates, m_savedInput, m_savedTape, m_savedBlank, m_savedTransitions,
      m_savedInitial, m_savedAccept, m_savedReject;
  bool m_savedStrict = false;

  QTimer* m_timer = nullptr;
  int m_stepInterval = 700;
  QString m_log;
  QStringList m_trace;
  QVariantList m_runTrace;
  QVariantList m_history;
};
