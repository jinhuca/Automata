// Unit tests for fsmlearn::learn (Angluin's L✶ active DFA learning).
//
// FsmLearn depends only on QtCore + the pure fsmdef model (via fsmanalyze /
// fsmequiv), so it is tested here (the CMake/Qt build). For each target we assert
// the learned machine is (a) language-equivalent to the target, (b) a complete
// deterministic DFA, and (c) minimal — minimizing it changes no state count — which
// is the defining guarantee of L✶. Query stats are sanity-checked too.
#include <QtTest>

#include "Derivation.h"
#include "FsmDefinition.h"
#include "FsmEquiv.h"
#include "FsmLearn.h"
#include "FsmMinimize.h"
#include "FsmRegex.h"

using fsmdef::FsmDefinition;

namespace {

// Every state has exactly one outgoing transition per alphabet symbol, no ε.
bool isCompleteDfa(const FsmDefinition &d)
{
    QHash<QString, QSet<QString>> out;
    for (const fsmdef::Transition &t : d.tr) {
        const QString sym = QString::fromStdString(t.sym);
        if (sym == fsmdef::kEpsilon)
            return false;
        out[QString::fromStdString(t.from)].insert(sym);
    }
    for (const QString &s : d.states)
        if (out.value(s).size() != d.symbols.size())
            return false;
    return true;
}

// Learn from `target` and assert the three invariants; return the learned DFA.
FsmDefinition learnAndCheck(const FsmDefinition &target, int expectedStates = -1)
{
    QString err;
    fsmlearn::Stats stats;
    const FsmDefinition L = fsmlearn::learn(target, &err, nullptr, &stats);
    [&] {
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QVERIFY(!L.states.isEmpty());
        QVERIFY(fsmequiv::equivalent(target, L).equal);  // (a) same language
        QVERIFY(L.deterministic);                        // (b) deterministic …
        QVERIFY(isCompleteDfa(L));                        //     … and complete
        const FsmDefinition m = fsmminimize::minimize(L); // (c) already minimal
        QCOMPARE(L.states.size(), m.states.size());
        QCOMPARE(stats.states, int(L.states.size()));     // stats populated
        QVERIFY(stats.membershipQueries > 0);
        QVERIFY(stats.equivalenceQueries >= 1);
        if (expectedStates >= 0)
            QCOMPARE(int(L.states.size()), expectedStates);
    }();
    return L;
}

FsmDefinition fromRegex(const QString &rx)
{
    QString err;
    const FsmDefinition d = fsmregex::toNfa(rx, &err);
    return d;
}

}  // namespace

class TstFsmLearn : public QObject {
    Q_OBJECT

 private slots:
    void endsWithAbb();
    void aStarBStar();
    void universal();
    void singleSymbol();
    void evenNumberOfA();
    void emptyLanguage();
    void epsilonOnly();
};

// (a|b)*abb — the classic 4-state minimal DFA.
void TstFsmLearn::endsWithAbb()
{
    learnAndCheck(fromRegex("(a|b)*abb"), 4);
}

// a*b*  — a^i b^j, a 3-state minimal DFA (start, seen-b, dead).
void TstFsmLearn::aStarBStar()
{
    learnAndCheck(fromRegex("a*b*"), 3);
}

// (a|b)* — universal; a single accepting state.
void TstFsmLearn::universal()
{
    learnAndCheck(fromRegex("(a|b)*"), 1);
}

// a|b — exactly one symbol: start, accept, dead.
void TstFsmLearn::singleSymbol()
{
    learnAndCheck(fromRegex("a|b"), 3);
}

// (aa)* — an even number of a's; two states (parity).
void TstFsmLearn::evenNumberOfA()
{
    learnAndCheck(fromRegex("(aa)*"), 2);
}

// Empty language over {a,b}: a single non-accepting sink.
void TstFsmLearn::emptyLanguage()
{
    FsmDefinition d;
    d.states = {"q0"};
    d.symbols = {"a", "b"};
    d.initial = "q0";
    d.tr = {{"q0", "a", "q0"}, {"q0", "b", "q0"}};
    const FsmDefinition L = learnAndCheck(d, 1);
    QVERIFY(L.accept.isEmpty());
}

// Only the empty word ε over {a,b}: accepting start + dead state.
void TstFsmLearn::epsilonOnly()
{
    FsmDefinition d;
    d.states = {"q0", "dead"};
    d.symbols = {"a", "b"};
    d.initial = "q0";
    d.accept = {"q0"};
    d.tr = {
        {"q0", "a", "dead"}, {"q0", "b", "dead"},
        {"dead", "a", "dead"}, {"dead", "b", "dead"},
    };
    learnAndCheck(d, 2);
}

QTEST_MAIN(TstFsmLearn)
#include "tst_fsmlearn.moc"
