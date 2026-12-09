#pragma once

#include <QString>
#include <QStringList>

#include "FsmDefinition.h"

// Language-property analysis of a built machine (DFA or NFA) on the shared fsmdef
// model. Pure, QObject-free, in its own translation unit so it is unit-testable
// (mirrors FsmConvert / FsmMinimize / FsmRegex). The view-model's analysis() is a
// thin forward onto this; it answers "questions about the language" rather than
// transforming the machine.
namespace fsmanalyze {

// A report on the language L(M) and the machine's shape. Word fields are symbol
// lists (empty list = the empty word ε). The subset search behind
// universal/shortestRejected is capped; when the cap is hit, `universalKnown` is
// false and `hasShortestRejected` stays false.
struct Analysis {
    bool deterministic = false;
    int stateCount = 0;
    int symbolCount = 0;
    int transitionCount = 0;
    int acceptCount = 0;
    int reachableCount = 0;

    bool empty = false;            // L is empty (no accepting state reachable)
    bool finite = false;           // L is finite (no pumpable cycle)
    bool total = false;            // DFA: every (state, symbol) has a move (only when deterministic)
    bool minimal = false;          // DFA: already the unique minimal DFA (only when deterministic)

    bool universalKnown = false;   // was the universality question decided within the cap?
    bool universal = false;        // L = Σ* (accepts every word) — valid only when universalKnown

    bool hasShortestAccepted = false;
    QStringList shortestAccepted;  // a shortest word in L
    bool hasShortestRejected = false;
    QStringList shortestRejected;  // a shortest word not in L (when found within the cap)
};

Analysis analyze(const fsmdef::FsmDefinition& fsm);

// A sample of the language: the first words in / not in L(M), shortest first (and
// alphabetically within a length — "length-lex" order). Built by a breadth-first
// walk of the input tree under the subset construction, so it works for DFAs and
// NFAs; dead branches (no live state left) are recorded once as a rejected word but
// not expanded. The walk is bounded by `maxLen` and an internal node cap.
struct Enumeration {
    QList<QStringList> accepted;   // up to maxCount words in L, length-lex (ε = empty list)
    QList<QStringList> rejected;   // up to maxCount words not in L, length-lex
    bool moreAccepted = false;     // L has more accepted words than are listed
    bool moreRejected = false;     // there are more rejected words than are listed
    bool boundHit = false;         // the length / node cap stopped the search (longer words unseen)
};
Enumeration enumerate(const fsmdef::FsmDefinition& fsm, int maxCount = 25, int maxLen = 14);

// True iff `fsm` accepts `word` (a list of input symbols; empty list = the empty
// word ε). Pure subset + ε-closure simulation, so it works for DFAs and NFAs; a
// token that is not a symbol, or a missing move, simply leads nowhere (reject).
// Shared by the batch word-tester.
bool accepts(const fsmdef::FsmDefinition& fsm, const QStringList& word);

}  // namespace fsmanalyze
