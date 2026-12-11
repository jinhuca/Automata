// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep them verbatim (indentation is part of the markdown).
var topics = [
        {
            id: "thompson", category: "Conversions", glyph: "●",
            title: "Regex → NFA: Thompson's construction",
            summary: "Build an ε-NFA from a regular expression, piece by piece.",
            body: `**Thompson's construction** turns any regular expression into an **ε-NFA**
            that accepts the same language. It is *syntax-directed*: each part of the regex
            becomes a small NFA with exactly **one start** and **one accept** state, and the
            parts are wired together with **ε-moves** following the operators.

            ## The building blocks
            - **Symbol \`a\`** — \`start —a→ accept\`.
            - **ε** — \`start —ε→ accept\` (matches the empty string).
            - **Concatenation \`RS\`** — an ε-move links R's accept to S's start.
            - **Union \`R|S\`** — a new start ε-branches into both; both ε-join a new accept.
            - **Star \`R*\`** — ε-moves let you **skip** R entirely and **loop** back for more.
            - **\`R+\`** (one or more) and **\`R?\`** (optional) are small variations of the same
            idea.

            The result is almost always nondeterministic (lots of ε-moves), but that is fine —
            run it directly, or send it through the **subset construction** to get a DFA and
            then **Minimize** it.

            ## In the Studio
            The Build tab has a **Regular expression** field: type a regex over
            single-character symbols — operators \`| * + ? ( )\` and \`ε\` — and press **→ NFA**.
            The studio builds the ε-NFA into the form and opens the **Steps** tab, where you can
            step through the construction and watch each sub-expression light up on the canvas.
            Try \`(a|b)*abb\`, \`a*b*\`, or \`a(b|c)*\`.`
        },
        {
            id: "remove-epsilon", category: "Conversions", glyph: "●",
            title: "ε-NFA → NFA: removing ε-moves",
            summary: "Fold the ε-transitions away without changing the language.",
            body: `An **ε-NFA** (for example the output of Thompson's construction) can be turned
            into an ordinary **NFA with no ε-moves** that accepts exactly the same language. This
            is the natural step between **Regex → ε-NFA** and the **subset construction**.

            ## The ε-closure
            The **ε-closure** of a state \`q\` is \`q\` itself plus every state reachable from it by
            ε-moves alone. Intuitively, sitting in \`q\` the machine could *silently* already be in
            any state of its ε-closure.

            ## The construction
            Keeping the **same states** and the **same start state**, replace the transition
            relation:
            - **Moves.** For a state \`q\` and symbol \`a\`, the new move set \`δ'(q, a)\` is the
            **ε-closure of everywhere** the ε-closure of \`q\` can go on \`a\` — i.e. ε-close, take
            the \`a\`-moves, then ε-close again.
            - **Accepting.** \`q\` becomes accepting iff its ε-closure contains an original
            accepting state (so the empty string is still handled correctly at the start).
            - **Drop** every ε-transition.

            Some states may become **unreachable** afterwards; they're kept so the step is visible
            (run the **subset construction** + **Minimize** to prune and canonicalise).

            ## In the Studio
            When the machine has ε-moves, the Build tab shows a **Remove ε** button. It previews
            the ε-free NFA and opens the **Steps** tab, which narrates each state's ε-closure and
            the moves it produces; press **Apply** to load the result into the form.`
        },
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

            In the Studio, **Convert to DFA** records this construction in the **Steps** tab —
            step through it to see each subset and its moves before pressing **Apply result**.

            ## State blow-up
            An NFA with *n* states can yield a DFA with up to **2ⁿ** states, though most
            practical conversions stay small. A follow-up **minimization** pass then merges
            equivalent states into the unique smallest DFA.`
        },
        {
            id: "minimize", category: "Conversions", glyph: "●",
            title: "DFA minimization",
            summary: "Merge indistinguishable states into the unique smallest DFA.",
            body: `Every regular language has a **unique smallest DFA** — one with as few states
            as possible — and any DFA for that language can be reduced to it. Two states are
            **equivalent** when no input word, read from one versus the other, ever disagrees
            on acceptance; equivalent states can be merged without changing the language.

            ## Partition refinement
            FSM Studio minimizes by **Moore partition refinement**:

            1. **Drop unreachable states** — states no input can reach cannot affect the
            language.
            2. **Start** with two groups: the **accepting** states F and the rest. (Two states
            that disagree on acceptance can never be equivalent.)
            3. **Refine**: split any group whose members, on some symbol, move into *different*
            groups. Repeat until no group splits.
            4. Each remaining group becomes **one state** of the minimal DFA.

            This is the constructive side of the **Myhill–Nerode theorem**, which guarantees the
            result is unique up to renaming.

            ## In the Studio
            When a built machine is a DFA that isn't already minimal, a **Minimize** button
            appears next to the **DFA** badge (a DFA that is already smallest shows a quiet
            *minimal* chip instead). Press it to open the **Steps** tab and watch the refinement
            round by round: each step narrates the split and lights up the current equivalence
            classes on the canvas. The machine on the canvas is left untouched — press **Apply
            result** to load the minimized DFA into the form, or **Dismiss** to keep exploring.

            A **partial** DFA (one with missing moves) stays partial: the dead *trap* state used
            internally to complete it is removed again from the result.

            To *see which states merge and why* before (or instead of) minimizing, use the
            **Distinguish** button — the distinguishability table (see *Distinguishability
            (Myhill–Nerode)*).`
        },
        {
            id: "nerode", category: "Conversions", glyph: "●",
            title: "Distinguishability (Myhill–Nerode)",
            summary: "The table-filling algorithm behind minimization.",
            body: `Minimization merges **indistinguishable** states — but which pairs are those,
            and *why*? The **table-filling** algorithm answers that directly, and it is the
            mechanism behind the **Myhill–Nerode theorem**. Two states are **distinguishable**
            if some input word, read from one versus the other, disagrees on acceptance.

            ## Filling the table
            Make a table of every **pair** of states and mark the distinguishable ones:

            1. **Base case** — mark a pair when exactly one of the two is **accepting** (the
            empty word already separates them).
            2. **Rounds** — mark a still-open pair \`{p, q}\` when, for some symbol \`x\`, the pair
            \`{δ(p, x), δ(q, x)}\` is **already marked**: if \`x\` leads to a distinguishable pair,
            then \`p\` and \`q\` are distinguishable too.
            3. **Repeat** until a full pass marks nothing new.

            Every pair left **unmarked** is indistinguishable — no input ever tells those two
            states apart — so those states form one **equivalence class**. Those classes are
            exactly the states the minimal DFA has.

            ## In the Studio
            For a built **DFA**, press **Distinguish** (next to the DFA badge) to open the
            **Steps** tab. Scrub the steps to watch the table fill: ✗ marks a distinguishable
            pair, · a still-open one, and the canvas tints by the equivalence classes as they
            **refine** round by round. Unlike **Minimize**, this changes nothing — it is the
            explanation; Minimize is the merge. A **partial** DFA is completed with a trap state
            internally (kept out of the reported classes), and for machines with many states the
            table is omitted while the classes are still computed.`
        },
        {
            id: "state-elim", category: "Conversions", glyph: "●",
            title: "FSM → regex: state elimination",
            summary: "Rip out states one at a time to read off a regular expression.",
            body: `The reverse of Thompson's construction: **every** finite automaton has an
            equivalent **regular expression**, found by **state elimination**.

            ## The method
            First put the machine in **GNFA** form — add a new single **start** (an ε-move into
            the old initial) and a new single **accept** (ε-moves from every old accepting
            state), and label each edge with a *regular expression* instead of a symbol.

            Then **rip out** the original states one at a time. When state *q* is removed, every
            path that went *i → q → j* must be preserved by updating the direct edge:

            ~~~
            R(i, j)  ⟵  R(i, j)  |  R(i, q) · R(q, q)* · R(q, j)
            ~~~

            (the \`R(q, q)*\` accounts for a self-loop on *q*). When only the new start and accept
            remain, the single edge between them **is** the regular expression.

            Different elimination orders give different-looking — but equivalent — expressions.

            ## In the Studio
            Press **To regex** (next to the badge) on any built machine. The result is written
            into the **Regular expression** field, where you can copy it or press **→ NFA** to
            round-trip it back. The **Steps** tab narrates each elimination and highlights the
            state being removed on the canvas. This completes the loop with *Regex → NFA*, the
            *subset construction*, and *minimization*.`
        },
        {
            id: "grammar", category: "Conversions", glyph: "●",
            title: "Right-linear grammars ⇄ FSM",
            summary: "The third face of a regular language: a grammar that generates it.",
            body: `A language is **regular** exactly when it is generated by a **right-linear
            grammar** — so automata, regular expressions, and right-linear grammars are three
            notations for the *same* class of languages. FSM Studio converts both ways.

            ## Right-linear grammars
            Productions have a nonterminal on the left and, on the right, a run of **terminals**
            optionally followed by a single **nonterminal that must come last**:

            ~~~
            S → a S | b A | ε
            A → b A | a S
            ~~~

            - \`A → x B\`  — read **x**, then continue from **B**
            - \`A → x\`    — read **x** and finish (accept)
            - \`A → B\`    — a *unit production*: continue from **B** with no input
            - \`A → ε\`    — **A** may finish here (accepting)

            A token is a **nonterminal** iff it appears on some left-hand side; everything else
            on the right is a **terminal**. The **start symbol** is the first production's left
            side. (A nonterminal *before* the end of a rule would be *left-linear* — rejected.)

            ## The correspondence
            Each **nonterminal is a state** and each **state is a nonterminal**:

            | automaton | grammar |
            |---|---|
            | transition *p —a→ q* | \`P → a Q\` |
            | ε-move *p —ε→ q* | unit production \`P → Q\` |
            | *p* is accepting | \`P → ε\` |
            | initial state | start symbol |

            Reading a word in the machine is exactly a **leftmost derivation** in the grammar:
            the single nonterminal you are "holding" is the state you are in.

            ## In the Studio
            The Build tab has a **Right-linear grammar** box. Type a grammar and press **→ NFA**
            to build the machine (then Convert / Minimize it like any other). Press **FSM →** to
            derive a grammar from the current machine into the box — ready to copy or round-trip
            back with **→ NFA**. The **Steps** tab narrates the nonterminal↔state mapping and
            highlights each production's edges. Pairs naturally with *Regex → NFA* and
            *FSM → regex*.`
        },
        {
            id: "lstar", category: "Conversions", glyph: "●",
            title: "Learning a DFA (Angluin's L✶)",
            summary: "Discover the minimal DFA by asking questions, not by inspecting it.",
            body: `**L✶** (Dana Angluin, 1987) is a famous *active learning* algorithm: it infers
            the **minimal DFA** for an unknown language by asking a **teacher** two kinds of
            question — no peeking at the machine itself.

            ## The Minimally Adequate Teacher
            - **Membership query** — *is this word in the language?* FSM Studio answers by
              simulating the current machine.
            - **Equivalence query** — *is my hypothesis correct?* Answered by the equivalence
              check (*Comparing two machines*); when it's wrong the teacher returns a **shortest
              counterexample**.

            ## The observation table
            The learner keeps a table whose rows are **access strings** *S* (and their one-symbol
            extensions *S·Σ*) and whose columns are **experiments** *E*; each cell is a membership
            answer. Two rows with the same pattern look like the *same state*. The table must be:

            - **closed** — every extension row *S·Σ* equals some row in *S* (else promote it to a
              new state), and
            - **consistent** — rows that look equal still agree after reading any symbol (else add
              an experiment that tells them apart).

            When closed and consistent, the **distinct rows are the states** of a hypothesis DFA.
            Each counterexample from an equivalence query adds rows until the hypothesis is exactly
            right. Because equal rows are exactly the Nerode classes, the result is the **unique
            minimal DFA** — L✶ *rediscovers* what *Distinguishability* and *minimization* compute
            directly, but from outside.

            ## In the Studio
            Press **Learn (L✶)** on any built machine. The **Steps** tab shows each observation
            table (with its *S* / *S·Σ* blocks), the closed/consistent fixes, every intermediate
            hypothesis and its counterexample, and finally the learned DFA with the **membership
            and equivalence query counts**. It's a *preview* — press **Apply result** to put the
            learned minimal DFA on the canvas.`
        },
        {
            id: "regex-equivalence", category: "Conversions", glyph: "●",
            title: "Are two regexes equivalent?",
            summary: "Different-looking regexes can denote the same language.",
            body: `Two regular expressions are **equivalent** when they match **exactly the same
            set of strings** — even if they look completely different. For instance \`(a|b)*\` and
            \`(a*b*)*\` both denote *all* strings over {a, b}, and \`a(ba)*\` equals \`(ab)*a\`.

            You can't tell this by staring at the syntax, but you can **decide** it mechanically:
            turn each regex into an automaton (Thompson's construction) and check whether the two
            automata accept the same language — the same equivalence test used for machines, which
            either confirms equality or returns a **shortest distinguishing word** that one matches
            and the other does not.

            ## In the Studio
            Under the **Regular expression** field on the Build tab there's a **≟** row: type a
            second regex and press **Compare**. The Studio reports **✓ equivalent**, or **✗ not
            equivalent** with the shortest word that tells them apart and which side matches it —
            a concrete witness you can paste into either regex's **→ NFA** build to see why.`
        },
];
