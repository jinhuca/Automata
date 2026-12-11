pragma ComponentBehavior: Bound
import QtQuick

// Pure data: the curated Turing-machine reference topics rendered by KnowledgePage.
// Content only, no logic. Each topic is { id, category, glyph, title, summary,
// body }; `body` is Markdown authored as an indented template literal
// (KnowledgePage.dedent strips the common lead indent before rendering). "Open in
// Studio" topics also carry a `def` with the Build fields. Transition examples use
// this tool's syntax:
//
//     from, read -> to, write, move      (read/write: one tape symbol, _ = blank;
//                                          move: L / R / S)
QtObject {
    readonly property var topics: [
        {
            id: "what-is-tm", category: "Foundations", glyph: "▣",
            title: "What is a Turing machine?",
            summary: "A finite control with an unbounded read/write tape.",
            body: `
                A **Turing machine (TM)** is a finite-state control attached to an
                **infinite tape** divided into cells, with a **head** that sits over one
                cell. On each step the machine reads the symbol under the head and, based
                on that symbol and its current state, it **writes** a symbol back into the
                cell, **moves** the head one cell left or right (or stays put), and enters
                a new state.

                That single read/write tape is what lifts a TM above a finite automaton or
                a pushdown automaton. A DFA only remembers "which state am I in"; a PDA
                adds a stack it can only touch at the top. A TM can revisit and rewrite
                **any** cell as often as it likes — enough power to compute anything that
                can be computed at all (see *The Church–Turing thesis*).

                This studio models a **deterministic single-tape** TM: at most one rule
                applies to each *(state, symbol)* pair, the tape is two-way infinite, and
                there is one blank symbol plus explicit accepting and rejecting halt
                states.
            `
        },
        {
            id: "formal-definition", category: "Foundations", glyph: "∑",
            title: "The formal 7-tuple",
            summary: "Q, Σ, Γ, δ, q₀, q_accept, q_reject.",
            body: `
                A deterministic TM is a 7-tuple **(Q, Σ, Γ, δ, q₀, q_accept, q_reject)**:

                - **Q** — a finite set of states.
                - **Σ** — the input alphabet (the symbols a word is made of; the blank ∉ Σ).
                - **Γ** — the tape alphabet, with **Σ ⊆ Γ** and the blank symbol ∈ Γ.
                - **δ: Q × Γ → Q × Γ × {L, R, S}** — the transition function: given a state
                  and the symbol read, it gives the next state, the symbol to write and a
                  head move.
                - **q₀ ∈ Q** — the start state.
                - **q_accept, q_reject ∈ Q** — the halting states (reaching either stops the
                  machine at once).

                A **configuration** is the whole snapshot: the current state, the tape
                contents, and the head position. The machine starts with the input written
                on an otherwise-blank tape, the head on the first cell, in state q₀.

                In this tool you fill Q, Σ and Γ as comma-separated lists, set the blank
                symbol, pick q₀, and list the accept and reject states.
            `
        },
        {
            id: "the-tape", category: "Mechanics", glyph: "▤",
            title: "The tape & head",
            summary: "A two-way infinite strip of cells; blanks everywhere else.",
            body: `
                The **tape** is an infinite line of cells stretching both ways. Only
                finitely many cells are ever non-blank — the input sits on the tape at the
                start, and every other cell holds the **blank symbol** (written \`_\` by
                default). The **head** marks the one cell being read and (possibly) written
                this step.

                A single step does three things, in order:

                1. **Write** a symbol into the head's cell (it may be the same symbol, or
                   the blank — overwriting what was there).
                2. **Move** the head one cell **L**eft or **R**ight, or leave it in place
                   (**S**tay).
                3. Enter the next **state**.

                In the visualizer the tape ribbon shows the cells with the head cell
                outlined and a ▼ marker above it. Step a run and watch the head sweep back
                and forth, rewriting cells as it goes.
            `
        },
        {
            id: "transitions", category: "Mechanics", glyph: "→",
            title: "Transitions (δ)",
            summary: "Read a symbol; write, move, change state.",
            body: `
                A transition is driven by a *(state, symbol-read)* pair. In this tool a
                rule is written:

                ~~~
                from, read -> to, write, move
                ~~~

                - **from** — the state the rule applies in.
                - **read** — the tape symbol that must be under the head (\`_\` = blank).
                - **to** — the next state.
                - **write** — the symbol written back into the cell (\`_\` = blank).
                - **move** — **L** (left), **R** (right) or **S** (stay).

                Because the machine is **deterministic**, each *(from, read)* pair may have
                at most one rule. If you enter two rules for the same pair the tool warns
                you and uses the first. If **no** rule matches the current *(state, symbol)*
                and the state is neither accepting nor rejecting, the machine **halts by
                getting stuck**.

                Example — sweep right, flipping every bit, until a blank is reached:

                ~~~
                q0, 0 -> q0, 1, R
                q0, 1 -> q0, 0, R
                q0, _ -> qacc, _, S
                ~~~
            `
        },
        {
            id: "halting", category: "Mechanics", glyph: "✓",
            title: "Halting: accept, reject, loop",
            summary: "Accept/reject states stop; otherwise it may run forever.",
            body: `
                Unlike a DFA — which always halts after reading the input — a TM decides
                for itself when to stop. There are three outcomes:

                - **Accept** — the machine enters an **accepting state**. It halts and the
                  word is in the language.
                - **Reject** — the machine enters a **rejecting state**, *or* gets **stuck**
                  (no rule applies in a non-halting state). It halts; the word is rejected.
                - **Loop** — the machine never reaches a halting state and runs forever.

                This last case is the heart of why the halting problem is undecidable: in
                general you cannot tell in advance whether a TM will halt. To keep the
                visualizer responsive it enforces a **step cap** — a run that hits the cap
                is reported as "step limit reached" rather than hanging.

                A language whose TM **always halts** (accepts or rejects every input) is
                **decidable**; one where the TM accepts every member but may loop on
                non-members is only **recognisable**.
            `
        },
        {
            id: "determinism", category: "Theory", glyph: "⌥",
            title: "Determinism & nondeterminism",
            summary: "For TMs, nondeterminism adds no computational power.",
            body: `
                This studio simulates a **deterministic** TM (DTM): one move per
                *(state, symbol)*. A **nondeterministic** TM (NTM) could have several moves
                and would accept if *some* branch accepts.

                A striking theorem: **every NTM can be simulated by a DTM** recognising the
                same language (by breadth-first search over the tree of choices). So, unlike
                pushdown automata — where nondeterminism is strictly more powerful —
                nondeterminism adds **no** computational power to Turing machines. It can
                change *efficiency* dramatically (this is the P vs NP question), but not
                what is computable at all.

                That equivalence is exactly why restricting this tool to the deterministic
                model loses no expressive power while keeping each run a single, scrubbable
                path you can follow by hand.
            `
        },
        {
            id: "church-turing", category: "Theory", glyph: "∞",
            title: "The Church–Turing thesis",
            summary: "TMs capture exactly the effectively computable.",
            body: `
                The **Church–Turing thesis** holds that *every function computable by any
                effective procedure is computable by a Turing machine*. Despite their
                austere definition — a tape, a head, a finite table of rules — TMs are as
                powerful as any model of computation yet devised: the λ-calculus, general
                recursive functions, random-access machines and real programming languages
                all compute **exactly** the same class of functions.

                Consequences worth internalising:

                - **Universality** — a single *universal* TM can simulate any other TM given
                  its description as input. This is the theoretical ancestor of the
                  stored-program computer.
                - **Undecidability** — some problems (the **halting problem** chief among
                  them) cannot be solved by *any* TM, hence by any computer at all.

                Everything in the Chomsky hierarchy below the recursively-enumerable
                languages — regular (DFA), context-free (PDA), context-sensitive — is a
                proper subclass of what a TM recognises.
            `
        },
        {
            id: "example-bitflip", category: "Examples", glyph: "▶",
            title: "Example: bit flipper",
            summary: "Rewrite every 0↔1, then accept.",
            def: {
                states: "q0, qacc", input: "0, 1", tape: "0, 1, _", blank: "_",
                transitions: "q0, 0 -> q0, 1, R\nq0, 1 -> q0, 0, R\nq0, _ -> qacc, _, S",
                initial: "q0", accept: "qacc", reject: ""
            },
            body: `
                The simplest kind of TM: a **transducer** that transforms the tape. It
                sweeps right, flipping each bit, and accepts when it runs off the written
                input onto a blank.

                - **States** q0, qacc — **Input** 0, 1 — **Tape** 0, 1, _  — **Blank** _
                - **Initial** q0 — **Accept** qacc

                ~~~
                q0, 0 -> q0, 1, R
                q0, 1 -> q0, 0, R
                q0, _ -> qacc, _, S
                ~~~

                Run \`0110\` and watch the tape become \`1001\`. Notice the head only ever
                moves right — this machine always halts.
            `
        },
        {
            id: "example-replace", category: "Examples", glyph: "▶",
            title: "Example: replace a with b",
            summary: "Overwrite every a with b across the tape.",
            def: {
                states: "q0, qacc", input: "a, b", tape: "a, b, _", blank: "_",
                transitions: "q0, a -> q0, b, R\nq0, b -> q0, b, R\nq0, _ -> qacc, _, S",
                initial: "q0", accept: "qacc", reject: ""
            },
            body: `
                Another one-pass transducer: rewrite every \`a\` as a \`b\`, leaving \`b\`s
                untouched, and accept at the first blank.

                - **States** q0, qacc — **Input** a, b — **Tape** a, b, _ — **Blank** _
                - **Initial** q0 — **Accept** qacc

                ~~~
                q0, a -> q0, b, R
                q0, b -> q0, b, R
                q0, _ -> qacc, _, S
                ~~~

                Run \`abba\` → \`bbbb\`. A good first machine to show that writing is
                independent of moving.
            `
        },
        {
            id: "example-increment", category: "Examples", glyph: "▶",
            title: "Example: binary increment",
            summary: "Add 1 to a binary number (LSB on the right).",
            def: {
                states: "q0, q1, qacc", input: "0, 1", tape: "0, 1, _", blank: "_",
                transitions: "q0, 0 -> q0, 0, R\nq0, 1 -> q0, 1, R\nq0, _ -> q1, _, L\n"
                    + "q1, 1 -> q1, 0, L\nq1, 0 -> qacc, 1, S\nq1, _ -> qacc, 1, S",
                initial: "q0", accept: "qacc", reject: ""
            },
            body: `
                Compute **n + 1** on a binary number written most-significant-bit first.
                First sweep **right** to the end of the number (state q0), then sweep
                **left** adding one with carry (state q1): turn trailing \`1\`s into \`0\`s
                until the first \`0\` (or the leading blank) becomes a \`1\`.

                - **States** q0, q1, qacc — **Input** 0, 1 — **Tape** 0, 1, _ — **Blank** _
                - **Initial** q0 — **Accept** qacc

                ~~~
                q0, 0 -> q0, 0, R
                q0, 1 -> q0, 1, R
                q0, _ -> q1, _, L
                q1, 1 -> q1, 0, L
                q1, 0 -> qacc, 1, S
                q1, _ -> qacc, 1, S
                ~~~

                Run \`0111\` → \`1000\`, and \`101\` → \`110\`. The final \`_ -> 1\` rule
                handles the carry out of the most significant bit.
            `
        },
        {
            id: "example-anbn", category: "Examples", glyph: "▶",
            title: "Example: aⁿbⁿ by crossing off",
            summary: "Match each a with a b using tape markers.",
            def: {
                states: "q0, q1, q2, q3, qacc", input: "a, b", tape: "a, b, X, Y, _", blank: "_",
                transitions: "q0, a -> q1, X, R\nq0, Y -> q3, Y, R\n"
                    + "q1, a -> q1, a, R\nq1, Y -> q1, Y, R\nq1, b -> q2, Y, L\n"
                    + "q2, a -> q2, a, L\nq2, Y -> q2, Y, L\nq2, X -> q0, X, R\n"
                    + "q3, Y -> q3, Y, R\nq3, _ -> qacc, _, S",
                initial: "q0", accept: "qacc", reject: ""
            },
            body: `
                The classic decider for \`{ aⁿbⁿ | n ≥ 1 }\`. A finite automaton cannot
                recognise this, and a PDA needs its stack — a TM does it by **crossing
                off** matching symbols on the tape. Cross the leftmost \`a\` (write \`X\`),
                scan right to the first unmatched \`b\` and cross it (write \`Y\`), scan
                back left, and repeat. When no \`a\`s remain, check that only \`Y\`s are
                left before the blank.

                - **States** q0..q3, qacc — **Input** a, b — **Tape** a, b, X, Y, _
                - **Initial** q0 — **Accept** qacc

                ~~~
                q0, a -> q1, X, R        ; cross an a, go find its b
                q1, b -> q2, Y, L        ; cross the matching b, go back
                q2, X -> q0, X, R        ; leftmost a crossed? restart
                q0, Y -> q3, Y, R        ; no a's left — verify the tail
                q3, _ -> qacc, _, S
                ~~~

                Run \`aabb\` (accepted) and \`aab\` (gets stuck — rejected). Step it to
                watch the head shuttle back and forth laying down X/Y markers.
            `
        },
        {
            id: "using-the-tool", category: "Foundations", glyph: "?",
            title: "Using the Visualizer",
            summary: "Build a TM, load a word, and step it.",
            body: `
                1. In the **Build** form, list the states, input alphabet (Σ) and tape
                   alphabet (Γ), set the **blank symbol**, choose the initial state, and
                   list the **accept** and **reject** states.
                2. Write the transition rules, one per line, as
                   \`from, read -> to, write, move\` where move is **L**, **R** or **S**
                   and \`_\` denotes the blank. Then press **Build**.
                3. Type an input **word** in the Log tab and **Step** or **Run** it. The
                   head reads, writes and moves; the state graph highlights the current
                   state and the firing edge.
                4. Watch the **tape ribbon** at the bottom of the canvas rewrite cells and
                   the head sweep across them. The run transport lets you step back and
                   scrub through the computation.

                Invalid or undeclared symbols are underlined in the transition editor;
                hover a line to read the diagnostic. A run that never halts stops at the
                step cap.
            `
        }
    ]
}
