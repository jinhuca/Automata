// Module-native unit tests for fsmanalyze::analyze/enumerate/accepts
// (language-property analysis). Ported from the QtTest suite tst_fsmanalyze.cpp
// to CppUnitTest + `import fsm.*`; no Qt. Words are std::vector<std::string>.
#include "ModuleTestSupport.h"

import fsm.definition;
import fsm.analyze;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::Word;
using fsmtestsupport::Words;
using fsmtestsupport::assertWord;
using fsmtestsupport::assertWords;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// Minimal "ends with a" DFA over {a,b} (total, minimal, infinite).
FsmDefinition endsWithA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "A"};
    d.initial = "s0";
    d.accept = {"A"};
    d.tr = {edge("s0", "a", "A"), edge("s0", "b", "s0"),
            edge("A", "a", "A"), edge("A", "b", "s0")};
    d.deterministic = true;
    return d;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmAnalyzeTests) {
 public:
    TEST_METHOD(EndsWithAProperties) {
        const auto a = fsmanalyze::analyze(endsWithA());
        Assert::IsTrue(a.deterministic);
        Assert::AreEqual(2, a.stateCount);
        Assert::IsFalse(a.empty);
        Assert::IsFalse(a.finite);          // infinite (loops)
        Assert::IsTrue(a.total);
        Assert::IsTrue(a.minimal);
        Assert::IsTrue(a.universalKnown);
        Assert::IsFalse(a.universal);
        Assert::IsTrue(a.hasShortestAccepted);
        assertWord(Word{"a"}, a.shortestAccepted, L"shortestAccepted");
        Assert::IsTrue(a.hasShortestRejected);
        assertWord(Word{}, a.shortestRejected, L"shortestRejected");  // ε rejected (s0 not accepting)
    }

    TEST_METHOD(FiniteLanguage) {
        // Accepts only "a b" (partial DFA).
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"s0", "s1", "s2"};
        d.initial = "s0";
        d.accept = {"s2"};
        d.tr = {edge("s0", "a", "s1"), edge("s1", "b", "s2")};
        d.deterministic = true;

        const auto a = fsmanalyze::analyze(d);
        Assert::IsFalse(a.empty);
        Assert::IsTrue(a.finite);
        Assert::IsFalse(a.total);           // partial
        Assert::IsTrue(a.hasShortestAccepted);
        assertWord(Word{"a", "b"}, a.shortestAccepted, L"shortestAccepted");
    }

    TEST_METHOD(EmptyLanguage) {
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"s0", "s1"};
        d.initial = "s0";           // no accepting states
        d.tr = {edge("s0", "a", "s1")};
        d.deterministic = true;

        const auto a = fsmanalyze::analyze(d);
        Assert::IsTrue(a.empty);
        Assert::IsTrue(a.finite);
        Assert::IsFalse(a.hasShortestAccepted);
        Assert::IsTrue(a.universalKnown);
        Assert::IsFalse(a.universal);
    }

    TEST_METHOD(UniversalLanguage) {
        // a*  over Σ = {a}: one accepting state with a self-loop = Σ*.
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"q0"};
        d.initial = "q0";
        d.accept = {"q0"};
        d.tr = {edge("q0", "a", "q0")};
        d.deterministic = true;

        const auto a = fsmanalyze::analyze(d);
        Assert::IsFalse(a.empty);
        Assert::IsFalse(a.finite);
        Assert::IsTrue(a.universalKnown);
        Assert::IsTrue(a.universal);
        Assert::IsFalse(a.hasShortestRejected);
        Assert::IsTrue(a.hasShortestAccepted);
        assertWord(Word{}, a.shortestAccepted, L"shortestAccepted");  // ε (q0 accepting)
    }

    TEST_METHOD(ShortestAcceptedWord) {
        // Needs exactly "a a a" to accept (chain).
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"p0", "p1", "p2", "p3"};
        d.initial = "p0";
        d.accept = {"p3"};
        d.tr = {edge("p0", "a", "p1"), edge("p1", "a", "p2"), edge("p2", "a", "p3")};
        d.deterministic = true;

        const auto a = fsmanalyze::analyze(d);
        Assert::IsTrue(a.hasShortestAccepted);
        assertWord(Word{"a", "a", "a"}, a.shortestAccepted, L"shortestAccepted");
        Assert::IsTrue(a.finite);
    }

    TEST_METHOD(NfaIsAnalyzed) {
        // ε-NFA for a*b* : nondeterministic, infinite, accepts ε.
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"q0", "q1"};
        d.initial = "q0";
        d.accept = {"q1"};
        d.tr = {edge("q0", "a", "q0"), edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "b", "q1")};
        d.deterministic = false;

        const auto a = fsmanalyze::analyze(d);
        Assert::IsFalse(a.deterministic);
        Assert::IsFalse(a.empty);
        Assert::IsFalse(a.finite);
        Assert::IsTrue(a.hasShortestAccepted);
        assertWord(Word{}, a.shortestAccepted, L"shortestAccepted");  // ε accepted via the ε-move
        // "b a" is rejected (a after b is impossible) — a shortest rejected word exists.
        Assert::IsTrue(a.hasShortestRejected);
    }

    TEST_METHOD(AcceptsWords) {
        const FsmDefinition d = endsWithA();  // ends with 'a'
        Assert::IsTrue(fsmanalyze::accepts(d, Word{"a"}));
        Assert::IsTrue(fsmanalyze::accepts(d, Word{"b", "b", "a"}));
        Assert::IsFalse(fsmanalyze::accepts(d, Word{"a", "b"}));
        Assert::IsFalse(fsmanalyze::accepts(d, Word{}));          // ε rejected (s0 not accepting)
        Assert::IsFalse(fsmanalyze::accepts(d, Word{"a", "z"})); // unknown symbol ⇒ stuck ⇒ reject

        // ε-NFA for a*b* accepts ε and "a a b".
        FsmDefinition n;
        n.symbols = {"a", "b"};
        n.states = {"q0", "q1"};
        n.initial = "q0";
        n.accept = {"q1"};
        n.tr = {edge("q0", "a", "q0"), edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "b", "q1")};
        Assert::IsTrue(fsmanalyze::accepts(n, Word{}));           // ε via the ε-move
        Assert::IsTrue(fsmanalyze::accepts(n, Word{"a", "a", "b"}));
        Assert::IsFalse(fsmanalyze::accepts(n, Word{"b", "a"})); // a after b impossible
    }

    TEST_METHOD(EnumerateOrdersAndClassifies) {
        const auto e = fsmanalyze::enumerate(endsWithA(), 8, 10);
        // Shortest accepted word is "a"; every accepted word ends in 'a'.
        Assert::IsFalse(e.accepted.empty());
        assertWord(Word{"a"}, e.accepted.front(), L"first accepted");
        for (const Word &w : e.accepted) {
            Assert::IsFalse(w.empty());
            Assert::AreEqual(std::string("a"), w.back());
        }
        // Length-lex order: lengths never decrease.
        for (std::size_t i = 1; i < e.accepted.size(); ++i)
            Assert::IsTrue(e.accepted.at(i).size() >= e.accepted.at(i - 1).size());
        // ε is rejected and comes first.
        Assert::IsFalse(e.rejected.empty());
        Assert::IsTrue(e.rejected.front().empty());
        // The language is infinite, so both lists overflow their cap.
        Assert::IsTrue(e.moreAccepted);
        Assert::IsTrue(e.moreRejected);
    }

    TEST_METHOD(EnumerateFiniteIsComplete) {
        // Accepts only {ε, "a", "aa"} over {a}: a complete, exhaustive accepted list.
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"q0", "q1", "q2", "dead"};
        d.initial = "q0";
        d.accept = {"q0", "q1", "q2"};
        d.deterministic = true;
        d.tr = {edge("q0", "a", "q1"), edge("q1", "a", "q2"), edge("q2", "a", "dead"),
                edge("dead", "a", "dead")};
        const auto e = fsmanalyze::enumerate(d, 20, 12);
        Assert::AreEqual(std::size_t{3}, e.accepted.size());
        Assert::IsFalse(e.moreAccepted);                // the whole (finite) language is listed
        assertWord(Word{}, e.accepted.at(0), L"accepted[0]");
        assertWord(Word{"a"}, e.accepted.at(1), L"accepted[1]");
        assertWord(Word{"a", "a"}, e.accepted.at(2), L"accepted[2]");
    }

    TEST_METHOD(EnumerateEmptyHasNoAccepted) {
        FsmDefinition d;
        d.symbols = {"a", "b"};
        d.states = {"z"};
        d.initial = "z";
        d.deterministic = true;
        d.tr = {edge("z", "a", "z"), edge("z", "b", "z")};
        const auto e = fsmanalyze::enumerate(d, 5, 6);
        Assert::IsTrue(e.accepted.empty());           // empty language
        Assert::IsFalse(e.moreAccepted);
        Assert::IsFalse(e.rejected.empty());          // but plenty of rejected words
        Assert::IsTrue(e.rejected.front().empty());   // ε rejected, first
    }
};

}  // namespace fsm_domain_tests
