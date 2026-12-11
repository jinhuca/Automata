// Module-native unit tests for fsmclosure (complement / union / intersection /
// difference / reverse / star / concat / symmetric-difference / containment).
// Ported from the QtTest suite tst_fsmclosure.cpp to CppUnitTest + `import fsm.*`;
// no Qt. Words are std::vector<std::string>.
//
// Correctness is checked *pointwise*: the produced machine must agree with the
// defining boolean identity on every word up to a bound (a brute-force language
// sample), plus structural invariants via fsmanalyze / fsmequiv (double complement
// ≡ identity; a disjoint intersection is empty).
#include "ModuleTestSupport.h"

import fsm.definition;
import fsm.analyze;
import fsm.closure;
import fsm.equiv;
import fsm.derivation;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::Word;
using fsmtestsupport::Words;
using fsmtestsupport::assertWord;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// "ends with a" over {a,b}.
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

// "ends with b" over {a,b}.
FsmDefinition endsWithB()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"s0", "B"};
    d.initial = "s0";
    d.accept = {"B"};
    d.tr = {edge("s0", "b", "B"), edge("s0", "a", "s0"),
            edge("B", "b", "B"), edge("B", "a", "s0")};
    return d;
}

// "contains a" over {a,b} (partial: no move for b at the start is auto-trapped by
// determinisation — it just stays).
FsmDefinition containsA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1"};
    d.initial = "q0";
    d.accept = {"q1"};
    d.tr = {edge("q0", "a", "q1"), edge("q0", "b", "q0"),
            edge("q1", "a", "q1"), edge("q1", "b", "q1")};
    return d;
}

// "exactly b" over {a,b}: L = { "b" }.
FsmDefinition justB()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"t0", "t1"};
    d.initial = "t0";
    d.accept = {"t1"};
    d.tr = {edge("t0", "b", "t1")};
    return d;
}

// Every word over {a,b} up to `maxLen` (includes ε), for a pointwise comparison.
Words wordsUpTo(int maxLen)
{
    Words out;
    out.push_back(Word{});  // ε
    Words frontier{Word{}};
    for (int len = 1; len <= maxLen; ++len) {
        Words nextF;
        for (const Word &w : frontier)
            for (const std::string &s : {std::string("a"), std::string("b")}) {
                Word nw = w;
                nw.push_back(s);
                nextF.push_back(nw);
                out.push_back(nw);
            }
        frontier = nextF;
    }
    return out;
}

// The word's symbols concatenated into one string (symbols here are single chars).
std::string joined(const Word &w)
{
    std::string out;
    for (const std::string &s : w)
        out += s;
    return out;
}

