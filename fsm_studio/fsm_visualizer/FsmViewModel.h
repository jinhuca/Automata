#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include "FsmDefinition.h"
#include "FsmMachine.h"

class QTimer;

// QML-facing view-model (MVVM): exposes the FSM definition, live run state and
// commands that QML data-binds to. It owns no domain logic itself — it
// orchestrates the single-responsibility helpers: fsmdef (parse/validate the
// definition), FsmMachine (build + run the fsm::dfa), FsmCodecs (C++/DOT
// serialize + parse) and fsmstore (file I/O) — and adds the UI-level concerns:
// run animation pacing (QTimer), the activity log and QSettings persistence.
class FsmViewModel : public QObject {
  Q_OBJECT
  QML_ELEMENT

  // --- definition (parsed from the form) ---
  Q_PROPERTY(QStringList states READ states NOTIFY definitionChanged)
  Q_PROPERTY(QStringList symbols READ symbols NOTIFY definitionChanged)
  Q_PROPERTY(QStringList acceptStates READ acceptStates NOTIFY definitionChanged)
  Q_PROPERTY(QString initialState READ initialState NOTIFY definitionChanged)
  // Each entry is a map { from, symbol, to }.
  Q_PROPERTY(QVariantList transitions READ transitions NOTIFY definitionChanged)
  // Per-state entry/exit action text, keyed by state name (annotated states only).
  Q_PROPERTY(QVariantMap entryActions READ entryActions NOTIFY definitionChanged)
  Q_PROPERTY(QVariantMap exitActions READ exitActions NOTIFY definitionChanged)
  // Fatal error that blocked the last build (empty when the build succeeded).
  Q_PROPERTY(QString error READ error NOTIFY definitionChanged)
  // Non-fatal issues from the last build (duplicates, inferred/undeclared names,
  // malformed lines, nondeterminism). The machine still builds.
  Q_PROPERTY(QStringList warnings READ warnings NOTIFY definitionChanged)
  // True when the definition is deterministic (no ε-moves, ≤1 target per
  // (from, symbol)). Drives the DFA/NFA badge.
  Q_PROPERTY(bool deterministic READ deterministic NOTIFY definitionChanged)
  // 0-based line numbers (within each field's text) carrying a diagnostic from the
  // last build, split by severity. Feed to the LineHighlighter on the matching
  // TextArea so the offending transition/action lines are underlined (error = red,
  // warning = amber).
  Q_PROPERTY(QVariantList transitionErrorLines READ transitionErrorLines NOTIFY definitionChanged)
  Q_PROPERTY(
      QVariantList transitionWarningLines READ transitionWarningLines NOTIFY definitionChanged)
  Q_PROPERTY(QVariantList actionErrorLines READ actionErrorLines NOTIFY definitionChanged)
  Q_PROPERTY(QVariantList actionWarningLines READ actionWarningLines NOTIFY definitionChanged)
  // True when the last-built definition is deterministic: it exports as the
  // simpler fsm::dfa; a machine with ε-moves or multiple targets per (from,
  // symbol) exports as fsm::nfa. Drives the Export menu's C++ label.
  Q_PROPERTY(bool deterministic READ deterministic NOTIFY definitionChanged)

  // --- live run state ---
  Q_PROPERTY(bool built READ built NOTIFY runChanged)
  // The active set of states (subset simulation); a DFA keeps this at size ≤ 1.
  Q_PROPERTY(QStringList activeStates READ activeStates NOTIFY runChanged)
  Q_PROPERTY(bool live READ live NOTIFY runChanged)
  Q_PROPERTY(bool accepted READ accepted NOTIFY runChanged)
  Q_PROPERTY(QStringList available READ available NOTIFY runChanged)
  Q_PROPERTY(bool running READ running NOTIFY runChanged)
  // Word-playback transport (graph_algo-style): the loaded input word is a fixed
  // sequence the user can scrub. runCursor = symbols consumed (0..runLen);
  // runLen = number of symbols in the loaded word (0 when none is loaded).
  Q_PROPERTY(int runCursor READ runCursor NOTIFY runChanged)
  Q_PROPERTY(int runLen READ runLen NOTIFY runChanged)
  // Milliseconds between steps during an animated run (tunable from the UI).
  Q_PROPERTY(int stepInterval READ stepInterval WRITE setStepInterval NOTIFY stepIntervalChanged)
  // The active set after each consumed symbol since the last reset (the trace of
  // the run); each element is a QStringList. Element 0 is the start set.
  Q_PROPERTY(QVariantList pathSets READ pathSets NOTIFY runChanged)
  // Per-step run trace for the Log tab: one map per consumed symbol since the last
  // reset, each { index (1-based), total, from (QStringList), symbol, to
  // (QStringList), entry (QStringList), exit (QStringList) }. Derived from pathSets
  // + the loaded word + the definition's entry/exit actions.
  Q_PROPERTY(QVariantList runTrace READ runTrace NOTIFY runChanged)
  // Edges that fired on the most recent step (for edge highlighting); each entry is
  // a map { from, symbol, to }. There may be several (NFA) or none.
  Q_PROPERTY(QVariantList firedEdges READ firedEdges NOTIFY runChanged)
  Q_PROPERTY(QString log READ log NOTIFY logChanged)

