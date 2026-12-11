// Module-native unit tests for fsmequiv::equivalent (language equivalence +
// shortest distinguishing counterexample).
//
// Uses fsmanalyze::accepts too, to confirm each reported counterexample really is
// distinguishing (accepted by exactly one machine), and fsmregex::toNfa for the
// regex-equivalence path FsmViewModel::regexEquivalence relies on.
//
// Ported from the QtTest suite tst_fsmequiv.cpp to CppUnitTest + `import fsm.*`;
// no Qt. Words are std::vector<std::string>; labels/regexes are std::string.
#include "ModuleTestSupport.h"

import fsm.definition;
import fsm.equiv;
import fsm.analyze;
import fsm.regex;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// Minimal 2-state "ends with a".
FsmDefinition endsWithA_min()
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

// Redundant 3-state "ends with a" (A1, A2 equivalent).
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
    return d;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmEquivTests) {
 public:
    TEST_METHOD(EqualDespiteDifferentShapes) {
        const auto r = fsmequiv::equivalent(endsWithA_min(), endsWithA_redundant());
        Assert::IsTrue(r.known);
        Assert::IsTrue(r.equal);
    }

    TEST_METHOD(DifferentLanguagesHaveCounterexample) {
        // "ends with b" vs "ends with a".
        FsmDefinition endsWithB;
        endsWithB.symbols = {"a", "b"};
        endsWithB.states = {"s0", "B"};
        endsWithB.initial = "s0";
        endsWithB.accept = {"B"};
        endsWithB.tr = {edge("s0", "b", "B"), edge("s0", "a", "s0"),
                        edge("B", "b", "B"), edge("B", "a", "s0")};

        const auto r = fsmequiv::equivalent(endsWithA_min(), endsWithB);
        Assert::IsTrue(r.known);
        Assert::IsFalse(r.equal);
        Assert::IsFalse(r.counterexample.empty());
        // The counterexample is genuinely distinguishing.
        const bool inA = fsmanalyze::accepts(endsWithA_min(), r.counterexample);
        const bool inB = fsmanalyze::accepts(endsWithB, r.counterexample);
        Assert::IsTrue(inA != inB);
        Assert::AreEqual(inA, r.acceptedByA);
    }

    TEST_METHOD(NfaEqualsEquivalentDfa) {
        // NFA "ends with ab".
        FsmDefinition nfa;
        nfa.symbols = {"a", "b"};
        nfa.states = {"q0", "q1", "q2"};
        nfa.initial = "q0";
        nfa.accept = {"q2"};
        nfa.tr = {edge("q0", "a", "q0"), edge("q0", "b", "q0"),
                  edge("q0", "a", "q1"), edge("q1", "b", "q2")};

        // DFA "ends with ab".
        FsmDefinition dfa;
        dfa.symbols = {"a", "b"};
        dfa.states = {"s0", "sA", "sAB"};
        dfa.initial = "s0";
        dfa.accept = {"sAB"};
        dfa.tr = {edge("s0", "a", "sA"), edge("s0", "b", "s0"),
                  edge("sA", "a", "sA"), edge("sA", "b", "sAB"),
                  edge("sAB", "a", "sA"), edge("sAB", "b", "s0")};

        const auto r = fsmequiv::equivalent(nfa, dfa);
        Assert::IsTrue(r.known);
        Assert::IsTrue(r.equal);
    }

    TEST_METHOD(DifferentAlphabets) {
        // "ends with a" over {a,b} vs "a*" over {a}: different languages.
        FsmDefinition aStar;
        aStar.symbols = {"a"};
        aStar.states = {"q0"};
        aStar.initial = "q0";
        aStar.accept = {"q0"};
        aStar.tr = {edge("q0", "a", "q0")};

        const auto r = fsmequiv::equivalent(endsWithA_min(), aStar);
        Assert::IsTrue(r.known);
        Assert::IsFalse(r.equal);
        // The shortest distinguishing word here is λ (the empty word): "a*" accepts
        // it, "ends with a" rejects it — so counterexample is legitimately empty.
        const bool inA = fsmanalyze::accepts(endsWithA_min(), r.counterexample);
        const bool inB = fsmanalyze::accepts(aStar, r.counterexample);
        Assert::IsTrue(inA != inB);
        Assert::AreEqual(inA, r.acceptedByA);
    }

    TEST_METHOD(SelfEquivalent) {
        const auto r = fsmequiv::equivalent(endsWithA_min(), endsWithA_min());
        Assert::IsTrue(r.known);
        Assert::IsTrue(r.equal);
    }

    // The exact path FsmViewModel::regexEquivalence relies on: build an NFA from each
    // regex (Thompson), then run the equivalence check.
    TEST_METHOD(RegexPairEquivalence) {
        auto equivRegex = [](const std::string &r1, const std::string &r2) {
            std::string e1, e2;
            const FsmDefinition a = fsmregex::toNfa(r1, &e1);
            const FsmDefinition b = fsmregex::toNfa(r2, &e2);
            Assert::IsTrue(e1.empty() && e2.empty());  // was Q_ASSERT: both regexes parse
            return fsmequiv::equivalent(a, b);
        };

        // Different syntax, same language.
        Assert::IsTrue(equivRegex("(a|b)*", "(a*b*)*").equal);
        Assert::IsTrue(equivRegex("a(ba)*", "(ab)*a").equal);

        // Genuinely different languages → a distinguishing word.
        const fsmequiv::Result r = equivRegex("a*", "a*b*");
        Assert::IsTrue(r.known);
        Assert::IsFalse(r.equal);
        Assert::IsFalse(r.counterexample.empty());  // e.g. "b", in a*b* but not a*
    }
};

}  // namespace fsm_domain_tests
