// Module-native unit tests for fsmgrammar: right-linear grammar <-> NFA.
// Ported from the QtTest suite tst_fsmgrammar.cpp to CppUnitTest + `import fsm.*`;
// no Qt. The generated epsilon-NFA is simulated directly (subset + epsilon-closure)
// and its accepted language compared against a hand-written predicate, over every
// word up to a bounded length. The FSM->grammar direction is checked by a
// round-trip: a known NFA -> grammar -> NFA must accept the same language.
#include "ModuleTestSupport.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

import fsm.definition;
import fsm.derivation;
import fsm.grammar;
import fsm.regex;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::Word;
using fsmtestsupport::Words;

namespace {

// Is `x` an element of `v`? (QStringList::contains over a std::vector<std::string>.)
bool has(const std::vector<std::string> &v, const std::string &x)
{
    return std::find(v.begin(), v.end(), x) != v.end();
}

// epsilon-closure of a state set over the NFA's epsilon-moves.
std::set<std::string> epsClose(std::set<std::string> set,
                               const std::map<std::string, std::set<std::string>> &eps)
{
    std::vector<std::string> work(set.begin(), set.end());
    while (!work.empty()) {
        const std::string s = work.back();
        work.pop_back();
        const auto it = eps.find(s);
        if (it == eps.end()) continue;
        for (const std::string &t : it->second)
            if (!set.count(t)) { set.insert(t); work.push_back(t); }
    }
    return set;
}

// Subset simulation of the epsilon-NFA on a word (list of single-symbol strings).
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

// The NFA from `grammar` agrees with `oracle` on every word over `sigma` up to len.
bool grammarMatches(const std::string &grammar, const Word &sigma,
                    std::function<bool(const Word &)> oracle, int maxLen = 6)
{
    std::string err;
    const FsmDefinition d = fsmgrammar::toNfa(grammar, &err);
    if (!err.empty()) return false;
    for (const Word &w : wordsUpTo(sigma, maxLen))
        if (accepts(d, w) != oracle(w)) return false;
    return true;
}

// Two machines accept exactly the same words over `sigma` up to len.
bool langEqual(const FsmDefinition &a, const FsmDefinition &b, const Word &sigma,
               int maxLen = 6)
{
    for (const Word &w : wordsUpTo(sigma, maxLen))
        if (accepts(a, w) != accepts(b, w)) return false;
    return true;
}

bool allSame(const Word &w, const std::string &sym)
{
    for (const std::string &s : w) if (s != sym) return false;
    return true;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmGrammarTests) {
 public:
    // S -> a S | b S | b   — every nonempty word ending in b.
    TEST_METHOD(EndsInB) {
        Assert::IsTrue(grammarMatches("S -> a S | b S | b", Word{"a", "b"}, [](const Word &w) {
            return !w.empty() && w.back() == "b";
        }));
    }

    // S -> a S | ε   — a* (including the empty word).
    TEST_METHOD(AStarViaEpsilon) {
        Assert::IsTrue(grammarMatches("S -> a S | \xCE\xB5", Word{"a", "b"}, [](const Word &w) {
            return allSame(w, "a");
        }));
    }

    // S -> A ; A -> a A | ε   — the unit production S -> A is an ε-move; language a*.
    TEST_METHOD(UnitProduction) {
        Assert::IsTrue(grammarMatches("S -> A\nA -> a A | \xCE\xB5", Word{"a", "b"}, [](const Word &w) {
            return allSame(w, "a");
        }));
    }

    // S -> a A | ε ; A -> a S   — an even number of a's.
    TEST_METHOD(EvenAsTwoNonterminals) {
        Assert::IsTrue(grammarMatches("S -> a A | \xCE\xB5\nA -> a S", Word{"a"}, [](const Word &w) {
            return w.size() % 2 == 0;
        }));
    }

    // S -> a b S | ε   — (ab)* ; the two-terminal run chains through a fresh state.
    TEST_METHOD(MultiTerminalRun) {
        Assert::IsTrue(grammarMatches("S -> a b S | \xCE\xB5", Word{"a", "b"}, [](const Word &w) {
            if (w.size() % 2 != 0) return false;
            for (std::size_t i = 0; i < w.size(); i += 2)
                if (w[i] != "a" || w[i + 1] != "b") return false;
            return true;
        }));
    }

    TEST_METHOD(CollectsAlphabetAndStart) {
        std::string err;
        const FsmDefinition d = fsmgrammar::toNfa("S -> a A | b\nA -> c A | \xCE\xB5", &err);
        Assert::IsTrue(err.empty());
        Assert::AreEqual(std::string("S"), d.initial);     // first LHS is the start symbol
        Assert::AreEqual(std::size_t{3}, d.symbols.size());
        Assert::IsTrue(has(d.symbols, "a"));
        Assert::IsTrue(has(d.symbols, "b"));
        Assert::IsTrue(has(d.symbols, "c"));
        Assert::IsFalse(has(d.symbols, fsmdef::kEpsilon));  // ε is never in Σ
        Assert::IsTrue(has(d.states, "S"));
        Assert::IsTrue(has(d.states, "A"));
    }

    TEST_METHOD(ParseErrors) {
        std::string err;
        fsmgrammar::toNfa("", &err);
        Assert::IsFalse(err.empty());        // empty grammar
        err.clear();
        fsmgrammar::toNfa("S a S", &err);
        Assert::IsFalse(err.empty());        // no arrow
        err.clear();
        fsmgrammar::toNfa("S T -> a", &err);
        Assert::IsFalse(err.empty());        // multi-token left-hand side
        err.clear();
        // Valid grammar sets no error (and '→' / '::=' arrows are accepted).
        fsmgrammar::toNfa("S \xE2\x86\x92 a S | \xCE\xB5", &err);
        Assert::IsTrue(err.empty());
        err.clear();
        fsmgrammar::toNfa("S ::= a S | \xCE\xB5", &err);
        Assert::IsTrue(err.empty());
    }

    // A nonterminal before the end of an alternative is left-linear, not right-linear.
    TEST_METHOD(RightLinearViolation) {
        std::string err;
        fsmgrammar::toNfa("S -> S a | \xCE\xB5", &err);
        Assert::IsFalse(err.empty());
    }

    // NFA -> grammar -> NFA preserves the language (regex-built source machine).
    TEST_METHOD(RoundTripFromNfa) {
        std::string err;
        const FsmDefinition src = fsmregex::toNfa("(a|b)*abb", &err);
        Assert::IsTrue(err.empty());
        const std::string grammar = fsmgrammar::fromFsm(src);
        Assert::IsFalse(grammar.empty());
        const FsmDefinition back = fsmgrammar::toNfa(grammar, &err);
        Assert::IsTrue(err.empty());
        Assert::IsTrue(langEqual(src, back, Word{"a", "b"}, 6));
    }

    // Round-trip a complete DFA that has a dead trap state (-> ∅ production path).
    TEST_METHOD(RoundTripDfaWithTrap) {
        // Over {a,b}: accept only "a". q0 -a-> q1 (accept); everything else -> dead.
        FsmDefinition d;
        d.states = {"q0", "q1", "dead"};
        d.symbols = {"a", "b"};
        d.initial = "q0";
        d.accept = {"q1"};
        d.tr = {
            {"q0", "a", "q1"}, {"q0", "b", "dead"},
            {"q1", "a", "dead"}, {"q1", "b", "dead"},
            {"dead", "a", "dead"}, {"dead", "b", "dead"},
        };
        const std::string grammar = fsmgrammar::fromFsm(d);
        Assert::IsFalse(grammar.empty());
        std::string err;
        const FsmDefinition back = fsmgrammar::toNfa(grammar, &err);
        Assert::IsTrue(err.empty());
        Assert::IsTrue(langEqual(d, back, Word{"a", "b"}, 5));
        // Only "a" is accepted.
        Assert::IsTrue(accepts(back, Word{"a"}));
        Assert::IsFalse(accepts(back, Word{}));
        Assert::IsFalse(accepts(back, Word{"b"}));
        Assert::IsFalse(accepts(back, Word{"a", "a"}));
    }
};

}  // namespace fsm_domain_tests
