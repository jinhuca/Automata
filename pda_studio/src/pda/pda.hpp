#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of pda.ixx (the C++20 module), produced by
// scripts/gen_pda_hpp.py. pda.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_pda_hpp.py
// This header exists so CMake/Qt consumers (e.g. pda_visualizer) can use the
// same generic NPDA without C++ modules / `import std`.
// ============================================================================

// pda uses C++20 concepts, <ranges> and the three-way comparison operator. Fail
// early with a clear message on a too-old toolchain (e.g. the MinGW 8.1 kit).
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "pda.hpp requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif

#include <compare>
#include <concepts>
#include <cstddef>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <ranges>
#include <set>
#include <utility>
#include <vector>

namespace pda {
  /// <summary>
  /// Constraint for a PDA symbol (input symbol or stack symbol): copyable and
  /// totally ordered.
  /// </summary>
  /// <remarks>
  /// Symbols and states are stored as keys of std::map / std::set / std::deque and
  /// compared with operator&lt;, so a total ordering is required.
  /// </remarks>
  template <typename T>
  concept pda_symbol = std::copyable<T> && std::totally_ordered<T>;

  /// <summary>
  /// Constraint for a PDA state: a pda_symbol that is also default-initializable
  /// (the machine keeps the start/current state as plain members).
  /// </summary>
  template <typename T>
  concept pda_state = pda_symbol<T> && std::default_initializable<T>;

  /// <summary>
  /// How the machine decides a configuration is accepting.
  /// </summary>
  enum class accept_mode {
    final_state,  ///< Accept when the input is consumed and the state is in F.
    empty_stack,  ///< Accept when the input is consumed and the stack is empty.
    either,       ///< Accept when either of the above holds.
  };

  /// <summary>
  /// A single rule of the (nondeterministic) transition function delta:
  ///   from, read `input` (or epsilon), pop `top` --> go to `to`, pushing `push`.
  /// </summary>
  /// <remarks>
  /// `input` is std::nullopt for an epsilon-move (consumes no input). `push` is the
  /// string of stack symbols to push after popping `top`; it is pushed so that
  /// push.front() ends up on top of the stack (an empty `push` is a plain pop).
  /// </remarks>
  template <pda_state State, pda_symbol Input, pda_symbol Stack>
  struct rule {
    State from;                  ///< State the rule applies from.
    std::optional<Input> input;  ///< Input symbol read, or nullopt for an epsilon-move.
    Stack top;                   ///< Stack symbol that must be on top (and is popped).
    State to;                    ///< Destination state.
    std::vector<Stack> push;     ///< Symbols pushed; push.front() ends on top.

    /// <summary>True for an epsilon-move (reads no input).</summary>
    bool is_epsilon() const { return !input.has_value(); }

    auto operator<=>(const rule&) const = default;
  };

  /// <summary>
  /// An instantaneous description (ID) of the machine: the current state plus the
  /// stack (back() is the top of stack).
  /// </summary>
  template <pda_state State, pda_symbol Stack>
  struct config {
    State state;
    std::deque<Stack> stack;  ///< back() == top of stack.

    auto operator<=>(const config&) const = default;
    bool operator==(const config&) const = default;
  };

  /// <summary>
  /// Nondeterministic pushdown automaton M = (Q, Sigma, Gamma, delta, q0, Z0, F).
  /// </summary>
  /// <remarks>
  ///   Q      states (State values);
  ///   Sigma  input alphabet (Input values);
  ///   Gamma  stack alphabet (Stack values);
  ///   delta  partial, nondeterministic transition relation (see `rule`);
  ///   q0     start state;
  ///   Z0     initial stack symbol;
  ///   F      accepting states.
  /// Build it with the chainable start/startStack/accept/acceptingBy/on/onEps
  /// builders. Drive a single run step-by-choice with reset/available/step (the
  /// caller picks one of the currently-applicable rules), or ask the pure query
  /// accepts() whether some computation accepts a whole word.
  /// </remarks>
  template <pda_state State, pda_symbol Input, pda_symbol Stack>
  class npda {
  public:
    using rule_t = rule<State, Input, Stack>;
    using config_t = config<State, Stack>;

    /// <summary>Observer invoked once per applied rule during a live run.</summary>
    using observer_t = std::function<void(const rule_t&)>;

