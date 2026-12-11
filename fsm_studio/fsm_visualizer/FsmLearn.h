#pragma once

#include "Derivation.h"
#include "FsmDefinition.h"

// Angluin's L✶ — active learning of a minimal DFA, on the shared fsmdef model.
//
// A pure, QObject-free transform (mirrors FsmConvert / FsmMinimize) so it can be
// unit-tested directly. It learns a DFA for the language of a *target* machine
// through a Minimally Adequate Teacher:
//   • membership query  MQ(w): is w ∈ L(target)?   — answered by fsmanalyze::accepts
//   • equivalence query EQ(H): is L(H) = L(target)? — answered by fsmequiv, which
//       also returns a shortest counterexample when they differ.
// The learner maintains an observation table (S · E over S ∪ S·Σ), makes it closed
// and consistent, builds a hypothesis, and refines on each counterexample (Angluin's
// original prefix-adding variant). The result is the unique minimal DFA for the
// language — L✶ rediscovers the Nerode congruence through queries (see also
// Distinguishability / minimization).
namespace fsmlearn {

// Statistics worth surfacing (the "research" angle): how many distinct membership
// and equivalence queries the teacher answered, and the final state count.
struct Stats {
    int membershipQueries = 0;
    int equivalenceQueries = 0;
    int states = 0;
};

// Learn a minimal DFA equivalent to `target` by L✶. Records the observation-table
// rounds, closed/consistent fixes, each hypothesis + counterexample, and the final
// DFA in `trace` when non-null, and the query counts in `stats` when non-null. On an
// internal safety-cap overflow (or an inconclusive equivalence query) sets *error
// and returns an empty definition.
fsmdef::FsmDefinition learn(const fsmdef::FsmDefinition& target, QString* error = nullptr,
                            fsmderiv::Derivation* trace = nullptr, Stats* stats = nullptr);

}  // namespace fsmlearn
