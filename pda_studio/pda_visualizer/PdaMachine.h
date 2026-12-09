#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

#include <functional>
#include <string>

#include "PdaDefinition.h"
#include "pda.hpp"

// Wraps a generic pda::npda<std::string,std::string,std::string> and the live run
// state it produces (current state, stack, remaining input, available moves, the
// visited path and the move that fired most recently). Plain C++ — no QObject and
// no timer; run *pacing* is a UI concern that lives in PdaViewModel. A log sink
// callback routes applied-move notices back to the view-model's activity log.
class PdaMachine {
 public:
  using Npda = pda::npda<std::string, std::string, std::string>;
  using Rule = Npda::rule_t;
  using Logger = std::function<void(const QString&)>;

  void setLogger(Logger sink) { m_log = std::move(sink); }

  // (Re)assemble the machine from a parsed definition and reset to the start ID.
  void build(const pdadef::PdaDefinition& def);
  // Load an input word (sequence of input symbols) and reset to the start ID.
  void setInput(const QStringList& word);
  // Apply the i-th currently-available move; returns true iff it fired. Extends the
  // recorded move path (branching: if the live position is behind the recorded
  // frontier, the future is truncated first).
  bool stepIndex(int index);
  // Silently replay the recorded move path to `target` moves applied from the start
  // (clamped to [0, frontier]); rebuilds the live configuration without logging.
  bool seek(int target);
  // Return to the start configuration, clearing the recorded path (keeps the input).
  void reset();
  // Forget the machine and all run state (built() becomes false).
  void clear();

  // Transport state over the recorded move path.
  int pos() const { return m_pos; }                       // moves applied from start
  int frontier() const { return static_cast<int>(m_moveLog.size()); }  // recorded length
  // The whole recorded path as structured step maps: element 0 is the start
  // configuration { kind:"start", state, stack, remaining }; each later element is
  // one applied move { kind:"step", from, to, input, pop, push, label, stack,
  // remaining }. Replays internally and restores the live position afterwards.
  QVariantList recordedSteps();

  // Pure query: does some computation accept `word`? (Does not touch live state.)
  bool accepts(const QStringList& word) const;

  bool built() const { return m_built; }
  QString current() const { return m_current; }
  QStringList stack() const { return m_stack; }           // top first
  QStringList remaining() const { return m_remaining; }   // next first
  bool accepted() const { return m_accepted; }
  bool stuck() const { return m_built && m_available.isEmpty(); }
  // Each entry: { input, pop, to, push, label } describing one applicable move.
  QVariantList availableMoves() const { return m_available; }
  QStringList path() const { return m_path; }
  QString lastFrom() const { return m_lastFrom; }
  QString lastInput() const { return m_lastInput; }
  QString lastTo() const { return m_lastTo; }

 private:
  void refresh();  // pull current/stack/remaining/accepted/available into the caches
  // Step the live configuration by one rule and update caches/path/pos; does NOT
  // touch the recorded move log. Shared by stepIndex() and the replay in seek().
  bool applyRule(const Rule& r);

  Npda m_npda;
  std::vector<Rule> m_lastAvailable;  // parallel to m_available, for stepIndex()
  bool m_built = false;
  QString m_current;
  QStringList m_stack;
  QStringList m_remaining;
  bool m_accepted = false;
  QVariantList m_available;
  QStringList m_path;                            // states visited since last reset
  QString m_lastFrom, m_lastInput, m_lastTo;     // most recent applied move
  Logger m_log;

  std::vector<std::string> m_input;  // loaded input word, for silent reset/replay
  std::vector<Rule> m_moveLog;       // recorded applied-move path (the scrub frontier)
  int m_pos = 0;                     // live position = moves applied from the start
  bool m_replaying = false;          // suppresses the subscribe logger during replay
};