    // --- Builder API (chainable) -------------------------------------------

    /// <summary>Sets the start state q0.</summary>
    npda& start(State s) {
      start_ = std::move(s);
      has_start_ = true;
      return *this;
    }

    /// <summary>Sets the initial stack symbol Z0 (bottom of the stack at reset).</summary>
    npda& startStack(Stack z) {
      z0_ = std::move(z);
      has_z0_ = true;
      return *this;
    }

    /// <summary>Marks a state as accepting (used by final_state / either modes).</summary>
    npda& accept(State s) {
      accepting_.insert(std::move(s));
      return *this;
    }

    /// <summary>Chooses the acceptance criterion. Defaults to final_state.</summary>
    npda& acceptingBy(accept_mode m) {
      accept_ = m;
      return *this;
    }

    /// <summary>
    /// Adds a rule that reads `input`, pops `top`, moves to `to` and pushes `push`.
    /// </summary>
    npda& on(State from, Input input, Stack top, State to, std::vector<Stack> push = {}) {
      delta_[from].push_back(rule_t{std::move(from), std::optional<Input>{std::move(input)},
                                    std::move(top), std::move(to), std::move(push)});
      return *this;
    }

    /// <summary>
    /// Adds an epsilon-rule (reads no input): pops `top`, moves to `to`, pushes `push`.
    /// </summary>
    npda& onEps(State from, Stack top, State to, std::vector<Stack> push = {}) {
      delta_[from].push_back(rule_t{std::move(from), std::nullopt, std::move(top),
                                    std::move(to), std::move(push)});
      return *this;
    }

    // --- Reactive hook ------------------------------------------------------

    /// <summary>Stores the observer fired once per applied rule (step()).</summary>
    void subscribe(observer_t observer) { observer_ = std::move(observer); }

    // --- Live execution (step-by-choice) ------------------------------------

    /// <summary>Resets to the start configuration (q0, [Z0]) with no input loaded.</summary>
    void reset() {
      cur_.state = start_;
      cur_.stack.clear();
      if(has_z0_) cur_.stack.push_back(z0_);
      remaining_.clear();
      live_ = has_start_;
    }

    /// <summary>Resets to (q0, [Z0]) and loads `input` as the remaining tape.</summary>
    template <std::ranges::input_range R>
      requires std::convertible_to<std::ranges::range_reference_t<R>, Input>
    void reset(const R& input) {
      reset();
      for(auto&& s : input) remaining_.push_back(static_cast<Input>(s));
    }

    /// <summary>The current state.</summary>
    const State& current() const { return cur_.state; }

    /// <summary>The whole current configuration (state + stack).</summary>
    const config_t& configuration() const { return cur_; }

    /// <summary>The stack, top element first.</summary>
    std::vector<Stack> stack() const {
      return std::vector<Stack>(cur_.stack.rbegin(), cur_.stack.rend());
    }

    /// <summary>True when the stack is empty.</summary>
    bool stackEmpty() const { return cur_.stack.empty(); }

    /// <summary>The input not yet consumed, in order.</summary>
    std::vector<Input> remaining() const {
      return std::vector<Input>(remaining_.begin(), remaining_.end());
    }

    /// <summary>True while the machine has a start state (i.e. reset() succeeded).</summary>
    bool live() const { return live_; }

    /// <summary>
    /// True when the current configuration satisfies the acceptance criterion AND
    /// all input has been consumed.
    /// </summary>
    bool accepted() const {
      if(!live_ || !remaining_.empty()) return false;
      return config_accepts(cur_);
    }

    /// <summary>
    /// The rules applicable right now: those whose `top` matches the stack top and
    /// which are either epsilon-moves or read the next remaining input symbol.
    /// </summary>
    std::vector<rule_t> available() const {
      std::vector<rule_t> out;
      if(!live_ || cur_.stack.empty()) return out;
      const Stack& top = cur_.stack.back();
      auto it = delta_.find(cur_.state);
      if(it == delta_.end()) return out;
      const bool have_input = !remaining_.empty();
      for(const rule_t& r : it->second) {
        if(r.top != top) continue;
        if(r.is_epsilon() || (have_input && *r.input == remaining_.front()))
          out.push_back(r);
      }
      return out;
    }

