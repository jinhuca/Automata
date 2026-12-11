#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmanalyze.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmanalyze.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <algorithm>
#include <deque>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "FsmDefinition.h"
#include "FsmMinimize.h"
#include "text/FsmText.h"

// Language-property analysis of a built machine (DFA or NFA) on the shared fsmdef
// model. Pure, QObject-free, in its own translation unit so it is unit-testable
// (mirrors FsmConvert / FsmMinimize / FsmRegex). The view-model's analysis() is a
// thin forward onto this; it answers "questions about the language" rather than
// transforming the machine.
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmAnalyze.h) can be #included by several Qt translation units.
namespace fsmanalyze {

// A report on the language L(M) and the machine's shape. Word fields are symbol
// lists (empty list = the empty word ε). The subset search behind
// universal/shortestRejected is capped; when the cap is hit, `universalKnown` is
// false and `hasShortestRejected` stays false.
struct Analysis {
    bool deterministic = false;
    int stateCount = 0;
    int symbolCount = 0;
    int transitionCount = 0;
    int acceptCount = 0;
    int reachableCount = 0;

    bool empty = false;            // L is empty (no accepting state reachable)
    bool finite = false;           // L is finite (no pumpable cycle)
    bool total = false;            // DFA: every (state, symbol) has a move (only when deterministic)
    bool minimal = false;          // DFA: already the unique minimal DFA (only when deterministic)

    bool universalKnown = false;   // was the universality question decided within the cap?
    bool universal = false;        // L = Σ* (accepts every word) — valid only when universalKnown

