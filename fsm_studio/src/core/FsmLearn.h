#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmlearn.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmlearn.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <format>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "FsmDefinition.h"
#include "Derivation.h"
#include "FsmAnalyze.h"
#include "FsmEquiv.h"
#include "text/FsmText.h"

// Angluin's L✶ — active learning of a minimal DFA, on the shared fsmdef model.
//
// A pure, QObject-free transform (mirrors FsmConvert / FsmMinimize) so it can be
// unit-tested directly. It learns a DFA for the language of a *target* machine
// through a Minimally Adequate Teacher:
//   • membership query  MQ(w): is w ∈ L(target)?   — answered by fsmanalyze::accepts
//   • equivalence query EQ(H): is L(H) = L(target)? — answered by fsmequiv, which
//       also returns a shortest counterexample when they differ.
// The learner maintains an observation table (S · E over S ∪ S·Σ), makes it closed
// and consistent, builds a hypothesis, and refines on each counterexample (Angluin's
// original prefix-adding variant). The result is the unique minimal DFA for the
// language — L✶ rediscovers the Nerode congruence through queries (see also
// Distinguishability / minimization).
//
// Header-only (every free function / constant is inline) so the generated twin
// (FsmLearn.h) can be #included by several Qt translation units.
namespace fsmlearn {

// Statistics worth surfacing (the "research" angle): how many distinct membership
// and equivalence queries the teacher answered, and the final state count.
struct Stats {
    int membershipQueries = 0;
    int equivalenceQueries = 0;
    int states = 0;
};

// ---------------------------------------------------------------------------
// Implementation (folded in from the .cpp; every free function/constant inline).
// ---------------------------------------------------------------------------

// Safety caps: the target is a finite automaton so L✶ terminates, but guard against
// a bug (or a pathological alphabet) spinning forever.
inline constexpr int kMaxStates = 400;
inline constexpr int kMaxRefinements = 2000;

using Word = std::vector<std::string>;   // a word is a sequence of input symbols (empty = ε)

inline Word concat(const Word &a, const Word &b)
{
    Word w = a;
    w.insert(w.end(), b.begin(), b.end());
    return w;
}

// Unambiguous cache / set key for a word (symbols may be multi-character). Joined
// by U+001F (unit separator).
inline std::string key(const Word &w) { return fsmtext::join(w, "\x1f"); }

// Human-readable word for the narration ("ε" for the empty word, middle dot between
// symbols).
inline std::string show(const Word &w)
{
    return w.empty() ? std::string("\xCE\xB5") : fsmtext::join(w, "\xC2\xB7");
}

// The L✶ learner: holds the target, the observation table (S, E), and a membership
// cache so each distinct MQ is asked once.
struct Learner {
    const fsmdef::FsmDefinition &target;
    std::vector<std::string> sigma;
    std::vector<Word> S;                            // access strings (prefix-closed), S[0] = ε
    std::vector<Word> E;                            // experiments (suffixes),        E[0] = ε
    std::set<std::string> inS;                      // membership guard for S
    std::unordered_map<std::string, bool> mqCache;  // word-key -> accepts(target, word)
    int mqCount = 0;
    fsmderiv::Derivation *trace = nullptr;

    explicit Learner(const fsmdef::FsmDefinition &t) : target(t), sigma(t.symbols)
    {
        S.push_back(Word{});
        inS.insert(key(Word{}));
        E.push_back(Word{});
    }

    bool member(const Word &w)
    {
        const std::string k = key(w);
        auto it = mqCache.find(k);
        if (it != mqCache.end())
            return it->second;
        const bool a = fsmanalyze::accepts(target, w);
        mqCache.insert({k, a});
        ++mqCount;
        return a;
    }

    // Row signature of an access string: the 0/1 pattern of MQ(u·e) across E.
    std::string row(const Word &u)
    {
        std::string sig;
        sig.reserve(E.size());
        for (const Word &e : E)
            sig.push_back(member(concat(u, e)) ? '1' : '0');
        return sig;
    }

    void addToS(const Word &u)
    {
        const std::string k = key(u);
        if (!inS.contains(k)) {
            inS.insert(k);
            S.push_back(u);
        }
    }

    // Closedness: every s·a (s∈S, a∈Σ) must share a row with some s'∈S. Returns the
    // first offending s·a (to move into S), or false.
    bool findUnclosed(Word &out)
    {
        std::set<std::string> sRows;
        for (const Word &s : S)
            sRows.insert(row(s));
        for (const Word &s : S)
            for (const std::string &a : sigma) {
                const Word sa = concat(s, Word{a});
                if (!sRows.contains(row(sa))) {
                    out = sa;
                    return true;
                }
            }
        return false;
    }

