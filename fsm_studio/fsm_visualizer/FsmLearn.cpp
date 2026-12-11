#include "FsmLearn.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include "FsmAnalyze.h"
#include "FsmEquiv.h"

namespace fsmlearn {
namespace {

// Safety caps: the target is a finite automaton so L✶ terminates, but guard against
// a bug (or a pathological alphabet) spinning forever.
constexpr int kMaxStates = 400;
constexpr int kMaxRefinements = 2000;

using Word = QStringList;   // a word is a sequence of input symbols (empty = ε)

Word concat(const Word &a, const Word &b)
{
    Word w = a;
    w += b;
    return w;
}

// Unambiguous cache / set key for a word (symbols may be multi-character).
QString key(const Word &w) { return w.join(QChar(0x1f)); }

// Human-readable word for the narration ("ε" for the empty word).
QString show(const Word &w)
{
    return w.isEmpty() ? QString::fromUtf8("ε") : w.join(QChar(0x00b7));   // middle dot
}

// One { from, symbol, to } edge map for a derivation highlight.
QVariant edgeVar(const QString &from, const QString &sym, const QString &to)
{
    QVariantMap m;
    m[QStringLiteral("from")] = from;
    m[QStringLiteral("symbol")] = sym;
    m[QStringLiteral("to")] = to;
    return m;
}

// The L✶ learner: holds the target, the observation table (S, E), and a membership
// cache so each distinct MQ is asked once.
struct Learner {
    const fsmdef::FsmDefinition &target;
    QStringList sigma;
    QList<Word> S;                 // access strings (prefix-closed), S[0] = ε
    QList<Word> E;                 // experiments (suffixes),        E[0] = ε
    QSet<QString> inS;             // membership guard for S
    QHash<QString, bool> mqCache;  // word-key -> accepts(target, word)
    int mqCount = 0;
    fsmderiv::Derivation *trace = nullptr;

    explicit Learner(const fsmdef::FsmDefinition &t) : target(t), sigma(t.symbols)
    {
        S.push_back(Word{});
        inS.insert(key(Word{}));
        E.push_back(Word{});
    }

    bool member(const Word &w)
    {
        const QString k = key(w);
        auto it = mqCache.constFind(k);
        if (it != mqCache.constEnd())
            return it.value();
        const bool a = fsmanalyze::accepts(target, w);
        mqCache.insert(k, a);
        ++mqCount;
        return a;
    }

    // Row signature of an access string: the 0/1 pattern of MQ(u·e) across E.
    QString row(const Word &u)
    {
        QString sig;
        sig.reserve(E.size());
        for (const Word &e : E)
            sig.append(member(concat(u, e)) ? QLatin1Char('1') : QLatin1Char('0'));
        return sig;
    }

    void addToS(const Word &u)
    {
        const QString k = key(u);
        if (!inS.contains(k)) {
            inS.insert(k);
            S.push_back(u);
        }
    }

    // Closedness: every s·a (s∈S, a∈Σ) must share a row with some s'∈S. Returns the
    // first offending s·a (to move into S), or an empty optional-ish flag.
    bool findUnclosed(Word &out)
    {
        QSet<QString> sRows;
        for (const Word &s : S)
            sRows.insert(row(s));
        for (const Word &s : S)
            for (const QString &a : sigma) {
                const Word sa = concat(s, Word{a});
                if (!sRows.contains(row(sa))) {
                    out = sa;
                    return true;
                }
            }
        return false;
    }

    // Consistency: if row(s1)==row(s2) then row(s1·a)==row(s2·a) for every a. When it
    // fails there is an experiment e∈E with MQ(s1·a·e)!=MQ(s2·a·e); the new experiment
    // to add is a·e. Returns it via `out`.
    bool findInconsistency(Word &out)
    {
        for (int i = 0; i < S.size(); ++i)
            for (int j = i + 1; j < S.size(); ++j) {
                if (row(S[i]) != row(S[j]))
                    continue;
                for (const QString &a : sigma) {
                    const Word s1a = concat(S[i], Word{a});
                    const Word s2a = concat(S[j], Word{a});
                    for (int c = 0; c < E.size(); ++c) {
                        if (member(concat(s1a, E[c])) != member(concat(s2a, E[c]))) {
                            out = concat(Word{a}, E[c]);   // a · e
                            return true;
                        }
                    }
                }
            }
        return false;
    }

