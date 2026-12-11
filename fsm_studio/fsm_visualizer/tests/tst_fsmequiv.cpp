// Unit tests for fsmequiv::equivalent (language equivalence + counterexample).
//
// Pure QtCore + fsmdef; links fsmanalyze too, to confirm each reported
// counterexample really is distinguishing (accepted by exactly one machine).
#include <QtTest>

#include "FsmAnalyze.h"
#include "FsmDefinition.h"
#include "FsmEquiv.h"
#include "FsmRegex.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

// Minimal 2-state "ends with a".
FsmDefinition endsWithA_min()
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

// Redundant 3-state "ends with a" (A1, A2 equivalent).
FsmDefinition endsWithA_redundant()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A1", "A2"};
    d.initial = "s0";
    d.accept = {"A1", "A2"};
    d.tr = {edge("s0", "a", "A1"), edge("s0", "b", "s0"),
            edge("A1", "a", "A2"), edge("A1", "b", "s0"),
            edge("A2", "a", "A1"), edge("A2", "b", "s0")};
    return d;
}

}  // namespace

class TstFsmEquiv : public QObject {
    Q_OBJECT

 private slots:
    void equalDespiteDifferentShapes();
    void differentLanguagesHaveCounterexample();
    void nfaEqualsEquivalentDfa();
    void differentAlphabets();
    void selfEquivalent();
    void regexPairEquivalence();
};

void TstFsmEquiv::equalDespiteDifferentShapes()
{
    const auto r = fsmequiv::equivalent(endsWithA_min(), endsWithA_redundant());
    QVERIFY(r.known);
    QVERIFY(r.equal);
}

void TstFsmEquiv::differentLanguagesHaveCounterexample()
{
    // "ends with b" vs "ends with a".
    FsmDefinition endsWithB;
    endsWithB.symbols = {"a", "b"};
    endsWithB.states = {"s0", "B"};
    endsWithB.initial = "s0";
    endsWithB.accept = {"B"};
    endsWithB.tr = {edge("s0", "b", "B"), edge("s0", "a", "s0"),
                    edge("B", "b", "B"), edge("B", "a", "s0")};

    const auto r = fsmequiv::equivalent(endsWithA_min(), endsWithB);
    QVERIFY(r.known);
    QVERIFY(!r.equal);
    QVERIFY(!r.counterexample.isEmpty());
    // The counterexample is genuinely distinguishing.
    const bool inA = fsmanalyze::accepts(endsWithA_min(), r.counterexample);
    const bool inB = fsmanalyze::accepts(endsWithB, r.counterexample);
    QVERIFY(inA != inB);
    QCOMPARE(r.acceptedByA, inA);
}

void TstFsmEquiv::nfaEqualsEquivalentDfa()
{
    // NFA "ends with ab".
    FsmDefinition nfa;
    nfa.symbols = {"a", "b"};
    nfa.states = {"q0", "q1", "q2"};
    nfa.initial = "q0";
    nfa.accept = {"q2"};
    nfa.tr = {edge("q0", "a", "q0"), edge("q0", "b", "q0"),
              edge("q0", "a", "q1"), edge("q1", "b", "q2")};

    // DFA "ends with ab".
    FsmDefinition dfa;
    dfa.symbols = {"a", "b"};
    dfa.states = {"s0", "sA", "sAB"};
    dfa.initial = "s0";
    dfa.accept = {"sAB"};
    dfa.tr = {edge("s0", "a", "sA"), edge("s0", "b", "s0"),
              edge("sA", "a", "sA"), edge("sA", "b", "sAB"),
              edge("sAB", "a", "sA"), edge("sAB", "b", "s0")};

    const auto r = fsmequiv::equivalent(nfa, dfa);
    QVERIFY(r.known);
    QVERIFY(r.equal);
}

void TstFsmEquiv::differentAlphabets()
{
    // "ends with a" over {a,b} vs "a*" over {a}: different languages.
    FsmDefinition aStar;
    aStar.symbols = {"a"};
    aStar.states = {"q0"};
    aStar.initial = "q0";
    aStar.accept = {"q0"};
    aStar.tr = {edge("q0", "a", "q0")};

    const auto r = fsmequiv::equivalent(endsWithA_min(), aStar);
    QVERIFY(r.known);
    QVERIFY(!r.equal);
    // The shortest distinguishing word here is λ (the empty word): "a*" accepts
    // it, "ends with a" rejects it — so counterexample is legitimately empty.
    const bool inA = fsmanalyze::accepts(endsWithA_min(), r.counterexample);
    const bool inB = fsmanalyze::accepts(aStar, r.counterexample);
    QVERIFY(inA != inB);
    QCOMPARE(r.acceptedByA, inA);
}

void TstFsmEquiv::selfEquivalent()
{
    const auto r = fsmequiv::equivalent(endsWithA_min(), endsWithA_min());
    QVERIFY(r.known);
    QVERIFY(r.equal);
}

// The exact path FsmViewModel::regexEquivalence relies on: build an NFA from each
// regex (Thompson), then run the equivalence check.
void TstFsmEquiv::regexPairEquivalence()
{
    auto equivRegex = [](const QString &r1, const QString &r2) {
        QString e1, e2;
        const FsmDefinition a = fsmregex::toNfa(r1, &e1);
        const FsmDefinition b = fsmregex::toNfa(r2, &e2);
        Q_ASSERT(e1.isEmpty() && e2.isEmpty());
        return fsmequiv::equivalent(a, b);
    };

    // Different syntax, same language.
    QVERIFY(equivRegex(QStringLiteral("(a|b)*"), QStringLiteral("(a*b*)*")).equal);
    QVERIFY(equivRegex(QStringLiteral("a(ba)*"), QStringLiteral("(ab)*a")).equal);

    // Genuinely different languages → a distinguishing word.
    const fsmequiv::Result r = equivRegex(QStringLiteral("a*"), QStringLiteral("a*b*"));
    QVERIFY(r.known);
    QVERIFY(!r.equal);
    QVERIFY(!r.counterexample.isEmpty());  // e.g. "b", in a*b* but not a*
}

QTEST_MAIN(TstFsmEquiv)
#include "tst_fsmequiv.moc"
