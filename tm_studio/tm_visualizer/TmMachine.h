#pragma once

#include <QHash>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>

#include "TmDefinition.h"

// Pure C++ simulator for a deterministic single-tape Turing machine. It owns no Qt
// object machinery (QObject lives in TmViewModel) — just the tape, the head and the
// recorded computation path that the UI scrubs over.
//
// The tape is two-way infinite; cells default to the blank symbol and are stored
// sparsely. A "configuration" is (state, tape, head). The machine records the whole
// visited path of configurations as it steps so the UI can seek / step back / replay
// exactly like fsm_studio's run bar: pos() is the cursor (configs applied from the
// start), frontier() the recorded length. The path is extended lazily.
class TmMachine {
 public:
  // One recorded configuration plus the rule that produced it.
  struct Rec {
    QString state;
    QMap<long, QString> tape;  // sparse; absent cell == blank
    long head = 0;
    long lo = 0, hi = 0;       // written extent, for display framing
    bool start = false;        // the initial configuration
    // The rule applied to REACH this config (meaningless when start == true).
    QString from, read, write, to;
    tmdef::Move move = tmdef::Move::Stay;
    // Terminal status of THIS config: "" (can step), "accept", "reject",
    // "stuck" (no rule) or "limit" (step cap hit).
    QString status;
  };

  // Rebuild from a definition. Clears any run.
  void build(const tmdef::TmDefinition& def);
  void clear();
  bool built() const { return m_built; }

  // Load an input word (reset to the start configuration). The word is split on
  // whitespace when it contains any, else per character.
  void setInput(const QString& word);
  const QString& input() const { return m_input; }

  // --- transport over the recorded path ---
  void stepForward();   // replay forward, or extend the path by one step
  void stepBack();      // move the cursor back one config
  void seek(int pos);   // extend/replay so the cursor lands on `pos`
  void restart();       // cursor back to the start config (keep the path)
  void reset();         // drop the path, back to the start configuration

  int pos() const { return m_pos; }                 // cursor (0..frontier)
  int frontier() const { return m_recs.isEmpty() ? 0 : int(m_recs.size()) - 1; }  // recorded steps

  // --- current-configuration readout ---
  QString current() const;
  QString headSymbol() const;  // the symbol under the head now
  long headPos() const;
  bool accepted() const { return statusIs(QStringLiteral("accept")); }
  bool rejected() const { return statusIs(QStringLiteral("reject")); }
  bool stuck() const { return statusIs(QStringLiteral("stuck")); }
  bool halted() const { return !m_recs.isEmpty() && !cur().status.isEmpty(); }

  // Tape cells around the head for display: each { sym, index, head }.
  QVariantList tapeCells(int pad = 12) const;
  // The tape contents from the head rightwards (to the written extent), joined.
  QString tapeFromHead() const;
  // The whole written tape at the cursor, with surrounding blanks trimmed — the
  // machine's "output" when viewed as a transducer.
  QString tapeString() const;

  // The applicable rule(s) at the cursor — 0 or 1 for a DTM — as { read, write,
  // move, to, label }. Drives the "available moves" list.
  QVariantList availableMoves() const;
  // States visited from the start up to the cursor.
  QStringList path() const;
  QString lastFrom() const;
  QString lastRead() const;
  QString lastTo() const;

  // Pure query: does the machine accept the word? (fresh simulation up to the cap.)
  bool accepts(const QString& word) const;

  // Terminal outcome of a fresh simulation on `word`, run to a halt or the step cap.
  struct Outcome {
    QString status;   // "accept" | "reject" | "stuck" | "limit"
    int steps = 0;    // number of steps taken before halting / hitting the cap
    QString output;   // the final tape (trimmed) — the transducer output
  };
  Outcome run(const QString& word) const;

  // The full recorded path up to the cursor as structured maps (for the trace
  // panel): each { index, state, head, read, write, move, to, tape, status }.
  QVariantList recordedSteps() const;

  int stepCap() const { return kStepCap; }

 private:
  static constexpr int kStepCap = 10000;  // guard against non-halting runs

  const Rec& cur() const { return m_recs[m_pos]; }
  bool statusIs(const QString& s) const { return !m_recs.isEmpty() && cur().status == s; }
  QString blank() const { return m_def.blank; }
  QString cellAt(const Rec& r, long idx) const;
  QString tapeOf(const Rec& r) const;  // written tape, surrounding blanks trimmed
  void computeStatus(Rec& r) const;
  bool extend();  // append one more config past the frontier; false if halted

  tmdef::TmDefinition m_def;
  bool m_built = false;
  QString m_input;
  // (state \x1f read) -> rules. DTM uses the first; extra rules are a parse warning.
  QHash<QString, QList<tmdef::Transition>> m_delta;

  QVector<Rec> m_recs;  // index 0 == start configuration
  int m_pos = 0;
};
