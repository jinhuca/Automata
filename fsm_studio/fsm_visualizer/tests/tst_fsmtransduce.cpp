// Unit tests for fsmtransduce (Moore / Mealy simulation + conversions).
//
// Pure QtCore + fsmdef. Checks explicit output strings, and the conversion
// invariants: Moore→Mealy reproduces the Moore output minus its initial symbol,
// and Mealy→Moore reproduces λ followed by exactly the Mealy output.
#include <QtTest>

#include "FsmDefinition.h"
#include "FsmTransduce.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtransduce::Kind;
using fsmtransduce::Outputs;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

QStringList w(const QString &s)
{
    QStringList out;
    for (const QChar &c : s)
        out << QString(c);
    return out;
}

// Parity-of-1s machine over {0,1}: s0 = even, s1 = odd.
FsmDefinition parityMachine()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    d.accept = {"s0"};
    d.deterministic = true;
    d.tr = {edge("s0", "0", "s0"), edge("s0", "1", "s1"),
            edge("s1", "0", "s1"), edge("s1", "1", "s0")};
    return d;
}

Outputs mooreOutputs()
{
    Outputs o;
    o.moore["s0"] = "E";
    o.moore["s1"] = "O";
    return o;
}

Outputs mealyOutputs()
{
    Outputs o;
    o.mealy["s0"]["0"] = "e0";
    o.mealy["s0"]["1"] = "e1";
    o.mealy["s1"]["0"] = "o0";
    o.mealy["s1"]["1"] = "o1";
    return o;
}

}  // namespace

class TstFsmTransduce : public QObject {
    Q_OBJECT

 private slots:
    void mooreRun();
    void mealyRun();
    void undefinedMoveStops();
    void mooreToMealyInvariant();
    void mealyToMooreInvariant();
    void mealyToMooreStructure();
    void minimizeMooreMerges();
    void minimizeMealyMerges();
    void minimizeKeepsMinimal();
    void minimizeDropsUnreachable();
    void minimizeKeepsDifferentOutputsApart();
    void minimizeRecordsDerivation();
    void equivReflexive();
    void equivWithMinimization();
    void equivDifferentOutput();
    void equivDifferentStartOutput();
    void equivMealyFlip();
    void equivDefinednessMismatch();
    void composeInverseIsIdentity();
    void composeLambdaOutput();
    void composeStuckWhenSecondCannotRead();
    void equivRecordsDerivation();
    void composeRecordsDerivation();
};

namespace {

// All words up to length `maxLen` over `sigma`, shortest first (includes λ).
QList<QStringList> wordsUpTo(const QStringList &sigma, int maxLen)
{
    QList<QStringList> all;
    all << QStringList();
    QList<QStringList> frontier{QStringList()};
    for (int len = 1; len <= maxLen; ++len) {
        QList<QStringList> next;
        for (const QStringList &p : frontier)
            for (const QString &s : sigma) {
                QStringList x = p;
                x << s;
                next << x;
            }
        all += next;
        frontier = next;
    }
    return all;
}

// The two transducers emit the same output (and agree on definedness) on every
// word up to `maxLen` — the real correctness criterion for minimization.
bool sameOutputs(const FsmDefinition &a, const Outputs &oa, const FsmDefinition &b,
                 const Outputs &ob, Kind k, int maxLen)
{
    for (const QStringList &word : wordsUpTo(a.symbols, maxLen)) {
        const auto ta = fsmtransduce::run(a, oa, k, word);
        const auto tb = fsmtransduce::run(b, ob, k, word);
        if (ta.ok != tb.ok || ta.output != tb.output)
            return false;
    }
    return true;
}

}  // namespace

void TstFsmTransduce::mooreRun()
{
    const auto tr = fsmtransduce::run(parityMachine(), mooreOutputs(), Kind::Moore, w("110"));
    QVERIFY(tr.ok);
    QCOMPARE(tr.outputs.size(), 4);                 // n + 1
    QCOMPARE(tr.output, QStringLiteral("E O E E"));
}

