#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

#include <functional>
#include <string>
#include <vector>

#include "FsmDefinition.h"
#include "fsm.hpp"

// Wraps a generic fsm::nfa<std::string,std::string> and the live run state it
// produces (the active set of states, acceptance, available symbols, the visited
// active-set trace and the edges that fired most recently). Active-set (subset)
// simulation: a DFA is just the special case where the active set never exceeds
// one state. Plain C++ — no QObject and no timer; run *pacing* (the animation) is
// a UI concern that lives in FsmViewModel. A log sink callback routes the NFA's
// transition trace and "ignored" notices back to the view-model's activity log.
class FsmMachine {
 public:
    using Logger = std::function<void(const QString&)>;
    void setLogger(Logger sink) { m_log = std::move(sink); }

    // (Re)assemble the machine from a parsed definition and reset to s₀'s ε-closure.
    void build(const fsmdef::FsmDefinition& def);
    // Apply one symbol; returns true iff at least one edge fired.
    bool step(const QString& symbol);
    // Return to the start active set (no-op when not built).
    void reset();
    // Forget the machine and all run state (built() becomes false).
    void clear();

    // Pure query: does some computation accept `word`? (Does not touch live state.)
    bool accepts(const QStringList& word) const;

    bool built() const { return m_built; }
    // The active set of states, sorted. Empty when the machine is stuck/dead.
    QStringList activeStates() const { return m_active; }
    bool live() const { return m_live; }
    bool accepted() const { return m_accepted; }
    bool deterministic() const { return m_deterministic; }
    QStringList available() const { return m_available; }
    // The active set after each consumed symbol since the last reset, element 0
    // being the start set. Lets the transport replay/scrub by cursor.
    QList<QStringList> pathSets() const { return m_pathSets; }
    // Edges that fired on the most recent step: each entry { from, symbol, to }.
    QVariantList firedEdges() const { return m_firedEdges; }

 private:
    // Pull active/live/accepted/available out of the NFA into the cached fields.
    void refresh();

    fsm::nfa<std::string, std::string> m_nfa;
    bool m_built = false;
    bool m_deterministic = true;
    QStringList m_active;
    bool m_live = false;
    bool m_accepted = false;
    QStringList m_available;
    QList<QStringList> m_pathSets;  // active set after each consumed symbol
    QVariantList m_firedEdges;      // edges fired on the most recent step
    Logger m_log;
};
