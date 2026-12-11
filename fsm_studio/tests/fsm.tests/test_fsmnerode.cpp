// Module-native unit tests for fsmnerode::distinguish (Myhill-Nerode
// table-filling). Ported from the QtTest suite tst_fsmnerode.cpp to CppUnitTest +
// `import fsm.*`; no Qt. Checks the equivalence partition on machines whose
// classes are known by hand, that a partial DFA is completed correctly, and that
// the derivation trace is produced. Classes are std::vector<std::vector<std::string>>.
#include "ModuleTestSupport.h"

#include <algorithm>
#include <set>

import fsm.definition;
import fsm.derivation;
import fsm.nerode;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// A class list as a canonical set-of-sets of sorted member strings, so order
// doesn't matter in comparisons.
std::set<std::string> canon(const std::vector<std::vector<std::string>> &classes)
{
    std::set<std::string> out;
    for (std::vector<std::string> c : classes) {
        std::sort(c.begin(), c.end());
        std::string joined;
        for (std::size_t i = 0; i < c.size(); ++i) {
            if (i) joined += '|';
            joined += c[i];
        }
        out.insert(joined);
    }
    return out;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmNerodeTests) {
 public:
    TEST_METHOD(MinimalDfaAllDistinct) {
        // Minimal "ends with a": the two states are distinguishable.
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "A"};
        d.initial = "s0";
        d.accept = {"A"};
        d.deterministic = true;
        d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
                edge("A", "a", "A"), edge("A", "b", "s0")};

        const auto r = fsmnerode::distinguish(d, nullptr);
        Assert::IsTrue(r.deterministic);
        Assert::AreEqual(std::size_t{2}, r.classes.size());
    }

    TEST_METHOD(RedundantStatesMerge) {
        // Redundant "ends with a": A1, A2 are equivalent -> {s0}, {A1, A2}.
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "A1", "A2"};
        d.initial = "s0";
        d.accept = {"A1", "A2"};
        d.deterministic = true;
        d.tr = {edge("s0", "a", "A1"), edge("s0", "b", "s0"),
                edge("A1", "a", "A2"), edge("A1", "b", "s0"),
                edge("A2", "a", "A1"), edge("A2", "b", "s0")};

        const auto r = fsmnerode::distinguish(d, nullptr);
        Assert::IsTrue(r.deterministic);
        Assert::AreEqual(std::size_t{2}, r.classes.size());
        const std::set<std::string> expected{"s0", "A1|A2"};
        Assert::IsTrue(canon(r.classes) == expected);
    }

    TEST_METHOD(PartialDfaCompleted) {
        // "starts with a": from s0, only `a` is defined; the missing `b` move must be
        // trapped internally. s0, A (accepting, self-loops) stay distinct. The trap is
        // kept out of the reported classes.
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "A"};
        d.initial = "s0";
        d.accept = {"A"};
        d.deterministic = true;
        d.tr = {edge("s0", "a", "A"), edge("A", "a", "A"), edge("A", "b", "A")};

        const auto r = fsmnerode::distinguish(d, nullptr);
        Assert::IsTrue(r.deterministic);
        // Only the two declared states are reported (no "∅").
        std::vector<std::string> all;
        for (const std::vector<std::string> &c : r.classes)
            all.insert(all.end(), c.begin(), c.end());
        Assert::IsTrue(std::find(all.begin(), all.end(), std::string("\xE2\x88\x85")) == all.end());
        Assert::AreEqual(std::size_t{2}, all.size());
        // s0 and A differ (one accepts), so two classes.
        Assert::AreEqual(std::size_t{2}, r.classes.size());
    }

    TEST_METHOD(NfaRejected) {
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"q0", "q1", "q2"};
        d.initial = "q0";
        d.accept = {"q2"};
        d.deterministic = false;    // two targets on 'a'
        d.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2")};

        const auto r = fsmnerode::distinguish(d, nullptr);
        Assert::IsFalse(r.deterministic);
        Assert::IsTrue(r.classes.empty());
    }

    TEST_METHOD(TraceProduced) {
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "A1", "A2"};
        d.initial = "s0";
        d.accept = {"A1", "A2"};
        d.deterministic = true;
        d.tr = {edge("s0", "a", "A1"), edge("s0", "b", "s0"),
                edge("A1", "a", "A2"), edge("A1", "b", "s0"),
                edge("A2", "a", "A1"), edge("A2", "b", "s0")};

        fsmderiv::Derivation trace;
        const auto r = fsmnerode::distinguish(d, &trace);
        Assert::IsTrue(r.deterministic);
        // At least a base step and a final classes step.
        Assert::IsTrue(trace.size() >= 2);
        Assert::IsFalse(trace.front().title.empty());
        // The final step tints the final classes.
        Assert::AreEqual(r.classes.size(), trace.back().classes.size());
    }
};

}  // namespace fsm_domain_tests
