// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep them verbatim (indentation is part of the markdown).
var topics = [
        {
            id: "using-fsm-studio", category: "Guide", glyph: "●",
            title: "Using FSM Studio",
            summary: "Document windows (define · visualize · run) and the Knowledge window.",
            body: `**FSM Studio** edits one machine per **document window**. Like a text
            editor, you can keep several open at once — one per \`.json\` file — using **New**
            (Ctrl+N) and **Open** (Ctrl+O) in the title bar; each window's title shows its
            file, and a file can be open in only one window at a time.

            ## The control pane
            Everything you edit lives in the **left control pane**, with a vertical strip of tabs
            (**Build**, **Style**, **Log**, and — once a machine is built — **Analysis**, **Test**,
            **Compare**, **Practice**, **Transduce**, plus **Steps** after a transform). Visual-Studio
            style, the pane can be **pinned** (docked beside the strip, pushing the canvas) or set to
            **auto-hide** with the 📌 button: it then collapses to the strip and **flies out** over the
            canvas when you click a tab, sliding back when you click the canvas. Drag its right edge to
            resize, or use the chevron to collapse it; the state persists per window.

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
            equivalent regular expression (by state elimination) into the Regex field. The
            **Right-linear grammar** box below does the same for grammars — **→ NFA** builds a
            machine from a grammar and **FSM →** derives a grammar from the current machine
            (see *Right-linear grammars ⇄ FSM*).
            **Distinguish** (for a DFA) narrates the Myhill–Nerode distinguishability table —
            which states merge and why — without changing the machine. **Learn (L✶)** goes
            further: it *actively learns* the minimal DFA by asking membership and equivalence
            questions, narrating the observation table as it goes (see *Learning a DFA (Angluin's
            L✶)*).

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
            - Open windows are auto-saved between sessions and restored on the next launch.

            ## Headless / command line
            For scripted or reproducible work, FSM Studio also runs **without a window**. Launch it
            with \`--headless\` and point it at a saved \`.json\`:

            \`\`\`
            appFsmStudio --headless --open m.json --analyze
            appFsmStudio --headless --open m.json --run-words words.txt --csv results.csv
            appFsmStudio --headless --open m.json --export dot --out m.dot
            \`\`\`

            \`--analyze\` prints the language properties, \`--run-words\` reports accept/reject for each
            word (optionally to CSV), and \`--export\` writes \`dot\` / \`tikz\` / \`jflap\` / \`cpp\`. Run
            \`appFsmStudio --headless --help\` for the full list.`
        },
];
