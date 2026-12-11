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

fsmdef::FsmDefinition removeEpsilon(const fsmdef::FsmDefinition &enfa, fsmderiv::Derivation *trace)
{
    // Index symbol moves and ε-moves (same split as toDfa).
    QMap<QString, QMap<QString, QSet<QString>>> delta; // from -> sym -> {to}
    QMap<QString, QSet<QString>> eps;                  // from -> {to}
    for (const fsmdef::Transition &t : enfa.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (sym == fsmdef::kEpsilon)
            eps[from].insert(to);
        else
            delta[from][sym].insert(to);
    }

    const QStringList &sigma = enfa.symbols; // ε is never in Σ
    const QSet<QString> accepting(enfa.accept.cbegin(), enfa.accept.cend());

    fsmdef::FsmDefinition out;
    out.states = enfa.states;          // keep every state (so dropped ε-moves are visible)
    out.symbols = sigma;
    out.initial = enfa.initial;
    out.entry = enfa.entry;            // states map 1:1, so actions carry over
    out.exit = enfa.exit;
    out.entryActions = enfa.entryActions;
    out.exitActions = enfa.exitActions;
    out.deterministic = false;         // generally an NFA; the studio relabels on build

    // ε-closure of each state, computed once.
    QMap<QString, StateSet> clo;
    for (const QString &q : enfa.states)
        clo.insert(q, epsilonClosure({q}, eps));

    // q is accepting iff its ε-closure reaches an original accepting state.
    for (const QString &q : enfa.states) {
        const StateSet &E = clo.value(q);
        for (const QString &r : E)
            if (accepting.contains(r)) { out.accept << q; break; }
    }

    auto addTr = [&](const QString &from, const QString &sym, const QString &to) {
        out.tr.push_back(fsmdef::Transition{from.toStdString(), sym.toStdString(), to.toStdString()});
        QVariantMap m;
        m["from"] = from;
        m["symbol"] = sym;
        m["to"] = to;
        out.transitions.push_back(m);
    };

    for (const QString &q : enfa.states) {
        const StateSet &E = clo.value(q);
        QList<QStringList> stepRows;
        for (const QString &sym : sigma) {
            // moved = everywhere the ε-closure of q can go on `sym`.
            StateSet moved;
            for (const QString &p : E) {
                const auto fi = delta.constFind(p);
                if (fi == delta.constEnd())
                    continue;
                const auto si = fi.value().constFind(sym);
                if (si == fi.value().constEnd())
                    continue;
                for (const QString &to : si.value())
                    moved.insert(to);
            }
            const StateSet target = epsilonClosure(moved, eps); // then ε-close again
            for (const QString &t : target) {
                addTr(q, sym, t);
                if (trace)
                    stepRows.push_back(QStringList{sym, t});
            }
        }
        if (trace) {
            fsmderiv::Step st;
            st.title = QStringLiteral("State %1").arg(q);
            st.detail = QStringLiteral("ε-closure(**%1**) = **%2**. Each ε-free move takes the "
                                       "ε-closure of everywhere those states go on a symbol; "
                                       "**%1** is accepting iff its ε-closure holds an accepting state.")
                            .arg(q, nameOf(E));
            st.columns = QStringList{QStringLiteral("Symbol"), QStringLiteral("Target state")};
            st.rows = stepRows;
            st.classes.push_back(membersOf(E));
            trace->push_back(st);
        }
    }

    return out;
}

fsmdef::FsmDefinition completeDfa(const fsmdef::FsmDefinition &dfa, fsmderiv::Derivation *trace)
{
    const QString kTrap = QStringLiteral("∅");

    // Which symbols already have a move out of each state.
    QMap<QString, QSet<QString>> have;
    for (const fsmdef::Transition &t : dfa.tr)
        have[QString::fromStdString(t.from)].insert(QString::fromStdString(t.sym));

    // Copy all fields (states / tr / transitions / accept / initial / actions /
    // deterministic); we only append missing moves below.
    fsmdef::FsmDefinition out = dfa;

    auto addTr = [&](const QString &from, const QString &sym, const QString &to) {
        out.tr.push_back(fsmdef::Transition{from.toStdString(), sym.toStdString(), to.toStdString()});
        QVariantMap m;
        m["from"] = from;
        m["symbol"] = sym;
        m["to"] = to;
        out.transitions.push_back(m);
    };

    // Collect every (state, symbol) with no outgoing move (over the real alphabet).
    QList<QStringList> missingRows;
    for (const QString &s : dfa.states) {
        const QSet<QString> h = have.value(s);
        for (const QString &sym : dfa.symbols) {
            if (sym == fsmdef::kEpsilon)
                continue;
            if (!h.contains(sym))
                missingRows.push_back(QStringList{s, sym});
        }
    }

    if (missingRows.isEmpty()) {
        if (trace) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Already total");
            st.detail = QStringLiteral("Every (state, symbol) already has a move — the DFA is "
                                       "**total**, so no trap state is needed.");
            trace->push_back(st);
        }
        return out;  // no-op
    }

    // Add the non-accepting dead state and route the missing moves to it; the trap
    // self-loops on every symbol so it is total too.
    if (!out.states.contains(kTrap))
        out.states << kTrap;
    for (const QStringList &row : missingRows)
        addTr(row.at(0), row.at(1), kTrap);
    for (const QString &sym : dfa.symbols)
        if (sym != fsmdef::kEpsilon)
            addTr(kTrap, sym, kTrap);
    // deterministic is unchanged: still ≤1 move per (state, symbol) and no ε-moves.

    if (trace) {
        fsmderiv::Step st;
        st.title = QStringLiteral("Add the dead state ∅");
        st.detail = QStringLiteral("A **partial** DFA has no move for some (state, symbol) pairs. "
                                   "Completing it adds a non-accepting **dead state ∅** and routes "
                                   "every missing move there (∅ self-loops on every symbol), giving "
                                   "a **total** DFA for the same language.");
        st.columns = QStringList{QStringLiteral("State"), QStringLiteral("Missing symbol → ∅")};
        st.rows = missingRows;
        trace->push_back(st);
    }
    return out;
}

} // namespace fsmconvert