void TstFsmTransduce::mealyRun()
{
    const auto tr = fsmtransduce::run(parityMachine(), mealyOutputs(), Kind::Mealy, w("10"));
    QVERIFY(tr.ok);
    QCOMPARE(tr.outputs.size(), 2);                 // n
    QCOMPARE(tr.output, QStringLiteral("e1 o0"));
}

void TstFsmTransduce::undefinedMoveStops()
{
    // A machine missing a move: run stops with ok == false.
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"q0", "q1"};
    d.initial = "q0";
    d.deterministic = true;
    d.tr = {edge("q0", "a", "q1")};                 // q1 has no 'a' move
    Outputs o;
    o.moore["q0"] = "x";
    o.moore["q1"] = "y";
    const auto tr = fsmtransduce::run(d, o, Kind::Moore, w("aa"));
    QVERIFY(!tr.ok);
}

void TstFsmTransduce::mooreToMealyInvariant()
{
    const FsmDefinition m = parityMachine();
    const Outputs moore = mooreOutputs();
    const Outputs mealy = fsmtransduce::mooreToMealy(m, moore);

    for (const QString &word : {QStringLiteral("0"), QStringLiteral("1"),
                                QStringLiteral("110"), QStringLiteral("0101"),
                                QStringLiteral("111000")}) {
        const auto mo = fsmtransduce::run(m, moore, Kind::Moore, w(word));
        const auto me = fsmtransduce::run(m, mealy, Kind::Mealy, w(word));
        QVERIFY(mo.ok && me.ok);
        // Moore output without its leading (initial-state) symbol == Mealy output.
        QCOMPARE(mo.outputs.mid(1), me.outputs);
    }
}

void TstFsmTransduce::mealyToMooreInvariant()
{
    const FsmDefinition m = parityMachine();
    const Outputs mealy = mealyOutputs();
    const auto conv = fsmtransduce::mealyToMoore(m, mealy);

    for (const QString &word : {QStringLiteral(""), QStringLiteral("1"),
                                QStringLiteral("10"), QStringLiteral("1101"),
                                QStringLiteral("000111")}) {
        const auto me = fsmtransduce::run(m, mealy, Kind::Mealy, w(word));
        const auto mo = fsmtransduce::run(conv.def, conv.out, Kind::Moore, w(word));
        QVERIFY(me.ok && mo.ok);
        QVERIFY(mo.outputs.first().isEmpty());        // start copy emits λ
        QCOMPARE(mo.outputs.mid(1), me.outputs);      // then exactly the Mealy output
    }
}

void TstFsmTransduce::mealyToMooreStructure()
{
    const auto conv = fsmtransduce::mealyToMoore(parityMachine(), mealyOutputs());
    QVERIFY(conv.def.states.contains(conv.def.initial));   // valid start
    QVERIFY(conv.out.moore.value(conv.def.initial).isEmpty());  // start outputs λ
    // Every state has a recorded Moore output.
    for (const QString &s : conv.def.states)
        QVERIFY(conv.out.moore.contains(s));
}

void TstFsmTransduce::minimizeMooreMerges()
{
    // s0, s1 both output "a" and mirror each other's moves ⇒ equivalent, merge.
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"s0", "s1", "s2"};
    d.initial = "s0";
    d.deterministic = true;
    d.tr = {edge("s0", "0", "s1"), edge("s0", "1", "s2"), edge("s1", "0", "s0"),
            edge("s1", "1", "s2"), edge("s2", "0", "s2"), edge("s2", "1", "s2")};
    Outputs o;
    o.moore["s0"] = "a";
    o.moore["s1"] = "a";
    o.moore["s2"] = "b";
    const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
    QCOMPARE(r.def.states.size(), 2);
    QVERIFY(sameOutputs(d, o, r.def, r.out, Kind::Moore, 7));
}

