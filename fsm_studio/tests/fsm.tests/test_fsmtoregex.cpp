// Module-native unit tests for fsmtoregex::toRegex (state elimination).
// Ported from the QtTest suite tst_fsmtoregex.cpp to CppUnitTest + `import fsm.*`;
// no Qt. Correctness is checked by **round-trip**: the regex produced from a
// machine is fed back through fsmregex::toNfa, and the two languages are compared
// over every word up to a bounded length (subset + ε-closure simulation).
#include "ModuleTestSupport.h"

#include <map>
#include <set>

import fsm.definition;
import fsm.derivation;
import fsm.regex;
import fsm.toregex;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::Word;
using fsmtestsupport::Words;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

std::set<std::string> epsClose(std::set<std::string> set,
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
            if (!set.count(t)) { set.insert(t); work.push_back(t); }
    }
    return set;
}

// Subset simulation of a DFA or ε-NFA on a word (partial ⇒ stuck ⇒ reject).
bool accepts(const FsmDefinition &d, const Word &word)
{
    std::map<std::string, std::map<std::string, std::set<std::string>>> delta;
    std::map<std::string, std::set<std::string>> eps;
    for (const Transition &t : d.tr) {
        if (t.sym == fsmdef::kEpsilon) eps[t.from].insert(t.to);
        else delta[t.from][t.sym].insert(t.to);
    }
    std::set<std::string> cur = epsClose({d.initial}, eps);
    for (const std::string &sym : word) {
        std::set<std::string> next;
        for (const std::string &s : cur) {
            const auto di = delta.find(s);
            if (di == delta.end()) continue;
            const auto si = di->second.find(sym);
            if (si == di->second.end()) continue;
            for (const std::string &t : si->second)
                next.insert(t);
        }
        cur = epsClose(next, eps);
    }
    for (const std::string &a : d.accept)
        if (cur.count(a)) return true;
    return false;
}

Words wordsUpTo(const Word &sigma, int maxLen)
{
    Words words{Word{}};
    Words frontier{Word{}};
    for (int len = 1; len <= maxLen; ++len) {
        Words nextFrontier;
        for (const Word &w : frontier)
            for (const std::string &s : sigma) {
                Word nw = w; nw.push_back(s);
                nextFrontier.push_back(nw); words.push_back(nw);
            }
        frontier = nextFrontier;
    }
    return words;
}

// toRegex(fsm) -> toNfa -> same language as fsm, over all words up to maxLen.
bool roundTrips(const FsmDefinition &fsm, const Word &sigma, int maxLen = 6)
{
    const std::string rx = fsmtoregex::toRegex(fsm);
    std::string err;
    const FsmDefinition back = fsmregex::toNfa(rx, &err);
    if (!err.empty()) return false;
    for (const Word &w : wordsUpTo(sigma, maxLen))
        if (accepts(fsm, w) != accepts(back, w)) return false;
    return true;
}

FsmDefinition endsWithA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A"};
    d.initial = "s0";
    d.accept = {"A"};
    d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
            edge("A", "a", "A"), edge("A", "b", "s0")};
    return d;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmToRegexTests) {
 public:
    TEST_METHOD(EndsWithARoundTrips) {
        Assert::IsTrue(roundTrips(endsWithA(), {"a", "b"}));
    }

    TEST_METHOD(EvenOnesRoundTrips) {
        FsmDefinition d;
        d.symbols = {"0", "1"};
        d.states = {"even", "odd"};
        d.initial = "even";
        d.accept = {"even"};
        d.tr = {edge("even", "0", "even"), edge("even", "1", "odd"),
                edge("odd", "0", "odd"), edge("odd", "1", "even")};
        Assert::IsTrue(roundTrips(d, {"0", "1"}));
    }

    TEST_METHOD(SelfLoopStarRoundTrips) {
        // a*  — one accepting state with a self-loop.
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"q0"};
        d.initial = "q0";
        d.accept = {"q0"};
        d.tr = {edge("q0", "a", "q0")};
        Assert::IsTrue(roundTrips(d, {"a"}));
    }

    TEST_METHOD(EpsilonNfaRoundTrips) {
        // a*b*  built with an ε-move (nondeterministic input).
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"q0", "q1"};
        d.initial = "q0";
        d.accept = {"q1"};
        d.tr = {edge("q0", "a", "q0"), edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "b", "q1")};
        Assert::IsTrue(roundTrips(d, {"a", "b"}));
    }

    TEST_METHOD(EmptyLanguageIsEmptySet) {
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"s0", "s1"};
        d.initial = "s0";
        // no accepting states -> empty language
        d.tr = {edge("s0", "a", "s1")};
        // "\xE2\x88\x85" = U+2205 EMPTY SET (∅)
        Assert::AreEqual(std::string("\xE2\x88\x85"), fsmtoregex::toRegex(d));
    }

    TEST_METHOD(NoInitialReturnsEmptyString) {
        FsmDefinition d;  // no states / initial
        Assert::IsTrue(fsmtoregex::toRegex(d).empty());
    }

    TEST_METHOD(RecordsDerivation) {
        fsmderiv::Derivation trace;
        fsmtoregex::toRegex(endsWithA(), &trace);
        // one step per eliminated state (2) + the result step.
        Assert::AreEqual(std::size_t{3}, trace.size());
        // The QVariant model is gone; inspect the final Step directly. Its title
        // begins with "Resulting" (was model.last().toMap()["title"].startsWith).
        Assert::IsTrue(trace.back().title.rfind("Resulting", 0) == 0);
    }
};

}  // namespace fsm_domain_tests
