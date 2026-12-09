#include "FsmPump.h"

#include <QHash>
#include <QMap>
#include <QQueue>
#include <QSet>

#include "FsmAnalyze.h"
#include "FsmConvert.h"

namespace fsmpump {
namespace {

// Deterministic adjacency: from -> list of (symbol, to). Built from a subset-DFA
// (fsmconvert::toDfa), which is complete over its alphabet.
using Adj = QMap<QString, QList<QPair<QString, QString>>>;

Adj indexDfa(const fsmdef::FsmDefinition &d)
{
    Adj adj;
    for (const fsmdef::Transition &t : d.tr)
        adj[QString::fromStdString(t.from)]
            << qMakePair(QString::fromStdString(t.sym), QString::fromStdString(t.to));
    return adj;
}

// States reachable from `start` over `adj` (only through states in `allowed`, when
// `allowed` is non-empty — otherwise over all states).
QSet<QString> reachFrom(const QString &start, const Adj &adj, const QSet<QString> &allowed)
{
    QSet<QString> seen;
    if (start.isEmpty())
        return seen;
    seen.insert(start);
    QQueue<QString> q;
    q.enqueue(start);
    while (!q.isEmpty()) {
        const QString u = q.dequeue();
        for (const auto &e : adj.value(u)) {
            const QString &v = e.second;
            if (!allowed.isEmpty() && !allowed.contains(v))
                continue;
            if (!seen.contains(v)) {
                seen.insert(v);
                q.enqueue(v);
            }
        }
    }
    return seen;
}

// Shortest symbol-path from `start` to `target` staying within `allowed`, using at
// least `minEdges` edges (so a cycle start==target is found with minEdges=1).
// Returns false when no such path exists.
bool shortestPath(const QString &start, const QString &target, const Adj &adj,
                  const QSet<QString> &allowed, int minEdges, QStringList &out)
{
    if (minEdges <= 0 && start == target) {
        out = {};
        return true;
    }
    QHash<QString, QStringList> pathTo;
    QSet<QString> seen{start};
    QQueue<QString> q;
    q.enqueue(start);
    pathTo.insert(start, {});
    while (!q.isEmpty()) {
        const QString u = q.dequeue();
        const QStringList base = pathTo.value(u);
        for (const auto &e : adj.value(u)) {
            const QString &sym = e.first;
            const QString &v = e.second;
            if (!allowed.isEmpty() && !allowed.contains(v))
                continue;
            QStringList cand = base;
            cand << sym;
            if (v == target) {         // reaching target via an edge satisfies minEdges≥1
                out = cand;
                return true;
            }
            if (!seen.contains(v)) {
                seen.insert(v);
                pathTo.insert(v, cand);
                q.enqueue(v);
            }
        }
    }
    return false;
}

}  // namespace

Result analyse(const fsmdef::FsmDefinition &fsm, int sampleUpTo)
{
    Result r;

    // Determinise so the pigeonhole argument has a single run to follow. toDfa is
    // complete (a missing move lands in the "∅" trap, which never reaches accept).
    const fsmdef::FsmDefinition d = fsmconvert::toDfa(fsm);
    if (d.initial.isEmpty() || !d.states.contains(d.initial)) {
        r.note = QStringLiteral("The machine has no valid start state, so its language is empty — "
                                "there is nothing to pump.");
        return r;
    }

    const Adj adj = indexDfa(d);
    const QSet<QString> accept(d.accept.cbegin(), d.accept.cend());

    // Reachable states give the pumping length p = |Q|.
    const QSet<QString> reachable = reachFrom(d.initial, adj, {});
    r.pumpingLength = reachable.size();

    // Co-reachable: states that can still reach an accepting state. Build a reverse
    // adjacency restricted to reachable states.
    Adj radj;
    for (const QString &u : reachable)
        for (const auto &e : adj.value(u))
            if (reachable.contains(e.second))
                radj[e.second] << qMakePair(e.first, u);
    QSet<QString> coReach;
    {
        QQueue<QString> q;
        for (const QString &a : accept)
            if (reachable.contains(a) && !coReach.contains(a)) {
                coReach.insert(a);
                q.enqueue(a);
            }
        while (!q.isEmpty()) {
            const QString u = q.dequeue();
            for (const auto &e : radj.value(u))
                if (!coReach.contains(e.second)) {
                    coReach.insert(e.second);
                    q.enqueue(e.second);
                }
        }
    }

    // Live = reachable from start AND able to reach an accept.
    QSet<QString> live = reachable;
    live.intersect(coReach);

    if (!live.contains(d.initial) || live.isEmpty()) {
        r.note = QStringLiteral("L(M) is empty — no accepting state is reachable, so there is no "
                                "word to pump. The pumping lemma only constrains words that are in "
                                "the language.");
        return r;
    }

    // Find a loop on a live state: a live state s on a cycle (within live states)
    // that lies on an accepting path. Scan live states for one with a cycle back.
    QString loopState;
    QStringList y;
    for (const QString &s : d.states) {   // declared order for a stable, readable pick
        if (!live.contains(s))
            continue;
        if (shortestPath(s, s, adj, live, /*minEdges=*/1, y)) {
            loopState = s;
            break;
        }
    }

    if (loopState.isEmpty()) {
        r.note = QStringLiteral("L(M) is finite: no accepting run repeats a state, so every "
                                "accepted word is shorter than the pumping length p = %1. The "
                                "pumping lemma imposes no condition here — it only speaks about "
                                "words of length ≥ p.").arg(r.pumpingLength);
        return r;
    }

    // Concrete pumpable word: x reaches the loop state, then the loop, then z to an
    // accept. Repeat the loop until the whole word is at least p long, so the
    // pigeonhole step below is guaranteed a repeat.
    QStringList xPath, zPath;
    shortestPath(d.initial, loopState, adj, {}, 0, xPath);
    QString zEnd;
    int bestZ = -1;
    for (const QString &a : accept) {
        QStringList cand;
        if (reachable.contains(a) && shortestPath(loopState, a, adj, {}, 0, cand))
            if (bestZ < 0 || cand.size() < bestZ) {
                bestZ = cand.size();
                zPath = cand;
                zEnd = a;
            }
    }

    QStringList w = xPath;
    int guard = 0;
    while (w.size() + zPath.size() < r.pumpingLength && guard++ < r.pumpingLength + 2)
        w += y;
    w += y;                 // ensure at least one loop traversal is present
    w += zPath;

    // Follow w through the DFA and record the state after each prefix.
    QStringList visited;
    {
        QString cur = d.initial;
        visited << cur;
        for (const QString &sym : w) {
            QString nxt;
            for (const auto &e : adj.value(cur))
                if (e.first == sym) {
                    nxt = e.second;
                    break;
                }
            cur = nxt;
            visited << cur;
        }
    }

    // Pigeonhole: within the first p+1 visited states, two must coincide. The first
    // such repeat gives x = w[0,j), y = w[j,k), z = w[k,·) with |xy| = k ≤ p.
    int j = -1, k = -1;
    const int limit = qMin(visited.size(), r.pumpingLength + 1);
    QHash<QString, int> firstAt;
    for (int idx = 0; idx < limit; ++idx) {
        const QString &st = visited.at(idx);
        if (firstAt.contains(st)) {
            j = firstAt.value(st);
            k = idx;
            break;
        }
        firstAt.insert(st, idx);
    }
    if (j < 0) {
        // Should not happen once |w| ≥ p, but stay safe: fall back to the loop build.
        r.x = xPath;
        r.y = y;
        r.z = zPath;
    } else {
        r.x = w.mid(0, j);
        r.y = w.mid(j, k - j);
        r.z = w.mid(k);
    }
    r.found = true;

    // Samples: x yⁱ z for i = 0..sampleUpTo, each checked against the ORIGINAL
    // machine (same language as its DFA) — all should be accepted.
    for (int i = 0; i <= qMax(0, sampleUpTo); ++i) {
        Sample s;
        s.i = i;
        s.word = r.x;
        for (int t = 0; t < i; ++t)
            s.word += r.y;
        s.word += r.z;
        s.accepted = fsmanalyze::accepts(fsm, s.word);
        r.samples << s;
    }

    return r;
}

}  // namespace fsmpump
