// Module-native unit tests for fsmlearn::learn (Angluin's L✶ active DFA
// learning). Ported from the QtTest suite tst_fsmlearn.cpp to CppUnitTest +
// `import fsm.*`; no Qt. Words/labels are std::string.
//
// For each target we assert the learned machine is (a) language-equivalent to the
// target, (b) a complete deterministic DFA, and (c) minimal — minimizing it
// changes no state count — which is the defining guarantee of L✶. Query stats are
// sanity-checked too.
#include "ModuleTestSupport.h"

#include <map>
#include <set>

import fsm.definition;
import fsm.derivation;
import fsm.equiv;
import fsm.learn;
import fsm.minimize;
import fsm.regex;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmtestsupport::widen;

namespace {

// Every state has exactly one outgoing transition per alphabet symbol, no ε.
bool isCompleteDfa(const FsmDefinition &d)
{
    std::map<std::string, std::set<std::string>> out;
    for (const fsmdef::Transition &t : d.tr) {
        if (t.sym == fsmdef::kEpsilon)
            return false;
        out[t.from].insert(t.sym);
    }
    for (const std::string &s : d.states) {
        const auto it = out.find(s);
        const std::size_t n = (it == out.end()) ? 0 : it->second.size();
        if (n != d.symbols.size())
            return false;
    }
    return true;
}

// Learn from `target` and assert the three invariants; return the learned DFA.
FsmDefinition learnAndCheck(const FsmDefinition &target, int expectedStates = -1)
{
    std::string err;
    fsmlearn::Stats stats;
    const FsmDefinition L = fsmlearn::learn(target, &err, nullptr, &stats);
    Assert::IsTrue(err.empty(), widen(err).c_str());
    Assert::IsFalse(L.states.empty());
    Assert::IsTrue(fsmequiv::equivalent(target, L).equal);  // (a) same language
    Assert::IsTrue(L.deterministic);                        // (b) deterministic …
    Assert::IsTrue(isCompleteDfa(L));                       //     … and complete
    const FsmDefinition m = fsmminimize::minimize(L);       // (c) already minimal
    Assert::AreEqual(m.states.size(), L.states.size());
    Assert::AreEqual(static_cast<int>(L.states.size()), stats.states);  // stats populated
    Assert::IsTrue(stats.membershipQueries > 0);
    Assert::IsTrue(stats.equivalenceQueries >= 1);
    if (expectedStates >= 0)
        Assert::AreEqual(expectedStates, static_cast<int>(L.states.size()));
    return L;
}

FsmDefinition fromRegex(const std::string &rx)
{
    std::string err;
    const FsmDefinition d = fsmregex::toNfa(rx, &err);
    return d;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmLearnTests) {
 public:
    // (a|b)*abb — the classic 4-state minimal DFA.
    TEST_METHOD(EndsWithAbb) {
        learnAndCheck(fromRegex("(a|b)*abb"), 4);
    }

    // a*b*  — a^i b^j, a 3-state minimal DFA (start, seen-b, dead).
    TEST_METHOD(AStarBStar) {
        learnAndCheck(fromRegex("a*b*"), 3);
    }

    // (a|b)* — universal; a single accepting state.
    TEST_METHOD(Universal) {
        learnAndCheck(fromRegex("(a|b)*"), 1);
    }

    // a|b — exactly one symbol: start, accept, dead.
    TEST_METHOD(SingleSymbol) {
        learnAndCheck(fromRegex("a|b"), 3);
    }

    // (aa)* — an even number of a's; two states (parity).
    TEST_METHOD(EvenNumberOfA) {
        learnAndCheck(fromRegex("(aa)*"), 2);
    }

    // Empty language over {a,b}: a single non-accepting sink.
    TEST_METHOD(EmptyLanguage) {
        FsmDefinition d;
        d.states = {"q0"};
        d.symbols = {"a", "b"};
        d.initial = "q0";
        d.tr = {{"q0", "a", "q0"}, {"q0", "b", "q0"}};
        const FsmDefinition L = learnAndCheck(d, 1);
        Assert::IsTrue(L.accept.empty());
    }

    // Only the empty word ε over {a,b}: accepting start + dead state.
    TEST_METHOD(EpsilonOnly) {
        FsmDefinition d;
        d.states = {"q0", "dead"};
        d.symbols = {"a", "b"};
        d.initial = "q0";
        d.accept = {"q0"};
        d.tr = {
            {"q0", "a", "dead"}, {"q0", "b", "dead"},
            {"dead", "a", "dead"}, {"dead", "b", "dead"},
        };
        learnAndCheck(d, 2);
    }
};

}  // namespace fsm_domain_tests
