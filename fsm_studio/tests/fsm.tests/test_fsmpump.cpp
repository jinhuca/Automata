// Module-native unit tests for fsmpump (the pumping-lemma tool).
// Ported from the QtTest suite tst_fsmpump.cpp to CppUnitTest + `import fsm.*`; no
// Qt. The core guarantees are checked structurally: for an infinite language a
// decomposition x y z with |y| >= 1 and |x y| <= p is produced, and every pumped
// word x y^i z is accepted; for a finite or empty language nothing is pumped.
// Words are std::vector<std::string>.
#include "ModuleTestSupport.h"

import fsm.definition;
import fsm.analyze;
import fsm.pump;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::Word;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// "ends with a" over {a,b} — infinite.
FsmDefinition endsWithA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    d.accept = {"s1"};
    d.deterministic = true;
    d.tr = {edge("s0", "a", "s1"), edge("s0", "b", "s0"),
            edge("s1", "a", "s1"), edge("s1", "b", "s0")};
    return d;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmPumpTests) {
 public:
    TEST_METHOD(InfiniteIsPumpable) {
        const auto r = fsmpump::analyse(endsWithA());
        Assert::IsTrue(r.found);
        Assert::IsTrue(r.pumpingLength >= 1);
        Assert::IsFalse(r.y.empty());                     // |y| >= 1
        Assert::IsFalse(r.samples.empty());
    }

    TEST_METHOD(EveryPumpStaysInLanguage) {
        const FsmDefinition d = endsWithA();
        const auto r = fsmpump::analyse(d, 6);
        Assert::IsTrue(r.found);
        // Each reported sample is flagged accepted …
        for (const fsmpump::Sample &s : r.samples)
            Assert::IsTrue(s.accepted);
        // … and independently, x y^i z really is in L for a range of i.
        for (int i = 0; i <= 8; ++i) {
            Word w = r.x;
            for (int t = 0; t < i; ++t)
                w.insert(w.end(), r.y.begin(), r.y.end());
            w.insert(w.end(), r.z.begin(), r.z.end());
            Assert::IsTrue(fsmanalyze::accepts(d, w));
        }
    }

    TEST_METHOD(PumpBoundsHold) {
        const auto r = fsmpump::analyse(endsWithA());
        Assert::IsTrue(r.found);
        Assert::IsTrue(r.y.size() >= 1);                  // |y| >= 1
        Assert::IsTrue(r.x.size() + r.y.size()
                       <= static_cast<std::size_t>(r.pumpingLength));  // |xy| <= p
    }

    TEST_METHOD(FiniteIsNotPumpable) {
        // Accepts only "a b".
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"q0", "q1", "q2"};
        d.initial = "q0";
        d.accept = {"q2"};
        d.deterministic = true;
        d.tr = {edge("q0", "a", "q1"), edge("q1", "b", "q2")};
        const auto r = fsmpump::analyse(d);
        Assert::IsFalse(r.found);
        Assert::IsFalse(r.note.empty());
    }

    TEST_METHOD(EmptyIsNotPumpable) {
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"z"};
        d.initial = "z";
        d.deterministic = true;
        d.tr = {edge("z", "a", "z")};
        const auto r = fsmpump::analyse(d);
        Assert::IsFalse(r.found);
    }

    TEST_METHOD(NfaIsPumpable) {
        // NFA for (a|b)* a (a|b): guess the second-to-last symbol is 'a'. Infinite.
        FsmDefinition n;
        n.symbols = {"a", "b"};
        n.states = {"n0", "n1", "n2"};
        n.initial = "n0";
        n.accept = {"n2"};
        n.deterministic = false;
        n.tr = {edge("n0", "a", "n0"), edge("n0", "b", "n0"), edge("n0", "a", "n1"),
                edge("n1", "a", "n2"), edge("n1", "b", "n2")};
        const auto r = fsmpump::analyse(n, 5);
        Assert::IsTrue(r.found);
        for (const fsmpump::Sample &s : r.samples)
            Assert::IsTrue(s.accepted);                   // verified against the NFA itself
    }
};

}  // namespace fsm_domain_tests