    /// <summary>
    /// Applies a chosen rule to the live configuration: pops the top, pushes the
    /// rule's symbols, moves to its state and (for a non-epsilon rule) consumes the
    /// next input symbol. Fires the observer. Returns false if the rule is not
    /// applicable to the current configuration.
    /// </summary>
    bool step(const rule_t& r) {
      if(!live_ || cur_.stack.empty()) return false;
      if(r.top != cur_.stack.back()) return false;
      if(!r.is_epsilon() && (remaining_.empty() || *r.input != remaining_.front()))
        return false;
      cur_.stack.pop_back();
      for(auto pit = r.push.rbegin(); pit != r.push.rend(); ++pit)
        cur_.stack.push_back(*pit);  // push.front() ends on top
      cur_.state = r.to;
      if(!r.is_epsilon()) remaining_.pop_front();
      if(observer_) observer_(r);
      return true;
    }

    // --- Pure language query ------------------------------------------------

    /// <summary>
    /// Tests whether some computation of the machine accepts `input` (from the start
    /// configuration), honouring the configured accept_mode. A bounded breadth-first
    /// search over instantaneous descriptions explores the nondeterminism and
    /// epsilon-moves; a visited-set plus a step budget keep epsilon-cycles finite.
    /// Does not mutate the live configuration or fire observers.
    /// </summary>
    template <std::ranges::input_range R>
      requires std::convertible_to<std::ranges::range_reference_t<R>, Input>
    bool accepts(const R& input) const {
      if(!has_start_) return false;
      std::vector<Input> word;
      for(auto&& s : input) word.push_back(static_cast<Input>(s));

      // A search node: a configuration plus how many input symbols are consumed.
      struct node {
        config_t cfg;
        std::size_t pos;
        auto operator<=>(const node&) const = default;
      };
      config_t init;
      init.state = start_;
      if(has_z0_) init.stack.push_back(z0_);

      std::set<node> seen;
      std::queue<node> work;
      auto enqueue = [&](node n) {
        if(seen.insert(n).second) work.push(std::move(n));
      };
      enqueue(node{init, 0});

      std::size_t budget = 200000;  // guard against runaway epsilon expansion
      while(!work.empty() && budget-- > 0) {
        node n = work.front();
        work.pop();
        if(n.pos == word.size() && config_accepts(n.cfg)) return true;
        if(n.cfg.stack.empty()) continue;  // no top to match; dead unless already accepted
        const Stack& top = n.cfg.stack.back();
        auto it = delta_.find(n.cfg.state);
        if(it == delta_.end()) continue;
        const bool have_input = n.pos < word.size();
        for(const rule_t& r : it->second) {
          if(r.top != top) continue;
          const bool reads_input = !r.is_epsilon();
          if(reads_input && (!have_input || *r.input != word[n.pos])) continue;
          config_t next = n.cfg;
          next.stack.pop_back();
          for(auto pit = r.push.rbegin(); pit != r.push.rend(); ++pit)
            next.stack.push_back(*pit);
          next.state = r.to;
          enqueue(node{std::move(next), n.pos + (reads_input ? 1 : 0)});
        }
      }
      return false;
    }

  private:
    /// <summary>Whether a configuration meets the acceptance criterion (ignoring input).</summary>
    bool config_accepts(const config_t& c) const {
      switch(accept_) {
        case accept_mode::final_state: return accepting_.contains(c.state);
        case accept_mode::empty_stack: return c.stack.empty();
        case accept_mode::either:
          return c.stack.empty() || accepting_.contains(c.state);
      }
      return false;
    }

    std::map<State, std::vector<rule_t>> delta_;  ///< Nondeterministic rules per state.
    std::set<State> accepting_;                   ///< Accepting states F.
    State start_{};                               ///< Start state q0.
    Stack z0_{};                                  ///< Initial stack symbol Z0.
    bool has_start_ = false;
    bool has_z0_ = false;
    accept_mode accept_ = accept_mode::final_state;

    config_t cur_{};                 ///< Live configuration.
    std::deque<Input> remaining_;    ///< Input not yet consumed (front = next).
    bool live_ = false;
    observer_t observer_;
  };
}  // namespace pda
