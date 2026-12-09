// Unit tests for fsmanalyze::analyze (language-property analysis).
//
// Pure QtCore + fsmdef (+ fsmminimize for the "minimal" field), so it lives in
// the CMake/Qt build. Definitions are built as plain structs to control labels.
#include <QtTest>

#include "FsmAnalyze.h"
#include "FsmDefinition.h"

using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

// Minimal "ends with a" DFA over {a,b} (total, minimal, infinite).
FsmDefinition endsWithA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A"};
    d.initial = "s0";
    d.accept = {"A"};
    d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
            edge("A", "a", "A"), edge("A", "b", "s0")};
    d.deterministic = true;
    return d;
}

}  // namespace

class TstFsmAnalyze : public QObject {
    Q_OBJECT

 private slots:
    void endsWithAProperties();
    void finiteLanguage();
    void emptyLanguage();
    void universalLanguage();
    void shortestAcceptedWord();
    void nfaIsAnalyzed();
    void acceptsWords();
    void enumerateOrdersAndClassifies();
    void enumerateFiniteIsComplete();
    void enumerateEmptyHasNoAccepted();
};

void TstFsmAnalyze::endsWithAProperties()
{
    const auto a = fsmanalyze::analyze(endsWithA());
    QVERIFY(a.deterministic);
    QCOMPARE(a.stateCount, 2);
    QVERIFY(!a.empty);
    QVERIFY(!a.finite);          // infinite (loops)
    QVERIFY(a.total);
    QVERIFY(a.minimal);
    QVERIFY(a.universalKnown);
    QVERIFY(!a.universal);
    QVERIFY(a.hasShortestAccepted);
    QCOMPARE(a.shortestAccepted, QStringList({"a"}));
    QVERIFY(a.hasShortestRejected);
    QCOMPARE(a.shortestRejected, QStringList());  // ε is rejected (s0 not accepting)
}

void TstFsmAnalyze::finiteLanguage()
{
    // Accepts only "a b" (partial DFA).
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "s1", "s2"};
    d.initial = "s0";
    d.accept = {"s2"};
    d.tr = {edge("s0", "a", "s1"), edge("s1", "b", "s2")};
    d.deterministic = true;

    const auto a = fsmanalyze::analyze(d);
    QVERIFY(!a.empty);
    QVERIFY(a.finite);
    QVERIFY(!a.total);           // partial
    QVERIFY(a.hasShortestAccepted);
    QCOMPARE(a.shortestAccepted, QStringList({"a", "b"}));
}

void TstFsmAnalyze::emptyLanguage()
{
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"s0", "s1"};
    d.initial = "s0";           // no accepting states
    d.tr = {edge("s0", "a", "s1")};
    d.deterministic = true;

    const auto a = fsmanalyze::analyze(d);
    QVERIFY(a.empty);
    QVERIFY(a.finite);
    QVERIFY(!a.hasShortestAccepted);
    QVERIFY(a.universalKnown);
    QVERIFY(!a.universal);
}

void TstFsmAnalyze::universalLanguage()
{
    // a*  over Σ = {a}: one accepting state with a self-loop = Σ*.
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"q0"};
    d.initial = "q0";
    d.accept = {"q0"};
    d.tr = {edge("q0", "a", "q0")};
    d.deterministic = true;

    const auto a = fsmanalyze::analyze(d);
    QVERIFY(!a.empty);
    QVERIFY(!a.finite);
    QVERIFY(a.universalKnown);
    QVERIFY(a.universal);
    QVERIFY(!a.hasShortestRejected);
    QVERIFY(a.hasShortestAccepted);
    QCOMPARE(a.shortestAccepted, QStringList());  // ε (q0 accepting)
}

void TstFsmAnalyze::shortestAcceptedWord()
{
    // Needs exactly "a a a" to accept (chain).
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"p0", "p1", "p2", "p3"};
    d.initial = "p0";
    d.accept = {"p3"};
    d.tr = {edge("p0", "a", "p1"), edge("p1", "a", "p2"), edge("p2", "a", "p3")};
    d.deterministic = true;

    const auto a = fsmanalyze::analyze(d);
    QVERIFY(a.hasShortestAccepted);
    QCOMPARE(a.shortestAccepted, QStringList({"a", "a", "a"}));
    QVERIFY(a.finite);
}

