// Module-native unit tests for fsmminimize::minimize / isMinimal.
// Ported from the QtTest suite tst_fsmminimize.cpp to CppUnitTest + `import fsm.*`;
// no Qt. Definitions are built as plain structs to control the exact labels;
// language equality is checked by simulating both DFAs over every word up to a
// bounded length (a partial DFA rejects on a missing move). Words are
// std::vector<std::string>.
#include "ModuleTestSupport.h"

#include <algorithm>
#include <set>

import fsm.definition;
import fsm.derivation;
import fsm.minimize;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::Word;

namespace {

// U+2205 EMPTY SET — the internal trap marker that must never leak into output.
const std::string kEmptySet = "\xE2\x88\x85";

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// std::vector has no .contains(); membership test over a state list.
bool contains(const std::vector<std::string> &v, const std::string &s)
{
    return std::find(v.begin(), v.end(), s) != v.end();
}

// Deterministic run: follow the single matching transition per symbol; a missing
// move (partial DFA) rejects immediately. Returns true iff the run ends in F.
bool accepts(const FsmDefinition &d, const Word &word)
{
    std::string state = d.initial;
    for (const std::string &sym : word) {
        std::string next;
        bool moved = false;
        for (const Transition &t : d.tr) {
            if (t.from == state && t.sym == sym) {
                next = t.to;
                moved = true;
                break;
            }
        }
        if (!moved)
            return false;  // partial DFA: no move => reject
        state = next;
    }
    return contains(d.accept, state);
}

// All words over `sigma` of length 0..maxLen (lexicographic by generation).
std::vector<Word> wordsUpTo(const std::vector<std::string> &sigma, int maxLen)
{
    std::vector<Word> words;
    words.push_back(Word{});  // the empty word
    std::vector<Word> frontier{Word{}};
    for (int len = 1; len <= maxLen; ++len) {
        std::vector<Word> nextFrontier;
        for (const Word &w : frontier)
            for (const std::string &s : sigma) {
                Word nw = w;
                nw.push_back(s);
                nextFrontier.push_back(nw);
                words.push_back(nw);
            }
        frontier = nextFrontier;
    }
    return words;
}

// The two DFAs agree on every word up to `maxLen` (same language, bounded check).
bool sameLanguage(const FsmDefinition &a, const FsmDefinition &b,
                  const std::vector<std::string> &sigma, int maxLen = 7)
{
    for (const Word &w : wordsUpTo(sigma, maxLen))
        if (accepts(a, w) != accepts(b, w))
            return false;
    return true;
}

// "Ends with a" over {a,b}, written with a redundant accepting state (A1, A2 are
// equivalent) so minimization has something to merge.
FsmDefinition endsWithA_redundant()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A1", "A2"};
    d.initial = "s0";
    d.accept = {"A1", "A2"};
    d.tr = {edge("s0", "a", "A1"), edge("s0", "b", "s0"),
            edge("A1", "a", "A2"), edge("A1", "b", "s0"),
            edge("A2", "a", "A1"), edge("A2", "b", "s0")};
    d.deterministic = true;
    return d;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmMinimizeTests) {
 public:
    // The two equivalent accepting states collapse to one (3 states -> 2).
    TEST_METHOD(MergesEquivalentStates) {
        const FsmDefinition out = fsmminimize::minimize(endsWithA_redundant());
        Assert::AreEqual(std::size_t{2}, out.states.size());
        // No internal trap marker leaks into a total DFA's output.
        Assert::IsFalse(contains(out.states, kEmptySet));
    }

    // Minimizing does not change the accepted language.
    TEST_METHOD(PreservesLanguage) {
        const FsmDefinition in = endsWithA_redundant();
        const FsmDefinition out = fsmminimize::minimize(in);
        Assert::IsTrue(sameLanguage(in, out, in.symbols));
    }

    // A state with no path from the initial state is dropped.
    TEST_METHOD(RemovesUnreachableStates) {
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "s1", "island"};
        d.initial = "s0";
        d.accept = {"s1"};
        d.tr = {edge("s0", "a", "s1"), edge("s0", "b", "s0"),
                edge("s1", "a", "s1"), edge("s1", "b", "s0"),
                // `island` is accepting but unreachable from s0.
                edge("island", "a", "island"), edge("island", "b", "island")};
        d.deterministic = true;

        const FsmDefinition out = fsmminimize::minimize(d);
        Assert::IsFalse(contains(out.states, std::string("island")));
        Assert::IsTrue(sameLanguage(d, out, d.symbols));
        Assert::IsFalse(fsmminimize::isMinimal(d));
    }

    // An already-minimal DFA comes back with the same states (and reports minimal).
    TEST_METHOD(AlreadyMinimalIsUnchanged) {
        // Minimal "ends with a": 2 states.
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "A"};
        d.initial = "s0";
        d.accept = {"A"};
        d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
                edge("A", "a", "A"), edge("A", "b", "s0")};
        d.deterministic = true;

        Assert::IsTrue(fsmminimize::isMinimal(d));
        const FsmDefinition out = fsmminimize::minimize(d);
        Assert::AreEqual(d.states.size(), out.states.size());
        const std::set<std::string> before(d.states.cbegin(), d.states.cend());
        const std::set<std::string> after(out.states.cbegin(), out.states.cend());
        Assert::IsTrue(before == after);  // singleton classes keep their original names
    }

    // minimize(minimize(x)) has the same size and language as minimize(x).
    TEST_METHOD(Idempotent) {
        const FsmDefinition once = fsmminimize::minimize(endsWithA_redundant());
        const FsmDefinition twice = fsmminimize::minimize(once);
        Assert::AreEqual(once.states.size(), twice.states.size());
        Assert::IsTrue(sameLanguage(once, twice, once.symbols));
        Assert::IsTrue(fsmminimize::isMinimal(once));
    }

    // A partial DFA (keypad-style) stays partial: no trap state in the output.
    TEST_METHOD(PartialStaysPartial) {
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "s1", "s2"};
        d.initial = "s0";
        d.accept = {"s2"};
        // Accepts only the word "a b"; other (state, symbol) pairs have no move.
        d.tr = {edge("s0", "a", "s1"), edge("s1", "b", "s2")};
        d.deterministic = true;

        const FsmDefinition out = fsmminimize::minimize(d);
        Assert::IsFalse(contains(out.states, kEmptySet));
        Assert::IsTrue(sameLanguage(d, out, d.symbols));
    }

    // A derivation is recorded and ends on a stable (no-split) round.
    TEST_METHOD(RecordsDerivation) {
        fsmderiv::Derivation trace;
        fsmminimize::minimize(endsWithA_redundant(), &trace);
        Assert::IsTrue(trace.size() >= 3);  // remove-unreachable + initial split + >=1 round
        // The final step is the stable round. (The QVariant mirror fsmderiv::toVariant
        // was removed with Qt, so inspect the Step directly.) Its title starts with
        // "Refinement".
        const std::string lastTitle = trace.back().title;
        Assert::IsTrue(lastTitle.rfind("Refinement", 0) == 0);
    }

    // A DFA whose only reachable states all reject collapses to a single dead state.
    TEST_METHOD(EmptyLanguageCollapses) {
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"s0", "s1"};
        d.initial = "s0";
        // No accepting states: the language is empty.
        d.tr = {edge("s0", "a", "s1"), edge("s1", "a", "s0")};
        d.deterministic = true;

        const FsmDefinition out = fsmminimize::minimize(d);
        Assert::AreEqual(std::size_t{1}, out.states.size());
        Assert::IsTrue(out.accept.empty());
        Assert::IsTrue(sameLanguage(d, out, d.symbols));
    }
};

}  // namespace fsm_domain_tests
