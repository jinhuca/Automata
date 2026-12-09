// Unit tests for fsmpump (the pumping-lemma tool).
//
// Pure QtCore + fsmdef (+ fsmconvert / fsmanalyze / fsmminimize). The core
// guarantees are checked structurally: for an infinite language a decomposition
// x y z with |y| ≥ 1 and |x y| ≤ p is produced, and every pumped word x yⁱ z is
// accepted; for a finite or empty language nothing is pumped.
#include <QtTest>

#include "FsmAnalyze.h"
#include "FsmDefinition.h"
#include "FsmPump.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

// "ends with a" over {a,b} — infinite.
FsmDefinition endsWithA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    d.accept = {"s1"};
    d.deterministic = true;
    d.tr = {edge("s0", "a", "s1"), edge("s0", "b", "s0"),
            edge("s1", "a", "s1"), edge("s1", "b", "s0")};
    return d;
}

}  // namespace

class TstFsmPump : public QObject {
    Q_OBJECT

 private slots:
    void infiniteIsPumpable();
    void everyPumpStaysInLanguage();
    void pumpBoundsHold();
    void finiteIsNotPumpable();
    void emptyIsNotPumpable();
    void nfaIsPumpable();
};

void TstFsmPump::infiniteIsPumpable()
{
    const auto r = fsmpump::analyse(endsWithA());
    QVERIFY(r.found);
    QVERIFY(r.pumpingLength >= 1);
    QVERIFY(!r.y.isEmpty());                     // |y| ≥ 1
    QVERIFY(!r.samples.isEmpty());
}

void TstFsmPump::everyPumpStaysInLanguage()
{
    const FsmDefinition d = endsWithA();
    const auto r = fsmpump::analyse(d, 6);
    QVERIFY(r.found);
    // Each reported sample is flagged accepted …
    for (const fsmpump::Sample &s : r.samples)
        QVERIFY(s.accepted);
    // … and independently, x yⁱ z really is in L for a range of i.
    for (int i = 0; i <= 8; ++i) {
        QStringList w = r.x;
        for (int t = 0; t < i; ++t)
            w += r.y;
        w += r.z;
        QVERIFY(fsmanalyze::accepts(d, w));
    }
}

void TstFsmPump::pumpBoundsHold()
{
    const auto r = fsmpump::analyse(endsWithA());
    QVERIFY(r.found);
    QVERIFY(r.y.size() >= 1);                    // |y| ≥ 1
    QVERIFY(r.x.size() + r.y.size() <= r.pumpingLength);  // |xy| ≤ p
}

void TstFsmPump::finiteIsNotPumpable()
{
    // Accepts only "a b".
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1", "q2"};
    d.initial = "q0";
    d.accept = {"q2"};
    d.deterministic = true;
    d.tr = {edge("q0", "a", "q1"), edge("q1", "b", "q2")};
    const auto r = fsmpump::analyse(d);
    QVERIFY(!r.found);
    QVERIFY(!r.note.isEmpty());
}

void TstFsmPump::emptyIsNotPumpable()
{
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"z"};
    d.initial = "z";
    d.deterministic = true;
    d.tr = {edge("z", "a", "z")};
    const auto r = fsmpump::analyse(d);
    QVERIFY(!r.found);
}

void TstFsmPump::nfaIsPumpable()
{
    // NFA for (a|b)* a (a|b): guess the second-to-last symbol is 'a'. Infinite.
    FsmDefinition n;
    n.symbols = {"a", "b"};
    n.states = {"n0", "n1", "n2"};
    n.initial = "n0";
    n.accept = {"n2"};
    n.deterministic = false;
    n.tr = {edge("n0", "a", "n0"), edge("n0", "b", "n0"), edge("n0", "a", "n1"),
            edge("n1", "a", "n2"), edge("n1", "b", "n2")};
    const auto r = fsmpump::analyse(n, 5);
    QVERIFY(r.found);
    for (const fsmpump::Sample &s : r.samples)
        QVERIFY(s.accepted);                     // verified against the NFA itself
}

QTEST_MAIN(TstFsmPump)
#include "tst_fsmpump.moc"