    bool hasShortestAccepted = false;
    std::vector<std::string> shortestAccepted;  // a shortest word in L
    bool hasShortestRejected = false;
    std::vector<std::string> shortestRejected;  // a shortest word not in L (when found within the cap)
};

// A sample of the language: the first words in / not in L(M), shortest first (and
// alphabetically within a length — "length-lex" order). Built by a breadth-first
// walk of the input tree under the subset construction, so it works for DFAs and
// NFAs; dead branches (no live state left) are recorded once as a rejected word but
// not expanded. The walk is bounded by `maxLen` and an internal node cap.
struct Enumeration {
    std::vector<std::vector<std::string>> accepted;  // up to maxCount words in L, length-lex (ε = empty list)
    std::vector<std::vector<std::string>> rejected;  // up to maxCount words not in L, length-lex
    bool moreAccepted = false;     // L has more accepted words than are listed
    bool moreRejected = false;     // there are more rejected words than are listed
    bool boundHit = false;         // the length / node cap stopped the search (longer words unseen)
};

// ---------------------------------------------------------------------------
// Implementation (folded in from the .cpp; every free function/constant inline).
// ---------------------------------------------------------------------------

// Caps for the subset search behind universality / shortest-rejected, so an
// adversarial NFA can't blow up (2ⁿ subsets). When exceeded the question is left
// "unknown" rather than wrong.
inline constexpr int kSubsetCap = 20000;
inline constexpr int kLenCap = 256;

// A machine indexed for the graph walks below. delta carries the real-symbol
// moves (from -> sym -> {to}), eps the ε-moves, adj/rev the forward/reverse edge
// relation over any edge, and symEdges the (from, to) pairs that carry a real
// symbol (used by the cycle / finiteness test).
struct Graph {
    std::map<std::string, std::map<std::string, std::set<std::string>>> delta;  // from -> sym -> {to}
    std::map<std::string, std::set<std::string>> eps;                           // from -> {to} (ε-moves)
    std::map<std::string, std::set<std::string>> adj;                           // from -> {to} (any edge)
    std::map<std::string, std::set<std::string>> rev;                           // to   -> {from} (any edge, reversed)
    std::vector<std::pair<std::string, std::string>> symEdges;                  // (from, to) carrying a real symbol
};

inline Graph index(const fsmdef::FsmDefinition &d)
{
    Graph g;
    for (const fsmdef::Transition &t : d.tr) {
        const std::string &from = t.from;
        const std::string &sym = t.sym;
        const std::string &to = t.to;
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

inline std::set<std::string> bfs(const std::set<std::string> &seeds,
                                 const std::map<std::string, std::set<std::string>> &adj)
{
    std::set<std::string> seen = seeds;
    std::queue<std::string> q;
    for (const std::string &s : seeds)
        q.push(s);
    while (!q.empty()) {
        const std::string u = q.front();
        q.pop();
        const auto it = adj.find(u);
        if (it == adj.end())
            continue;
        for (const std::string &v : it->second)
            if (!seen.contains(v)) { seen.insert(v); q.push(v); }
    }
    return seen;
}

inline std::set<std::string> epsClose(std::set<std::string> set,
                                      const std::map<std::string, std::set<std::string>> &eps)
{
    std::vector<std::string> work(set.cbegin(), set.cend());
    while (!work.empty()) {
        const std::string s = work.back();
        work.pop_back();
        const auto it = eps.find(s);
        if (it == eps.end())
            continue;
        for (const std::string &t : it->second)
            if (!set.contains(t)) { set.insert(t); work.push_back(t); }
    }
    return set;
}

inline bool anyIn(const std::set<std::string> &set, const std::set<std::string> &accept)
{
    for (const std::string &s : set)
        if (accept.contains(s))
            return true;
    return false;
}

// Shortest word in L via 0-1 BFS on the NFA (ε edges cost 0, symbol edges cost 1).
inline bool shortestAccepted(const fsmdef::FsmDefinition &d, const Graph &g,
                             const std::set<std::string> &accept, std::vector<std::string> &out)
{
    std::unordered_map<std::string, int> dist;
    std::unordered_map<std::string, std::pair<std::string, std::string>> prev;  // state -> (from, symbol; "" symbol = ε)
    const auto distOf = [&](const std::string &k) {
        const auto it = dist.find(k);
        return it != dist.end() ? it->second : std::numeric_limits<int>::max();
    };
    for (const std::string &s : d.states)
        dist[s] = std::numeric_limits<int>::max();
    std::deque<std::string> dq;
    dist[d.initial] = 0;
    dq.push_back(d.initial);
    while (!dq.empty()) {
        const std::string u = dq.front();
        dq.pop_front();
        const int du = distOf(u);
        // ε edges (cost 0, front)
        const auto ei = g.eps.find(u);
        if (ei != g.eps.end())
            for (const std::string &v : ei->second)
                if (du < distOf(v)) { dist[v] = du; prev[v] = {u, std::string()}; dq.push_front(v); }
        // symbol edges (cost 1, back)
        const auto di = g.delta.find(u);
        if (di != g.delta.end())
            for (const auto &[sym, tos] : di->second)
                for (const std::string &v : tos)
                    if (du + 1 < distOf(v)) {
                        dist[v] = du + 1; prev[v] = {u, sym}; dq.push_back(v);
                    }
    }
    // nearest accepting state
    std::string best;
    int bestDist = std::numeric_limits<int>::max();
    for (const std::string &a : accept)
        if (distOf(a) < bestDist) {
            bestDist = distOf(a); best = a;
        }
    if (best.empty() && (accept.empty() || bestDist == std::numeric_limits<int>::max()))
        return false;
    // reconstruct (collect symbols, skip ε)
    std::vector<std::string> rev;
    std::string cur = best;
    while (cur != d.initial && prev.contains(cur)) {
        const auto p = prev.at(cur);
        if (!p.second.empty())
            rev.insert(rev.begin(), p.second);
        cur = p.first;
    }
    out = rev;
    return true;
}

// Universality + a shortest rejected word via on-the-fly subset construction.
inline void analyzeRejection(const fsmdef::FsmDefinition &d, const Graph &g,
                             const std::set<std::string> &accept, Analysis &a)
{
    auto canon = [](const std::set<std::string> &s) {
        std::vector<std::string> m(s.cbegin(), s.cend());
        std::sort(m.begin(), m.end());
        return fsmtext::join(m, "|");
    };
    const std::set<std::string> start = epsClose({d.initial}, g.eps);
    if (!anyIn(start, accept)) {  // ε itself is rejected
        a.hasShortestRejected = true;
        a.shortestRejected = {};
        a.universalKnown = true;
        a.universal = false;
        return;
    }
    std::set<std::string> visited{canon(start)};
    std::queue<std::pair<std::set<std::string>, std::vector<std::string>>> q;
    q.push({start, {}});
    while (!q.empty()) {
        if (static_cast<int>(visited.size()) > kSubsetCap)
            return;  // give up: universalKnown stays false
        const auto [set, word] = q.front();
        q.pop();
        if (static_cast<int>(word.size()) > kLenCap)
            return;
        for (const std::string &sym : d.symbols) {
            std::set<std::string> moved;
            for (const std::string &s : set) {
                const auto it = g.delta.find(s);
                if (it != g.delta.end()) {
                    const auto jt = it->second.find(sym);
                    if (jt != it->second.end())
                        for (const std::string &t : jt->second)
                            moved.insert(t);
                }
            }
            const std::set<std::string> next = epsClose(moved, g.eps);
            if (!anyIn(next, accept)) {
                a.hasShortestRejected = true;
                a.shortestRejected = word;
                a.shortestRejected.push_back(sym);
                a.universalKnown = true;
                a.universal = false;
                return;
            }
            const std::string c = canon(next);
            if (!visited.contains(c)) {
                visited.insert(c);
                std::vector<std::string> nw = word;
                nw.push_back(sym);
                q.push({next, nw});
            }
        }
    }
    // Explored every reachable subset within the cap; none rejects ⇒ universal.
    a.universalKnown = true;
    a.universal = true;
}

inline Analysis analyze(const fsmdef::FsmDefinition &d)
{
    Analysis a;
    a.deterministic = d.deterministic;
    a.stateCount = static_cast<int>(d.states.size());
    a.symbolCount = static_cast<int>(d.symbols.size());
    a.transitionCount = static_cast<int>(d.tr.size());
    a.acceptCount = static_cast<int>(d.accept.size());

    if (d.states.empty() || d.initial.empty() || !fsmtext::contains(d.states, d.initial)) {
        a.empty = true;
        a.finite = true;
        a.universalKnown = true;
        a.universal = false;
        a.hasShortestRejected = true;  // ε is rejected
        return a;
    }

    const Graph g = index(d);
    const std::set<std::string> accept(d.accept.cbegin(), d.accept.cend());

    const std::set<std::string> reachable = bfs({d.initial}, g.adj);
    a.reachableCount = static_cast<int>(reachable.size());
    a.empty = !anyIn(reachable, accept);

    // Live states: reachable from the start AND able to reach an accepting state.
    std::set<std::string> acceptSeeds;
    for (const std::string &s : d.states)
        if (accept.contains(s))
            acceptSeeds.insert(s);
    const std::set<std::string> coReach = bfs(acceptSeeds, g.rev);
    std::set<std::string> live;
    for (const std::string &s : reachable)
        if (coReach.contains(s))
            live.insert(s);

    if (a.empty) {
        a.finite = true;
    } else {
        // Infinite ⇔ some symbol edge (u→v) with u,v live lies on a cycle, i.e. v
        // can reach u within the live sub-graph.
        std::unordered_map<std::string, std::set<std::string>> liveReach;  // memoised forward reach within live
        auto reachWithinLive = [&](const std::string &from) -> const std::set<std::string> & {
            auto it = liveReach.find(from);
            if (it != liveReach.end())
                return it->second;
            std::set<std::string> seen{from};
            std::queue<std::string> q;
            q.push(from);
            while (!q.empty()) {
                const std::string u = q.front();
                q.pop();
                const auto ai = g.adj.find(u);
                if (ai != g.adj.end())
                    for (const std::string &v : ai->second)
                        if (live.contains(v) && !seen.contains(v)) { seen.insert(v); q.push(v); }
            }
            return liveReach.emplace(from, std::move(seen)).first->second;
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
        for (const std::string &s : d.states) {
            for (const std::string &sym : d.symbols) {
                bool emptyMove = true;
                const auto it = g.delta.find(s);
                if (it != g.delta.end()) {
                    const auto jt = it->second.find(sym);
                    if (jt != it->second.end() && !jt->second.empty())
                        emptyMove = false;
                }
                if (emptyMove) { a.total = false; break; }
            }
            if (!a.total)
                break;
        }
        a.minimal = fsmminimize::isMinimal(d);
    }

    analyzeRejection(d, g, accept, a);
    return a;
}

inline Enumeration enumerate(const fsmdef::FsmDefinition &d, int maxCount = 25, int maxLen = 14)
{
    Enumeration e;
    if (maxCount <= 0)
        return e;

    constexpr int kNodeCap = 200000;  // bound the input-tree walk

    const Graph g = index(d);
    const std::set<std::string> accept(d.accept.cbegin(), d.accept.cend());
    const bool validStart = !d.initial.empty() && fsmtext::contains(d.states, d.initial);

    struct Node {
        std::vector<std::string> word;
        std::set<std::string> set;
    };
    std::queue<Node> q;
    q.push({{}, validStart ? epsClose({d.initial}, g.eps) : std::set<std::string>()});

    int examined = 0;
    while (!q.empty()) {
        if (examined++ > kNodeCap) {
            e.boundHit = true;
            break;
        }
        const Node n = q.front();
        q.pop();
        const bool acc = anyIn(n.set, accept);
        if (acc) {
            if (static_cast<int>(e.accepted.size()) < maxCount)
                e.accepted.push_back(n.word);
            else
                e.moreAccepted = true;
        } else {
            if (static_cast<int>(e.rejected.size()) < maxCount)
                e.rejected.push_back(n.word);
            else
                e.moreRejected = true;
        }

        // Stop growing once both lists are full — keep draining what is already
        // queued so the "more…" flags stay accurate, but add no new branches.
        const bool bothFull = static_cast<int>(e.accepted.size()) >= maxCount &&
                              static_cast<int>(e.rejected.size()) >= maxCount;
        if (bothFull)
            continue;
        if (static_cast<int>(n.word.size()) >= maxLen) {
            if (!n.set.empty())
                e.boundHit = true;  // a live word reached the length cap ⇒ longer ones exist
            continue;
        }
        // A dead configuration can never accept and its children stay dead, so it is
        // recorded (above) but not expanded.
        if (n.set.empty())
            continue;
        for (const std::string &sym : d.symbols) {
            std::set<std::string> next;
            for (const std::string &s : n.set) {
                const auto it = g.delta.find(s);
                if (it != g.delta.end()) {
                    const auto jt = it->second.find(sym);
                    if (jt != it->second.end())
                        for (const std::string &t : jt->second)
                            next.insert(t);
                }
            }
            next = epsClose(next, g.eps);
            Node child{n.word, next};
            child.word.push_back(sym);
            q.push(child);
        }
    }
    return e;
}

// True iff `fsm` accepts `word` (a list of input symbols; empty list = the empty
// word ε). Pure subset + ε-closure simulation, so it works for DFAs and NFAs; a
// token that is not a symbol, or a missing move, simply leads nowhere (reject).
// Shared by the batch word-tester.
inline bool accepts(const fsmdef::FsmDefinition &d, const std::vector<std::string> &word)
{
    if (d.initial.empty() || !fsmtext::contains(d.states, d.initial))
        return false;
    const Graph g = index(d);
    std::set<std::string> cur = epsClose({d.initial}, g.eps);
    for (const std::string &sym : word) {
        std::set<std::string> next;
        for (const std::string &s : cur) {
            const auto it = g.delta.find(s);
            if (it != g.delta.end()) {
                const auto jt = it->second.find(sym);
                if (jt != it->second.end())
                    for (const std::string &t : jt->second)
                        next.insert(t);
            }
        }
        cur = epsClose(next, g.eps);
    }
    const std::set<std::string> accept(d.accept.cbegin(), d.accept.cend());
    return anyIn(cur, accept);
}

}  // namespace fsmanalyze