  // Last-built definition, restored from QSettings so the form reloads on launch.
  Q_PROPERTY(QString savedSymbols READ savedSymbols CONSTANT)
  Q_PROPERTY(QString savedStates READ savedStates CONSTANT)
  Q_PROPERTY(QString savedTransitions READ savedTransitions CONSTANT)
  Q_PROPERTY(QString savedInitial READ savedInitial CONSTANT)
  Q_PROPERTY(QString savedAccept READ savedAccept CONSTANT)
  Q_PROPERTY(QString savedActions READ savedActions CONSTANT)
  // Whether strict validation was on for the last build (restores the toggle).
  Q_PROPERTY(bool savedStrict READ savedStrict CONSTANT)

 public:
  explicit FsmViewModel(QObject* parent = nullptr);
  ~FsmViewModel();

  QStringList states() const { return m_def.states; }
  QStringList symbols() const { return m_def.symbols; }
  QStringList acceptStates() const { return m_def.accept; }
  QString initialState() const { return m_def.initial; }
  QVariantList transitions() const { return m_def.transitions; }
  QVariantMap entryActions() const { return m_def.entryActions; }
  QVariantMap exitActions() const { return m_def.exitActions; }
  // Same data as the `transitions` property, but as a method: QML reads a
  // QVariantList *property* by re-invoking the getter on every access by every
  // binding that touches it (rebuilding the whole list each time), which storms
  // into a multi-second freeze on a large machine. The view snapshots this once
  // per definitionChanged into a plain property instead. See GraphView transList.
  Q_INVOKABLE QVariantList transitionList() const { return m_def.transitions; }
  QString error() const { return m_error; }
  QStringList warnings() const { return m_warnings; }
  bool deterministic() const { return m_def.deterministic; }
  QVariantList transitionErrorLines() const { return m_txErrorLines; }
  QVariantList transitionWarningLines() const { return m_txWarningLines; }
  QVariantList actionErrorLines() const { return m_actErrorLines; }
  QVariantList actionWarningLines() const { return m_actWarningLines; }
  // The diagnostic message(s) on a given 0-based line of the Transitions / State
  // actions field from the last build, joined by newlines (empty when the line is
  // clean). Used by the editors' hover tooltips.
  Q_INVOKABLE QString transitionMessageAt(int line) const;
  Q_INVOKABLE QString actionMessageAt(int line) const;
  bool built() const { return m_machine.built(); }
  QStringList activeStates() const { return m_machine.activeStates(); }
  bool live() const { return m_machine.live(); }
  bool accepted() const { return m_machine.accepted(); }
  QStringList available() const { return m_machine.available(); }
  bool running() const;
  int runCursor() const { return m_cursor; }
  int runLen() const { return static_cast<int>(m_word.size()); }
  int stepInterval() const { return m_stepInterval; }
  void setStepInterval(int ms);
  QVariantList pathSets() const;
  QVariantList runTrace() const;
  QVariantList firedEdges() const { return m_machine.firedEdges(); }
  QString log() const { return m_log; }
  QString savedSymbols() const { return m_savedSymbols; }
  QString savedStates() const { return m_savedStates; }
  QString savedTransitions() const { return m_savedTransitions; }
  QString savedInitial() const { return m_savedInitial; }
  QString savedAccept() const { return m_savedAccept; }
  QString savedActions() const { return m_savedActions; }
  bool savedStrict() const { return m_savedStrict; }

  // Parse the form fields and (re)build the machine. transitionsText is a list of
  // "from, symbol, to" triples separated by ';' or newlines; actionsText is a
  // list of "state : entry : exit" lines (either action may be blank). When
  // `strict` is true, otherwise-repaired issues (undeclared names, malformed or
  // duplicate lines, unknown accept/action states) become fatal and block the
  // build; a valid NFA still builds (see fsmdef::parseDefinition).
  Q_INVOKABLE void build(const QString& symbolsCsv, const QString& statesCsv,
                         const QString& transitionsText, const QString& initial,
                         const QString& acceptCsv, const QString& actionsText,
                         bool strict = false);
  Q_INVOKABLE void step(const QString& symbol);  // apply one symbol immediately
  Q_INVOKABLE void runWord(const QString& word);  // load the word, then play from the start
  Q_INVOKABLE void reset();                       // back to s₀
  // Build an equivalent DFA from the current definition by subset construction and
  // return it as a form field-map { symbols, states, transitions, initial, accept }
  // for the view to load + rebuild (same shape as openDefinition). Empty map when
  // nothing is built. Subset states are named "{q0|q1}" (comma-free so they survive
  // the CSV form fields).
  Q_INVOKABLE QVariantMap convertToDfa() const;
  Q_INVOKABLE void stopRun();                     // halt an animation
  Q_INVOKABLE void clearAll();

