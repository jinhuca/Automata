#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsm.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsm.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same generic DFA without C++ modules / `import std`.
// ============================================================================

// fsm uses C++20 concepts and <ranges>. Fail early with a clear message on a
// too-old toolchain (e.g. the MinGW 8.1 kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "fsm.hpp requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif

#include <concepts>
#include <functional>
#include <map>
#include <ranges>
#include <set>
#include <utility>
#include <vector>

namespace fsm {
  /// <summary>
  /// Constraint for a DFA input symbol (and state): copyable and totally ordered.
  /// </summary>
  /// <remarks>
  /// Symbols and states are stored as keys of std::map / std::set, which order
  /// them with operator&lt;, so a total ordering is required.
  /// </remarks>
  template <typename T>
  concept fsm_symbol = std::copyable<T> && std::totally_ordered<T>;

  /// <summary>
  /// Constraint for a DFA state: an fsm_symbol that is also default-initializable.
  /// </summary>
  /// <remarks>
  /// The machine keeps the start and current states as plain members, which are
  /// default-constructed before any state is configured.
  /// </remarks>
  template <typename T>
  concept fsm_state = fsm_symbol<T> && std::default_initializable<T>;

  /// <summary>
  /// A single step of the transition function delta: from --symbol--> to.
  /// </summary>
  /// <typeparam name="State">The state type.</typeparam>
  /// <typeparam name="Symbol">The input symbol type.</typeparam>
  template <fsm_state State, fsm_symbol Symbol>
  struct transition {
    State from;    ///< State the machine was in.
    Symbol symbol; ///< Input symbol that triggered the step.
    State to;      ///< State the machine moved to.
  };

  /// <summary>
  /// Policy for how step()/run() treat an input that has no defined (or
  /// guard-passing) transition from the current state.
  /// </summary>
  enum class on_undefined {
    halt,   ///< Machine becomes non-live and rejects all further input (DFA / language semantics).
    ignore, ///< Machine stays in its current state and keeps running (controller / GUI semantics).
  };

  /// <summary>
  /// Deterministic finite-state machine M = (Sigma, S, s0, delta, F).
  /// </summary>
  /// <remarks>
  ///   Sigma   the input alphabet (Symbol values); 
  ///   S       the set of states (State values); 
  ///   s0      the start state; 
  ///   delta   the partial transition function S x Sigma -&gt; S; 
  ///   F       the set of accepting states (F subset of S). 
  /// State and Symbol need only be totally ordered (usable as std::map keys), which 
  /// keeps the machine fully generic over e.g. char, int, enum or string. 
  /// Build it with the chainable start/accept/on/on_entry/on_exit builders, then drive
  /// it with reset/step/run, or query a word directly with accepts.
  /// </remarks>
  /// <typeparam name="State">The state type (see fsm_state).</typeparam>
  /// <typeparam name="Symbol">The input symbol type (see fsm_symbol).</typeparam>
  template <fsm_state State, fsm_symbol Symbol>
  class dfa {
  public:
    /// <summary>
    /// A transition of this machine: from --symbol--> to.
    /// </summary>
    using transition_t = transition<State, Symbol>;
    
    /// <summary>
    /// Observer callback invoked once per accepted transition.
    /// </summary>
    using observer_t = std::function<void(const transition_t&)>;

    /// <summary>
    /// Optional predicate guarding a transition; the transition fires only when it
    /// returns true. An empty guard always passes.
    /// </summary>
    using guard_t = std::function<bool()>;

    // --- Builder API (chainable) -------------------------------------------

    /// <summary>
    /// Sets the start state of the DFA.
    /// </summary>
    /// <param name="s">The state to set as the start state.</param>
    /// <returns>A reference to this DFA.</returns>
    dfa& start(State s) {
      start_ = std::move(s);
      has_start_ = true;
      return *this;
    }

