// Unit tests for fsmclosure (complement / union / intersection / difference).
//
// Pure QtCore + fsmdef. Correctness is checked *pointwise*: the produced machine
// must agree with the defining boolean identity on every word up to a bound (a
// brute-force language sample), plus structural invariants via fsmanalyze /
// fsmequiv (double complement ≡ identity; a disjoint intersection is empty).
#include <QtTest>

#include "FsmAnalyze.h"
#include "FsmClosure.h"
#include "FsmDefinition.h"
#include "FsmEquiv.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

// "ends with a" over {a,b}.
FsmDefinition endsWithA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A"};
    d.initial = "s0";
    d.accept = {"A"};
    d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
            edge("A", "a", "A"), edge("A", "b", "s0")};
    return d;
}

// "ends with b" over {a,b}.
FsmDefinition endsWithB()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "B"};
    d.initial = "s0";
    d.accept = {"B"};
    d.tr = {edge("s0", "b", "B"), edge("s0", "a", "s0"),
            edge("B", "b", "B"), edge("B", "a", "s0")};
    return d;
}

// "contains a" over {a,b} (partial: no move for b at the start is auto-trapped by
// determinisation — it just stays).
FsmDefinition containsA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1"};
    d.initial = "q0";
    d.accept = {"q1"};
    d.tr = {edge("q0", "a", "q1"), edge("q0", "b", "q0"),
            edge("q1", "a", "q1"), edge("q1", "b", "q1")};
    return d;
}

// Every word over {a,b} up to `maxLen` (includes ε), for a pointwise comparison.
QList<QStringList> wordsUpTo(int maxLen)
{
    QList<QStringList> out;
    out << QStringList{};  // ε
    QList<QStringList> frontier{QStringList{}};
    for (int len = 1; len <= maxLen; ++len) {
        QList<QStringList> nextF;
        for (const QStringList &w : frontier)
            for (const QString &s : {QStringLiteral("a"), QStringLiteral("b")}) {
                QStringList nw = w;
                nw << s;
                nextF << nw;
                out << nw;
            }
        frontier = nextF;
    }
    return out;
}

}  // namespace

class TstFsmClosure : public QObject {
    Q_OBJECT

 private slots:
    void complementFlipsEveryWord();
    void doubleComplementIsIdentity();
    void unionMatchesEither();
    void intersectionMatchesBoth();
    void intersectionDisjointIsEmpty();
    void differenceMatchesAndNot();
    void unionResultIsDeterministic();
    void combineRecordsDerivation();
    void reverseMatchesReversedWords();
    void starMatchesKleene();
    void starAcceptsEmptyWord();
    void concatMatchesSplit();
    void symDiffMatchesXor();
    void symDiffEquivalentHasNoWitness();
    void symDiffDistinguishesDifferent();
    void containmentMatchesAndNot();
    void containmentHoldsForSubset();
    void containmentFindsCounterexample();
};

namespace {

// "exactly b" over {a,b}: L = { "b" }.
FsmDefinition justB()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"t0", "t1"};
    d.initial = "t0";
    d.accept = {"t1"};
    d.tr = {edge("t0", "b", "t1")};
    return d;
}

QString joined(const QStringList &w) { return w.join(QString()); }

}  // namespace

void TstFsmClosure::complementFlipsEveryWord()
{
    const FsmDefinition a = endsWithA();
    const FsmDefinition c = fsmclosure::complement(a);
    for (const QStringList &w : wordsUpTo(5))
        QCOMPARE(fsmanalyze::accepts(c, w), !fsmanalyze::accepts(a, w));
}

void TstFsmClosure::doubleComplementIsIdentity()
{
    const FsmDefinition a = containsA();
    const FsmDefinition cc = fsmclosure::complement(fsmclosure::complement(a));
    const auto r = fsmequiv::equivalent(a, cc);
    QVERIFY(r.known);
    QVERIFY(r.equal);
}

