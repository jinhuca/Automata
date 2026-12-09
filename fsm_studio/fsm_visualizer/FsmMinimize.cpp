#include "FsmMinimize.h"

#include <QHash>
#include <QLatin1Char>
#include <QMap>
#include <QQueue>
#include <QSet>

#include <algorithm>

namespace fsmminimize {
namespace {

// Internal name of the dead/trap class used to complete a partial DFA. Chosen to
// match FsmConvert's empty-set marker; it never reaches Σ or the output states.
const QString kTrap = QStringLiteral("∅");

// Deterministic transition table: from -> sym -> to (single target). A redefined
// (from, sym) keeps the last target; ε-moves are ignored. The caller restricts
// Minimize to DFAs, so this is lossless in practice.
QMap<QString, QMap<QString, QString>> indexDelta(const fsmdef::FsmDefinition &d)
{
    QMap<QString, QMap<QString, QString>> delta;
    for (const fsmdef::Transition &t : d.tr) {
        const QString sym = QString::fromStdString(t.sym);
        if (sym == fsmdef::kEpsilon)
            continue;  // not a DFA move
        delta[QString::fromStdString(t.from)][sym] = QString::fromStdString(t.to);
    }
    return delta;
}

// Canonical name for a class: its members minus the internal trap, sorted. A
// single member keeps its own name; several become "{a|b}". A class that is only
// the trap returns the trap marker itself (so it can be found and dropped).
QString classNameOf(const QStringList &members)
{
    QStringList m;
    for (const QString &s : members)
        if (s != kTrap)
            m << s;
    if (m.isEmpty())
        return kTrap;
    std::sort(m.begin(), m.end());
    if (m.size() == 1)
        return m.first();
    return QStringLiteral("{%1}").arg(m.join(QLatin1Char('|')));
}

// The working partition plus the completed transition table it was built over.
struct Partition {
    QStringList working;                           // reachable states (+ trap if added)
    QList<QStringList> classes;                    // final classes, members in working order
    QMap<QString, QMap<QString, QString>> delta;   // completed (total) δ over `working`
    QSet<QString> accepting;                       // accepting states within `working`
    bool addedTrap = false;
};

// Remove unreachable states, complete the DFA (adding a trap when partial), then
// refine {accepting, non-accepting} until stable. Records the derivation when
// `trace` is non-null.
Partition computePartition(const fsmdef::FsmDefinition &d, fsmderiv::Derivation *trace)
{
    Partition P;
    const QStringList &sigma = d.symbols;
    const QMap<QString, QMap<QString, QString>> delta = indexDelta(d);

    // --- reachable states (BFS from the initial state), kept in declared order ---
    QSet<QString> reachable;
    {
        QQueue<QString> q;
        q.enqueue(d.initial);
        reachable.insert(d.initial);
        while (!q.isEmpty()) {
            const QString s = q.dequeue();
            const auto it = delta.constFind(s);
            if (it == delta.constEnd())
                continue;
            for (const QString &to : it.value())
                if (!reachable.contains(to)) {
                    reachable.insert(to);
                    q.enqueue(to);
                }
        }
    }
    QStringList reachableList;
    for (const QString &s : d.states)
        if (reachable.contains(s))
            reachableList << s;

    if (trace) {
        QStringList unreachable;
        for (const QString &s : d.states)
            if (!reachable.contains(s))
                unreachable << s;
        fsmderiv::Step st;
        st.title = QStringLiteral("Remove unreachable states");
        st.detail = unreachable.isEmpty()
            ? QStringLiteral("Every state is reachable from the initial state **%1** — "
                             "nothing to drop.").arg(d.initial)
            : QStringLiteral("States not reachable from the initial state **%1** cannot "
                             "affect the language, so they are dropped first: **%2**.")
                  .arg(d.initial, unreachable.join(QStringLiteral(", ")));
        st.columns = QStringList{QStringLiteral("Reachable state")};
        for (const QString &s : reachableList)
            st.rows.push_back(QStringList{s});
        st.classes.push_back(reachableList);
        trace->push_back(st);
    }

    // --- complete to a total DFA; add a trap only where a move is missing ---
    QMap<QString, QMap<QString, QString>> cdelta;
    bool addedTrap = false;
    for (const QString &s : reachableList) {
        const auto &row = delta.value(s);
        for (const QString &sym : sigma) {
            if (row.contains(sym))
                cdelta[s][sym] = row.value(sym);
            else {
                cdelta[s][sym] = kTrap;
                addedTrap = true;
            }
        }
    }
    QStringList working = reachableList;
    if (addedTrap) {
        working << kTrap;
        for (const QString &sym : sigma)
            cdelta[kTrap][sym] = kTrap;
    }
    P.working = working;
    P.delta = cdelta;
    P.addedTrap = addedTrap;

    QSet<QString> accWorking;
    {
        const QSet<QString> acc(d.accept.cbegin(), d.accept.cend());
        for (const QString &s : working)
            if (acc.contains(s))
                accWorking << s;
    }
    P.accepting = accWorking;

    // --- initial partition: non-accepting (class 0) then accepting ---
    QHash<QString, int> cls;
    QList<QStringList> classes;
    {
        QStringList nons, accs;
        for (const QString &s : working)
            (accWorking.contains(s) ? accs : nons) << s;
        if (!nons.isEmpty()) {
            for (const QString &s : nons)
                cls[s] = classes.size();
            classes.push_back(nons);
        }
        if (!accs.isEmpty()) {
            for (const QString &s : accs)
                cls[s] = classes.size();
            classes.push_back(accs);
        }
    }

    if (trace) {
        fsmderiv::Step st;
        st.title = QStringLiteral("Initial partition: accepting vs non-accepting");
        st.detail = QStringLiteral("Two states can only be equivalent if they agree on "
                                   "acceptance, so start by splitting the states into the "
                                   "**accepting** set F and the rest.");
        if (addedTrap)
            st.detail += QStringLiteral("\n\nThe DFA is partial, so a dead **∅** trap state "
                                        "is added to make every move defined; it is removed "
                                        "again at the end.");
        st.columns = QStringList{QStringLiteral("State"), QStringLiteral("Class")};
        for (const QString &s : working)
            st.rows.push_back(QStringList{s, QString::number(cls.value(s))});
        st.classes = classes;
        trace->push_back(st);
    }

    // --- refinement: split any class whose members disagree on the class they
    //     reach on some symbol, until the partition is stable ---
    int round = 0;
    bool splitThisRound = true;
    while (splitThisRound) {
        ++round;
        QHash<QString, int> next;
        QList<QStringList> nextClasses;
        QMap<QString, int> sigToClass;  // signature -> index in nextClasses
        QList<QStringList> rows;
        for (const QString &s : working) {
            QStringList sigParts{QString::number(cls.value(s))};
            QStringList targetCols;
            for (const QString &sym : sigma) {
                const int tc = cls.value(cdelta.value(s).value(sym), -1);
                sigParts << QString::number(tc);
                targetCols << QString::number(tc);
            }
            const QString sig = sigParts.join(QLatin1Char(','));
            int idx;
            if (sigToClass.contains(sig)) {
                idx = sigToClass.value(sig);
                nextClasses[idx] << s;
            } else {
                idx = static_cast<int>(nextClasses.size());
                sigToClass.insert(sig, idx);
                nextClasses.push_back(QStringList{s});
            }
            next[s] = idx;
            if (trace) {
                QStringList row{s, QString::number(cls.value(s))};
                row += targetCols;
                row << QString::number(idx);
                rows.push_back(row);
            }
        }
        splitThisRound = nextClasses.size() != classes.size();
        cls = next;
        classes = nextClasses;

        if (trace) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Refinement round %1").arg(round);
            st.detail = splitThisRound
                ? QStringLiteral("Split any class whose states disagree on the class they "
                                 "reach on some symbol: two states stay together only if, "
                                 "for **every** symbol, they move into the same class.")
                : QStringLiteral("No class splits this round — the partition is stable, so "
                                 "refinement stops. Each class is now one state of the "
                                 "minimal DFA.");
            QStringList cols{QStringLiteral("State"), QStringLiteral("Class")};
            for (const QString &sym : sigma)
                cols << QStringLiteral("δ(·, %1)").arg(sym);
            cols << QStringLiteral("New class");
            st.columns = cols;
            st.rows = rows;
            st.classes = classes;
            trace->push_back(st);
        }
    }

