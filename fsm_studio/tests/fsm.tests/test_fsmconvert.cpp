// Module-native unit tests for fsmconvert::removeEpsilon (ε-NFA → equivalent
// ε-free NFA) and fsmconvert::completeDfa (partial → total DFA).
//
// Correctness is checked by language equivalence to the original via fsmequiv
// (which determinises internally, so it handles ε-moves) plus the structural
// invariants the construction guarantees: no ε-transitions remain, the start
// state is unchanged, and a start whose ε-closure reaches an accepting state
// becomes accepting (so the empty word is preserved).
//
// Ported from the QtTest suite tst_fsmconvert.cpp to CppUnitTest + `import fsm.*`;
// no Qt. Words/labels are std::string.
#include "ModuleTestSupport.h"

import fsm.definition;
import fsm.convert;
import fsm.equiv;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::assertWord;

namespace {

// U+2205 EMPTY SET — the trap state added by completeDfa (explicit UTF-8 bytes).
const std::string kTrap = "\xE2\x88\x85";

// Vector-membership helper (std::vector<std::string> has no .contains).
bool contains(const std::vector<std::string> &v, const std::string &x)
{
    for (const std::string &e : v)
        if (e == x)
            return true;
    return false;
}

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

int countEpsilon(const FsmDefinition &d)
{
    int n = 0;
    for (const Transition &t : d.tr)
        if (t.sym == fsmdef::kEpsilon)
            ++n;
    return n;
}

// True iff every (state, non-ε symbol) has at least one outgoing move.
bool isTotal(const FsmDefinition &d)
{
    std::vector<std::string> have;  // "from\x1Fsym"
    for (const Transition &t : d.tr)
        have.push_back(t.from + "\x1f" + t.sym);
    for (const std::string &s : d.states)
        for (const std::string &sym : d.symbols)
            if (sym != fsmdef::kEpsilon && !contains(have, s + "\x1f" + sym))
                return false;
    return true;
}

// A *partial* DFA over {a,b} accepting exactly {"a"}: q0 —a→ q1 (accept); q0 on b
// and q1 on a/b have no move, so the machine is missing three (state, symbol) moves.
FsmDefinition partialJustA()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1"};
    d.initial = "q0";
    d.accept = {"q1"};
    d.tr = {edge("q0", "a", "q1")};
    return d;
}

// ε-NFA for a*b* over {a,b}: q0 —ε→ q1 —a→ q1 —ε→ q2 —b→ q2, accepting q2. ε ∈ L,
// since q0 reaches the accepting q2 through ε-moves alone.
FsmDefinition aStarBStar()
{
    FsmDefinition d;
    d.symbols = {"a", "b"};
    d.states = {"q0", "q1", "q2"};
    d.initial = "q0";
    d.accept = {"q2"};
    d.tr = {edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "a", "q1"),
            edge("q1", fsmdef::kEpsilon, "q2"), edge("q2", "b", "q2")};
    return d;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmConvertTests) {
 public:
    TEST_METHOD(RemoveEpsilonKeepsLanguage) {
        const FsmDefinition e = aStarBStar();
        const FsmDefinition out = fsmconvert::removeEpsilon(e);

        Assert::AreEqual(0, countEpsilon(out));          // every ε-move folded away
        Assert::AreEqual(e.initial, out.initial);        // start state unchanged
        assertWord(e.states, out.states, L"states");     // same states

        const fsmequiv::Result r = fsmequiv::equivalent(e, out);
        Assert::IsTrue(r.known);
        Assert::IsTrue(r.equal,
                       L"epsilon-removed NFA must accept the same language as the epsilon-NFA");
    }

    TEST_METHOD(RemoveEpsilonPreservesEmptyWord) {
        // q0 only reaches the accepting q2 via ε; after removal q0 itself must accept.
        const FsmDefinition out = fsmconvert::removeEpsilon(aStarBStar());
        Assert::IsTrue(contains(out.accept, "q0"),
                       L"a start whose epsilon-closure meets F must become accepting");
    }

    TEST_METHOD(RemoveEpsilonIsNoOpWhenAlreadyFree) {
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"s0", "s1"};
        d.initial = "s0";
        d.accept = {"s1"};
        d.tr = {edge("s0", "a", "s1"), edge("s1", "a", "s1")};

        const FsmDefinition out = fsmconvert::removeEpsilon(d);
        Assert::AreEqual(0, countEpsilon(out));
        const fsmequiv::Result r = fsmequiv::equivalent(d, out);
        Assert::IsTrue(r.known && r.equal);
    }

    TEST_METHOD(CompleteMakesTotalSameLanguage) {
        const FsmDefinition p = partialJustA();
        Assert::IsFalse(isTotal(p), L"fixture must start partial");

        const FsmDefinition out = fsmconvert::completeDfa(p);
        Assert::IsTrue(isTotal(out),
                       L"completed DFA must have a move for every (state, symbol)");
        Assert::IsTrue(contains(out.states, kTrap), L"a trap state (empty set) must be added");
        Assert::IsFalse(contains(out.accept, kTrap), L"the trap must be non-accepting");

        const fsmequiv::Result r = fsmequiv::equivalent(p, out);
        Assert::IsTrue(r.known);
        Assert::IsTrue(
            r.equal,
            L"completion routes missing moves to a dead state - language is unchanged");
    }

    TEST_METHOD(CompleteIsNoOpWhenTotal) {
        // A total DFA over {a} (every state has an a-move): s0 —a→ s1 —a→ s1.
        FsmDefinition d;
        d.symbols = {"a"};
        d.states = {"s0", "s1"};
        d.initial = "s0";
        d.accept = {"s1"};
        d.tr = {edge("s0", "a", "s1"), edge("s1", "a", "s1")};
        Assert::IsTrue(isTotal(d));

        const FsmDefinition out = fsmconvert::completeDfa(d);
        Assert::IsFalse(contains(out.states, kTrap), L"no trap when already total");
        assertWord(d.states, out.states, L"states");
        const fsmequiv::Result r = fsmequiv::equivalent(d, out);
        Assert::IsTrue(r.known && r.equal);
    }
};

}  // namespace fsm_domain_tests