    /// <summary>
    /// Marks a state as accepting.
    /// </summary>
    /// <param name="s">The state to mark as accepting.</param>
    /// <returns>A reference to this DFA.</returns>
    dfa& accept(State s) {
      accepting_.insert(std::move(s));
      return *this;
    }

    /// <summary>
    /// Adds an unconditional transition from `from` to `to` on `symbol`.
    /// </summary>
    /// <param name="from">The state from which the transition begins.</param>
    /// <param name="symbol">The symbol that triggers the transition.</param>
    /// <param name="to">The state to transition to.</param>
    /// <returns>A reference to this DFA.</returns>
    dfa& on(State from, Symbol symbol, State to) {
      delta_[std::move(from)][std::move(symbol)] = edge{std::move(to), {}};
      return *this;
    }

    /// <summary>
    /// Adds a guarded transition: it fires on `symbol` only while `guard` returns
    /// true. When the guard fails, the input is treated as undefined (see
    /// undefined()), modelling conditional transitions such as the real console's
    /// "pacing enabled" check.
    /// </summary>
    /// <param name="from">The state from which the transition begins.</param>
    /// <param name="symbol">The symbol that triggers the transition.</param>
    /// <param name="to">The state to transition to.</param>
    /// <param name="guard">Predicate that must hold for the transition to fire.</param>
    /// <returns>A reference to this DFA.</returns>
    dfa& on(State from, Symbol symbol, State to, guard_t guard) {
      delta_[std::move(from)][std::move(symbol)] = edge{std::move(to), std::move(guard)};
      return *this;
    }

    /// <summary>
    /// Registers an action to run when the specified state is entered.
    /// </summary>
    /// <param name="state">The state for which to register the entry action.</param>
    /// <param name="action">The function to run when the state is entered.</param>
    /// <returns>A reference to this dfa instance.</returns>
    /// <remarks>
    /// Entry action (Moore-style): invoked every time `state` becomes active --
    /// on each transition into it, and for the start state at reset(). Not fired
    /// by the pure accepts() query.
    /// </remarks>
    dfa& on_entry(State state, std::function<void()> action) {
      entry_[std::move(state)] = std::move(action);
      return *this;
    }

    /// <summary>
    /// Registers an action to run when a transition leaves the specified state.
    /// </summary>
    /// <remarks>
    /// Fired just before the destination state's entry action -- the per-transition
    /// order is exit(from) -&gt; observer -&gt; entry(to). Symmetric with on_entry.
    /// Only fires on a real transition: never on reset() (a hard restart), on a
    /// guard-rejected or undefined input, or from the pure accepts() query.
    /// </remarks>
    /// <param name="state">The state for which to register the exit action.</param>
    /// <param name="action">The function to run when the state is exited.</param>
    /// <returns>A reference to this dfa instance.</returns>
    /// <remarks>
    /// Exit action (Moore-style): invoked every time `state` is left -- on each
    /// transition out of it.
    /// </remarks>
    dfa& on_exit(State state, std::function<void()> action) {
      exit_[std::move(state)] = std::move(action);
      return *this;
    }

    /// <summary>
    /// Chooses how step()/run() react to an input with no defined (or guard-passing) 
    /// transition. Defaults to on_undefined::halt.
    /// </summary>
    /// <param name="policy">halt (DFA / language) or ignore (controller / GUI).</param>
    /// <returns>A reference to this DFA.</returns>
    dfa& undefined(on_undefined policy) {
      undefined_ = policy;
      return *this;
    }

    // --- Reactive hook ------------------------------------------------------
    // Push-based notification fired once per accepted transition. Adapters
    // (e.g. an RxCpp subject) subscribe here to expose the transition stream
    // as an observable.

    /// <summary>
    /// Stores the provided observer as the subscriber.
    /// </summary>
    /// <param name="observer">The observer to store.</param>
    void subscribe(observer_t observer) { observer_ = std::move(observer); }

    // --- Live execution -----------------------------------------------------

