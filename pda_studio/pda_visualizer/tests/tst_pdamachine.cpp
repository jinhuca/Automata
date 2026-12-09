// Unit tests for PdaMachine — the live NPDA run state and the seekable transport
// over the recorded move path (step / seek / reset / recordedSteps), plus the pure
// accepts() query. Plain C++ (no QObject); drives a real pda::npda built from a
// parsed definition.
//
// Lives in the CMake/Qt build (PdaMachine wraps the generated pda.hpp engine and
// uses QtCore types in its surface).
#include <QtTest>

#include "PdaDefinition.h"
#include "PdaMachine.h"

using pdadef::AcceptMode;

namespace {
// Build a machine from the eight form fields; QVERIFY the definition parsed clean.
// Returns by value (PdaMachine is movable via its members).
pdadef::PdaDefinition def(const QString &states, const QString &input, const QString &stack,
                          const QString &transitions, const QString &initial,
                          const QString &initialStack, const QString &accept, AcceptMode mode)
{
    const pdadef::ParseResult r = pdadef::parseDefinition(states, input, stack, transitions,
                                                          initial, initialStack, accept, mode);
    return r.def;
}

// Index of the available move whose destination is `to` (-1 if none).
int moveTo(const PdaMachine &m, const QString &to)
{
    const QVariantList mv = m.availableMoves();
    for (int i = 0; i < mv.size(); ++i)
        if (mv[i].toMap().value(QStringLiteral("to")).toString() == to) return i;
    return -1;
}
} // namespace

class TstPdaMachine : public QObject {
    Q_OBJECT

 private slots:
    void buildResetsToStart();
    void stepAdvancesAndRecords();
    void seekReplaysSilently();
    void recordedStepsShape();
    void branchingTruncatesFuture();
    void stuckWhenNoMove();
    void acceptsIsPureQuery();
    void clearForgetsEverything();
};

// A one-symbol popper: "a" pops Z (push nothing) => accepted by empty stack.
static pdadef::PdaDefinition popper()
{
    return def(QStringLiteral("q"), QStringLiteral("a"), QStringLiteral("Z"),
               QStringLiteral("q, a, Z -> q"), QStringLiteral("q"), QStringLiteral("Z"),
               QString(), AcceptMode::EmptyStack);
}

void TstPdaMachine::buildResetsToStart()
{
    PdaMachine m;
    m.build(popper());
    m.setInput(QStringList{QStringLiteral("a")});
    QVERIFY(m.built());
    QCOMPARE(m.pos(), 0);
    QCOMPARE(m.frontier(), 0);
    QCOMPARE(m.current(), QStringLiteral("q"));
    QCOMPARE(m.stack(), QStringList{QStringLiteral("Z")});
    QCOMPARE(m.remaining(), QStringList{QStringLiteral("a")});
    QVERIFY(!m.accepted());
    QCOMPARE(m.availableMoves().size(), 1);   // the single (a, Z) rule
}

void TstPdaMachine::stepAdvancesAndRecords()
{
    PdaMachine m;
    m.build(popper());
    m.setInput(QStringList{QStringLiteral("a")});
    QVERIFY(m.stepIndex(0));
    QCOMPARE(m.pos(), 1);
    QCOMPARE(m.frontier(), 1);
    QVERIFY(m.stack().isEmpty());             // Z popped
    QVERIFY(m.remaining().isEmpty());         // "a" consumed
    QVERIFY(m.accepted());                    // empty stack + input done
    QCOMPARE(m.path(), (QStringList{QStringLiteral("q"), QStringLiteral("q")}));
    QVERIFY(!m.stepIndex(5));                  // out-of-range index is a no-op
}

void TstPdaMachine::seekReplaysSilently()
{
    PdaMachine m;
    m.build(popper());
    m.setInput(QStringList{QStringLiteral("a")});
    QVERIFY(m.stepIndex(0));

    m.seek(0);                                // back to start
    QCOMPARE(m.pos(), 0);
    QCOMPARE(m.frontier(), 1);                // recorded path kept
    QCOMPARE(m.stack(), QStringList{QStringLiteral("Z")});
    QVERIFY(!m.accepted());

    m.seek(1);                                // forward to the end
    QCOMPARE(m.pos(), 1);
    QVERIFY(m.accepted());

    m.seek(99);                               // clamped to the frontier
    QCOMPARE(m.pos(), 1);
}

