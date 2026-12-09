// Unit tests for fsmnerode::distinguish (Myhill–Nerode table-filling).
//
// Pure QtCore + fsmdef. Checks the equivalence partition on machines whose classes
// are known by hand, that a partial DFA is completed correctly, and that the
// derivation trace is produced.
#include <QtTest>

#include "Derivation.h"
#include "FsmDefinition.h"
#include "FsmNerode.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

// A class list as a canonical set-of-sets of sorted member strings, so order
// doesn't matter in comparisons.
QSet<QString> canon(const QList<QStringList> &classes)
{
    QSet<QString> out;
    for (QStringList c : classes) {
        c.sort();
        out.insert(c.join(QLatin1Char('|')));
    }
    return out;
}

}  // namespace

class TstFsmNerode : public QObject {
    Q_OBJECT

 private slots:
    void minimalDfaAllDistinct();
    void redundantStatesMerge();
    void partialDfaCompleted();
    void nfaRejected();
    void traceProduced();
};

void TstFsmNerode::minimalDfaAllDistinct()
{
    // Minimal "ends with a": the two states are distinguishable.
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A"};
    d.initial = "s0";
    d.accept = {"A"};
    d.deterministic = true;
    d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
            edge("A", "a", "A"), edge("A", "b", "s0")};

    const auto r = fsmnerode::distinguish(d, nullptr);
    QVERIFY(r.deterministic);
    QCOMPARE(r.classes.size(), 2);
}

void TstFsmNerode::redundantStatesMerge()
{
    // Redundant "ends with a": A1, A2 are equivalent -> {s0}, {A1, A2}.
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A1", "A2"};
    d.initial = "s0";
    d.accept = {"A1", "A2"};
    d.deterministic = true;
    d.tr = {edge("s0", "a", "A1"), edge("s0", "b", "s0"),
            edge("A1", "a", "A2"), edge("A1", "b", "s0"),
            edge("A2", "a", "A1"), edge("A2", "b", "s0")};

    const auto r = fsmnerode::distinguish(d, nullptr);
    QVERIFY(r.deterministic);
    QCOMPARE(r.classes.size(), 2);
    const QSet<QString> expected{QStringLiteral("s0"), QStringLiteral("A1|A2")};
    QCOMPARE(canon(r.classes), expected);
}

void TstFsmNerode::partialDfaCompleted()
{
    // "starts with a": from s0, only `a` is defined; the missing `b` move must be
    // trapped internally. s0, A (accepting, self-loops) stay distinct. The trap is
    // kept out of the reported classes.
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A"};
    d.initial = "s0";
    d.accept = {"A"};
    d.deterministic = true;
    d.tr = {edge("s0", "a", "A"), edge("A", "a", "A"), edge("A", "b", "A")};

    const auto r = fsmnerode::distinguish(d, nullptr);
    QVERIFY(r.deterministic);
    // Only the two declared states are reported (no "∅").
    QStringList all;
    for (const QStringList &c : r.classes) all << c;
    QVERIFY(!all.contains(QStringLiteral("∅")));
    QCOMPARE(all.size(), 2);
    // s0 and A differ (one accepts), so two classes.
    QCOMPARE(r.classes.size(), 2);
}

void TstFsmNerode::nfaRejected()
{
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"q0", "q1", "q2"};
    d.initial = "q0";
    d.accept = {"q2"};
    d.deterministic = false;    // two targets on 'a'
    d.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2")};

    const auto r = fsmnerode::distinguish(d, nullptr);
    QVERIFY(!r.deterministic);
    QVERIFY(r.classes.isEmpty());
}

void TstFsmNerode::traceProduced()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A1", "A2"};
    d.initial = "s0";
    d.accept = {"A1", "A2"};
    d.deterministic = true;
    d.tr = {edge("s0", "a", "A1"), edge("s0", "b", "s0"),
            edge("A1", "a", "A2"), edge("A1", "b", "s0"),
            edge("A2", "a", "A1"), edge("A2", "b", "s0")};

    fsmderiv::Derivation trace;
    const auto r = fsmnerode::distinguish(d, &trace);
    QVERIFY(r.deterministic);
    // At least a base step and a final classes step.
    QVERIFY(trace.size() >= 2);
    QVERIFY(!trace.front().title.isEmpty());
    // The final step tints the final classes.
    QCOMPARE(trace.back().classes.size(), r.classes.size());
}

QTEST_MAIN(TstFsmNerode)
#include "tst_fsmnerode.moc"