void TstFsmTransduce::minimizeMealyMerges()
{
    // p0, p1 share output on every symbol and mirror moves ⇒ merge.
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"p0", "p1", "q"};
    d.initial = "p0";
    d.deterministic = true;
    d.tr = {edge("p0", "0", "p1"), edge("p0", "1", "q"), edge("p1", "0", "p0"),
            edge("p1", "1", "q"), edge("q", "0", "q"), edge("q", "1", "q")};
    Outputs o;
    o.mealy["p0"]["0"] = "x";
    o.mealy["p0"]["1"] = "y";
    o.mealy["p1"]["0"] = "x";
    o.mealy["p1"]["1"] = "y";
    o.mealy["q"]["0"] = "z";
    o.mealy["q"]["1"] = "z";
    const auto r = fsmtransduce::minimize(d, o, Kind::Mealy);
    QCOMPARE(r.def.states.size(), 2);
    QVERIFY(sameOutputs(d, o, r.def, r.out, Kind::Mealy, 7));
}

void TstFsmTransduce::minimizeKeepsMinimal()
{
    // Running-value-mod-3 Moore machine: all three outputs differ ⇒ already minimal.
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"r0", "r1", "r2"};
    d.initial = "r0";
    d.deterministic = true;
    d.tr = {edge("r0", "0", "r0"), edge("r0", "1", "r1"), edge("r1", "0", "r2"),
            edge("r1", "1", "r0"), edge("r2", "0", "r1"), edge("r2", "1", "r2")};
    Outputs o;
    o.moore["r0"] = "0";
    o.moore["r1"] = "1";
    o.moore["r2"] = "2";
    const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
    QCOMPARE(r.def.states.size(), 3);
    QVERIFY(sameOutputs(d, o, r.def, r.out, Kind::Moore, 7));
}

void TstFsmTransduce::minimizeDropsUnreachable()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"a", "b", "dead"};
    d.initial = "a";
    d.deterministic = true;
    d.tr = {edge("a", "0", "b"), edge("a", "1", "a"), edge("b", "0", "b"),
            edge("b", "1", "a"), edge("dead", "0", "dead"), edge("dead", "1", "dead")};
    Outputs o;
    o.moore["a"] = "0";
    o.moore["b"] = "1";
    o.moore["dead"] = "9";
    const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
    QVERIFY(!r.def.states.contains("dead"));
    QCOMPARE(r.def.states.size(), 2);
}

void TstFsmTransduce::minimizeKeepsDifferentOutputsApart()
{
    // Mirror moves but different outputs ⇒ must NOT merge.
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"a", "b"};
    d.initial = "a";
    d.deterministic = true;
    d.tr = {edge("a", "0", "b"), edge("a", "1", "b"), edge("b", "0", "a"), edge("b", "1", "a")};
    Outputs o;
    o.moore["a"] = "p";
    o.moore["b"] = "q";
    const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
    QCOMPARE(r.def.states.size(), 2);
}

void TstFsmTransduce::minimizeRecordsDerivation()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"s0", "s1", "s2"};
    d.initial = "s0";
    d.deterministic = true;
    d.tr = {edge("s0", "0", "s1"), edge("s0", "1", "s2"), edge("s1", "0", "s0"),
            edge("s1", "1", "s2"), edge("s2", "0", "s2"), edge("s2", "1", "s2")};
    Outputs o;
    o.moore["s0"] = "a";
    o.moore["s1"] = "a";
    o.moore["s2"] = "b";
    fsmderiv::Derivation trace;
    fsmtransduce::minimize(d, o, Kind::Moore, &trace);
    // reachable + initial partition + at least one refinement round.
    QVERIFY(trace.size() >= 3);
    QCOMPARE(trace.front().title, QStringLiteral("Remove unreachable states"));
}

