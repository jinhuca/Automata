// Unit tests for fsmgrammar: right-linear grammar ⇄ NFA.
//
// FsmGrammar depends only on QtCore + the pure fsmdef model, so it is tested here
// (the CMake/Qt build). The generated ε-NFA is simulated directly (subset +
// ε-closure) and its accepted language compared against a hand-written predicate,
// over every word up to a bounded length. The FSM→grammar direction is checked by
// a round-trip: a known NFA → grammar → NFA must accept the same language.
#include <QtTest>

#include <functional>

#include "Derivation.h"
#include "FsmDefinition.h"
#include "FsmGrammar.h"
#include "FsmRegex.h"

using fsmdef::FsmDefinition;

namespace {

// ε-closure of a state set over the NFA's ε-moves.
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

// Subset simulation of the ε-NFA on a word (list of single-symbol strings).
bool accepts(const FsmDefinition &d, const QStringList &word)
{
    QMap<QString, QMap<QString, QSet<QString>>> delta;
    QMap<QString, QSet<QString>> eps;
    for (const fsmdef::Transition &t : d.tr) {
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

// The NFA from `grammar` agrees with `oracle` on every word over `sigma` up to len.
bool grammarMatches(const QString &grammar, const QStringList &sigma,
                    std::function<bool(const QStringList &)> oracle, int maxLen = 6)
{
    QString err;
    const FsmDefinition d = fsmgrammar::toNfa(grammar, &err);
    if (!err.isEmpty()) return false;
    for (const QStringList &w : wordsUpTo(sigma, maxLen))
        if (accepts(d, w) != oracle(w)) return false;
    return true;
}

// Two machines accept exactly the same words over `sigma` up to len.
bool langEqual(const FsmDefinition &a, const FsmDefinition &b, const QStringList &sigma,
               int maxLen = 6)
{
    for (const QStringList &w : wordsUpTo(sigma, maxLen))
        if (accepts(a, w) != accepts(b, w)) return false;
    return true;
}

bool allSame(const QStringList &w, const QString &sym)
{
    for (const QString &s : w) if (s != sym) return false;
    return true;
}

}  // namespace

class TstFsmGrammar : public QObject {
    Q_OBJECT

 private slots:
    void endsInB();
    void aStarViaEpsilon();
    void unitProduction();
    void evenAsTwoNonterminals();
    void multiTerminalRun();
    void collectsAlphabetAndStart();
    void parseErrors();
    void rightLinearViolation();
    void roundTripFromNfa();
    void roundTripDfaWithTrap();
};

// S → a S | b S | b   — every nonempty word ending in b.
void TstFsmGrammar::endsInB()
{
    QVERIFY(grammarMatches("S -> a S | b S | b", {"a", "b"}, [](const QStringList &w) {
        return !w.isEmpty() && w.last() == "b";
    }));
}

// S → a S | ε   — a* (including the empty word).
void TstFsmGrammar::aStarViaEpsilon()
{
    QVERIFY(grammarMatches("S -> a S | ε", {"a", "b"}, [](const QStringList &w) {
        return allSame(w, "a");
    }));
}

// S → A ; A → a A | ε   — the unit production S → A is an ε-move; language a*.
void TstFsmGrammar::unitProduction()
{
    QVERIFY(grammarMatches("S -> A\nA -> a A | ε", {"a", "b"}, [](const QStringList &w) {
        return allSame(w, "a");
    }));
}

// S → a A | ε ; A → a S   — an even number of a's.
void TstFsmGrammar::evenAsTwoNonterminals()
{
    QVERIFY(grammarMatches("S -> a A | ε\nA -> a S", {"a"}, [](const QStringList &w) {
        return w.size() % 2 == 0;
    }));
}

// S → a b S | ε   — (ab)* ; the two-terminal run chains through a fresh state.
void TstFsmGrammar::multiTerminalRun()
{
    QVERIFY(grammarMatches("S -> a b S | ε", {"a", "b"}, [](const QStringList &w) {
        if (w.size() % 2 != 0) return false;
        for (int i = 0; i < w.size(); i += 2)
            if (w[i] != "a" || w[i + 1] != "b") return false;
        return true;
    }));
}

void TstFsmGrammar::collectsAlphabetAndStart()
{
    QString err;
    const FsmDefinition d = fsmgrammar::toNfa("S -> a A | b\nA -> c A | ε", &err);
    QVERIFY(err.isEmpty());
    QCOMPARE(d.initial, QStringLiteral("S"));          // first LHS is the start symbol
    QCOMPARE(d.symbols.size(), 3);
    QVERIFY(d.symbols.contains("a"));
    QVERIFY(d.symbols.contains("b"));
    QVERIFY(d.symbols.contains("c"));
    QVERIFY(!d.symbols.contains(fsmdef::kEpsilon));    // ε is never in Σ
    QVERIFY(d.states.contains("S"));
    QVERIFY(d.states.contains("A"));
}

void TstFsmGrammar::parseErrors()
{
    QString err;
    fsmgrammar::toNfa("", &err);
    QVERIFY(!err.isEmpty());        // empty grammar
    err.clear();
    fsmgrammar::toNfa("S a S", &err);
    QVERIFY(!err.isEmpty());        // no arrow
    err.clear();
    fsmgrammar::toNfa("S T -> a", &err);
    QVERIFY(!err.isEmpty());        // multi-token left-hand side
    err.clear();
    // Valid grammar sets no error (and '→' / '::=' arrows are accepted).
    fsmgrammar::toNfa("S → a S | ε", &err);
    QVERIFY(err.isEmpty());
    err.clear();
    fsmgrammar::toNfa("S ::= a S | ε", &err);
    QVERIFY(err.isEmpty());
}

// A nonterminal before the end of an alternative is left-linear, not right-linear.
void TstFsmGrammar::rightLinearViolation()
{
    QString err;
    fsmgrammar::toNfa("S -> S a | ε", &err);
    QVERIFY(!err.isEmpty());
}

// NFA → grammar → NFA preserves the language (regex-built source machine).
void TstFsmGrammar::roundTripFromNfa()
{
    QString err;
    const FsmDefinition src = fsmregex::toNfa("(a|b)*abb", &err);
    QVERIFY(err.isEmpty());
    const QString grammar = fsmgrammar::fromFsm(src);
    QVERIFY(!grammar.isEmpty());
    const FsmDefinition back = fsmgrammar::toNfa(grammar, &err);
    QVERIFY(err.isEmpty());
    QVERIFY(langEqual(src, back, {"a", "b"}, 6));
}

// Round-trip a complete DFA that has a dead trap state (→ ∅ production path).
void TstFsmGrammar::roundTripDfaWithTrap()
{
    // Over {a,b}: accept only "a". q0 -a-> q1 (accept); everything else -> dead.
    FsmDefinition d;
    d.states = {"q0", "q1", "dead"};
    d.symbols = {"a", "b"};
    d.initial = "q0";
    d.accept = {"q1"};
    d.tr = {
        {"q0", "a", "q1"}, {"q0", "b", "dead"},
        {"q1", "a", "dead"}, {"q1", "b", "dead"},
        {"dead", "a", "dead"}, {"dead", "b", "dead"},
    };
    const QString grammar = fsmgrammar::fromFsm(d);
    QVERIFY(!grammar.isEmpty());
    QString err;
    const FsmDefinition back = fsmgrammar::toNfa(grammar, &err);
    QVERIFY(err.isEmpty());
    QVERIFY(langEqual(d, back, {"a", "b"}, 5));
    // Only "a" is accepted.
    QVERIFY(accepts(back, {"a"}));
    QVERIFY(!accepts(back, {}));
    QVERIFY(!accepts(back, {"b"}));
    QVERIFY(!accepts(back, {"a", "a"}));
}

QTEST_MAIN(TstFsmGrammar)
#include "tst_fsmgrammar.moc"
