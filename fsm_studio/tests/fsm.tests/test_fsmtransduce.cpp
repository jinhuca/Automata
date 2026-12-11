// Module-native unit tests for fsmtransduce (Moore / Mealy simulation +
// conversions, minimization, equivalence, composition). Ported from the QtTest
// suite tst_fsmtransduce.cpp to CppUnitTest + `import fsm.*`; no Qt. Words/labels
// are std::string.
//
// Checks explicit output strings, and the conversion invariants: Moore→Mealy
// reproduces the Moore output minus its initial symbol, and Mealy→Moore reproduces
// λ followed by exactly the Mealy output.
#include "ModuleTestSupport.h"

#include <algorithm>

import fsm.definition;
import fsm.derivation;
import fsm.transduce;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtransduce::Kind;
using fsmtransduce::Outputs;
using fsmtestsupport::Word;
using fsmtestsupport::assertWord;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// Split a string into its single-character symbols (the input words here are
// ASCII digits like "110").
Word w(const std::string &s)
{
    Word out;
    for (char c : s)
        out.push_back(std::string(1, c));
    return out;
}

bool hasState(const FsmDefinition &d, const std::string &s)
{
    return std::find(d.states.begin(), d.states.end(), s) != d.states.end();
}

// Parity-of-1s machine over {0,1}: s0 = even, s1 = odd.
FsmDefinition parityMachine()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"s0", "s1"};
    d.initial = "s0";
    d.accept = {"s0"};
    d.deterministic = true;
    d.tr = {edge("s0", "0", "s0"), edge("s0", "1", "s1"),
            edge("s1", "0", "s1"), edge("s1", "1", "s0")};
    return d;
}

Outputs mooreOutputs()
{
    Outputs o;
    o.moore["s0"] = "E";
    o.moore["s1"] = "O";
    return o;
}

Outputs mealyOutputs()
{
    Outputs o;
    o.mealy["s0"]["0"] = "e0";
    o.mealy["s0"]["1"] = "e1";
    o.mealy["s1"]["0"] = "o0";
    o.mealy["s1"]["1"] = "o1";
    return o;
}

// All words up to length `maxLen` over `sigma`, shortest first (includes λ).
std::vector<Word> wordsUpTo(const std::vector<std::string> &sigma, int maxLen)
{
    std::vector<Word> all;
    all.push_back(Word{});
    std::vector<Word> frontier{Word{}};
    for (int len = 1; len <= maxLen; ++len) {
        std::vector<Word> next;
        for (const Word &p : frontier)
            for (const std::string &s : sigma) {
                Word x = p;
                x.push_back(s);
                next.push_back(x);
            }
        all.insert(all.end(), next.begin(), next.end());
        frontier = next;
    }
    return all;
}

// The two transducers emit the same output (and agree on definedness) on every
// word up to `maxLen` — the real correctness criterion for minimization.
bool sameOutputs(const FsmDefinition &a, const Outputs &oa, const FsmDefinition &b,
                 const Outputs &ob, Kind k, int maxLen)
{
    for (const Word &word : wordsUpTo(a.symbols, maxLen)) {
        const auto ta = fsmtransduce::run(a, oa, k, word);
        const auto tb = fsmtransduce::run(b, ob, k, word);
        if (ta.ok != tb.ok || ta.output != tb.output)
            return false;
    }
    return true;
}

// The s0/s1-mergeable Moore machine reused by the equivalence tests.
FsmDefinition mergeMachine()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"s0", "s1", "s2"};
    d.initial = "s0";
    d.deterministic = true;
    d.tr = {edge("s0", "0", "s1"), edge("s0", "1", "s2"), edge("s1", "0", "s0"),
            edge("s1", "1", "s2"), edge("s2", "0", "s2"), edge("s2", "1", "s2")};
    return d;
}
Outputs mergeMoore()
{
    Outputs o;
    o.moore["s0"] = "a";
    o.moore["s1"] = "a";
    o.moore["s2"] = "b";
    return o;
}

