pragma ComponentBehavior: Bound
import QtQuick

// Pure data: the curated PDA reference topics rendered by KnowledgePage. Content
// only, no logic. Each topic is { id, category, glyph, title, summary, body };
// `body` is Markdown authored as an indented template literal (KnowledgePage.dedent
// strips the common lead indent before rendering). Mirrors fsm_visualizer's
// KnowledgeContent. Transition examples use this tool's syntax:
//
//     from, input, pop -> to, push        (input '-' or empty = ε-move; push '-' = pop only)
QtObject {
    readonly property var topics: [
        {
            id: "what-is-pda", category: "Foundations", glyph: "▣",
            title: "What is a PDA?",
            summary: "A finite automaton with a stack.",
            body: `
                A **pushdown automaton (PDA)** is a finite-state machine given one extra
                piece of unbounded memory: a **stack**. On each step it may look at the
                next input symbol *and* the symbol on top of the stack, then move to a new
                state while **popping** the top symbol and **pushing** zero or more symbols
                back on.

                That single stack is exactly the power a DFA/NFA lacks. A finite automaton
                can only remember "which of finitely many states am I in", so it cannot
                count without bound. A PDA can push a marker for every \`a\` it reads and
                pop one for every \`b\` — so it can recognise languages like
                \`aⁿbⁿ\` that no finite automaton can.

                PDAs recognise exactly the **context-free languages** — the same class
                described by context-free grammars (see *PDAs and grammars*).
            `
        },
        {
            id: "formal-definition", category: "Foundations", glyph: "∑",
            title: "The formal 7-tuple",
            summary: "Q, Σ, Γ, δ, q₀, Z₀, F.",
            body: `
                A PDA is a 7-tuple **(Q, Σ, Γ, δ, q₀, Z₀, F)**:

                - **Q** — a finite set of states.
                - **Σ** — the input alphabet (the symbols a word is made of).
                - **Γ** — the stack alphabet (the symbols that may sit on the stack).
                - **δ** — the transition relation (see *Transitions & ε-moves*).
                - **q₀ ∈ Q** — the start state.
                - **Z₀ ∈ Γ** — the initial stack symbol; the stack holds just Z₀ at the start.
                - **F ⊆ Q** — the accepting (final) states.

                A **configuration** (or *instantaneous description*) is the triple
                (current state, remaining input, stack contents). The machine starts in
                (q₀, w, Z₀) and takes steps allowed by δ until the input is consumed.

                In this tool you fill Q, Σ and Γ as comma-separated lists, pick q₀ and Z₀,
                list F, and write δ as transition lines.
            `
        },
        {
            id: "the-stack", category: "Mechanics", glyph: "▤",
            title: "The stack",
            summary: "Last-in, first-out memory; Z₀ marks the bottom.",
            body: `
                The stack is **LIFO** memory: you only ever touch the **top**. A move
                pops the current top symbol and pushes a (possibly empty) string of
                symbols in its place — the **first** symbol of the push ends up on top.

                The stack starts holding a single symbol, the **initial stack symbol Z₀**.
                It is common to use Z₀ as a bottom-of-stack marker: a rule can test "is
                Z₀ on top?" to detect an empty-ish stack without the machine ever reading
                below it.

                In the visualizer the stack panel shows the top cell highlighted and Z₀
                at the bottom. Watch it grow as symbols are pushed and shrink as they are
                popped while you step a run.
            `
        },
        {
            id: "transitions", category: "Mechanics", glyph: "→",
            title: "Transitions & ε-moves",
            summary: "Read input + top of stack; pop, move, push.",
            body: `
                A transition fires on a *(state, input, stack-top)* triple. In this tool a
                rule is written:

                ~~~
                from, input, pop -> to, push
                ~~~

                - **from** — the state the rule applies in.
                - **input** — the input symbol consumed, or \`-\` / \`ε\` for an **ε-move**.
                - **pop** — the stack symbol that must be on top (it is removed).
                - **to** — the next state.
                - **push** — whitespace-separated symbols to push, top-first; \`-\` = push nothing.

                An **ε-move** consumes *no* input — it may fire based on the stack alone.
                ε-moves let a PDA reorganise its stack or change state "for free", and are
                part of what makes PDAs genuinely more expressive than DFAs.

                Example — push an \`A\` for each \`a\`, leaving the old top in place:

                ~~~
                q0, a, Z -> q0, A Z
                q0, a, A -> q0, A A
                ~~~
            `
        },
        {
            id: "acceptance", category: "Mechanics", glyph: "✓",
            title: "Acceptance modes",
            summary: "Final state, empty stack, or either.",
            body: `
                A PDA accepts a word if, after consuming **all** of the input, it reaches
                an accepting configuration. There are two classic criteria — this tool
                offers both, plus their union:

                - **Final state** — accept if the machine ends in a state of F
                  (the stack contents don't matter).
                - **Empty stack** — accept if the stack is empty when the input runs out
                  (the state doesn't matter).
                - **Either** — accept if *either* condition holds.

                The two criteria recognise the **same class** of languages (the
                context-free languages): any PDA using one can be converted to an
                equivalent PDA using the other. Which is more convenient depends on the
                machine you are designing.
            `
        },
        {
            id: "nondeterminism", category: "Theory", glyph: "⌥",
            title: "Nondeterminism (NPDA)",
            summary: "Multiple moves may apply; not determinizable.",
            body: `
                PDAs are generally **nondeterministic** (NPDA): several transitions can
                apply to the same configuration, and ε-moves can compete with input-reading
                moves. The machine accepts a word if **some** sequence of choices leads to
                an accepting configuration.

                Crucially — unlike finite automata, where every NFA has an equivalent DFA —
                **nondeterministic PDAs are strictly more powerful than deterministic ones.**
                There is no general "determinize a PDA" construction; the deterministic
                context-free languages are a proper subclass.

                Because of this, the visualizer does not try to collapse choices for you.
                When more than one move applies you pick which to take, so you can explore
                a specific accepting computation by hand. The automated *Run* just follows
                one greedy path for illustration.
            `
        },
        {
            id: "cfg-link", category: "Theory", glyph: "↔",
            title: "PDAs and grammars",
            summary: "PDAs recognise exactly the context-free languages.",
            body: `
                The **context-free languages (CFLs)** are precisely the languages a PDA can
                recognise. For every context-free grammar there is a PDA accepting the same
                language, and vice versa.

                The standard construction turns a grammar into a one-state PDA that accepts
                by empty stack: it keeps a *sentential form* on the stack, replaces a
                top-of-stack nonterminal using the grammar's rules (ε-moves), and matches
                terminals against the input. This is why the stack is essential — it holds
                the as-yet-unexpanded part of the derivation.

                Consequences you can feel in examples: balanced brackets, \`aⁿbⁿ\`, and
                palindromes are all context-free (PDA-recognisable), while \`aⁿbⁿcⁿ\` is
                **not** — one stack is not enough to count three things at once.
            `
        },
        {
            id: "example-anbn", category: "Examples", glyph: "▶",
            title: "Example: aⁿbⁿ",
            summary: "Push on a, pop on b; accept by empty stack.",
            // Ready-to-build definition for "Open in Studio" (the eight Build fields;
            // acceptMode 1 = empty stack). Mirrors the transition block below.
            def: {
                states: "q0, q1", input: "a, b", stack: "A, Z",
                transitions: "q0, a, Z -> q0, A Z\nq0, a, A -> q0, A A\nq0, -, Z -> q1, -\n"
                    + "q0, b, A -> q1, -\nq1, b, A -> q1, -\nq1, -, Z -> q1, -",
                initial: "q0", initialStack: "Z", accept: "", acceptMode: 1
            },
            body: `
                The classic non-regular, context-free language
                \`{ aⁿbⁿ | n ≥ 0 }\`. Push an \`A\` for every \`a\`, then pop an \`A\`
                for every \`b\`; accept by **empty stack** so the counts must match.

                - **States** q0, q1 — **Input** a, b — **Stack** A, Z
                - **Initial state** q0 — **Z₀** Z — **Accept by** empty stack

                ~~~
                q0, a, Z -> q0, A Z
                q0, a, A -> q0, A A
                q0, -, Z -> q1, -
                q0, b, A -> q1, -
                q1, b, A -> q1, -
                q1, -, Z -> q1, -
                ~~~

                Try the words \`aabb\` (accepted) and \`aab\` (rejected) in the Visualizer
                and watch the stack rise then fall back to empty.
            `
        },
        {
            id: "example-balanced", category: "Examples", glyph: "▶",
            title: "Example: balanced brackets",
            summary: "Push on '(', pop on ')'.",
            def: {
                states: "q0", input: "(, )", stack: "X, Z",
                transitions: "q0, (, Z -> q0, X Z\nq0, (, X -> q0, X X\n"
                    + "q0, ), X -> q0, -\nq0, -, Z -> q0, -",
                initial: "q0", initialStack: "Z", accept: "", acceptMode: 1
            },
            body: `
                Balanced parentheses — push a marker for each \`(\` and pop one for each
                \`)\`, accepting by empty stack when they match up.

                - **States** q0 — **Input** ( , ) — **Stack** X, Z
                - **Initial state** q0 — **Z₀** Z — **Accept by** empty stack

                ~~~
                q0, (, Z -> q0, X Z
                q0, (, X -> q0, X X
                q0, ), X -> q0, -
                q0, -, Z -> q0, -
                ~~~

                \`(())\` and \`()()\` are accepted; \`(()\` and \`)(\` are not.
            `
        },
        {
            id: "example-equal-ab", category: "Examples", glyph: "▶",
            title: "Example: equal a's and b's",
            summary: "Any order; count a's against b's on one stack.",
            // One state, accept by empty stack. The stack holds a run of A's *or* a
            // run of B's — whichever symbol is currently in surplus — and the other
            // symbol cancels one off the top. 'e' is the ε (empty-input) move.
            def: {
                states: "q", input: "a, b", stack: "Z, A, B",
                transitions: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, a, B -> q\n"
                    + "q, b, Z -> q, B Z\nq, b, B -> q, B B\nq, b, A -> q\nq, e, Z -> q",
                initial: "q", initialStack: "Z", accept: "", acceptMode: 1
            },
            body: `
                The language \`{ w ∈ {a,b}* | #a(w) = #b(w) }\` — **equal numbers** of
                \`a\`s and \`b\`s in *any* order (not just \`aⁿbⁿ\`). A single stack is
                enough: keep a tally of whichever symbol is currently in surplus. The
                stack holds a run of \`A\`s (more \`a\`s so far) **or** a run of \`B\`s
                (more \`b\`s) — never a mix — and the opposite input symbol cancels one
                marker off the top.

                - **States** q — **Input** a, b — **Stack** Z, A, B
                - **Initial state** q — **Z₀** Z — **Accept by** empty stack

                ~~~
                q, a, Z -> q, A Z
                q, a, A -> q, A A
                q, a, B -> q
                q, b, Z -> q, B Z
                q, b, B -> q, B B
                q, b, A -> q
                q, e, Z -> q
                ~~~

                Try \`abba\` and \`aabbab\` (accepted) versus \`aab\` (rejected). This
                shows a PDA counting without the two symbols being neatly separated.
            `
        },
        {
            id: "example-wcwr", category: "Examples", glyph: "▶",
            title: "Example: w c wᴿ palindrome",
            summary: "Marked-centre palindrome; deterministic.",
            // Push the first half, flip to state r at the centre marker c, then match
            // the second half against the stack. Accept by empty stack.
            def: {
                states: "q, r", input: "a, b, c", stack: "Z, A, B",
                transitions: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, a, B -> q, A B\n"
                    + "q, b, Z -> q, B Z\nq, b, A -> q, B A\nq, b, B -> q, B B\n"
                    + "q, c, Z -> r, Z\nq, c, A -> r, A\nq, c, B -> r, B\n"
                    + "r, a, A -> r\nr, b, B -> r\nr, e, Z -> r",
                initial: "q", initialStack: "Z", accept: "", acceptMode: 1
            },
            body: `
                Marked-centre palindromes \`{ w c wᴿ | w ∈ {a,b}* }\` — a string, a
                literal centre marker \`c\`, then the **reverse** of the first half.
                In state \`q\` the machine **pushes** each input symbol (an \`A\` for an
                \`a\`, a \`B\` for a \`b\`); the \`c\` flips it to state \`r\`; then each
                remaining symbol must **match and pop** the top of the stack, so the
                second half is checked against the first in reverse.

                - **States** q, r — **Input** a, b, c — **Stack** Z, A, B
                - **Initial state** q — **Z₀** Z — **Accept by** empty stack

                Because the centre marker \`c\` tells the machine exactly when to stop
                pushing and start matching, this PDA is **deterministic** — contrast the
                un-marked *even palindromes* example, which cannot be.

                Try \`abcba\` and \`aabcbaa\` (accepted) versus \`abca\` (rejected).
            `
        },
        {
            id: "example-anb2n", category: "Examples", glyph: "▶",
            title: "Example: aⁿb²ⁿ",
            summary: "Two b's per a; accept by final state.",
            // Push two A's per a, pop one A per b; a final state f (acceptMode 0).
            def: {
                states: "q, p, f", input: "a, b", stack: "Z, A",
                transitions: "q, a, Z -> q, A A Z\nq, a, A -> q, A A A\nq, e, Z -> f, Z\n"
                    + "q, b, A -> p\np, b, A -> p\np, e, Z -> f, Z",
                initial: "q", initialStack: "Z", accept: "f", acceptMode: 0
            },
            body: `
                \`{ aⁿb²ⁿ | n ≥ 0 }\` — **twice** as many \`b\`s as \`a\`s. Push **two**
                \`A\`s for every \`a\`, then pop one \`A\` for every \`b\`, so the counts
                balance only when there are exactly 2n \`b\`s.

                This example accepts by **final state** rather than empty stack: an
                ε-move slides to the accepting state \`f\` once the bottom marker \`Z\` is
                back on top (all \`A\`s popped). It is the counterpart to the \`aⁿbⁿ\`
                example — compare the two acceptance modes side by side.

                - **States** q, p, f — **Input** a, b — **Stack** Z, A
                - **Initial state** q — **Z₀** Z — **Accept by** final state (F = {f})

                ~~~
                q, a, Z -> q, A A Z
                q, a, A -> q, A A A
                q, e, Z -> f, Z
                q, b, A -> p
                p, b, A -> p
                p, e, Z -> f, Z
                ~~~

                Try \`aabbbb\` (n = 2, accepted) versus \`aabbb\` (rejected).
            `
        },
        {
            id: "example-even-palindrome", category: "Examples", glyph: "▶",
            title: "Example: even palindromes wwᴿ",
            summary: "Unmarked palindrome; genuinely nondeterministic.",
            // No centre marker: ε-moves guess the midpoint, flipping q -> r. Accept by
            // empty stack. This machine is an NPDA that no DPDA can replace.
            def: {
                states: "q, r", input: "a, b", stack: "Z, A, B",
                transitions: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, a, B -> q, A B\n"
                    + "q, b, Z -> q, B Z\nq, b, A -> q, B A\nq, b, B -> q, B B\n"
                    + "q, e, A -> r, A\nq, e, B -> r, B\n"
                    + "r, a, A -> r\nr, b, B -> r\nr, e, Z -> r",
                initial: "q", initialStack: "Z", accept: "", acceptMode: 1
            },
            body: `
                Even-length palindromes \`{ w wᴿ | w ∈ {a,b}* }\` with **no centre
                marker**. Like the \`w c wᴿ\` example the machine pushes the first half
                and matches the second against it — but with nothing marking the middle,
                it must **guess** where the midpoint is. Two ε-moves (\`q, e, A -> r\`
                and \`q, e, B -> r\`) can flip to the matching state \`r\` at any point;
                the word is accepted if *some* guess lands exactly on the centre.

                - **States** q, r — **Input** a, b — **Stack** Z, A, B
                - **Initial state** q — **Z₀** Z — **Accept by** empty stack

                This is a **genuinely nondeterministic** PDA (see *Nondeterminism*):
                unlike finite automata, there is **no** deterministic PDA for this
                language — the midpoint guess cannot be removed. Automated *Run* follows
                one greedy path, so step it by hand to explore the accepting choice.

                Try \`abba\` and \`aabbaa\` (accepted) versus \`aba\` (odd length,
                rejected).
            `
        },
        {
            id: "using-the-tool", category: "Foundations", glyph: "?",
            title: "Using the Visualizer",
            summary: "Build a PDA, load a word, and step it.",
            body: `
                1. In the **Build** form, list the states, input alphabet and stack
                   alphabet, choose the initial state and Z₀, list the accepting states,
                   and pick an acceptance mode.
                2. Write the transition rules, one per line, as
                   \`from, input, pop -> to, push\` (use \`-\` or \`ε\` for an empty input
                   or an empty push). Then press **Build**.
                3. Type an input **word** and either **Step** through the available moves
                   (you choose when more than one applies) or **Run** to animate one path.
                4. Watch the **graph** highlight the current state and firing edge, and the
                   **stack panel** push and pop. The run transport lets you step back and
                   scrub through the path you've taken.

                Invalid or undeclared symbols are underlined in the transition editor;
                hover a line to see the diagnostic.
            `
        }
    ]
}
