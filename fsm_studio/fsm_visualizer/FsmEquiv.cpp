#include "FsmEquiv.h"

#include <QLatin1Char>
#include <QMap>
#include <QQueue>
#include <QSet>

namespace fsmequiv {
namespace {

// Cap on explored product subsets, so a pair of adversarial NFAs can't blow up.
constexpr int kCap = 50000;

struct Graph {
    QMap<QString, QMap<QString, QSet<QString>>> delta;  // from -> sym -> {to}
    QMap<QString, QSet<QString>> eps;                   // from -> {to}
};

Graph index(const fsmdef::FsmDefinition &d)
{
    Graph g;
    for (const fsmdef::Transition &t : d.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (sym == fsmdef::kEpsilon)
            g.eps[from].insert(to);
        else
            g.delta[from][sym].insert(to);
    }
    return g;
}

QSet<QString> epsClose(QSet<QString> set, const QMap<QString, QSet<QString>> &eps)
{
    QList<QString> work(set.cbegin(), set.cend());
    while (!work.isEmpty()) {
        const QString s = work.takeLast();
        const auto it = eps.constFind(s);
        if (it == eps.constEnd())
            continue;
        for (const QString &t : it.value())
            if (!set.contains(t)) { set.insert(t); work.push_back(t); }
    }
    return set;
}

QSet<QString> step(const QSet<QString> &set, const QString &sym, const Graph &g)
{
    QSet<QString> next;
    for (const QString &s : set)
        for (const QString &t : g.delta.value(s).value(sym))
            next.insert(t);
    return epsClose(next, g.eps);
}

QSet<QString> startSet(const fsmdef::FsmDefinition &d, const Graph &g)
{
    if (d.initial.isEmpty() || !d.states.contains(d.initial))
        return {};  // no valid start ⇒ empty language
    return epsClose({d.initial}, g.eps);
}

QString canon(const QSet<QString> &s)
{
    QStringList m(s.cbegin(), s.cend());
    m.sort();
    return m.join(QLatin1Char('|'));
}

bool acc(const QSet<QString> &set, const QSet<QString> &accept)
{
    for (const QString &s : set)
        if (accept.contains(s))
            return true;
    return false;
}

struct Node {
    QSet<QString> a;
    QSet<QString> b;
    QStringList word;
};

}  // namespace

Result equivalent(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b)
{
    Result r;
    const Graph ga = index(a), gb = index(b);
    const QSet<QString> accA(a.accept.cbegin(), a.accept.cend());
    const QSet<QString> accB(b.accept.cbegin(), b.accept.cend());

    // Union alphabet, a's order first then b's extras.
    QStringList sigma = a.symbols;
    QSet<QString> seen(a.symbols.cbegin(), a.symbols.cend());
    for (const QString &s : b.symbols)
        if (!seen.contains(s)) { seen.insert(s); sigma << s; }

    const QSet<QString> sa = startSet(a, ga);
    const QSet<QString> sb = startSet(b, gb);

    auto key = [](const QSet<QString> &x, const QSet<QString> &y) {
        return canon(x) + QLatin1Char('#') + canon(y);
    };

    // The empty word itself may already distinguish them.
    if (acc(sa, accA) != acc(sb, accB)) {
        r.known = true;
        r.equal = false;
        r.acceptedByA = acc(sa, accA);
        return r;
    }

    QSet<QString> visited{key(sa, sb)};
    QQueue<Node> q;
    q.enqueue({sa, sb, {}});
    while (!q.isEmpty()) {
        if (visited.size() > kCap)
            return r;  // undecided: known stays false
        const Node n = q.dequeue();
        for (const QString &sym : sigma) {
            const QSet<QString> na = step(n.a, sym, ga);
            const QSet<QString> nb = step(n.b, sym, gb);
            if (acc(na, accA) != acc(nb, accB)) {
                r.known = true;
                r.equal = false;
                r.counterexample = n.word;
                r.counterexample << sym;
                r.acceptedByA = acc(na, accA);
                return r;
            }
            const QString k = key(na, nb);
            if (!visited.contains(k)) {
                visited.insert(k);
                QStringList nw = n.word;
                nw << sym;
                q.enqueue({na, nb, nw});
            }
        }
    }
    r.known = true;
    r.equal = true;
    return r;
}

}  // namespace fsmequiv
