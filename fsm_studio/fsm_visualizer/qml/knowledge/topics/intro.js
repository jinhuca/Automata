// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep them verbatim (indentation is part of the markdown).
// Introduction / preface: it is concatenated FIRST, so KnowledgePage (which groups
// by category in first-seen order) shows "Introduction" at the top.
var topics = [
        {
            id: "preface", category: "Introduction", glyph: "●",
            title: "Finite automata in the big picture",
            summary: "Where regular languages sit in automata & formal-language theory.",
            body: `Welcome to **FSM Studio** — a workbench for *finite automata*, the simplest model
            of computation. This Knowledge workspace is both a reference and a short course: read it
            top to bottom, or jump to a topic from the list on the left. This preface sets the
            context; the **Guide** explains the app; **Overview** and **DFA & NFA** cover the theory;
            **Conversions** are the algorithms (each runnable on the canvas); **Examples** are machines
            you can open and run; and the **Appendix** collects the mathematical basics.

            ## Formal languages
            Fix a finite **alphabet** Σ (say {a, b} or {0, 1}). A **string** is a finite sequence of
            symbols, and a **language** is simply a *set* of strings. The whole field of **automata &
            formal languages** asks one question in many forms: *which languages can a given kind of
            machine recognise, and at what cost?*

            ## The Chomsky hierarchy
            Languages form a ladder of expanding power, each rung matched by a class of machine **and**
            a class of grammar:

            - **Regular** — *finite automata* / regular expressions. **← this app.**
            - **Context-free** — *pushdown automata* (a stack). See the sibling **PDA Studio**.
            - **Context-sensitive** — linear-bounded automata.
            - **Recursively enumerable** — *Turing machines*. See the sibling **TM Studio**.

            Finite automata sit at the **bottom**: the least powerful, but the most widely used in
            practice, and the foundation everything above is built on.

            ## One class, three faces (Kleene's theorem)
            The languages a finite automaton recognises are exactly the **regular languages**, and they
            can be described in **three interchangeable ways**:

            - a **finite automaton** (a diagram of states and transitions),
            - a **regular expression** (a pattern like \`(a|b)*abb\`),
            - a **right-linear grammar** (production rules).

            They are provably equivalent, and FSM Studio converts **freely among all three** — Regex →
            NFA, NFA → DFA, DFA → minimal DFA, FSM → regex, and grammar ⇄ FSM.

            ## The edge of the map
            A finite automaton has only **finite memory** — "which of my states am I in?" and nothing
            more. It cannot count without bound, so it cannot recognise \`aⁿbⁿ\` (match the as and bs).
            The **pumping lemma** turns that intuition into a proof. Knowing precisely *what finite
            automata cannot do* is what motivates the richer machines in the sibling apps.`
        },
        {
            id: "why-fsm", category: "Introduction", glyph: "●",
            title: "Why they matter: applications & frontiers",
            summary: "From lexers and protocols to automata learning and verification.",
            body: `Finite automata are not just a teaching toy — they are one of computer science's
            most reused ideas, and still an active research subject.

            ## In everyday systems
            Anywhere a system has a **fixed set of modes** and reacts to a stream of events, there is
            usually an automaton underneath:

            - **Compilers** tokenise source with DFAs (lex / flex).
            - **Regular-expression engines** compile patterns to NFAs/DFAs.
            - **String search** — Knuth–Morris–Pratt and Aho–Corasick *are* finite automata.
            - **Networking & protocols** — TCP connection state, parsers, deep-packet inspection.
            - **Digital hardware** — sequential circuits are Moore / Mealy machines.
            - **UI & control** — dialog/wizard flow, game AI, embedded controllers.
            - **Validation** — dates, phone numbers, identifiers, number formats.

            See **Where FSMs are used** (Applications) for more, and the **Examples** for machines
            modelling several of these.

            ## Research frontiers
            The classical theory is settled, but finite automata remain a lively research tool:

            - **Automata learning / model inference** — algorithms like **Angluin's L✶** (built into
            the **Learn** button) infer a machine from queries, used to reverse-engineer and test
            protocols, APIs and legacy systems.
            - **Formal verification & model checking** — **ω-automata** (e.g. Büchi) describe
            never-ending reactive behaviour; temporal-logic specs compile to automata to verify
            hardware and software.
            - **Weighted, probabilistic & quantum automata** — transitions carry numbers or
            probabilities; weighted finite-state *transducers* power speech and language pipelines.
            - **Streaming algorithms** — bounded-memory computation over huge data streams is, in
            essence, running an automaton.
            - **Security** — pathological regexes cause **ReDoS** (regex denial-of-service) via NFA
            backtracking; automata underpin sanitisers and input firewalls.
            - **Bioinformatics & NLP** — sequence motifs and tokenisers are matched with automata.

            Everything in this workspace — determinisation, minimisation, equivalence, learning — is a
            building block for those directions.`
        },
];