namespace {

// The s0/s1-mergeable Moore machine reused by the equivalence tests.
FsmDefinition mergeMachine()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"s0", "s1", "s2"};
    d.initial = "s0";
    d.deterministic = true;
    d.tr = {edge("s0", "0", "s1"), edge("s0", "1", "s2"), edge("s1", "0", "s0"),
            edge("s1", "1", "s2"), edge("s2", "0", "s2"), edge("s2", "1", "s2")};
    return d;
}
Outputs mergeMoore()
{
    Outputs o;
    o.moore["s0"] = "a";
    o.moore["s1"] = "a";
    o.moore["s2"] = "b";
    return o;
}

}  // namespace

void TstFsmTransduce::equivReflexive()
{
    const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(),
                                            mergeMoore(), Kind::Moore);
    QVERIFY(r.known);
    QVERIFY(r.equal);
}

void TstFsmTransduce::equivWithMinimization()
{
    // A transducer is equivalent to its own minimization.
    const FsmDefinition m = mergeMachine();
    const Outputs o = mergeMoore();
    const auto mn = fsmtransduce::minimize(m, o, Kind::Moore);
    const auto r = fsmtransduce::equivalent(m, o, mn.def, mn.out, Kind::Moore);
    QVERIFY(r.known);
    QVERIFY(r.equal);
}

void TstFsmTransduce::equivDifferentOutput()
{
    Outputs o2 = mergeMoore();
    o2.moore["s2"] = "c";
    const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(), o2,
                                            Kind::Moore);
    QVERIFY(r.known);
    QVERIFY(!r.equal);
    QCOMPARE(r.counterexample, QStringList{"1"});     // shortest word reaching s2
    QCOMPARE(r.outA, QStringLiteral("a b"));
    QCOMPARE(r.outB, QStringLiteral("a c"));
}

void TstFsmTransduce::equivDifferentStartOutput()
{
    Outputs o2 = mergeMoore();
    o2.moore["s0"] = "Z";
    const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(), o2,
                                            Kind::Moore);
    QVERIFY(r.known);
    QVERIFY(!r.equal);
    QVERIFY(r.counterexample.isEmpty());              // λ already distinguishes them
}

void TstFsmTransduce::equivMealyFlip()
{
    FsmDefinition inc;
    inc.symbols = {"0", "1"};
    inc.states = {"C", "N"};
    inc.initial = "C";
    inc.deterministic = true;
    inc.tr = {edge("C", "0", "N"), edge("C", "1", "C"), edge("N", "0", "N"), edge("N", "1", "N")};
    Outputs me;
    me.mealy["C"]["0"] = "1";
    me.mealy["C"]["1"] = "0";
    me.mealy["N"]["0"] = "0";
    me.mealy["N"]["1"] = "1";
    Outputs me2 = me;
    me2.mealy["N"]["1"] = "0";                         // flip one output
    const auto r = fsmtransduce::equivalent(inc, me, inc, me2, Kind::Mealy);
    QVERIFY(r.known);
    QVERIFY(!r.equal);
    QVERIFY(!r.counterexample.isEmpty());
}

void TstFsmTransduce::equivDefinednessMismatch()
{
    FsmDefinition full;
    full.symbols = {"0", "1"};
    full.states = {"C", "N"};
    full.initial = "C";
    full.deterministic = true;
    full.tr = {edge("C", "0", "N"), edge("C", "1", "C"), edge("N", "0", "N"), edge("N", "1", "N")};
    Outputs me;
    me.mealy["C"]["0"] = "1";
    me.mealy["C"]["1"] = "0";
    me.mealy["N"]["0"] = "0";
    me.mealy["N"]["1"] = "1";
    FsmDefinition partial = full;
    partial.tr = {edge("C", "0", "N"), edge("C", "1", "C"), edge("N", "0", "N")};  // N has no '1'
    const auto r = fsmtransduce::equivalent(full, me, partial, me, Kind::Mealy);
    QVERIFY(r.known);
    QVERIFY(!r.equal);                                 // one gets stuck where the other continues
}