bool endsWithStr(const std::string &s, const std::string &suf)
{
    return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmClosureTests) {
 public:
    TEST_METHOD(ComplementFlipsEveryWord) {
        const FsmDefinition a = endsWithA();
        const FsmDefinition c = fsmclosure::complement(a);
        for (const Word &w : wordsUpTo(5))
            Assert::AreEqual(!fsmanalyze::accepts(a, w), fsmanalyze::accepts(c, w));
    }

    TEST_METHOD(DoubleComplementIsIdentity) {
        const FsmDefinition a = containsA();
        const FsmDefinition cc = fsmclosure::complement(fsmclosure::complement(a));
        const auto r = fsmequiv::equivalent(a, cc);
        Assert::IsTrue(r.known);
        Assert::IsTrue(r.equal);
    }

    TEST_METHOD(UnionMatchesEither) {
        const FsmDefinition a = endsWithA();
        const FsmDefinition b = endsWithB();
        const FsmDefinition u = fsmclosure::combine(a, b, fsmclosure::BinOp::Union);
        for (const Word &w : wordsUpTo(5))
            Assert::AreEqual(fsmanalyze::accepts(a, w) || fsmanalyze::accepts(b, w),
                             fsmanalyze::accepts(u, w));
    }

    TEST_METHOD(IntersectionMatchesBoth) {
        const FsmDefinition a = endsWithA();
        const FsmDefinition b = containsA();
        const FsmDefinition i = fsmclosure::combine(a, b, fsmclosure::BinOp::Intersection);
        for (const Word &w : wordsUpTo(5))
            Assert::AreEqual(fsmanalyze::accepts(a, w) && fsmanalyze::accepts(b, w),
                             fsmanalyze::accepts(i, w));
    }

    TEST_METHOD(IntersectionDisjointIsEmpty) {
        // A word cannot end in both 'a' and 'b': the intersection is the empty language.
        const FsmDefinition i =
            fsmclosure::combine(endsWithA(), endsWithB(), fsmclosure::BinOp::Intersection);
        const fsmanalyze::Analysis an = fsmanalyze::analyze(i);
        Assert::IsTrue(an.empty);
    }

    TEST_METHOD(DifferenceMatchesAndNot) {
        const FsmDefinition a = containsA();
        const FsmDefinition b = endsWithA();
        const FsmDefinition d = fsmclosure::combine(a, b, fsmclosure::BinOp::Difference);
        for (const Word &w : wordsUpTo(5))
            Assert::AreEqual(fsmanalyze::accepts(a, w) && !fsmanalyze::accepts(b, w),
                             fsmanalyze::accepts(d, w));
    }

    TEST_METHOD(UnionResultIsDeterministic) {
        const FsmDefinition u =
            fsmclosure::combine(endsWithA(), endsWithB(), fsmclosure::BinOp::Union);
        Assert::IsTrue(u.deterministic);
        Assert::IsFalse(u.states.empty());
        Assert::IsTrue(u.accept.size() <= u.states.size());
    }

    // combine() fills the derivation with the product construction: a rule step, a
    // reachable-pairs table (4 columns, with the accepting pairs tinted), and a
    // summary — without changing the machine it builds.
    TEST_METHOD(CombineRecordsDerivation) {
        const FsmDefinition a = endsWithA(), b = endsWithB();
        const FsmDefinition plain = fsmclosure::combine(a, b, fsmclosure::BinOp::Union);

        fsmderiv::Derivation d;
        const FsmDefinition narrated = fsmclosure::combine(a, b, fsmclosure::BinOp::Union, &d);

        // The narration doesn't change the result.
        assertWord(plain.states, narrated.states, L"states");
        assertWord(plain.accept, narrated.accept, L"accept");

        Assert::AreEqual(std::size_t{3}, d.size());         // rule · reachable pairs · summary
        Assert::AreEqual(std::size_t{4}, d.at(1).columns.size());  // pair · A? · B? · in result?
        Assert::IsFalse(d.at(1).rows.empty());
        Assert::IsFalse(d.at(1).classes.empty());  // ends-with-a ∪ ends-with-b has accepting pairs
    }

    TEST_METHOD(ReverseMatchesReversedWords) {
        // reverse("ends with a") = "starts with a".
        const FsmDefinition r = fsmclosure::reverse(endsWithA());
        for (const Word &w : wordsUpTo(6)) {
            const std::string s = joined(w);
            Assert::AreEqual(!s.empty() && s.front() == 'a', fsmanalyze::accepts(r, w));
        }
    }

    TEST_METHOD(StarMatchesKleene) {
        // Every word of "ends with a" ends in 'a', so L* = {ε} ∪ { w : w ends with a }.
        const FsmDefinition s = fsmclosure::star(endsWithA());
        for (const Word &w : wordsUpTo(6)) {
            const std::string j = joined(w);
            Assert::AreEqual(j.empty() || j.back() == 'a', fsmanalyze::accepts(s, w));
        }
    }

    TEST_METHOD(StarAcceptsEmptyWord) {
        const FsmDefinition s = fsmclosure::star(endsWithA());
        Assert::IsTrue(fsmanalyze::accepts(s, Word{}));   // ε ∈ L*
    }

    TEST_METHOD(ConcatMatchesSplit) {
        // ("ends with a")·("exactly b") = "ends with ab".
        const FsmDefinition c = fsmclosure::concat(endsWithA(), justB());
        for (const Word &w : wordsUpTo(6)) {
            const std::string j = joined(w);
            Assert::AreEqual(endsWithStr(j, "ab"), fsmanalyze::accepts(c, w));
        }
    }

    TEST_METHOD(SymDiffMatchesXor) {
        // L(A △ B) must equal L(A) XOR L(B) on every word up to the bound.
        const FsmDefinition a = endsWithA();
        const FsmDefinition b = containsA();
        const auto r = fsmclosure::symmetricDifference(a, b);
        for (const Word &w : wordsUpTo(5))
            Assert::AreEqual(fsmanalyze::accepts(a, w) != fsmanalyze::accepts(b, w),
                             fsmanalyze::accepts(r.def, w));
    }

    TEST_METHOD(SymDiffEquivalentHasNoWitness) {
        // A machine against itself: no word distinguishes them, so no witness and the
        // product language is empty.
        const FsmDefinition a = endsWithA();
        const auto r = fsmclosure::symmetricDifference(a, a);
        Assert::IsTrue(r.equivalent);
        Assert::IsTrue(r.witness.empty());
        Assert::IsTrue(r.word.empty());
        for (const Word &w : wordsUpTo(6))
            Assert::IsFalse(fsmanalyze::accepts(r.def, w));
    }

    TEST_METHOD(SymDiffDistinguishesDifferent) {
        // "ends with a" vs "ends with b" differ; the returned shortest word must be
        // accepted by exactly one of them (a genuine distinguishing word).
        const FsmDefinition a = endsWithA();
        const FsmDefinition b = endsWithB();
        const auto r = fsmclosure::symmetricDifference(a, b);
        Assert::IsFalse(r.equivalent);
        Assert::IsFalse(r.witness.empty());
        Assert::IsTrue(fsmanalyze::accepts(a, r.word) != fsmanalyze::accepts(b, r.word));
        Assert::IsTrue(fsmanalyze::accepts(r.def, r.word));   // the product accepts its own witness
    }

    TEST_METHOD(ContainmentMatchesAndNot) {
        // L(A \ B) must equal "A accepts AND B rejects" on every word up to the bound.
        const FsmDefinition a = containsA();
        const FsmDefinition b = endsWithA();
        const auto r = fsmclosure::containment(a, b);
        for (const Word &w : wordsUpTo(5))
            Assert::AreEqual(fsmanalyze::accepts(a, w) && !fsmanalyze::accepts(b, w),
                             fsmanalyze::accepts(r.def, w));
    }

    TEST_METHOD(ContainmentHoldsForSubset) {
        // Every word ending in 'a' contains an 'a', so "ends with a" ⊆ "contains a":
        // no counterexample, no witness, and the product language is empty.
        const auto r = fsmclosure::containment(endsWithA(), containsA());
        Assert::IsTrue(r.contained);
        Assert::IsTrue(r.witness.empty());
        Assert::IsTrue(r.word.empty());
        for (const Word &w : wordsUpTo(6))
            Assert::IsFalse(fsmanalyze::accepts(r.def, w));
    }

    TEST_METHOD(ContainmentFindsCounterexample) {
        // "contains a" ⊄ "ends with a" (e.g. "ab" contains an 'a' but doesn't end in one).
        // The returned shortest word must be accepted by A and rejected by B.
        const FsmDefinition a = containsA();
        const FsmDefinition b = endsWithA();
        const auto r = fsmclosure::containment(a, b);
        Assert::IsFalse(r.contained);
        Assert::IsFalse(r.witness.empty());
        Assert::IsTrue(fsmanalyze::accepts(a, r.word));        // A accepts the counterexample
        Assert::IsFalse(fsmanalyze::accepts(b, r.word));       // B rejects it
        Assert::IsTrue(fsmanalyze::accepts(r.def, r.word));    // the product accepts its own witness
    }
};

}  // namespace fsm_domain_tests
