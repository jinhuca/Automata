// Unit tests for fsmconvert::removeEpsilon (ε-NFA → equivalent ε-free NFA).
//
// Pure QtCore + fsmdef. Correctness is checked by language equivalence to the
// original ε-NFA (fsmequiv determinises internally, so it handles ε-moves) plus
// the structural invariants the construction guarantees: no ε-transitions remain,
// the start state is unchanged, and a start whose ε-closure reaches an accepting
// state becomes accepting (so the empty word is preserved).
#include <QtTest>

#include "FsmConvert.h"
#include "FsmDefinition.h"
#include "FsmEquiv.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

int countEpsilon(const FsmDefinition &d)
{
    int n = 0;
    for (const Transition &t : d.tr)
        if (QString::fromStdString(t.sym) == fsmdef::kEpsilon)
            ++n;
    return n;
}

// True iff every (state, non-ε symbol) has at least one outgoing move.
bool isTotal(const FsmDefinition &d)
{
    QSet<QString> have;  // "from\x1Fsym"
    for (const Transition &t : d.tr)
        have.insert(QString::fromStdString(t.from) + QChar(0x1F) + QString::fromStdString(t.sym));
    for (const QString &s : d.states)
        for (const QString &sym : d.symbols)
            if (sym != fsmdef::kEpsilon && !have.contains(s + QChar(0x1F) + sym))
                return false;
    return true;
}

// A *partial* DFA over {a,b} accepting exactly {"a"}: q0 —a→ q1 (accept); q0 on b
// and q1 on a/b have no move, so the machine is missing three (state, symbol) moves.
FsmDefinition partialJustA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1"};
    d.initial = "q0";
    d.accept = {"q1"};
    d.tr = {edge("q0", "a", "q1")};
    return d;
}

// ε-NFA for a*b* over {a,b}: q0 —ε→ q1 —a→ q1 —ε→ q2 —b→ q2, accepting q2. ε ∈ L,
// since q0 reaches the accepting q2 through ε-moves alone.
FsmDefinition aStarBStar()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1", "q2"};
    d.initial = "q0";
    d.accept = {"q2"};
    d.tr = {edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "a", "q1"),
            edge("q1", fsmdef::kEpsilon, "q2"), edge("q2", "b", "q2")};
    return d;
}

} // namespace

class TstFsmConvert : public QObject
{
    Q_OBJECT

private slots:
    void removeEpsilonKeepsLanguage();
    void removeEpsilonPreservesEmptyWord();
    void removeEpsilonIsNoOpWhenAlreadyFree();
    void completeMakesTotalSameLanguage();
    void completeIsNoOpWhenTotal();
};

void TstFsmConvert::removeEpsilonKeepsLanguage()
{
    const FsmDefinition e = aStarBStar();
    const FsmDefinition out = fsmconvert::removeEpsilon(e);

    QCOMPARE(countEpsilon(out), 0);        // every ε-move folded away
    QCOMPARE(out.initial, e.initial);      // start state unchanged
    QCOMPARE(out.states, e.states);        // same states

    const fsmequiv::Result r = fsmequiv::equivalent(e, out);
    QVERIFY(r.known);
    QVERIFY2(r.equal, "ε-removed NFA must accept the same language as the ε-NFA");
}

void TstFsmConvert::removeEpsilonPreservesEmptyWord()
{
    // q0 only reaches the accepting q2 via ε; after removal q0 itself must accept.
    const FsmDefinition out = fsmconvert::removeEpsilon(aStarBStar());
    QVERIFY2(out.accept.contains(QStringLiteral("q0")),
             "a start whose ε-closure meets F must become accepting");
}

void TstFsmConvert::removeEpsilonIsNoOpWhenAlreadyFree()
{
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    d.accept = {"s1"};
    d.tr = {edge("s0", "a", "s1"), edge("s1", "a", "s1")};

    const FsmDefinition out = fsmconvert::removeEpsilon(d);
    QCOMPARE(countEpsilon(out), 0);
    const fsmequiv::Result r = fsmequiv::equivalent(d, out);
    QVERIFY(r.known && r.equal);
}

void TstFsmConvert::completeMakesTotalSameLanguage()
{
    const FsmDefinition p = partialJustA();
    QVERIFY2(!isTotal(p), "fixture must start partial");

    const FsmDefinition out = fsmconvert::completeDfa(p);
    QVERIFY2(isTotal(out), "completed DFA must have a move for every (state, symbol)");
    QVERIFY2(out.states.contains(QStringLiteral("∅")), "a trap state ∅ must be added");
    QVERIFY2(!out.accept.contains(QStringLiteral("∅")), "the trap must be non-accepting");

    const fsmequiv::Result r = fsmequiv::equivalent(p, out);
    QVERIFY(r.known);
    QVERIFY2(r.equal, "completion routes missing moves to a dead state — language is unchanged");
}

void TstFsmConvert::completeIsNoOpWhenTotal()
{
    // A total DFA over {a} (every state has an a-move): s0 —a→ s1 —a→ s1.
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    d.accept = {"s1"};
    d.tr = {edge("s0", "a", "s1"), edge("s1", "a", "s1")};
    QVERIFY(isTotal(d));

    const FsmDefinition out = fsmconvert::completeDfa(d);
    QVERIFY2(!out.states.contains(QStringLiteral("∅")), "no trap when already total");
    QCOMPARE(out.states, d.states);
    const fsmequiv::Result r = fsmequiv::equivalent(d, out);
    QVERIFY(r.known && r.equal);
}

QTEST_MAIN(TstFsmConvert)
#include "tst_fsmconvert.moc"