namespace {

// A single-state Mealy bit-inverter over {0,1}.
FsmDefinition inverter()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"A"};
    d.initial = "A";
    d.deterministic = true;
    d.tr = {edge("A", "0", "A"), edge("A", "1", "A")};
    return d;
}
Outputs inverterOut()
{
    Outputs o;
    o.mealy["A"]["0"] = "1";
    o.mealy["A"]["1"] = "0";
    return o;
}

}  // namespace

void TstFsmTransduce::composeInverseIsIdentity()
{
    // invert ∘ invert = identity.
    const auto c = fsmtransduce::composeMealy(inverter(), inverterOut(), inverter(), inverterOut());
    QVERIFY(c.ok);
    const auto t = fsmtransduce::run(c.def, c.out, Kind::Mealy, w("0110"));
    QVERIFY(t.ok);
    QCOMPARE(t.output, QStringLiteral("0 1 1 0"));
}

void TstFsmTransduce::composeLambdaOutput()
{
    // first emits λ on 0 and "x" on 1; second reads x→z. A λ feeds second nothing.
    FsmDefinition f;
    f.symbols = {"0", "1"};
    f.states = {"A"};
    f.initial = "A";
    f.deterministic = true;
    f.tr = {edge("A", "0", "A"), edge("A", "1", "A")};
    Outputs fo;
    fo.mealy["A"]["0"] = "";
    fo.mealy["A"]["1"] = "x";
    FsmDefinition s;
    s.symbols = {"x"};
    s.states = {"B"};
    s.initial = "B";
    s.deterministic = true;
    s.tr = {edge("B", "x", "B")};
    Outputs so;
    so.mealy["B"]["x"] = "z";
    const auto c = fsmtransduce::composeMealy(f, fo, s, so);
    QVERIFY(c.ok);
    const auto t = fsmtransduce::run(c.def, c.out, Kind::Mealy, w("101"));
    QVERIFY(t.ok);
    QCOMPARE(t.outputs.size(), 3);
    QCOMPARE(t.outputs.at(0), QStringLiteral("z"));
    QVERIFY(t.outputs.at(1).isEmpty());               // λ from the 0 step
    QCOMPARE(t.outputs.at(2), QStringLiteral("z"));
}

void TstFsmTransduce::composeStuckWhenSecondCannotRead()
{
    // first emits "q", which second has no move for ⇒ the composed move is undefined.
    FsmDefinition f;
    f.symbols = {"0"};
    f.states = {"A"};
    f.initial = "A";
    f.deterministic = true;
    f.tr = {edge("A", "0", "A")};
    Outputs fo;
    fo.mealy["A"]["0"] = "q";
    FsmDefinition s;
    s.symbols = {"x"};
    s.states = {"B"};
    s.initial = "B";
    s.deterministic = true;
    s.tr = {edge("B", "x", "B")};
    Outputs so;
    so.mealy["B"]["x"] = "z";
    const auto c = fsmtransduce::composeMealy(f, fo, s, so);
    QVERIFY(c.ok);
    QVERIFY(c.def.tr.empty());                         // nothing composable
}

void TstFsmTransduce::equivRecordsDerivation()
{
    Outputs o2 = mergeMoore();
    o2.moore["s2"] = "c";                              // force a difference
    fsmderiv::Derivation trace;
    const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(), o2,
                                            Kind::Moore, &trace);
    QVERIFY(!r.equal);
    QVERIFY(trace.size() >= 2);                        // walk + verdict
    QCOMPARE(trace.back().title, QStringLiteral("Verdict"));
}

void TstFsmTransduce::composeRecordsDerivation()
{
    fsmderiv::Derivation trace;
    const auto c = fsmtransduce::composeMealy(inverter(), inverterOut(), inverter(), inverterOut(),
                                              &trace);
    QVERIFY(c.ok);
    QVERIFY(trace.size() >= 1);
    QCOMPARE(trace.front().title, QStringLiteral("Build the cascade"));
    QVERIFY(!trace.front().rows.empty());              // at least one composed transition
}

QTEST_MAIN(TstFsmTransduce)
#include "tst_fsmtransduce.moc"