  // --- word-playback transport (mirrors graph_algo's run bar) ---
  // Load `word` as the run sequence (tokenised by whitespace/commas) and rewind to
  // the start, without playing. Enables the transport (seek/step/play).
  Q_INVOKABLE void loadWord(const QString& word);
  Q_INVOKABLE void seek(int pos);        // jump to `pos` symbols consumed (silent replay)
  Q_INVOKABLE void stepForward();        // consume the next symbol (animated)
  Q_INVOKABLE void stepBack();           // back up one symbol
  Q_INVOKABLE void restart();            // rewind to the start (seek 0)
  Q_INVOKABLE void play();               // auto-advance from the cursor to the end
  Q_INVOKABLE void pause();              // stop auto-advancing

  // Save/load the whole document (definition + view/run config) as JSON. The QML
  // layer assembles/applies the map; this just does the file + JSON I/O.
  Q_INVOKABLE bool saveToFile(const QUrl& fileUrl, const QVariantMap& data);
  Q_INVOKABLE QVariantMap loadFromFile(const QUrl& fileUrl);

  // Emit the current (built) machine as fsm::dfa/nfa builder code, ready to paste
  // into the library / Generator3. With asEnum = false the identity types are
  // std::string; with asEnum = true the export generates strongly-typed
  // `enum class State` / `enum class Event` plus a name() table.
  Q_INVOKABLE QString exportCpp(bool asEnum = false) const;
  // Emit the machine as a Graphviz DOT digraph (abstract; Graphviz lays it out).
  Q_INVOKABLE QString exportDot() const;
  // Write arbitrary text (e.g. generated code) to a file.
  Q_INVOKABLE bool saveTextToFile(const QUrl& fileUrl, const QString& text);
  // Read a text file (for importing C++); empty string on failure.
  Q_INVOKABLE QString readTextFromFile(const QUrl& fileUrl);
  // Append a line to the activity log (for QML-side status messages).
  Q_INVOKABLE void logMessage(const QString& line) { appendLog(line); }
  // Put text on the system clipboard. Used by the Log tab's Copy buttons so a copy
  // doesn't disturb the on-screen text (no select-all/scroll side effects).
  Q_INVOKABLE void copyToClipboard(const QString& text) const;
  // Parse fsm::dfa builder code (start/accept/on calls, any variable name) into a
  // definition map { symbols, states, transitions, initial, accept }. Empty map
  // if nothing recognisable was found.
  Q_INVOKABLE QVariantMap importCpp(const QString& code) const;
  // Parse a Graphviz DOT digraph into the same definition map. Accepting states
  // are doublecircle nodes; the initial state is the target of an edge from a
  // point/none-shaped marker node.
  Q_INVOKABLE QVariantMap importDot(const QString& code) const;

 signals:
  void definitionChanged();
  void runChanged();
  void logChanged();
  void stepIntervalChanged();
  // Emitted each time a transition actually fires (step or animated run), so the
  // view can animate the firing edge and pulse the entered state.
  void stepped();

 private:
  // Apply one symbol to the machine and emit the signals, WITHOUT stopping an
  // in-progress animated run. The public step() wraps this with stopRun() (a
  // manual step halts the animation); the run timer calls doStep() directly.
  void doStep(const QString& symbol);
  void advance();                 // consume the next word symbol (cursor++), animated
  void applyCursor(int pos);      // silent deterministic replay to `pos` symbols consumed
  void appendLog(const QString& line);
  // QSettings persistence of the raw form fields (prefill on next launch).
  void persistDefinition(const QString& symbolsCsv, const QString& statesCsv,
                         const QString& transitionsText, const QString& initial,
                         const QString& acceptCsv, const QString& actionsText, bool strict);
  void restoreSavedDefinition();

  fsmdef::FsmDefinition m_def;  // parsed definition (states/symbols/transitions/…)
  QString m_error;
  QStringList m_warnings;
  // Per-field diagnostic line numbers from the last parse (see the Q_PROPERTYs).
  QVariantList m_txErrorLines, m_txWarningLines, m_actErrorLines, m_actWarningLines;
  // 0-based line -> diagnostic message(s) on that line, for the hover tooltips.
  QHash<int, QStringList> m_txMessages, m_actMessages;

  FsmMachine m_machine;  // the fsm::dfa and live run state

  // Restored definition text (QSettings), used to prefill the form on launch.
  QString m_savedSymbols, m_savedStates, m_savedTransitions, m_savedInitial, m_savedAccept,
      m_savedActions;
  bool m_savedStrict = false;

  // run animation / word-playback transport
  QStringList m_word;         // the LIVE run sequence (may diverge via manual Steps)
  QStringList m_typedWord;    // the typed Word (textbox) — the anchor Restart returns to
  int m_cursor = 0;           // symbols consumed so far (0..m_word.size())
  bool m_suppressLog = false; // true during a silent seek replay (no log spam)
  QTimer* m_timer = nullptr;
  int m_stepInterval = 700;
  QString m_log;
};