void TstFsmClosure::unionMatchesEither()
{
    const FsmDefinition a = endsWithA();
    const FsmDefinition b = endsWithB();
    const FsmDefinition u = fsmclosure::combine(a, b, fsmclosure::BinOp::Union);
    for (const QStringList &w : wordsUpTo(5))
        QCOMPARE(fsmanalyze::accepts(u, w),
                 fsmanalyze::accepts(a, w) || fsmanalyze::accepts(b, w));
}

void TstFsmClosure::intersectionMatchesBoth()
{
    const FsmDefinition a = endsWithA();
    const FsmDefinition b = containsA();
    const FsmDefinition i = fsmclosure::combine(a, b, fsmclosure::BinOp::Intersection);
    for (const QStringList &w : wordsUpTo(5))
        QCOMPARE(fsmanalyze::accepts(i, w),
                 fsmanalyze::accepts(a, w) && fsmanalyze::accepts(b, w));
}

void TstFsmClosure::intersectionDisjointIsEmpty()
{
    // A word cannot end in both 'a' and 'b': the intersection is the empty language.
    const FsmDefinition i =
        fsmclosure::combine(endsWithA(), endsWithB(), fsmclosure::BinOp::Intersection);
    const fsmanalyze::Analysis an = fsmanalyze::analyze(i);
    QVERIFY(an.empty);
}

void TstFsmClosure::differenceMatchesAndNot()
{
    const FsmDefinition a = containsA();
    const FsmDefinition b = endsWithA();
    const FsmDefinition d = fsmclosure::combine(a, b, fsmclosure::BinOp::Difference);
    for (const QStringList &w : wordsUpTo(5))
        QCOMPARE(fsmanalyze::accepts(d, w),
                 fsmanalyze::accepts(a, w) && !fsmanalyze::accepts(b, w));
}

void TstFsmClosure::unionResultIsDeterministic()
{
    const FsmDefinition u =
        fsmclosure::combine(endsWithA(), endsWithB(), fsmclosure::BinOp::Union);
    QVERIFY(u.deterministic);
    QVERIFY(!u.states.isEmpty());
    QVERIFY(u.accept.size() <= u.states.size());
}

void TstFsmClosure::reverseMatchesReversedWords()
{
    // reverse("ends with a") = "starts with a".
    const FsmDefinition r = fsmclosure::reverse(endsWithA());
    for (const QStringList &w : wordsUpTo(6)) {
        const QString s = joined(w);
        QCOMPARE(fsmanalyze::accepts(r, w), s.startsWith(QLatin1Char('a')));
    }
}

void TstFsmClosure::starMatchesKleene()
{
    // Every word of "ends with a" ends in 'a', so L* = {ε} ∪ { w : w ends with a }.
    const FsmDefinition s = fsmclosure::star(endsWithA());
    for (const QStringList &w : wordsUpTo(6)) {
        const QString j = joined(w);
        QCOMPARE(fsmanalyze::accepts(s, w), j.isEmpty() || j.endsWith(QLatin1Char('a')));
    }
}

void TstFsmClosure::starAcceptsEmptyWord()
{
    const FsmDefinition s = fsmclosure::star(endsWithA());
    QVERIFY(fsmanalyze::accepts(s, QStringList{}));   // ε ∈ L*
}

void TstFsmClosure::concatMatchesSplit()
{
    // ("ends with a")·("exactly b") = "ends with ab".
    const FsmDefinition c = fsmclosure::concat(endsWithA(), justB());
    for (const QStringList &w : wordsUpTo(6)) {
        const QString j = joined(w);
        QCOMPARE(fsmanalyze::accepts(c, w), j.endsWith(QStringLiteral("ab")));
    }
}

void TstFsmClosure::symDiffMatchesXor()
{
    // L(A △ B) must equal L(A) XOR L(B) on every word up to the bound.
    const FsmDefinition a = endsWithA();
    const FsmDefinition b = containsA();
    const auto r = fsmclosure::symmetricDifference(a, b);
    for (const QStringList &w : wordsUpTo(5))
        QCOMPARE(fsmanalyze::accepts(r.def, w),
                 fsmanalyze::accepts(a, w) != fsmanalyze::accepts(b, w));
}

