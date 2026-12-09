#pragma once

#include <QHash>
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
  // 0-based line numbers (within the transitions field text) carrying a diagnostic
  // from the last build, split by severity. Feed to the LineHighlighter on the
  // transitions TextArea so offending lines are underlined (error = red, warn = amber).
  Q_PROPERTY(QVariantList transitionErrorLines READ transitionErrorLines NOTIFY definitionChanged)
  Q_PROPERTY(QVariantList transitionWarningLines READ transitionWarningLines NOTIFY definitionChanged)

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
  // Word-playback transport over the recorded move path (see PdaMachine): runCursor
  // = moves applied from the start (0..runLen); runLen = recorded path length.
  Q_PROPERTY(int runCursor READ runCursor NOTIFY runChanged)
  Q_PROPERTY(int runLen READ runLen NOTIFY runChanged)
  Q_PROPERTY(QStringList path READ path NOTIFY runChanged)
  Q_PROPERTY(QString lastFrom READ lastFrom NOTIFY runChanged)
  Q_PROPERTY(QString lastInput READ lastInput NOTIFY runChanged)
  Q_PROPERTY(QString lastTo READ lastTo NOTIFY runChanged)
  Q_PROPERTY(QString log READ log NOTIFY logChanged)
  // Human-readable trace of the run so far: a start line, one line per applied
  // move (move label, from→to, resulting stack + remaining input), and a terminal
  // accepted/halted line.
  Q_PROPERTY(QStringList trace READ trace NOTIFY traceChanged)
  // Structured per-step run trace (one map per applied move up to runCursor, each
  // { from, input, pop, push, to, label, stack, remaining }). Consumed by the Log
  // panel. Derived from the machine's recorded path.
  Q_PROPERTY(QVariantList runTrace READ runTrace NOTIFY traceChanged)

  // Last-built definition, restored from QSettings so the form reloads on launch.
  Q_PROPERTY(QString savedStates READ savedStates CONSTANT)
  Q_PROPERTY(QString savedInput READ savedInput CONSTANT)
  Q_PROPERTY(QString savedStack READ savedStack CONSTANT)
  Q_PROPERTY(QString savedTransitions READ savedTransitions CONSTANT)
  Q_PROPERTY(QString savedInitial READ savedInitial CONSTANT)
  Q_PROPERTY(QString savedInitialStack READ savedInitialStack CONSTANT)
  Q_PROPERTY(QString savedAccept READ savedAccept CONSTANT)
  Q_PROPERTY(int savedAcceptMode READ savedAcceptMode CONSTANT)
  Q_PROPERTY(bool savedStrict READ savedStrict CONSTANT)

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
  QVariantList transitionErrorLines() const { return m_txErrorLines; }
  QVariantList transitionWarningLines() const { return m_txWarningLines; }
  // The diagnostic message(s) on a given 0-based line of the Transitions field from
  // the last build, joined by newlines (empty when the line is clean). Used by the
  // editor's hover tooltip.
  Q_INVOKABLE QString transitionMessageAt(int line) const;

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
  int runCursor() const { return m_machine.pos(); }
  int runLen() const { return m_machine.frontier(); }
  QVariantList runTrace() const { return m_runTrace; }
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
  bool savedStrict() const { return m_savedStrict; }

  // Parse the form fields and (re)build the machine. strict promotes per-line
  // warnings to blocking errors (permissive by default).
  Q_INVOKABLE void build(const QString& statesCsv, const QString& inputCsv,
                         const QString& stackCsv, const QString& transitionsText,
                         const QString& initial, const QString& initialStack,
                         const QString& acceptCsv, int acceptMode, bool strict = false);
  // Load an input word onto the tape (split on whitespace, else per character) and
  // reset to the start configuration.
  Q_INVOKABLE void loadWord(const QString& word);
  Q_INVOKABLE void stepMove(int index);   // apply one available move immediately
  Q_INVOKABLE void runWord(const QString& word);  // reset, then greedily animate
  Q_INVOKABLE void reset();                // back to the start ID (keep the word)
  Q_INVOKABLE void stopRun();              // halt an animation
  Q_INVOKABLE void clearAll();

  // --- word-playback transport (mirrors fsm_studio's run bar) ---
  Q_INVOKABLE void seek(int pos);     // silently replay the recorded path to `pos` moves
  Q_INVOKABLE void stepForward();     // advance one move (replay, or greedily extend)
  Q_INVOKABLE void stepBack();        // back up one move
  Q_INVOKABLE void restart();         // rewind to the start, keeping the recorded path
  Q_INVOKABLE void play();            // auto-advance from the cursor
  Q_INVOKABLE void pause();           // stop auto-advancing
  // True if some computation accepts the word (pure query over the built machine).
  Q_INVOKABLE bool queryAccepts(const QString& word) const;

  // Save/load the whole document (definition + run config) as JSON.
  Q_INVOKABLE bool saveToFile(const QUrl& fileUrl, const QVariantMap& data);
  Q_INVOKABLE QVariantMap loadFromFile(const QUrl& fileUrl);

  // Emit the built machine as pda::npda<…> builder code. With asEnum = true the
  // export generates strongly-typed `enum class State/Input/Stack` + name() tables.
  Q_INVOKABLE QString exportCpp(bool asEnum = false) const;
  // Emit the machine as a Graphviz DOT digraph.
  Q_INVOKABLE QString exportDot() const;
  Q_INVOKABLE bool saveTextToFile(const QUrl& fileUrl, const QString& text);
  // Read a text file (for importing C++); empty string on failure.
  Q_INVOKABLE QString readTextFromFile(const QUrl& fileUrl);
  // Parse pda::npda builder code into a form field-map { states, input, stack,
  // transitions, initial, initialStack, accept, acceptMode }. Empty map if nothing
  // recognisable was found.
  Q_INVOKABLE QVariantMap importCpp(const QString& code) const;
  // Put text on the system clipboard without disturbing on-screen selection/scroll.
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
  void refreshTrace();     // rebuild m_trace + m_runTrace from the machine's recorded path
  bool applyMove(int index);  // step + refresh the trace + emit signals
  void autoStep();  // one tick of an animated run
  QStringList tokenizeWord(const QString& word) const;
  void persistDefinition(const QString& statesCsv, const QString& inputCsv,
                         const QString& stackCsv, const QString& transitionsText,
                         const QString& initial, const QString& initialStack,
                         const QString& acceptCsv, int acceptMode, bool strict);
  void restoreSavedDefinition();

  pdadef::PdaDefinition m_def;
  QVariantList m_transitions;  // snapshot of m_def.transitionsVariant()
  QString m_error;
  QStringList m_warnings;
  // Per-line diagnostics from the last parse (see the Q_PROPERTYs).
  QVariantList m_txErrorLines, m_txWarningLines;
  QHash<int, QStringList> m_txMessages;  // 0-based line -> message(s), for hover tips

  PdaMachine m_machine;

  QString m_savedStates, m_savedInput, m_savedStack, m_savedTransitions, m_savedInitial,
      m_savedInitialStack, m_savedAccept;
  int m_savedAcceptMode = 0;
  bool m_savedStrict = false;

  QTimer* m_timer = nullptr;
  int m_stepInterval = 700;
  QString m_log;
  QStringList m_trace;
  QVariantList m_runTrace;  // structured per-step trace up to runCursor
};