    /// <summary>
    /// Resets the current state to the start state and invokes its entry action if a start state is configured.
    /// Reentrant reset calls from callbacks are ignored.
    /// </summary>
    void reset() {
      if(executing_) return;
      executing_ = true;
      try {
        current_ = start_;
        live_ = has_start_;
        if(live_) fire_entry(current_);
        executing_ = false;
      } catch(...) {
        executing_ = false;
        throw;
      }
    }

    /// <summary>
    /// Returns the current state.
    /// </summary>
    /// <returns>A const reference to the current state.</returns>
    const State& current() const { return current_; }

    /// <summary>
    /// Indicates whether the machine is still live, i.e. it has not yet read an
    /// undefined (state, symbol) pair.
    /// </summary>
    /// <returns>true while the machine is live; false once it is stuck.</returns>
    bool live() const { return live_; }

    /// <summary>
    /// Indicates whether the live machine is currently in an accepting state.
    /// </summary>
    /// <returns>true if the machine is live and its current state is in F.</returns>
    bool accepted() const { return live_ && accepting_.contains(current_); }

    /// <summary>
    /// Tests whether `symbol` would fire a transition right now, i.e. the live
    /// machine has a defined edge for it from the current state whose guard (if
    /// any) currently passes. Guard predicates are runtime callbacks and may
    /// have side effects; can() therefore does not guarantee purity.
    /// </summary>
    /// <remarks>
    /// Lets a UI ask the machine which inputs are valid instead of hard-coding
    /// per-state rules: step(symbol) will fire iff can(symbol) was true.
    /// </remarks>
    /// <param name="symbol">The input symbol to test.</param>
    /// <returns>
    /// true if step(symbol) would fire a transition from the current state.
    /// </returns>
    bool can(const Symbol& symbol) const {
      if(!live_) return false;
      const edge* e = find_edge(current_, symbol);
      return e != nullptr && (!e->guard || e->guard());
    }

    /// <summary>
    /// Returns every symbol that would fire a transition from the current state
    /// right now (guards evaluated), in ascending symbol order. Empty when the
    /// machine is not live. Guard predicates are runtime callbacks and may have
    /// side effects.
    /// </summary>
    /// <returns>The symbols for which can() is currently true.</returns>
    std::vector<Symbol> available() const {
      std::vector<Symbol> result;
      if(!live_) return result;
      auto si = delta_.find(current_);
      if(si == delta_.end()) return result;
      for(const auto& [symbol, e] : si->second)
        if(!e.guard || e.guard()) result.push_back(symbol);
      return result;
    }

    /// <summary>
    /// Consumes a single input symbol, advancing the current state and firing the
    /// observer and the destination state's entry action.
    /// </summary>
    /// <param name="symbol">The input symbol to consume.</param>
    /// <returns>
    /// true if a transition fired (delta defined and any guard passed). Otherwise
    /// no transition is taken and the return is false; under on_undefined::halt the
    /// machine also becomes non-live, while under on_undefined::ignore it stays in
    /// its current state and remains usable.
    /// </returns>
    bool step(const Symbol& symbol) {
      if(!live_ || executing_) return false;
      executing_ = true;
      try {
        const edge* e = find_edge(current_, symbol);
        if(e == nullptr || (e->guard && !e->guard())) {
          if(undefined_ == on_undefined::halt) live_ = false;
          executing_ = false;
          return false;
        }
        transition_t t{current_, symbol, e->to};
        fire_exit(current_);  // leaving `from`; fires only on a real transition
        current_ = e->to;
        if(observer_) observer_(t);
        fire_entry(current_);
        executing_ = false;
        return true;
      } catch(...) {
        executing_ = false;
        throw;
      }
    }

