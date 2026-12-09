#include "FsmNerode.h"

#include <QHash>
#include <QMap>
#include <QSet>

#include <functional>

namespace fsmnerode {
namespace {

// Beyond this many states the pairs table is too big to render usefully, so the
// derivation shows the classes only (the computation itself still runs).
constexpr int kTableCap = 12;

const QString kTrap = QStringLiteral("∅");

// A complete DFA over an indexed state set: next[i][symIndex] = state index.
struct Dfa {
    QStringList states;                 // work states (declared, plus the trap if added)
    QStringList symbols;
    QList<bool> accept;                 // per state index
    QList<QList<int>> next;             // [state][symbol] -> state index
    bool hasTrap = false;               // the last state is a synthesised trap
};

Dfa build(const fsmdef::FsmDefinition &d)
{
    Dfa g;
    g.symbols = d.symbols;
    g.states = d.states;

    QHash<QString, int> idx;
    for (int i = 0; i < g.states.size(); ++i)
        idx.insert(g.states[i], i);

    // Deterministic relation: from -> sym -> to (first wins; the input is a DFA).
    QHash<QString, QHash<QString, QString>> delta;
    for (const fsmdef::Transition &t : d.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (!delta[from].contains(sym))
            delta[from].insert(sym, to);
    }

    // Does any (state, symbol) move go missing? If so we need a trap to complete δ.
    bool needTrap = false;
    for (const QString &s : g.states)
        for (const QString &sym : g.symbols)
            if (!delta.value(s).contains(sym) || !idx.contains(delta.value(s).value(sym))) {
                needTrap = true;
                break;
            }
    if (needTrap) {
        g.hasTrap = true;
        if (!idx.contains(kTrap)) {
            idx.insert(kTrap, g.states.size());
            g.states << kTrap;
        }
    }

    const QSet<QString> acc(d.accept.cbegin(), d.accept.cend());
    g.accept.reserve(g.states.size());
    for (const QString &s : g.states)
        g.accept << acc.contains(s);

    g.next.resize(g.states.size());
    for (int i = 0; i < g.states.size(); ++i) {
        g.next[i].resize(g.symbols.size());
        for (int a = 0; a < g.symbols.size(); ++a) {
            if (g.states[i] == kTrap) { g.next[i][a] = i; continue; }  // trap self-loops
            const QString to = delta.value(g.states[i]).value(g.symbols[a]);
            g.next[i][a] = (to.isEmpty() || !idx.contains(to)) ? idx.value(kTrap) : idx.value(to);
        }
    }
    return g;
}

// Group states by the current (un)marked relation: i,j are together when their
// pair is still unmarked. Returns classes over the ORIGINAL states only (the trap
// is dropped), ordered by first appearance.
QList<QStringList> partition(const Dfa &g, const QList<QList<int>> &markRound)
{
    const int n = g.states.size();
    QList<int> root(n);
    for (int i = 0; i < n; ++i) root[i] = i;
    std::function<int(int)> find = [&](int x) {
        while (root[x] != x) { root[x] = root[root[x]]; x = root[x]; }
        return x;
    };
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (markRound[i][j] < 0)           // still unmarked ⇒ equivalent
                root[find(i)] = find(j);

    QList<QStringList> classes;
    QHash<int, int> classOfRoot;               // root -> index into `classes`
    const int declared = g.hasTrap ? n - 1 : n;  // exclude the trap (last)
    for (int i = 0; i < declared; ++i) {
        const int r = find(i);
        if (!classOfRoot.contains(r)) {
            classOfRoot.insert(r, classes.size());
            classes << QStringList{};
        }
        classes[classOfRoot.value(r)] << g.states[i];
    }
    return classes;
}

// One table step over the ORIGINAL states: a lower-triangular grid where cell
// (row state, col state) shows "✗" (distinguishable, marked ≤ upToRound) or "·"
// (still equivalent). The diagonal / upper triangle is blank.
fsmderiv::Step tableStep(const Dfa &g, const QList<QList<int>> &markRound, int upToRound)
{
    fsmderiv::Step st;
    const int declared = g.hasTrap ? g.states.size() - 1 : g.states.size();

    st.columns << QString();                                 // top-left corner
    for (int c = 0; c < declared - 1; ++c)                   // columns = states[0 .. n-2]
        st.columns << g.states[c];

    for (int r = 1; r < declared; ++r) {
        QStringList row;
        row << g.states[r];                                  // row label
        for (int c = 0; c < declared - 1; ++c) {
            if (c >= r) { row << QString(); continue; }       // upper triangle: blank
            const int m = markRound[c][r];
            row << ((m >= 0 && m <= upToRound) ? QStringLiteral("✗") : QStringLiteral("·"));
        }
        st.rows << row;
    }
    return st;
}

}  // namespace

Result distinguish(const fsmdef::FsmDefinition &dfa, fsmderiv::Derivation *trace)
{
    Result result;
    if (!dfa.deterministic) {
        result.deterministic = false;
        if (trace) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Needs a DFA");
            st.detail = QStringLiteral(
                "The distinguishability table is defined for a **deterministic** machine. "
                "Run **Convert to DFA** first, then try again.");
            trace->push_back(st);
        }
        return result;
    }

