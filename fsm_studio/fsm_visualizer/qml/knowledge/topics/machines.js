// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep them verbatim (indentation is part of the markdown).
var topics = [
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
            id: "complete-dfa", category: "DFA & NFA", glyph: "●",
            title: "Total vs partial DFAs (completing with a trap)",
            summary: "Fill in the missing moves with a ∅ dead state.",
            body: `A DFA is **total** when δ is defined for *every* (state, symbol) pair, and
            **partial** when some moves are left out. Partial DFAs are convenient to draw — you
            simply omit the edges that lead nowhere useful — and the Studio runs them fine: a word
            with no move for its next symbol is **stuck** and therefore **rejected**.

            Many constructions and proofs, though, assume a **total** machine (so there is always
            exactly one next state). You make a partial DFA total by **completing** it:

            - add a single non-accepting **dead state ∅** (also called a *trap*),
            - route every **missing** (state, symbol) move to ∅, and
            - let ∅ **self-loop** on every symbol, so once you fall in you never leave.

            Because ∅ never accepts, completing a DFA **does not change its language** — it only
            makes the "reject" outcome explicit as a state you can see.

            ## In the Studio
            When the built machine is a DFA that is **not** already total, the Build tab shows a
            **Complete** button. It previews the completed DFA and narrates, in the **Steps** tab,
            exactly which (state, symbol) moves were sent to ∅; press **Apply** to load it. (The
            **Minimize** step adds the same trap internally when it needs one.)`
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
            (Thompson's construction) ⟶ DFA (subset construction) ⟶ minimized DFA. FSM Studio
            can perform every arrow — see *Regex → NFA*, *the subset construction*, and *DFA
            minimization* — each narrated step by step in the **Steps** tab.`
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
            Build. It runs the **subset construction** and opens the **Steps** tab, where you
            can step through the construction (each subset and its moves) while the NFA stays on
            the canvas. Press **Apply result** to load the equivalent DFA back into the form,
            with subset states named \`{q0|q1}\`; the badge then flips to **DFA**. A DFA can then
            be shrunk to its smallest form with **Minimize** (see *DFA minimization*).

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
];