    /// <summary>
    /// Feeds a whole sequence of symbols from the current configuration.
    /// </summary>
    /// <typeparam name="R">An input range whose elements are convertible to Symbol.</typeparam>
    /// <param name="input">The sequence of symbols to consume in order.</param>
    /// <returns>
    /// true if every symbol produced a transition. Under on_undefined::ignore the
    /// whole sequence is still consumed (undefined inputs are skipped); under
    /// on_undefined::halt the run stops at the first undefined input.
    /// </returns>
    template <std::ranges::input_range R>
      requires std::convertible_to<std::ranges::range_reference_t<R>, Symbol>
    bool run(const R& input) {
      bool all_defined = true;
      for(auto&& symbol : input) {
        if(!step(symbol)) {
          all_defined = false;
          if(!live_) break;  // halt policy killed the machine; nothing more to do
        }
      }
      return all_defined;
    }

    // --- Pure language query ------------------------------------------------

    /// <summary>
    /// Tests whether the machine accepts the given word, starting from s0.
    /// </summary>
    /// <remarks>
    /// It neither mutates the live configuration (current state / live flag) nor
    /// fires observer or entry actions. Guard predicates are runtime callbacks
    /// and may have side effects of their own.
    /// </remarks>
    /// <typeparam name="R">An input range whose elements are convertible to Symbol.</typeparam>
    /// <param name="input">The word to test.</param>
    /// <returns>true if the word drives s0 to an accepting state via defined transitions.</returns>
    template <std::ranges::input_range R>
      requires std::convertible_to<std::ranges::range_reference_t<R>, Symbol>
    bool accepts(const R& input) const {
      if(!has_start_) return false;
      State cur = start_;
      for(auto&& symbol : input) {
        const edge* e = find_edge(cur, symbol);
        if(e == nullptr || (e->guard && !e->guard())) return false;
        cur = e->to;
      }
      return accepting_.contains(cur);
    }

  private:
    /// <summary>
    /// A delta entry: the destination state plus an optional guard predicate.
    /// The guard is evaluated at run-time; if it returns false, the transition is skipped.
    /// </summary>
    struct edge {
      State to;
      guard_t guard;  // empty => always passes
    };

    /// <summary>
    /// Invokes the entry action registered for the state, if any.
    /// </summary>
    /// <param name="state">The state for which to invoke the entry action.</param>
    void fire_entry(const State& state) {
      if(auto it = entry_.find(state); it != entry_.end() && it->second) {
        it->second();
      }
    }

    /// <summary>
    /// Invokes the exit action registered for the state, if any.
    /// </summary>
    /// <param name="state">The state for which to invoke the exit action.</param>
    void fire_exit(const State& state) {
      if(auto it = exit_.find(state); it != exit_.end() && it->second) {
        it->second();
      }
    }

    /// <summary>
    /// Looks up the edge for (state, symbol), or nullptr if none exists.
    /// </summary>
    const edge* find_edge(const State& state, const Symbol& symbol) const {
      auto si = delta_.find(state);
      if(si == delta_.end()) return nullptr;
      auto ti = si->second.find(symbol);
      if(ti == si->second.end()) return nullptr;
      return &ti->second;
    }

    /// <summary>
    /// Prevents callbacks and guard predicates from re-entering reset/step.
    /// </summary>
    bool executing_ = false;

    /// <summary>
    /// Stores the transition edges associated with each state and symbol.
    /// </summary>
    std::map<State, std::map<Symbol, edge>> delta_;

    /// <summary>
    /// Stores a callback for each state’s entry action.
    /// </summary>
    std::map<State, std::function<void()>> entry_;

    /// <summary>
    /// Stores exit callbacks indexed by state.
    /// </summary>
    std::map<State, std::function<void()>> exit_;

    /// <summary>
    /// The set of accepting states.
    /// </summary>
    std::set<State> accepting_;

    /// <summary>
    /// A default-initialized State object named start_.
    /// </summary>
    State start_{};

    /// <summary>
    /// Stores the current state and value-initializes it.
    /// </summary>
    State current_{};

