// Unit tests for fsmminimize::minimize / isMinimal.
//
// FsmMinimize depends only on QtCore + the pure fsmdef model, so it is tested
// here (the CMake/Qt build) rather than in the Qt-free fsm.tests project.
// Definitions are built as plain structs to control the exact labels; language
// equality is checked by simulating both DFAs over every word up to a bounded
// length (a partial DFA rejects on a missing move).
#include <QtTest>

#include <set>

#include "Derivation.h"
#include "FsmDefinition.h"
#include "FsmMinimize.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

// Deterministic run: follow the single matching transition per symbol; a missing
// move (partial DFA) rejects immediately. Returns true iff the run ends in F.
bool accepts(const FsmDefinition &d, const QStringList &word)
{
    QString state = d.initial;
    for (const QString &sym : word) {
        QString next;
        bool moved = false;
        for (const Transition &t : d.tr) {
            if (QString::fromStdString(t.from) == state
                && QString::fromStdString(t.sym) == sym) {
                next = QString::fromStdString(t.to);
                moved = true;
                break;
            }
        }
        if (!moved)
            return false;  // partial DFA: no move => reject
        state = next;
    }
    return d.accept.contains(state);
}

// All words over `sigma` of length 0..maxLen (lexicographic by generation).
QList<QStringList> wordsUpTo(const QStringList &sigma, int maxLen)
{
    QList<QStringList> words;
    words.push_back(QStringList{});  // the empty word
    QList<QStringList> frontier{QStringList{}};
    for (int len = 1; len <= maxLen; ++len) {
        QList<QStringList> nextFrontier;
        for (const QStringList &w : frontier)
            for (const QString &s : sigma) {
                QStringList nw = w;
                nw << s;
                nextFrontier.push_back(nw);
                words.push_back(nw);
            }
        frontier = nextFrontier;
    }
    return words;
}

// The two DFAs agree on every word up to `maxLen` (same language, bounded check).
bool sameLanguage(const FsmDefinition &a, const FsmDefinition &b,
                  const QStringList &sigma, int maxLen = 7)
{
    for (const QStringList &w : wordsUpTo(sigma, maxLen))
        if (accepts(a, w) != accepts(b, w))
            return false;
    return true;
}

// "Ends with a" over {a,b}, written with a redundant accepting state (A1, A2 are
// equivalent) so minimization has something to merge.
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
    d.deterministic = true;
    return d;
}

}  // namespace

class TstFsmMinimize : public QObject {
    Q_OBJECT

 private slots:
    void mergesEquivalentStates();
    void preservesLanguage();
    void removesUnreachableStates();
    void alreadyMinimalIsUnchanged();
    void idempotent();
    void partialStaysPartial();
    void recordsDerivation();
    void emptyLanguageCollapses();
};

// The two equivalent accepting states collapse to one (3 states -> 2).
void TstFsmMinimize::mergesEquivalentStates()
{
    const FsmDefinition out = fsmminimize::minimize(endsWithA_redundant());
    QCOMPARE(out.states.size(), 2);
    // No internal trap marker leaks into a total DFA's output.
    QVERIFY(!out.states.contains(QStringLiteral("∅")));
}

// Minimizing does not change the accepted language.
void TstFsmMinimize::preservesLanguage()
{
    const FsmDefinition in = endsWithA_redundant();
    const FsmDefinition out = fsmminimize::minimize(in);
    QVERIFY(sameLanguage(in, out, in.symbols));
}

// A state with no path from the initial state is dropped.
void TstFsmMinimize::removesUnreachableStates()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "s1", "island"};
    d.initial = "s0";
    d.accept = {"s1"};
    d.tr = {edge("s0", "a", "s1"), edge("s0", "b", "s0"),
            edge("s1", "a", "s1"), edge("s1", "b", "s0"),
            // `island` is accepting but unreachable from s0.
            edge("island", "a", "island"), edge("island", "b", "island")};
    d.deterministic = true;

    const FsmDefinition out = fsmminimize::minimize(d);
    QVERIFY(!out.states.contains(QStringLiteral("island")));
    QVERIFY(sameLanguage(d, out, d.symbols));
    QVERIFY(!fsmminimize::isMinimal(d));
}

// An already-minimal DFA comes back with the same states (and reports minimal).
void TstFsmMinimize::alreadyMinimalIsUnchanged()
{
    // Minimal "ends with a": 2 states.
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A"};
    d.initial = "s0";
    d.accept = {"A"};
    d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
            edge("A", "a", "A"), edge("A", "b", "s0")};
    d.deterministic = true;

    QVERIFY(fsmminimize::isMinimal(d));
    const FsmDefinition out = fsmminimize::minimize(d);
    QCOMPARE(out.states.size(), d.states.size());
    const std::set<QString> before(d.states.cbegin(), d.states.cend());
    const std::set<QString> after(out.states.cbegin(), out.states.cend());
    QVERIFY(before == after);  // singleton classes keep their original names
}

// minimize(minimize(x)) has the same size and language as minimize(x).
void TstFsmMinimize::idempotent()
{
    const FsmDefinition once = fsmminimize::minimize(endsWithA_redundant());
    const FsmDefinition twice = fsmminimize::minimize(once);
    QCOMPARE(twice.states.size(), once.states.size());
    QVERIFY(sameLanguage(once, twice, once.symbols));
    QVERIFY(fsmminimize::isMinimal(once));
}

// A partial DFA (keypad-style) stays partial: no trap state in the output.
void TstFsmMinimize::partialStaysPartial()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "s1", "s2"};
    d.initial = "s0";
    d.accept = {"s2"};
    // Accepts only the word "a b"; other (state, symbol) pairs have no move.
    d.tr = {edge("s0", "a", "s1"), edge("s1", "b", "s2")};
    d.deterministic = true;

    const FsmDefinition out = fsmminimize::minimize(d);
    QVERIFY(!out.states.contains(QStringLiteral("∅")));
    QVERIFY(sameLanguage(d, out, d.symbols));
}

// A derivation is recorded and ends on a stable (no-split) round.
void TstFsmMinimize::recordsDerivation()
{
    fsmderiv::Derivation trace;
    fsmminimize::minimize(endsWithA_redundant(), &trace);
    QVERIFY(trace.size() >= 3);  // remove-unreachable + initial split + >=1 round
    // The final step is the stable round.
    const QVariantList model = fsmderiv::toVariant(trace);
    QCOMPARE(model.size(), static_cast<int>(trace.size()));
    const QVariantMap last = model.last().toMap();
    QVERIFY(last.value(QStringLiteral("title")).toString().startsWith(QStringLiteral("Refinement")));
}

// A DFA whose only reachable states all reject collapses to a single dead state.
void TstFsmMinimize::emptyLanguageCollapses()
{
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    // No accepting states: the language is empty.
    d.tr = {edge("s0", "a", "s1"), edge("s1", "a", "s0")};
    d.deterministic = true;

    const FsmDefinition out = fsmminimize::minimize(d);
    QCOMPARE(out.states.size(), 1);
    QVERIFY(out.accept.isEmpty());
    QVERIFY(sameLanguage(d, out, d.symbols));
}

QTEST_MAIN(TstFsmMinimize)
#include "tst_fsmminimize.moc"
