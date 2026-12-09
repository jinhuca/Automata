#include "FsmConvert.h"

#include <QHash>
#include <QMap>
#include <QQueue>
#include <QSet>
#include <QVariantMap>

#include <set>

namespace fsmconvert {
namespace {

using StateSet = std::set<QString>; // ordered, so the name is canonical

// "{q0|q1}" (sorted members) or "∅" for the empty set. Members are joined with
// '|' rather than ', ' so the subset name carries no comma — it then survives the
// comma-separated form fields when the result is loaded back into the editor.
QString nameOf(const StateSet &s)
{
    if (s.empty())
        return QStringLiteral("∅");
    QStringList parts;
    for (const QString &q : s)
        parts << q;
    return QStringLiteral("{%1}").arg(parts.join(QLatin1Char('|')));
}

// The set reachable from `seed` by zero or more ε-moves (includes `seed`).
StateSet epsilonClosure(const StateSet &seed, const QMap<QString, QSet<QString>> &eps)
{
    StateSet closure = seed;
    QList<QString> work(seed.cbegin(), seed.cend());
    while (!work.isEmpty()) {
        const QString st = work.takeLast();
        const auto it = eps.constFind(st);
        if (it == eps.constEnd())
            continue;
        for (const QString &to : it.value())
            if (closure.insert(to).second)
                work.push_back(to);
    }
    return closure;
}

// Members of a subset as a plain, sorted list (the std::set is already ordered).
QStringList membersOf(const StateSet &s)
{
    QStringList out;
    for (const QString &q : s)
        out << q;
    return out;
}

} // namespace

fsmdef::FsmDefinition toDfa(const fsmdef::FsmDefinition &nfa, fsmderiv::Derivation *trace)
{
    // Index the NFA relation: symbol moves and ε-moves.
    QMap<QString, QMap<QString, QSet<QString>>> delta; // from -> sym -> {to}
    QMap<QString, QSet<QString>> eps;                  // from -> {to}
    for (const fsmdef::Transition &t : nfa.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (sym == fsmdef::kEpsilon)
            eps[from].insert(to);
        else
            delta[from][sym].insert(to);
    }

    const QStringList &sigma = nfa.symbols; // ε is never in Σ
    const QSet<QString> accepting(nfa.accept.cbegin(), nfa.accept.cend());

    fsmdef::FsmDefinition dfa;
    dfa.symbols = sigma;
    dfa.deterministic = true;

    // Start subset = ε-closure of {s0}.
    StateSet start = epsilonClosure({nfa.initial}, eps);
    dfa.initial = nameOf(start);

    QMap<QString, StateSet> byName{{nameOf(start), start}}; // discovered subsets
    QQueue<StateSet> work;
    work.enqueue(start);

    auto markState = [&](const StateSet &s) {
        const QString name = nameOf(s);
        if (!dfa.states.contains(name)) {
            dfa.states << name;
            // Accepting iff any member is an NFA accepting state.
            for (const QString &q : s) {
                if (accepting.contains(q)) {
                    dfa.accept << name;
                    break;
                }
            }
        }
    };
    markState(start);

    if (trace) {
        fsmderiv::Step st;
        st.title = QStringLiteral("Start subset");
        st.detail = QStringLiteral("The DFA's start state is the **ε-closure** of the NFA's "
                                   "initial state — every state reachable from **%1** on "
                                   "ε-moves alone: **%2**.")
                        .arg(nfa.initial, nameOf(start));
        st.classes.push_back(membersOf(start));
        trace->push_back(st);
    }

    while (!work.isEmpty()) {
        const StateSet cur = work.dequeue();
        const QString curName = nameOf(cur);
        QList<QStringList> stepRows;
        for (const QString &sym : sigma) {
            StateSet moved;
            for (const QString &q : cur) {
                const auto fi = delta.constFind(q);
                if (fi == delta.constEnd())
                    continue;
                const auto si = fi.value().constFind(sym);
                if (si == fi.value().constEnd())
                    continue;
                for (const QString &to : si.value())
                    moved.insert(to);
            }
            const StateSet target = epsilonClosure(moved, eps);
            const QString targetName = nameOf(target);
            if (!byName.contains(targetName)) {
                byName.insert(targetName, target);
                markState(target);
                work.enqueue(target);
            }

            fsmdef::Transition tr{curName.toStdString(),
                                  sym.toStdString(),
                                  targetName.toStdString()};
            dfa.tr.push_back(tr);
            QVariantMap m;
            m["from"] = curName;
            m["symbol"] = sym;
            m["to"] = targetName;
            dfa.transitions.push_back(m);
            if (trace)
                stepRows.push_back(QStringList{sym, targetName});
        }
        if (trace) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Subset %1").arg(curName);
            st.detail = QStringLiteral("From subset **%1**, each symbol leads to the ε-closure "
                                       "of everywhere its members can go. A new subset becomes a "
                                       "new DFA state.")
                            .arg(curName);
            st.columns = QStringList{QStringLiteral("Symbol"), QStringLiteral("Next subset")};
            st.rows = stepRows;
            st.classes.push_back(membersOf(cur));
            trace->push_back(st);
        }
    }

    return dfa;
}

} // namespace fsmconvert
