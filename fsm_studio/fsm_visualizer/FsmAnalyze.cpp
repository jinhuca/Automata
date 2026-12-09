#include "FsmAnalyze.h"

#include <QHash>
#include <QMap>
#include <QQueue>
#include <QSet>

#include <deque>
#include <limits>

#include "FsmMinimize.h"

namespace fsmanalyze {
namespace {

// Caps for the subset search behind universality / shortest-rejected, so an
// adversarial NFA can't blow up (2ⁿ subsets). When exceeded the question is left
// "unknown" rather than wrong.
constexpr int kSubsetCap = 20000;
constexpr int kLenCap = 256;

struct Graph {
    QMap<QString, QMap<QString, QSet<QString>>> delta;  // from -> sym -> {to}
    QMap<QString, QSet<QString>> eps;                   // from -> {to} (ε-moves)
    QMap<QString, QSet<QString>> adj;                   // from -> {to} (any edge)
    QMap<QString, QSet<QString>> rev;                   // to   -> {from} (any edge, reversed)
    QList<QPair<QString, QString>> symEdges;            // (from, to) carrying a real symbol
};

Graph index(const fsmdef::FsmDefinition &d)
{
    Graph g;
    for (const fsmdef::Transition &t : d.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (sym == fsmdef::kEpsilon) {
            g.eps[from].insert(to);
        } else {
            g.delta[from][sym].insert(to);
            g.symEdges.push_back({from, to});
        }
        g.adj[from].insert(to);
        g.rev[to].insert(from);
    }
    return g;
}

QSet<QString> bfs(const QSet<QString> &seeds, const QMap<QString, QSet<QString>> &adj)
{
    QSet<QString> seen = seeds;
    QQueue<QString> q;
    for (const QString &s : seeds)
        q.enqueue(s);
    while (!q.isEmpty()) {
        const QString u = q.dequeue();
        const auto it = adj.constFind(u);
        if (it == adj.constEnd())
            continue;
        for (const QString &v : it.value())
            if (!seen.contains(v)) { seen.insert(v); q.enqueue(v); }
    }
    return seen;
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

bool anyIn(const QSet<QString> &set, const QSet<QString> &accept)
{
    for (const QString &s : set)
        if (accept.contains(s))
            return true;
    return false;
}

// Shortest word in L via 0-1 BFS on the NFA (ε edges cost 0, symbol edges cost 1).
bool shortestAccepted(const fsmdef::FsmDefinition &d, const Graph &g,
                      const QSet<QString> &accept, QStringList &out)
{
    QHash<QString, int> dist;
    QHash<QString, QPair<QString, QString>> prev;  // state -> (from, symbol; "" symbol = ε)
    for (const QString &s : d.states)
        dist[s] = std::numeric_limits<int>::max();
    std::deque<QString> dq;
    dist[d.initial] = 0;
    dq.push_back(d.initial);
    while (!dq.empty()) {
        const QString u = dq.front();
        dq.pop_front();
        const int du = dist.value(u);
        // ε edges (cost 0, front)
        for (const QString &v : g.eps.value(u))
            if (du < dist.value(v)) { dist[v] = du; prev[v] = {u, QString()}; dq.push_front(v); }
        // symbol edges (cost 1, back)
        const auto di = g.delta.constFind(u);
        if (di != g.delta.constEnd())
            for (auto si = di.value().cbegin(); si != di.value().cend(); ++si)
                for (const QString &v : si.value())
                    if (du + 1 < dist.value(v)) {
                        dist[v] = du + 1; prev[v] = {u, si.key()}; dq.push_back(v);
                    }
    }
    // nearest accepting state
    QString best;
    int bestDist = std::numeric_limits<int>::max();
    for (const QString &a : accept)
        if (dist.value(a, std::numeric_limits<int>::max()) < bestDist) {
            bestDist = dist.value(a); best = a;
        }
    if (best.isEmpty() && (accept.isEmpty() || bestDist == std::numeric_limits<int>::max()))
        return false;
    // reconstruct (collect symbols, skip ε)
    QStringList rev;
    QString cur = best;
    while (cur != d.initial && prev.contains(cur)) {
        const auto p = prev.value(cur);
        if (!p.second.isEmpty())
            rev.prepend(p.second);
        cur = p.first;
    }
    out = rev;
    return true;
}

// Universality + a shortest rejected word via on-the-fly subset construction.
void analyzeRejection(const fsmdef::FsmDefinition &d, const Graph &g, const QSet<QString> &accept,
                      Analysis &a)
{
    auto canon = [](const QSet<QString> &s) {
        QStringList m(s.cbegin(), s.cend());
        m.sort();
        return m.join(QLatin1Char('|'));
    };
    const QSet<QString> start = epsClose({d.initial}, g.eps);
    if (!anyIn(start, accept)) {  // ε itself is rejected
        a.hasShortestRejected = true;
        a.shortestRejected = {};
        a.universalKnown = true;
        a.universal = false;
        return;
    }
    QSet<QString> visited{canon(start)};
    QQueue<QPair<QSet<QString>, QStringList>> q;
    q.enqueue({start, {}});
    while (!q.isEmpty()) {
        if (visited.size() > kSubsetCap)
            return;  // give up: universalKnown stays false
        const auto [set, word] = q.dequeue();
        if (word.size() > kLenCap)
            return;
        for (const QString &sym : d.symbols) {
            QSet<QString> moved;
            for (const QString &s : set)
                for (const QString &t : g.delta.value(s).value(sym))
                    moved.insert(t);
            const QSet<QString> next = epsClose(moved, g.eps);
            if (!anyIn(next, accept)) {
                a.hasShortestRejected = true;
                a.shortestRejected = word;
                a.shortestRejected << sym;
                a.universalKnown = true;
                a.universal = false;
                return;
            }
            const QString c = canon(next);
            if (!visited.contains(c)) {
                visited.insert(c);
                QStringList nw = word;
                nw << sym;
                q.enqueue({next, nw});
            }
        }
    }
    // Explored every reachable subset within the cap; none rejects ⇒ universal.
    a.universalKnown = true;
    a.universal = true;
}

}  // namespace

Analysis analyze(const fsmdef::FsmDefinition &d)
{
    Analysis a;
    a.deterministic = d.deterministic;
    a.stateCount = d.states.size();
    a.symbolCount = d.symbols.size();
    a.transitionCount = static_cast<int>(d.tr.size());
    a.acceptCount = d.accept.size();

    if (d.states.isEmpty() || d.initial.isEmpty() || !d.states.contains(d.initial)) {
        a.empty = true;
        a.finite = true;
        a.universalKnown = true;
        a.universal = false;
        a.hasShortestRejected = true;  // ε is rejected
        return a;
    }

    const Graph g = index(d);
    const QSet<QString> accept(d.accept.cbegin(), d.accept.cend());

    const QSet<QString> reachable = bfs({d.initial}, g.adj);
    a.reachableCount = reachable.size();
    a.empty = !anyIn(reachable, accept);

    // Live states: reachable from the start AND able to reach an accepting state.
    QSet<QString> acceptSeeds;
    for (const QString &s : d.states)
        if (accept.contains(s))
            acceptSeeds.insert(s);
    const QSet<QString> coReach = bfs(acceptSeeds, g.rev);
    QSet<QString> live = reachable;
    live.intersect(coReach);

    if (a.empty) {
        a.finite = true;
    } else {
        // Infinite ⇔ some symbol edge (u→v) with u,v live lies on a cycle, i.e. v
        // can reach u within the live sub-graph.
        QHash<QString, QSet<QString>> liveReach;  // memoised forward reach within live
        auto reachWithinLive = [&](const QString &from) -> const QSet<QString> & {
            auto it = liveReach.find(from);
            if (it != liveReach.end())
                return it.value();
            QSet<QString> seen{from};
            QQueue<QString> q;
            q.enqueue(from);
            while (!q.isEmpty()) {
                const QString u = q.dequeue();
                for (const QString &v : g.adj.value(u))
                    if (live.contains(v) && !seen.contains(v)) { seen.insert(v); q.enqueue(v); }
            }
            return liveReach.insert(from, seen).value();
        };
        bool infinite = false;
        for (const auto &e : g.symEdges) {
            if (!live.contains(e.first) || !live.contains(e.second))
                continue;
            if (reachWithinLive(e.second).contains(e.first)) { infinite = true; break; }
        }
        a.finite = !infinite;
    }

    a.hasShortestAccepted = shortestAccepted(d, g, accept, a.shortestAccepted);

    if (a.deterministic) {
        a.total = true;
        for (const QString &s : d.states) {
            for (const QString &sym : d.symbols)
                if (g.delta.value(s).value(sym).isEmpty()) { a.total = false; break; }
            if (!a.total)
                break;
        }
        a.minimal = fsmminimize::isMinimal(d);
    }

    analyzeRejection(d, g, accept, a);
    return a;
}

Enumeration enumerate(const fsmdef::FsmDefinition &d, int maxCount, int maxLen)
{
    Enumeration e;
    if (maxCount <= 0)
        return e;

    constexpr int kNodeCap = 200000;  // bound the input-tree walk

    const Graph g = index(d);
    const QSet<QString> accept(d.accept.cbegin(), d.accept.cend());
    const bool validStart = !d.initial.isEmpty() && d.states.contains(d.initial);

    struct Node {
        QStringList word;
        QSet<QString> set;
    };
    QQueue<Node> q;
    q.enqueue({{}, validStart ? epsClose({d.initial}, g.eps) : QSet<QString>()});

    int examined = 0;
    while (!q.isEmpty()) {
        if (examined++ > kNodeCap) {
            e.boundHit = true;
            break;
        }
        const Node n = q.dequeue();
        const bool acc = anyIn(n.set, accept);
        if (acc) {
            if (e.accepted.size() < maxCount)
                e.accepted << n.word;
            else
                e.moreAccepted = true;
        } else {
            if (e.rejected.size() < maxCount)
                e.rejected << n.word;
            else
                e.moreRejected = true;
        }

        // Stop growing once both lists are full — keep draining what is already
        // queued so the "more…" flags stay accurate, but add no new branches.
        const bool bothFull = e.accepted.size() >= maxCount && e.rejected.size() >= maxCount;
        if (bothFull)
            continue;
        if (n.word.size() >= maxLen) {
            if (!n.set.isEmpty())
                e.boundHit = true;  // a live word reached the length cap ⇒ longer ones exist
            continue;
        }
        // A dead configuration can never accept and its children stay dead, so it is
        // recorded (above) but not expanded.
        if (n.set.isEmpty())
            continue;
        for (const QString &sym : d.symbols) {
            QSet<QString> next;
            for (const QString &s : n.set)
                for (const QString &t : g.delta.value(s).value(sym))
                    next.insert(t);
            next = epsClose(next, g.eps);
            Node child{n.word, next};
            child.word << sym;
            q.enqueue(child);
        }
    }
    return e;
}

bool accepts(const fsmdef::FsmDefinition &d, const QStringList &word)
{
    if (d.initial.isEmpty() || !d.states.contains(d.initial))
        return false;
    const Graph g = index(d);
    QSet<QString> cur = epsClose({d.initial}, g.eps);
    for (const QString &sym : word) {
        QSet<QString> next;
        for (const QString &s : cur)
            for (const QString &t : g.delta.value(s).value(sym))
                next.insert(t);
        cur = epsClose(next, g.eps);
    }
    const QSet<QString> accept(d.accept.cbegin(), d.accept.cend());
    return anyIn(cur, accept);
}

}  // namespace fsmanalyze
