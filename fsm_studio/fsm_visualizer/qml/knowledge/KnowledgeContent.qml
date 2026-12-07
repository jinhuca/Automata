pragma ComponentBehavior: Bound
import QtQuick

// Data for the FSM Knowledge workspace: a flat list of topics grouped by
// `category`. Each article `body` is Markdown (rendered by KnowledgePage via
// Text.MarkdownText). Example topics carry a `def` — the Σ/S/δ/s₀/F form fields
// — so "Open in Studio" can build and run them, and `exampleFiles` names the file
// each one corresponds to (in the examples/ folder); opening uses that name as the
// document's title so each example lives in exactly one window. Content only; no logic.
QtObject {
    // Example topic id -> the matching file in examples/ (basename). "Open in Studio"
    // opens the example under this name, so repeat clicks raise the one window.
    readonly property var exampleFiles: ({
        "ex-even-ones": "even_number_of_ones.json",
        "ex-ends-ab": "ends_with_ab.json",
        "ex-div3": "divisible_by_three.json",
        "ex-turnstile": "turnstile.json",
        "ex-vending": "vending_machine.json",
        "ex-tcp": "tcp_connection.json",
        "ex-keypad": "keypad_lock.json",
        "ex-nfa-ends-ab": "nfa_ends_with_ab.json",
        "ex-nfa-contains-ab": "nfa_contains_ab.json",
        "ex-nfa-eps": "nfa_eps_a_star_b_star.json",
        "ex-nfa-eps-union": "nfa_eps_all_a_or_all_b.json",
        "ex-nfa-substring-cat": "nfa_substring_cat.json",
        "ex-nfa-file-ext": "nfa_file_ext_png_jpg.json",
        "ex-nfa-second-last": "nfa_second_last_is_a.json",
        "ex-conv-third-last": "third_last_is_a.json"
    })

    readonly property var topics: [
        // ============================== Guide ==============================
        {
            id: "using-fsm-studio", category: "Guide", glyph: "●",
            title: "Using FSM Studio",
            summary: "Document windows (define · visualize · run) and the Knowledge window.",
            body: `**FSM Studio** edits one machine per **document window**. Like a text
            editor, you can keep several open at once — one per \`.json\` file — using **New**
            (Ctrl+N) and **Open** (Ctrl+O) in the title bar; each window's title shows its
            file, and a file can be open in only one window at a time.

            ## Define the machine
            The left **Build** tab holds the definition: **Symbols (Σ)**, **States (S)**,
            **Transitions (δ)**, **Initial state (s₀)**, **Final/accept states (F)** and
            optional state actions. δ may be **nondeterministic** — repeat a \`(from, symbol)\`
            for several targets, or use \`ε\` for an empty-string move — and the studio labels
            the result **DFA** or **NFA** automatically. Press **Build / Update** to (re)build.

            By default the parser is **permissive**: it quietly repairs small slips — an
            undeclared state or symbol named in a transition is added, and a malformed or
            duplicate line is skipped — and reports each as a **warning**, so the machine
            still builds (and an invented state can appear as a stray node). Toggle **Strict**
            next to the button to turn those slips into **errors** that block the build
            instead, so a typo'd name or dropped line can't silently change the language;
            every offending item is listed, and a genuine **NFA** (nondeterminism or
            ε-moves) still builds in either mode. Either way, the exact **Transitions** and
            **State actions** lines each message refers to are underlined in place — red for
            errors, amber for warnings. When a build is blocked, nothing is run — the run bar
            shows **Invalid build** until you fix the listed issues and build again.

            ## Visualize, run and style
            The **canvas** (2D or 3D) draws the machine and updates live as you edit. Build the
            input **word** — type it in Build ▸ **Run**, or click symbols in the **Log ▸
            Steps** pane to append them — then use the on-canvas transport (restart · step
            back · play/pause · step forward) to trace it. The run bar shows the **current
            step**, the **active state(s)** and an **accept dot** (green = accepting, red =
            not); the per-step **Run Trace** and the **Activity** log live in the **Log** tab.
            The **Style** tab holds the appearance controls (2D/3D, lock, zoom, fit, re-layout,
            grid/actions/legend, colours, sizes, edge and token style). It runs both DFAs and
            NFAs (several states can be lit at once).

            ## Documents
            The title bar holds the document actions: **New**, **Open**, **Save**, **Save
            As**, **Clear**, **Export** (C++ as \`std::string\` or a generated \`enum class\`,
            DOT, PNG, SVG) and **Import** (C++ / DOT).

            ## FSM Knowledge
            This reference — the theory of finite automata, DFA vs NFA, the NFA→DFA
            construction, applications, and worked **Examples** you can send straight to a
            document window with **Open in Studio**. It opens as a single window alongside
            your documents; closing the last window (a document *or* Knowledge) exits the app.

            ## Tips
            - The **theme** picker is in every title bar and applies to all windows.
            - **Undo / redo** (Ctrl+Z / Ctrl+Y) and the canvas layout live with each document.
            - Open windows are auto-saved between sessions and restored on the next launch.`
        },
        // ============================== Overview ==============================
        {
            id: "what-is-fsm", category: "Overview", glyph: "●",
            title: "What is a finite automaton?",
            summary: "States, transitions, acceptance — deterministic and nondeterministic.",
            body: `A **finite automaton** (finite-state machine) is the simplest model of
            computation: a machine with a fixed, finite set of **states** that reads an
            input string one symbol at a time and, when the input ends, either **accepts**
            or **rejects** it.

            ## The 5-tuple
            A finite automaton is written **M = (Q, Σ, δ, q₀, F)**:

            - **Q** — a finite set of *states*.
            - **Σ** — the input *alphabet*, a finite set of symbols.
            - **δ** — the *transition* rule: given the current state and the next symbol, which state(s) to move to.
            - **q₀ ∈ Q** — the *initial* state the run starts in.
            - **F ⊆ Q** — the set of *accepting* (final) states.

            ## Two flavours
            The **only** thing that differs between the two kinds of finite automaton is the
            shape of **δ**:

            - A **deterministic** automaton (**DFA**) has δ : Q × Σ → Q — *exactly one* next
            state for each symbol, so a run follows a single path.
            - A **nondeterministic** automaton (**NFA**) has δ : Q × (Σ ∪ {ε}) → P(Q) — a
            symbol may lead to *several* states, *none*, or move for free on an **ε**
            (empty-string) edge, so a run tracks a whole *set* of possible states at once.

            Remarkably they have the **same power** (see *DFA vs NFA*): both recognise exactly
            the regular languages. The Studio builds either and shows a **DFA / NFA** badge.

            ## How a run works
            Place a token on q₀ and read the input left to right.

            - In a **DFA** the token moves along δ(current, a) for each symbol *a* — one state
            at a time.
            - In an **NFA** you instead track the *set* of states the machine could be in,
            advancing every one of them on each symbol and following ε-moves for free.

            When the input is exhausted, the string is **accepted** if the resting state (DFA)
            or the active set (NFA) includes a state in **F**, and **rejected** otherwise.
            Press **play** in the Visualizer to watch exactly this — a DFA lights a single
            state, an NFA lights several at once.

            ## What they recognise
            Finite automata recognise exactly the **regular languages** — the same class
            described by regular expressions and generated by right-linear grammars.`
        },
        {
            id: "limits", category: "Overview", glyph: "●",
            title: "What finite automata cannot do",
            summary: "No unbounded memory — the pumping lemma.",
            body: `A finite automaton has only finitely many states and **no external memory**, so
            it cannot remember an unbounded count. This ceiling is the **same for DFAs and
            NFAs** — nondeterminism and ε-moves change an automaton's *size*, never the class
            of languages it can recognise.

            The **pumping lemma** makes this precise: every regular language has a length
            *p* such that any accepted string longer than *p* has a middle section that can
            be repeated ("pumped") any number of times and still be accepted. A language
            where that fails is **not regular**.

            Classic non-regular languages:

            - \`{ aⁿbⁿ : n ≥ 0 }\` — equal counts need unbounded counting.
            - Balanced parentheses — needs a stack.

            These call for a **pushdown automaton** (see the PDA Studio) or, more generally,
            a Turing machine.`
        },

        // ============================== DFA & NFA ==============================
        {
            id: "dfa", category: "DFA & NFA", glyph: "●",
            title: "Deterministic finite automata (DFA)",
            summary: "Exactly one move per symbol; linear-time runs.",
            body: `A **deterministic** finite automaton has, from every state, **exactly one**
            transition for each input symbol — δ : Q × Σ → Q is a *total function*.

            Consequences:

            - A run never branches and never gets stuck; it visits exactly one state per symbol.
            - Membership is decided in **O(n)** time for input length *n* — one table lookup per symbol.
            - The Studio **auto-detects** determinism and shows a **DFA** badge after Build; a
            machine with ε-moves or branching transitions shows **NFA** instead.

            Every state should define a move for *every* symbol in Σ. A missing move is
            usually modelled with an explicit non-accepting **trap** (dead) state that loops
            to itself on all symbols.`
        },
        {
            id: "nfa", category: "DFA & NFA", glyph: "●",
            title: "Nondeterministic finite automata (NFA)",
            summary: "Several/zero moves, ε-moves, accept by some path.",
            body: `A **nondeterministic** finite automaton relaxes the "exactly one move" rule.
            From a state, on a symbol it may have **several** next states, **none**, or it
            may move without consuming input at all — an **ε-move** (epsilon).

            δ : Q × (Σ ∪ {ε}) → P(Q) — the transition maps to a *set* of states.

            ## Acceptance
            An NFA **accepts** a string if **some** path of choices ends in an accepting
            state. Equivalently, imagine exploring all possible choices in parallel and
            accepting if any branch succeeds.

            NFAs are often much smaller and easier to design than the equivalent DFA — for
            example "contains the substring ab" is just a few states as an NFA.

            ## In the Studio
            The Visualizer runs NFAs directly — see **Build & run an NFA** for the ε syntax
            and how the active set is drawn, and try the **Examples** below it.`
        },
        {
            id: "dfa-vs-nfa", category: "DFA & NFA", glyph: "●",
            title: "DFA vs NFA",
            summary: "Same power; different size and execution.",
            body: `DFAs and NFAs have **exactly the same expressive power**: both recognise the
            regular languages. Anything an NFA can do, some DFA can do too.

            | Aspect | DFA | NFA |
            |---|---|---|
            | Moves per symbol | exactly one | zero, one, or many |
            | ε-moves | no | yes |
            | A run | single path | all paths at once |
            | Size | can be larger | often smaller |
            | Execution | direct, O(n) | simulate subsets, or convert first |

            **Design NFAs, run DFAs.** A common pipeline is: regular expression ⟶ NFA
            (Thompson's construction) ⟶ DFA (subset construction) ⟶ minimized DFA.`
        },
        {
            id: "run-nfa", category: "DFA & NFA", glyph: "●",
            title: "Build & run an NFA in the Studio",
            summary: "ε-moves, nondeterminism, the active set, and Convert to DFA.",
            body: `FSM Studio accepts NFAs directly — there is **no mode switch**.
            The Studio detects determinism from the definition and shows a **DFA** or **NFA**
            badge next to **Build / Update**.

            ## Nondeterminism
            Add several transition lines that share the same \`(from, symbol)\` but go to
            different states. For "ends with \`ab\`" as an NFA:

            ~~~
            q0, a, q0      q0 loops on a and b…
            q0, b, q0
            q0, a, q1      …and also guesses "this a starts the ab"
            q1, b, q2
            ~~~

            Reading an \`a\` from \`q0\` now leads to **both** \`q0\` and \`q1\` at once.

            ## ε-moves (empty string)
            Use **ε** as the symbol for a move that consumes no input. You can type the Greek
            letter or any of \`eps\`, \`epsilon\`, \`lambda\`, \`λ\` — all normalise to ε. ε is a
            move, **not** an input symbol, so it never joins Σ:

            ~~~
            q0, ε, q1      jump to q1 without reading anything
            ~~~

            ## How a run is drawn
            The Visualizer uses **active-set (subset) simulation**: it tracks every state the
            NFA could be in, so **several states light up together** and the on-canvas badge
            reads \`Active: {q0, q1}\`. Each input symbol advances the whole set (then takes the
            ε-closure); the word is **accepted** when any active state is in F. The transport
            (step / play / scrub) works exactly as for a DFA.

            ## Convert to DFA
            When the machine is nondeterministic, a **Convert to DFA** button appears under
            Build. It runs the **subset construction** and loads the equivalent DFA back into
            the form, with subset states named \`{q0|q1}\`. The badge then flips to **DFA**.

            ## Export
            Export mirrors the machine: a nondeterministic definition emits
            \`fsm::nfa\` (ε-moves as \`on_eps(...)\`), while a deterministic one emits the
            simpler \`fsm::dfa\`. DOT shows parallel and ε edges.

            For C++ the preview offers an **Identity type** toggle:
            - **\`std::string\`** — states and symbols are string labels; works for any
            label text.
            - **\`enum class\`** — generates \`enum class State\` / \`enum class Event\` plus a
            \`name()\` table, matching idiomatic hand-written code (\`fsm::dfa<State, Event>\`).
            Labels that aren't valid C++ identifiers are sanitised (and de-collided);
            \`name()\` keeps the original display text.

            **Import** reads both C++ forms back (the \`enum class\` form via its \`name()\`
            table), plus DOT, so a machine round-trips. Entry/exit action bodies and the
            \`undefined()\` policy are not re-imported. The code preview is a movable,
            resizable window with **Copy** and **Save**.`
        },

        // ============================== Conversions ==============================
        {
            id: "subset", category: "Conversions", glyph: "●",
            title: "NFA → DFA: the subset construction",
            summary: "A DFA state is a set of NFA states.",
            body: `Any NFA can be converted to a DFA accepting the same language by the **subset
            (powerset) construction**. The key idea: one DFA state is a *set* of NFA states
            — all the places the NFA could be at once.

            ## ε-closure
            **ε-closure(S)** = S together with every state reachable from S using ε-moves
            alone.

            ## The construction
            1. **Start state:** ε-closure({q₀}).
            2. For a DFA state *T* and symbol *a*, compute
            move(T, a) = ∪ δ(t, a) for t ∈ T, then take its ε-closure. That set is the
            next DFA state (create it if it is new).
            3. A DFA state is **accepting** iff it contains **any** NFA accepting state.
            4. Repeat for every reachable subset until no new subsets appear.

            ## State blow-up
            An NFA with *n* states can yield a DFA with up to **2ⁿ** states, though most
            practical conversions stay small. A follow-up **minimization** pass then merges
            equivalent states into the unique smallest DFA.`
        },

        // ============================== Applications ==============================
        {
            id: "applications", category: "Applications", glyph: "●",
            title: "Where FSMs are used",
            summary: "Lexers, regex, search, protocols, circuits.",
            body: `Finite-state machines appear wherever a system has a fixed set of modes and
            reacts to a stream of events:

            - **Lexical analysis** — compilers tokenise source code with DFAs (lex / flex).
            - **Regular expressions** — regex engines compile patterns to NFAs/DFAs.
            - **String search** — Knuth–Morris–Pratt and Aho–Corasick are finite automata.
            - **Protocol & UI state** — TCP connection state, dialog / wizard flow, game AI.
            - **Digital logic** — sequential circuits are Moore / Mealy machines.
            - **Input validation** — phone numbers, dates, identifiers, number formats.

            If the logic needs only *bounded* memory — essentially "which mode am I in?" —
            an FSM is usually the clearest and fastest model.`
        },

        // ============================== Examples ==============================
        {
            id: "ex-even-ones", category: "Examples · DFA", glyph: "▸",
            title: "Even number of 1s",
            summary: "Σ = {0,1}; accept an even count of 1s.",
            body: `Over Σ = {0, 1}, accept strings with an **even number of 1s**. Two states:
            \`even\` (start **and** accepting) and \`odd\`. A 0 keeps the state; a 1 flips it.

            ~~~
            δ(even, 0) = even      δ(even, 1) = odd
            δ(odd,  0) = odd       δ(odd,  1) = even
            ~~~

            So \`1 0 1\` ends in *even* (accepted), while \`1 1 1\` ends in *odd* (rejected).
            Press **Open in Studio** to build and run it.`,
            def: {
                symbols: "0, 1",
                states: "even, odd",
                transitions: "even, 0, even\neven, 1, odd\nodd, 0, odd\nodd, 1, even",
                initial: "even",
                accept: "even"
            }
        },
        {
            id: "ex-ends-ab", category: "Examples · DFA", glyph: "▸",
            title: "Ends with “ab”",
            summary: "Σ = {a,b}; accept strings ending in ab.",
            body: `Over Σ = {a, b}, accept strings that **end with \`ab\`**. Track how much of the
            suffix we have seen: \`s0\` (nothing), \`sA\` (just saw an a), \`sAB\` (accepting).

            ~~~
            δ(s0,  a) = sA     δ(s0,  b) = s0
            δ(sA,  a) = sA     δ(sA,  b) = sAB
            δ(sAB, a) = sA     δ(sAB, b) = s0
            ~~~

            Press **Open in Studio** to try words like \`a a b\` (accepted) or \`a b a\`
            (rejected).`,
            def: {
                symbols: "a, b",
                states: "s0, sA, sAB",
                transitions: "s0, a, sA\ns0, b, s0\nsA, a, sA\nsA, b, sAB\nsAB, a, sA\nsAB, b, s0",
                initial: "s0",
                accept: "sAB"
            }
        },
        {
            id: "ex-div3", category: "Examples · DFA", glyph: "▸",
            title: "Binary number divisible by 3",
            summary: "Σ = {0,1}; MSB-first; accept multiples of 3.",
            body: `Over Σ = {0, 1}, read a binary number most-significant-bit first and accept it
            when it is **divisible by 3**. The state tracks the value so far **mod 3**:
            reading bit *b* updates the remainder to (2·r + b) mod 3. States \`r0\` (start
            **and** accepting), \`r1\`, \`r2\`.

            ~~~
            δ(r0, 0) = r0      δ(r0, 1) = r1
            δ(r1, 0) = r2      δ(r1, 1) = r0
            δ(r2, 0) = r1      δ(r2, 1) = r2
            ~~~

            So \`1 1 0\` (= 6) ends in *r0* (accepted); \`1 0\` (= 2) ends in *r2* (rejected).`,
            def: {
                symbols: "0, 1",
                states: "r0, r1, r2",
                transitions: "r0, 0, r0\nr0, 1, r1\nr1, 0, r2\nr1, 1, r0\nr2, 0, r1\nr2, 1, r2",
                initial: "r0",
                accept: "r0"
            }
        },
        {
            id: "ex-turnstile", category: "Examples · DFA", glyph: "▸",
            title: "Turnstile controller",
            summary: "Σ = {coin, push}; Locked ⇄ Unlocked, with actions.",
            body: `A coin-operated **turnstile**: it stays \`Locked\` until you drop a coin, then
            \`Unlocked\` lets one person push through and re-locks behind them.

            ~~~
            δ(Locked,   coin) = Unlocked    δ(Locked,   push) = Locked
            δ(Unlocked, push) = Locked      δ(Unlocked, coin) = Unlocked
            ~~~

            \`Unlocked\` is marked accepting ("may pass"). The entry actions (**engage barrier** /
            **release barrier**) show up as \`≫ entry\` lines in the **Log** tab as each step
            fires. Press **Open in Studio** and play the preloaded \`coin push coin\`.`,
            def: {
                symbols: "coin, push",
                states: "Locked, Unlocked",
                transitions: "Locked, push, Locked\nLocked, coin, Unlocked\nUnlocked, coin, Unlocked\nUnlocked, push, Locked",
                initial: "Locked",
                accept: "Unlocked",
                actions: "Locked : engage barrier : \nUnlocked : release barrier : ",
                word: "coin push coin"
            }
        },
        {
            id: "ex-vending", category: "Examples · DFA", glyph: "▸",
            title: "Vending machine (25¢)",
            summary: "Σ = {nickel, dime}; accumulate 25¢, then dispense.",
            body: `A drink machine that costs **25¢** and takes \`nickel\` (5¢) and \`dime\` (10¢). Each
            state is the amount banked so far; once it reaches 25¢ it moves to the accepting
            \`Dispense\` state and resets for the next sale.

            ~~~
            δ(c0, nickel)=c5   δ(c0, dime)=c10   …   δ(c15, dime)=Dispense
            δ(c20, nickel)=Dispense   δ(c20, dime)=Dispense   (overpay still dispenses)
            ~~~

            Press **Open in Studio** and play \`dime dime nickel\` (10 + 10 + 5 = 25¢) to reach
            \`Dispense\`.`,
            def: {
                symbols: "nickel, dime",
                states: "c0, c5, c10, c15, c20, Dispense",
                transitions: "c0, nickel, c5\nc0, dime, c10\nc5, nickel, c10\nc5, dime, c15\nc10, nickel, c15\nc10, dime, c20\nc15, nickel, c20\nc15, dime, Dispense\nc20, nickel, Dispense\nc20, dime, Dispense\nDispense, nickel, c5\nDispense, dime, c10",
                initial: "c0",
                accept: "Dispense",
                actions: "Dispense : dispense drink : ",
                word: "dime dime nickel"
            }
        },
        {
            id: "ex-tcp", category: "Examples · DFA", glyph: "▸",
            title: "TCP connection lifecycle",
            summary: "Client-side connect → established → teardown.",
            body: `The client side of a **TCP connection**, from the active open to the timed close:

            ~~~
            δ(Closed, connect) = SynSent       δ(SynSent, synack) = Established
            δ(Established, close) = FinWait     δ(FinWait, finack) = TimeWait
            δ(TimeWait, timeout) = Closed
            ~~~

            \`Established\` is accepting ("connection open"). The preloaded run
            \`connect synack close finack timeout\` passes **through** \`Established\` and then
            tears the connection down — a good reminder that acceptance is about the *final*
            state, so this run legitimately ends un-accepted back at \`Closed\`.`,
            def: {
                symbols: "connect, synack, close, finack, timeout",
                states: "Closed, SynSent, Established, FinWait, TimeWait",
                transitions: "Closed, connect, SynSent\nSynSent, synack, Established\nEstablished, close, FinWait\nFinWait, finack, TimeWait\nTimeWait, timeout, Closed",
                initial: "Closed",
                accept: "Established",
                actions: "SynSent : send SYN : \nEstablished : open socket : close socket\nTimeWait : wait 2·MSL : ",
                word: "connect synack close finack timeout"
            }
        },
        {
            id: "ex-keypad", category: "Examples · DFA", glyph: "▸",
            title: "Keypad door lock",
            summary: "Σ = {1,2,3,4}; opens only for the code 1 2 3 4.",
            body: `A door keypad that **opens only for the exact code \`1 2 3 4\`**. It is a *partial*
            DFA — a wrong digit has no transition, so the run simply rejects and the token
            stops:

            ~~~
            δ(Start, 1) = G1    δ(G1, 2) = G2    δ(G2, 3) = G3    δ(G3, 4) = Unlocked
            ~~~

            Press **Open in Studio** and play \`1 2 3 4\` to reach the accepting \`Unlocked\`
            state; edit the word to e.g. \`1 3\` to watch it reject. Partial-but-deterministic
            is still a DFA.`,
            def: {
                symbols: "1, 2, 3, 4",
                states: "Start, G1, G2, G3, Unlocked",
                transitions: "Start, 1, G1\nG1, 2, G2\nG2, 3, G3\nG3, 4, Unlocked",
                initial: "Start",
                accept: "Unlocked",
                actions: "Unlocked : open door : ",
                word: "1 2 3 4"
            }
        },
        {
            id: "ex-nfa-ends-ab", category: "Examples · NFA", glyph: "▸",
            title: "NFA: ends with “ab”",
            summary: "Σ = {a,b}; the same language as the DFA, nondeterministically.",
            body: `The same "ends with \`ab\`" language, built as an **NFA** — compare it with the
            3-state DFA above. State \`q0\` loops on everything and *guesses* when the final
            \`ab\` begins:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, b) = {q2}
            q2 is accepting
            ~~~

            Open it and step through \`a a b\`: reading the first \`a\` lights up **both** \`q0\`
            and \`q1\` (watch the \`Active: {…}\` badge). The word is accepted because one branch
            reaches \`q2\`. Then press **Convert to DFA** to see the subset construction turn it
            back into a deterministic machine.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, b, q2",
                initial: "q0",
                accept: "q2"
            }
        },
        {
            id: "ex-nfa-contains-ab", category: "Examples · NFA", glyph: "▸",
            title: "NFA: contains “ab”",
            summary: "Σ = {a,b}; accept any string with ab somewhere inside.",
            body: `Accept any string that **contains \`ab\`** as a substring. \`q0\` loops while it
            waits, *guesses* the \`a\` that begins the match into \`q1\`, and once \`ab\` is seen the
            machine parks in the accepting sink \`q2\` and stays there:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, b) = {q2}
            δ(q2, a) = {q2}        δ(q2, b) = {q2}
            q2 is accepting
            ~~~

            Step through \`b a a b a\`: the match locks in at the first \`ab\`, after which every
            further symbol keeps \`q2\` lit. Words with no \`ab\` (e.g. \`b b b\`) are rejected.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, b, q2\nq2, a, q2\nq2, b, q2",
                initial: "q0",
                accept: "q2"
            }
        },
        {
            id: "ex-nfa-eps", category: "Examples · NFA", glyph: "▸",
            title: "ε-NFA: aⁱbʲ",
            summary: "Σ = {a,b}; some a’s then some b’s, joined by an ε-move.",
            body: `Accept strings of the form \`a…a b…b\` (zero or more \`a\`s followed by zero or more
            \`b\`s). An **ε-move** stitches the "reading a’s" phase to the "reading b’s" phase
            without consuming a symbol:

            ~~~
            δ(q0, a) = {q0}
            δ(q0, ε) = {q1}        ← jump to the b-phase for free
            δ(q1, b) = {q1}
            q1 is accepting
            ~~~

            Because the ε-closure of \`q0\` always includes \`q1\`, the empty string and pure
            \`a\`-strings are accepted too. Try \`a a b b\` (accepted) and \`b a\` (rejected).`,
            def: {
                symbols: "a, b",
                states: "q0, q1",
                transitions: "q0, a, q0\nq0, ε, q1\nq1, b, q1",
                initial: "q0",
                accept: "q1"
            }
        },
        {
            id: "ex-nfa-eps-union", category: "Examples · NFA", glyph: "▸",
            title: "ε-NFA: all a’s or all b’s",
            summary: "Σ = {a,b}; a union of two languages built with ε-moves.",
            body: `Accept strings that are **all \`a\`s or all \`b\`s** (including the empty string). Two
            ε-moves out of the start state split the run into two guesses — one branch that
            only reads \`a\`s, one that only reads \`b\`s:

            ~~~
            δ(q0, ε) = {qa, qb}    ← branch, consuming nothing
            δ(qa, a) = {qa}        qa is accepting
            δ(qb, b) = {qb}        qb is accepting
            ~~~

            Because the ε-closure of \`q0\` is \`{q0, qa, qb}\`, the empty string is accepted
            immediately. Reading an \`a\` kills the \`qb\` branch (and vice-versa), so a mixed
            string like \`a b\` gets stuck and is rejected. This is the automaton form of the
            regular expression \`a* | b*\`.`,
            def: {
                symbols: "a, b",
                states: "q0, qa, qb",
                transitions: "q0, ε, qa\nq0, ε, qb\nqa, a, qa\nqb, b, qb",
                initial: "q0",
                accept: "qa, qb"
            }
        },
        {
            id: "ex-nfa-substring-cat", category: "Examples · NFA", glyph: "▸",
            title: "NFA: contains “cat”",
            summary: "Σ = {c,a,t,x}; substring search (regex → NFA).",
            body: `Accept any string that **contains \`cat\`** as a substring — the classic
            substring-search NFA that a regex like \`.*cat.*\` compiles to. \`q0\` loops on every
            symbol and *guesses* the \`c\` that begins a match:

            ~~~
            δ(q0, c) = {q0, q1}    δ(q0, a) = δ(q0, t) = δ(q0, x) = {q0}
            δ(q1, a) = {q2}        δ(q2, t) = {q3}
            δ(q3, ·) = {q3}        q3 is the accepting sink
            ~~~

            Play \`x c a t x\`: reading the \`c\` lights up **both** \`q0\` and \`q1\` (watch the
            \`Active: {…}\` badge); the match branch reaches \`q3\` and parks there. Words without
            \`cat\` (e.g. \`t a c\`) are rejected.`,
            def: {
                symbols: "c, a, t, x",
                states: "q0, q1, q2, q3",
                transitions: "q0, c, q0\nq0, a, q0\nq0, t, q0\nq0, x, q0\nq0, c, q1\nq1, a, q2\nq2, t, q3\nq3, c, q3\nq3, a, q3\nq3, t, q3\nq3, x, q3",
                initial: "q0",
                accept: "q3",
                word: "x c a t x"
            }
        },
        {
            id: "ex-nfa-file-ext", category: "Examples · NFA", glyph: "▸",
            title: "NFA: ends in .png or .jpg",
            summary: "Σ = {a, dot, p, n, g, j}; a filename suffix matcher.",
            body: `A filename **suffix matcher**: accept names that **end in \`.png\` or \`.jpg\`**. Here
            \`dot\` is the \`.\` and \`a\` stands for any other filename character. \`q0\` scans the
            name and *guesses* the \`.\` that starts the final extension, which branches into a
            \`png\` arm and a \`jpg\` arm:

            ~~~
            δ(q0, ·)   = {q0}          (scan any character)
            δ(q0, dot) = {q0, d1}      (guess the extension dot)
            d1 —p→ p1 —n→ p2 —g→ acc   (.png)
            d1 —j→ j1 —p→ j2 —g→ acc   (.jpg)
            ~~~

            \`acc\` has no outgoing edges, so it only accepts when the string **ends** there.
            Play \`a a dot p n g\` (= \`aa.png\`). This is an NFA because \`q0\` on \`dot\` goes two
            ways at once.`,
            def: {
                symbols: "a, dot, p, n, g, j",
                states: "q0, d1, p1, p2, j1, j2, acc",
                transitions: "q0, a, q0\nq0, dot, q0\nq0, p, q0\nq0, n, q0\nq0, g, q0\nq0, j, q0\nq0, dot, d1\nd1, p, p1\np1, n, p2\np2, g, acc\nd1, j, j1\nj1, p, j2\nj2, g, acc",
                initial: "q0",
                accept: "acc",
                word: "a a dot p n g"
            }
        },
        {
            id: "ex-nfa-second-last", category: "Examples · Conversion", glyph: "▸",
            title: "Convert: second-from-last symbol is “a”",
            summary: "Σ = {a,b}; 3-state NFA → 4-state DFA.",
            body: `Accept strings whose **second-to-last symbol is \`a\`**. The NFA simply *guesses*
            which \`a\` is the second-from-last and then reads exactly one more symbol:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, a) = {q2}        δ(q1, b) = {q2}
            q2 is accepting
            ~~~

            Only three states — but the equivalent DFA needs **four** (it must remember the
            last two symbols). Build it, run \`b a b\` (accepted), then press **Convert to DFA**
            to watch the subset construction expand it.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, a, q2\nq1, b, q2",
                initial: "q0",
                accept: "q2"
            }
        },
        {
            id: "ex-conv-third-last", category: "Examples · Conversion", glyph: "▸",
            title: "Convert: third-from-last symbol is “a”",
            summary: "Σ = {a,b}; 4-state NFA → 8-state DFA (the blow-up).",
            body: `The same trick one position deeper: accept strings whose **third-from-last
            symbol is \`a\`**. The NFA guesses that \`a\`, then reads exactly two more symbols:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, a) = {q2}        δ(q1, b) = {q2}
            δ(q2, a) = {q3}        δ(q2, b) = {q3}
            q3 is accepting
            ~~~

            Four NFA states — but the equivalent DFA needs **eight** (it must remember the
            last three symbols). This is the **2ⁿ state blow-up** from the subset-construction
            page in miniature: run \`a b b\` (accepted), then **Convert to DFA** and count the
            \`{…}\` states.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2, q3",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, a, q2\nq1, b, q2\nq2, a, q3\nq2, b, q3",
                initial: "q0",
                accept: "q3"
            }
        }
    ]
}
