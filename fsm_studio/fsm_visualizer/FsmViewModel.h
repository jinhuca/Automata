#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include "CoreBridge.h"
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
  // True when the built definition has at least one ε-move. Gates the "Remove ε"
  // transform button (only meaningful for an ε-NFA).
  Q_PROPERTY(bool hasEpsilon READ hasEpsilon NOTIFY definitionChanged)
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
  // True when the last-built machine is already the unique minimal DFA (no
  // unreachable states and no two equivalent states). Drives the "minimal" chip
  // and hides the Minimize button. Meaningful only when built and deterministic.
  Q_PROPERTY(bool minimal READ minimal NOTIFY definitionChanged)
  // The most recent teaching transform's derivation (NFA→DFA subset construction
  // or DFA minimization): a list of step maps { title, detail, columns, rows,
  // classes, edges } for the Steps panel. Empty when no transform has run since
  // the last manual build / open.
  Q_PROPERTY(QVariantList derivation READ derivation NOTIFY derivationChanged)
  // Language-property report of the built machine for the Analysis tab (empty map
  // when nothing is built): a map of { deterministic, stateCount, symbolCount,
  // transitionCount, acceptCount, reachableCount, empty, finite, total, minimal,
  // universalKnown, universal, hasShortestAccepted, shortestAccepted,
  // hasShortestRejected, shortestRejected }. Computed on demand (the panel reads
  // it only while the Analysis tab is open).
  Q_PROPERTY(QVariantMap analysis READ analysis NOTIFY definitionChanged)

  // --- transducer (Moore / Mealy) outputs, persisted with the document ---
  // The machine STRUCTURE is the ordinary acceptor; these hold the OUTPUT layered
  // on top. transducerKind is "moore" | "mealy"; the two text buffers are the
  // annotation editors' contents (Moore: "state : out" lines; Mealy: "from, sym :
  // out" lines). transducerOverlay toggles showing the outputs on the canvas.
  // transducerKind has its OWN notify (not the shared transducerChanged) so a QML
  // binding on the kind doesn't re-evaluate every time the output buffers change —
  // that cross-dependency formed a binding loop with the editor's prefill-on-change.
  Q_PROPERTY(QString transducerKind READ transducerKind WRITE setTransducerKind NOTIFY transducerKindChanged)
  Q_PROPERTY(QString mooreOutputs READ mooreOutputs WRITE setMooreOutputs NOTIFY transducerChanged)
  Q_PROPERTY(QString mealyOutputs READ mealyOutputs WRITE setMealyOutputs NOTIFY transducerChanged)
  Q_PROPERTY(bool transducerOverlay READ transducerOverlay WRITE setTransducerOverlay NOTIFY transducerChanged)
  // Parsed output maps for the canvas overlay (non-empty outputs only).
  // transducerStateOutputs: state name -> output (Moore). transducerEdgeOutputs:
  // "from\u001fsymbol" -> output (Mealy).
  Q_PROPERTY(QVariantMap transducerStateOutputs READ transducerStateOutputs NOTIFY transducerChanged)
  Q_PROPERTY(QVariantMap transducerEdgeOutputs READ transducerEdgeOutputs NOTIFY transducerChanged)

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
  // The loaded input word as its full symbol list (length runLen), so a transport
  // "tape" can show the whole word at once with a read-head at runCursor: symbols
  // before the cursor are consumed, the one at the cursor is next to read, the rest
  // are pending. Empty when no word is loaded.
  Q_PROPERTY(QStringList runTape READ runTape NOTIFY runChanged)
  // The transducer output emitted for the prefix consumed so far (the first
  // runCursor symbols of the loaded word), as a space-separated string. Empty
  // unless a transducer overlay is active and its outputs are defined. For a
  // Moore machine the string carries one symbol per visited state (so runCursor+1
  // symbols, starting with the initial state's output); for Mealy one symbol per
  // consumed transition. Lets the run transport "emit as you scrub".
  Q_PROPERTY(QString runOutput READ runOutput NOTIFY runChanged)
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

  QStringList states() const { return fsmbridge::toQ(m_def.states); }
  QStringList symbols() const { return fsmbridge::toQ(m_def.symbols); }
  QStringList acceptStates() const { return fsmbridge::toQ(m_def.accept); }
  QString initialState() const { return fsmbridge::toQ(m_def.initial); }
  QVariantList transitions() const { return fsmbridge::transitionsVar(m_def); }
  QVariantMap entryActions() const { return fsmbridge::actionsVar(m_def.entry); }
  QVariantMap exitActions() const { return fsmbridge::actionsVar(m_def.exit); }
  // Same data as the `transitions` property, but as a method: QML reads a
  // QVariantList *property* by re-invoking the getter on every access by every
  // binding that touches it (rebuilding the whole list each time), which storms
  // into a multi-second freeze on a large machine. The view snapshots this once
  // per definitionChanged into a plain property instead. See GraphView transList.
  Q_INVOKABLE QVariantList transitionList() const { return fsmbridge::transitionsVar(m_def); }
  QString error() const { return m_error; }
  QStringList warnings() const { return m_warnings; }
  bool deterministic() const { return m_def.deterministic; }
  bool hasEpsilon() const;
  bool minimal() const;
  QVariantMap analysis() const;
  QString transducerKind() const { return m_transducerKind; }
  void setTransducerKind(const QString& kind);
  QString mooreOutputs() const { return m_mooreOutputs; }
  void setMooreOutputs(const QString& text);
  QString mealyOutputs() const { return m_mealyOutputs; }
  void setMealyOutputs(const QString& text);
  bool transducerOverlay() const { return m_transducerOverlay; }
  void setTransducerOverlay(bool on);
  QVariantMap transducerStateOutputs() const;
  QVariantMap transducerEdgeOutputs() const;
  QVariantList derivation() const { return m_derivation; }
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
  QStringList activeStates() const { return fsmbridge::toQ(m_machine.activeStates()); }
  bool live() const { return m_machine.live(); }
  bool accepted() const { return m_machine.accepted(); }
  QStringList available() const { return fsmbridge::toQ(m_machine.available()); }
  bool running() const;
  int runCursor() const { return m_cursor; }
  int runLen() const { return static_cast<int>(m_word.size()); }
  QStringList runTape() const { return m_word; }
  QString runOutput() const;
  int stepInterval() const { return m_stepInterval; }
  void setStepInterval(int ms);
  QVariantList pathSets() const;
  QVariantList runTrace() const;
  QVariantList firedEdges() const { return fsmbridge::edgesVar(m_machine.firedEdges()); }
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
  Q_INVOKABLE QVariantMap convertToDfa();
  // Remove ε-moves, producing an equivalent ε-free NFA over the same states; returns
  // the same form field-map as convertToDfa() and records the per-state derivation.
  // Empty map when nothing is built.
  Q_INVOKABLE QVariantMap removeEpsilon();
  // Complete a partial DFA into a total one (missing moves routed to a non-accepting
  // "∅" dead state); same language, same form field-map + derivation as convertToDfa().
  // Empty map when nothing is built.
  Q_INVOKABLE QVariantMap completeDfa();
  // Build the unique minimal DFA (Moore partition refinement) from the current
  // definition and return it as the same form field-map as convertToDfa(), for
  // the view to load + rebuild. Records the refinement derivation (see the
  // `derivation` property) so the Steps panel can narrate it. Empty map when
  // nothing is built.
  Q_INVOKABLE QVariantMap minimize();
  // Build an ε-NFA from a regular expression (Thompson's construction) and return
  // it as the same form field-map as convertToDfa(), for the view to load +
  // rebuild. Records the construction derivation (see `derivation`). On a parse
  // error, returns a map { error: "message" } instead and leaves the form alone.
  Q_INVOKABLE QVariantMap regexToNfa(const QString& regex);
  // Decide whether two regular expressions denote the same language (build an NFA
  // from each via Thompson, then run the equivalence check). Returns the same map as
  // checkEquivalence { known, equal, hasCounterexample, counterexample,
  // acceptedByThis } — `acceptedByThis` meaning the distinguishing word is matched by
  // `r1` (the left regex) only — or { error } if either regex fails to parse.
  Q_INVOKABLE QVariantMap regexEquivalence(const QString& r1, const QString& r2) const;
  // Record the Myhill–Nerode distinguishability derivation (the table-filling
  // algorithm) for the current machine into the `derivation` property, for the
  // Steps panel to narrate and tint by equivalence class. Pure insight — it changes
  // no machine (unlike Minimize, which performs the merge). Meaningful only for a
  // built DFA; on an NFA it records a single "convert to a DFA first" step.
  Q_INVOKABLE void showDistinguishability();
  // Derive an equivalent regular expression from the current (built) machine by
  // state elimination, returning it as a string ("∅" for the empty language, ""
  // when nothing is built). Records the elimination derivation (see `derivation`)
  // so the Steps panel can narrate it over the current machine.
  Q_INVOKABLE QString toRegex();
  // Right-linear grammar ⇄ NFA (see FsmGrammar). grammarToNfa builds an ε-NFA from
  // grammar text, returning the same form field-map as regexToNfa, or { error } on
  // a parse / non-right-linear error. toGrammar derives a right-linear grammar from
  // the current (built) machine as text ("" when nothing is built). Both record a
  // derivation (see `derivation`) like regexToNfa / toRegex.
  Q_INVOKABLE QVariantMap grammarToNfa(const QString& grammar);
  Q_INVOKABLE QString toGrammar();
  // Angluin's L✶ (see FsmLearn): actively learn the minimal DFA for the current
  // machine's language, answering membership queries by simulation and equivalence
  // queries against the hypothesis. Returns the learned DFA as the same form
  // field-map convertToDfa() returns (previewed, then Apply), or { error } on a
  // safety-cap / inconclusive outcome. Records the observation-table derivation.
  Q_INVOKABLE QVariantMap learnDfa();
  // Run a batch of test words against the built machine (empty list when nothing
  // is built). `text` is one word per line; an optional leading "+ " marks a word
  // that should be accepted and "- " one that should be rejected. Returns a list
  // of rows { word, actual (bool), expected ("accept"/"reject"/""), checked
  // (bool), pass (bool) } for the Test tab.
  Q_INVOKABLE QVariantList runBatch(const QString& text) const;
  // Clear the Steps-panel derivation (called on a manual Build / Open so a stale
  // transform trace doesn't linger).
  Q_INVOKABLE void clearDerivation();
  // The current built definition as a form field-map { symbols, states,
  // transitions, initial, accept } — the same shape convertToDfa() returns. Used
  // by the Compare tab to hand one window's machine to another window's
  // checkEquivalence(). Empty map when nothing is built.
  Q_INVOKABLE QVariantMap definitionMap() const;
  // A sample of the machine's language for the Analysis tab's language explorer:
  // up to `maxCount` words in L and `maxCount` not in L, shortest-first (length-lex),
  // searched up to length `maxLen`. Returns { built, accepted (QStringList of display
  // words, "ε" for the empty word, symbols space-joined), rejected (same), moreAccepted,
  // moreRejected, boundHit }. Each display word reloads as a run word via loadWord().
  Q_INVOKABLE QVariantMap enumerateLanguage(int maxCount = 25, int maxLen = 14) const;
  // Pumping-lemma demonstration for L(M): a decomposition w = x y z (y the loop,
  // |xy| ≤ p) and a few pumped words x yⁱ z with their acceptance. Returns { built,
  // found, pumpingLength, note, x, y, z (each a QStringList of symbols), samples
  // (list of { i, text (display), accepted }) }. `found` is false for an empty or
  // finite language (nothing of length ≥ p to pump).
  Q_INVOKABLE QVariantMap pumpingAnalysis(int sampleUpTo = 4) const;
  // Decide whether the current (built) machine and the machine described by
  // `otherForm` (a form field-map, as definitionMap() produces) accept the same
  // language, over the union of their alphabets. Returns a map
  // { built (bool: this machine is built), known (bool: decided within the search
  // cap), equal (bool), counterexample (string, "ε" for the empty word),
  // hasCounterexample (bool), acceptedByThis (bool: of the counterexample, this
  // machine accepts it and the other rejects) }.
  Q_INVOKABLE QVariantMap checkEquivalence(const QVariantMap& otherForm) const;
  // Closure operations producing a new machine, returned as a form field-map (the
  // same shape convertToDfa() returns) for the view to open in a fresh window.
  // Empty map when this machine isn't built.
  //   complementMachine()  — the complement DFA (Σ* \ L) of the current machine.
  //   combineMachine(op, otherForm) — the product DFA of the current machine and
  //   the machine described by `otherForm`, over the union of their alphabets;
  //   `op` is "union", "intersection" or "difference". Unlike the others this
  //   returns { machine: <form map>, derivation } — the product construction narrated
  //   step by step (rule · reachable pairs · summary) for the Steps panel.
  Q_INVOKABLE QVariantMap complementMachine() const;
  Q_INVOKABLE QVariantMap combineMachine(const QString& op, const QVariantMap& otherForm) const;
  // Regular-operation constructions returning a new machine (an ε-NFA) to open in a
  // new window: reverse (wᴿ), Kleene star (L*), and concatenation (L(this)·L(other),
  // the other given as its definitionMap()). Empty map when nothing is built.
  Q_INVOKABLE QVariantMap reverseMachine() const;
  Q_INVOKABLE QVariantMap starMachine() const;
  Q_INVOKABLE QVariantMap concatMachine(const QVariantMap& otherForm) const;
  // Symmetric-difference product A △ B of the current machine and `otherForm`, for
  // the Compare tab's "equivalence as a product" teaching view. Returns
  //   { machine, derivation, equivalent (bool), word, witness }
  // where `machine` is the A △ B DFA (same shape convertToDfa() returns) to open in
  // a fresh window, `derivation` is the step-by-step narration to install there (see
  // setDerivation), and `word`/`witness` describe the shortest distinguishing word.
  // Empty map when this machine isn't built.
  Q_INVOKABLE QVariantMap symmetricDifferenceProduct(const QVariantMap& otherForm) const;
  // Containment product A \ B of the current machine (A) and `otherForm` (B), for the
  // Compare tab's "is A a sub-language of B?" teaching view. Returns
  //   { machine, derivation, contained (bool), word, witness }
  // where `machine` is the A \ B DFA (same shape convertToDfa() returns) to open in a
  // fresh window, `derivation` is the step-by-step narration to install there, and
  // `word`/`witness` describe the shortest counterexample (a word A accepts but B
  // rejects) when A ⊄ B. This is directional — swap the operands to test B ⊆ A. Empty
  // map when this machine isn't built.
  Q_INVOKABLE QVariantMap containmentProduct(const QVariantMap& otherForm) const;
  // Install a derivation computed elsewhere (e.g. the product above) as this window's
  // Steps narration, so a freshly opened result window can narrate + tint its canvas.
  Q_INVOKABLE void setDerivation(const QVariantList& steps);
  // Grade the current (built) machine for the Practice tab against an exercise whose
  // target language is given as a regular expression. Returns
  // { built (bool), referenceError (string, set only when the reference regex won't
  // parse), known, equal (bool: the answer is correct), hasCounterexample,
  // counterexample (string, "ε" for the empty word), acceptedByThis (bool: of the
  // distinguishing word, the user's machine accepts it — so it is wrongly accepted
  // when the target rejects it) }. The reference is compiled with the same
  // Thompson construction as the Regex field, then compared by language equivalence.
  Q_INVOKABLE QVariantMap gradeAgainstRegex(const QString& referenceRegex) const;
  // Generate a fresh random practice exercise at `level` ("easy"/"medium"/"hard",
  // or any other string for a mix). Returns { level, kind, title, prompt, reference,
  // symbols, hints (list), seed } — the same shape the Practice panel's bank entries
  // use, so grading reuses gradeAgainstRegex(reference). See FsmExercise.
  Q_INVOKABLE QVariantMap randomExercise(const QString& level) const;

  // --- transducers (Moore / Mealy) ---
  // Simulate a transducer over the current machine's structure. `kind` is "moore"
  // or "mealy"; `outputsText` carries the output annotations — per state
  // ("state : out") for Moore, per transition ("from, sym : out") for Mealy; `word`
  // is the input (whitespace/comma separated). Returns { built, ok (a defined path
  // existed for the whole word), output (string), states, inputs, outputs }.
  Q_INVOKABLE QVariantMap runTransducer(const QString& kind, const QString& outputsText,
                                        const QString& word) const;
  // Convert the transducer to the other kind. Moore→Mealy keeps the machine and
  // returns { kind:"mealy", outputsText }. Mealy→Moore may split states and returns
  // { kind:"moore", outputsText, machine (a form field-map to open in a new window),
  // split (bool: states were duplicated) }. Empty map when nothing is built.
  Q_INVOKABLE QVariantMap convertTransducer(const QString& kind, const QString& outputsText) const;
  // Minimize the transducer: merge states that compute the same output function,
  // giving the smallest machine with the same input→output behaviour. Records the
  // refinement derivation (see the `derivation` property) so the Steps panel can
  // narrate it. Returns { kind, machine (a form field-map to open in a new window),
  // outputsText (the merged machine's outputs), merged (bool: the state count
  // dropped) }. Empty map when nothing is built.
  Q_INVOKABLE QVariantMap minimizeTransducer(const QString& kind, const QString& outputsText);
  // Decide whether this window's transducer computes the same input→output function
  // as another open document's, both read as `kind`. `outputsText` is this
  // machine's outputs; `otherForm` is the other window's definitionMap() and
  // `otherOutputsText` its outputs for the same kind. Returns { built, known, equal,
  // hasCounterexample, counterexample (input word, "λ" for empty), outThis, outOther
  // (the output each emits on it), reason }. Empty map when nothing is built.
  Q_INVOKABLE QVariantMap checkTransducerEquivalence(const QString& kind,
                                                     const QString& outputsText,
                                                     const QVariantMap& otherForm,
                                                     const QString& otherOutputsText);
  // Compose this window's transducer with another open document's into their
  // cascade (a Mealy machine): run the `first` machine on the input and feed each
  // symbol it emits into the `second`. `order` picks which is first — "thisFirst"
  // (this ▸ other) or "otherFirst" (other ▸ this). Each side is read as its own
  // kind (`thisKind` / `otherKind`) and converted to Mealy as needed. Returns
  // { ok, kind:"mealy", machine (a form field-map to open in a new window),
  // outputsText }. Empty map when nothing is built.
  Q_INVOKABLE QVariantMap composeTransducer(const QString& order,
                                            const QString& thisKind,
                                            const QString& thisOutputsText,
                                            const QVariantMap& otherForm,
                                            const QString& otherKind,
                                            const QString& otherOutputsText);
  // Blank output annotations for the current machine, to prefill the editor: one
  // line per state (Moore) or per transition (Mealy), each with an empty output.
  Q_INVOKABLE QString defaultTransducerOutputs(const QString& kind) const;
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
  // Emit the machine as a JFLAP .jff document (the de-facto academic interchange
  // format) so it can be opened in JFLAP or shared with coursework.
  Q_INVOKABLE QString exportJflap() const;
  // Emit the machine as a standalone TikZ picture (tikz `automata` library) for
  // dropping an automaton diagram straight into a LaTeX paper or coursework.
  Q_INVOKABLE QString exportTikz() const;
  // Write a printable PDF "handout" of the machine to fileUrl: the title, the diagram
  // image at diagramPngPath, the formal definition, and (when includeAnalysis) a
  // language-property summary. The caller grabs the canvas to the PNG first. Returns
  // true on success.
  Q_INVOKABLE bool exportHandoutPdf(const QUrl& fileUrl, const QString& title,
                                    const QString& diagramPngPath, bool includeAnalysis);
  // A unique path in the system temp dir with the given suffix (e.g. "png"), for the
  // transient diagram grab behind exportHandoutPdf. Not auto-deleted.
  Q_INVOKABLE QString tempFilePath(const QString& suffix) const;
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
  // Parse a JFLAP .jff document into the same definition map. States carry ids +
  // names; Σ is inferred from the transition reads; an empty read is an ε-move.
  Q_INVOKABLE QVariantMap importJflap(const QString& xml) const;

 signals:
  void definitionChanged();
  void runChanged();
  void logChanged();
  void derivationChanged();
  void transducerChanged();
  void transducerKindChanged();   // fires only when the Moore/Mealy kind itself changes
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

  // The last teaching transform's derivation (subset construction / minimization),
  // as the QML step model. See the `derivation` property.
  QVariantList m_derivation;

  // Transducer output annotations (see the transducer Q_PROPERTYs). Persisted with
  // the document by the QML layer; the machine structure stays the acceptor.
  QString m_transducerKind = QStringLiteral("moore");
  QString m_mooreOutputs;
  QString m_mealyOutputs;
  bool m_transducerOverlay = false;
};
