// Unit tests for fsmtoregex::toRegex (state elimination).
//
// Correctness is checked by **round-trip**: the regex produced from a machine is
// fed back through fsmregex::toNfa, and the two languages are compared over every
// word up to a bounded length (subset + ε-closure simulation). Pure QtCore +
// fsmdef, so it lives in the CMake/Qt build.
#include <QtTest>

#include "Derivation.h"
#include "FsmDefinition.h"
#include "FsmRegex.h"
#include "FsmToRegex.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

QSet<QString> epsClose(QSet<QString> set, const QMap<QString, QSet<QString>> &eps)
{
    QList<QString> work(set.cbegin(), set.cend());
    while (!work.isEmpty()) {
        const QString s = work.takeLast();
        for (const QString &t : eps.value(s))
            if (!set.contains(t)) { set.insert(t); work.push_back(t); }
    }
    return set;
}

// Subset simulation of a DFA or ε-NFA on a word (partial ⇒ stuck ⇒ reject).
bool accepts(const FsmDefinition &d, const QStringList &word)
{
    QMap<QString, QMap<QString, QSet<QString>>> delta;
    QMap<QString, QSet<QString>> eps;
    for (const Transition &t : d.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (sym == fsmdef::kEpsilon) eps[from].insert(to);
        else delta[from][sym].insert(to);
    }
    QSet<QString> cur = epsClose({d.initial}, eps);
    for (const QString &sym : word) {
        QSet<QString> next;
        for (const QString &s : cur)
            for (const QString &t : delta.value(s).value(sym))
                next.insert(t);
        cur = epsClose(next, eps);
    }
    for (const QString &a : d.accept)
        if (cur.contains(a)) return true;
    return false;
}

QList<QStringList> wordsUpTo(const QStringList &sigma, int maxLen)
{
    QList<QStringList> words{QStringList{}};
    QList<QStringList> frontier{QStringList{}};
    for (int len = 1; len <= maxLen; ++len) {
        QList<QStringList> nextFrontier;
        for (const QStringList &w : frontier)
            for (const QString &s : sigma) {
                QStringList nw = w; nw << s;
                nextFrontier.push_back(nw); words.push_back(nw);
            }
        frontier = nextFrontier;
    }
    return words;
}

// toRegex(fsm) -> toNfa -> same language as fsm, over all words up to maxLen.
bool roundTrips(const FsmDefinition &fsm, const QStringList &sigma, int maxLen = 6)
{
    const QString rx = fsmtoregex::toRegex(fsm);
    QString err;
    const FsmDefinition back = fsmregex::toNfa(rx, &err);
    if (!err.isEmpty()) return false;
    for (const QStringList &w : wordsUpTo(sigma, maxLen))
        if (accepts(fsm, w) != accepts(back, w)) return false;
    return true;
}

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

}  // namespace

class TstFsmToRegex : public QObject {
    Q_OBJECT

 private slots:
    void endsWithARoundTrips();
    void evenOnesRoundTrips();
    void selfLoopStarRoundTrips();
    void epsilonNfaRoundTrips();
    void emptyLanguageIsEmptySet();
    void noInitialReturnsEmptyString();
    void recordsDerivation();
};

void TstFsmToRegex::endsWithARoundTrips()
{
    QVERIFY(roundTrips(endsWithA(), {"a", "b"}));
}

void TstFsmToRegex::evenOnesRoundTrips()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"even", "odd"};
    d.initial = "even";
    d.accept = {"even"};
    d.tr = {edge("even", "0", "even"), edge("even", "1", "odd"),
            edge("odd", "0", "odd"), edge("odd", "1", "even")};
    QVERIFY(roundTrips(d, {"0", "1"}));
}

void TstFsmToRegex::selfLoopStarRoundTrips()
{
    // a*  — one accepting state with a self-loop.
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"q0"};
    d.initial = "q0";
    d.accept = {"q0"};
    d.tr = {edge("q0", "a", "q0")};
    QVERIFY(roundTrips(d, {"a"}));
}

void TstFsmToRegex::epsilonNfaRoundTrips()
{
    // a*b*  built with an ε-move (nondeterministic input).
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1"};
    d.initial = "q0";
    d.accept = {"q1"};
    d.tr = {edge("q0", "a", "q0"), edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "b", "q1")};
    QVERIFY(roundTrips(d, {"a", "b"}));
}

void TstFsmToRegex::emptyLanguageIsEmptySet()
{
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    // no accepting states -> empty language
    d.tr = {edge("s0", "a", "s1")};
    QCOMPARE(fsmtoregex::toRegex(d), QStringLiteral("∅"));
}

void TstFsmToRegex::noInitialReturnsEmptyString()
{
    FsmDefinition d;  // no states / initial
    QVERIFY(fsmtoregex::toRegex(d).isEmpty());
}

void TstFsmToRegex::recordsDerivation()
{
    fsmderiv::Derivation trace;
    fsmtoregex::toRegex(endsWithA(), &trace);
    // one step per eliminated state (2) + the result step.
    QCOMPARE(static_cast<int>(trace.size()), 3);
    const QVariantList model = fsmderiv::toVariant(trace);
    QVERIFY(model.last().toMap().value(QStringLiteral("title")).toString()
                .startsWith(QStringLiteral("Resulting")));
}

QTEST_MAIN(TstFsmToRegex)
#include "tst_fsmtoregex.moc"