    const Dfa g = build(dfa);
    const int n = g.states.size();

    // markRound[i][j] (i<j) = the round the pair was marked distinguishable, or -1.
    QList<QList<int>> markRound(n, QList<int>(n, -1));

    // Base case: a pair is distinguishable when exactly one side is accepting.
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (g.accept[i] != g.accept[j])
                markRound[i][j] = 0;

    // Refinement rounds: mark {i,j} when some symbol sends them to an already-marked
    // pair. Remember a witness (symbol + the pair it leads to) for the narration.
    struct Witness { int i, j, sym, ti, tj; };
    QList<Witness> firstWitness;   // one representative newly-marked pair per round
    int round = 0;
    bool changed = true;
    while (changed) {
        changed = false;
        ++round;
        Witness roundWitness{-1, -1, -1, -1, -1};
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                if (markRound[i][j] >= 0)
                    continue;
                for (int a = 0; a < g.symbols.size(); ++a) {
                    int ti = g.next[i][a], tj = g.next[j][a];
                    if (ti == tj)
                        continue;
                    const int x = qMin(ti, tj), y = qMax(ti, tj);
                    if (markRound[x][y] >= 0) {
                        markRound[i][j] = round;
                        changed = true;
                        if (roundWitness.i < 0)
                            roundWitness = Witness{i, j, a, ti, tj};
                        break;
                    }
                }
            }
        }
        if (changed)
            firstWitness << roundWitness;
    }
    result.rounds = firstWitness.size();
    result.classes = partition(g, markRound);

    if (!trace)
        return result;

    const bool bigTable = (g.hasTrap ? n - 1 : n) > kTableCap;

    // Step 1 — the base case (accepting vs rejecting), tinted as the first partition.
    {
        fsmderiv::Step st = bigTable ? fsmderiv::Step{} : tableStep(g, markRound, 0);
        st.title = QStringLiteral("Base case: accepting vs rejecting");
        st.detail = QStringLiteral(
            "Two states can be told apart immediately when one is **accepting** and the other "
            "is not — the empty word already separates them. Mark every such pair (**✗**); the "
            "rest (**·**) are *so far* indistinguishable.%1")
            .arg(g.hasTrap ? QStringLiteral("\n\nThe machine was **partial**, so a trap state "
                                             "**∅** (non-accepting) completes the missing moves.")
                           : QString());
        QStringList accepting, rejecting;
        const int declared = g.hasTrap ? n - 1 : n;
        for (int i = 0; i < declared; ++i)
            (g.accept[i] ? accepting : rejecting) << g.states[i];
        if (!accepting.isEmpty()) st.classes << accepting;
        if (!rejecting.isEmpty()) st.classes << rejecting;
        trace->push_back(st);
    }

    // One step per refinement round.
    for (int r = 0; r < firstWitness.size(); ++r) {
        const int roundNo = r + 1;
        const Witness w = firstWitness[r];
        fsmderiv::Step st = bigTable ? fsmderiv::Step{} : tableStep(g, markRound, roundNo);
        st.title = QStringLiteral("Round %1").arg(roundNo);
        st.detail = QStringLiteral(
            "Mark any still-open pair that some symbol sends to an **already-marked** pair. "
            "For example, on **%1** states **%2** and **%3** go to **%4** and **%5**, which are "
            "distinguishable — so **%2** and **%3** are too.")
            .arg(g.symbols.value(w.sym), g.states.value(w.i), g.states.value(w.j),
                 g.states.value(w.ti), g.states.value(w.tj));
        st.classes = partition(g, [&] {
            // Partition using only marks up to this round, so the classes refine
            // visibly step by step.
            QList<QList<int>> upto(n, QList<int>(n, -1));
            for (int i = 0; i < n; ++i)
                for (int j = i + 1; j < n; ++j)
                    if (markRound[i][j] >= 0 && markRound[i][j] <= roundNo)
                        upto[i][j] = markRound[i][j];
            return upto;
        }());
        trace->push_back(st);
    }

    // Final step — the surviving equivalence classes.
    {
        fsmderiv::Step st = bigTable ? fsmderiv::Step{} : tableStep(g, markRound, round);
        st.title = QStringLiteral("Equivalence classes");
        st.detail = QStringLiteral(
            "No more pairs can be marked. Every **·** pair is **indistinguishable**: no input "
            "ever tells them apart. Merging each such group gives **%1 class%2** — exactly the "
            "states **Minimize** collapses into one.")
            .arg(result.classes.size())
            .arg(result.classes.size() == 1 ? QString() : QStringLiteral("es"));
        st.classes = result.classes;
        trace->push_back(st);
    }

    return result;
}

}  // namespace fsmnerode