    // Build the hypothesis DFA from a closed, consistent table. States = distinct
    // rows (first access string is the representative), named q0, q1, … in order.
    fsmdef::FsmDefinition hypothesis()
    {
        fsmdef::FsmDefinition H;
        H.symbols = sigma;
        QHash<QString, QString> sigToState;   // row signature -> state name
        QHash<QString, Word> stateRep;        // state name -> representative access string
        QStringList order;                    // state names in discovery order

        for (const Word &s : S) {
            const QString sig = row(s);
            if (!sigToState.contains(sig)) {
                const QString name = QStringLiteral("q%1").arg(order.size());
                sigToState.insert(sig, name);
                stateRep.insert(name, s);
                order << name;
                H.states << name;
            }
        }
        H.initial = sigToState.value(row(Word{}));
        for (const QString &name : order) {
            const Word s = stateRep.value(name);
            if (member(s))
                H.accept << name;
            for (const QString &a : sigma) {
                const QString toSig = row(concat(s, Word{a}));
                H.tr.push_back({name.toStdString(), a.toStdString(),
                                sigToState.value(toSig).toStdString()});
            }
        }
        H.deterministic = true;
        return H;
    }

    // ---- derivation narration ----
    void recordTable(const QString &title, const QString &detail)
    {
        if (!trace)
            return;
        fsmderiv::Step st;
        st.title = title;
        st.detail = detail;
        // Columns: the access string, which block it is in, then one per experiment.
        st.columns << QStringLiteral("string") << QStringLiteral("block");
        for (const Word &e : E)
            st.columns << show(e);
        auto appendRow = [&](const Word &u, const QString &block) {
            QStringList r;
            r << show(u) << block;
            for (const Word &e : E)
                r << (member(concat(u, e)) ? QStringLiteral("1") : QStringLiteral("0"));
            st.rows << r;
        };
        for (const Word &s : S)
            appendRow(s, QStringLiteral("S"));
        QSet<QString> seen;
        for (const Word &s : S)
            seen.insert(key(s));
        for (const Word &s : S)
            for (const QString &a : sigma) {
                const Word sa = concat(s, Word{a});
                if (!seen.contains(key(sa))) {
                    seen.insert(key(sa));
                    appendRow(sa, QString::fromUtf8("S·Σ"));
                }
            }
        trace->push_back(st);
    }

