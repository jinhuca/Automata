// Unit tests for fsmexercise::generate (random practice-exercise generator).
//
// The generator's one job is to emit a reference regex whose language is EXACTLY
// the one its prompt describes. For many seeds across every tier we compile the
// reference (via fsmregex) and compare its accepted language — over all words up to
// a bounded length — against an independent predicate derived from the exercise's
// structured params. A mismatch means the prompt and the grader disagree, which
// would make an exercise unsolvable or misleading.
#include <QtTest>

#include "Derivation.h"
#include "FsmDefinition.h"
#include "FsmExercise.h"
#include "FsmRegex.h"

using fsmdef::FsmDefinition;

namespace {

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

// Ground-truth membership for an exercise, from its kind + params (independent of
// the reference regex the generator built).
bool oracle(const fsmexercise::Exercise &e, const QStringList &w)
{
    const QString joined = w.join(QString());
    const QVariantMap &p = e.params;
    if (e.kind == "starts_with") return joined.startsWith(p.value("word").toString());
    if (e.kind == "ends_with")   return joined.endsWith(p.value("word").toString());
    if (e.kind == "contains")    return joined.contains(p.value("word").toString());
    if (e.kind == "length_mod")  return int(w.size()) % p.value("m").toInt() == p.value("r").toInt();
    if (e.kind == "nth_from_end") {
        const int k = p.value("k").toInt();
        return w.size() >= k && w.at(w.size() - k) == p.value("x").toString();
    }
    if (e.kind == "length_at_least") return int(w.size()) >= p.value("n").toInt();
    if (e.kind == "length_at_most")  return int(w.size()) <= p.value("n").toInt();
    // count_mod2 / count_mod3
    int c = 0;
    const QString x = p.value("x").toString();
    for (const QString &s : w) if (s == x) ++c;
    return c % p.value("m").toInt() == p.value("r").toInt();
}

QStringList sigmaOf(const fsmexercise::Exercise &e)
{
    QStringList s;
    for (const QString &t : e.symbols.split(','))
        if (!t.trimmed().isEmpty()) s << t.trimmed();
    return s;
}

// Compile `e.reference` and verify its language matches the oracle up to maxLen.
bool referenceMatchesOracle(const fsmexercise::Exercise &e, int maxLen = 6)
{
    QString err;
    const FsmDefinition d = fsmregex::toNfa(e.reference, &err);
    if (!err.isEmpty()) return false;
    const QStringList sigma = sigmaOf(e);
    for (const QStringList &w : wordsUpTo(sigma, maxLen))
        if (accepts(d, w) != oracle(e, w)) return false;
    return true;
}

}  // namespace

class TstFsmExercise : public QObject {
    Q_OBJECT

 private slots:
    void referencesAreCorrect_data();
    void referencesAreCorrect();
    void fieldsArePopulated();
    void levelIsRespected();
    void deterministicFromSeed();
};

void TstFsmExercise::referencesAreCorrect_data()
{
    QTest::addColumn<QString>("level");
    QTest::addColumn<int>("seed");
    const QStringList levels = {"easy", "medium", "hard", "any"};
    for (const QString &lv : levels)
        for (int seed = 0; seed < 150; ++seed)
            QTest::addRow("%s-%d", qPrintable(lv), seed) << lv << seed;
}

// The headline guarantee: reference language == described language, every time.
void TstFsmExercise::referencesAreCorrect()
{
    QFETCH(QString, level);
    QFETCH(int, seed);
    const fsmexercise::Exercise e = fsmexercise::generate(level, quint32(seed));
    QVERIFY2(referenceMatchesOracle(e),
             qPrintable(QStringLiteral("kind=%1 ref=%2 Σ=%3").arg(e.kind, e.reference, e.symbols)));
}

void TstFsmExercise::fieldsArePopulated()
{
    for (int seed = 0; seed < 100; ++seed) {
        const fsmexercise::Exercise e = fsmexercise::generate(QStringLiteral("any"), quint32(seed));
        QVERIFY(!e.title.isEmpty());
        QVERIFY(!e.prompt.isEmpty());
        QVERIFY(!e.reference.isEmpty());
        QVERIFY(!e.symbols.isEmpty());
        QVERIFY(!e.hints.isEmpty());
        QVERIFY(e.level == "easy" || e.level == "medium" || e.level == "hard");
    }
}

void TstFsmExercise::levelIsRespected()
{
    for (int seed = 0; seed < 60; ++seed) {
        QCOMPARE(fsmexercise::generate(QStringLiteral("easy"), quint32(seed)).level, QStringLiteral("easy"));
        QCOMPARE(fsmexercise::generate(QStringLiteral("medium"), quint32(seed)).level, QStringLiteral("medium"));
        QCOMPARE(fsmexercise::generate(QStringLiteral("hard"), quint32(seed)).level, QStringLiteral("hard"));
    }
}

void TstFsmExercise::deterministicFromSeed()
{
    const fsmexercise::Exercise a = fsmexercise::generate(QStringLiteral("any"), 12345u);
    const fsmexercise::Exercise b = fsmexercise::generate(QStringLiteral("any"), 12345u);
    QCOMPARE(a.reference, b.reference);
    QCOMPARE(a.prompt, b.prompt);
}

QTEST_MAIN(TstFsmExercise)
#include "tst_fsmexercise.moc"