    /// <summary>
    /// Tracks whether a start condition has been detected.
    /// </summary>
    bool has_start_ = false;

    /// <summary>
    /// Indicates whether the object is live; initialized to false.
    /// </summary>
    bool live_ = false;

    /// <summary>
    /// Initializes undefined_ with the halt behavior for undefined states.
    /// </summary>
    on_undefined undefined_ = on_undefined::halt;
    
    /// <summary>
    /// Declares a variable named observer_ of type observer_t.
    /// </summary>
    observer_t observer_;
  };

  /// <summary>
  /// Nondeterministic finite-state machine N = (Sigma, S, s0, delta, F) with
  /// epsilon-moves, driven by active-set (subset) simulation.
  /// </summary>
  /// <remarks>
  ///   delta   the transition relation S x Sigma -&gt; P(S) (a symbol may lead to
  ///           zero, one or many target states);
  ///   epsilon epsilon-moves S -&gt; P(S) that consume no input.
  /// Rather than following one branch, the machine tracks the *set* of states it
  /// could be in: reset() starts from the epsilon-closure of {s0}, and step(symbol)
  /// advances every active state in lockstep, then takes the epsilon-closure of the
  /// result. A word is accepted when some active state is in F. A deterministic
  /// machine is just the special case where the active set never exceeds one state
  /// (is_deterministic() reports this). Mirrors the dfa builder/run surface so the
  /// two are interchangeable at the call site.
  /// </remarks>
  /// <typeparam name="State">The state type (see fsm_state).</typeparam>
  /// <typeparam name="Symbol">The input symbol type (see fsm_symbol).</typeparam>
  template <fsm_state State, fsm_symbol Symbol>
  class nfa {
  public:
    /// <summary>A transition of this machine: from --symbol--> to.</summary>
    using transition_t = transition<State, Symbol>;

    /// <summary>A set of states (one active configuration / an epsilon-closure).</summary>
    using state_set = std::set<State>;

    /// <summary>Observer callback invoked once per symbol-edge that fires in a step.</summary>
    using observer_t = std::function<void(const transition_t&)>;

    // --- Builder API (chainable) -------------------------------------------

    /// <summary>Sets the start state of the NFA.</summary>
    nfa& start(State s) {
      start_ = std::move(s);
      has_start_ = true;
      return *this;
    }

    /// <summary>Marks a state as accepting.</summary>
    nfa& accept(State s) {
      accepting_.insert(std::move(s));
      return *this;
    }

    /// <summary>
    /// Adds a transition from `from` to `to` on `symbol`. Unlike the DFA, adding a
    /// second target for the same (from, symbol) keeps both -- that is the
    /// nondeterminism.
    /// </summary>
    nfa& on(State from, Symbol symbol, State to) {
      delta_[std::move(from)][std::move(symbol)].insert(std::move(to));
      return *this;
    }

    /// <summary>
    /// Adds an epsilon-move from `from` to `to`: it is taken spontaneously, without
    /// consuming an input symbol (folded into every epsilon-closure).
    /// </summary>
    nfa& on_eps(State from, State to) {
      eps_[std::move(from)].insert(std::move(to));
      return *this;
    }

    /// <summary>
    /// Registers an action to run when `state` enters the active set (Moore-style).
    /// Fired for each state added to the active set by reset() or a step.
    /// </summary>
    nfa& on_entry(State state, std::function<void()> action) {
      entry_[std::move(state)] = std::move(action);
      return *this;
    }

    /// <summary>
    /// Registers an action to run when `state` leaves the active set (Moore-style).
    /// Fired for each state removed from the active set by a step (never by reset()).
    /// </summary>
    nfa& on_exit(State state, std::function<void()> action) {
      exit_[std::move(state)] = std::move(action);
      return *this;
    }