    void recordHypothesis(const QString &title, const QString &detail,
                          const fsmdef::FsmDefinition &H)
    {
        if (!trace)
            return;
        fsmderiv::Step st;
        st.title = title;
        st.detail = detail;
        for (const QString &s : H.states)
            st.classes << QStringList{s};   // tint each learned state when scrubbed
        for (const fsmdef::Transition &t : H.tr)
            st.edges << edgeVar(QString::fromStdString(t.from),
                                QString::fromStdString(t.sym),
                                QString::fromStdString(t.to));
        trace->push_back(st);
    }
};

}  // namespace

fsmdef::FsmDefinition learn(const fsmdef::FsmDefinition &target, QString *error,
                            fsmderiv::Derivation *trace, Stats *stats)
{
    auto fail = [&](const QString &m) -> fsmdef::FsmDefinition {
        if (error)
            *error = m;
        return {};
    };

    Learner L(target);
    L.trace = trace;

    if (trace) {
        fsmderiv::Step intro;
        intro.title = QStringLiteral("Angluin's L✶ — learning a DFA");
        intro.detail = QStringLiteral(
            "Learn a DFA for this machine's language using only two kinds of question to a "
            "**teacher**:\n\n"
            "- **membership** — *is this word accepted?* (we simulate the machine)\n"
            "- **equivalence** — *is my guess correct?* (if not, the teacher returns a "
            "shortest **counterexample**)\n\n"
            "The learner fills an **observation table**: rows are *access strings* **S** (and "
            "their one-symbol extensions **S·Σ**), columns are *experiments* **E**, and each "
            "cell is the membership answer. When the table is **closed** (every extension row "
            "matches some S row) and **consistent** (equal rows stay equal after any symbol), "
            "its distinct rows become the states of a hypothesis DFA. Each counterexample adds "
            "rows until the hypothesis is exactly right — the **minimal** DFA.");
        trace->push_back(intro);
    }

    int equivCount = 0;
    int refinements = 0;

    while (true) {
        // 1. Make the table closed and consistent.
        while (true) {
            if (static_cast<int>(L.S.size()) > kMaxStates)
                return fail(QStringLiteral("L✶ exceeded %1 access strings — aborting").arg(kMaxStates));
            Word w;
            if (L.findInconsistency(w)) {
                L.E.push_back(w);
                L.recordTable(QStringLiteral("Not consistent — add experiment %1").arg(show(w)),
                              QStringLiteral("Two equal rows disagreed after a symbol, so the "
                                             "experiment **%1** is added as a new column to tell "
                                             "them apart.").arg(show(w)));
                continue;
            }
            if (L.findUnclosed(w)) {
                L.addToS(w);
                L.recordTable(QStringLiteral("Not closed — promote %1 to S").arg(show(w)),
                              QStringLiteral("The extension row **%1** matched no row in S, so it "
                                             "is promoted to an access string (a new candidate "
                                             "state).").arg(show(w)));
                continue;
            }
            break;   // closed and consistent
        }

        // 2. Build the hypothesis and ask an equivalence query.
        fsmdef::FsmDefinition H = L.hypothesis();
        const fsmequiv::Result eq = fsmequiv::equivalent(target, H);
        ++equivCount;
        if (!eq.known)
            return fail(QStringLiteral("equivalence query was inconclusive (search cap reached)"));

        if (eq.equal) {
            if (trace) {
                L.recordTable(QStringLiteral("Closed & consistent table"),
                              QStringLiteral("The table is closed and consistent; its **%1** "
                                             "distinct rows are the states of the hypothesis.")
                                  .arg(H.states.size()));
                L.recordHypothesis(
                    QStringLiteral("Learned minimal DFA"),
                    QStringLiteral("The equivalence query says **L(H) = L(target)** — done.\n\n"
                                   "- states: **%1**\n- membership queries: **%2**\n"
                                   "- equivalence queries: **%3**\n\n"
                                   "By the Myhill–Nerode theorem this is the *unique* minimal DFA "
                                   "for the language.")
                        .arg(H.states.size()).arg(L.mqCount).arg(equivCount),
                    H);
            }
            if (stats) {
                stats->membershipQueries = L.mqCount;
                stats->equivalenceQueries = equivCount;
                stats->states = H.states.size();
            }
            if (error)
                error->clear();
            return H;
        }

        // 3. Refine on the counterexample: add all its prefixes to S.
        if (trace)
            L.recordHypothesis(
                QStringLiteral("Hypothesis (%1 states) — counterexample %2")
                    .arg(H.states.size()).arg(show(eq.counterexample)),
                QStringLiteral("The teacher rejects this guess: **%1** is %2 the target but %3 "
                               "the hypothesis. All of its prefixes are added to **S**.")
                    .arg(show(eq.counterexample),
                         eq.acceptedByA ? QStringLiteral("accepted by")
                                        : QStringLiteral("rejected by"),
                         eq.acceptedByA ? QStringLiteral("rejected by")
                                        : QStringLiteral("accepted by")),
                H);

        for (int i = 0; i <= eq.counterexample.size(); ++i)
            L.addToS(eq.counterexample.mid(0, i));

        if (++refinements > kMaxRefinements)
            return fail(QStringLiteral("L✶ exceeded %1 refinements — aborting").arg(kMaxRefinements));
    }
}

}  // namespace fsmlearn
