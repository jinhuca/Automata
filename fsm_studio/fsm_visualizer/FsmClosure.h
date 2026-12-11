#pragma once

#include "Derivation.h"
#include "FsmDefinition.h"

// Closure operations on regular languages, as pure QObject-free transforms on the
// shared fsmdef model (mirrors FsmConvert / FsmMinimize, each in its own TU so it
// is unit-testable). Every result is a DFA: the inputs are first determinised and
// completed (via the subset construction), then combined by a product / flip.
//
//   complement(a)          — L(¬A) = Σ* \ L(A)
//   combine(a, b, Union)        — L(A) ∪ L(B)
//   combine(a, b, Intersection) — L(A) ∩ L(B)
//   combine(a, b, Difference)   — L(A) \ L(B)
//
// The product/flip operations above all yield DFAs. The three regular-operation
// constructions below are the classic ε-NFA builds instead (reverse / star /
// concatenation) — they add ε-moves and stay NFAs, which is both the natural
// construction and the more instructive result; convert or minimize afterwards.
//
//   reverse(a)             — L = { wᴿ : w ∈ L(A) }
//   star(a)                — L = L(A)*
//   concat(a, b)           — L = L(A)·L(B)
//
// Binary operations work over the *union* of the two alphabets, so machines on
// different alphabets combine sensibly.
namespace fsmclosure {

enum class BinOp { Union, Intersection, Difference };

// Complement of `a`: determinise + complete, then swap accepting / non-accepting.
// The result is a complete DFA over a.symbols (it includes the trap state "∅" when
// `a` had missing moves — in the complement that trap is accepting).
fsmdef::FsmDefinition complement(const fsmdef::FsmDefinition& a);

// Product machine of `a` and `b` for the given binary operation, over the union of
// the two alphabets. Both inputs are determinised + completed first; each product
// state is a pair "sA·sB" of the two subset-DFA states. The result is a DFA.
// When `deriv` is non-null it is filled with the product construction: the rule, the
// table of reachable pairs (which side accepts, and whether the pair is accepting
// under `op`), and a short summary — so the UI can narrate / tint the result.
fsmdef::FsmDefinition combine(const fsmdef::FsmDefinition& a,
                              const fsmdef::FsmDefinition& b, BinOp op,
                              fsmderiv::Derivation* deriv = nullptr);

// Symmetric-difference product A △ B: the product DFA on pair states "sA·sB" that
// accepts a word iff *exactly one* of A, B accepts it, so L = L(A) △ L(B). Its
// language is empty — no reachable accepting ("witness") pair — exactly when A and
// B are equivalent, and any accepted word is a word that tells the two apart. This
// makes "are these equivalent?" a construction the learner can see: build the
// product, and equivalence ⇔ no witness is reachable.
//
// `equivalent` is true when no witness pair is reachable. When false, `witness` is
// the accepting pair reached by the shortest distinguishing `word`, and `pathStates`
// is the start→witness state sequence (for highlighting). When `deriv` is non-null
// it is filled with a step-by-step narration (the rule, the reachable pairs, and
// the verdict with the distinguishing path).
struct ProductWitness {
    fsmdef::FsmDefinition def;   // the A △ B DFA (pair-named states)
    bool equivalent = true;      // no reachable accepting (witness) pair
    QStringList word;            // shortest distinguishing word (symbols); empty ⇒ equivalent
    QStringList pathStates;      // start → … → witness pair-states; empty ⇒ equivalent
    QString witness;             // the accepting pair reached ("" ⇒ equivalent)
};

ProductWitness symmetricDifference(const fsmdef::FsmDefinition& a,
                                   const fsmdef::FsmDefinition& b,
                                   fsmderiv::Derivation* deriv = nullptr);

// Language containment A ⊆ B: the product DFA on pair states "sA·sB" that accepts a
// word iff A accepts it *and* B does not — i.e. L = L(A) \ L(B). Its language is
// empty — no reachable accepting ("witness") pair — exactly when every word of A is
// also a word of B, so A ⊆ B ⇔ no witness is reachable. Any accepted word is a
// **counterexample**: a word in L(A) that B rejects. This is one-directional (unlike
// symmetricDifference): A ⊆ B and B ⊆ A together mean equivalence.
//
// `contained` is true when no witness pair is reachable. When false, `witness` is the
// accepting pair reached by the shortest counterexample `word`, and `pathStates` is
// the start→witness state sequence (for highlighting). When `deriv` is non-null it is
// filled with a step-by-step narration (the rule, the reachable pairs, the verdict).
struct Containment {
    fsmdef::FsmDefinition def;   // the A \ B product DFA (pair-named states)
    bool contained = true;       // L(A) ⊆ L(B): no reachable accepting (witness) pair
    QStringList word;            // shortest counterexample (A accepts, B rejects); empty ⇒ contained
    QStringList pathStates;      // start → … → witness pair-states; empty ⇒ contained
    QString witness;             // the accepting pair reached ("" ⇒ contained)
};

Containment containment(const fsmdef::FsmDefinition& a,
                        const fsmdef::FsmDefinition& b,
                        fsmderiv::Derivation* deriv = nullptr);

// Reverse of `a`: accepts exactly the reverses of a's words. Every edge is flipped,
// a's old initial state becomes the sole accepting state, and a fresh start state
// gets an ε-move to each of a's old accepting states. An ε-NFA over a.symbols.
fsmdef::FsmDefinition reverse(const fsmdef::FsmDefinition& a);

// Kleene star of `a`: L(a)*. A fresh accepting start state q* (so ε is accepted)
// with an ε-move to a's initial, and an ε-move from each of a's accepting states
// back to q* so words can repeat. An ε-NFA over a.symbols.
fsmdef::FsmDefinition star(const fsmdef::FsmDefinition& a);

// Concatenation `a`·`b`: { uv : u ∈ L(A), v ∈ L(B) }. A's and B's states are kept
// disjoint (prefixed "A·" / "B·"); each of A's accepting states gets an ε-move to
// B's initial, and B's accepting states become the result's. An ε-NFA over the
// union of the two alphabets.
fsmdef::FsmDefinition concat(const fsmdef::FsmDefinition& a, const fsmdef::FsmDefinition& b);

}  // namespace fsmclosure