    P.classes = classes;
    return P;
}

}  // namespace

fsmdef::FsmDefinition minimize(const fsmdef::FsmDefinition &dfa, fsmderiv::Derivation *trace)
{
    // Nothing to minimize without a valid initial state.
    if (dfa.states.isEmpty() || dfa.initial.isEmpty() || !dfa.states.contains(dfa.initial)) {
        fsmdef::FsmDefinition out = dfa;
        out.deterministic = true;
        return out;
    }

    const Partition P = computePartition(dfa, trace);

    // Name each class and map every original state to its class name.
    QHash<QString, QString> nameOfState;
    QList<QString> classNames;
    classNames.reserve(static_cast<int>(P.classes.size()));
    for (const QStringList &c : P.classes) {
        const QString nm = classNameOf(c);
        classNames.push_back(nm);
        for (const QString &s : c)
            nameOfState.insert(s, nm);
    }

    fsmdef::FsmDefinition out;
    out.symbols = dfa.symbols;
    out.deterministic = true;
    out.initial = nameOfState.value(dfa.initial);

    // Emit one state per class, skipping the pure-trap class (restores a partial
    // input's shape). The initial state's class is never the pure trap (its name
    // carries the real member), so the initial state always survives.
    QSet<QString> emitted;
    QSet<QString> acceptedOut;
    for (int i = 0; i < P.classes.size(); ++i) {
        const QString nm = classNames.at(i);
        if (nm == kTrap)
            continue;
        if (!emitted.contains(nm)) {
            out.states << nm;
            emitted.insert(nm);
        }
        bool isAcc = false;
        for (const QString &s : P.classes.at(i))
            if (P.accepting.contains(s)) {
                isAcc = true;
                break;
            }
        if (isAcc && !acceptedOut.contains(nm)) {
            out.accept << nm;
            acceptedOut.insert(nm);
        }
    }

    // One transition per (class, symbol); any class member is a valid
    // representative (all members agree on target classes). Edges into the pure
    // trap are dropped so a partial input stays partial.
    QSet<QString> seenEdge;
    for (int i = 0; i < P.classes.size(); ++i) {
        const QString from = classNames.at(i);
        if (from == kTrap)
            continue;
        const QString rep = P.classes.at(i).first();
        for (const QString &sym : dfa.symbols) {
            const QString target = nameOfState.value(P.delta.value(rep).value(sym));
            if (target == kTrap)
                continue;
            const QString key = from + QLatin1Char('\x1f') + sym;
            if (seenEdge.contains(key))
                continue;  // defensive: one edge per (class, symbol)
            seenEdge.insert(key);
            out.tr.push_back(
                fsmdef::Transition{from.toStdString(), sym.toStdString(), target.toStdString()});
            QVariantMap m;
            m[QStringLiteral("from")] = from;
            m[QStringLiteral("symbol")] = sym;
            m[QStringLiteral("to")] = target;
            out.transitions.push_back(m);
        }
    }

    return out;
}

bool isMinimal(const fsmdef::FsmDefinition &dfa)
{
    if (dfa.states.isEmpty())
        return true;
    // Minimal iff minimization neither drops (unreachable) nor merges any state.
    return minimize(dfa).states.size() == dfa.states.size();
}

}  // namespace fsmminimize
