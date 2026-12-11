#include "FsmExercise.h"

#include <random>

namespace fsmexercise {
namespace {

// ---- regex builders over an alphabet given as a QStringList of single chars ----

// Σ as a regex atom: "a" for a singleton, "(a|b)" otherwise.
QString sig(const QStringList &S)
{
    return S.size() == 1 ? S.first() : QStringLiteral("(%1)").arg(S.join(QLatin1Char('|')));
}

// A unit concatenated k times ("" when k == 0, i.e. ε).
QString repeat(const QString &unit, int k)
{
    QString out;
    for (int i = 0; i < k; ++i)
        out += unit;
    return out;
}

QString sigStar(const QStringList &S) { return sig(S) + QLatin1Char('*'); }
QString sigPow(const QStringList &S, int k) { return repeat(sig(S), k); }

// Σ as a prose set: "{a, b}".
QString sigSet(const QStringList &S) { return QStringLiteral("{%1}").arg(S.join(QStringLiteral(", "))); }

QString ordinal(int n)
{
    switch (n) {
    case 1: return QStringLiteral("1st");
    case 2: return QStringLiteral("2nd");
    case 3: return QStringLiteral("3rd");
    default: return QStringLiteral("%1th").arg(n);
    }
}

}  // namespace

Exercise generate(const QString &level, quint32 seed)
{
    std::mt19937 rng(seed);
    auto pick = [&](int n) { return n <= 0 ? 0 : int(rng() % quint32(n)); };
    auto between = [&](int lo, int hi) { return lo + pick(hi - lo + 1); };

    const QStringList easy = {QStringLiteral("starts_with"), QStringLiteral("ends_with"),
                              QStringLiteral("contains")};
    const QStringList medium = {QStringLiteral("length_mod"), QStringLiteral("nth_from_end"),
                                QStringLiteral("count_mod2")};
    const QStringList hard = {QStringLiteral("length_at_least"), QStringLiteral("length_at_most"),
                              QStringLiteral("count_mod3")};

    QString lvl = level;
    QStringList pool;
    if (level == QLatin1String("easy"))
        pool = easy;
    else if (level == QLatin1String("medium"))
        pool = medium;
    else if (level == QLatin1String("hard"))
        pool = hard;
    else {
        pool = easy + medium + hard;
    }
    const QString kind = pool.at(pick(pool.size()));
    if (lvl != QLatin1String("easy") && lvl != QLatin1String("medium") && lvl != QLatin1String("hard"))
        lvl = easy.contains(kind) ? QStringLiteral("easy")
                                  : (medium.contains(kind) ? QStringLiteral("medium")
                                                           : QStringLiteral("hard"));

    // Alphabet: {a,b} or {0,1} for the word/length templates (count templates stay {a,b}).
    const QStringList ab = {QStringLiteral("a"), QStringLiteral("b")};
    const QStringList bits = {QStringLiteral("0"), QStringLiteral("1")};
    QStringList S = pick(2) ? ab : bits;

    Exercise e;
    e.kind = kind;
    e.level = lvl;

    auto randWord = [&](int len) {
        QString w;
        for (int i = 0; i < len; ++i)
            w += S.at(pick(S.size()));
        return w;
    };

    if (kind == QLatin1String("starts_with")) {
        const QString w = randWord(between(1, 3));
        e.title = QStringLiteral("Starts with %1").arg(w);
        e.prompt = QStringLiteral("Accept every word over %1 that **begins with** `%2`.")
                       .arg(sigSet(S), w);
        e.reference = w + sigStar(S);
        e.hints = {QStringLiteral("Match `%1` first, then anything may follow.").arg(w),
                   QStringLiteral("One wrong opening symbol sends you to a dead trap you never leave.")};
        e.params[QStringLiteral("word")] = w;
    } else if (kind == QLatin1String("ends_with")) {
        const QString w = randWord(between(1, 3));
        e.title = QStringLiteral("Ends with %1").arg(w);
        e.prompt = QStringLiteral("Accept every word over %1 that **ends with** `%2`.").arg(sigSet(S), w);
        e.reference = sigStar(S) + w;
        e.hints = {QStringLiteral("Track how much of the suffix `%1` you have just seen.").arg(w),
                   QStringLiteral("Only the last %1 symbol(s) matter.").arg(w.size())};
        e.params[QStringLiteral("word")] = w;
    } else if (kind == QLatin1String("contains")) {
        const QString w = randWord(between(2, 3));
        e.title = QStringLiteral("Contains %1").arg(w);
        e.prompt = QStringLiteral("Accept every word over %1 that **contains** `%2` as a substring "
                                  "(anywhere).")
                       .arg(sigSet(S), w);
        e.reference = sigStar(S) + w + sigStar(S);
        e.hints = {QStringLiteral("Once you have seen `%1`, accept forever.").arg(w),
                   QStringLiteral("Remember how much of `%1` has matched so far; a mismatch may "
                                  "still keep part of it.").arg(w)};
        e.params[QStringLiteral("word")] = w;
    } else if (kind == QLatin1String("length_mod")) {
        const int m = between(2, 4);
        const int r = pick(m);
        e.title = r == 0 ? QStringLiteral("Length multiple of %1").arg(m)
                         : QStringLiteral("Length ≡ %1 (mod %2)").arg(r).arg(m);
        e.prompt = r == 0
                       ? QStringLiteral("Accept every word over %1 whose **length is a multiple of "
                                        "%2** (0, %2, %3, …).").arg(sigSet(S)).arg(m).arg(2 * m)
                       : QStringLiteral("Accept every word over %1 whose **length leaves remainder "
                                        "%2 when divided by %3** (length ≡ %2 mod %3).")
                             .arg(sigSet(S)).arg(r).arg(m);
        e.reference = QStringLiteral("(%1)*%2").arg(sigPow(S, m), sigPow(S, r));
        e.hints = {QStringLiteral("Only the length matters — count it modulo %1.").arg(m),
                   QStringLiteral("%1 states in a cycle; every symbol advances one step.").arg(m)};
        e.params[QStringLiteral("m")] = m;
        e.params[QStringLiteral("r")] = r;
    } else if (kind == QLatin1String("nth_from_end")) {
        const int k = between(1, 3);
        const QString x = S.at(pick(S.size()));
        e.title = QStringLiteral("%1 symbol from the end is %2").arg(ordinal(k), x);
        e.prompt = QStringLiteral("Accept every word over %1 whose **%2 symbol from the end** is "
                                  "`%3` (so the word has length ≥ %4).")
                       .arg(sigSet(S), ordinal(k), x).arg(k);
        e.reference = sigStar(S) + x + sigPow(S, k - 1);
        e.hints = {QStringLiteral("An NFA can guess when the `%1` is %2-from-last; a DFA must "
                                  "remember the last %2 symbols.").arg(x).arg(k),
                   QStringLiteral("Try the small NFA, then **Convert to DFA** to watch it grow.")};
        e.params[QStringLiteral("k")] = k;
        e.params[QStringLiteral("x")] = x;
    } else if (kind == QLatin1String("length_at_least")) {
        const int n = between(2, 4);
        e.title = QStringLiteral("Length at least %1").arg(n);
        e.prompt = QStringLiteral("Accept every word over %1 of **length at least %2**.")
                       .arg(sigSet(S)).arg(n);
        e.reference = sigPow(S, n) + sigStar(S);
        e.hints = {QStringLiteral("Count the first %1 symbols, then accept anything more.").arg(n),
                   QStringLiteral("%1 states in a chain, then a self-looping accept state.").arg(n + 1)};
        e.params[QStringLiteral("n")] = n;
    } else if (kind == QLatin1String("length_at_most")) {
        const int n = between(2, 4);
        e.title = QStringLiteral("Length at most %1").arg(n);
        e.prompt = QStringLiteral("Accept every word over %1 of **length at most %2** (the empty "
                                  "word counts).").arg(sigSet(S)).arg(n);
        e.reference = repeat(sig(S) + QLatin1Char('?'), n);
        e.hints = {QStringLiteral("After %1 symbols you must stop — the %2 symbol has nowhere to "
                                  "go.").arg(n).arg(ordinal(n + 1)),
                   QStringLiteral("A chain of %1 accepting states; any further symbol falls into a "
                                  "dead trap.").arg(n + 1)};
        e.params[QStringLiteral("n")] = n;
    } else {  // count_mod2 / count_mod3
        S = ab;                                   // keep count prompts over {a,b}
        const int m = (kind == QLatin1String("count_mod3")) ? 3 : 2;
        const QString x = pick(2) ? QStringLiteral("a") : QStringLiteral("b");
        const QString other = (x == QLatin1String("a")) ? QStringLiteral("b") : QStringLiteral("a");
        const int r = pick(m);
        const QString rStar = other + QLatin1Char('*');          // (Σ∖{x})*
        const QString block = repeat(x + rStar, m);              // x b* x b* ...
        const QString prefix = repeat(x + rStar, r);
        e.reference = rStar + prefix + QStringLiteral("(%1)*").arg(block);
        if (r == 0) {
            e.title = QStringLiteral("Number of %1 a multiple of %2").arg(x).arg(m);
            e.prompt = QStringLiteral("Accept every word over %1 whose **number of `%2`s is a "
                                      "multiple of %3** (0 counts). The `%4`s don't matter.")
                           .arg(sigSet(S), x).arg(m).arg(other);
        } else {
            e.title = QStringLiteral("Number of %1 ≡ %2 (mod %3)").arg(x).arg(r).arg(m);
            e.prompt = QStringLiteral("Accept every word over %1 whose **number of `%2`s leaves "
                                      "remainder %3 when divided by %4**. The `%5`s don't matter.")
                           .arg(sigSet(S), x).arg(r).arg(m).arg(other);
        }
        e.hints = {QStringLiteral("Count `%1`s modulo %2; a `%3` never changes the state.")
                       .arg(x).arg(m).arg(other),
                   QStringLiteral("%1 states in a cycle on `%2` (each `%3` self-loops).")
                       .arg(m).arg(x, other)};
        e.params[QStringLiteral("m")] = m;
        e.params[QStringLiteral("r")] = r;
        e.params[QStringLiteral("x")] = x;
    }

    e.symbols = S.join(QStringLiteral(", "));
    return e;
}

}  // namespace fsmexercise