void TstFsmAnalyze::nfaIsAnalyzed()
{
    // ε-NFA for a*b* : nondeterministic, infinite, accepts ε.
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1"};
    d.initial = "q0";
    d.accept = {"q1"};
    d.tr = {edge("q0", "a", "q0"), edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "b", "q1")};
    d.deterministic = false;

    const auto a = fsmanalyze::analyze(d);
    QVERIFY(!a.deterministic);
    QVERIFY(!a.empty);
    QVERIFY(!a.finite);
    QVERIFY(a.hasShortestAccepted);
    QCOMPARE(a.shortestAccepted, QStringList());  // ε accepted via the ε-move
    // "b a" is rejected (a after b is impossible) — a shortest rejected word exists.
    QVERIFY(a.hasShortestRejected);
}

void TstFsmAnalyze::acceptsWords()
{
    const FsmDefinition d = endsWithA();  // ends with 'a'
    QVERIFY(fsmanalyze::accepts(d, QStringList({"a"})));
    QVERIFY(fsmanalyze::accepts(d, QStringList({"b", "b", "a"})));
    QVERIFY(!fsmanalyze::accepts(d, QStringList({"a", "b"})));
    QVERIFY(!fsmanalyze::accepts(d, QStringList()));          // ε rejected (s0 not accepting)
    QVERIFY(!fsmanalyze::accepts(d, QStringList({"a", "z"}))); // unknown symbol ⇒ stuck ⇒ reject

    // ε-NFA for a*b* accepts ε and "a a b".
    FsmDefinition n;
    n.symbols = {"a", "b"};
    n.states = {"q0", "q1"};
    n.initial = "q0";
    n.accept = {"q1"};
    n.tr = {edge("q0", "a", "q0"), edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "b", "q1")};
    QVERIFY(fsmanalyze::accepts(n, QStringList()));           // ε via the ε-move
    QVERIFY(fsmanalyze::accepts(n, QStringList({"a", "a", "b"})));
    QVERIFY(!fsmanalyze::accepts(n, QStringList({"b", "a"}))); // a after b impossible
}

void TstFsmAnalyze::enumerateOrdersAndClassifies()
{
    const auto e = fsmanalyze::enumerate(endsWithA(), 8, 10);
    // Shortest accepted word is "a"; every accepted word ends in 'a'.
    QVERIFY(!e.accepted.isEmpty());
    QCOMPARE(e.accepted.first(), QStringList({"a"}));
    for (const QStringList &w : e.accepted) {
        QVERIFY(!w.isEmpty());
        QCOMPARE(w.last(), QStringLiteral("a"));
    }
    // Length-lex order: lengths never decrease.
    for (int i = 1; i < e.accepted.size(); ++i)
        QVERIFY(e.accepted.at(i).size() >= e.accepted.at(i - 1).size());
    // ε is rejected and comes first.
    QVERIFY(!e.rejected.isEmpty());
    QVERIFY(e.rejected.first().isEmpty());
    // The language is infinite, so both lists overflow their cap.
    QVERIFY(e.moreAccepted);
    QVERIFY(e.moreRejected);
}

void TstFsmAnalyze::enumerateFiniteIsComplete()
{
    // Accepts only {ε, "a", "aa"} over {a}: a complete, exhaustive accepted list.
    FsmDefinition d;
    d.symbols = {"a"};
    d.states = {"q0", "q1", "q2", "dead"};
    d.initial = "q0";
    d.accept = {"q0", "q1", "q2"};
    d.deterministic = true;
    d.tr = {edge("q0", "a", "q1"), edge("q1", "a", "q2"), edge("q2", "a", "dead"),
            edge("dead", "a", "dead")};
    const auto e = fsmanalyze::enumerate(d, 20, 12);
    QCOMPARE(e.accepted.size(), 3);
    QVERIFY(!e.moreAccepted);                // the whole (finite) language is listed
    QCOMPARE(e.accepted.at(0), QStringList());
    QCOMPARE(e.accepted.at(1), QStringList({"a"}));
    QCOMPARE(e.accepted.at(2), QStringList({"a", "a"}));
}

void TstFsmAnalyze::enumerateEmptyHasNoAccepted()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"z"};
    d.initial = "z";
    d.deterministic = true;
    d.tr = {edge("z", "a", "z"), edge("z", "b", "z")};
    const auto e = fsmanalyze::enumerate(d, 5, 6);
    QVERIFY(e.accepted.isEmpty());           // empty language
    QVERIFY(!e.moreAccepted);
    QVERIFY(!e.rejected.isEmpty());          // but plenty of rejected words
    QVERIFY(e.rejected.first().isEmpty());   // ε rejected, first
}

QTEST_MAIN(TstFsmAnalyze)
#include "tst_fsmanalyze.moc"
