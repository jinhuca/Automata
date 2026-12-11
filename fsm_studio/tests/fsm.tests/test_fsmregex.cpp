// Module-native unit tests for fsmregex::toNfa (Thompson's construction).
// Ported from the QtTest suite tst_fsmregex.cpp to CppUnitTest + `import fsm.*`;
// no Qt. Words are std::vector<std::string>; the ε-NFA is simulated directly
// (subset + ε-closure) and its accepted language compared, over every word up to
// a bounded length, against a hand-written predicate for the regex.
#include "ModuleTestSupport.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

import fsm.definition;
import fsm.derivation;
import fsm.regex;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::Word;
using fsmtestsupport::Words;

namespace {

// ε-closure of a state set over the NFA's ε-moves.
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

// Subset simulation of the ε-NFA on a word (list of single-symbol strings).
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

// The NFA from `regex` agrees with `oracle` on every word over `sigma` up to len.
bool matches(const std::string &regex, const Word &sigma,
             std::function<bool(const Word &)> oracle, int maxLen = 6)
{
    std::string err;
    const FsmDefinition d = fsmregex::toNfa(regex, &err);
    if (!err.empty()) return false;
    for (const Word &w : wordsUpTo(sigma, maxLen))
        if (accepts(d, w) != oracle(w)) return false;
    return true;
}

bool allSame(const Word &w, const std::string &sym)
{
    for (const std::string &s : w) if (s != sym) return false;
    return true;
}

bool contains(const std::vector<std::string> &v, const std::string &x)
{
    return std::find(v.cbegin(), v.cend(), x) != v.cend();
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmRegexTests) {
 public:
    TEST_METHOD(Literal) {
        Assert::IsTrue(matches("a", {"a", "b"}, [](const Word &w) {
            return w.size() == 1 && w.front() == "a";
        }));
    }

    TEST_METHOD(Concatenation) {
        Assert::IsTrue(matches("ab", {"a", "b"}, [](const Word &w) {
            return w == Word({"a", "b"});
        }));
    }

    TEST_METHOD(UnionOp) {
        Assert::IsTrue(matches("a|b", {"a", "b"}, [](const Word &w) {
            return w.size() == 1;  // exactly one symbol, either a or b
        }));
    }

    TEST_METHOD(KleeneStar) {
        Assert::IsTrue(matches("a*", {"a", "b"}, [](const Word &w) {
            return allSame(w, "a");  // zero or more a's (incl. empty)
        }));
    }

    TEST_METHOD(AStarBStar) {
        Assert::IsTrue(matches("a*b*", {"a", "b"}, [](const Word &w) {
            std::size_t i = 0; while (i < w.size() && w[i] == "a") ++i;
            std::size_t j = i; while (j < w.size() && w[j] == "b") ++j;
            return j == w.size();  // a^i b^k
        }));
    }

    TEST_METHOD(OneOrMore) {
        Assert::IsTrue(matches("a+", {"a", "b"}, [](const Word &w) {
            return w.size() >= 1 && allSame(w, "a");
        }));
    }

    TEST_METHOD(Optional) {
        Assert::IsTrue(matches("a?", {"a", "b"}, [](const Word &w) {
            return w.empty() || (w.size() == 1 && w.front() == "a");
        }));
    }

    TEST_METHOD(Grouping) {
        // (a|b)*abb — ends with "abb".
        Assert::IsTrue(matches("(a|b)*abb", {"a", "b"}, [](const Word &w) {
            const std::size_t n = w.size();
            return n >= 3 && w[n - 3] == "a" && w[n - 2] == "b" && w[n - 1] == "b";
        }));
    }

    TEST_METHOD(EpsilonLiteral) {
        // Regex is the ε glyph (U+03B5), spelled via fsmdef::kEpsilon.
        Assert::IsTrue(matches(fsmdef::kEpsilon, {"a"},
                               [](const Word &w) { return w.empty(); }));
    }

    TEST_METHOD(EmptyRegexIsEpsilon) {
        Assert::IsTrue(matches("", {"a"}, [](const Word &w) { return w.empty(); }));
        // An empty alternative also means ε: "a|" == a | ε.
        Assert::IsTrue(matches("a|", {"a", "b"}, [](const Word &w) {
            return w.empty() || (w.size() == 1 && w.front() == "a");
        }));
    }

    TEST_METHOD(SingleInitialAndAccept) {
        std::string err;
        const FsmDefinition d = fsmregex::toNfa("(a|b)*", &err);
        Assert::IsTrue(err.empty());
        Assert::AreEqual(std::size_t{1}, d.accept.size());
        Assert::IsFalse(d.initial.empty());
        Assert::IsTrue(contains(d.states, d.initial));
        Assert::IsTrue(contains(d.states, d.accept.front()));
    }

    TEST_METHOD(CollectsAlphabet) {
        std::string err;
        const FsmDefinition d = fsmregex::toNfa("a(b|c)*", &err);
        Assert::IsTrue(err.empty());
        Assert::AreEqual(std::size_t{3}, d.symbols.size());
        Assert::IsTrue(contains(d.symbols, "a"));
        Assert::IsTrue(contains(d.symbols, "b"));
        Assert::IsTrue(contains(d.symbols, "c"));
        Assert::IsFalse(contains(d.symbols, fsmdef::kEpsilon));  // ε is never in Σ
    }

    TEST_METHOD(ParseErrors) {
        std::string err;
        fsmregex::toNfa("(a", &err);
        Assert::IsFalse(err.empty());        // unmatched '('
        err.clear();
        fsmregex::toNfa("a)", &err);
        Assert::IsFalse(err.empty());        // trailing ')'
        err.clear();
        fsmregex::toNfa("*a", &err);
        Assert::IsFalse(err.empty());        // nothing to repeat
        err.clear();
        // Valid expressions set no error.
        fsmregex::toNfa("a**", &err);
        Assert::IsTrue(err.empty());
        err.clear();
        fsmregex::toNfa("a b c", &err);      // whitespace ignored
        Assert::IsTrue(err.empty());
    }
};

}  // namespace fsm_domain_tests