    // Consistency: if row(s1)==row(s2) then row(s1·a)==row(s2·a) for every a. When it
    // fails there is an experiment e∈E with MQ(s1·a·e)!=MQ(s2·a·e); the new experiment
    // to add is a·e. Returns it via `out`.
    bool findInconsistency(Word &out)
    {
        for (std::size_t i = 0; i < S.size(); ++i)
            for (std::size_t j = i + 1; j < S.size(); ++j) {
                if (row(S[i]) != row(S[j]))
                    continue;
                for (const std::string &a : sigma) {
                    const Word s1a = concat(S[i], Word{a});
                    const Word s2a = concat(S[j], Word{a});
                    for (std::size_t c = 0; c < E.size(); ++c) {
                        if (member(concat(s1a, E[c])) != member(concat(s2a, E[c]))) {
                            out = concat(Word{a}, E[c]);   // a · e
                            return true;
                        }
                    }
                }
            }
        return false;
    }

    // Build the hypothesis DFA from a closed, consistent table. States = distinct
    // rows (first access string is the representative), named q0, q1, … in order.
    fsmdef::FsmDefinition hypothesis()
    {
        fsmdef::FsmDefinition H;
        H.symbols = sigma;
        std::unordered_map<std::string, std::string> sigToState;  // row signature -> state name
        std::unordered_map<std::string, Word> stateRep;           // state name -> representative access string
        std::vector<std::string> order;                           // state names in discovery order

        for (const Word &s : S) {
            const std::string sig = row(s);
            if (!sigToState.contains(sig)) {
                const std::string name = std::format("q{}", order.size());
                sigToState.insert({sig, name});
                stateRep.insert({name, s});
                order.push_back(name);
                H.states.push_back(name);
            }
        }
        H.initial = sigToState.find(row(Word{}))->second;
        for (const std::string &name : order) {
            const Word s = stateRep.find(name)->second;
            if (member(s))
                H.accept.push_back(name);
            for (const std::string &a : sigma) {
                const std::string toSig = row(concat(s, Word{a}));
                H.tr.push_back({name, a, sigToState.find(toSig)->second});
            }
        }
        H.deterministic = true;
        return H;
    }

    // ---- derivation narration ----
    void recordTable(const std::string &title, const std::string &detail)
    {
        if (!trace)
            return;
        fsmderiv::Step st;
        st.title = title;
        st.detail = detail;
        // Columns: the access string, which block it is in, then one per experiment.
        st.columns.push_back("string");
        st.columns.push_back("block");
        for (const Word &e : E)
            st.columns.push_back(show(e));
        auto appendRow = [&](const Word &u, const std::string &block) {
            std::vector<std::string> r;
            r.push_back(show(u));
            r.push_back(block);
            for (const Word &e : E)
                r.push_back(member(concat(u, e)) ? "1" : "0");
            st.rows.push_back(r);
        };
        for (const Word &s : S)
            appendRow(s, "S");
        std::set<std::string> seen;
        for (const Word &s : S)
            seen.insert(key(s));
        for (const Word &s : S)
            for (const std::string &a : sigma) {
                const Word sa = concat(s, Word{a});
                if (!seen.contains(key(sa))) {
                    seen.insert(key(sa));
                    appendRow(sa, "S\xC2\xB7\xCE\xA3");   // S·Σ
                }
            }
        trace->push_back(st);
    }

