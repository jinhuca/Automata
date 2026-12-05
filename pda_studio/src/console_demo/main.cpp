// Console demo: trace the step-by-step execution (instantaneous descriptions) of
// a pushdown automaton for balanced parentheses, L = { balanced strings over ()
// }. Shows the current state, stack (top first) and remaining input after each
// applied move. Accepts by empty stack.

#include <iostream>
#include <string>
#include <string_view>
#include <vector>

import pda;

namespace {

  using Pda = pda::npda<std::string, char, char>;

  // One state q; stack marker Z, bracket marker '('. Push on '(', pop on ')'.
  Pda make_parens_machine() {
    Pda m;
    m.start("q")
      .startStack('Z')
      .acceptingBy(pda::accept_mode::empty_stack)
      .on("q", '(', 'Z', "q", {'(', 'Z'})  // open over the bottom marker
      .on("q", '(', '(', "q", {'(', '('})  // nested open
      .on("q", ')', '(', "q", {})          // close: pop one '('
      .onEps("q", 'Z', "q", {});           // input done: pop Z -> empty stack
    return m;
  }

  std::string stack_str(const std::vector<char>& s) {
    if(s.empty()) return "(empty)";
    std::string out;
    for(char c : s) out += c;  // s is top-first
    return out;
  }

  std::string input_str(const std::vector<char>& s) {
    if(s.empty()) return "(empty)";
    return std::string(s.begin(), s.end());
  }

  void trace(std::string_view word) {
    auto m = make_parens_machine();
    m.reset(std::string(word));
    std::cout << "input \"" << word << "\"\n";
    std::cout << "  start   state=" << m.current() << "  stack=" << stack_str(m.stack())
              << "  input=" << input_str(m.remaining()) << '\n';

    int guard = 0;
    while(++guard < 1000) {
      auto moves = m.available();
      if(moves.empty()) break;
      const auto& r = moves.front();  // this machine is deterministic
      std::string read = r.is_epsilon() ? "e" : std::string(1, *r.input);
      m.step(r);
      std::cout << "  read " << read << "  state=" << m.current()
                << "  stack=" << stack_str(m.stack())
                << "  input=" << input_str(m.remaining()) << '\n';
    }
    std::cout << "  => " << (m.accepted() ? "ACCEPT" : "reject") << "\n\n";
  }

}  // namespace

int main() {
  std::cout << "PDA console trace: balanced parentheses (accept by empty stack)\n\n";
  for(std::string_view word : {"", "()", "(())", "(()())", "(()", "())", ")("}) {
    trace(word);
  }
  return 0;
}
