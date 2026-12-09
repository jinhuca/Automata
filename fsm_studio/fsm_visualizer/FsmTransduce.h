#pragma once

#include <QMap>
#include <QString>
#include <QStringList>

#include "Derivation.h"
#include "FsmDefinition.h"

// Finite-state *transducers* — machines that emit output as they read input —
// layered additively over the shared fsmdef model. The state/transition structure
// is an ordinary fsmdef::FsmDefinition; the OUTPUT is held separately here, so the
// acceptor core (parser, serialization, run engine) is untouched.
//
//   • Moore machine: output is attached to each STATE. Reading a word of length n
//     emits n+1 symbols — the start state's output, then one per state entered.
//   • Mealy machine: output is attached to each TRANSITION. Reading a word of
//     length n emits n symbols — one per step.
//
// Pure, QObject-free, unit-testable (mirrors the other fsm* transforms).
namespace fsmtransduce {

enum class Kind { Moore, Mealy };

// Output annotations for a machine. `moore` maps state -> output symbol; `mealy`
// maps from-state -> input symbol -> output symbol. An empty output means λ.
struct Outputs {
    QMap<QString, QString> moore;
    QMap<QString, QMap<QString, QString>> mealy;
};

// The result of simulating a transducer on an input word.
struct Trace {
    bool ok = false;          // a deterministic path existed for the whole word
    QStringList states;       // states visited, start first (length = steps + 1)
    QStringList inputs;       // input symbols consumed
    QStringList outputs;      // emitted outputs (Moore: states.size(); Mealy: inputs.size())
    QString output;           // outputs joined (λ shown as empty), space-separated
};

// Simulate `kind` on `word`, walking deterministically from the initial state
// (the first matching transition is taken). Stops early with ok=false if a move is
// undefined.
Trace run(const fsmdef::FsmDefinition& def, const Outputs& out, Kind kind,
          const QStringList& word);

// Moore → Mealy (same states): a transition's output becomes the output of the
// state it leads to. The start state's Moore output is dropped (Mealy has no
// pre-input emission). Equivalent for every non-empty input.
Outputs mooreToMealy(const fsmdef::FsmDefinition& def, const Outputs& moore);

// Mealy → Moore. States may SPLIT: a state is duplicated once per distinct output
// symbol on edges entering it, and that symbol becomes the copy's Moore output.
// Returns the new machine plus its Moore outputs. The start copy emits λ, so the
// Moore output is λ followed by exactly the Mealy output.
struct MooreResult {
    fsmdef::FsmDefinition def;
    Outputs out;
};
MooreResult mealyToMoore(const fsmdef::FsmDefinition& def, const Outputs& mealy);

// Minimize a transducer: merge states that compute the same output function from
// here on, giving the smallest machine that maps every input word to the same
// output. Pure partition refinement, the transducer analogue of DFA minimization
// (FsmMinimize) — the difference is the *initial* split, which groups states by
// their OUTPUT rather than by acceptance:
//   • Moore: states with the same state-output start together.
//   • Mealy: states with the same output on every input symbol start together.
// Both then refine by the class each state reaches per symbol until stable.
// Unreachable states are dropped. A move left undefined stays undefined (no trap
// is invented — a partial transducer stays partial), and two states that differ
// in which moves are defined are kept apart. Merged classes are named "{a|b}"
// (sorted, '|'-joined, comma-free so they survive the CSV form fields); a class of
// one keeps its original name. Acceptance (if the structure carries any) is
// preserved per class but never used to distinguish states.
//
// Returns the minimized structure and its outputs (keyed by the new class names).
// When `trace` is non-null it is filled with the derivation (remove-unreachable,
// the initial output-split, one step per refinement round, a final stable round)
// so the Steps panel can narrate it and tint the canvas by class.
struct MinResult {
    fsmdef::FsmDefinition def;
    Outputs out;
};
MinResult minimize(const fsmdef::FsmDefinition& def, const Outputs& outs, Kind kind,
                   fsmderiv::Derivation* trace = nullptr);

// Decide whether two transducers compute the *same input→output function*: for
// every input word they emit the same output (and get stuck on the same words).
// A breadth-first walk over the product of the two (deterministic) machines; when
// they differ it yields a SHORTEST input word on which the outputs diverge, with
// the full output each machine emits on that word. Comparison is over the union of
// the two alphabets — a move defined in one machine but not the other is itself a
// divergence. Both machines are read as the same `kind`.
struct EquivResult {
    bool known = true;            // decided within the search cap (always true in practice)
    bool equal = false;           // same output function (valid only when `known`)
    QStringList counterexample;   // shortest input word whose outputs differ (empty = λ)
    QString outA;                 // the output A emits on the counterexample
    QString outB;                 // the output B emits on the counterexample
    QString reason;               // short human-readable cause of the difference
};
EquivResult equivalent(const fsmdef::FsmDefinition& a, const Outputs& oa,
                       const fsmdef::FsmDefinition& b, const Outputs& ob, Kind kind,
                       fsmderiv::Derivation* trace = nullptr);

// Compose two Mealy transducers into their *cascade* T = second ∘ first: read the
// input with `first`, feed each symbol it emits into `second`, and emit what
// `second` produces. The result is a Mealy transducer over `first`'s input
// alphabet whose output is `second`'s output alphabet — so composition turns an
// A→B map and a B→C map into a single A→C map.
//
// Product construction over reachable state pairs (named "f·s"): from (f, s) on
// input a, `first` emits b and moves to f′; `second` then consumes b (emitting c
// and moving to s′) and the composed machine takes (f, s) --a/c--> (f′, s′). A λ
// (empty) output from `first` feeds `second` nothing — `second` stays put and the
// composed step emits λ. If `second` has no move for the symbol `first` hands it,
// that composed move is left undefined (the cascade is stuck there). Inputs are
// read as Mealy (convert a Moore machine first).
struct ComposeResult {
    fsmdef::FsmDefinition def;   // Mealy machine over `first`'s input alphabet
    Outputs out;                 // its Mealy outputs (emitting `second`'s alphabet)
    bool ok = false;             // both inputs had a valid start state
};
ComposeResult composeMealy(const fsmdef::FsmDefinition& first, const Outputs& firstOut,
                           const fsmdef::FsmDefinition& second, const Outputs& secondOut,
                           fsmderiv::Derivation* trace = nullptr);

}  // namespace fsmtransduce