void TstPdaMachine::recordedStepsShape()
{
    PdaMachine m;
    m.build(popper());
    m.setInput(QStringList{QStringLiteral("a")});

    QCOMPARE(m.recordedSteps().size(), 1);    // only the start entry before any move

    QVERIFY(m.stepIndex(0));
    const QVariantList steps = m.recordedSteps();
    QCOMPARE(steps.size(), 2);
    const QVariantMap start = steps[0].toMap();
    QCOMPARE(start.value(QStringLiteral("kind")).toString(), QStringLiteral("start"));
    QCOMPARE(start.value(QStringLiteral("state")).toString(), QStringLiteral("q"));
    QCOMPARE(start.value(QStringLiteral("stack")).toString(), QStringLiteral("Z"));
    const QVariantMap step = steps[1].toMap();
    QCOMPARE(step.value(QStringLiteral("kind")).toString(), QStringLiteral("step"));
    QCOMPARE(step.value(QStringLiteral("input")).toString(), QStringLiteral("a"));
    QCOMPARE(step.value(QStringLiteral("pop")).toString(), QStringLiteral("Z"));
    QCOMPARE(step.value(QStringLiteral("to")).toString(), QStringLiteral("q"));
    QCOMPARE(step.value(QStringLiteral("stack")).toString(), QString());   // empty after pop
    // recordedSteps restores the live position afterwards.
    QCOMPARE(m.pos(), 1);
}

void TstPdaMachine::branchingTruncatesFuture()
{
    // Two choices for (q, a, Z): -> x or -> y. Stepping one, rewinding, then stepping
    // the OTHER must discard the first future and record the new one.
    PdaMachine m;
    m.build(def(QStringLiteral("q, x, y"), QStringLiteral("a"), QStringLiteral("Z"),
                QStringLiteral("q, a, Z -> x\nq, a, Z -> y"), QStringLiteral("q"),
                QStringLiteral("Z"), QString(), AcceptMode::EmptyStack));
    m.setInput(QStringList{QStringLiteral("a")});
    QCOMPARE(m.availableMoves().size(), 2);

    const int toX = moveTo(m, QStringLiteral("x"));
    QVERIFY(toX >= 0);
    QVERIFY(m.stepIndex(toX));
    QCOMPARE(m.current(), QStringLiteral("x"));
    QCOMPARE(m.frontier(), 1);

    m.seek(0);                                // rewind (frontier still 1)
    const int toY = moveTo(m, QStringLiteral("y"));
    QVERIFY(toY >= 0);
    QVERIFY(m.stepIndex(toY));                // chooses the other branch
    QCOMPARE(m.current(), QStringLiteral("y"));
    QCOMPARE(m.frontier(), 1);                // future truncated, not appended
    QCOMPARE(m.pos(), 1);
}

void TstPdaMachine::stuckWhenNoMove()
{
    // Input "b" has no applicable rule at the start: stuck, not accepted.
    PdaMachine m;
    m.build(popper());
    m.setInput(QStringList{QStringLiteral("b")});
    QVERIFY(m.stuck());
    QVERIFY(!m.accepted());
    QCOMPARE(m.availableMoves().size(), 0);
}

void TstPdaMachine::acceptsIsPureQuery()
{
    PdaMachine m;
    m.build(popper());
    // accepts() must not touch the live configuration.
    m.setInput(QStringList{QStringLiteral("a")});
    QVERIFY(m.accepts(QStringList{QStringLiteral("a")}));
    QVERIFY(!m.accepts(QStringList{QStringLiteral("a"), QStringLiteral("a")}));
    QVERIFY(!m.accepts(QStringList{}));       // Z never popped
    QCOMPARE(m.pos(), 0);                     // live state untouched
    QCOMPARE(m.current(), QStringLiteral("q"));
}

void TstPdaMachine::clearForgetsEverything()
{
    PdaMachine m;
    m.build(popper());
    m.setInput(QStringList{QStringLiteral("a")});
    m.stepIndex(0);
    m.clear();
    QVERIFY(!m.built());
    QCOMPARE(m.frontier(), 0);
    QCOMPARE(m.pos(), 0);
}

QTEST_APPLESS_MAIN(TstPdaMachine)
#include "tst_pdamachine.moc"
