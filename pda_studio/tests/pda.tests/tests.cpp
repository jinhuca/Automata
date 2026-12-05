#include "CppUnitTest.h"

#include <string>
#include <string_view>
#include <vector>

import pda;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace {

using Pda = pda::npda<std::string, char, char>;

// a^n b^n by empty stack.
Pda anbn_empty_stack() {
  Pda m;
  m.start("q")
      .startStack('Z')
      .acceptingBy(pda::accept_mode::empty_stack)
      .on("q", 'a', 'Z', "q", {'A', 'Z'})
      .on("q", 'a', 'A', "q", {'A', 'A'})
      .onEps("q", 'Z', "q", {})
      .on("q", 'b', 'A', "p", {})
      .on("p", 'b', 'A', "p", {})
      .onEps("p", 'Z', "p", {});
  return m;
}

// a^n b^n by final state (reach accepting state r with the Z still on the stack).
Pda anbn_final_state() {
  Pda m;
  m.start("q")
      .startStack('Z')
      .acceptingBy(pda::accept_mode::final_state)
      .accept("r")
      .on("q", 'a', 'Z', "q", {'A', 'Z'})
      .on("q", 'a', 'A', "q", {'A', 'A'})
      .onEps("q", 'Z', "r", {'Z'})  // empty input: accept directly
      .on("q", 'b', 'A', "p", {})
      .on("p", 'b', 'A', "p", {})
      .onEps("p", 'Z', "r", {'Z'});  // all A's matched: go to accepting r
  return m;
}

// Balanced parentheses by empty stack.
Pda parens() {
  Pda m;
  m.start("q")
      .startStack('Z')
      .acceptingBy(pda::accept_mode::empty_stack)
      .on("q", '(', 'Z', "q", {'(', 'Z'})
      .on("q", '(', '(', "q", {'(', '('})
      .on("q", ')', '(', "q", {})
      .onEps("q", 'Z', "q", {});
  return m;
}

}  // namespace

namespace pda_tests {

TEST_CLASS(EmptyStackAcceptance) {
 public:
  TEST_METHOD(AcceptsBalancedAnBn) {
    auto m = anbn_empty_stack();
    Assert::IsTrue(m.accepts(std::string_view{""}));
    Assert::IsTrue(m.accepts(std::string_view{"ab"}));
    Assert::IsTrue(m.accepts(std::string_view{"aabb"}));
    Assert::IsTrue(m.accepts(std::string_view{"aaabbb"}));
  }

  TEST_METHOD(RejectsUnbalancedAnBn) {
    auto m = anbn_empty_stack();
    Assert::IsFalse(m.accepts(std::string_view{"aab"}));
    Assert::IsFalse(m.accepts(std::string_view{"abb"}));
    Assert::IsFalse(m.accepts(std::string_view{"ba"}));
    Assert::IsFalse(m.accepts(std::string_view{"abab"}));
  }
};

TEST_CLASS(FinalStateAcceptance) {
 public:
  TEST_METHOD(AcceptsBalancedAnBn) {
    auto m = anbn_final_state();
    Assert::IsTrue(m.accepts(std::string_view{""}));
    Assert::IsTrue(m.accepts(std::string_view{"ab"}));
    Assert::IsTrue(m.accepts(std::string_view{"aaabbb"}));
  }

  TEST_METHOD(RejectsUnbalanced) {
    auto m = anbn_final_state();
    Assert::IsFalse(m.accepts(std::string_view{"aab"}));
    Assert::IsFalse(m.accepts(std::string_view{"b"}));
  }
};

TEST_CLASS(BalancedParentheses) {
 public:
  TEST_METHOD(AcceptsBalanced) {
    auto m = parens();
    Assert::IsTrue(m.accepts(std::string_view{""}));
    Assert::IsTrue(m.accepts(std::string_view{"()"}));
    Assert::IsTrue(m.accepts(std::string_view{"(())"}));
    Assert::IsTrue(m.accepts(std::string_view{"(()())"}));
  }

  TEST_METHOD(RejectsUnbalanced) {
    auto m = parens();
    Assert::IsFalse(m.accepts(std::string_view{"(()"}));
    Assert::IsFalse(m.accepts(std::string_view{"())"}));
    Assert::IsFalse(m.accepts(std::string_view{")("}));
  }
};

TEST_CLASS(LiveRun) {
 public:
  TEST_METHOD(StepByChoiceConsumesAndAccepts) {
    auto m = anbn_empty_stack();
    m.reset(std::string_view{"aabb"});
    int guard = 0;
    while(++guard < 100) {
      auto moves = m.available();
      if(moves.empty()) break;
      Assert::IsTrue(m.step(moves.front()));
    }
    Assert::IsTrue(m.accepted());
    Assert::IsTrue(m.stackEmpty());
    Assert::IsTrue(m.remaining().empty());
  }

  TEST_METHOD(ResetRestoresStartConfiguration) {
    auto m = parens();
    m.reset(std::string_view{"()"});
    auto moves = m.available();
    Assert::IsTrue(moves.size() >= 1);
    m.step(moves.front());
    m.reset(std::string_view{"()"});
    Assert::AreEqual(std::string("q"), m.current());
    // stack is just the bottom marker again
    Assert::AreEqual(size_t{1}, m.stack().size());
    Assert::IsFalse(m.accepted());  // input not yet consumed
  }
};

}  // namespace pda_tests