    /// <summary>
    /// Chooses how step()/run() react to a symbol that no active state can take.
    /// halt empties the active set (language semantics); ignore keeps the set put
    /// (controller / GUI semantics). Defaults to on_undefined::halt.
    /// </summary>
    nfa& undefined(on_undefined policy) {
      undefined_ = policy;
      return *this;
    }

    // --- Reactive hook ------------------------------------------------------

    /// <summary>Stores the provided observer; called once per fired symbol-edge.</summary>
    void subscribe(observer_t observer) { observer_ = std::move(observer); }

    // --- Live execution -----------------------------------------------------

    /// <summary>
    /// Resets the active set to the epsilon-closure of {s0} and fires the entry
    /// action of every state in it. Reentrant reset calls from callbacks are ignored.
    /// </summary>
    void reset() {
      if(executing_) return;
      executing_ = true;
      try {
        state_set seed;
        if(has_start_) seed.insert(start_);
        current_ = epsilon_closure(seed);
        for(const State& s : current_) fire_entry(s);
        executing_ = false;
      } catch(...) {
        executing_ = false;
        throw;
      }
    }

    /// <summary>Returns the current active set of states.</summary>
    const state_set& current() const { return current_; }

    /// <summary>True while at least one state is active (the machine is not stuck).</summary>
    bool live() const { return !current_.empty(); }

    /// <summary>True when some active state is accepting (the word so far is in L).</summary>
    bool accepted() const {
      for(const State& s : current_)
        if(accepting_.contains(s)) return true;
      return false;
    }

    /// <summary>True if some active state has a defined edge on `symbol`.</summary>
    bool can(const Symbol& symbol) const {
      for(const State& s : current_) {
        auto si = delta_.find(s);
        if(si == delta_.end()) continue;
        auto ti = si->second.find(symbol);
        if(ti != si->second.end() && !ti->second.empty()) return true;
      }
      return false;
    }

    /// <summary>
    /// Every symbol that some active state can take right now, in ascending order
    /// (epsilon is never listed -- it is not an input symbol). Empty when stuck.
    /// </summary>
    std::vector<Symbol> available() const {
      std::set<Symbol> syms;
      for(const State& s : current_) {
        auto si = delta_.find(s);
        if(si == delta_.end()) continue;
        for(const auto& [symbol, tos] : si->second)
          if(!tos.empty()) syms.insert(symbol);
      }
      return std::vector<Symbol>(syms.begin(), syms.end());
    }

    /// <summary>
    /// Consumes one input symbol: advances every active state, unions the targets,
    /// takes the epsilon-closure, and fires exit/observer/entry around the move.
    /// </summary>
    /// <returns>
    /// true if at least one edge fired. When no active state can take `symbol`:
    /// under on_undefined::halt the active set is emptied (machine dies) and under
    /// on_undefined::ignore the set is left unchanged; either way false is returned.
    /// </returns>
    bool step(const Symbol& symbol) {
      if(current_.empty() || executing_) return false;
      executing_ = true;
      try {
        state_set moved;
        std::vector<transition_t> fired;
        for(const State& s : current_) {
          auto si = delta_.find(s);
          if(si == delta_.end()) continue;
          auto ti = si->second.find(symbol);
          if(ti == si->second.end()) continue;
          for(const State& to : ti->second) {
            moved.insert(to);
            fired.push_back(transition_t{s, symbol, to});
          }
        }
        if(moved.empty()) {
          if(undefined_ == on_undefined::halt) current_.clear();
          executing_ = false;
          return false;
        }
        state_set next = epsilon_closure(moved);
        const state_set prev = current_;
        for(const State& s : prev)
          if(!next.contains(s)) fire_exit(s);
        current_ = std::move(next);
        if(observer_)
          for(const transition_t& t : fired) observer_(t);
        for(const State& s : current_)
          if(!prev.contains(s)) fire_entry(s);
        executing_ = false;
        return true;
      } catch(...) {
        executing_ = false;
        throw;
      }
    }

