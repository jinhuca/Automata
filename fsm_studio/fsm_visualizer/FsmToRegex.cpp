#include "FsmToRegex.h"

#include <QLatin1Char>
#include <QMap>
#include <QSet>

namespace fsmtoregex {
namespace {

const QString kEmpty = QStringLiteral("∅");  // empty language
const QString kEps = QStringLiteral("ε");    // empty string

// A regular expression as a rendered string plus the precedence of its top-level
// operator (1 = union, 2 = concatenation, 3 = atom / star), so the smart
// constructors can parenthesize only where needed.
struct Rx {
    QString s;
    int prec = 3;
};

Rx rxEmpty() { return {kEmpty, 3}; }
Rx rxEps() { return {kEps, 3}; }
Rx rxLit(const QString &sym) { return {sym, 3}; }

bool isEmpty(const Rx &r) { return r.s == kEmpty; }
bool isEps(const Rx &r) { return r.s == kEps; }

// Parenthesize `r` iff its operator binds looser than `minPrec` requires.
QString wrap(const Rx &r, int minPrec)
{
    return r.prec < minPrec ? QStringLiteral("(%1)").arg(r.s) : r.s;
}

Rx rxUnion(const Rx &a, const Rx &b)
{
    if (isEmpty(a)) return b;        // ∅ | R = R
    if (isEmpty(b)) return a;
    if (a.s == b.s) return a;        // R | R = R
    return {wrap(a, 1) + QLatin1Char('|') + wrap(b, 1), 1};
}
Rx rxConcat(const Rx &a, const Rx &b)
{
    if (isEmpty(a) || isEmpty(b)) return rxEmpty();  // ∅ R = R ∅ = ∅
    if (isEps(a)) return b;                           // ε R = R
    if (isEps(b)) return a;                           // R ε = R
    return {wrap(a, 2) + wrap(b, 2), 2};
}
Rx rxStar(const Rx &a)
{
    if (isEmpty(a) || isEps(a)) return rxEps();                  // ∅* = ε* = ε
    if (a.prec == 3 && a.s.endsWith(QLatin1Char('*'))) return a; // (R*)* = R*
    return {wrap(a, 3) + QLatin1Char('*'), 3};
}

// A name not already in `taken` (for the synthetic GNFA start / accept states).
QString uniqueName(QString base, const QSet<QString> &taken)
{
    while (taken.contains(base))
        base += QLatin1Char('\'');
    return base;
}

}  // namespace

QString toRegex(const fsmdef::FsmDefinition &fsm, fsmderiv::Derivation *trace)
{
    if (fsm.states.isEmpty() || fsm.initial.isEmpty() || !fsm.states.contains(fsm.initial))
        return QString();

    // Synthetic single start / single accept (GNFA normal form).
    QSet<QString> taken(fsm.states.cbegin(), fsm.states.cend());
    const QString S = uniqueName(QStringLiteral("«start»"), taken);
    taken.insert(S);
    const QString A = uniqueName(QStringLiteral("«accept»"), taken);

    // label[i][j] = Rx on edge i→j (absent ⇒ ∅).
    QMap<QString, QMap<QString, Rx>> label;
    auto get = [&](const QString &i, const QString &j) -> Rx {
        const auto ri = label.constFind(i);
        if (ri == label.constEnd()) return rxEmpty();
        const auto rj = ri.value().constFind(j);
        return rj == ri.value().constEnd() ? rxEmpty() : rj.value();
    };
    auto addEdge = [&](const QString &i, const QString &j, const Rx &r) {
        label[i][j] = rxUnion(get(i, j), r);
    };

    for (const fsmdef::Transition &t : fsm.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        addEdge(from, to, sym == fsmdef::kEpsilon ? rxEps() : rxLit(sym));
    }
    addEdge(S, fsm.initial, rxEps());
    for (const QString &acc : fsm.accept)
        addEdge(acc, A, rxEps());

    // Rip out each original state; S and A remain.
    QStringList current = QStringList{S} + fsm.states + QStringList{A};
    for (const QString &q : fsm.states) {
        const Rx loop = rxStar(get(q, q));
        QStringList others;
        for (const QString &x : current)
            if (x != q)
                others << x;
        // Reroute every i→q→j path through the self-loop, folding into i→j.
        for (const QString &i : others) {
            const Rx iq = get(i, q);
            if (isEmpty(iq))
                continue;
            for (const QString &j : others) {
                const Rx qj = get(q, j);
                if (isEmpty(qj))
                    continue;
                addEdge(i, j, rxConcat(rxConcat(iq, loop), qj));
            }
        }
        current.removeOne(q);

        if (trace) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Eliminate state %1").arg(q);
            st.detail = QStringLiteral(
                            "Remove **%1** and preserve every path through it: each route "
                            "*i → %1 → j* becomes `R(i,%1) · R(%1,%1)\\* · R(%1,j)`, merged "
                            "(with `|`) into the direct *i → j* label.").arg(q);
            if (!isEmpty(get(q, q)))
                st.detail += QStringLiteral("\n\nThe self-loop on **%1** contributes `%2`.")
                                 .arg(q, loop.s);
            st.classes.push_back(QStringList{q});
            trace->push_back(st);
        }
    }

    const QString result = get(S, A).s;

    if (trace) {
        fsmderiv::Step st;
        st.title = QStringLiteral("Resulting regular expression");
        st.detail = QStringLiteral("With every intermediate state gone, the single remaining "
                                   "edge is the answer:\n\n`%1`").arg(result);
        trace->push_back(st);
    }
    return result;
}

}  // namespace fsmtoregex
