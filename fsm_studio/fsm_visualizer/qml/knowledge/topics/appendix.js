// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep them verbatim (indentation is part of the markdown).
// Appendix: concatenated LAST so the "Appendix" category appears at the bottom of
// the topic list. Mathematical & computational preliminaries for the other pages.
var topics = [
        {
            id: "appendix-sets", category: "Appendix", glyph: "●",
            title: "Appendix · Sets, relations & functions",
            summary: "The notation behind Q, δ, and the subset / product constructions.",
            body: `The definitions in this workspace lean on a little set theory. A quick reference.

            ## Sets
            A **set** is an unordered collection of distinct elements; \`x ∈ S\` means *x is in S*.

            - \`∅\` — the empty set; \`|S|\` — the number of elements (**cardinality**).
            - \`A ⊆ B\` — every element of A is in B (**subset**).
            - \`A ∪ B\`, \`A ∩ B\`, \`A \\ B\`, \`A̅\` — union, intersection, difference, complement.

            ## Powerset
            The **powerset** \`P(S)\` is the set of *all subsets* of S, and \`|P(S)| = 2^|S|\`. This is
            exactly why the **subset construction** (NFA → DFA) can need up to 2ⁿ states: each DFA
            state is a *set* of NFA states, i.e. an element of \`P(Q)\`.

            ## Pairs, products, relations
            An **ordered pair** \`(a, b)\` keeps its order; the **Cartesian product**
            \`A × B = { (a,b) | a ∈ A, b ∈ B }\`. A **relation** from A to B is any subset of \`A × B\`.
            The **product construction** behind the closure operations (∪, ∩, ∖, △) runs two machines
            together over \`Q₁ × Q₂\`.

            ## Functions
            A **function** \`f : A → B\` assigns each element of A (the *domain*) exactly one element of
            B (the *codomain*). It is **total** if defined on *all* of A, **partial** otherwise. The
            transition rule is a function:

            - **DFA** — \`δ : Q × Σ → Q\` (a total function: exactly one next state), and
            - **NFA** — \`δ : Q × (Σ ∪ {ε}) → P(Q)\` (maps to a *set* of states).

            A **partial** DFA simply leaves δ undefined for some pairs; **Complete** fills those in
            with a trap state (see *Total vs partial DFAs*).`
        },
        {
            id: "appendix-strings", category: "Appendix", glyph: "●",
            title: "Appendix · Alphabets, strings & languages",
            summary: "Σ, ε, Σ✶, concatenation, and languages as sets of strings.",
            body: `Everything a finite automaton reads or accepts is built from these.

            ## Alphabet and strings
            - **Alphabet** \`Σ\` — a finite, non-empty set of **symbols** (e.g. {a, b} or {0, 1}).
            - **String** (word) — a finite sequence of symbols; \`|w|\` is its **length**.
            - **Empty string** \`ε\` — the unique string of length 0 (\`|ε| = 0\`). It is *not* a symbol
            of Σ; in the Studio you write an ε-move with \`ε\` or \`eps\`.
            - **Concatenation** — \`uv\` is u followed by v; \`ε\` is the identity (\`εw = wε = w\`).

            ## All strings: Σ✶
            - \`Σᵏ\` — strings of length exactly k; \`Σ⁰ = {ε}\`.
            - \`Σ✶\` — **all** finite strings over Σ (including ε); \`Σ⁺ = Σ✶ \\ {ε}\`.
            - A string u is a **prefix** / **suffix** / **substring** of w if w = u·x / w = x·u /
            w = x·u·y for some strings x, y.

            ## Languages
            A **language** over Σ is any subset \`L ⊆ Σ✶\` — a (possibly infinite) *set of strings*.
            Operations on languages:

            - **Union / intersection / difference / complement** (complement is \`Σ✶ \\ L\`),
            - **Concatenation** \`L₁·L₂ = { uv | u ∈ L₁, v ∈ L₂ }\`,
            - **Kleene star** \`L✶\` — zero or more pieces of L joined (always contains ε),
            - **Reversal** \`Lᴿ\` — every string read backwards.

            The **regular languages** are exactly those some finite automaton accepts; they are closed
            under *all* the operations above (see *Closure & regular operations*). When the Studio
            lists sample words it uses **length-lexicographic** order: shorter strings first, ties
            broken alphabetically.`
        },
        {
            id: "appendix-proofs", category: "Appendix", glyph: "●",
            title: "Appendix · Proof techniques",
            summary: "Induction, the pigeonhole principle, and contradiction.",
            body: `The results in this workspace rest on a handful of proof methods — worth recognising
            even if you only *use* the algorithms.

            ## Induction
            To prove a statement for **all** strings (or all states reached), prove it for the base
            case (\`ε\`, or q₀) and then that each step preserves it. **Structural induction** does the
            same over the shape of a regex or an automaton — the basis of why **Thompson's
            construction** is correct piece by piece.

            *Example.* Take the 2-state DFA for *even number of a's*: states **Even** and **Odd**,
            each \`a\` flips between them, each \`b\` stays, and start = accept = **Even**. *Claim:* after
            reading any word *w* the run is in **Even** iff *w* has an even number of a's. **Base** —
            *w* = ε has zero a's and the run is still in Even. **Step** — assuming it holds for *w*, a
            \`b\` changes neither the parity nor the state and an \`a\` flips both, so it still holds for
            *wb* and *wa*. By induction the DFA's language is exactly {even number of a's}.

            ## The pigeonhole principle
            If more than *n* items go into *n* boxes, some box holds two. In a DFA with *n* states, any
            accepted word of length ≥ *n* must **revisit a state** — and the loop between those visits
            can be repeated. That is precisely the **pumping lemma**, the standard tool for proving a
            language is **not** regular (e.g. \`aⁿbⁿ\`).

            *Example.* A 3-state DFA reading \`aaaa\` passes through **5** state-visits (one before each
            symbol and one after the last) but has only **3** states, so by pigeonhole some state
            recurs — say after \`aⁱ\` and \`aʲ\` with i < j. The a-loop in between can be repeated or
            dropped without the DFA noticing, so it treats \`aⁱ\`, \`aʲ\`, \`aʲ⁺⁽ʲ⁻ⁱ⁾\`, … all alike.

            ## Proof by contradiction
            Assume the opposite and derive something impossible. "L is not regular" is almost always
            shown this way: *assume* a DFA exists, then pump a word out of the language.

            *Example.* Suppose \`L = {aⁿbⁿ}\` were regular, recognised by some DFA with *p* states. Feed
            it \`aᵖbᵖ ∈ L\`. Reading the first *p* a's visits *p + 1* states, so (pigeonhole) an a-loop
            repeats; pump it once more to get \`aᵖ⁺ᵏbᵖ\` with k > 0. The DFA must still accept — yet that
            word has more a's than b's, so it is **not** in L. Contradiction, so \`{aⁿbⁿ}\` is not
            regular. (It *is* context-free — see the sibling **PDA Studio**.)

            ## Constructive proofs
            Many theorems here are proved by giving an algorithm whose output is the witness — Regex →
            NFA, the subset construction, the product machine, L✶ learning. The Studio's **Steps** tab
            replays these constructions, so the proof *is* the animation.

            *Example.* To prove regular languages are **closed under union**: given DFAs A and B, build
            the **product** DFA whose states are pairs \`(p, q)\` running both machines in lockstep and
            accepting when *either* component accepts. It recognises \`L(A) ∪ L(B)\` by construction — no
            separate existence argument is needed. The **Compare** tab builds exactly this machine for
            \`∪\`, \`∩\` and \`∖\`.`
        },
        {
            id: "appendix-complexity", category: "Appendix", glyph: "●",
            title: "Appendix · A little computation & complexity",
            summary: "Why DFA runs are O(n), construction costs, and what's decidable.",
            body: `How *expensive* are automata to run and to transform?

            ## Running a machine
            **Big-O** notation describes growth ignoring constants. Deciding whether a **DFA** accepts a
            word of length *n* is **O(n)** — one table lookup per symbol, no backtracking. Simulating an
            **NFA** by tracking the current *set* of states is **O(n · |Q|)** without ever building the
            DFA.

            ## Cost of the constructions
            - **Subset construction** (NFA → DFA) can be **exponential**: up to \`2^|Q|\` states in the
            worst case — determinism can cost space. Most real machines stay small.
            - **Minimisation** (partition refinement) runs in polynomial time and yields the **unique**
            minimal DFA (Myhill–Nerode), a canonical form that makes **equivalence** easy to decide.

            ## What's decidable
            For finite automata, the natural questions are all **decidable** — the Studio answers them
            in the **Analysis** and **Compare** tabs:

            - **Membership** — does M accept w?
            - **Emptiness / finiteness** — is L(M) empty? finite?
            - **Universality** — does M accept *everything* (Σ✶)?
            - **Equivalence** — do two machines accept the same language?

            This decidability is special to the lower rungs of the hierarchy. For **Turing machines**
            (TM Studio) many of these same questions become **undecidable** — the price of unbounded
            memory. Finite automata trade expressive power for the guarantee that everything about them
            can be computed.`
        },
];