    /// <summary>Feeds a whole sequence of symbols from the current configuration.</summary>
    template <std::ranges::input_range R>
      requires std::convertible_to<std::ranges::range_reference_t<R>, Symbol>
    bool run(const R& input) {
      bool all_defined = true;
      for(auto&& symbol : input) {
        if(!step(symbol)) {
          all_defined = false;
          if(current_.empty()) break;  // halt policy emptied the set
        }
      }
      return all_defined;
    }

    // --- Pure language query ------------------------------------------------

    /// <summary>
    /// Tests whether some computation accepts `input`, starting from the
    /// epsilon-closure of {s0}. Does not mutate the live configuration or fire any
    /// callbacks. A symbol no active state can take rejects the word.
    /// </summary>
    template <std::ranges::input_range R>
      requires std::convertible_to<std::ranges::range_reference_t<R>, Symbol>
    bool accepts(const R& input) const {
      if(!has_start_) return false;
      state_set seed;
      seed.insert(start_);
      state_set cur = epsilon_closure(seed);
      for(auto&& symbol : input) {
        state_set moved;
        for(const State& s : cur) {
          auto si = delta_.find(s);
          if(si == delta_.end()) continue;
          auto ti = si->second.find(symbol);
          if(ti == si->second.end()) continue;
          moved.insert(ti->second.begin(), ti->second.end());
        }
        if(moved.empty()) return false;
        cur = epsilon_closure(moved);
      }
      for(const State& s : cur)
        if(accepting_.contains(s)) return true;
      return false;
    }

    // --- Structure query ----------------------------------------------------

    /// <summary>
    /// True iff this machine is in fact deterministic: no epsilon-moves and no
    /// (state, symbol) with more than one target. Lets the UI/codecs treat a
    /// degenerate NFA as a DFA.
    /// </summary>
    bool is_deterministic() const {
      for(const auto& [s, tos] : eps_)
        if(!tos.empty()) return false;
      for(const auto& [s, m] : delta_)
        for(const auto& [symbol, tos] : m)
          if(tos.size() > 1) return false;
      return true;
    }

  private:
    /// <summary>
    /// The set of states reachable from `s` by following zero or more epsilon-moves
    /// (includes `s` itself). A visited set keeps epsilon-cycles finite.
    /// </summary>
    state_set epsilon_closure(const state_set& s) const {
      state_set closure = s;
      std::vector<State> work(s.begin(), s.end());
      while(!work.empty()) {
        const State st = std::move(work.back());
        work.pop_back();
        auto it = eps_.find(st);
        if(it == eps_.end()) continue;
        for(const State& to : it->second)
          if(closure.insert(to).second) work.push_back(to);
      }
      return closure;
    }

    /// <summary>Invokes the entry action registered for the state, if any.</summary>
    void fire_entry(const State& state) {
      if(auto it = entry_.find(state); it != entry_.end() && it->second) it->second();
    }

    /// <summary>Invokes the exit action registered for the state, if any.</summary>
    void fire_exit(const State& state) {
      if(auto it = exit_.find(state); it != exit_.end() && it->second) it->second();
    }

    bool executing_ = false;                               ///< Reentrancy guard.
    std::map<State, std::map<Symbol, state_set>> delta_;   ///< Symbol transition relation.
    std::map<State, state_set> eps_;                       ///< Epsilon-moves.
    std::map<State, std::function<void()>> entry_;         ///< Per-state entry actions.
    std::map<State, std::function<void()>> exit_;          ///< Per-state exit actions.
    std::set<State> accepting_;                            ///< Accepting states F.
    State start_{};                                        ///< Start state s0.
    state_set current_;                                    ///< Live active set.
    bool has_start_ = false;                               ///< Whether s0 is configured.
    on_undefined undefined_ = on_undefined::halt;          ///< Undefined-input policy.
    observer_t observer_;                                  ///< Per-fired-edge observer.
  };
}  // namespace fsm
