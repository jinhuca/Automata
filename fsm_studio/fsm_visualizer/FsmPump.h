#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "FsmDefinition.h"

// The pumping lemma for regular languages, made concrete on a built machine. Pure,
// QObject-free, in its own translation unit so it is unit-testable (mirrors the
// other fsm* transforms).
//
// The lemma: if L is regular there is a pumping length p such that every word
// w ∈ L with |w| ≥ p splits as w = x y z with |x y| ≤ p and |y| ≥ 1, and x yⁱ z ∈ L
// for every i ≥ 0. Since the input here *is* a finite automaton, L(M) is regular,
// so the lemma holds — this tool demonstrates it: it determinises M, takes the
// state count as a pumping length p, constructs a word w ∈ L with |w| ≥ p, and by
// the pigeonhole principle (a state must repeat within the first p steps) reads off
// a decomposition x y z whose y is a genuine loop. Pumping y up or down then stays
// in L, which the samples confirm.
namespace fsmpump {

// One pumped word x yⁱ z and whether M accepts it (it always should — that is the
// point).
struct Sample {
    int i = 0;
    QStringList word;     // x yⁱ z (empty list = ε)
    bool accepted = false;
};

struct Result {
    bool found = false;        // a pumpable word of length ≥ p was constructed
    int pumpingLength = 0;     // p (the determinised machine's reachable-state count)
    QStringList x;             // w = x y z, with …
    QStringList y;             // … |y| ≥ 1 (the loop) …
    QStringList z;             // … and |x y| ≤ p.
    QList<Sample> samples;     // x yⁱ z for i = 0,1,…,sampleUpTo, each with acceptance
    QString note;              // explanation — especially when !found (empty/finite L)
};

// Analyse L(M) for the pumping lemma, returning the decomposition and a few pumped
// samples (i = 0 … sampleUpTo). When L(M) is empty or finite there is no word of
// length ≥ p to pump: `found` is false and `note` explains why.
Result analyse(const fsmdef::FsmDefinition& fsm, int sampleUpTo = 4);

}  // namespace fsmpump
