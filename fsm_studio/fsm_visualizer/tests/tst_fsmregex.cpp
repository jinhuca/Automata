// Unit tests for fsmregex::toNfa (Thompson's construction).
//
// FsmRegex depends only on QtCore + the pure fsmdef model, so it is tested here
// (the CMake/Qt build). The generated ε-NFA is simulated directly (subset +
// ε-closure) and its accepted language compared, over every word up to a bounded
// length, against a hand-written predicate for the regex.
#include <QtTest>

#include <functional>

#include "Derivation.h"
#include "FsmDefinition.h"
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

// The NFA from `regex` agrees with `oracle` on every word over `sigma` up to len.
bool matches(const QString &regex, const QStringList &sigma,
             std::function<bool(const QStringList &)> oracle, int maxLen = 6)
{
    QString err;
    const FsmDefinition d = fsmregex::toNfa(regex, &err);
    if (!err.isEmpty()) return false;
    for (const QStringList &w : wordsUpTo(sigma, maxLen))
        if (accepts(d, w) != oracle(w)) return false;
    return true;
}

bool allSame(const QStringList &w, const QString &sym)
{
    for (const QString &s : w) if (s != sym) return false;
    return true;
}

}  // namespace

class TstFsmRegex : public QObject {
    Q_OBJECT

 private slots:
    void literal();
    void concatenation();
    void unionOp();
    void kleeneStar();
    void aStarBStar();
    void oneOrMore();
    void optional();
    void grouping();
    void epsilonLiteral();
    void emptyRegexIsEpsilon();
    void singleInitialAndAccept();
    void collectsAlphabet();
    void parseErrors();
};

void TstFsmRegex::literal()
{
    QVERIFY(matches("a", {"a", "b"}, [](const QStringList &w) {
        return w.size() == 1 && w.first() == "a";
    }));
}

void TstFsmRegex::concatenation()
{
    QVERIFY(matches("ab", {"a", "b"}, [](const QStringList &w) {
        return w == QStringList({"a", "b"});
    }));
}

void TstFsmRegex::unionOp()
{
    QVERIFY(matches("a|b", {"a", "b"}, [](const QStringList &w) {
        return w.size() == 1;  // exactly one symbol, either a or b
    }));
}

void TstFsmRegex::kleeneStar()
{
    QVERIFY(matches("a*", {"a", "b"}, [](const QStringList &w) {
        return allSame(w, "a");  // zero or more a's (incl. empty)
    }));
}

void TstFsmRegex::aStarBStar()
{
    QVERIFY(matches("a*b*", {"a", "b"}, [](const QStringList &w) {
        int i = 0; while (i < w.size() && w[i] == "a") ++i;
        int j = i; while (j < w.size() && w[j] == "b") ++j;
        return j == w.size();  // a^i b^k
    }));
}

void TstFsmRegex::oneOrMore()
{
    QVERIFY(matches("a+", {"a", "b"}, [](const QStringList &w) {
        return w.size() >= 1 && allSame(w, "a");
    }));
}

void TstFsmRegex::optional()
{
    QVERIFY(matches("a?", {"a", "b"}, [](const QStringList &w) {
        return w.isEmpty() || (w.size() == 1 && w.first() == "a");
    }));
}

void TstFsmRegex::grouping()
{
    // (a|b)*abb — ends with "abb".
    QVERIFY(matches("(a|b)*abb", {"a", "b"}, [](const QStringList &w) {
        int n = w.size();
        return n >= 3 && w[n - 3] == "a" && w[n - 2] == "b" && w[n - 1] == "b";
    }));
}

void TstFsmRegex::epsilonLiteral()
{
    QVERIFY(matches("ε", {"a"}, [](const QStringList &w) { return w.isEmpty(); }));
}

void TstFsmRegex::emptyRegexIsEpsilon()
{
    QVERIFY(matches("", {"a"}, [](const QStringList &w) { return w.isEmpty(); }));
    // An empty alternative also means ε: "a|" == a | ε.
    QVERIFY(matches("a|", {"a", "b"}, [](const QStringList &w) {
        return w.isEmpty() || (w.size() == 1 && w.first() == "a");
    }));
}

void TstFsmRegex::singleInitialAndAccept()
{
    QString err;
    const FsmDefinition d = fsmregex::toNfa("(a|b)*", &err);
    QVERIFY(err.isEmpty());
    QCOMPARE(d.accept.size(), 1);
    QVERIFY(!d.initial.isEmpty());
    QVERIFY(d.states.contains(d.initial));
    QVERIFY(d.states.contains(d.accept.first()));
}

void TstFsmRegex::collectsAlphabet()
{
    QString err;
    const FsmDefinition d = fsmregex::toNfa("a(b|c)*", &err);
    QVERIFY(err.isEmpty());
    QCOMPARE(d.symbols.size(), 3);
    QVERIFY(d.symbols.contains("a"));
    QVERIFY(d.symbols.contains("b"));
    QVERIFY(d.symbols.contains("c"));
    QVERIFY(!d.symbols.contains(fsmdef::kEpsilon));  // ε is never in Σ
}

void TstFsmRegex::parseErrors()
{
    QString err;
    fsmregex::toNfa("(a", &err);
    QVERIFY(!err.isEmpty());        // unmatched '('
    err.clear();
    fsmregex::toNfa("a)", &err);
    QVERIFY(!err.isEmpty());        // trailing ')'
    err.clear();
    fsmregex::toNfa("*a", &err);
    QVERIFY(!err.isEmpty());        // nothing to repeat
    err.clear();
    // Valid expressions set no error.
    fsmregex::toNfa("a**", &err);
    QVERIFY(err.isEmpty());
    err.clear();
    fsmregex::toNfa("a b c", &err); // whitespace ignored
    QVERIFY(err.isEmpty());
}

QTEST_MAIN(TstFsmRegex)
#include "tst_fsmregex.moc"
