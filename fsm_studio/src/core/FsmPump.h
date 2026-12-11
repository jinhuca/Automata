#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmpump.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmpump.ixx is the source of truth: edit it and re-run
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
#include <format>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "FsmDefinition.h"
#include "FsmAnalyze.h"
#include "FsmConvert.h"
#include "text/FsmText.h"

// The pumping lemma for regular languages, made concrete on a built machine. Pure,
// QObject-free, in its own module so it is unit-testable (mirrors the other fsm*
// transforms).
//
// The lemma: if L is regular there is a pumping length p such that every word
// w \xE2\x88\x88 L with |w| \xE2\x89\xA5 p splits as w = x y z with |x y| \xE2\x89\xA4 p and |y| \xE2\x89\xA5 1, and x y\xE2\x81\xB1 z \xE2\x88\x88 L
// for every i \xE2\x89\xA5 0. Since the input here *is* a finite automaton, L(M) is regular,
// so the lemma holds \xE2\x80\x94 this tool demonstrates it: it determinises M, takes the
// state count as a pumping length p, constructs a word w \xE2\x88\x88 L with |w| \xE2\x89\xA5 p, and by
// the pigeonhole principle (a state must repeat within the first p steps) reads off
// a decomposition x y z whose y is a genuine loop. Pumping y up or down then stays
// in L, which the samples confirm.
//
// Header-only (every free function is inline) so the generated twin (FsmPump.h)
// can be #included by several Qt translation units.
namespace fsmpump {

// One pumped word x y\xE2\x81\xB1 z and whether M accepts it (it always should \xE2\x80\x94 that is the
// point).
struct Sample {
    int i = 0;
    std::vector<std::string> word;  // x y\xE2\x81\xB1 z (empty list = \xCE\xB5)
    bool accepted = false;
};

struct Result {
    bool found = false;               // a pumpable word of length \xE2\x89\xA5 p was constructed
    int pumpingLength = 0;            // p (the determinised machine's reachable-state count)
    std::vector<std::string> x;       // w = x y z, with \xE2\x80\xA6
    std::vector<std::string> y;       // \xE2\x80\xA6 |y| \xE2\x89\xA5 1 (the loop) \xE2\x80\xA6
    std::vector<std::string> z;       // \xE2\x80\xA6 and |x y| \xE2\x89\xA4 p.
    std::vector<Sample> samples;      // x y\xE2\x81\xB1 z for i = 0,1,\xE2\x80\xA6,sampleUpTo, each with acceptance
    std::string note;                 // explanation \xE2\x80\x94 especially when !found (empty/finite L)
};

// ---------------------------------------------------------------------------
// Implementation (folded in from the .cpp; every free function/constant inline).
// ---------------------------------------------------------------------------

// Deterministic adjacency: from -> list of (symbol, to). Built from a subset-DFA
// (fsmconvert::toDfa), which is complete over its alphabet.
using Adj = std::map<std::string, std::vector<std::pair<std::string, std::string>>>;

inline Adj indexDfa(const fsmdef::FsmDefinition &d)
{
    Adj adj;
    for (const fsmdef::Transition &t : d.tr)
        adj[t.from].push_back({t.sym, t.to});
    return adj;
}

// States reachable from `start` over `adj` (only through states in `allowed`, when
// `allowed` is non-empty \xE2\x80\x94 otherwise over all states).
inline std::set<std::string> reachFrom(const std::string &start, const Adj &adj,
                                       const std::set<std::string> &allowed)
{
    std::set<std::string> seen;
    if (start.empty())
        return seen;
    seen.insert(start);
    std::queue<std::string> q;
    q.push(start);
    while (!q.empty()) {
        const std::string u = q.front();
        q.pop();
        const auto it = adj.find(u);
        if (it == adj.end())
            continue;
        for (const auto &e : it->second) {
            const std::string &v = e.second;
            if (!allowed.empty() && !allowed.contains(v))
                continue;
            if (!seen.contains(v)) {
                seen.insert(v);
                q.push(v);
            }
        }
    }
    return seen;
}

// Shortest symbol-path from `start` to `target` staying within `allowed`, using at
// least `minEdges` edges (so a cycle start==target is found with minEdges=1).
// Returns false when no such path exists.
inline bool shortestPath(const std::string &start, const std::string &target, const Adj &adj,
                         const std::set<std::string> &allowed, int minEdges,
                         std::vector<std::string> &out)
{
    if (minEdges <= 0 && start == target) {
        out = {};
        return true;
    }
    std::unordered_map<std::string, std::vector<std::string>> pathTo;
    std::set<std::string> seen{start};
    std::queue<std::string> q;
    q.push(start);
    pathTo.insert({start, {}});
    while (!q.empty()) {
        const std::string u = q.front();
        q.pop();
        const auto pit = pathTo.find(u);
        const std::vector<std::string> base =
            pit != pathTo.end() ? pit->second : std::vector<std::string>{};
        const auto it = adj.find(u);
        if (it == adj.end())
            continue;
        for (const auto &e : it->second) {
            const std::string &sym = e.first;
            const std::string &v = e.second;
            if (!allowed.empty() && !allowed.contains(v))
                continue;
            std::vector<std::string> cand = base;
            cand.push_back(sym);
            if (v == target) {         // reaching target via an edge satisfies minEdges\xE2\x89\xA51
                out = cand;
                return true;
            }
            if (!seen.contains(v)) {
                seen.insert(v);
                pathTo.insert({v, cand});
                q.push(v);
            }
        }
    }
    return false;
}

// Analyse L(M) for the pumping lemma, returning the decomposition and a few pumped
// samples (i = 0 \xE2\x80\xA6 sampleUpTo). When L(M) is empty or finite there is no word of
// length \xE2\x89\xA5 p to pump: `found` is false and `note` explains why.
inline Result analyse(const fsmdef::FsmDefinition &fsm, int sampleUpTo = 4)
{
    Result r;

    // Determinise so the pigeonhole argument has a single run to follow. toDfa is
    // complete (a missing move lands in the "\xE2\x88\x85" trap, which never reaches accept).
    const fsmdef::FsmDefinition d = fsmconvert::toDfa(fsm);
    if (d.initial.empty() || !fsmtext::contains(d.states, d.initial)) {
        r.note = "The machine has no valid start state, so its language is empty \xE2\x80\x94 "
                 "there is nothing to pump.";
        return r;
    }

    const Adj adj = indexDfa(d);
    const std::set<std::string> accept(d.accept.cbegin(), d.accept.cend());

    // Reachable states give the pumping length p = |Q|.
    const std::set<std::string> reachable = reachFrom(d.initial, adj, {});
    r.pumpingLength = static_cast<int>(reachable.size());

    // Co-reachable: states that can still reach an accepting state. Build a reverse
    // adjacency restricted to reachable states.
    Adj radj;
    for (const std::string &u : reachable) {
        const auto it = adj.find(u);
        if (it == adj.end())
            continue;
        for (const auto &e : it->second)
            if (reachable.contains(e.second))
                radj[e.second].push_back({e.first, u});
    }
    std::set<std::string> coReach;
    {
        std::queue<std::string> q;
        for (const std::string &a : accept)
            if (reachable.contains(a) && !coReach.contains(a)) {
                coReach.insert(a);
                q.push(a);
            }
        while (!q.empty()) {
            const std::string u = q.front();
            q.pop();
            const auto it = radj.find(u);
            if (it == radj.end())
                continue;
            for (const auto &e : it->second)
                if (!coReach.contains(e.second)) {
                    coReach.insert(e.second);
                    q.push(e.second);
                }
        }
    }

    // Live = reachable from start AND able to reach an accept.
    std::set<std::string> live;
    for (const std::string &s : reachable)
        if (coReach.contains(s))
            live.insert(s);

    if (!live.contains(d.initial) || live.empty()) {
        r.note = "L(M) is empty \xE2\x80\x94 no accepting state is reachable, so there is no "
                 "word to pump. The pumping lemma only constrains words that are in "
                 "the language.";
        return r;
    }

    // Find a loop on a live state: a live state s on a cycle (within live states)
    // that lies on an accepting path. Scan live states for one with a cycle back.
    std::string loopState;
    std::vector<std::string> y;
    for (const std::string &s : d.states) {   // declared order for a stable, readable pick
        if (!live.contains(s))
            continue;
        if (shortestPath(s, s, adj, live, /*minEdges=*/1, y)) {
            loopState = s;
            break;
        }
    }

    if (loopState.empty()) {
        r.note = std::format(
            "L(M) is finite: no accepting run repeats a state, so every "
            "accepted word is shorter than the pumping length p = {}. The "
            "pumping lemma imposes no condition here \xE2\x80\x94 it only speaks about "
            "words of length \xE2\x89\xA5 p.", r.pumpingLength);
        return r;
    }

    // Concrete pumpable word: x reaches the loop state, then the loop, then z to an
    // accept. Repeat the loop until the whole word is at least p long, so the
    // pigeonhole step below is guaranteed a repeat.
    std::vector<std::string> xPath, zPath;
    shortestPath(d.initial, loopState, adj, {}, 0, xPath);
    std::string zEnd;
    int bestZ = -1;
    for (const std::string &a : accept) {
        std::vector<std::string> cand;
        if (reachable.contains(a) && shortestPath(loopState, a, adj, {}, 0, cand))
            if (bestZ < 0 || static_cast<int>(cand.size()) < bestZ) {
                bestZ = static_cast<int>(cand.size());
                zPath = cand;
                zEnd = a;
            }
    }

    std::vector<std::string> w = xPath;
    int guard = 0;
    while (static_cast<int>(w.size()) + static_cast<int>(zPath.size()) < r.pumpingLength &&
           guard++ < r.pumpingLength + 2)
        w.insert(w.end(), y.begin(), y.end());
    w.insert(w.end(), y.begin(), y.end());  // ensure at least one loop traversal is present
    w.insert(w.end(), zPath.begin(), zPath.end());

    // Follow w through the DFA and record the state after each prefix.
    std::vector<std::string> visited;
    {
        std::string cur = d.initial;
        visited.push_back(cur);
        for (const std::string &sym : w) {
            std::string nxt;
            const auto it = adj.find(cur);
            if (it != adj.end())
                for (const auto &e : it->second)
                    if (e.first == sym) {
                        nxt = e.second;
                        break;
                    }
            cur = nxt;
            visited.push_back(cur);
        }
    }

    // Pigeonhole: within the first p+1 visited states, two must coincide. The first
    // such repeat gives x = w[0,j), y = w[j,k), z = w[k,\xC2\xB7) with |xy| = k \xE2\x89\xA4 p.
    int j = -1, k = -1;
    const int limit = std::min(static_cast<int>(visited.size()), r.pumpingLength + 1);
    std::unordered_map<std::string, int> firstAt;
    for (int idx = 0; idx < limit; ++idx) {
        const std::string &st = visited[idx];
        const auto it = firstAt.find(st);
        if (it != firstAt.end()) {
            j = it->second;
            k = idx;
            break;
        }
        firstAt.insert({st, idx});
    }
    if (j < 0) {
        // Should not happen once |w| \xE2\x89\xA5 p, but stay safe: fall back to the loop build.
        r.x = xPath;
        r.y = y;
        r.z = zPath;
    } else {
        r.x = std::vector<std::string>(w.begin(), w.begin() + j);
        r.y = std::vector<std::string>(w.begin() + j, w.begin() + k);
        r.z = std::vector<std::string>(w.begin() + k, w.end());
    }
    r.found = true;

    // Samples: x y\xE2\x81\xB1 z for i = 0..sampleUpTo, each checked against the ORIGINAL
    // machine (same language as its DFA) \xE2\x80\x94 all should be accepted.
    for (int i = 0; i <= std::max(0, sampleUpTo); ++i) {
        Sample s;
        s.i = i;
        s.word = r.x;
        for (int t = 0; t < i; ++t)
            s.word.insert(s.word.end(), r.y.begin(), r.y.end());
        s.word.insert(s.word.end(), r.z.begin(), r.z.end());
        s.accepted = fsmanalyze::accepts(fsm, s.word);
        r.samples.push_back(s);
    }

    return r;
}

}  // namespace fsmpump