    void recordHypothesis(const std::string &title, const std::string &detail,
                          const fsmdef::FsmDefinition &H)
    {
        if (!trace)
            return;
        fsmderiv::Step st;
        st.title = title;
        st.detail = detail;
        for (const std::string &s : H.states)
            st.classes.push_back(std::vector<std::string>{s});   // tint each learned state when scrubbed
        for (const fsmdef::Transition &t : H.tr)
            st.edges.push_back({t.from, t.sym, t.to});
        trace->push_back(st);
    }
};

// Learn a minimal DFA equivalent to `target` by L✶. Records the observation-table
// rounds, closed/consistent fixes, each hypothesis + counterexample, and the final
// DFA in `trace` when non-null, and the query counts in `stats` when non-null. On an
// internal safety-cap overflow (or an inconclusive equivalence query) sets *error
// and returns an empty definition.
inline fsmdef::FsmDefinition learn(const fsmdef::FsmDefinition &target,
                                   std::string *error = nullptr,
                                   fsmderiv::Derivation *trace = nullptr,
                                   Stats *stats = nullptr)
{
    auto fail = [&](const std::string &m) -> fsmdef::FsmDefinition {
        if (error)
            *error = m;
        return {};
    };

    Learner L(target);
    L.trace = trace;

    if (trace) {
        fsmderiv::Step intro;
        intro.title = "Angluin's L\xE2\x9C\xB6 \xE2\x80\x94 learning a DFA";
        intro.detail =
            "Learn a DFA for this machine's language using only two kinds of question to a "
            "**teacher**:\n\n"
            "- **membership** \xE2\x80\x94 *is this word accepted?* (we simulate the machine)\n"
            "- **equivalence** \xE2\x80\x94 *is my guess correct?* (if not, the teacher returns a "
            "shortest **counterexample**)\n\n"
            "The learner fills an **observation table**: rows are *access strings* **S** (and "
            "their one-symbol extensions **S\xC2\xB7\xCE\xA3**), columns are *experiments* **E**, "
            "and each cell is the membership answer. When the table is **closed** (every extension "
            "row matches some S row) and **consistent** (equal rows stay equal after any symbol), "
            "its distinct rows become the states of a hypothesis DFA. Each counterexample adds "
            "rows until the hypothesis is exactly right \xE2\x80\x94 the **minimal** DFA.";
        trace->push_back(intro);
    }

    int equivCount = 0;
    int refinements = 0;

    while (true) {
        // 1. Make the table closed and consistent.
        while (true) {
            if (static_cast<int>(L.S.size()) > kMaxStates)
                return fail(std::format("L\xE2\x9C\xB6 exceeded {} access strings \xE2\x80\x94 aborting",
                                        kMaxStates));
            Word w;
            if (L.findInconsistency(w)) {
                L.E.push_back(w);
                L.recordTable(
                    std::format("Not consistent \xE2\x80\x94 add experiment {}", show(w)),
                    std::format("Two equal rows disagreed after a symbol, so the experiment "
                                "**{}** is added as a new column to tell them apart.",
                                show(w)));
                continue;
            }
            if (L.findUnclosed(w)) {
                L.addToS(w);
                L.recordTable(
                    std::format("Not closed \xE2\x80\x94 promote {} to S", show(w)),
                    std::format("The extension row **{}** matched no row in S, so it is promoted "
                                "to an access string (a new candidate state).",
                                show(w)));
                continue;
            }
            break;   // closed and consistent
        }

        // 2. Build the hypothesis and ask an equivalence query.
        fsmdef::FsmDefinition H = L.hypothesis();
        const fsmequiv::Result eq = fsmequiv::equivalent(target, H);
        ++equivCount;
        if (!eq.known)
            return fail("equivalence query was inconclusive (search cap reached)");

        if (eq.equal) {
            if (trace) {
                L.recordTable(
                    "Closed & consistent table",
                    std::format("The table is closed and consistent; its **{}** distinct rows are "
                                "the states of the hypothesis.",
                                H.states.size()));
                L.recordHypothesis(
                    "Learned minimal DFA",
                    std::format("The equivalence query says **L(H) = L(target)** \xE2\x80\x94 done.\n\n"
                                "- states: **{}**\n- membership queries: **{}**\n"
                                "- equivalence queries: **{}**\n\n"
                                "By the Myhill\xE2\x80\x93Nerode theorem this is the *unique* minimal "
                                "DFA for the language.",
                                H.states.size(), L.mqCount, equivCount),
                    H);
            }
            if (stats) {
                stats->membershipQueries = L.mqCount;
                stats->equivalenceQueries = equivCount;
                stats->states = static_cast<int>(H.states.size());
            }
            if (error)
                error->clear();
            return H;
        }

        // 3. Refine on the counterexample: add all its prefixes to S.
        if (trace)
            L.recordHypothesis(
                std::format("Hypothesis ({} states) \xE2\x80\x94 counterexample {}",
                            H.states.size(), show(eq.counterexample)),
                std::format("The teacher rejects this guess: **{}** is {} the target but {} the "
                            "hypothesis. All of its prefixes are added to **S**.",
                            show(eq.counterexample),
                            eq.acceptedByA ? "accepted by" : "rejected by",
                            eq.acceptedByA ? "rejected by" : "accepted by"),
                H);

        for (std::size_t i = 0; i <= eq.counterexample.size(); ++i)
            L.addToS(Word(eq.counterexample.begin(), eq.counterexample.begin() + i));

        if (++refinements > kMaxRefinements)
            return fail(std::format("L\xE2\x9C\xB6 exceeded {} refinements \xE2\x80\x94 aborting",
                                    kMaxRefinements));
    }
}

}  // namespace fsmlearn
