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
        "ex-conv-third-last": "third_last_is_a.json",
        "ex-min-ends-a": "redundant_ends_with_a.json"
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
            The **canvas** (2D or 3D) draws the machine and updates live as you edit — the initial
            state carries an incoming stub arrow, an accepting state a smaller **inner ring**, and
            several symbols on the same \`from → to\` edge share **one arrow** labelled \`a, b\`
            (hover it, or the Steps pane, for the full list). Build the
            input **word** — type it in Build ▸ **Run**, or click symbols in the **Log ▸
            Steps** pane to append them — then use the on-canvas transport (restart · step
            back · play/pause · step forward) to trace it. The run bar shows the **current
            step**, the **active state(s)** and an **accept dot** (green = accepting, red =
            not); the per-step **Run Trace** and the **Activity** log live in the **Log** tab.
            Above the run bar an **input tape** lays the whole word out as cells with a **read
            head** (▾) on the symbol about to be consumed: cells to its left are already read,
            cells to its right are pending, and a trailing **⊣** end-marker lights green/red once
            the last symbol is read. Click any cell to **scrub** straight to that position.
            The **Style** tab holds the appearance controls (2D/3D, lock, zoom, fit, re-layout,
            grid/actions/legend, colours, sizes, edge and token style). It runs both DFAs and
            NFAs (several states can be lit at once).

            ## Build from a regex, transform, and the Steps tab
            The Build tab's **Regular expression** field turns a regex into an ε-NFA by
            **Thompson's construction** (press **→ NFA**). Once a machine is built, two more
            **teaching transforms** sit next to the DFA/NFA badge: **Convert to DFA** (subset
            construction, for an NFA) and **Minimize** (for a DFA that isn't already smallest).
            Each of these opens the **Steps** tab, which narrates the algorithm one step at a
            time and tints the canvas by equivalence class as you scrub. Convert and Minimize
            are a **preview** — the machine on the canvas is left alone until you press **Apply
            result** (or **Dismiss** to keep it). **To regex** goes the other way, writing an
            equivalent regular expression (by state elimination) into the Regex field.
            **Distinguish** (for a DFA) narrates the Myhill–Nerode distinguishability table —
            which states merge and why — without changing the machine.

            The **Analysis** tab reports properties of the whole language — empty / finite /
            universal, DFA totality and minimality, the shortest accepted and rejected words, and
            a **language explorer** that samples the words in and not in the language, plus a
            **pumping lemma** demonstration (see *Language properties* and *The pumping lemma*). The **Test** tab batch-checks a list of words
            against what you expect (see *Testing a machine with words*). The **Compare** tab
            checks whether this window's machine accepts the **same language** as another open
            document's machine (showing a distinguishing word when they differ), and builds
            **closure and regular operations** — complement, union, intersection, difference,
            reverse, Kleene star and concatenation — as new machines in their own windows (see
            *Comparing two machines* and *Closure & regular operations*). The **Practice** tab sets you auto-graded exercises: build a machine
            for a described language and get an exact pass / fail with a counterexample (see
            *Practice mode*). The **Transduce** tab turns the machine into a Moore or Mealy
            **transducer** that emits output as it runs, and converts between the two (see
            *Transducers: Moore & Mealy*).

            ## Documents
            The title bar holds the document actions: **New**, **Open**, **Close** (close the
            current file and return this window to a blank document), **Save**, **Save
            As**, **Clear**, **Export** (C++ as \`std::string\` or a generated \`enum class\`,
            DOT, **JFLAP \`.jff\`**, **TikZ (LaTeX)**, a **PDF handout**, PNG, SVG) and
            **Import** (C++ / DOT / JFLAP). JFLAP is the de-facto academic tool, so \`.jff\`
            import/export lets you move machines between FSM Studio and coursework or existing
            JFLAP material. The **TikZ** export emits a standalone \`tikzpicture\` (the tikz
            \`automata\` library) that drops straight into a LaTeX paper or problem set — states
            are placed with absolute coordinates, parallel edges merge into one label, and ε is
            typeset as \`\\varepsilon\`. The **PDF handout** prints the diagram together with the
            formal definition (Σ, states, δ, initial/accepting) and a short language-property
            summary — ready to hand out.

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
        {
            id: "language-properties", category: "Overview", glyph: "●",
            title: "Language properties (the Analysis tab)",
            summary: "Empty, finite, universal — and shortest witness words.",
            body: `Beyond running individual words, you can ask questions about the **whole
            language** a machine accepts. FSM Studio answers them on the **Analysis** tab,
            which appears once a machine is built and reports:

            - **Empty** — is *any* word accepted? The language is empty when no accepting state
            is reachable from the start.
            - **Size** — **finite** or **infinite**. A language is infinite exactly when the
            machine has a *useful* loop: a cycle on some path that runs from the start to an
            accepting state (this is the pumping lemma in action).
            - **Accepts everything (Σ\\*)** — is *every* word accepted? (Computed by searching the
            determinised machine for a rejecting state; very large machines report *unknown*.)
            - **Total** and **Minimal** (for a DFA) — whether every move is defined, and whether
            it is already the unique smallest DFA.

            ## Witness words
            The report also gives two **shortest witnesses**:

            - the shortest word the machine **accepts**, and
            - the shortest word it **rejects**.

            These are the quickest way to sanity-check a design: if "shortest accepted" isn't
            what you expected, the machine is wrong. A shortest word is found by a breadth-first
            search over the machine (ε-moves cost nothing), so **ε** (the empty word) can be the
            answer.

            ## Language explorer
            Below the witnesses, the **language explorer** lists a *sample* of the language — the
            first words **in** L and the first words **not in** L, shortest first (and
            alphabetically within a length). It is built by walking the tree of all inputs under the
            subset construction, classifying each word by whether the machine accepts it; dead
            branches (no live state left) are noted once and not expanded, and the walk is bounded
            by a maximum length. You set the **reach** — the maximum word **length** to walk to and
            how many words to list per group — so you can scan just the short words or push out to
            longer ones. A **+ more…** tag means the list was capped — if the accepted list
            has no such tag, you are seeing the machine's **entire** (finite) language. **Click any
            word** to load it into the run transport and watch it trace on the canvas.`
        },
        {
            id: "pumping-lemma", category: "Overview", glyph: "●",
            title: "The pumping lemma",
            summary: "Every long accepted word has a loop you can pump.",
            body: `The **pumping lemma** is the classic tool for reasoning about regular languages.
            It says: if a language L is regular, there is a **pumping length p** such that **every**
            word w ∈ L with |w| ≥ p can be split into three parts

            > w = x y z,  with |x y| ≤ p,  |y| ≥ 1,  and  x yⁱ z ∈ L for every i ≥ 0.

            ## Why it is true
            A DFA for L has some number of states; take **p** to be that count. Running an accepted
            word of length ≥ p visits more than p states, so by the **pigeonhole principle** some
            state **repeats**. The piece of the word between the two visits is a **loop** — that is
            **y**. Going around the loop zero, one, or many times traces other accepted runs, so
            removing y (i = 0) or repeating it (i = 2, 3, …) always lands on an accepting state too.

            ## Using it to prove a language is *not* regular
            The lemma is most famous as a way to show a language is **not** regular, by contradiction.
            Assume it is regular with some p; pick a specific word w ∈ L of length ≥ p; then **no
            matter how** the adversary splits it as x y z (within the rules), find an i for which
            x yⁱ z ∉ L. That contradiction means no DFA exists. The textbook example is
            **{ aⁿbⁿ : n ≥ 0 }**: pumping the y (which must sit inside the a's when |xy| ≤ p) changes
            the number of a's but not the b's, leaving the language.

            ## In the Studio
            Every machine here recognises a **regular** language, so the lemma always **holds** — the
            **Analysis** tab shows it in action. It picks p = the determinised machine's state count,
            finds a loop on an accepting run, and reads off a decomposition **x·y·z** with **y**
            highlighted. The pumped words **x yⁱ z** are listed (all accepted), and you can pump to any
            **i** and load the result into the run transport to watch it trace. For an **empty** or
            **finite** language there is no word of length ≥ p, so nothing is pumped — the tool says
            so, which is itself the lemma's escape clause.`
        },
        {
            id: "batch-testing", category: "Overview", glyph: "●",
            title: "Testing a machine with words",
            summary: "Check many words at once against what you expect.",
            body: `Tracing one word at a time with the transport is great for *watching* a run, but
            when you want to confirm a design accepts and rejects the **right** words, use the
            **Test** tab (it appears once a machine is built).

            Type **one word per line**, with the symbols separated by spaces. Optionally say
            what you expect:

            - \`+ a a b\` — this word **should be accepted**.
            - \`- a b a\` — this word **should be rejected**.
            - \`b b a\` — no expectation; just report whether it is accepted.

            A blank word (a line with just \`+\` or \`-\`) tests the empty word **ε**. Press
            **Run**: each line gets a ✓ or ✗, the actual accept/reject result, and the header
            summarises how many expectations **passed** or **failed**. It is the fastest way to
            check a machine against a specification — and your list of test words is remembered
            between sessions.`
        },
        {
            id: "equivalence", category: "Overview", glyph: "●",
            title: "Comparing two machines (the Compare tab)",
            summary: "Do two machines accept the same language?",
            body: `Two machines are **equivalent** when they accept **exactly the same words** —
            no matter how differently they are drawn, how many states they have, or whether one
            is a DFA and the other an NFA. FSM Studio can decide this for you on the **Compare**
            tab (it appears once a machine is built).

            Open your two machines in **two windows** (use **File ▸ New**, or load a second
            example), and build a machine in each. In the window you want to compare *from*, go
            to **Compare**, pick the other document from the list, and press **Check
            equivalence**.

            ## What you get back
            - **Equivalent** ✓ — the two languages are identical.
            - **Not equivalent** ✗ — together with a **distinguishing word**: the *shortest*
            word that one machine accepts and the other rejects, and which side accepts it. That
            word is a concrete witness you can paste into either machine's transport to see the
            disagreement for yourself.

            ## How it works
            The check explores the two machines **in lockstep**, one shared input symbol at a
            time, over the **union of their alphabets** (so machines on different alphabets still
            compare sensibly). Each machine is followed through its subset construction, so
            NFAs and ε-NFAs are handled with no separate determinise step. The first pair of
            states that disagree on acceptance yields the shortest distinguishing word (a
            breadth-first search finds it); if none is ever found, the languages are equal. Very
            large machines can exceed the search cap and report *could not decide*.

            ## Seeing it: the product automaton
            That lockstep search *is* a machine, and you can build it. **Build product A △ B**
            (on the Compare tab) constructs the **symmetric-difference product**: a DFA whose
            states are **pairs** \`a·b\` — "A is in \`a\` and B is in \`b\`" — and which **accepts a
            word exactly when one machine accepts it and the other rejects it**. So its language is
            \`L(A) △ L(B)\`, and:

            > **A and B are equivalent ⟺ the product has no reachable accepting state.**

            The product opens in its own window with a **Steps** narration: the construction rule,
            the reachable pairs (marking the ones where the machines disagree), and the verdict.
            When the machines differ, the shortest **distinguishing path** from the start pair to a
            disagreeing pair is highlighted on the canvas — the same distinguishing word the quick
            check reports, now shown as a route through the product. This is the standard
            product-construction proof that language equivalence of finite automata is decidable:
            emptiness of \`A △ B\`.

            ## Containment: is one language inside the other?
            Sometimes you don't want equality — you want to know whether **every word of A is
            also a word of B** (written **A ⊆ B**). Under **Language containment**, press
            **Is (this) ⊆ (selected)?** (or the reverse) to build the **product A ∖ B**: the same
            lockstep pairs \`a·b\`, but now a pair **accepts when A accepts and B does *not***. So
            its language is \`L(A) ∖ L(B)\`, and:

            > **A ⊆ B ⟺ the product A ∖ B has no reachable accepting state.**

            Any accepted word is a **counterexample** — a word A accepts that B rejects — and the
            Steps narration highlights the shortest one's path. Containment is **one-directional**:
            checking both \`A ⊆ B\` and \`B ⊆ A\` and finding both hold is exactly equivalence
            (\`A △ B = (A ∖ B) ∪ (B ∖ A)\`). It's the natural question when you've *simplified* or
            *restricted* a machine and want to confirm you didn't add or lose any words.`
        },
        {
            id: "closure-ops", category: "Overview", glyph: "●",
            title: "Closure & regular operations (∪ ∩ ¬ ∖ · ✶ ᴿ)",
            summary: "Build a new language: complement, union, reverse, star, concat.",
            body: `Regular languages are **closed** under the boolean operations: combine regular
            languages with union, intersection, complement or difference and the result is still
            regular — so a finite automaton can always recognise it. FSM Studio builds that
            automaton for you on the **Compare** tab (it appears once a machine is built). Each
            result opens in **its own new window**, so the inputs stay as they are.

            ## Complement — ¬A
            **Complement ¬** turns the current machine into one that accepts exactly the words it
            used to **reject**: Σ\\* ∖ L(A). The machine is first **determinised and completed**
            (every missing move goes to a trap state), then every accepting state is made
            non-accepting and vice-versa — the trap becomes accepting, since a word that used to
            get stuck is now accepted.

            ## Union, intersection, difference — the product construction
            Pick a second open document above, then press **Union ∪**, **Intersection ∩** or
            **Difference ∖**. All three are built by the **product construction**: run both
            machines **at the same time** on the same input and track the pair of states they
            are in. A pair \`sA·sB\` is accepting when…

            - **Union** — *either* machine accepts (A **or** B),
            - **Intersection** — *both* accept (A **and** B),
            - **Difference** — A accepts **and** B does not (A ∖ B).

            Both inputs are determinised over the **union of their alphabets** first, so machines
            on different alphabets combine correctly. The result is a DFA whose states are the
            reachable \`sA·sB\` pairs; run **Minimize** on it if you want the smallest equivalent
            machine.

            ## Reverse, star, concatenation — the ε-NFA constructions
            Regular languages are also closed under the **regular operations**, and these are built
            differently — not by a product but by **adding ε-moves**, so the result is an **ε-NFA**
            (convert or minimize it afterwards for a DFA).

            - **Reverse ᴿ** — accepts the reverse of every word A accepts. Every edge is **flipped**,
            A's old start becomes the only accepting state, and a fresh start ε-branches to each of
            A's old accepting states.
            - **Star \\\*** — L(A)\\*. A fresh **accepting** start state (so **ε** is accepted) ε-moves
            into A's start, and every accepting state of A ε-moves back to it, letting accepted words
            **repeat** any number of times.
            - **Concatenation ·** — L(A)·L(B) = { uv : u ∈ L(A), v ∈ L(B) }. A's and B's states are
            kept disjoint, each accepting state of A ε-moves to B's start, and B's accepting states
            become the result's. Pick the second machine above, then **Concatenate**.

            Together with union and star, concatenation is one of the three operations a **regular
            expression** is built from — so these constructions are exactly how a regex compiles to
            an automaton (see *Regex → NFA*).

            ## Why it is useful
            This is how you **compose specifications**: "ends with \`a\` **and** has even length",
            "a valid identifier **but not** a reserved word". Build each condition as its own
            machine, then intersect or subtract. (Equivalence, next door, is really "is the
            **symmetric difference** empty?" — the same idea.)`
        },
        {
            id: "practice", category: "Overview", glyph: "●",
            title: "Practice mode (auto-graded exercises)",
            summary: "Build a machine for a target language; get graded instantly.",
            body: `The **Practice** tab turns the Studio into a trainer. Each exercise describes a
            **target language** in words (e.g. "accepts every word with an even number of
            \`a\`s"); your job is to **build a machine** that recognises exactly that language.

            ## The loop
            1. Pick an exercise and read the task. Press **Start fresh** to set its alphabet Σ and
            clear the canvas, then design your machine on the **Build** tab (a DFA or an NFA —
            either is fine).
            2. Back on **Practice**, press **Check my machine**.
            3. You get an instant verdict:
            - **Correct ✓** — your machine accepts *exactly* the target language.
            - **Not yet ✗** — with the **shortest word you get wrong**, and *which way*: either
            your machine **accepts too much** (it takes a word the target rejects) or it is
            **missing words** (the target takes a word yours rejects).

            ## How grading works
            Each exercise ships a **reference** for its language (written as a regular
            expression). Checking compiles that reference to a machine and asks whether it is
            **language-equivalent** to yours — the very same check as the **Compare** tab. So the
            grade is *exact*: not a sample of test words but a proof-level yes/no, and the
            counterexample is a genuine shortest distinguishing word.

            ## Hints and solutions
            Each exercise has **hints** you can reveal one at a time, and a **reference
            solution** (a regular expression) you can show when you're stuck — paste it into the
            **Regex** field and press **→ NFA** to see one machine that solves it, then compare
            it with your own.

            ## Tracking progress
            Solved exercises are remembered across sessions and marked **✓**. The **Progress** panel
            shows how many you've solved **per tier** (easy / medium / hard) and overall, plus your
            current **streak** of consecutive correct checks, your **best** streak, and total
            **attempts**. A missed check resets the current streak; **Reset** clears everything to
            start over.`
        },
        {
            id: "transducers", category: "Overview", glyph: "●",
            title: "Transducers: Moore & Mealy",
            summary: "Machines that emit output as they read input.",
            body: `So far every machine has been an **acceptor** — it answers *yes* or *no*. A
            **transducer** instead **emits output** as it runs, turning an input word into an
            output word. There are two classic kinds, and FSM Studio runs both on the **Transduce**
            tab (it uses the machine on the canvas for the state/transition structure; you supply
            the outputs).

            ## Moore — output per state
            A **Moore** machine attaches an output symbol to each **state**; it emits that symbol
            whenever it is in the state. Reading a word of length n produces **n + 1** output
            symbols: the start state's output, then one for each state entered. The output depends
            only on *where you are*, not on *how you got there*.

            ## Mealy — output per transition
            A **Mealy** machine attaches an output to each **transition**; it emits that symbol as
            it takes the step. Reading a word of length n produces **n** output symbols. The
            output depends on *the current state and the input symbol* together, so a Mealy
            machine can often say the same thing with fewer states.

            ## Converting between them
            The two are equally expressive, and the tab converts either way:
            - **Moore → Mealy** keeps the same states: a transition is labelled with the output of
            the state it leads into. (The start state's lone output is dropped.)
            - **Mealy → Moore** may **split** states: a state is duplicated once per distinct
            output on edges entering it, and that output becomes the copy's state output. The new
            machine opens in its own window.

            Lined up, the outputs agree: the Moore output is exactly **λ** (from the start state)
            followed by the Mealy output.

            ## Minimizing a transducer
            Just like a DFA, a transducer has a **unique smallest** form: merge any states that
            emit the same output for every possible continuation. It is the same partition
            refinement that minimizes a DFA, with one change — the **initial split groups states
            by their output** (a Moore state's output symbol; a Mealy state's output on every
            symbol) instead of by acceptance. States then stay together only while, for every
            input symbol, they move into the same group. Unreachable states are dropped first.

            The result emits exactly the same output on every input as the original, with no two
            states left mergeable. **Minimize** on the Transduce tab performs the merge and opens
            the smaller machine in its own window; the Steps tab narrates each refinement round and
            tints the canvas by equivalence class.

            ## Are two transducers equal?
            Two transducers are **equivalent** when they emit the **same output on every input word**
            (and get stuck on exactly the same inputs). Because both are deterministic, you can decide
            this by walking the **product** of the two machines from their start states: at each pair
            of states, check that they agree on the output for each symbol (Mealy) or on the output of
            the states they move to (Moore), then follow both moves together. If every reachable pair
            agrees, they are equal; the first disagreement gives a **shortest input word** on which
            the outputs differ.

            A move defined in one machine but not the other counts as a difference — one keeps
            emitting while the other is stuck. On the Transduce tab, **Check output equivalence**
            compares this transducer against another open document's (read as the same kind) and, when
            they differ, shows that shortest input together with the output each machine emits on it.
            The **Steps** tab narrates the product walk — each pair, the input, what each machine
            emits, and whether they agree. A transducer is always equal to its own **conversion** and
            its **minimization** — a quick way to see the check in action.

            ## Composing transducers (cascade)
            Transducers **compose**: run one on the input, then feed the symbols it emits straight
            into another. If the first maps **A → B** and the second maps **B → C**, the cascade is a
            single machine mapping **A → C** — written **second ∘ first** (apply *first* first). The
            composed machine is built by a product over state pairs **(f, s)**: from (f, s) on input
            *a*, the first machine emits *b* and moves to *f′*, then the second consumes *b* (emitting
            *c*, moving to *s′*), giving the composed step **(f, s) —a/c→ (f′, s′)**. A λ (empty)
            output feeds the second machine nothing, so it stays put; if the second has no move for
            what the first emits, the cascade is stuck there.

            On the Transduce tab, **Compose (cascade)** pairs this transducer with the selected
            document — **this ▸ other** runs this one first, **other ▸ this** the other — and opens
            the resulting Mealy machine in a new window. (Both sides are read as Mealy; a Moore
            machine is converted first.) Cascading a map with its inverse, for instance, yields the
            identity. The **Steps** tab lists every transition of the composed machine as it is built.

            ## In the Studio
            On **Transduce**, pick Moore or Mealy, press **Fill from machine** to list every
            state (or transition), type an output after each \`:\`, then **Run** a word to see the
            emitted string and a step-by-step trace. Tick **Show on canvas** to label the diagram
            with the outputs (a state reads \`q / out\` for Moore; an edge reads \`symbol / out\`
            for Mealy). The outputs, the chosen kind and the overlay toggle are **saved with the
            document**, so they come back when you reopen it. **Convert** switches Moore↔Mealy,
            **Minimize** merges output-equivalent states, **Check output equivalence** compares two
            transducers, and **Compose** cascades them (each opening its result in a new window).

            With **Show on canvas** on, the run transport also grows an **⇒ emission** readout:
            as you play, step or scrub the word, it shows the output produced for the prefix
            consumed **so far** — the Moore string starts with the start state's symbol and grows
            one symbol per state entered; the Mealy string grows one symbol per transition taken.
            Scrub back and forth to watch the output assemble in lock-step with the run.`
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

        // ============================== Conversions ==============================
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
        },
        {
            id: "ex-min-ends-a", category: "Examples · Conversion", glyph: "▸",
            title: "Minimize: redundant “ends with a”",
            summary: "Σ = {a,b}; a 3-state DFA that collapses to 2.",
            body: `A DFA for "**ends with \`a\`**" written with **one accepting state too many**:
            \`A1\` and \`A2\` behave identically — both accept, both go to an accepting state on
            \`a\` and back to \`s0\` on \`b\` — so they are **equivalent** and can be merged.

            ~~~
            δ(s0, a) = A1     δ(s0, b) = s0
            δ(A1, a) = A2     δ(A1, b) = s0     (A1 accepting)
            δ(A2, a) = A1     δ(A2, b) = s0     (A2 accepting)
            ~~~

            Press **Open in Studio**, then **Minimize**: the **Steps** tab shows \`A1\` and \`A2\`
            sharing a colour and merging into a single state, leaving the minimal **2-state**
            DFA. Press **Apply result** to load it.`,
            def: {
                symbols: "a, b",
                states: "s0, A1, A2",
                transitions: "s0, a, A1\ns0, b, s0\nA1, a, A2\nA1, b, s0\nA2, a, A1\nA2, b, s0",
                initial: "s0",
                accept: "A1, A2",
                word: "a b a"
            }
        },
        {
            id: "ex-moore-mod3", category: "Examples · Transducer", glyph: "▸",
            title: "Moore: running value mod 3",
            summary: "Σ = {0,1}; emit the binary prefix’s remainder mod 3.",
            body: `A **Moore** transducer over {0, 1}: reading a binary number **most-significant
            bit first**, it emits — at each state — the value-so-far **modulo 3**. The three
            states are the residues 0, 1, 2; reading bit \`d\` moves residue \`r\` to \`(2r + d) mod 3\`.
            Because the output is attached to the **state**, a word of length n produces **n + 1**
            symbols (the start residue 0, then one after each bit).

            ~~~
            δ(r0,0)=r0  δ(r0,1)=r1      output(r0)=0
            δ(r1,0)=r2  δ(r1,1)=r0      output(r1)=1
            δ(r2,0)=r1  δ(r2,1)=r2      output(r2)=2
            ~~~

            Press **Open in Studio**, go to the **Transduce** tab (Moore is preselected) and play
            \`1 1 0\` — binary 110 = 6, and the emitted remainders end at **0** (6 mod 3 = 0). The
            residue is shown on each state on the canvas.`,
            def: {
                symbols: "0, 1",
                states: "r0, r1, r2",
                transitions: "r0, 0, r0\nr0, 1, r1\nr1, 0, r2\nr1, 1, r0\nr2, 0, r1\nr2, 1, r2",
                initial: "r0",
                accept: "r0",
                word: "1 1 0",
                transducer: { kind: "moore", overlay: true,
                              moore: "r0 : 0\nr1 : 1\nr2 : 2" }
            }
        },
        {
            id: "ex-mealy-increment", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: binary incrementer (+1)",
            summary: "Σ = {0,1}; read LSB-first, output the number plus one.",
            body: `A **Mealy** transducer that **adds 1** to a binary number read **least-significant
            bit first**. It carries the \`+1\` as long as it sees \`1\`s, flipping them to \`0\`; the
            first \`0\` becomes \`1\` and the carry is spent. Two states: **C** (carry still to add,
            the start) and **N** (no carry). The output is on the **transition**, so a word of
            length n emits exactly n symbols.

            ~~~
            C,0 → 1 (go N)    C,1 → 0 (stay C)     ← carrying
            N,0 → 0 (stay N)  N,1 → 1 (stay N)     ← done, copy through
            ~~~

            Press **Open in Studio**, open the **Transduce** tab (Mealy) and play \`1 1 0\`
            (binary 011 LSB-first = 3). The output \`0 0 1\` read LSB-first is 100 = **4** = 3 + 1.
            Each transition shows its output on the canvas.`,
            def: {
                symbols: "0, 1",
                states: "C, N",
                transitions: "C, 0, N\nC, 1, C\nN, 0, N\nN, 1, N",
                initial: "C",
                accept: "C, N",
                word: "1 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "C, 0 : 1\nC, 1 : 0\nN, 0 : 0\nN, 1 : 1" }
            }
        },
        {
            id: "ex-mealy-edge", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: edge detector",
            summary: "Σ = {0,1}; output 1 whenever a bit differs from the last.",
            body: `A **Mealy** transducer that emits **1 on a change** and **0 when the bit repeats**
            — a one-bit edge detector. The state remembers the **last bit seen** (the start state
            assumes a leading 0), and each transition’s output is whether the new bit differs.

            ~~~
            S0,0 → 0 (stay S0)   S0,1 → 1 (go S1)
            S1,0 → 1 (go S0)     S1,1 → 0 (stay S1)
            ~~~

            Press **Open in Studio**, open the **Transduce** tab and play \`0 0 1 1 0\`: the output
            \`0 0 1 0 1\` marks the two transitions (0→1 and 1→0). This is the kind of thing a Mealy
            machine does naturally that a Moore machine needs extra states for.`,
            def: {
                symbols: "0, 1",
                states: "S0, S1",
                transitions: "S0, 0, S0\nS0, 1, S1\nS1, 0, S0\nS1, 1, S1",
                initial: "S0",
                accept: "S0, S1",
                word: "0 0 1 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "S0, 0 : 0\nS0, 1 : 1\nS1, 0 : 1\nS1, 1 : 0" }
            }
        },
        {
            id: "ex-mealy-invert", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: bit inverter (compose · equivalence)",
            summary: "Σ = {0,1}; flip every bit — its own inverse.",
            body: `A one-state **Mealy** transducer that **flips every bit**: \`0\` out \`1\`, \`1\` out
            \`0\`. It maps {0,1} → {0,1}, and it is its **own inverse** — inverting twice gives back
            the original — which makes it the simplest way to see **composition** and **equivalence**
            in action.

            ~~~
            A,0 → 1 (stay A)    A,1 → 0 (stay A)
            ~~~

            Press **Open in Studio** and play \`0 1 1 0\` → \`1 0 0 1\`. Then:
            - **Compose:** open this example in a **second** window too (File ▸ New, Open in Studio
            again), and on the Transduce tab press **this ▸ other**. The cascade is the **identity**
            — \`0 1 1 0\` maps to \`0 1 1 0\`.
            - **Equivalence:** with a second inverter open, **Check output equivalence** reports
            **equivalent**; convert this one to Moore and it is still equivalent to the Mealy copy.`,
            def: {
                symbols: "0, 1",
                states: "A",
                transitions: "A, 0, A\nA, 1, A",
                initial: "A",
                accept: "A",
                word: "0 1 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "A, 0 : 1\nA, 1 : 0" }
            }
        },
        {
            id: "ex-mealy-redundant", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: redundant states (minimize)",
            summary: "Σ = {0,1}; two states behave identically and merge.",
            body: `A **Mealy** transducer with **one state too many**: after the first symbol it always
            emits \`q\`, but that behaviour is split across **two** states \`B\` and \`C\` that act
            identically — both emit \`q\` on either input and move the same way — so they are
            **equivalent** and can be merged. The start state \`A\` emits \`p\` on the first symbol.

            ~~~
            A,0 → p (go B)   A,1 → p (go C)
            B,0 → q (go B)   B,1 → q (go C)      ┐ B and C
            C,0 → q (go B)   C,1 → q (go C)      ┘ behave alike
            ~~~

            Press **Open in Studio**, play \`0 1 0\` → \`p q q\`, then **Minimize**: the **Steps** tab
            shows \`B\` and \`C\` sharing a colour and merging, leaving a **2-state** machine. Open the
            minimized machine and **Check output equivalence** against this one — they are **equal**,
            which is exactly what minimization guarantees.`,
            def: {
                symbols: "0, 1",
                states: "A, B, C",
                transitions: "A, 0, B\nA, 1, C\nB, 0, B\nB, 1, C\nC, 0, B\nC, 1, C",
                initial: "A",
                accept: "A, B, C",
                word: "0 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "A, 0 : p\nA, 1 : p\nB, 0 : q\nB, 1 : q\nC, 0 : q\nC, 1 : q" }
            }
        }
    ]
}