// A single-state Mealy bit-inverter over {0,1}.
FsmDefinition inverter()
{
    FsmDefinition d;
    d.symbols = {"0", "1"};
    d.states = {"A"};
    d.initial = "A";
    d.deterministic = true;
    d.tr = {edge("A", "0", "A"), edge("A", "1", "A")};
    return d;
}
Outputs inverterOut()
{
    Outputs o;
    o.mealy["A"]["0"] = "1";
    o.mealy["A"]["1"] = "0";
    return o;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmTransduceTests) {
 public:
    TEST_METHOD(MooreRun) {
        const auto tr = fsmtransduce::run(parityMachine(), mooreOutputs(), Kind::Moore, w("110"));
        Assert::IsTrue(tr.ok);
        Assert::AreEqual(std::size_t{4}, tr.outputs.size());  // n + 1
        Assert::AreEqual(std::string("E O E E"), tr.output);
    }

    TEST_METHOD(MealyRun) {
        const auto tr = fsmtransduce::run(parityMachine(), mealyOutputs(), Kind::Mealy, w("10"));
        Assert::IsTrue(tr.ok);
        Assert::AreEqual(std::size_t{2}, tr.outputs.size());  // n
        Assert::AreEqual(std::string("e1 o0"), tr.output);
    }

    TEST_METHOD(UndefinedMoveStops) {
        // A machine missing a move: run stops with ok == false.
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"q0", "q1"};
        d.initial = "q0";
        d.deterministic = true;
        d.tr = {edge("q0", "a", "q1")};                 // q1 has no 'a' move
        Outputs o;
        o.moore["q0"] = "x";
        o.moore["q1"] = "y";
        const auto tr = fsmtransduce::run(d, o, Kind::Moore, w("aa"));
        Assert::IsFalse(tr.ok);
    }

    TEST_METHOD(MooreToMealyInvariant) {
        const FsmDefinition m = parityMachine();
        const Outputs moore = mooreOutputs();
        const Outputs mealy = fsmtransduce::mooreToMealy(m, moore);

        for (const std::string &word : {std::string("0"), std::string("1"), std::string("110"),
                                        std::string("0101"), std::string("111000")}) {
            const auto mo = fsmtransduce::run(m, moore, Kind::Moore, w(word));
            const auto me = fsmtransduce::run(m, mealy, Kind::Mealy, w(word));
            Assert::IsTrue(mo.ok && me.ok);
            // Moore output without its leading (initial-state) symbol == Mealy output.
            assertWord(me.outputs, Word(mo.outputs.begin() + 1, mo.outputs.end()), L"moore.mid(1)");
        }
    }

    TEST_METHOD(MealyToMooreInvariant) {
        const FsmDefinition m = parityMachine();
        const Outputs mealy = mealyOutputs();
        const auto conv = fsmtransduce::mealyToMoore(m, mealy);

        for (const std::string &word : {std::string(""), std::string("1"), std::string("10"),
                                        std::string("1101"), std::string("000111")}) {
            const auto me = fsmtransduce::run(m, mealy, Kind::Mealy, w(word));
            const auto mo = fsmtransduce::run(conv.def, conv.out, Kind::Moore, w(word));
            Assert::IsTrue(me.ok && mo.ok);
            Assert::IsTrue(mo.outputs.front().empty());    // start copy emits λ
            // then exactly the Mealy output
            assertWord(me.outputs, Word(mo.outputs.begin() + 1, mo.outputs.end()), L"moore.mid(1)");
        }
    }

    TEST_METHOD(MealyToMooreStructure) {
        const auto conv = fsmtransduce::mealyToMoore(parityMachine(), mealyOutputs());
        Assert::IsTrue(hasState(conv.def, conv.def.initial));             // valid start
        Assert::IsTrue(fsmtransduce::mooreOut(conv.out, conv.def.initial).empty());  // start outputs λ
        // Every state has a recorded Moore output.
        for (const std::string &s : conv.def.states)
            Assert::IsTrue(conv.out.moore.contains(s));
    }

    TEST_METHOD(MinimizeMooreMerges) {
        // s0, s1 both output "a" and mirror each other's moves ⇒ equivalent, merge.
        FsmDefinition d;
        d.symbols = {"0", "1"};
        d.states = {"s0", "s1", "s2"};
        d.initial = "s0";
        d.deterministic = true;
        d.tr = {edge("s0", "0", "s1"), edge("s0", "1", "s2"), edge("s1", "0", "s0"),
                edge("s1", "1", "s2"), edge("s2", "0", "s2"), edge("s2", "1", "s2")};
        Outputs o;
        o.moore["s0"] = "a";
        o.moore["s1"] = "a";
        o.moore["s2"] = "b";
        const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
        Assert::AreEqual(std::size_t{2}, r.def.states.size());
        Assert::IsTrue(sameOutputs(d, o, r.def, r.out, Kind::Moore, 7));
    }

    TEST_METHOD(MinimizeMealyMerges) {
        // p0, p1 share output on every symbol and mirror moves ⇒ merge.
        FsmDefinition d;
        d.symbols = {"0", "1"};
        d.states = {"p0", "p1", "q"};
        d.initial = "p0";
        d.deterministic = true;
        d.tr = {edge("p0", "0", "p1"), edge("p0", "1", "q"), edge("p1", "0", "p0"),
                edge("p1", "1", "q"), edge("q", "0", "q"), edge("q", "1", "q")};
        Outputs o;
        o.mealy["p0"]["0"] = "x";
        o.mealy["p0"]["1"] = "y";
        o.mealy["p1"]["0"] = "x";
        o.mealy["p1"]["1"] = "y";
        o.mealy["q"]["0"] = "z";
        o.mealy["q"]["1"] = "z";
        const auto r = fsmtransduce::minimize(d, o, Kind::Mealy);
        Assert::AreEqual(std::size_t{2}, r.def.states.size());
        Assert::IsTrue(sameOutputs(d, o, r.def, r.out, Kind::Mealy, 7));
    }

    TEST_METHOD(MinimizeKeepsMinimal) {
        // Running-value-mod-3 Moore machine: all three outputs differ ⇒ already minimal.
        FsmDefinition d;
        d.symbols = {"0", "1"};
        d.states = {"r0", "r1", "r2"};
        d.initial = "r0";
        d.deterministic = true;
        d.tr = {edge("r0", "0", "r0"), edge("r0", "1", "r1"), edge("r1", "0", "r2"),
                edge("r1", "1", "r0"), edge("r2", "0", "r1"), edge("r2", "1", "r2")};
        Outputs o;
        o.moore["r0"] = "0";
        o.moore["r1"] = "1";
        o.moore["r2"] = "2";
        const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
        Assert::AreEqual(std::size_t{3}, r.def.states.size());
        Assert::IsTrue(sameOutputs(d, o, r.def, r.out, Kind::Moore, 7));
    }

    TEST_METHOD(MinimizeDropsUnreachable) {
        FsmDefinition d;
        d.symbols = {"0", "1"};
        d.states = {"a", "b", "dead"};
        d.initial = "a";
        d.deterministic = true;
        d.tr = {edge("a", "0", "b"), edge("a", "1", "a"), edge("b", "0", "b"),
                edge("b", "1", "a"), edge("dead", "0", "dead"), edge("dead", "1", "dead")};
        Outputs o;
        o.moore["a"] = "0";
        o.moore["b"] = "1";
        o.moore["dead"] = "9";
        const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
        Assert::IsFalse(hasState(r.def, "dead"));
        Assert::AreEqual(std::size_t{2}, r.def.states.size());
    }

    TEST_METHOD(MinimizeKeepsDifferentOutputsApart) {
        // Mirror moves but different outputs ⇒ must NOT merge.
        FsmDefinition d;
        d.symbols = {"0", "1"};
        d.states = {"a", "b"};
        d.initial = "a";
        d.deterministic = true;
        d.tr = {edge("a", "0", "b"), edge("a", "1", "b"), edge("b", "0", "a"), edge("b", "1", "a")};
        Outputs o;
        o.moore["a"] = "p";
        o.moore["b"] = "q";
        const auto r = fsmtransduce::minimize(d, o, Kind::Moore);
        Assert::AreEqual(std::size_t{2}, r.def.states.size());
    }

    TEST_METHOD(MinimizeRecordsDerivation) {
        FsmDefinition d;
        d.symbols = {"0", "1"};
        d.states = {"s0", "s1", "s2"};
        d.initial = "s0";
        d.deterministic = true;
        d.tr = {edge("s0", "0", "s1"), edge("s0", "1", "s2"), edge("s1", "0", "s0"),
                edge("s1", "1", "s2"), edge("s2", "0", "s2"), edge("s2", "1", "s2")};
        Outputs o;
        o.moore["s0"] = "a";
        o.moore["s1"] = "a";
        o.moore["s2"] = "b";
        fsmderiv::Derivation trace;
        fsmtransduce::minimize(d, o, Kind::Moore, &trace);
        // reachable + initial partition + at least one refinement round.
        Assert::IsTrue(trace.size() >= 3);
        Assert::AreEqual(std::string("Remove unreachable states"), trace.front().title);
    }

    TEST_METHOD(EquivReflexive) {
        const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(),
                                                mergeMoore(), Kind::Moore);
        Assert::IsTrue(r.known);
        Assert::IsTrue(r.equal);
    }

    TEST_METHOD(EquivWithMinimization) {
        // A transducer is equivalent to its own minimization.
        const FsmDefinition m = mergeMachine();
        const Outputs o = mergeMoore();
        const auto mn = fsmtransduce::minimize(m, o, Kind::Moore);
        const auto r = fsmtransduce::equivalent(m, o, mn.def, mn.out, Kind::Moore);
        Assert::IsTrue(r.known);
        Assert::IsTrue(r.equal);
    }

    TEST_METHOD(EquivDifferentOutput) {
        Outputs o2 = mergeMoore();
        o2.moore["s2"] = "c";
        const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(), o2,
                                                Kind::Moore);
        Assert::IsTrue(r.known);
        Assert::IsFalse(r.equal);
        assertWord(Word{"1"}, r.counterexample, L"counterexample");  // shortest word reaching s2
        Assert::AreEqual(std::string("a b"), r.outA);
        Assert::AreEqual(std::string("a c"), r.outB);
    }

    TEST_METHOD(EquivDifferentStartOutput) {
        Outputs o2 = mergeMoore();
        o2.moore["s0"] = "Z";
        const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(), o2,
                                                Kind::Moore);
        Assert::IsTrue(r.known);
        Assert::IsFalse(r.equal);
        Assert::IsTrue(r.counterexample.empty());         // λ already distinguishes them
    }

    TEST_METHOD(EquivMealyFlip) {
        FsmDefinition inc;
        inc.symbols = {"0", "1"};
        inc.states = {"C", "N"};
        inc.initial = "C";
        inc.deterministic = true;
        inc.tr = {edge("C", "0", "N"), edge("C", "1", "C"), edge("N", "0", "N"), edge("N", "1", "N")};
        Outputs me;
        me.mealy["C"]["0"] = "1";
        me.mealy["C"]["1"] = "0";
        me.mealy["N"]["0"] = "0";
        me.mealy["N"]["1"] = "1";
        Outputs me2 = me;
        me2.mealy["N"]["1"] = "0";                         // flip one output
        const auto r = fsmtransduce::equivalent(inc, me, inc, me2, Kind::Mealy);
        Assert::IsTrue(r.known);
        Assert::IsFalse(r.equal);
        Assert::IsFalse(r.counterexample.empty());
    }

    TEST_METHOD(EquivDefinednessMismatch) {
        FsmDefinition full;
        full.symbols = {"0", "1"};
        full.states = {"C", "N"};
        full.initial = "C";
        full.deterministic = true;
        full.tr = {edge("C", "0", "N"), edge("C", "1", "C"), edge("N", "0", "N"), edge("N", "1", "N")};
        Outputs me;
        me.mealy["C"]["0"] = "1";
        me.mealy["C"]["1"] = "0";
        me.mealy["N"]["0"] = "0";
        me.mealy["N"]["1"] = "1";
        FsmDefinition partial = full;
        partial.tr = {edge("C", "0", "N"), edge("C", "1", "C"), edge("N", "0", "N")};  // N has no '1'
        const auto r = fsmtransduce::equivalent(full, me, partial, me, Kind::Mealy);
        Assert::IsTrue(r.known);
        Assert::IsFalse(r.equal);                          // one gets stuck where the other continues
    }

    TEST_METHOD(ComposeInverseIsIdentity) {
        // invert ∘ invert = identity.
        const auto c = fsmtransduce::composeMealy(inverter(), inverterOut(), inverter(), inverterOut());
        Assert::IsTrue(c.ok);
        const auto t = fsmtransduce::run(c.def, c.out, Kind::Mealy, w("0110"));
        Assert::IsTrue(t.ok);
        Assert::AreEqual(std::string("0 1 1 0"), t.output);
    }

    TEST_METHOD(ComposeLambdaOutput) {
        // first emits λ on 0 and "x" on 1; second reads x→z. A λ feeds second nothing.
        FsmDefinition f;
        f.symbols = {"0", "1"};
        f.states = {"A"};
        f.initial = "A";
        f.deterministic = true;
        f.tr = {edge("A", "0", "A"), edge("A", "1", "A")};
        Outputs fo;
        fo.mealy["A"]["0"] = "";
        fo.mealy["A"]["1"] = "x";
        FsmDefinition s;
        s.symbols = {"x"};
        s.states = {"B"};
        s.initial = "B";
        s.deterministic = true;
        s.tr = {edge("B", "x", "B")};
        Outputs so;
        so.mealy["B"]["x"] = "z";
        const auto c = fsmtransduce::composeMealy(f, fo, s, so);
        Assert::IsTrue(c.ok);
        const auto t = fsmtransduce::run(c.def, c.out, Kind::Mealy, w("101"));
        Assert::IsTrue(t.ok);
        Assert::AreEqual(std::size_t{3}, t.outputs.size());
        Assert::AreEqual(std::string("z"), t.outputs.at(0));
        Assert::IsTrue(t.outputs.at(1).empty());           // λ from the 0 step
        Assert::AreEqual(std::string("z"), t.outputs.at(2));
    }

    TEST_METHOD(ComposeStuckWhenSecondCannotRead) {
        // first emits "q", which second has no move for ⇒ the composed move is undefined.
        FsmDefinition f;
        f.symbols = {"0"};
        f.states = {"A"};
        f.initial = "A";
        f.deterministic = true;
        f.tr = {edge("A", "0", "A")};
        Outputs fo;
        fo.mealy["A"]["0"] = "q";
        FsmDefinition s;
        s.symbols = {"x"};
        s.states = {"B"};
        s.initial = "B";
        s.deterministic = true;
        s.tr = {edge("B", "x", "B")};
        Outputs so;
        so.mealy["B"]["x"] = "z";
        const auto c = fsmtransduce::composeMealy(f, fo, s, so);
        Assert::IsTrue(c.ok);
        Assert::IsTrue(c.def.tr.empty());                  // nothing composable
    }

    TEST_METHOD(EquivRecordsDerivation) {
        Outputs o2 = mergeMoore();
        o2.moore["s2"] = "c";                              // force a difference
        fsmderiv::Derivation trace;
        const auto r = fsmtransduce::equivalent(mergeMachine(), mergeMoore(), mergeMachine(), o2,
                                                Kind::Moore, &trace);
        Assert::IsFalse(r.equal);
        Assert::IsTrue(trace.size() >= 2);                 // walk + verdict
        Assert::AreEqual(std::string("Verdict"), trace.back().title);
    }

    TEST_METHOD(ComposeRecordsDerivation) {
        fsmderiv::Derivation trace;
        const auto c = fsmtransduce::composeMealy(inverter(), inverterOut(), inverter(), inverterOut(),
                                                  &trace);
        Assert::IsTrue(c.ok);
        Assert::IsTrue(trace.size() >= 1);
        Assert::AreEqual(std::string("Build the cascade"), trace.front().title);
        Assert::IsFalse(trace.front().rows.empty());       // at least one composed transition
    }
};

}  // namespace fsm_domain_tests