void TstFsmClosure::symDiffEquivalentHasNoWitness()
{
    // A machine against itself: no word distinguishes them, so no witness and the
    // product language is empty.
    const FsmDefinition a = endsWithA();
    const auto r = fsmclosure::symmetricDifference(a, a);
    QVERIFY(r.equivalent);
    QVERIFY(r.witness.isEmpty());
    QVERIFY(r.word.isEmpty());
    for (const QStringList &w : wordsUpTo(6))
        QVERIFY(!fsmanalyze::accepts(r.def, w));
}

void TstFsmClosure::symDiffDistinguishesDifferent()
{
    // "ends with a" vs "ends with b" differ; the returned shortest word must be
    // accepted by exactly one of them (a genuine distinguishing word).
    const FsmDefinition a = endsWithA();
    const FsmDefinition b = endsWithB();
    const auto r = fsmclosure::symmetricDifference(a, b);
    QVERIFY(!r.equivalent);
    QVERIFY(!r.witness.isEmpty());
    QVERIFY(fsmanalyze::accepts(a, r.word) != fsmanalyze::accepts(b, r.word));
    QVERIFY(fsmanalyze::accepts(r.def, r.word));   // the product accepts its own witness
}

void TstFsmClosure::containmentMatchesAndNot()
{
    // L(A \ B) must equal "A accepts AND B rejects" on every word up to the bound.
    const FsmDefinition a = containsA();
    const FsmDefinition b = endsWithA();
    const auto r = fsmclosure::containment(a, b);
    for (const QStringList &w : wordsUpTo(5))
        QCOMPARE(fsmanalyze::accepts(r.def, w),
                 fsmanalyze::accepts(a, w) && !fsmanalyze::accepts(b, w));
}

void TstFsmClosure::containmentHoldsForSubset()
{
    // Every word ending in 'a' contains an 'a', so "ends with a" ⊆ "contains a":
    // no counterexample, no witness, and the product language is empty.
    const auto r = fsmclosure::containment(endsWithA(), containsA());
    QVERIFY(r.contained);
    QVERIFY(r.witness.isEmpty());
    QVERIFY(r.word.isEmpty());
    for (const QStringList &w : wordsUpTo(6))
        QVERIFY(!fsmanalyze::accepts(r.def, w));
}

void TstFsmClosure::containmentFindsCounterexample()
{
    // "contains a" ⊄ "ends with a" (e.g. "ab" contains an 'a' but doesn't end in one).
    // The returned shortest word must be accepted by A and rejected by B.
    const FsmDefinition a = containsA();
    const FsmDefinition b = endsWithA();
    const auto r = fsmclosure::containment(a, b);
    QVERIFY(!r.contained);
    QVERIFY(!r.witness.isEmpty());
    QVERIFY(fsmanalyze::accepts(a, r.word));        // A accepts the counterexample
    QVERIFY(!fsmanalyze::accepts(b, r.word));        // B rejects it
    QVERIFY(fsmanalyze::accepts(r.def, r.word));     // the product accepts its own witness
}

// combine() fills the derivation with the product construction: a rule step, a
// reachable-pairs table (4 columns, with the accepting pairs tinted), and a summary
// — without changing the machine it builds.
void TstFsmClosure::combineRecordsDerivation()
{
    const FsmDefinition a = endsWithA(), b = endsWithB();
    const FsmDefinition plain = fsmclosure::combine(a, b, fsmclosure::BinOp::Union);

    fsmderiv::Derivation d;
    const FsmDefinition narrated = fsmclosure::combine(a, b, fsmclosure::BinOp::Union, &d);

    // The narration doesn't change the result.
    QCOMPARE(narrated.states, plain.states);
    QCOMPARE(narrated.accept, plain.accept);

    QCOMPARE(int(d.size()), 3);                       // rule · reachable pairs · summary
    QCOMPARE(d.at(1).columns.size(), 4);              // pair · A? · B? · in result?
    QVERIFY(!d.at(1).rows.isEmpty());
    QVERIFY(!d.at(1).classes.isEmpty());              // ends-with-a ∪ ends-with-b has accepting pairs
}

QTEST_MAIN(TstFsmClosure)
#include "tst_fsmclosure.moc"
