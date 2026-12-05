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
  // Apply the i-th currently-available move; returns true iff it fired.
  bool stepIndex(int index);
  // Return to the start configuration, keeping the loaded input.
  void reset();
  // Forget the machine and all run state (built() becomes false).
  void clear();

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
};
