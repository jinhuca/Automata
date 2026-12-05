// Demo: a generic NPDA whose applied-move stream is exposed as an RxCpp
// observable (Reactive Extensions for C++). The machine recognises the classic
// context-free language a^n b^n (n >= 0) by empty stack.

#include <iostream>
#include <string>
#include <string_view>

#include <rxcpp/rx.hpp>

import pda;

namespace {

  using Pda = pda::npda<std::string, char, char>;
  using Rule = Pda::rule_t;

  // Build the a^n b^n machine over input {a,b}, stack {Z,A}. Z is the bottom
  // marker; one A is pushed per 'a' and popped per 'b'. Acceptance is by empty
  // stack: the lone epsilon-rule pops Z once the A's are gone.
  Pda make_anbn_machine() {
    Pda m;
    m.start("q")
      .startStack('Z')
      .acceptingBy(pda::accept_mode::empty_stack)
      .on("q", 'a', 'Z', "q", {'A', 'Z'})  // first a: push A above Z
      .on("q", 'a', 'A', "q", {'A', 'A'})  // more a's: push another A
      .onEps("q", 'Z', "q", {})            // empty input: pop Z (accepts "")
      .on("q", 'b', 'A', "p", {})          // first b: pop an A, start matching
      .on("p", 'b', 'A', "p", {})          // more b's: keep popping
      .onEps("p", 'Z', "p", {});           // all A's gone: pop Z -> empty stack
    return m;
  }

  // Human-readable rendering of a rule for the trace (e.g. "a, A -> AA").
  std::string show(const Rule& r) {
    std::string s;
    s += r.is_epsilon() ? "e" : std::string(1, *r.input);
    s += ", ";
    s += r.top;
    s += " -> ";
    if(r.push.empty()) s += "(pop)";
    else for(char c : r.push) s += c;
    return s;
  }

  // Runs one word through the machine step-by-choice (a^n b^n is deterministic,
  // so each step has exactly one applicable rule), streaming every applied move
  // through an RxCpp subject.
  void run_reactively(std::string_view word) {
    auto machine = make_anbn_machine();

    // Bridge the NPDA's push-based hook into an RxCpp subject so applied moves
    // become a first-class observable we can compose with Rx operators.
    rxcpp::subjects::subject<Rule> subject;
    auto bus = subject.get_subscriber();
    machine.subscribe([&bus](const Rule& r) { bus.on_next(r); });

    // Reactive pipeline: report the moves that actually read an input symbol
    // (skip the bookkeeping epsilon-pop of Z at the end).
    subject.get_observable()
      .filter([](const Rule& r) { return !r.is_epsilon(); })
      .subscribe([](const Rule& r) {
        std::cout << "    [rx] " << show(r) << '\n';
      });

    machine.reset(std::string(word));
    int guard = 0;
    while(++guard < 1000) {
      auto moves = machine.available();
      if(moves.empty()) break;
      machine.step(moves.front());  // deterministic: take the only move
    }
    bus.on_completed();

    std::cout << "  \"" << word << "\" -> "
              << (machine.accepted() ? "ACCEPT" : "reject")
              << "  (stack " << (machine.stackEmpty() ? "empty" : "non-empty")
              << ", input " << (machine.remaining().empty() ? "consumed" : "left")
              << ")\n";
  }

}  // namespace

int main() {
  std::cout << "Generic NPDA demo: a^n b^n (accept by empty stack)\n\n";
  for(std::string_view word : {"", "ab", "aabb", "aaabbb", "aab", "abb", "ba"}) {
    run_reactively(word);
    std::cout << '\n';
  }
  return 0;
}
